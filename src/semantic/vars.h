/*
 * vars.h - checks on reading a variable (owner: M2, task T2.6).
 *
 * Contract: Phase2-Work-Division.md 6.2, "use_variable(sym, line, col) by
 * M2, called from M4's postfix : IDENT" (in classes.c, name_value).
 */
#ifndef VARS_H
#define VARS_H

#include "symtab.h"

/* Call when the value of `s` is READ (not when it is assigned).
 *   - marks it used (M3's "declared but never used" warning reads this);
 *   - reports "used before initialization" (R4.3) when a plain variable is
 *     read before any declaration initializer or assignment gave it a value.
 *
 * The check follows program text order, like the rest of the one-pass
 * compiler: an assignment counts once it appears above the read, whichever
 * branch or loop it is in. Each variable is reported at most once, at its
 * first uninitialized read. Constants and parameters always have a value. */
void use_variable(Symbol *s, int line, int col);

void vars_reset(void); /* forget which variables were reported (unit tests) */

#endif /* VARS_H */
