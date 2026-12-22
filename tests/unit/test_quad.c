/* Unit tests for quad.c (M2, T2.2). Run with `make unit`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quad.h"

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

/* quad_print into a temp file, returned as text (static buffer). */
static const char *printed(void)
{
    static char buf[4096];
    FILE *f = tmpfile();
    if (f == NULL)
    {
        perror("tmpfile");
        exit(2);
    }
    quad_print(f);
    rewind(f);
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

int main(void)
{
    /* Numbering */
    char *t1 = new_temp(), *t2 = new_temp(), *l1 = new_label();
    CHECK(strcmp(t1, "t1") == 0 && strcmp(t2, "t2") == 0, "temps t1, t2");
    CHECK(strcmp(l1, "L1") == 0, "labels start at L1, separately from temps");
    CHECK(t1 != t2, "each temp is its own string");

    /* mozzarella x = 2 + 3 * 4;  (the T2.2/T2.4 definition of done) */
    quad_emit("MUL", "3", "4", t1);
    quad_emit("ADD", "2", t1, t2);
    quad_emit("ASSIGN", t2, NULL, "x");
    CHECK(quad_count() == 3, "three quads");
    CHECK(strcmp(printed(),
                 "MUL      3, 4, t1\n"
                 "ADD      2, t1, t2\n"
                 "ASSIGN   t2, , x\n") == 0,
          "arithmetic quads print as OP a1, a2, res");

    /* Empty fields: leading kept, trailing dropped, none at all */
    quad_reset();
    quad_emit("LABEL", NULL, NULL, "L1");
    quad_emit("JZ", "t1", "", "L2");
    quad_emit("FUNC", "main", NULL, NULL);
    quad_emit("RET", NULL, NULL, NULL);
    quad_emit("ENDCLASS", "Point", NULL, NULL);
    CHECK(strcmp(printed(),
                 "LABEL    , , L1\n"
                 "JZ       t1, , L2\n"
                 "FUNC     main\n"
                 "RET\n"
                 "ENDCLASS Point\n") == 0,
          "empty fields");

    /* Strings are copied: changing the caller's buffer changes nothing */
    quad_reset();
    char name[8] = "a";
    quad_emit("ASSIGN", "1", NULL, name);
    strcpy(name, "zz");
    CHECK(strcmp(printed(), "ASSIGN   1, , a\n") == 0, "fields are copied");

    /* After quad_disable nothing more is recorded */
    quad_disable();
    quad_emit("ADD", "1", "2", "t9");
    CHECK(quad_count() == 1, "disabled: emit ignored");

    /* quad_reset restarts numbering and re-enables */
    quad_reset();
    char *t = new_temp(), *l = new_label();
    CHECK(strcmp(t, "t1") == 0 && strcmp(l, "L1") == 0, "reset restarts numbering");
    quad_emit("NEG", "a", NULL, t);
    CHECK(quad_count() == 1, "reset re-enables");
    CHECK(strcmp(printed(), "NEG      a, , t1\n") == 0, "unary quad");

    /* Can the end of a function be reached? */
    quad_reset();
    int start = quad_count();
    char *skip = new_label();
    quad_emit("FUNC", "f", NULL, NULL);
    CHECK(quad_end_reachable(start), "empty body: the end is reached");
    quad_emit("JZ", "a", NULL, skip);
    quad_emit("RET", "1", NULL, NULL);
    CHECK(quad_end_reachable(start), "a jump to a label not placed yet leads to the end");
    quad_emit("LABEL", NULL, NULL, skip);
    CHECK(quad_end_reachable(start), "RET on one branch only");
    quad_emit("RET", "2", NULL, NULL);
    CHECK(!quad_end_reachable(start), "RET on both branches");
    start = quad_count();
    char *top = new_label(), *out = new_label();
    quad_emit("LABEL", NULL, NULL, top);
    quad_emit("JZ", "true", NULL, out);
    quad_emit("JMP", NULL, NULL, top);
    quad_emit("LABEL", NULL, NULL, out);
    CHECK(!quad_end_reachable(start), "an endless loop never reaches the end");

    /* Nothing recorded: nothing printed; NULL file is ignored */
    quad_reset();
    CHECK(printed()[0] == '\0', "empty program prints nothing");
    quad_print(NULL);
    passed++; /* reaching here means quad_print(NULL) did not crash */

    printf("quad: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
