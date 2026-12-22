/* expr.c - see expr.h (owner: M2). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "diag.h"
#include "expr.h"
#include "memoryAllocation.h"
#include "quad.h"
#include "symtab.h"

/* ---- Literals ---- */

ExprAttr literal_int(long long v)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%lld", v);
    return expr_attr(type_make(T_INT), xstrdup(buf));
}

/* Shortest text that reads back as the same double, always with a '.'
 * so it cannot be mistaken for an int: 2.5, 0.1, 3.0 */
ExprAttr literal_float(double v)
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
    return expr_attr(type_make(T_FLOAT), xstrdup(buf));
}

/* 'a', '\n', '\'' ... (the escapes the lexer accepts) */
static char *char_text(long long c)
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

ExprAttr literal_char(long long c)
{
    return expr_attr(type_make(T_CHAR), char_text(c));
}

ExprAttr literal_string(const char *s)
{
    size_t n = strlen(s);
    char *text = xmalloc(n + 3);
    text[0] = '"';
    memcpy(text + 1, s, n);
    text[n + 1] = '"';
    text[n + 2] = '\0';
    return expr_attr(type_make(T_STRING), text);
}

ExprAttr literal_bool(bool v)
{
    return expr_attr(type_make(T_BOOL), xstrdup(v ? "true" : "false"));
}

/* ---- Operators (T2.4) ---- */

static bool is_kind(Type t, TypeKind k) { return t.kind == k; }

/* A literal's place is its text, and literal_int/literal_float write every zero
 * (0, 00, 0.000) in one of these two ways. */
static bool is_zero_literal(const char *place)
{
    return strcmp(place, "0") == 0 || strcmp(place, "0.0") == 0;
}

/* A literal zero, with any number of minus signs: 0, -0, -(-0.0) */
static bool is_zero(ExprAttr e)
{
    return e.negated_zero || is_zero_literal(e.place);
}

/* Extra check: `x / 0`, `x % -0`. Only a literal zero is caught, since values
 * are not computed at compile time. Skipped after a lexical error, because
 * the lexer hands over a bad number as a placeholder 0. */
static void check_zero_divisor(char op, ExprAttr divisor, int line, int col)
{
    if ((op == '/' || op == '%') && is_zero(divisor) && diag_count(D_LEXICAL) == 0)
        diag_error(D_SEMANTIC, line, col, "%s by zero",
                   op == '/' ? "division" : "modulo");
}

ExprAttr binary_op(const char *quad, const char *text, OpKind kind,
                   ExprAttr a, ExprAttr b, int line, int col)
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
        diag_error(D_SEMANTIC, line, col,
                   "improper use of '%s': operands are %s and %s",
                   text, type_name(x), type_name(y));
    else if (!type_is_error(result))
        check_zero_divisor(text[0], b, line, col);

    char *t = new_temp();
    quad_emit(quad, a.place, b.place, t);
    return expr_attr(result, t);
}

/* Unary '-' (NEG: int/float, keeps the type) and '!' (NOT: bool -> bool). */
ExprAttr unary_op(const char *quad, const char *text, ExprAttr a, int line, int col)
{
    bool is_not = text[0] == '!';
    bool ok = is_not ? is_kind(a.type, T_BOOL) : type_is_numeric(a.type);
    Type result = is_not ? type_make(T_BOOL) : a.type;

    if (type_is_error(a.type))
        ok = true; /* already reported; '-' keeps T_ERROR, '!' gives bool */
    else if (!ok)
    {
        diag_error(D_SEMANTIC, line, col,
                   "improper use of '%s': operand is %s", text, type_name(a.type));
        if (!is_not)
            result = type_error();
    }

    char *t = new_temp();
    quad_emit(quad, a.place, NULL, t);
    ExprAttr value = expr_attr(result, t);
    value.negated_zero = !is_not && is_zero(a);
    return value;
}

/* ---- Declarations (T2.3) ----
 * Reports a redeclaration in the same scope (R4.1). With an initializer:
 * checks the type (int -> float is the only conversion), emits
 * ASSIGN value, , name and marks the name initialized. */
void declare_variable(Type t, const char *name, bool is_const, const ExprAttr *init,
                      int line, int col)
{
    SymKind kind = is_const ? SYM_CONST : (t.kind == T_CLASS ? SYM_OBJECT : SYM_VAR);
    Symbol *s = sym_insert(name, kind, t, line);

    if (s == NULL)
    {
        Symbol *old = sym_lookup_local(name);
        diag_error(D_SEMANTIC, line, col,
                   "'%s' is already declared in this scope (line %d)",
                   name, old ? old->line : 0);
    }

    if (init == NULL)
        return;

    if (!type_assignable(t, init->type))
        diag_error(D_SEMANTIC, line, col,
                   "cannot initialize '%s' of type %s with a value of type %s",
                   name, type_name(t), type_name(init->type));
    quad_emit("ASSIGN", init->place, NULL, s != NULL ? s->place : name);
    if (s != NULL)
        s->initialized = true;
}

/* ---- Assignment (T2.5) ---- */

LValue lvalue_name(char *name, int line, int col)
{
    LValue lv = {type_error(), name, NULL, NULL};
    Symbol *s = sym_lookup(name);

    if (s == NULL)
    {
        diag_error(D_SEMANTIC, line, col,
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
        diag_error(D_SEMANTIC, line, col,
                   "cannot assign to constant '%s' (declared with secretSauce at line %d)",
                   name, s->line);
        break;
    default: /* function, class, method, constructor */
        diag_error(D_SEMANTIC, line, col,
                   "cannot assign to '%s': it is not a variable", name);
        break;
    }
    return lv;
}

/* lvalue '=' expr: type check (int -> float only), then
 * ASSIGN value, , name   or, for a member,   SETF object, attr, value.
 * The target counts as initialized afterwards. */
void assign(LValue lv, ExprAttr value, int line, int col)
{
    if (!type_assignable(lv.type, value.type))
        diag_error(D_SEMANTIC, line, col,
                   "cannot assign a value of type %s to '%s' of type %s",
                   type_name(value.type), lv.name, type_name(lv.type));

    if (lv.object != NULL)
        quad_emit("SETF", lv.object, lv.name, value.place);
    else
        quad_emit("ASSIGN", value.place, NULL, lv.sym != NULL ? lv.sym->place : lv.name);

    if (lv.sym != NULL)
        lv.sym->initialized = true;
}
