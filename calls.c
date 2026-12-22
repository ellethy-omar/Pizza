/* calls.c - see calls.h (owner: M1, task T1.9). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calls.h"
#include "diag.h"
#include "quad.h"

/* "function 'add'", "method 'sum'", "constructor 'Point'" */
static void describe(const Symbol *s, char *buf, size_t size)
{
    const char *what = s->kind == SYM_METHOD ? "method"
                     : s->kind == SYM_CTOR   ? "constructor"
                                             : "function";
    snprintf(buf, size, "%s '%s'", what, s->name);
}

bool check_call_args(const Symbol *callee, const ArgList *args, int line, int col)
{
    if (callee == NULL)
        return false;

    if (callee->kind != SYM_FUNC && callee->kind != SYM_METHOD && callee->kind != SYM_CTOR)
    {
        diag_error(D_SEMANTIC, line, col, "'%s' is not a function or method", callee->name);
        return false;
    }

    char who[160];
    describe(callee, who, sizeof who);

    int given = args ? args->count : 0;
    int wanted = callee->param_count;
    if (given != wanted)
    {
        diag_error(D_SEMANTIC, line, col, "%s expects %d argument%s, but %d %s given",
                   who, wanted, wanted == 1 ? "" : "s", given, given == 1 ? "was" : "were");
        return false;
    }

    bool ok = true;
    for (int i = 0; i < given; i++)
    {
        Type want = callee->param_type[i];
        Type got = args->items[i].type;
        if (!type_assignable(want, got))
        {
            diag_error(D_SEMANTIC, line, col, "argument %d of %s: expected %s, got %s",
                       i + 1, who, type_name(want), type_name(got));
            ok = false;
        }
    }
    return ok;
}

static char *copy_str(const char *s)
{
    size_t n = strlen(s) + 1;
    char *c = malloc(n);
    if (c == NULL)
    {
        fprintf(stderr, "calls: out of memory\n");
        exit(2);
    }
    return memcpy(c, s, n);
}

ExprAttr emit_call(const char *name, const char *self, const ArgList *args, Type ret)
{
    int n = 0;
    if (self != NULL)
    {
        quad_emit("PARAM", self, NULL, NULL);
        n++;
    }
    for (int i = 0; args != NULL && i < args->count; i++)
    {
        quad_emit("PARAM", args->items[i].place, NULL, NULL);
        n++;
    }

    char count[16];
    snprintf(count, sizeof count, "%d", n);

    if (ret.kind == T_VOID)
    {
        quad_emit("CALL", name, count, NULL);
        return expr_attr(ret, copy_str(""));
    }
    char *t = new_temp();
    quad_emit("CALL", name, count, t);
    return expr_attr(ret, t);
}

ExprAttr call_as_value(ExprAttr call, int line, int col)
{
    if (call.type.kind != T_VOID)
        return call;
    
    diag_error(D_SEMANTIC, line, col,
               "the call returns no value ('empty') but is used as a value");

    return expr_error();
}

ExprAttr function_call(const char *name, const ArgList *args, int line, int col)
{
    Symbol *f = sym_lookup(name);
    if (f == NULL)
    {
        diag_error(D_SEMANTIC, line, col, "function '%s' is not declared", name);
        return expr_error();
    }
    f->used = true;  /* even a wrong use is a use: no extra "never used" warning */
    if (f->kind == SYM_METHOD)
    {
        diag_error(D_SEMANTIC, line, col,
                   "method '%s' must be called through an object, as my.%s(...)", name, name);
        return expr_error();
    }
    if (f->kind != SYM_FUNC)
    {
        check_call_args(f, args, line, col); /* reports "not a function or method" */
        return expr_error();
    }

    if (diag_count(D_SYNTAX) == 0)
        check_call_args(f, args, line, col);
    return emit_call(f->name, NULL, args, f->type);
}
