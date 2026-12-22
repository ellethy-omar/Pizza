/* Unit tests for types.c (M2, T2.1). Run with `make unit`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"

static int passed = 0, failed = 0;

#define CHECK(cond, msg)                                    \
    do                                                      \
    {                                                       \
        if (cond)                                           \
            passed++;                                       \
        else                                                \
        {                                                   \
            failed++;                                       \
            printf("FAIL line %d: %s\n", __LINE__, msg);    \
        }                                                   \
    } while (0)

int main(void)
{
    Type i = type_make(T_INT), f = type_make(T_FLOAT), b = type_make(T_BOOL);
    Type c = type_make(T_CHAR), s = type_make(T_STRING), v = type_make(T_VOID);
    Type err = type_error();
    Type point = type_class("Point"), point2 = type_class("Point"), circle = type_class("Circle");

    /* type_name */
    CHECK(strcmp(type_name(i), "mozzarella") == 0, "int name");
    CHECK(strcmp(type_name(f), "ranch") == 0, "float name");
    CHECK(strcmp(type_name(s), "dough") == 0, "string name");
    CHECK(strcmp(type_name(point), "Point") == 0, "class name shows the class");
    CHECK(strcmp(type_name(err), "error") == 0, "error name");

    /* type_equal */
    CHECK(type_equal(i, i), "int == int");
    CHECK(!type_equal(i, f), "int != float");
    CHECK(type_equal(point, point2), "same class, different strings");
    CHECK(!type_equal(point, circle), "different classes");
    CHECK(!type_equal(point, i), "class != int");
    CHECK(type_equal(err, i) && type_equal(b, err), "error equals anything");

    /* type_assignable(dst, src) */
    CHECK(type_assignable(f, i), "float = int allowed (widening)");
    CHECK(!type_assignable(i, f), "int = float refused");
    CHECK(!type_assignable(b, i), "bool = int refused");
    CHECK(!type_assignable(i, c), "int = char refused");
    CHECK(!type_assignable(s, c), "string = char refused");
    CHECK(type_assignable(point, point2), "Point = Point");
    CHECK(!type_assignable(point, circle), "Point = Circle refused");
    CHECK(!type_assignable(i, v) && !type_assignable(v, i), "no void values");
    CHECK(type_assignable(i, err) && type_assignable(err, f), "error assignable both ways");
    CHECK(type_assignable(v, err), "error suppresses the void check too");

    /* predicates */
    CHECK(type_is_numeric(i) && type_is_numeric(f), "int and float are numeric");
    CHECK(!type_is_numeric(c) && !type_is_numeric(b), "char and bool are not numeric");
    CHECK(type_is_error(err) && !type_is_error(i), "type_is_error");

    /* ExprAttr */
    ExprAttr e = expr_attr(f, "t1");
    CHECK(e.type.kind == T_FLOAT && strcmp(e.place, "t1") == 0 && e.sym == NULL, "expr_attr");
    ExprAttr bad = expr_error();
    CHECK(type_is_error(bad.type) && strcmp(bad.place, "?") == 0, "expr_error has T_ERROR and place ?");
    ExprAttr bad2 = expr_error();
    CHECK(bad.place != bad2.place, "each expr_error gets its own place");
    free(bad.place); /* must not crash: places are heap strings (M1 review note 1) */
    free(bad2.place);
    passed++;

    /* ArgList */
    ArgList *args = arglist_new();
    CHECK(args->count == 0, "new list is empty");
    for (int k = 0; k < 10; k++) /* forces the array to grow */
        arglist_append(args, expr_attr(k % 2 ? i : s, k % 2 ? "x" : "y"));
    CHECK(args->count == 10, "ten arguments");
    CHECK(args->items[0].type.kind == T_STRING && args->items[9].type.kind == T_INT, "order kept");

    printf("types: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
