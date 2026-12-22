/*
 * main.c - driver for the Pizza compiler (owner: M1; Phase 2 task T1.4).
 *
 *   pizza file.pz              compile and print the full report
 *   pizza -o quads.txt file.pz same, and also write the quadruples to a file
 *   pizza --tokens file.pz     print the token stream only (no parser)
 *
 * The report has four sections, in this order (course "Program evaluation"):
 *   1. Quadruples          only when there are no lexical or syntax errors
 *   2. Lexical and syntax errors
 *   3. Semantic errors and warnings
 *   4. Symbol table
 * followed by a one-line summary. Everything goes to stdout, so
 * `pizza file.pz > report.txt` captures the whole report.
 *
 * Exit status: 0 = no errors (warnings allowed), 1 = any lexical, syntax or
 * semantic error, 2 = usage or I/O error.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "parser.tab.h"
#include "diag.h"
#include "tokens.h"
#include "symtab.h"
#include "quad.h"

extern FILE *yyin;
extern char *yytext;
int yylex(void);

/* One line per token:  line:col  NAME  lexeme  [value] */
static void dump_tokens(void)
{
    int tok;
    while ((tok = yylex()) != 0) {
        char name[16];
        const char *n = token_contract_name(tok);
        if (n == NULL) {                        /* single-character token */
            snprintf(name, sizeof name, "'%c'", tok);
            n = name;
        }
        printf("%d:%d\t%-12s %s", yylloc.first_line, yylloc.first_column,
               n, yytext);
        switch (tok) {
        case INT_LIT:
        case CHAR_LIT:
        case BOOL_LIT:   printf("\t= %lld", yylval.ival); break;
        case FLOAT_LIT:  printf("\t= %g", yylval.fval); break;
        case STRING_LIT: printf("\t= \"%s\"", yylval.sval); break;
        default: break;
        }
        putchar('\n');
    }
    printf("EOF\n");
}

/* Do both paths lead to one file, also through a link or another spelling? */
static int same_file(const char *a, const char *b)
{
#ifdef _WIN32
    char full_a[_MAX_PATH], full_b[_MAX_PATH];   /* stat gives no file id here */
    return _fullpath(full_a, a, sizeof full_a) != NULL &&
           _fullpath(full_b, b, sizeof full_b) != NULL && _stricmp(full_a, full_b) == 0;
#else
    struct stat sa, sb;
    return stat(a, &sa) == 0 && stat(b, &sb) == 0 &&
           sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
#endif
}

static void usage(FILE *out, const char *prog)
{
    fprintf(out,
            "usage: %s [-o quads_file] file.pz\n"
            "       %s --tokens file.pz\n", prog, prog);
}

static void section(const char *title)
{
    printf("==================== %s ====================\n", title);
}

/* Prints the diagnostics selected by kinds, or "(none)". */
static void print_diagnostics(unsigned kinds, int count)
{
    if (count == 0)
        printf("(none)\n");
    else
        diag_print_only(stdout, kinds);
}

static void print_report(FILE *quad_file, const char *quad_path, int parse_aborted)
{
    int front_end_errors = diag_count(D_LEXICAL) + diag_count(D_SYNTAX);
    int quads_ok = front_end_errors == 0 && !parse_aborted;

    section("Quadruples");
    if (!quads_ok)
        printf("(not generated: the program has lexical or syntax errors)\n");
    else if (quad_count() == 0)
        printf("(none)\n");
    else if (quad_file != NULL)
        printf("(written to %s, %d quadruple(s))\n", quad_path, quad_count());
    else
        quad_print(stdout);

    section("Lexical and Syntax Errors");
    print_diagnostics(DIAG_MASK(D_LEXICAL) | DIAG_MASK(D_SYNTAX), front_end_errors);

    section("Semantic Errors and Warnings");
    print_diagnostics(DIAG_MASK(D_SEMANTIC) | DIAG_MASK(D_WARNING),
                      diag_count(D_SEMANTIC) + diag_count(D_WARNING));

    section("Symbol Table");
    symtab_print(stdout);

    section("Summary");
    printf("%d lexical, %d syntax, %d semantic error(s); %d warning(s)\n",
           diag_count(D_LEXICAL), diag_count(D_SYNTAX),
           diag_count(D_SEMANTIC), diag_count(D_WARNING));

    if (quad_file != NULL && quads_ok)
        quad_print(quad_file);
}

int main(int argc, char **argv)
{
    int tokens_only = 0;
    const char *path = NULL;
    const char *quad_path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--tokens") == 0) {
            tokens_only = 1;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(stdout, argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc || quad_path != NULL) {
                usage(stderr, argv[0]);
                return 2;
            }
            quad_path = argv[++i];
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "%s: unknown option '%s'\n", argv[0], argv[i]);
            usage(stderr, argv[0]);
            return 2;
        } else if (path == NULL) {
            path = argv[i];
        } else {
            usage(stderr, argv[0]);       /* more than one input file */
            return 2;
        }
    }
    if (path == NULL || (tokens_only && quad_path != NULL)) {
        usage(stderr, argv[0]);
        return 2;
    }

    yyin = fopen(path, "rb");
    if (yyin == NULL) {
        perror(path);
        return 2;
    }

    if (tokens_only) {
        diag_set_echo(stderr);  /* errors appear between the tokens, as in Phase 1 */
        dump_tokens();
        fclose(yyin);
        return diag_count(D_LEXICAL) > 0 ? 1 : 0;
    }

    /* Open the quad file before parsing so a bad path costs nothing. It is
     * always rewritten, so stale quads never survive a failed compile. */
    FILE *quad_file = NULL;
    if (quad_path != NULL) {
        if (same_file(path, quad_path)) {   /* opening it would erase the program */
            fprintf(stderr, "%s: the -o file is the source file\n", quad_path);
            fclose(yyin);
            return 2;
        }
        quad_file = fopen(quad_path, "w");
        if (quad_file == NULL) {
            perror(quad_path);
            fclose(yyin);
            return 2;
        }
    }

    int r = yyparse();          /* 0 = done (maybe after recovery), else aborted */
    fclose(yyin);

    print_report(quad_file, quad_path, r != 0);
    if (quad_file != NULL && fclose(quad_file) != 0) {
        perror(quad_path);
        return 2;
    }

    return (r != 0 || diag_error_total() > 0) ? 1 : 0;
}
