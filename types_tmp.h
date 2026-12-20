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

/* TEMPORARY stand-in for M2's type_name (same signature as the plan's 6.2).
 * "static inline" so every .c file that includes this header gets its own
 * copy and the linker never sees two definitions. Deleted with this file. */
static inline const char *type_name(Type t)
{
    switch (t.kind)
    {
    case T_INT:
        return "int";
    case T_FLOAT:
        return "float";
    case T_BOOL:
        return "bool";
    case T_CHAR:
        return "char";
    case T_STRING:
        return "string";
    case T_VOID:
        return "void";
    case T_CLASS:
        return t.cls ? t.cls : "class"; /* show the class name, e.g. Point */
    case T_ERROR:
        return "error";
    }
    return "?";
}

#endif /* TYPES_TMP_H */
