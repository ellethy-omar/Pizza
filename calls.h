/* calls.h - shared helpers for every kind of call (owner: M1, task T1.9).
 *
 * Used by:
 *   M1  plain function calls     f(a, b)          (call : IDENT '(' args_opt ')')
 *   M4  method calls             p.sum(1)         (T4.5)
 *   M4  constructor calls        bake Point(1, 2) (T4.4)
 *
 * Typical action:
 *     Symbol *f = sym_lookup($1);
 *     if (f == NULL) { diag_error(D_SEMANTIC, ...); $$ = expr_error(); }
 *     else {
 *         check_call_args(f, $3, @1.first_line, @1.first_column);
 *         $$ = emit_call(f->name, NULL, $3, f->type);
 *     }
 */
#ifndef CALLS_H
#define CALLS_H

#include <stdbool.h>
#include "types.h"
#include "symtab.h"

/* Checks a call against the callee's signature (param_count, param_type).
 *   - callee NULL: returns false without a message (the caller reports the
 *     undeclared name, since only it knows whether it was a function,
 *     method or class);
 *   - callee not a SYM_FUNC, SYM_METHOD or SYM_CTOR: one error;
 *   - wrong number of arguments: one error, argument types not checked;
 *   - otherwise one error per argument whose type is not assignable to its
 *     parameter (type_assignable: int -> float allowed, T_ERROR matches all).
 * args may be NULL (no arguments). Returns true when the call is correct. */
bool check_call_args(const Symbol *callee, const ArgList *args, int line, int col);

/* Emits the quads of a call and returns its value:
 *     PARAM self            only when self != NULL (methods: the object)
 *     PARAM arg             one per argument, left to right
 *     CALL  name, n, t      n counts self too; t is a new temp, left blank
 *                           when ret is T_VOID
 * name is what CALL shows: "add", "Point.sum", "Point.Point".
 * The result is {ret, t}; for T_VOID it is {T_VOID, ""}, so a rule that
 * uses the call as a value can report "void value used" by checking
 * type.kind == T_VOID. */
ExprAttr emit_call(const char *name, const char *self, const ArgList *args, Type ret);

/* A call used where a value is needed: an operand, an argument, an
 * initializer, a condition, or the left side of '.'. Hooked into
 * `postfix : call`; a call statement `f();` does not go through it.
 * If the call returns T_VOID (an 'empty' function or method), reports one
 * error at (line, col) and returns a T_ERROR value, so the expression around
 * it stays quiet. Any other call value is returned unchanged. */
ExprAttr call_as_value(ExprAttr call, int line, int col);

#endif /* CALLS_H */
