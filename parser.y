/* ======================================================================
 * parser.y - Pizza language parser
 *
 * SECTION 0: TOKEN CONTRACT (owner: M1, step M1-2)
 * Frozen by Phase1-Work-Division.md §4.2. Changing anything in this
 * section requires telling all four members.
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
#include "quad_tmp.h"   /* TODO(M2): use "quad.h" */

int  yylex(void);
void yyerror(const char *msg);

/* Stack of the loops we are currently inside, innermost on top.
 * enough (break) and skip (continue) read the top entry. */
#define MAX_LOOPS 100

typedef struct {
    char *end;    /* where enough jumps: leaves the loop   */
    char *next;   /* where skip jumps: starts the next round */
    int first_case; /* switch only: where its cases start in case_list */
} LoopLabels;

static LoopLabels loop_stack[MAX_LOOPS];
static int loop_count = 0;

static void loop_push(char *end, char *next)
{
    if (loop_count == MAX_LOOPS) {
        fprintf(stderr, "error: loops nested too deeply\n");   /* TODO(M1): diag_error */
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

/* A number as text, for use as a quad operand. strdup makes a copy that
 * outlives this function; buf itself disappears on return. */
static char *int_to_text(int n)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%d", n);
    return strdup(buf);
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
        fprintf(stderr, "error: too many cases\n");   // TODO(M1): diag_error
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
        quad_emit("EQ", "C", case_list[i].value, t);   /* TODO(M2): replace "C" with the switch's expr */
        quad_emit("JNZ", t, NULL, case_list[i].label);
    }
}

%}

%locations

%code requires {
    typedef struct {
        char *step;   /* L2: where the step starts */
        char *body;   /* L3: where the body starts */
        char *end;    /* L4: the loop's exit       */
    } ForLabels;
}

%union {
    char      *sval;    /* IDENT name; STRING_LIT text without quotes (escapes kept) */
    long long  ival;    /* INT_LIT value; CHAR_LIT code; BOOL_LIT 1/0 */
    double     fval;    /* FLOAT_LIT value */
    ForLabels flabels;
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

%type <ival> block_open
%type <sval> start_while
%type <sval> start_if
%type <sval> start_switch
%type <sval> if_then
%type <sval> start_repeat
%type <sval>    for_start
%type <sval> case_const
%type <sval> default_stmt
%type <flabels> for_cond


/* Multi-character operators. Single characters are returned as themselves:
 *   + - * / % < > ! = ( ) { } ; , : .                                     */
%token EQ NE LE GE AND OR



/* ======================== END OF SECTION 0 (M1) ======================== */

/* ======================================================================
 * PARSER SETTINGS AND PRECEDENCE (owner: M2, step M2-3)
 * Lowest precedence first. Unary minus and '!' bind tightest.
 * ====================================================================== */

%define parse.error verbose

%left  OR
%left  AND
%left  EQ NE
%left  '<' '>' LE GE
%left  '+' '-'
%left  '*' '/' '%'
%precedence UMINUS '!'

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
    ;

    type
    : prim_type
    | IDENT /* class name: Point p; */
    ;

    prim_type
    : KW_INT
    | KW_FLOAT
    | KW_BOOL
    | KW_CHAR
    | KW_STRING
    ;

    decl
    : type IDENT ';'
    | type IDENT '=' expr ';'
    | KW_CONST type IDENT '=' expr ';' /* constants need an initializer */
    ;

    /* ======================================================================
    * SECTION B: EXPRESSIONS (owner: M2)
    * expr literal assignment lvalue
    * ====================================================================== */

    expr
    : expr OR expr
    | expr AND expr
    | expr EQ expr
    | expr NE expr
    | expr '<' expr
    | expr '>' expr
    | expr LE expr
    | expr GE expr
    | expr '+' expr
    | expr '-' expr
    | expr '*' expr
    | expr '/' expr
    | expr '%' expr
    | '-' expr %prec UMINUS
    | '!' expr
    | literal
    | postfix
    ;

    literal
    : INT_LIT
    | FLOAT_LIT
    | CHAR_LIT
    | STRING_LIT
    | BOOL_LIT
    ;

    /* No ';' here: M3's for_stmt reuses assignment as the loop step. */
    assignment
    : lvalue '=' expr
    ;

    lvalue
    : IDENT
    | postfix '.' IDENT /* obj.attr = ... (needs M4's real postfix) */
    ;

    /* ======================================================================
    * SECTION C: CONTROL FLOW AND BLOCKS (owner: M3)
    * statement block decls stmts if_stmt while_stmt repeat_stmt for_stmt
    * for_init switch_stmt cases case case_const case_body default_opt
    *
    * STUBS written by M2-1 so the file builds. M3 replaces them.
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
    fprintf(stderr, "error: enough is called outside of a loop\n");   /* TODO(M1): diag_error(SEMANTIC, @1.first_line, @1.first_column, ...) */
    } else {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].end);
    }
    }
    | KW_CONTINUE ';' {
    if (loop_count == 0 || loop_stack[loop_count - 1].next == NULL) {
    fprintf(stderr, "error: skip is called outside of a loop\n");   /* TODO(M1): diag_error(SEMANTIC, @1.first_line, @1.first_column, ...) */
    } else {
    quad_emit("JMP", NULL, NULL, loop_stack[loop_count - 1].next);
    }
    }
    | KW_RETURN ';'
    | KW_RETURN expr ';'
    ;

    // 1 = "I opened a scope", 0 = "I skipped".

    block_open
    : '{' {
    if (in_function_body) {   /* TODO(M4): M4's function rules must set this flag */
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
    quad_emit("JZ", "C", NULL, label);   /* TODO(M2): replace "C" with the result of expr ($3) */
    $$ = label;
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
    quad_emit("JZ", "T1", NULL, label);   /* TODO(M2): replace "T1" with the result of expr ($4) */
    $<sval>$ = label;
    loop_push( label, $2);
    }
    block
        {
    quad_emit("JMP", NULL, NULL, $2);
    quad_emit("LABEL", NULL, NULL, $<sval>6);
    loop_pop();
    }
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
    quad_emit("JZ", "C", NULL, $1);   /* TODO(M2): replace "C" with the result of expr ($6) */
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
    quad_emit("JZ", "C", NULL, $$.end);   /* TODO(M2): replace "C" with the result of expr ($1) */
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
    /* TODO(M2): write char and string literals in quads the same way M2's expr does.
    * For now a char is its number ('a' -> 97) and a string has no quotes. */
    case_const
    : INT_LIT { $$ = int_to_text($1); }
    | CHAR_LIT { $$ = int_to_text($1); }
    | STRING_LIT
    | BOOL_LIT { $$ = int_to_text($1); }
    | '-' INT_LIT { $$ = int_to_text(-$2); }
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
    /* duplicate check: only this switch's cases, before adding the new one */
    for (int i = loop_stack[loop_count - 1].first_case; i < case_count; i++) {
        if (strcmp(case_list[i].value, $2) == 0) {
            fprintf(stderr, "error: line %d: duplicate case '%s'\n", @2.first_line, $2);   /* TODO(M1): diag_error */
            break;
        }
    }
    case_add($2, label);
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

    }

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
    ;


    /* ======================================================================
    * SECTION D: FUNCTIONS, CLASSES AND OBJECTS (owner: M4)
    * func_def params_opt params param call args_opt args postfix
    * class_def members_opt member ctor_def
    * ====================================================================== */

    func_def
    : type IDENT '(' params_opt ')' block
    | KW_VOID IDENT '(' params_opt ')' block
    ;

    params_opt
    : %empty
    | KW_VOID
    | params
    ;

    params
    : param
    | params ',' param
    ;

    param
    : type IDENT
    ;

    call
    : IDENT '(' args_opt ')'
    | postfix '.' IDENT '(' args_opt ')'
    ;

    args_opt
    : %empty
    | args
    ;

    args
    : expr
    | args ',' expr
    ;

    postfix
    : IDENT
    | KW_THIS
    | call
    | postfix '.' IDENT
    | KW_NEW IDENT '(' args_opt ')'
    | '(' expr ')'
    ;

    class_def
    : KW_CLASS IDENT '{' members_opt '}'
    ;

    members_opt
    : %empty
    | members_opt member
    ;

    member
    : decl
    | func_def
    | ctor_def
    ;

    ctor_def
    : IDENT '(' params_opt ')' block
    ;

%%

    void yyerror(const char *msg)
        {
    fprintf(stderr, "Syntax error at line %d, column %d: %s\n",
    yylloc.first_line, yylloc.first_column, msg);
    }
