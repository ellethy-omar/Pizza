/*
 * expr.h - literals, operators, variable declarations and assignment
 * (owner: M2, tasks T2.3 to T2.5).
 *
 * line and col say where a mistake is reported: the operator, the declared
 * name, or the '='.
 *
 * One mistake, one message: an operand of type T_ERROR was already reported,
 * so it never causes a second message. A comparison or a logical operator
 * always gives bool (its type does not depend on the operands), so the
 * expression around it can still be checked; a bad arithmetic operation gives
 * T_ERROR. The quad is emitted even after an error; main.c prints quads only
 * for programs without lexical or syntax errors.
 */
#ifndef EXPR_H
#define EXPR_H

#include <stdbool.h>
#include "types.h"

/* A literal needs no quad: its place is its own text, e.g. ASSIGN 5, , x */
ExprAttr literal_int(long long v);
ExprAttr literal_float(double v);
ExprAttr literal_char(long long c);
ExprAttr literal_string(const char *s); /* escapes kept as written */
ExprAttr literal_bool(bool v);

typedef enum
{
    OP_ARITH,    /* + - * /   int/float -> int or float      */
    OP_MOD,      /* %         int, int -> int                */
    OP_RELATION, /* < > <= >= numbers or chars -> bool       */
    OP_EQUALITY, /* == !=     numbers or the same type -> bool */
    OP_LOGIC     /* && ||     bool, bool -> bool             */
} OpKind;

/* Checks the operand types (R4.2) and emits one quad into a new temp, e.g.
 * ADD a, b, t1. quad is the opcode, text the operator as written. */
ExprAttr binary_op(const char *quad, const char *text, OpKind kind,
                   ExprAttr a, ExprAttr b, int line, int col);
ExprAttr unary_op(const char *quad, const char *text, ExprAttr a, int line, int col);

/* Adds a variable, constant or object to the current scope; init may be NULL.
 *
 * Done elsewhere by M4: an unknown class type (Banana b;) is reported by
 * check_class_type in `type : IDENT`, which gives T_ERROR so the initializer
 * adds no second message; declarations inside a class body go through
 * attr_declare (SYM_ATTR). */
void declare_variable(Type t, const char *name, bool is_const, const ExprAttr *init,
                      int line, int col);

/* The left side of '=': must be declared and hold a value that may change.
 * Otherwise reports it, once, and gives T_ERROR. */
LValue lvalue_name(char *name, int line, int col);
void assign(LValue target, ExprAttr value, int line, int col);

#endif /* EXPR_H */
