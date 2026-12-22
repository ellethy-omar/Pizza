/*
 * control.h - loops, conditions and menus (owner: M3).
 *
 * The quadruples of taste, knead, stir, slice and menu, and the jumps of
 * enough and skip. The loops and menus that are open are kept on a stack in
 * control.c. A label is a string such as "L1".
 */
#ifndef CONTROL_H
#define CONTROL_H

#include "types.h"

/* A new label placed here / an existing label placed here. */
char *label_here(void);
void label_place(const char *label);

/* taste. if_begin tests the condition and returns the label to place where
 * the block ends. When an otherwise follows, if_else places it instead and
 * returns the label to place at the very end. */
char *if_begin(ExprAttr cond, int line, int col);
char *if_else(const char *else_label);

/* knead. start is the label in front of the condition. loop_end closes it. */
void while_begin(char *start, ExprAttr cond, int line, int col);

/* stir. repeat_begin returns the label of the body; repeat_test goes between
 * the body and the condition (skip jumps there). */
char *repeat_begin(void);
void repeat_test(void);
void repeat_end(const char *start, ExprAttr cond, int line, int col);

/* slice, in the order of the source: for_test after the condition, for_body
 * after the step. start is the label in front of the condition. loop_end
 * closes it. */
typedef struct {
    char *step;   /* where the step starts */
    char *body;   /* where the body starts */
    char *end;    /* the loop's exit       */
} ForLabels;

ForLabels for_test(ExprAttr cond, int line, int col);
void for_body(const char *start, ForLabels labels);

/* Ends a knead or a slice: back to the next round, then the exit label. */
void loop_end(void);

/* A loop whose header could not be parsed: enough and skip in its body are
 * still accepted. loop_abandon closes it, without quadruples. */
void loop_begin_broken(void);
void loop_abandon(void);

/* enough and skip */
void loop_break(int line, int col);
void loop_continue(int line, int col);

/* menu. The bodies come first and the comparisons after them, so
 * switch_begin returns the label of the comparisons, for switch_end.
 * default_label is NULL without a houseSpecial. */
char *switch_begin(ExprAttr subject);
char *switch_begin_broken(void);   /* the subject could not be parsed */
void switch_case(ExprAttr value, int line, int col);
void switch_end(const char *test_label, const char *default_label);
void switch_abandon(void);         /* garbage among the cases */

#endif /* CONTROL_H */
