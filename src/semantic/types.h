/*
 * types.h - the types of the Pizza language and the values that grammar
 * rules pass to each other (owner: M2, task T2.1).
 *
 * Contract: Phase2-Work-Division.md 6.2. Frozen after Day 2: later changes
 * are additions only, announced to all four members.
 *
 * A Type describes what a value MEANS (int, float, a Point object ...), never
 * how it was spelled: T_INT, not "mozzarella". Spellings stay in lexer.l.
 */
#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>

/* ---------------------------------------------------------------- Type */

typedef enum
{
    T_INT,    /* mozzarella */
    T_FLOAT,  /* ranch */
    T_BOOL,   /* oven */
    T_CHAR,   /* olive */
    T_STRING, /* dough */
    T_VOID,   /* empty (function return type only) */
    T_CLASS,  /* an object of some class; the class name is in Type.cls */
    T_ERROR   /* an error was already reported here: matches every type,
                 so one mistake produces one message, not a chain */
} TypeKind;

typedef struct
{
    TypeKind kind;   /* which meaning from the list above */
    const char *cls; /* class name, set only when kind == T_CLASS */
} Type;

/* Making types */
Type type_make(TypeKind k);           /* any kind except T_CLASS */
Type type_class(const char *cls);     /* T_CLASS with that class name */
Type type_error(void);                /* T_ERROR */

/* Asking about types */
const char *type_name(Type t);        /* as written in a program: "mozzarella", "ranch", ..., the class name */
bool type_equal(Type a, Type b);      /* same kind (and same class); T_ERROR equals anything */
bool type_assignable(Type dst, Type src); /* dst = src allowed? int -> float yes; else exact */
bool type_is_error(Type t);
bool type_is_numeric(Type t);         /* int or float */

/* ------------------------------------------------------------ ExprAttr */

struct Symbol; /* symtab.h; only a pointer is stored here */

/* What every expression hands to the rule above it. */
typedef struct
{
    Type type;           /* the expression's type (T_ERROR after an error) */
    char *place;         /* where the value is: a temp "t3", a name "x",
                            or a literal "5", "2.5", "'a'", "\"hi\"", "true".
                            Always a heap string (never a string literal),
                            so it may be kept or freed by whoever owns it. */
    struct Symbol *sym;  /* the variable or constant when the expression is a
                            plain name, so assignment and use-before-init
                            checks can reach it; NULL otherwise */
    bool negated_zero;   /* -0, -0.0, -(-0): a zero although its place is a
                            temp; for the division by zero check */
} ExprAttr;

ExprAttr expr_attr(Type t, char *place); /* sym = NULL, negated_zero = false; place must be a heap string */
ExprAttr expr_error(void);               /* type T_ERROR, place: a new "?" string */

/* -------------------------------------------------------------- LValue */

/* The left side of '=' (added after the Day 2 freeze; an addition only).
 *   x = v;       object NULL       -> ASSIGN v, , x
 *   p.size = v;  object "p" (place) -> SETF   p, size, v   (M4 fills it) */
typedef struct
{
    Type type;          /* what may be stored there (T_ERROR: already reported) */
    char *name;         /* the variable, or the attribute after the '.' */
    char *object;       /* place of the object for a member; NULL for a name */
    struct Symbol *sym; /* the variable or attribute entry; NULL if unknown */
} LValue;

/* ------------------------------------------------------------- ArgList */

/* The arguments of a call, in order: f(a, b + 1) holds two ExprAttr.
 * Used by M1 (T1.9, plain calls) and M4 (method calls, bake). */
typedef struct
{
    int count;
    int capacity;
    ExprAttr *items;
} ArgList;

ArgList *arglist_new(void);                      /* empty list */
ArgList *arglist_append(ArgList *list, ExprAttr arg); /* returns list */

#endif /* TYPES_H */
