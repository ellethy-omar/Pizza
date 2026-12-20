/* TEMPORARY stand-in for M2's quad.c. See quad_tmp.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quad_tmp.h"

typedef struct
{
    char *op, *a1, *a2, *res; /* a field is "" when empty */
} Quad;

static Quad *quads = NULL;   /* growing array of recorded quads */
static int quad_count = 0;
static int quad_capacity = 0;
static int enabled = 1;      /* cleared by quad_disable() */
static int next_temp = 1;
static int next_label = 1;

static char *copy_or_empty(const char *s)
{
    const char *t = s ? s : "";
    char *c = malloc(strlen(t) + 1);
    if (c == NULL)
    {
        fprintf(stderr, "quad_tmp: out of memory\n");
        exit(1);
    }
    strcpy(c, t);
    return c;
}

void quad_emit(const char *op, const char *a1, const char *a2, const char *res)
{
    if (!enabled)
        return;

    if (quad_count == quad_capacity)
    {
        quad_capacity = quad_capacity ? quad_capacity * 2 : 64;
        quads = realloc(quads, (size_t)quad_capacity * sizeof(Quad));
        if (quads == NULL)
        {
            fprintf(stderr, "quad_tmp: out of memory\n");
            exit(1);
        }
    }

    quads[quad_count].op = copy_or_empty(op);
    quads[quad_count].a1 = copy_or_empty(a1);
    quads[quad_count].a2 = copy_or_empty(a2);
    quads[quad_count].res = copy_or_empty(res);
    quad_count++;
}

static char *numbered(char prefix, int n)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%c%d", prefix, n);
    return copy_or_empty(buf);
}

char *new_temp(void) { return numbered('t', next_temp++); }
char *new_label(void) { return numbered('L', next_label++); }

void quad_disable(void) { enabled = 0; }

void quad_print(FILE *out)
{
    if (out == NULL)
        return;
    for (int i = 0; i < quad_count; i++)
        fprintf(out, "%s %s, %s, %s\n", quads[i].op, quads[i].a1, quads[i].a2, quads[i].res);
}
