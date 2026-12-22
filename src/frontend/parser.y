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
// Plain C, copied unchanged to the top of the generated C file. Includes, prototypes.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symtab.h"
#include "quad.h"
#include "diag.h"
#include "memoryAllocation.h"
#include "tokens.h"
#include "calls.h"    /* M1 (T1.9): call checks and quads */

int  yylex(void);
void yyerror(const char *msg);

/* Stack of the loops we are currently inside, innermost on top.
 * enough (break) and skip (continue) read the top entry. */
#define MAX_LOOPS 100

typedef struct {
    char *end;    /* where enough jumps: leaves the loop   */
    char *next;   /* where skip jumps: starts the next round */
    int first_case; /* switch only: where its cases start in case_list */
    char *subject;     /* switch only: place of the tested expression */
    Type subject_type; /* switch only: its type */
} LoopLabels;

static LoopLabels loop_stack[MAX_LOOPS];
static int loop_count = 0;

static void loop_push(char *end, char *next)
{
    if (loop_count == MAX_LOOPS) {
        fprintf(stderr, "error: loops nested too deeply\n");
        exit(1);
    }
    loop_stack[loop_count].end = end;
    loop_stack[loop_count].next = next;
    loop_count++;
}

static void loop_pop(void)
{
    if (loop_count > 0)
        loop_count--;
}

/* The cases of the switch being parsed, in source order.
 * Read at the end of the switch to write the comparisons. */
#define MAX_CASES 200

typedef struct {
    char *value;   /* the case value as text, e.g. "1" */
    char *label;   /* where that case's body starts    */
} CaseEntry;

static CaseEntry case_list[MAX_CASES];
static int case_count = 0;

static void case_add(char *value, char *label)
{
    if (case_count == MAX_CASES) {
        fprintf(stderr, "error: too many cases\n");
        exit(1);
    }
    case_list[case_count].value = value;
    case_list[case_count].label = label;
    case_count++;
}

/* The comparisons at the bottom of a switch: for each saved case,
 * "if the subject equals its value, jump to its body". */
static void emit_case_tests(void)
{
    for (int i = loop_stack[loop_count - 1].first_case; i < case_count; i++) {
        char *t = new_temp();
        quad_emit("EQ", loop_stack[loop_count - 1].subject, case_list[i].value, t);
        quad_emit("JNZ", t, NULL, case_list[i].label);
    }
}

/* Conditions of if, while, until and for must be bool (R4.2). An operand of
 * type T_ERROR was already reported, so it causes no second message. */
static void check_condition(ExprAttr cond, const char *what, int line, int col)
{
    if (!type_is_error(cond.type) && cond.type.kind != T_BOOL)
        diag_error(D_SEMANTIC, line, col, "condition of '%s' must be bool, not %s",
                   what, type_name(cond.type));
}

%}

%locations

/* Copied into parser.tab.h too, so every file that includes it (lexer.l,
 * main.c, tokens.c) knows the types used in %union below. */
%code requires {
#include "types.h"
#include "symtab.h"
#include "classes.h"

typedef struct {
    char *step;   /* where the step starts */
    char *body;   /* where the body starts */
    char *end;    /* the loop's exit       */
} ForLabels;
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
%type <params> params_opt params
%type <sval> func_head ctor_head class_head
%type <ival> block_open                     /* section C (M3) */
%type <sval> start_while start_if if_then   /* section C (M3): quad labels */
%type <sval> start_repeat for_start start_switch default_stmt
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

/* M2 helpers for section B actions (T2.1/T2.4). */
%code {
/* Text of a literal as it appears in a quad (its "place"). */
static char *lit_int(long long v)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%lld", v);
    return xstrdup(buf);
}

/* Shortest text that reads back as the same double, always with a '.'
 * so it cannot be mistaken for an int: 2.5, 0.1, 3.0 */
static char *lit_float(double v)
{
    char buf[48];
    for (int prec = 1; prec <= 17; prec++)
    {
        snprintf(buf, sizeof buf, "%.*g", prec, v);
        if (strtod(buf, NULL) == v)
            break;
    }
    if (!strpbrk(buf, ".eEn")) /* n: inf/nan */
        strcat(buf, ".0");
    return xstrdup(buf);
}

/* 'a', '\n', '\'' ... (the escapes the lexer accepts) */
static char *lit_char(long long c)
{
    char buf[16];
    switch (c)
    {
    case '\n': return xstrdup("'\\n'");
    case '\t': return xstrdup("'\\t'");
    case '\r': return xstrdup("'\\r'");
    case '\0': return xstrdup("'\\0'");
    case '\\': return xstrdup("'\\\\'");
    case '\'': return xstrdup("'\\''");
    }
    if (c >= 32 && c < 127)
        snprintf(buf, sizeof buf, "'%c'", (int)c);
    else
        snprintf(buf, sizeof buf, "'\\x%02llX'", c & 0xFF);
    return xstrdup(buf);
}

/* "text" with its escapes kept as written */
static char *lit_string(const char *s)
{
    size_t n = strlen(s);
    char *out = xmalloc(n + 3);
    out[0] = '"';
    memcpy(out + 1, s, n);
    out[n + 1] = '"';
    out[n + 2] = '\0';
    return out;
}

/* ---- Expressions (T2.4) ----------------------------------------------
 * Every operator checks its operand types, reports "improper usage" (R4.2)
 * at the operator, and emits one quad into a new temp, e.g. ADD a, b, t1.
 *
 * One mistake, one message: an operand of type T_ERROR was already
 * reported, so it never causes a second message. A comparison or a logical
 * operator always gives bool (its type does not depend on the operands), so
 * the expression around it can still be checked; a bad arithmetic
 * operation gives T_ERROR. The quad is emitted even after an error; main.c
 * prints quads only for programs without lexical or syntax errors. */

typedef enum
{
    OP_ARITH,    /* + - * /   int/float -> int or float      */
    OP_MOD,      /* %         int, int -> int                */
    OP_RELATION, /* < > <= >= numbers or chars -> bool       */
    OP_EQUALITY, /* == !=     numbers or the same type -> bool */
    OP_LOGIC     /* && ||     bool, bool -> bool             */
} OpKind;

static bool is_kind(Type t, TypeKind k) { return t.kind == k; }

/* A literal's place is its text, and lit_int/lit_float write every zero
 * (0, 00, 0.000) in one of these two ways. */
static bool is_zero_literal(const char *place)
{
    return strcmp(place, "0") == 0 || strcmp(place, "0.0") == 0;
}

/* Extra check: `x / 0`, `x % 0`. Only a literal zero is caught, since values
 * are not computed at compile time. Skipped after a lexical error, because
 * the lexer hands over a bad number as a placeholder 0. */
static void check_zero_divisor(char op, const char *divisor, YYLTYPE at)
{
    if ((op == '/' || op == '%') && is_zero_literal(divisor) && diag_count(D_LEXICAL) == 0)
        diag_error(D_SEMANTIC, at.first_line, at.first_column, "%s by zero",
                   op == '/' ? "division" : "modulo");
}

static ExprAttr binary_op(const char *quad, const char *text, OpKind kind,
                          ExprAttr a, ExprAttr b, YYLTYPE at)
{
    Type x = a.type, y = b.type;
    bool numeric = type_is_numeric(x) && type_is_numeric(y);
    bool ok = false;
    Type result = type_make(T_BOOL);

    switch (kind)
    {
    case OP_ARITH:
        ok = numeric;
        result = !ok ? type_error()
                     : type_make(is_kind(x, T_FLOAT) || is_kind(y, T_FLOAT) ? T_FLOAT : T_INT);
        break;
    case OP_MOD:
        ok = is_kind(x, T_INT) && is_kind(y, T_INT);
        result = ok ? type_make(T_INT) : type_error();
        break;
    case OP_RELATION:
        ok = numeric || (is_kind(x, T_CHAR) && is_kind(y, T_CHAR));
        break;
    case OP_EQUALITY:
        ok = numeric || (type_equal(x, y) && !is_kind(x, T_VOID));
        break;
    case OP_LOGIC:
        ok = is_kind(x, T_BOOL) && is_kind(y, T_BOOL);
        break;
    }

    if (type_is_error(x) || type_is_error(y))
    {
        ok = true; /* already reported */
        if (kind == OP_ARITH || kind == OP_MOD)
            result = type_error(); /* int or float? unknown */
    }
    if (!ok)
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "improper use of '%s': operands are %s and %s",
                   text, type_name(x), type_name(y));
    else if (!type_is_error(result))
        check_zero_divisor(text[0], b.place, at);

    char *t = new_temp();
    quad_emit(quad, a.place, b.place, t);
    return expr_attr(result, t);
}

/* Unary '-' (NEG: int/float, keeps the type) and '!' (NOT: bool -> bool). */
static ExprAttr unary_op(const char *quad, const char *text, ExprAttr a, YYLTYPE at)
{
    bool is_not = text[0] == '!';
    bool ok = is_not ? is_kind(a.type, T_BOOL) : type_is_numeric(a.type);
    Type result = is_not ? type_make(T_BOOL) : a.type;

    if (type_is_error(a.type))
        ok = true; /* already reported; '-' keeps T_ERROR, '!' gives bool */
    else if (!ok)
    {
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "improper use of '%s': operand is %s", text, type_name(a.type));
        if (!is_not)
            result = type_error();
    }

    char *t = new_temp();
    quad_emit(quad, a.place, NULL, t);
    return expr_attr(result, t);
}

/* ---- Declarations (T2.3) ---------------------------------------------
 * Adds the name to the current scope: SYM_CONST for secretSauce, SYM_OBJECT
 * for a class type, SYM_VAR otherwise. Reports a redeclaration in the same
 * scope (R4.1). With an initializer: checks the type (int -> float is the
 * only conversion), emits ASSIGN value, , name and marks it initialized.
 * `at` is the position of the declared name.
 *
 * Done elsewhere by M4: an unknown class type (Banana b;) is reported by
 * check_class_type in `type : IDENT`, which gives T_ERROR so the initializer
 * adds no second message; declarations inside a class body go through
 * attr_declare (SYM_ATTR) instead of this function. */
static void declare(Type t, const char *name, YYLTYPE at, bool is_const,
                    const ExprAttr *init)
{
    SymKind kind = is_const ? SYM_CONST : (t.kind == T_CLASS ? SYM_OBJECT : SYM_VAR);
    Symbol *s = sym_insert(name, kind, t, at.first_line);

    if (s == NULL)
    {
        Symbol *old = sym_lookup_local(name);
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "'%s' is already declared in this scope (line %d)",
                   name, old ? old->line : 0);
    }

    if (init == NULL)
        return;

    if (!type_assignable(t, init->type))
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "cannot initialize '%s' of type %s with a value of type %s",
                   name, type_name(t), type_name(init->type));
    quad_emit("ASSIGN", init->place, NULL, name);
    if (s != NULL)
        s->initialized = true;
}

/* ---- Assignment (T2.5) -----------------------------------------------
 * lvalue : IDENT. The name must be declared (nearest scope outward) and
 * must be something that holds a value; a secretSauce constant cannot be
 * assigned. Each problem is reported once, at the name, and the LValue
 * gets T_ERROR so the assignment adds no second message. */
static LValue lvalue_name(char *name, YYLTYPE at)
{
    LValue lv = {type_error(), name, NULL, NULL};
    Symbol *s = sym_lookup(name);

    if (s == NULL)
    {
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "'%s' is not declared", name);
        return lv;
    }
    lv.sym = s;
    switch (s->kind)
    {
    case SYM_VAR:
    case SYM_PARAM:
    case SYM_OBJECT:
    case SYM_ATTR: /* a plain attribute name inside a method (M4) */
        lv.type = s->type;
        break;
    case SYM_CONST:
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "cannot assign to constant '%s' (declared with secretSauce at line %d)",
                   name, s->line);
        break;
    default: /* function, class, method, constructor */
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "cannot assign to '%s': it is not a variable", name);
        break;
    }
    return lv;
}

/* lvalue '=' expr: type check (int -> float only), then
 * ASSIGN value, , name   or, for a member,   SETF object, attr, value.
 * The target counts as initialized afterwards. `at` is the '=' position. */
static void assign(LValue lv, ExprAttr value, YYLTYPE at)
{
    if (!type_assignable(lv.type, value.type))
        diag_error(D_SEMANTIC, at.first_line, at.first_column,
                   "cannot assign a value of type %s to '%s' of type %s",
                   type_name(value.type), lv.name, type_name(lv.type));

    if (lv.object != NULL)
        quad_emit("SETF", lv.object, lv.name, value.place);
    else
        quad_emit("ASSIGN", value.place, NULL, lv.name);

    if (lv.sym != NULL)
        lv.sym->initialized = true;
}
}

%left  OR
%left  AND
%left  EQ NE
%left  '<' '>' LE GE
%left  '+' '-'
%left  '*' '/' '%'
%precedence UMINUS '!'

%destructor { func_abandon(); } func_head ctor_head
%destructor { class_abandon(); } class_head

%start program

// RULES BEGIN HERE

%%

    /* ======================================================================
    * SECTION A: CORE (owner: M2)
    * program top_item type prim_type decl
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
    | IDENT     { $$ = check_class_type($1, @1.first_line, @1.first_column); } /* class name: Point p; */
    ;

    prim_type
    : KW_INT    { $$ = type_make(T_INT); }
    | KW_FLOAT  { $$ = type_make(T_FLOAT); }
    | KW_BOOL   { $$ = type_make(T_BOOL); }
    | KW_CHAR   { $$ = type_make(T_CHAR); }
    | KW_STRING { $$ = type_make(T_STRING); }
    ;

    decl
    : type IDENT ';'                   { declare($1, $2, @2, false, NULL); }
    | type IDENT '=' expr ';'          { declare($1, $2, @2, false, &$4); }
    | KW_CONST type IDENT '=' expr ';' { declare($2, $3, @3, true, &$5); } /* constants need an initializer */
    | error ';' { yyerrok; }           /* M1 (T1.2): skip a broken declaration or statement */
    ;

    /* ======================================================================
    * SECTION B: EXPRESSIONS (owner: M2)
    * expr literal assignment lvalue
    * ====================================================================== */

    /* Each operator: type check + one quad into a new temp (helpers above).
     * @2 / @1 is the operator's position, used in error messages. */
    expr
    : expr OR expr  { $$ = binary_op("OR",  "||", OP_LOGIC,    $1, $3, @2); }
    | expr AND expr { $$ = binary_op("AND", "&&", OP_LOGIC,    $1, $3, @2); }
    | expr EQ expr  { $$ = binary_op("EQ",  "==", OP_EQUALITY, $1, $3, @2); }
    | expr NE expr  { $$ = binary_op("NE",  "!=", OP_EQUALITY, $1, $3, @2); }
    | expr '<' expr { $$ = binary_op("LT",  "<",  OP_RELATION, $1, $3, @2); }
    | expr '>' expr { $$ = binary_op("GT",  ">",  OP_RELATION, $1, $3, @2); }
    | expr LE expr  { $$ = binary_op("LE",  "<=", OP_RELATION, $1, $3, @2); }
    | expr GE expr  { $$ = binary_op("GE",  ">=", OP_RELATION, $1, $3, @2); }
    | expr '+' expr { $$ = binary_op("ADD", "+",  OP_ARITH,    $1, $3, @2); }
    | expr '-' expr { $$ = binary_op("SUB", "-",  OP_ARITH,    $1, $3, @2); }
    | expr '*' expr { $$ = binary_op("MUL", "*",  OP_ARITH,    $1, $3, @2); }
    | expr '/' expr { $$ = binary_op("DIV", "/",  OP_ARITH,    $1, $3, @2); }
    | expr '%' expr { $$ = binary_op("MOD", "%",  OP_MOD,      $1, $3, @2); }
    | '-' expr %prec UMINUS { $$ = unary_op("NEG", "-", $2, @1); }
    | '!' expr              { $$ = unary_op("NOT", "!", $2, @1); }
    | literal { $$ = $1; }
    | postfix { $$ = $1; }
    ;

    /* A literal needs no quad: its place is its own text, e.g. ASSIGN 5, , x */
    literal
    : INT_LIT    { $$ = expr_attr(type_make(T_INT),    lit_int($1)); }
    | FLOAT_LIT  { $$ = expr_attr(type_make(T_FLOAT),  lit_float($1)); }
    | CHAR_LIT   { $$ = expr_attr(type_make(T_CHAR),   lit_char($1)); }
    | STRING_LIT { $$ = expr_attr(type_make(T_STRING), lit_string($1)); }
    | BOOL_LIT   { $$ = expr_attr(type_make(T_BOOL),   xstrdup($1 ? "true" : "false")); }
    ;

    /* No ';' here: M3's for_stmt reuses assignment as the loop step. */
    assignment
    : lvalue '=' expr { assign($1, $3, @2); }
    | postfix '.' IDENT '=' expr
        { member_assign($1, $3, $5, @3.first_line, @3.first_column); }
    ;

    lvalue
    : IDENT { $$ = lvalue_name($1, @1); }
    ;

    /* ======================================================================
    * SECTION C: CONTROL FLOW AND BLOCKS (owner: M3)
    * statement block decls stmts if_stmt while_stmt repeat_stmt for_stmt
    * for_init switch_stmt cases case case_const case_body default_opt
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
    | KW_BREAK ';'
        {
    if (loop_count == 0) {
    diag_error(D_SEMANTIC, @1.first_line, @1.first_column, "'enough' used outside of a loop or switch");
    } else {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].end);
    }
    }
    | KW_CONTINUE ';' {
    if (loop_count == 0 || loop_stack[loop_count - 1].next == NULL) {
    diag_error(D_SEMANTIC, @1.first_line, @1.first_column, "'skip' used outside of a loop");
    } else {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].next);
    }
    }
    | KW_RETURN ';'      { func_return(NULL, @1.first_line, @1.first_column); }
    | KW_RETURN expr ';' { func_return(&$2, @2.first_line, @2.first_column); }
    ;

    // 1 = "I opened a scope", 0 = "I skipped".

    block_open
    : '{' {
    if (in_function_body) {
    in_function_body = false;
    $$ = 0;
    } else {
    scope_enter(SC_BLOCK, NULL);
    $$ = 1;
    }
    }
    ;

    block
    : block_open '}' // empty bloc
        {
    if ($1 == 1) {
    scope_exit();
    }
    }
    | block_open statementList '}' // StatementList
        {
    if ($1 == 1) {
    scope_exit();
    }
    }
    | block_open declList '}' // declare List
        {
    if ($1 == 1) {
    scope_exit();
    }
    }
    | block_open declList statementList '}' // declares before statements
        {
    if ($1 == 1) {
    scope_exit();
    }
    }
    | block_open error '}' /* M1 (T1.2): garbage up to the closing brace */
        {
    yyerrok;
    if ($1 == 1) {
    scope_exit();
    }
    }
    ;

    statementList
    : statement
    | statementList statement
    ;

    declList
    : decl
    | declList decl
    ;

    start_if
    : KW_IF '(' expr ')'
        {
    char* label = new_label();
    check_condition($3, "taste", @3.first_line, @3.first_column);
    quad_emit("JZ", $3.place, NULL, label);
    $$ = label;
    }
    | KW_IF '(' error ')' /* M1 (T1.2): bad condition; quads are off after a syntax error */
        {
    yyerrok;
    $$ = new_label();
    }
    ;

    if_then
    : start_if block
        {
    char* label = new_label();
    quad_emit("JMP", NULL, NULL, label);
    $<sval>$ = label;
    quad_emit("LABEL", NULL, NULL, $1);
    }
    ;

    if_stmt
    // if (expr) {....}
    : start_if block
        {
    quad_emit("LABEL", NULL, NULL, $1);
    }
    // if (expr) {....} else {...}
    | if_then
    KW_ELSE block
        {
    quad_emit("LABEL", NULL, NULL, $1);

    }
    // if (expr) {....} else if_statment (nesting)
    | if_then
    KW_ELSE
    if_stmt
        {
    quad_emit("LABEL", NULL, NULL, $1);

    }
    ;

    start_while
    : %empty {
    char* label = new_label();
    quad_emit("LABEL", NULL, NULL, label);
    $$ = label;
    }
    ;

    while_stmt
    : KW_WHILE start_while '(' expr ')'
        {
    char* label = new_label();
    check_condition($4, "knead", @4.first_line, @4.first_column);
    quad_emit("JZ", $4.place, NULL, label);
    $<sval>$ = label;
    loop_push( label, $2);
    }
    block
        {
    quad_emit("JMP", NULL, NULL, $2);
    quad_emit("LABEL", NULL, NULL, $<sval>6);
    loop_pop();
    }
    | KW_WHILE start_while '(' error ')' /* M1 (T1.2): bad condition */
        { yyerrok; loop_push(new_label(), $2); }
    block { loop_pop(); }
    ;

    // for nested while
    /*
    while_stmt ends with block.
    A block contains stmts,
    a stmts is made of statements,
    and while_stmt is one of the alternatives of statement
    */

    /*
    do {
    block
    }
    while (expr)
    */

    start_repeat
    : KW_REPEAT {
    char* label = new_label();
    char* repeat_end = new_label();
    char* repeat_next = new_label();
    loop_push(repeat_end,repeat_next);
    quad_emit("LABEL", NULL, NULL, label);
    $$ = label;
    }
    ;

    repeat_stmt
    : start_repeat
    block
        {
    quad_emit("LABEL", NULL, NULL, loop_stack[loop_count - 1].next);
    }
    KW_UNTIL '(' expr ')' ';' {
    check_condition($6, "until", @6.first_line, @6.first_column);
    quad_emit("JZ", $6.place, NULL, $1);
    quad_emit("LABEL", NULL, NULL, loop_stack[loop_count - 1].end);
    loop_pop();
    };

    /*
    for int i = 0 -> decl
    for i = 0 -> assignment
    i < 5 -> expression
    i = i + 1 -> assignment
    */

    for_scope
    : %empty { scope_enter(SC_BLOCK, NULL); }
    ;

    for_start
    : %empty {
    char* label = new_label();
    quad_emit("LABEL", NULL, NULL, label);
    $$ = label;
    };

    for_cond
    : expr ';' {
    $$.end = new_label();
    $$.body = new_label();
    $$.step = new_label();
    check_condition($1, "slice", @1.first_line, @1.first_column);
    quad_emit("JZ", $1.place, NULL, $$.end);
    quad_emit("JMP", NULL, NULL, $$.body);
    quad_emit("LABEL", NULL, NULL, $$.step );
    }

    for_init
    : assignment ';'
    | decl
    ;

    for_stmt
    : KW_FOR '(' for_scope for_init for_start for_cond assignment ')' {
    quad_emit("JMP", NULL, NULL, $5);
    quad_emit("LABEL", NULL, NULL, $6.body);
    loop_push($6.end, $6.step);
    } block {
    quad_emit("JMP", NULL, NULL, $6.step);
    quad_emit("LABEL", NULL, NULL, $6.end);
    loop_pop();
    scope_exit();
    }
    | KW_FOR '(' for_scope error ')' /* M1 (T1.2): bad loop header */
        { yyerrok; loop_push(new_label(), new_label()); }
    block { loop_pop(); scope_exit(); }
    ;

    /*
    * Case labels are literal constants only (like C and Java):
    * int, negative int, char, string, bool.
    * - No floats: a switch tests exact equality, which is unreliable
    *   for floating-point values (0.1 + 0.2 != 0.3).
    * - No variables, not even secretSauce constants: the parser cannot tell
    *   them apart from normal variables without a symbol table (Phase II).
    *   Constant labels also allow jump tables and duplicate-case detection.
    */
    case_const
    : INT_LIT     { $$ = expr_attr(type_make(T_INT),    lit_int($1)); }
    | CHAR_LIT    { $$ = expr_attr(type_make(T_CHAR),   lit_char($1)); }
    | STRING_LIT  { $$ = expr_attr(type_make(T_STRING), lit_string($1)); }
    | BOOL_LIT    { $$ = expr_attr(type_make(T_BOOL),   xstrdup($1 ? "true" : "false")); }
    | '-' INT_LIT { $$ = expr_attr(type_make(T_INT),    lit_int(-$2)); }
    ;

    // statement contains the break keyword
    // and break keyword is optional
    // case body could be empty also
    case_body
    : statementList
    | %empty
    ;

    case
    : KW_CASE case_const ':' {
    char *label = new_label();
    quad_emit("LABEL", NULL, NULL, label);
    Type subject = loop_stack[loop_count - 1].subject_type;
    if (!type_is_error(subject) && !type_equal(subject, $2.type))
        diag_error(D_SEMANTIC, @2.first_line, @2.first_column,
                   "case %s is %s but the menu tests %s",
                   $2.place, type_name($2.type), type_name(subject));
    /* duplicate check: only this switch's cases, before adding the new one */
    for (int i = loop_stack[loop_count - 1].first_case; i < case_count; i++) {
        if (strcmp(case_list[i].value, $2.place) == 0) {
            diag_error(D_SEMANTIC, @2.first_line, @2.first_column, "duplicate case %s", $2.place);
            break;
        }
    }
    case_add($2.place, label);
    }case_body
    ;

    default_stmt
    : KW_DEFAULT ':' {
    char *default_label = new_label();
    quad_emit("LABEL", NULL, NULL, default_label);
    $<sval>$ = default_label;
    } case_body {
    $$ = $<sval>3;
    }
    ;

    caseList
    : case
    | caseList case
    ;

    /*
    menu (x) { }                         ← rejected
    menu (x) { houseSpecial: y = 1; }    ← rejected (default only, no cases)

    checked this both, but C and Java allow it.
    But since it is not reasonable code or has no meaning,
    so it is useful for me to not allow it.
    */

    start_switch
    : KW_SWITCH '(' expr ')'
        {
    char* test_label = new_label(); // test against each case
    char* end_label = new_label();
    quad_emit("JMP", NULL, NULL, test_label);
    $$ = test_label;

    // handle switch in a loop
    if (loop_count == 0) {
    loop_push(end_label, NULL);
    } else {
    loop_push(end_label, loop_stack[loop_count - 1].next);
    }
    /* after the push, so the top box is this switch's own */
    loop_stack[loop_count - 1].first_case = case_count;
    loop_stack[loop_count - 1].subject = $3.place;
    loop_stack[loop_count - 1].subject_type = $3.type;

    }
    | KW_SWITCH '(' error ')' /* M1 (T1.2): bad subject */
        {
    yyerrok;
    $$ = new_label();
    loop_push(new_label(), loop_count == 0 ? NULL : loop_stack[loop_count - 1].next);
    loop_stack[loop_count - 1].first_case = case_count;
    loop_stack[loop_count - 1].subject = "?";
    loop_stack[loop_count - 1].subject_type = type_error();
    }
    ;

    switch_stmt
    : start_switch '{' caseList '}' {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].end);
    quad_emit("LABEL", NULL, NULL, $1);

    emit_case_tests();
    case_count = loop_stack[loop_count - 1].first_case;

    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].end);
    quad_emit("LABEL", NULL, NULL,  loop_stack[loop_count - 1].end);
    loop_pop();
    }
    | start_switch '{' caseList default_stmt '}' {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].end);
    quad_emit("LABEL", NULL, NULL, $1);

    emit_case_tests();
    case_count = loop_stack[loop_count - 1].first_case;

    quad_emit("JMP", NULL, NULL, $4);
    quad_emit("LABEL", NULL, NULL,  loop_stack[loop_count - 1].end);
    loop_pop();
    }
    | start_switch '{' error '}' /* M1 (T1.2): garbage among the cases */
        {
    yyerrok;
    case_count = loop_stack[loop_count - 1].first_case;
    loop_pop();
    }
    ;


    /* ======================================================================
    * SECTION D: FUNCTIONS, CLASSES AND OBJECTS (owner: M4)
    * func_def func_head params_opt params call args_opt args postfix
    * class_def class_head members_opt member attr_def ctor_def ctor_head
    * ====================================================================== */

    func_def
    : func_head block { func_end($1); }
    ;

    func_head
    : type IDENT '(' params_opt ')'
        { $$ = func_begin($1, $2, $4, @2.first_line, @2.first_column); }
    | KW_VOID IDENT '(' params_opt ')'
        { $$ = func_begin(type_make(T_VOID), $2, $4, @2.first_line, @2.first_column); }
    /* M1 (T1.2): bad parameter list; the body is still parsed */
    | type IDENT '(' error ')'
        { yyerrok; $$ = func_begin($1, $2, paramlist_new(), @2.first_line, @2.first_column); }
    | KW_VOID IDENT '(' error ')'
        { yyerrok; $$ = func_begin(type_make(T_VOID), $2, paramlist_new(), @2.first_line, @2.first_column); }
    ;

    params_opt
    : %empty  { $$ = paramlist_new(); }
    | KW_VOID { $$ = paramlist_new(); }
    | params  { $$ = $1; }
    ;

    params
    : type IDENT
        { $$ = paramlist_append(paramlist_new(), $1, $2, @2.first_line, @2.first_column); }
    | params ',' type IDENT
        { $$ = paramlist_append($1, $3, $4, @4.first_line, @4.first_column); }
    ;

    /* Plain calls: M1 (T1.9), see function_call() in calls.h. Method calls: M4. */
    call
    : IDENT '(' args_opt ')'               { $$ = function_call($1, $3, @1.first_line, @1.first_column); }
    | postfix '.' IDENT '(' args_opt ')'   { $$ = method_call($1, $3, $5, @3.first_line, @3.first_column); }
    ;

    /* The arguments in order, as an ArgList of {type, place}. Complete. */
    args_opt
    : %empty { $$ = arglist_new(); }
    | args   { $$ = $1; }
    ;

    args
    : expr          { $$ = arglist_append(arglist_new(), $1); }
    | args ',' expr { $$ = arglist_append($1, $3); }
    ;

    postfix
    : IDENT                         { $$ = name_value($1, @1.first_line, @1.first_column); }
    | KW_THIS                       { $$ = this_value(@1.first_line, @1.first_column); }
    | call                          { $$ = call_as_value($1, @1.first_line, @1.first_column); } /* M1 (T1.9): void call used as a value */
    | postfix '.' IDENT             { $$ = member_read($1, $3, @3.first_line, @3.first_column); }
    | KW_NEW IDENT '(' args_opt ')' { $$ = object_new($2, $4, @2.first_line, @2.first_column); }
    | '(' expr ')'                  { $$ = $2; }
    ;

    class_def
    : class_head members_opt '}'       { class_end($1); }
    | class_head members_opt error '}' { yyerrok; class_end($1); } /* M1 (T1.2) */
    ;

    class_head
    : KW_CLASS IDENT '{' { $$ = class_begin($2, @2.first_line, @2.first_column); }
    ;

    members_opt
    : %empty
    | members_opt member
    ;

    member
    : attr_def
    | func_def
    | ctor_def
    ;

    attr_def
    : type IDENT ';'
        { attr_declare($1, $2, false, NULL, @2.first_line, @2.first_column); }
    | type IDENT '=' expr ';'
        { attr_declare($1, $2, false, &$4, @2.first_line, @2.first_column); }
    | KW_CONST type IDENT '=' expr ';'
        { attr_declare($2, $3, true, &$5, @3.first_line, @3.first_column); }
    | error ';' { yyerrok; } /* M1 (T1.2): skip a broken attribute */
    ;

    ctor_def
    : ctor_head block { func_end($1); }
    ;

    ctor_head
    : IDENT '(' params_opt ')'
        { $$ = ctor_begin($1, $3, @1.first_line, @1.first_column); }
    | IDENT '(' error ')' /* M1 (T1.2): bad parameter list */
        { yyerrok; $$ = ctor_begin($1, paramlist_new(), @1.first_line, @1.first_column); }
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
            int len = (int)strlen(yytext);
            if (bad == YYSYMBOL_IDENT)
                n += snprintf(msg + n, sizeof msg - (size_t)n, " '%.*s%s'",
                              LEXEME_MAX, yytext, len > LEXEME_MAX ? "..." : "");
            else
                n += snprintf(msg + n, sizeof msg - (size_t)n, " %.*s%s",
                              LEXEME_MAX, yytext, len > LEXEME_MAX ? "..." : "");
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
    diag_error(D_SYNTAX, yylloc.first_line, yylloc.first_column, "%s", msg);
}
