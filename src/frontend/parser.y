/* ======================================================================
 * parser.y - Pizza language parser
 *
 * SECTION 0: TOKEN AND VALUE CONTRACT
 * Tokens: M1 (Phase 1, step M1-2), frozen by Phase1-Work-Division.md §4.2.
 * %union and %type: M2 from Phase 2 on (task T2.1, Phase2-Work-Division.md
 * §6.1). Changing anything in this section requires telling all four
 * members; to add a %type, ask M2 in your PR description.
 *
 * Token names describe concepts, not spellings: KW_IF is "the if keyword"
 * whatever the lexer maps it from (currently "taste"). Spellings live only
 * in lexer.l, so renaming a keyword never touches this file.
 * ====================================================================== */

%{
#include <stdio.h>
#include <string.h>
#include "calls.h"
#include "control.h"
#include "diag.h"
#include "expr.h"
#include "quad.h"
#include "tokens.h"

int  yylex(void);
void yyerror(const char *msg);

/* A location as the two arguments every check takes: f(x, AT(@1)) */
#define AT(loc) (loc).first_line, (loc).first_column

/* A declaration after a statement of its block, or directly in a dish. It is a
 * syntax error (blocks start with their declarations), but the name was
 * declared, so its uses give no further errors. */
static void misplaced_declaration(const char *name, int line, int col)
{
    quad_disable();
    if (!diag_has(D_SYNTAX, line))   /* one report per line */
        diag_error(D_SYNTAX, line, col,
                   "declaration of '%s' must be at the beginning of a block, before any statement",
                   name);
}

/* A function or class inside a block or a class. It is parsed as usual, so
 * its body and the code after it give no further errors. label is what
 * func_begin() returned ("Pizza.price") or the name of the class. */
static void misplaced_definition(const char *what, const char *label, const char *where,
                                 int line, int col)
{
    const char *dot = strrchr(label, '.');
    quad_disable();
    if (!diag_has(D_SYNTAX, line))   /* one report per line */
        diag_error(D_SYNTAX, line, col, "%s '%s' cannot be declared inside %s",
                   what, dot ? dot + 1 : label, where);
}
%}

%locations

/* Copied into parser.tab.h too, so every file that includes it (lexer.l,
 * main.c, tokens.c) knows the types used in %union below. */
%code provides {
int yyparse(void);   /* 0 = done (maybe after recovery), else aborted */
}

%code requires {
#include "types.h"
#include "symtab.h"
#include "classes.h"
#include "control.h"
}

%union {
    /* Token values (Phase 1) */
    char      *sval;    /* IDENT name; STRING_LIT text without quotes (escapes kept);
                           M3: quad labels "L1" */
    long long  ival;    /* INT_LIT value; CHAR_LIT code; BOOL_LIT 1/0;
                           M3: block_open flag */
    double     fval;    /* FLOAT_LIT value */

    /* Values of grammar rules (Phase 2, T2.1) */
    Type       ty;      /* type, prim_type */
    ExprAttr   ex;      /* expr, literal, postfix, call: {type, place, sym} */
    LValue     lv;      /* lvalue: where an assignment stores its value */
    Symbol    *sym;     /* a symbol-table entry (M4: classes, functions) */
    ArgList   *args;    /* args_opt, args: call arguments in order */
    ParamList *params;
    ForLabels  flabels; /* M3: the three labels of a for loop */
}

/* Keywords (KW_ prefix avoids clashes with Windows macros such as INT, BOOL) */
%token KW_INT KW_FLOAT KW_BOOL KW_CHAR KW_STRING KW_VOID KW_CONST
%token KW_IF KW_ELSE KW_WHILE KW_REPEAT KW_UNTIL KW_FOR
%token KW_SWITCH KW_CASE KW_DEFAULT KW_BREAK KW_CONTINUE KW_RETURN
%token KW_CLASS KW_NEW KW_THIS

/* Values */
%token <sval> IDENT STRING_LIT
%token <ival> INT_LIT CHAR_LIT BOOL_LIT
%token <fval> FLOAT_LIT

/* Which %union member each grammar rule's value uses ($$, $1, ...).
 * Rules not listed here carry no value. */
%type <ty>   type prim_type                 /* section A (M2) */
%type <ex>   expr literal                   /* section B (M2) */
%type <lv>   lvalue                         /* section B (M2); member part: M4 */
%type <ex>   postfix call                   /* section D (M4) */
%type <args> args_opt args                  /* section D (M4, M1 T1.9) */
%type <sval> var_decl                       /* section A (M2): declared name */
%type <params> params_opt params bad_params unclosed_params
%type <sval> func_head ctor_head class_head open_func_head open_ctor_head
%type <ival> block_open                     /* section C (M3) */
%type <sval> start_while start_if if_then   /* section C (M3): quad labels */
%type <sval> start_repeat for_start start_switch switch_open default_stmt
%type <flabels> for_cond
%type <ex>   case_const

/* Multi-character operators. Single characters are returned as themselves:
 *   + - * / % < > ! = ( ) { } ; , : .                                     */
%token EQ NE LE GE AND OR

/* ======================== END OF SECTION 0 (M1) ======================== */

/* ======================================================================
 * PARSER SETTINGS AND PRECEDENCE (owner: M2, step M2-3)
 * Lowest precedence first. Unary minus and '!' bind tightest.
 * ====================================================================== */

/* M1 (T1.3): messages are built by yyreport_syntax_error() at the end of
 * this file, so they show pizza spellings ('taste'), not KW_IF.
 * LAC makes the "expecting ..." list exact. Both need Bison >= 3.6. */
%define parse.error custom
%define parse.lac full
/* Tokens are handed over one at a time by yyparse() at the end of this file,
 * which can add a missing ';'. */
%define api.push-pull push

%left  OR
%left  AND
%left  EQ NE
%left  '<' '>' LE GE
%left  '+' '-'
%left  '*' '/' '%'
%precedence UMINUS '!'

/* Runs when error recovery throws one of these away half-way. */
%destructor { func_abandon(); } func_head ctor_head open_func_head open_ctor_head
%destructor { loop_abandon(); } start_repeat /* e.g. a broken until (...) */
%destructor { class_abandon(); } class_head

%start program

%%

/* ======================================================================
 * SECTION A: CORE (owner: M2)
 * program top_item type prim_type var_decl decl
 * ====================================================================== */

program
    : %empty
    | program top_item
    ;

top_item
    : decl
    | statement
    | func_def
    | class_def
    | error '}' { yyerrok; } /* M1 (T1.2): stray block or unmatched '}' at top level */
    ;

type
    : prim_type { $$ = $1; }
    | IDENT     { $$ = check_class_type($1, AT(@1)); } /* class name: Point p; */
    ;

prim_type
    : KW_INT    { $$ = type_make(T_INT); }
    | KW_FLOAT  { $$ = type_make(T_FLOAT); }
    | KW_BOOL   { $$ = type_make(T_BOOL); }
    | KW_CHAR   { $$ = type_make(T_CHAR); }
    | KW_STRING { $$ = type_make(T_STRING); }
    ;

var_decl /* its value is the declared name */
    : type IDENT ';'
        { declare_variable($1, $2, false, NULL, AT(@2)); $$ = $2; }
    | type IDENT '=' expr ';'
        { declare_variable($1, $2, false, &$4, AT(@2)); $$ = $2; }
    | KW_CONST type IDENT '=' expr ';' /* constants need an initializer */
        { declare_variable($2, $3, true, &$5, AT(@3)); $$ = $3; }
    ;

decl
    : var_decl
    | error ';' { yyerrok; } /* M1 (T1.2): skip a broken declaration or statement */
    ;

/* ======================================================================
 * SECTION B: EXPRESSIONS (owner: M2)
 * expr literal assignment lvalue
 * ====================================================================== */

/* Each operator: type check + one quad into a new temp (expr.h). The
 * operator's position is used in error messages. */
expr
    : expr OR  expr { $$ = binary_op("OR",  "||", OP_LOGIC,    $1, $3, AT(@2)); }
    | expr AND expr { $$ = binary_op("AND", "&&", OP_LOGIC,    $1, $3, AT(@2)); }
    | expr EQ  expr { $$ = binary_op("EQ",  "==", OP_EQUALITY, $1, $3, AT(@2)); }
    | expr NE  expr { $$ = binary_op("NE",  "!=", OP_EQUALITY, $1, $3, AT(@2)); }
    | expr '<' expr { $$ = binary_op("LT",  "<",  OP_RELATION, $1, $3, AT(@2)); }
    | expr '>' expr { $$ = binary_op("GT",  ">",  OP_RELATION, $1, $3, AT(@2)); }
    | expr LE  expr { $$ = binary_op("LE",  "<=", OP_RELATION, $1, $3, AT(@2)); }
    | expr GE  expr { $$ = binary_op("GE",  ">=", OP_RELATION, $1, $3, AT(@2)); }
    | expr '+' expr { $$ = binary_op("ADD", "+",  OP_ARITH,    $1, $3, AT(@2)); }
    | expr '-' expr { $$ = binary_op("SUB", "-",  OP_ARITH,    $1, $3, AT(@2)); }
    | expr '*' expr { $$ = binary_op("MUL", "*",  OP_ARITH,    $1, $3, AT(@2)); }
    | expr '/' expr { $$ = binary_op("DIV", "/",  OP_ARITH,    $1, $3, AT(@2)); }
    | expr '%' expr { $$ = binary_op("MOD", "%",  OP_MOD,      $1, $3, AT(@2)); }
    | '-' expr %prec UMINUS { $$ = unary_op("NEG", "-", $2, AT(@1)); }
    | '!' expr      { $$ = unary_op("NOT", "!", $2, AT(@1)); }
    | literal       { $$ = $1; }
    | postfix       { $$ = $1; }
    ;

literal
    : INT_LIT    { $$ = literal_int($1); }
    | FLOAT_LIT  { $$ = literal_float($1); }
    | CHAR_LIT   { $$ = literal_char($1); }
    | STRING_LIT { $$ = literal_string($1); }
    | BOOL_LIT   { $$ = literal_bool($1); }
    ;

/* No ';' here: M3's for_stmt reuses assignment as the loop step. */
assignment
    : lvalue '=' expr            { assign($1, $3, AT(@2)); }
    | postfix '.' IDENT '=' expr { member_assign($1, $3, $5, AT(@3)); }
    ;

lvalue
    : IDENT { $$ = lvalue_name($1, AT(@1)); }
    ;

/* ======================================================================
 * SECTION C: CONTROL FLOW AND BLOCKS (owner: M3)
 * The labels, jumps and checks are in control.h.
 *
 * In every header, two extra rules recover from a mistake (M1, T1.2):
 *   '(' error ')'       a bad condition: skip to the ')'
 *   '(' unclosed_open   a missing ')': skip to the '{' of the body
 * Quadruples are off after a syntax error, so these only keep the scopes and
 * the open loops right for the body.
 * ====================================================================== */

statement
    : assignment ';'
    | call ';'
    | if_stmt
    | while_stmt
    | repeat_stmt
    | for_stmt
    | switch_stmt
    | block
    | KW_BREAK ';'       { loop_break(AT(@1)); }
    | KW_CONTINUE ';'    { loop_continue(AT(@1)); }
    | KW_RETURN ';'      { func_return(NULL, AT(@1)); }
    | KW_RETURN expr ';' { func_return(&$2, AT(@2)); }
    ;

/* ---- blocks ---- */

/* 1 = a scope was opened, 0 = not: the body of a function uses the scope that
 * already holds the parameters. */
block_open
    : '{'
        {
            $$ = !in_function_body;
            if (in_function_body)
                in_function_body = false;
            else
                scope_enter(SC_BLOCK, NULL);
        }
    ;

block
    : block_open block_rest { if ($1) scope_exit(); }
    ;

/* everything after the '{': declarations, then statements */
block_rest
    : '}'
    | statementList '}'
    | declList '}'
    | declList statementList '}'
    | error '}' { yyerrok; } /* M1 (T1.2): garbage up to the closing brace */
    ;

/* A header whose '(' is never closed, e.g. knead (x > 3 {
 * Skips to the '{' of the body instead of looking for a ')' that may be
 * anywhere further down, so the body and the code after it are still
 * parsed. Used after "KEYWORD '('", next to the error ')' rule. */
unclosed_open
    : error '{' { yyerrok; scope_enter(SC_BLOCK, NULL); }
    ;

unclosed_block
    : unclosed_open block_rest { scope_exit(); }
    ;

statementList
    : statement
    | statementList statement
    | statementList misplaced_decl
    ;

misplaced_decl
    : var_decl { misplaced_declaration($1, AT(@1)); }
    | misplaced_def
    ;

misplacedList
    : misplaced_decl
    | misplacedList misplaced_decl
    ;

declList
    : decl
    | misplaced_def
    | declList decl
    | declList misplaced_def
    ;

/* functions and classes belong at the top level */
misplaced_def
    : func_head      { misplaced_definition("function", $1, "a block", AT(@1)); }
      block          { func_end($1); }
    | open_func_head { misplaced_definition("function", $1, "a block", AT(@1)); }
      block_rest     { func_end($1); }
    | class_head     { misplaced_definition("class", $1, "a block", AT(@1)); }
      class_rest     { class_end($1); }
    ;

/* ---- taste ---- */

start_if
    : KW_IF '(' expr ')'  { $$ = if_begin($3, AT(@3)); }
    | KW_IF '(' error ')' { yyerrok; $$ = new_label(); }
    ;

if_then /* a taste followed by an otherwise */
    : start_if block           { $$ = if_else($1); }
    | KW_IF '(' unclosed_block { $$ = new_label(); }
    ;

if_stmt
    : start_if block           { label_place($1); }
    | if_then KW_ELSE block    { label_place($1); }
    | if_then KW_ELSE if_stmt  { label_place($1); }
    | KW_IF '(' unclosed_block
    ;

/* ---- knead ---- */

start_while
    : %empty { $$ = label_here(); }
    ;

while_stmt
    : KW_WHILE start_while '(' expr ')'
        { while_begin($2, $4, AT(@4)); }
      block
        { loop_end(); }
    | KW_WHILE start_while '(' error ')'
        { yyerrok; loop_begin_broken(); }
      block
        { loop_abandon(); }
    | KW_WHILE start_while '(' unclosed_open
        { loop_begin_broken(); }
      block_rest
        { loop_abandon(); scope_exit(); }
    ;

/* ---- stir ---- */

start_repeat
    : KW_REPEAT { $$ = repeat_begin(); }
    ;

repeat_stmt
    : start_repeat block
        { repeat_test(); }
      KW_UNTIL '(' expr ')' ';'
        { repeat_end($1, $6, AT(@6)); }
    ;

/* ---- slice ---- */

/* The header has a scope of its own, so its variable belongs to the loop. */
for_scope
    : %empty { scope_enter(SC_BLOCK, NULL); }
    ;

for_start
    : %empty { $$ = label_here(); }
    ;

for_cond
    : expr ';' { $$ = for_test($1, AT(@1)); }
    ;

for_init
    : assignment ';'
    | decl
    ;

for_stmt
    : KW_FOR '(' for_scope for_init for_start for_cond assignment ')'
        { for_body($5, $6); }
      block
        { loop_end(); scope_exit(); }
    | KW_FOR '(' for_scope error ')'
        { yyerrok; loop_begin_broken(); }
      block
        { loop_abandon(); scope_exit(); }
    | KW_FOR '(' for_scope unclosed_open
        { loop_begin_broken(); }
      block_rest
        { loop_abandon(); scope_exit(); scope_exit(); } /* the body, then for_scope */
    ;

/* ---- menu ---- */

/* Case labels are literal constants only (like C and Java):
 * int, negative int, char, string, bool.
 * - No floats: a switch tests exact equality, which is unreliable
 *   for floating-point values (0.1 + 0.2 != 0.3).
 * - No variables, not even secretSauce constants. Constant labels also allow
 *   jump tables and duplicate-case detection. */
case_const
    : INT_LIT     { $$ = literal_int($1); }
    | CHAR_LIT    { $$ = literal_char($1); }
    | STRING_LIT  { $$ = literal_string($1); }
    | BOOL_LIT    { $$ = literal_bool($1); }
    | '-' INT_LIT { $$ = literal_int(-$2); }
    ;

/* May be empty, and enough is optional. A dish is not a block, so
 * declarations need their own { } in it. */
case_body
    : statementList
    | misplacedList
    | misplacedList statementList
    | %empty
    ;

case
    : KW_CASE case_const ':' { switch_case($2, AT(@2)); } case_body
    ;

default_stmt
    : KW_DEFAULT ':' { $<sval>$ = label_here(); } case_body { $$ = $<sval>3; }
    ;

caseList
    : case
    | caseList case
    ;

start_switch
    : KW_SWITCH '(' expr ')'  { $$ = switch_begin($3); }
    | KW_SWITCH '(' error ')' { yyerrok; $$ = switch_begin_broken(); }
    ;

switch_open
    : start_switch '{'        { $$ = $1; }
    | KW_SWITCH '(' error '{' { yyerrok; $$ = switch_begin_broken(); }
    ;

/* At least one dish is required. C and Java accept these two, but they do
 * nothing useful, so both are rejected here:
 *   menu (x) { }
 *   menu (x) { houseSpecial: y = 1; } */
switch_stmt
    : switch_open caseList '}'              { switch_end($1, NULL); }
    | switch_open caseList default_stmt '}' { switch_end($1, $3); }
    | switch_open error '}'                 { yyerrok; switch_abandon(); } /* M1 (T1.2): garbage among the cases */
    ;

/* ======================================================================
 * SECTION D: FUNCTIONS, CLASSES AND OBJECTS (owner: M4)
 * func_def func_head params_opt params call args_opt args postfix
 * class_def class_head members_opt member attr_def ctor_def ctor_head
 * ====================================================================== */

/* ---- functions ---- */

func_def
    : func_head block           { func_end($1); }
    | open_func_head block_rest { func_end($1); }
    ;

func_head
    : type IDENT '(' params_opt ')'
        { $$ = func_begin($1, $2, $4, AT(@2)); }
    | KW_VOID IDENT '(' params_opt ')'
        { $$ = func_begin(type_make(T_VOID), $2, $4, AT(@2)); }
    /* M1 (T1.2): bad parameter list; the body is still parsed */
    | type IDENT '(' bad_params
        { $$ = func_begin($1, $2, $4, AT(@2)); }
    | KW_VOID IDENT '(' bad_params
        { $$ = func_begin(type_make(T_VOID), $2, $4, AT(@2)); }
    ;

/* The parameter list is never closed: the '{' of the body is part of the
 * head, so block_open does not run and its flag is cleared here. */
open_func_head
    : type IDENT '(' unclosed_params
        { $$ = func_begin($1, $2, $4, AT(@2)); in_function_body = false; }
    | KW_VOID IDENT '(' unclosed_params
        { $$ = func_begin(type_make(T_VOID), $2, $4, AT(@2)); in_function_body = false; }
    ;

/* Both keep the parameters read before the mistake, so the body does not
 * report them as undeclared. */
bad_params
    : error ')'        { yyerrok; $$ = paramlist_new(); }
    | params error ')' { yyerrok; $$ = $1; }
    ;

unclosed_params /* missing ')' */
    : error '{'        { yyerrok; $$ = paramlist_new(); }
    | params error '{' { yyerrok; $$ = $1; }
    ;

params_opt
    : %empty  { $$ = paramlist_new(); }
    | KW_VOID { $$ = paramlist_new(); }
    | params  { $$ = $1; }
    ;

params
    : type IDENT            { $$ = paramlist_append(paramlist_new(), $1, $2, AT(@2)); }
    | params ',' type IDENT { $$ = paramlist_append($1, $3, $4, AT(@4)); }
    ;

/* ---- calls and values ---- */

/* Plain calls: M1 (T1.9), see function_call() in calls.h. Method calls: M4. */
call
    : IDENT '(' args_opt ')'             { $$ = function_call($1, $3, AT(@1)); }
    | postfix '.' IDENT '(' args_opt ')' { $$ = method_call($1, $3, $5, AT(@3)); }
    ;

/* The arguments in order, as an ArgList of {type, place}. */
args_opt
    : %empty { $$ = arglist_new(); }
    | args   { $$ = $1; }
    ;

args
    : expr          { $$ = arglist_append(arglist_new(), $1); }
    | args ',' expr { $$ = arglist_append($1, $3); }
    ;

postfix
    : IDENT             { $$ = name_value($1, AT(@1)); }
    | KW_THIS           { $$ = this_value(AT(@1)); }
    | call              { $$ = call_as_value($1, AT(@1)); } /* M1 (T1.9): void call used as a value */
    | postfix '.' IDENT { $$ = member_read($1, $3, AT(@3)); }
    | KW_NEW IDENT '(' args_opt ')' { $$ = object_new($2, $4, AT(@2)); }
    | '(' expr ')'      { $$ = $2; }
    ;

/* ---- classes ---- */

class_def
    : class_head class_rest { class_end($1); }
    ;

class_rest
    : members_opt '}'
    | members_opt error '}' { yyerrok; } /* M1 (T1.2) */
    ;

class_head
    : KW_CLASS IDENT '{' { $$ = class_begin($2, AT(@2)); }
    ;

members_opt
    : %empty
    | members_opt member
    ;

member
    : attr_def
    | func_def
    | ctor_def
    | class_head { misplaced_definition("class", $1, "another class", AT(@1)); }
      class_rest { class_end($1); }
    ;

attr_def
    : type IDENT ';'
        { attr_declare($1, $2, false, NULL, AT(@2)); }
    | type IDENT '=' expr ';'
        { attr_declare($1, $2, false, &$4, AT(@2)); }
    | KW_CONST type IDENT '=' expr ';'
        { attr_declare($2, $3, true, &$5, AT(@3)); }
    | error ';' { yyerrok; } /* M1 (T1.2): skip a broken attribute */
    ;

ctor_def
    : ctor_head block           { func_end($1); }
    | open_ctor_head block_rest { func_end($1); }
    ;

ctor_head
    : IDENT '(' params_opt ')' { $$ = ctor_begin($1, $3, AT(@1)); }
    | IDENT '(' bad_params     { $$ = ctor_begin($1, $3, AT(@1)); } /* M1 (T1.2) */
    ;

open_ctor_head
    : IDENT '(' unclosed_params /* missing ')' */
        { $$ = ctor_begin($1, $3, AT(@1)); in_function_body = false; }
    ;

%%

/* ======================================================================
 * SYNTAX ERROR REPORTING (owner: M1, tasks T1.2 and T1.3)
 *
 * Every syntax error is recorded through diag_error(D_SYNTAX, ...) and
 * turns quadruple output off (a program with syntax errors has no
 * meaningful code). At most one syntax error is reported per line, so a
 * recovery that resynchronizes on the same line does not add noise.
 * ====================================================================== */

extern char *yytext;

#define LEXEME_MAX 32   /* longest lexeme quoted in a message */

/* Display name of a grammar symbol: 'taste', identifier, ';', end of file. */
static const char *symbol_display(yysymbol_kind_t kind)
{
    if (kind == YYSYMBOL_YYEOF)
        return "end of file";
    if (kind == YYSYMBOL_YYUNDEF)
        return "invalid token";
    const char *name = yysymbol_name(kind);
    const char *shown = token_display_name(name);
    return shown ? shown : name;   /* single characters are already ';' */
}

/* Called by Bison for every syntax error (parse.error custom). */
static int yyreport_syntax_error(const yypcontext_t *ctx)
{
    const YYLTYPE *loc = yypcontext_location(ctx);
    int line = loc->first_line;
    int col = loc->first_column;

    quad_disable();
    if (diag_has(D_SYNTAX, line))   /* one report per line */
        return 0;

    char msg[512];
    int n = 0;
    yysymbol_kind_t bad = yypcontext_token(ctx);

    if (bad == YYSYMBOL_YYEMPTY)
        n = snprintf(msg, sizeof msg, "unexpected input");
    else
    {
        n = snprintf(msg, sizeof msg, "unexpected %s", symbol_display(bad));
        /* Quote what was written for names and literals: identifier 'foo' */
        if (bad == YYSYMBOL_IDENT || bad == YYSYMBOL_INT_LIT || bad == YYSYMBOL_FLOAT_LIT ||
            bad == YYSYMBOL_CHAR_LIT || bad == YYSYMBOL_STRING_LIT || bad == YYSYMBOL_BOOL_LIT)
        {
            const char *quote = bad == YYSYMBOL_IDENT ? "'" : ""; /* literals show their own */
            n += snprintf(msg + n, sizeof msg - (size_t)n, " %s%.*s%s%s", quote, LEXEME_MAX,
                          yytext, strlen(yytext) > LEXEME_MAX ? "..." : "", quote);
        }
    }

    /* "expecting A, B or C", only when the list is short enough to help */
    enum { EXPECTED_MAX = 5 };
    yysymbol_kind_t expected[EXPECTED_MAX];
    int count = yypcontext_expected_tokens(ctx, expected, EXPECTED_MAX);
    if (count < 0)
        return count;   /* YYENOMEM */
    for (int i = 0; i < count && n < (int)sizeof msg; i++)
        n += snprintf(msg + n, sizeof msg - (size_t)n, "%s%s",
                      i == 0 ? ", expecting " : (i == count - 1 ? " or " : ", "),
                      symbol_display(expected[i]));

    diag_error(D_SYNTAX, line, col, "%s", msg);
    return 0;
}

/* Bison still calls yyerror for internal failures, e.g. "memory exhausted". */
void yyerror(const char *msg)
{
    quad_disable();
    diag_error(D_SYNTAX, AT(yylloc), "%s", msg);
}

/* ======================================================================
 * MISSING ';'
 *
 * When a statement lacks only its ';', the parser is given one, as if it had
 * been written, and goes on with the next token. Skipping to the next real
 * ';' instead (decl : error ';') would swallow the start of the statement
 * that follows, e.g. taste (...) {, and make its '}' look like a mistake.
 * ====================================================================== */

/* Can the token only be the start of something new after a statement?
 * A name may also be a stray operand, as in x = a b; so it (and '{') counts
 * only on a later line, or in the header of a slice. */
static bool starts_after_statement(int token, bool new_line)
{
    switch (token) {
    case YYEOF: case '}':
    case KW_INT: case KW_FLOAT: case KW_BOOL: case KW_CHAR: case KW_STRING:
    case KW_VOID: case KW_CONST: case KW_CLASS:
    case KW_IF: case KW_WHILE: case KW_REPEAT: case KW_FOR: case KW_SWITCH:
    case KW_CASE: case KW_DEFAULT:
    case KW_BREAK: case KW_CONTINUE: case KW_RETURN:
        return true;
    case IDENT: case KW_THIS: case '{':
        return new_line;
    default:
        return false;
    }
}

/* Follows the header of a slice, which has two ';' between its parentheses. */
typedef struct {
    bool active;
    int depth;        /* open '(' */
    int semicolons;   /* seen or added so far */
} SliceHeader;

static void follow_slice_header(SliceHeader *header, int token)
{
    if (token == KW_FOR)
        *header = (SliceHeader){.active = true};
    else if (token == '(')
        header->depth++;
    else if (token == ')')
        header->active = header->active && --header->depth > 0;
    else if (token == ';' && header->depth == 1)
        header->semicolons++;
    else if (token == '{' || token == '}')
        header->active = false;
}

/* Between two parts of a slice header: one ';' or more is still to come. */
static bool between_slice_parts(const SliceHeader *header)
{
    return header->active && header->depth == 1 && header->semicolons < 2;
}

/* True if the parser cannot take this token but could take a ';'. */
static bool only_semicolon_missing(yypstate *parser, int token)
{
    yysymbol_kind_t expected[YYNTOKENS];
    int count = yypstate_expected_tokens(parser, expected, YYNTOKENS);
    bool semicolon = false;
    for (int i = 0; i < count; i++) {
        if (expected[i] == YYTRANSLATE(token))
            return false;
        if (expected[i] == YYTRANSLATE(';'))
            semicolon = true;
    }
    return semicolon;
}

/* Reads the tokens and gives them to the parser until it is done. */
int yyparse(void)
{
    yypstate *parser = yypstate_new();
    if (parser == NULL) {
        yyerror("memory exhausted");
        return 2;
    }

    int status = YYPUSH_MORE;
    bool started = false;
    YYLTYPE last = yylloc;   /* where the previous token is */
    SliceHeader header = {0};
    while (status == YYPUSH_MORE) {
        int token = yylex();
        YYSTYPE value = yylval;
        YYLTYPE at = yylloc;

        /* slice (i = 0 i < 3; ...) and slice (i = 0, i < 3; ...) */
        bool in_slice = between_slice_parts(&header);
        bool comma = in_slice && token == ',';

        /* yyerrstatus: not while skipping after an earlier error */
        if (started && parser->yyerrstatus == 0 &&
            (comma || (in_slice && (token == '(' || token == '!')) ||
             starts_after_statement(token, in_slice || at.first_line > last.last_line)) &&
            only_semicolon_missing(parser, token)) {
            /* the usual message, at the token that shows the ';' is missing */
            yypcontext_t context = {parser, YYTRANSLATE(token), &yylloc};
            yyreport_syntax_error(&context);
            yychar = ';';
            yylloc = last;
            status = yypush_parse(parser);
            if (status != YYPUSH_MORE)
                break;
            follow_slice_header(&header, ';');
            if (comma)
                continue;    /* the ';' took its place */
        }

        follow_slice_header(&header, token);
        yychar = token;
        yylval = value;
        yylloc = at;
        status = yypush_parse(parser);
        last = at;
        started = true;
    }
    yypstate_delete(parser);
    return status;
}
