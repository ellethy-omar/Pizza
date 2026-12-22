/*
 * quad.h - quadruples: the intermediate code the compiler outputs
 * (owner: M2, task T2.2).
 *
 * Contract: Phase2-Work-Division.md 6.2 (functions) and 6.3 (opcodes).
 * Frozen after Day 2: later changes are additions only.
 *
 * A quadruple is one small instruction with up to four parts:
 *     OP  arg1, arg2, result          e.g.  ADD 2, t1, t2   means t2 = 2 + t1
 *
 * Printed format (fixed, because golden test files depend on it):
 *   - the opcode padded to 8 columns, then the fields separated by ", ";
 *   - an empty field is left blank:              ASSIGN   t2, , x
 *   - trailing empty fields are dropped:         FUNC     main
 *                                                LABEL    , , L1
 *   - an opcode with no fields stands alone:     RET
 *
 * Numbering: temporaries are t1, t2, ... and labels L1, L2, ... in the
 * order they are requested, counted over the whole program, never reused.
 */
#ifndef QUAD_H
#define QUAD_H

#include <stdbool.h>
#include <stdio.h>

/* Record one quadruple. Pass NULL (or "") for an empty field. The strings
 * are copied, so the caller may free or reuse its own. Does nothing after
 * quad_disable(). */
void quad_emit(const char *op, const char *a1, const char *a2, const char *res);

char *new_temp(void);  /* "t1", "t2", ...: a new string the caller may keep */
char *new_label(void); /* "L1", "L2", ...: a new string the caller may keep */

void quad_disable(void);    /* after a syntax error: stop recording quads */
void quad_print(FILE *out); /* every recorded quad, one per line, in order */

int quad_count(void); /* how many quads were recorded */

/* Can a run that starts at quad number `first` get past the last quad recorded
 * so far? Follows the jumps and stops at RET. A condition that is the literal
 * true or false goes one way only; any other may go both ways. */
bool quad_end_reachable(int first);
void quad_reset(void); /* forget everything, restart numbering (unit tests) */

#endif /* QUAD_H */
