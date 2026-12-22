/*
 * vars.c - see vars.h (owner: M2, task T2.6).
 */
#include <stdio.h>
#include <stdlib.h>
#include "vars.h"
#include "diag.h"

/* Variables already reported as used before initialization: one message
 * per variable, not one per read. */
static const Symbol **reported = NULL;
static int reported_count = 0;
static int reported_capacity = 0;

static bool already_reported(const Symbol *s)
{
    for (int i = 0; i < reported_count; i++)
        if (reported[i] == s)
            return true;
    return false;
}

static void remember(const Symbol *s)
{
    if (reported_count == reported_capacity)
    {
        reported_capacity = reported_capacity ? 2 * reported_capacity : 16;
        reported = realloc(reported, (size_t)reported_capacity * sizeof *reported);
        if (reported == NULL)
        {
            fprintf(stderr, "vars: out of memory\n");
            exit(2);
        }
    }
    reported[reported_count++] = s;
}

void use_variable(Symbol *s, int line, int col)
{
    if (s == NULL)
        return;
    s->used = true;

    if (s->kind != SYM_VAR || s->initialized || already_reported(s))
        return;

    diag_error(D_SEMANTIC, line, col,
               "'%s' is used before it is given a value (declared at line %d)",
               s->name, s->line);
    remember(s);
}

void vars_reset(void)
{
    free(reported);
    reported = NULL;
    reported_count = reported_capacity = 0;
}
