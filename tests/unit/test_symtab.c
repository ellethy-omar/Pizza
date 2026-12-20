/* Standalone checks for symtab.c (Part 2). No Bison, no lexer.
 *
 * Build and run from the project root (WSL):
 *   gcc -Wall -Wextra -I. tests/unit/test_symtab.c symtab.c -o /tmp/test_symtab && /tmp/test_symtab
 *
 * Not part of `make test`; this is a developer check for the symbol table.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symtab.h"

static int passed = 0, failed = 0;

#define CHECK(cond, msg)                                  \
    do                                                    \
    {                                                     \
        if (cond)                                         \
        {                                                 \
            passed++;                                     \
            printf("  ok    %s\n", msg);                  \
        }                                                 \
        else                                              \
        {                                                 \
            failed++;                                     \
            printf("  FAIL  %s   (line %d)\n", msg, __LINE__); \
        }                                                 \
    } while (0)

int main(void)
{
    Type tint = {T_INT, NULL};
    Type tbool = {T_BOOL, NULL};

    printf("1. insert and find (no scope was created by hand)\n");
    Symbol *gx = sym_insert("x", SYM_VAR, tint, 1);
    CHECK(gx != NULL, "insert x succeeds");
    CHECK(sym_lookup("x") == gx, "sym_lookup finds x");
    CHECK(sym_lookup_local("x") == gx, "sym_lookup_local finds x");
    CHECK(gx != NULL && gx->scope_id == 1, "x lives in the global scope (id 1)");
    CHECK(gx != NULL && !gx->initialized && !gx->used, "new symbol starts uninitialized and unused");
    CHECK(sym_lookup("nope") == NULL, "unknown name returns NULL");
    CHECK(sym_lookup(NULL) == NULL && sym_insert(NULL, SYM_VAR, tint, 1) == NULL,
          "NULL names are handled");

    printf("2. duplicate in the same scope\n");
    CHECK(sym_insert("x", SYM_VAR, tbool, 2) == NULL, "second x in global returns NULL");
    CHECK(sym_lookup("x") == gx, "original x is untouched");

    printf("3. shadowing in an inner block\n");
    Symbol *gy = sym_insert("y", SYM_VAR, tint, 3);
    gy->used = true; /* keep the unused warning out of this test */
    gx->used = true;
    scope_enter(SC_BLOCK, NULL);
    Symbol *ix = sym_insert("x", SYM_VAR, tbool, 4);
    CHECK(ix != NULL && ix != gx, "inner x is allowed (different scope)");
    CHECK(ix != NULL && ix->scope_id == 2, "inner x lives in scope 2");
    CHECK(sym_lookup("x") == ix, "sym_lookup returns the INNER x");
    CHECK(sym_lookup_local("x") == ix, "sym_lookup_local returns the inner x");

    printf("4. outer names are visible, but not local\n");
    CHECK(sym_lookup("y") == gy, "sym_lookup finds outer y from inside the block");
    CHECK(sym_lookup_local("y") == NULL, "sym_lookup_local does NOT find outer y");

    printf("5. leaving the block hides inner names\n");
    ix->used = true;
    Symbol *iz = sym_insert("z", SYM_VAR, tint, 5);
    iz->used = true;
    scope_exit();
    CHECK(sym_lookup("z") == NULL, "z is gone after the block");
    CHECK(sym_lookup("x") == gx, "x is the OUTER x again");
    CHECK(sym_lookup_local("y") == gy, "back in global: y is local again");

    printf("6. exiting the global scope does nothing\n");
    scope_exit();
    CHECK(sym_lookup("x") == gx, "global is still current after an extra scope_exit");
    Symbol *gw = sym_insert("w", SYM_VAR, tint, 6);
    CHECK(gw != NULL && gw->scope_id == 1, "inserting still goes to global (id 1)");
    gw->used = true;

    printf("7. pile keeps declaration order (x, y, w) via lookups\n");
    CHECK(gx->next == gy && gy->next == gw, "cards are chained in declaration order");

    printf("8. unused warning: expect exactly ONE warning below, for 'unused_var' (line 10)\n");
    scope_enter(SC_BLOCK, NULL);
    sym_insert("unused_var", SYM_VAR, tint, 10);
    Symbol *used_var = sym_insert("used_var", SYM_VAR, tint, 11);
    used_var->used = true;
    sym_insert("a_param", SYM_PARAM, tint, 12); /* params are never warned about */
    printf("  --- scope_exit output starts ---\n");
    fflush(stdout);
    scope_exit();
    fflush(stderr);
    printf("  --- scope_exit output ends ---\n");

    printf("9. class members: scope_enter returns the class scope, class_member searches ONLY it\n");
    Symbol *pt = sym_insert("Point", SYM_CLASS, tint, 20);
    Scope *cs = scope_enter(SC_CLASS, "Point"); /* what M4 will write */
    CHECK(cs != NULL && cs->kind == SC_CLASS, "scope_enter returns the new class scope");
    CHECK(cs != NULL && cs->parent != NULL && cs->parent->kind == SC_GLOBAL, "its parent is the global scope");
    pt->members = cs;
    sym_insert("px", SYM_ATTR, tint, 21);
    Symbol *sum = sym_insert("sum", SYM_METHOD, tint, 22);
    sum->param_count = 2;
    sum->param_type = malloc(2 * sizeof(Type));
    sum->param_type[0] = tint;
    sum->param_type[1] = tbool;
    scope_exit();
    scope_enter(SC_BLOCK, NULL); /* unrelated scope created AFTER the class */
    Symbol *zz = sym_insert("zz", SYM_VAR, tint, 30);
    zz->used = true;
    CHECK(class_member(pt, "px") != NULL, "class_member finds the attribute px");
    CHECK(class_member(pt, "sum") == sum, "class_member finds the method sum");
    CHECK(class_member(pt, "zz") == NULL, "class_member does NOT find zz from an unrelated later scope");
    CHECK(class_member(pt, "x") == NULL, "class_member does NOT find global x (members only)");
    CHECK(class_member(NULL, "px") == NULL, "NULL class returns NULL");
    CHECK(class_member(gx, "px") == NULL, "a non-class symbol returns NULL");
    CHECK(class_member(pt, NULL) == NULL, "NULL member name returns NULL");

    printf("10. class_lookup\n");
    CHECK(class_lookup("Point") == pt, "finds the class Point (from an inner block)");
    CHECK(class_lookup("Nope") == NULL, "unknown name returns NULL");
    CHECK(class_lookup("x") == NULL, "a variable is not a class");
    CHECK(class_lookup(NULL) == NULL, "NULL name returns NULL");
    Symbol *shadow = sym_insert("Point", SYM_VAR, tint, 31); /* variable hides the class */
    shadow->used = true;
    CHECK(class_lookup("Point") == NULL, "inner variable named Point hides the class (innermost wins)");
    scope_exit();
    CHECK(class_lookup("Point") == pt, "after the block, the class is visible again");

    printf("11. symtab_print\n");
    FILE *f = tmpfile();
    char buf[16384] = {0};
    if (f != NULL)
    {
        symtab_print(f);
        rewind(f);
        size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        buf[n] = '\0';
        fclose(f);
    }
    CHECK(strstr(buf, "name") && strstr(buf, "scopekind") && strstr(buf, "signature"), "header line is printed");
    CHECK(strstr(buf, "Point") && strstr(buf, "CLASS"), "the class row is printed");
    CHECK(strstr(buf, "ATTR") && strstr(buf, "px"), "the attribute row is printed");
    CHECK(strstr(buf, "METHOD") && strstr(buf, "(int, bool)"), "the method row shows its signature");
    CHECK(strstr(buf, "class") && strstr(buf, "block") && strstr(buf, "global"), "scope kinds are printed");
    CHECK(strstr(buf, "zz") && strstr(buf, "unused_var"), "symbols of closed scopes are still printed");
    CHECK(strstr(buf, "(null)") == NULL, "no NULL string reaches the output (plain blocks print '-')");
    symtab_print(NULL); /* must not crash */
    CHECK(1, "symtab_print(NULL) does not crash");

    printf("\n%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
