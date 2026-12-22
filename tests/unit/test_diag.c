/* Unit tests for diag.c (M1, T1.1). Run with `make unit`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "diag.h"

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

/* Runs a print function into a temp file and returns its text (static buffer). */
static const char *capture(unsigned kinds)
{
    static char buf[4096];
    FILE *f = tmpfile();
    if (f == NULL)
    {
        perror("tmpfile");
        exit(2);
    }

    diag_print_only(f, kinds);
    rewind(f);
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

int main(void)
{
    /* empty state */
    CHECK(diag_error_total() == 0, "starts with no errors");
    CHECK(strcmp(capture(DIAG_ALL), "") == 0, "prints nothing when empty");

    /* counting and formatting */
    diag_error(D_SEMANTIC, 9, 5, "variable '%s' used before initialization", "x");
    diag_error(D_SYNTAX, 5, 1, "unexpected %s", "'otherwise'");
    diag_error(D_LEXICAL, 3, 7, "illegal character '%c'", '@');
    diag_warning(2, 0, "'%s' declared but never used", "y");
    diag_error(D_SEMANTIC, 5, 1, "second record at the same position");

    CHECK(diag_count(D_LEXICAL) == 1, "one lexical");
    CHECK(diag_count(D_SYNTAX) == 1, "one syntax");
    CHECK(diag_count(D_SEMANTIC) == 2, "two semantic");
    CHECK(diag_count(D_WARNING) == 1, "one warning");
    CHECK(diag_error_total() == 4, "warnings are not errors");
    CHECK(diag_has(D_SYNTAX, 5) && !diag_has(D_SYNTAX, 9), "diag_has by line and kind");

    const char *want_all =
        "Warning at line 2: 'y' declared but never used\n"
        "Lexical error at line 3, column 7: illegal character '@'\n"
        "Syntax error at line 5, column 1: unexpected 'otherwise'\n"
        "Semantic error at line 5, column 1: second record at the same position\n"
        "Semantic error at line 9, column 5: variable 'x' used before initialization\n";
    const char *got = capture(DIAG_ALL);
    CHECK(strcmp(got, want_all) == 0, "sorted by line, column, then report order");
    if (strcmp(got, want_all) != 0)
        printf("got:\n%s", got);

    const char *want_front =
        "Lexical error at line 3, column 7: illegal character '@'\n"
        "Syntax error at line 5, column 1: unexpected 'otherwise'\n";
    CHECK(strcmp(capture(DIAG_MASK(D_LEXICAL) | DIAG_MASK(D_SYNTAX)), want_front) == 0,
          "filter by kind");

    /* long messages are not truncated */
    char longname[600];
    memset(longname, 'a', sizeof longname - 1);
    longname[sizeof longname - 1] = '\0';
    diag_reset();
    diag_error(D_SEMANTIC, 1, 0, "%s", longname);
    CHECK(strlen(capture(DIAG_ALL)) == strlen("Semantic error at line 1: ") + 599 + 1,
          "long message kept whole, column 0 omitted");

    diag_reset();
    CHECK(diag_error_total() == 0 && diag_count(D_WARNING) == 0, "reset clears counts");

    printf("test_diag: passed %d, failed %d\n", passed, failed);
    return failed ? 1 : 0;
}
