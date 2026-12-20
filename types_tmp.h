/* TEMPORARY copy of the Type part of M2's types.h (Phase2-Work-Division.md 6.2).
 * Delete this file when M2 pushes the real types.h, and change the one
 * #include "types_tmp.h" line in symtab.h to #include "types.h". */
#ifndef TYPES_TMP_H
#define TYPES_TMP_H

/* The meaning of a value, not how it was spelled (spelling is the lexer's job) */
typedef enum
{
    T_INT,    /* mozzarella */
    T_FLOAT,  /* ranch */
    T_BOOL,   /* oven */
    T_CHAR,   /* olive */
    T_STRING, /* dough */
    T_VOID,   /* empty (functions only) */
    T_CLASS,  /* an object of some class; the class name is in Type.cls */
    T_ERROR   /* already reported an error, so don't report it again */
} TypeKind;

typedef struct
{
    TypeKind kind;    /* which meaning from the list above */
    const char *cls;  /* class name, set only when kind == T_CLASS */
} Type;

#endif /* TYPES_TMP_H */
