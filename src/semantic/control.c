/* control.c - see control.h (owner: M3). */
#include <string.h>
#include "control.h"
#include "diag.h"
#include "memoryAllocation.h"
#include "quad.h"

/* The loops and menus we are currently inside, innermost on top. */
typedef struct {
    char *end;         /* where enough jumps: the exit */
    char *next;        /* where skip jumps: the next round; NULL = no loop */
    int first_case;    /* menu only: where its cases start in cases */
    char *subject;     /* menu only: place of the tested expression */
    Type subject_type; /* menu only: its type */
} OpenLoop;

static OpenLoop *loops = NULL; /* growing array */
static int loop_count = 0;
static int loop_capacity = 0;

/* The cases of the open menus, in source order; the inner menu's are last. */
typedef struct {
    char *value;   /* as text, e.g. "1" */
    char *label;   /* where its body starts */
} CaseEntry;

static CaseEntry *cases = NULL; /* growing array */
static int case_count = 0;
static int case_capacity = 0;

static OpenLoop *innermost(void)
{
    return &loops[loop_count - 1];
}

static void loop_push(char *end, char *next)
{
    loops = grow_array(loops, loop_count, &loop_capacity, 16, sizeof *loops);
    loops[loop_count].end = end;
    loops[loop_count].next = next;
    loop_count++;
}

static void loop_pop(void)
{
    if (loop_count > 0)
        loop_count--;
}

static void jump(const char *label)
{
    quad_emit("JMP", NULL, NULL, label);
}

/* Conditions must be bool (R4.2). An operand of type T_ERROR was already
 * reported, so it causes no second message. */
static void check_condition(ExprAttr cond, const char *what, int line, int col)
{
    if (!type_is_error(cond.type) && cond.type.kind != T_BOOL)
        diag_error(D_SEMANTIC, line, col, "condition of '%s' must be %s, not %s",
                   what, type_name(type_make(T_BOOL)), type_name(cond.type));
}

/* ---- labels ---- */

char *label_here(void)
{
    char *label = new_label();
    label_place(label);
    return label;
}

void label_place(const char *label)
{
    quad_emit("LABEL", NULL, NULL, label);
}

/* ---- taste ---- */

char *if_begin(ExprAttr cond, int line, int col)
{
    char *otherwise = new_label();
    check_condition(cond, "taste", line, col);
    quad_emit("JZ", cond.place, NULL, otherwise);
    return otherwise;
}

char *if_else(const char *else_label)
{
    char *end = new_label();
    jump(end);
    label_place(else_label);
    return end;
}

/* ---- loops ---- */

void while_begin(char *start, ExprAttr cond, int line, int col)
{
    char *end = new_label();
    check_condition(cond, "knead", line, col);
    quad_emit("JZ", cond.place, NULL, end);
    loop_push(end, start);
}

char *repeat_begin(void)
{
    char *start = new_label();
    char *end = new_label();
    char *next = new_label();
    loop_push(end, next);
    label_place(start);
    return start;
}

void repeat_test(void)
{
    label_place(innermost()->next);
}

void repeat_end(const char *start, ExprAttr cond, int line, int col)
{
    check_condition(cond, "until", line, col);
    quad_emit("JZ", cond.place, NULL, start);
    label_place(innermost()->end);
    loop_pop();
}

ForLabels for_test(ExprAttr cond, int line, int col)
{
    ForLabels labels;
    labels.end = new_label();
    labels.body = new_label();
    labels.step = new_label();
    check_condition(cond, "slice", line, col);
    quad_emit("JZ", cond.place, NULL, labels.end);
    jump(labels.body);
    label_place(labels.step);
    return labels;
}

void for_body(const char *start, ForLabels labels)
{
    jump(start);
    label_place(labels.body);
    loop_push(labels.end, labels.step);
}

void loop_end(void)
{
    jump(innermost()->next);
    label_place(innermost()->end);
    loop_pop();
}

void loop_begin_broken(void)
{
    char *end = new_label();
    char *next = new_label();
    loop_push(end, next);
}

void loop_abandon(void)
{
    loop_pop();
}

void loop_break(int line, int col)
{
    if (loop_count == 0)
        diag_error(D_SEMANTIC, line, col, "'enough' used outside of a loop or switch");
    else
        jump(innermost()->end);
}

void loop_continue(int line, int col)
{
    if (loop_count == 0 || innermost()->next == NULL)
        diag_error(D_SEMANTIC, line, col, "'skip' used outside of a loop");
    else
        jump(innermost()->next);
}

/* ---- menu ---- */

/* skip in a menu belongs to the loop around it, if there is one. */
static void switch_push(char *end, char *subject, Type type)
{
    loop_push(end, loop_count == 0 ? NULL : innermost()->next);
    innermost()->first_case = case_count;
    innermost()->subject = subject;
    innermost()->subject_type = type;
}

char *switch_begin(ExprAttr subject)
{
    char *test_label = new_label();
    char *end = new_label();
    jump(test_label);
    switch_push(end, subject.place, subject.type);
    return test_label;
}

/* The cases are still checked against each other, but not against a type. */
char *switch_begin_broken(void)
{
    char *test_label = new_label();
    switch_push(new_label(), "?", type_error());
    return test_label;
}

void switch_case(ExprAttr value, int line, int col)
{
    char *label = label_here();
    Type subject = innermost()->subject_type;

    if (!type_is_error(subject) && !type_equal(subject, value.type))
        diag_error(D_SEMANTIC, line, col, "case %s is %s but the menu tests %s",
                   value.place, type_name(value.type), type_name(subject));

    /* duplicates: only this menu's cases, before the new one is added */
    for (int i = innermost()->first_case; i < case_count; i++)
        if (strcmp(cases[i].value, value.place) == 0)
        {
            diag_error(D_SEMANTIC, line, col, "duplicate case %s", value.place);
            break;
        }

    cases = grow_array(cases, case_count, &case_capacity, 32, sizeof *cases);
    cases[case_count].value = value.place;
    cases[case_count].label = label;
    case_count++;
}

void switch_end(const char *test_label, const char *default_label)
{
    const OpenLoop *menu = innermost();

    jump(menu->end);
    label_place(test_label);
    for (int i = menu->first_case; i < case_count; i++)
    {
        char *t = new_temp();
        quad_emit("EQ", menu->subject, cases[i].value, t);
        quad_emit("JNZ", t, NULL, cases[i].label);
    }
    jump(default_label != NULL ? default_label : menu->end);
    label_place(menu->end);
    switch_abandon();
}

void switch_abandon(void)
{
    case_count = innermost()->first_case;
    loop_pop();
}
