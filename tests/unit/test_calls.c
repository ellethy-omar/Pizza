/* Unit tests for calls.c (M1, T1.9). Run with `make unit`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calls.h"
#include "diag.h"
#include "quad.h"

static int passed = 0, failed = 0;

#define CHECK(cond, msg)                                 \
    do                                                   \
    {                                                    \
        if (cond)                                        \
            passed++;                                    \
        else                                             \
        {                                                \
            failed++;                                    \
            printf("FAIL line %d: %s\n", __LINE__, msg); \
        }                                                \
    } while (0)

/* Text printed by quad_print or diag_print (static buffer). */
static const char *capture(int quads)
{
    static char buf[4096];
    FILE *f = tmpfile();
    if (f == NULL)
    {
        perror("tmpfile");
        exit(2);
    }
    if (quads)
        quad_print(f);
    else
        diag_print(f);
    rewind(f);
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static ArgList *args2(Type a, const char *pa, Type b, const char *pb)
{
    ArgList *l = arglist_new();
    arglist_append(l, expr_attr(a, (char *)pa));
    arglist_append(l, expr_attr(b, (char *)pb));
    return l;
}

/* A callable symbol with the given parameter types, as M4 will build it. */
static Symbol *callable(const char *name, SymKind k, Type ret, int n, const Type *params)
{
    Symbol *s = sym_insert(name, k, ret, 1);
    s->param_count = n;
    s->param_type = malloc(sizeof(Type) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++)
        s->param_type[i] = params[i];
    return s;
}

int main(void)
{
    Type I = type_make(T_INT), F = type_make(T_FLOAT), S = type_make(T_STRING);
    Type V = type_make(T_VOID), E = type_error();

    Type p_add[] = {I, F};
    Symbol *add = callable("add", SYM_FUNC, I, 2, p_add);
    Symbol *hello = callable("hello", SYM_FUNC, V, 0, NULL);
    Type p_sum[] = {I};
    Symbol *sum = callable("sum", SYM_METHOD, I, 1, p_sum);
    Symbol *x = sym_insert("x", SYM_VAR, I, 2);

    /* ---- check_call_args ---- */
    CHECK(check_call_args(add, args2(I, "a", F, "2.5"), 5, 1), "exact types");
    CHECK(check_call_args(add, args2(I, "1", I, "2"), 5, 1), "int -> float allowed");
    CHECK(check_call_args(add, args2(E, "?", E, "?"), 5, 1), "T_ERROR matches all");
    CHECK(check_call_args(hello, NULL, 5, 1), "no arguments, args NULL");
    CHECK(check_call_args(hello, arglist_new(), 5, 1), "no arguments, empty list");
    CHECK(diag_error_total() == 0, "correct calls report nothing");

    ArgList *one = arglist_append(arglist_new(), expr_attr(I, "1"));
    CHECK(!check_call_args(add, one, 7, 3), "too few arguments");
    CHECK(diag_error_total() == 1, "too few: exactly one error");
    CHECK(strcmp(capture(0), "Semantic error at line 7, column 3: "
                             "function 'add' expects 2 arguments, but 1 was given\n") == 0,
          "too few: message");

    diag_reset();
    CHECK(!check_call_args(add, args2(S, "\"hi\"", F, "1.0"), 8, 3), "string for int");
    CHECK(diag_error_total() == 1, "one bad argument: exactly one error");
    CHECK(strcmp(capture(0), "Semantic error at line 8, column 3: "
                             "argument 1 of function 'add': expected mozzarella, got dough\n") == 0,
          "bad argument: message");

    diag_reset();
    CHECK(!check_call_args(add, args2(F, "1.5", V, ""), 9, 1), "float for int, void for float");
    CHECK(diag_error_total() == 2, "two bad arguments: two errors");

    diag_reset();
    CHECK(!check_call_args(sum, args2(I, "1", I, "2"), 10, 1), "method, too many");
    CHECK(strstr(capture(0), "method 'sum' expects 1 argument, but 2 were given") != NULL,
          "method: message names the method");

    diag_reset();
    CHECK(!check_call_args(x, NULL, 11, 1), "variable is not callable");
    CHECK(strstr(capture(0), "'x' is not a function or method") != NULL, "not callable: message");

    diag_reset();
    CHECK(!check_call_args(NULL, NULL, 12, 1) && diag_error_total() == 0,
          "NULL callee: false, no message");

    /* ---- emit_call ---- */
    quad_reset();
    ExprAttr r = emit_call("add", NULL, args2(I, "a", F, "2.5"), I);
    CHECK(r.type.kind == T_INT && strcmp(r.place, "t1") == 0, "value in a new temp");
    CHECK(strcmp(capture(1), "PARAM    a\nPARAM    2.5\nCALL     add, 2, t1\n") == 0,
          "plain call quads");

    quad_reset();
    r = emit_call("hello", NULL, NULL, V);
    CHECK(r.type.kind == T_VOID && strcmp(r.place, "") == 0, "void call has no temp");
    CHECK(strcmp(capture(1), "CALL     hello, 0\n") == 0, "void call quads");

    quad_reset();
    r = emit_call("Point.sum", "p", one, I);
    CHECK(strcmp(capture(1), "PARAM    p\nPARAM    1\nCALL     Point.sum, 2, t1\n") == 0,
          "method call: object first, counted in n");

    /* ---- call_as_value ---- */
    diag_reset();
    ExprAttr v = call_as_value(expr_attr(I, "t1"), 20, 5);
    CHECK(v.type.kind == T_INT && strcmp(v.place, "t1") == 0 && diag_error_total() == 0,
          "a call with a value passes through");
    v = call_as_value(expr_attr(E, "?"), 20, 5);
    CHECK(v.type.kind == T_ERROR && diag_error_total() == 0, "T_ERROR call: no new error");
    v = call_as_value(expr_attr(V, ""), 21, 9);
    CHECK(v.type.kind == T_ERROR, "void call becomes T_ERROR");
    CHECK(strcmp(capture(0), "Semantic error at line 21, column 9: "
                             "the call returns no value ('empty') but is used as a value\n") == 0,
          "void call: exactly one error, with message");

    /* ---- function_call (plain calls f(a, b)) ---- */
    diag_reset();
    quad_reset();
    ExprAttr c = function_call("add", args2(I, "a", I, "1"), 30, 1);
    CHECK(c.type.kind == T_INT && strcmp(c.place, "t1") == 0 && diag_error_total() == 0,
          "correct call: return type, new temp, no error");
    CHECK(add->used, "a called function is marked used");
    CHECK(strcmp(capture(1), "PARAM    a\nPARAM    1\nCALL     add, 2, t1\n") == 0,
          "correct call: quads");

    diag_reset();
    c = function_call("nope", NULL, 31, 3);
    CHECK(c.type.kind == T_ERROR, "undeclared: T_ERROR");
    CHECK(strcmp(capture(0), "Semantic error at line 31, column 3: "
                             "function 'nope' is not declared\n") == 0,
          "undeclared: one error");

    diag_reset();
    c = function_call("add", NULL, 32, 1);
    CHECK(c.type.kind == T_INT && diag_error_total() == 1,
          "wrong count: one error, value keeps the return type");

    diag_reset();
    x->used = false;
    c = function_call("x", NULL, 33, 1);
    CHECK(c.type.kind == T_ERROR && diag_error_total() == 1 && x->used,
          "variable called: one error, and no later 'never used' warning");

    diag_reset();
    c = function_call("sum", one, 34, 1);
    CHECK(c.type.kind == T_ERROR && strstr(capture(0), "my.sum(...)") != NULL,
          "method called without an object: one error naming my.sum");

    printf("calls: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
