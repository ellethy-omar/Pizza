/* TEMPORARY stand-in for M2's quad.h / quad.c (Phase2-Work-Division.md 6.2).
 * Same function names and signatures as the plan, so parser.y code written
 * against this keeps working when M2's real module lands.
 * When M2 pushes quad.h/quad.c: delete quad_tmp.h and quad_tmp.c, change the
 * #include "quad_tmp.h" line in parser.y to #include "quad.h", and replace
 * quad_tmp.c with quad.c in the Makefile. */
#ifndef QUAD_TMP_H
#define QUAD_TMP_H

#include <stdio.h>

/* Store one quadruple: OP arg1, arg2, result. Pass NULL for an empty field. */
void quad_emit(const char *op, const char *a1, const char *a2, const char *res);

char *new_temp(void);   /* "t1", "t2", ... (caller may keep the string)  */
char *new_label(void);  /* "L1", "L2", ... (caller may keep the string)  */

void quad_disable(void);       /* after a syntax error: stop recording quads */
void quad_print(FILE *out);    /* one quad per line: OP a1, a2, res          */

#endif /* QUAD_TMP_H */
