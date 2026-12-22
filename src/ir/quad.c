/*
 * quad.c - see quad.h (owner: M2, task T2.2).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quad.h"
#include "memoryAllocation.h"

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

/* Own copy of a quad field; NULL means an empty field. */
static char *copy(const char *s)
{
    return xstrdup(s ? s : "");
}

void quad_emit(const char *op, const char *a1, const char *a2, const char *res)
{
    if (!enabled)
        return;
    quads = grow_array(quads, count, &capacity, 64, sizeof *quads);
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

static bool is_op(const Quad *q, const char *op)
{
    return strcmp(q->op, op) == 0;
}

/* Index of the quad that places this label, or count if none does. */
static int find_label(const int *label_at, int lowest, int highest, const char *label)
{
    int n = atoi(label + 1); /* L12 -> 12 */
    return n >= lowest && n <= highest ? label_at[n - lowest] : count;
}

bool quad_end_reachable(int first)
{
    if (first >= count)
        return true;

    /* 1. Where each label of this part is */
    int lowest = next_label, highest = 0;
    for (int i = first; i < count; i++)
        if (is_op(&quads[i], "LABEL"))
        {
            int n = atoi(quads[i].res + 1);
            lowest = n < lowest ? n : lowest;
            highest = n > highest ? n : highest;
        }
    int labels = highest >= lowest ? highest - lowest + 1 : 0;
    int *label_at = xmalloc((size_t)(labels + 1) * sizeof *label_at);
    for (int i = 0; i < labels; i++)
        label_at[i] = count;
    for (int i = first; i < count; i++)
        if (is_op(&quads[i], "LABEL"))
            label_at[atoi(quads[i].res + 1) - lowest] = i;

    /* 2. Walk from the first quad; branches still to follow wait in todo.
     * Each quad is followed once and adds at most one branch. */
    int size = count - first;
    bool *seen = xmalloc((size_t)size * sizeof *seen);
    memset(seen, 0, (size_t)size * sizeof *seen);
    int *todo = xmalloc((size_t)(size + 1) * sizeof *todo);
    int waiting = 0;
    bool end_reached = false;

    todo[waiting++] = first;
    while (waiting > 0 && !end_reached)
    {
        int i = todo[--waiting];
        while (i < count && !seen[i - first])
        {
            const Quad *q = &quads[i];
            seen[i - first] = true;
            if (is_op(q, "RET"))
                break;
            bool on_false = is_op(q, "JZ"), on_true = is_op(q, "JNZ");
            bool jumps = is_op(q, "JMP") || (on_false && strcmp(q->a1, "true") != 0) ||
                         (on_true && strcmp(q->a1, "false") != 0);
            bool goes_on = !is_op(q, "JMP") && !(on_false && strcmp(q->a1, "false") == 0) &&
                           !(on_true && strcmp(q->a1, "true") == 0);
            int target = jumps ? find_label(label_at, lowest, highest, q->res) : 0;
            if (jumps && goes_on)
                todo[waiting++] = target;
            i = goes_on ? i + 1 : target;
        }
        end_reached = i >= count;
    }

    free(label_at);
    free(seen);
    free(todo);
    return end_reached;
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
