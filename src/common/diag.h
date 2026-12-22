/* 
 * diag.h - diagnostics: one place that records and prints every lexical,
 * syntax and semantic error and every warning (owner: M1, task T1.1).
 *
 * Usage from any module:
 *     diag_error(D_SEMANTIC, line, col, "variable '%s' is not declared", name);
 *     diag_warning(line, 0, "'%s' declared but never used", name);
 *
 * A column <= 0 means "unknown" and is left out of the message, so callers
 * that only know a line (e.g. a Symbol, which stores only its line) are fine.
 *
 * Printed format, one record per line (the lexical one is unchanged from
 * Phase 1 so the lexer golden files still match):
 *     Lexical error at line 3, column 7: illegal character '@'
 *     Syntax error at line 5, column 1: unexpected 'otherwise', expecting ';'
 *     Semantic error at line 9, column 5: variable 'x' used before initialization
 *     Warning at line 2: 'y' declared but never used
 *
 * Records are kept until the end of the run; diag_print* prints them sorted
 * by line, then column, then the order in which they were reported.
 */
#ifndef DIAG_H
#define DIAG_H

#include <stdarg.h>
#include <stdio.h>

typedef enum
{
    D_LEXICAL,
    D_SYNTAX,
    D_SEMANTIC,
    D_WARNING
} DiagKind;

/* Bit masks for diag_print_only(). */
#define DIAG_MASK(k) (1u << (k))
#define DIAG_ALL (DIAG_MASK(D_LEXICAL) | DIAG_MASK(D_SYNTAX) | DIAG_MASK(D_SEMANTIC) | DIAG_MASK(D_WARNING))

/* Record an error of kind k (D_LEXICAL, D_SYNTAX or D_SEMANTIC). */
void diag_error(DiagKind k, int line, int col, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 4, 5)))
#endif
    ;

/* Same, with a va_list (for wrappers such as the lexer's lex_error). */
void diag_verror(DiagKind k, int line, int col, const char *fmt, va_list ap);

/* Record a warning. Warnings never change the exit status. */
void diag_warning(int line, int col, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;
/* records of one kind (D_WARNING = warnings) */
int diag_count(DiagKind k);

/* lexical + syntax + semantic errors */
int diag_error_total(void);       

/* 1 if a record of kind k exists on this line */
int diag_has(DiagKind k, int line); 

/* every record, sorted */
void diag_print(FILE *out); 

/* records whose DIAG_MASK is in kinds */
void diag_print_only(FILE *out, unsigned kinds);   

/* Also print each record to `out` the moment it is reported (NULL = off).
 * Used by `pizza --tokens`, where errors must appear between the tokens.
 * stdout is flushed first so the two streams stay in order. */
void diag_set_echo(FILE *out);


 /* forget every record (unit tests) */
void diag_reset(void);

#endif
