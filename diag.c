/* diag.c - diagnostics module (owner: M1, task T1.1). See diag.h. */
#include "diag.h"

#include <stdlib.h>
#include <string.h>

typedef struct
{
    DiagKind kind;
    int line, col;
    int sequence;
    char *msg;
} Diag;

static Diag *records = NULL;
static int record_count = 0;
static int record_capacity = 0;
static int counts[D_WARNING + 1];
static FILE *echo_out = NULL;

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n);
    if (q == NULL)
    {
        fprintf(stderr, "diag: out of memory\n");
        exit(2);
    }

    return q;
}

/* vsnprintf twice: once to measure, once to fill. */
static char *vformat(const char *fmt, va_list ap)
{
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);

    if (n < 0)
        n = 0;
    
    char *s = xrealloc(NULL, (size_t)n + 1);
    vsnprintf(s, (size_t)n + 1, fmt, ap);
    return s;
}

static const char *prefix(DiagKind k)
{
    switch (k)
    {
        case D_LEXICAL:  
            return "Lexical error";
        case D_SYNTAX:   
            return "Syntax error";
        case D_SEMANTIC: 
            return "Semantic error";
        case D_WARNING:  
            return "Warning";
        
        default:
            break;
    }

    return "Error";
}

static void print_one(FILE *out, const Diag *d)
{
    if (d->col > 0)
        fprintf(out, "%s at line %d, column %d: %s\n", prefix(d->kind), d->line, d->col, d->msg);
    else
        fprintf(out, "%s at line %d: %s\n", prefix(d->kind), d->line, d->msg);
}

/*
 * normalize error message storing 
 */
static void record(DiagKind k, int line, int col, const char *fmt, va_list ap)
{
    if (k < D_LEXICAL || k > D_WARNING)
        k = D_SEMANTIC;

    if (record_count == record_capacity)
    {
        record_capacity = record_capacity ? record_capacity * 2 : 32;
        records = xrealloc(records, (size_t)record_capacity * sizeof *records);
    }

    Diag *d = &records[record_count];
    d->kind = k;
    d->line = line;
    d->col = col;
    d->sequence = record_count;
    d->msg = vformat(fmt, ap);
    record_count++;
    counts[k]++;

    if (echo_out != NULL)
    {
        fflush(stdout); /* keep a token dump on stdout and errors in order */
        print_one(echo_out, d);
        fflush(echo_out);
    }
}

void diag_verror(DiagKind k, int line, int col, const char *fmt, va_list ap)
{
    if (k == D_WARNING)
        k = D_SEMANTIC;

    record(k, line, col, fmt, ap);
}

void diag_error(DiagKind k, int line, int col, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    diag_verror(k, line, col, fmt, ap);
    va_end(ap);
}

void diag_warning(int line, int col, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    record(D_WARNING, line, col, fmt, ap);
    va_end(ap);
}

int diag_count(DiagKind k)
{
    return (k >= D_LEXICAL && k <= D_WARNING) ? counts[k] : 0;
}

int diag_error_total(void)
{
    return counts[D_LEXICAL] + counts[D_SYNTAX] + counts[D_SEMANTIC];
}

int diag_has(DiagKind k, int line)
{
    for (int i = 0; i < record_count; i++)
        if (records[i].kind == k && records[i].line == line)
            return 1;

    return 0;
}

static int by_position(const void *pa, const void *pb)
{
    const Diag *a = *(const Diag *const *)pa;
    const Diag *b = *(const Diag *const *)pb;
    if (a->line != b->line) {
        return a->line < b->line ? -1 : 1;
    }
    
    if (a->col != b->col) {
        return a->col < b->col ? -1 : 1;
    }

    return a->sequence < b->sequence ? -1 : (a->sequence > b->sequence);
}

void diag_print_only(FILE *out, unsigned kinds)
{
    if (out == NULL || record_count == 0) {
        return;
    }

    /* Sort pointers, not the records, so report order is never lost. */
    const Diag **order = xrealloc(NULL, (size_t)record_count * sizeof *order);
    for (int i = 0; i < record_count; i++)
        order[i] = &records[i];
    
    qsort(order, (size_t)record_count, sizeof *order, by_position);

    for (int i = 0; i < record_count; i++) {
        if (kinds & DIAG_MASK(order[i]->kind)) 
            print_one(out, order[i]);
    }

    free(order);
}

void diag_print(FILE *out)
{
    diag_print_only(out, DIAG_ALL);
}

void diag_set_echo(FILE *out)
{
    echo_out = out;
}

void diag_reset(void)
{
    for (int i = 0; i < record_count; i++) {
        free(records[i].msg);
    }

    free(records);
    records = NULL;
    record_count = record_capacity = 0;
    memset(counts, 0, sizeof counts);
    echo_out = NULL;
}
