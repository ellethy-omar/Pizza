/*
 * quad.c - see quad.h (owner: M2, task T2.2).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quad.h"

#define OP_WIDTH 8 /* longest opcode: ENDCLASS */

typedef struct
{
    char *op, *a1, *a2, *res; /* "" when a field is empty */
} Quad;

static Quad *quads = NULL; /* growing array of recorded quads */
static int count = 0;
static int capacity = 0;
static int enabled = 1; /* cleared by quad_disable() */
static int next_temp = 1;
static int next_label = 1;

static void *xmalloc(void *old, size_t size)
{
    void *p = realloc(old, size);
    if (p == NULL)
    {
        fprintf(stderr, "quad: out of memory\n");
        exit(2);
    }
    return p;
}

static char *copy(const char *s)
{
    const char *t = s ? s : "";
    size_t n = strlen(t) + 1;
    return memcpy(xmalloc(NULL, n), t, n);
}

void quad_emit(const char *op, const char *a1, const char *a2, const char *res)
{
    if (!enabled)
        return;
    if (count == capacity)
    {
        capacity = capacity ? 2 * capacity : 64;
        quads = xmalloc(quads, (size_t)capacity * sizeof *quads);
    }
    Quad *q = &quads[count++];
    q->op = copy(op);
    q->a1 = copy(a1);
    q->a2 = copy(a2);
    q->res = copy(res);
}

static char *numbered(char prefix, int n)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%c%d", prefix, n);
    return copy(buf);
}

char *new_temp(void)
{
    return numbered('t', next_temp++);
}

char *new_label(void)
{
    return numbered('L', next_label++);
}

void quad_disable(void)
{
    enabled = 0;
}

int quad_count(void)
{
    return count;
}

void quad_print(FILE *out)
{
    if (out == NULL)
        return;
    for (int i = 0; i < count; i++)
    {
        const Quad *q = &quads[i];
        const char *field[3] = {q->a1, q->a2, q->res};
        int last = 2; /* drop trailing empty fields */
        while (last >= 0 && field[last][0] == '\0')
            last--;

        if (last < 0)
        {
            fprintf(out, "%s\n", q->op);
            continue;
        }
        fprintf(out, "%-*s %s", OP_WIDTH, q->op, field[0]);
        for (int f = 1; f <= last; f++)
            fprintf(out, ", %s", field[f]);
        fputc('\n', out);
    }
}

void quad_reset(void)
{
    for (int i = 0; i < count; i++)
    {
        free(quads[i].op);
        free(quads[i].a1);
        free(quads[i].a2);
        free(quads[i].res);
    }
    free(quads);
    quads = NULL;
    count = capacity = 0;
    enabled = 1;
    next_temp = next_label = 1;
}
