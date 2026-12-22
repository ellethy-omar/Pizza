/*
 * types.c - see types.h (owner: M2, task T2.1).
 */
#include <string.h>
#include "types.h"
#include "memoryAllocation.h"

/* ---------------------------------------------------------------- Type */

Type type_make(TypeKind k)
{
    Type t = {k, NULL};
    return t;
}

Type type_class(const char *cls)
{
    Type t = {T_CLASS, cls};
    return t;
}

Type type_error(void)
{
    return type_make(T_ERROR);
}

const char *type_name(Type t)
{
    switch (t.kind)
    {
    case T_INT:
        return "mozzarella";
    case T_FLOAT:
        return "ranch";
    case T_BOOL:
        return "oven";
    case T_CHAR:
        return "olive";
    case T_STRING:
        return "dough";
    case T_VOID:
        return "empty";
    case T_CLASS:
        return t.cls ? t.cls : "class"; /* show the class name, e.g. Point */
    case T_ERROR:
        return "error";
    }
    return "?";
}

bool type_is_error(Type t)
{
    return t.kind == T_ERROR;
}

bool type_is_numeric(Type t)
{
    return t.kind == T_INT || t.kind == T_FLOAT;
}

bool type_equal(Type a, Type b)
{
    if (a.kind == T_ERROR || b.kind == T_ERROR)
        return true; /* already reported: stay quiet */
    if (a.kind != b.kind)
        return false;
    if (a.kind == T_CLASS)
        return a.cls && b.cls && strcmp(a.cls, b.cls) == 0;
    return true;
}

bool type_assignable(Type dst, Type src)
{
    if (dst.kind == T_FLOAT && src.kind == T_INT)
        return true; /* the only automatic conversion: int -> float */
    if (dst.kind == T_VOID || src.kind == T_VOID)
        return dst.kind == T_ERROR || src.kind == T_ERROR; /* no void values */
    return type_equal(dst, src);
}

/* ------------------------------------------------------------ ExprAttr */

ExprAttr expr_attr(Type t, char *place)
{
    ExprAttr e = {t, place, NULL, false};
    return e;
}

ExprAttr expr_error(void)
{
    /* A heap copy like every other place, so freeing a place is always safe */
    return expr_attr(type_error(), xstrdup("?"));
}

/* ------------------------------------------------------------- ArgList */

ArgList *arglist_new(void)
{
    ArgList *list = xmalloc(sizeof *list);
    list->count = 0;
    list->capacity = 0;
    list->items = NULL;
    return list;
}

ArgList *arglist_append(ArgList *list, ExprAttr arg)
{
    list->items = grow_array(list->items, list->count, &list->capacity, 4, sizeof *list->items);
    list->items[list->count++] = arg;
    return list;
}
