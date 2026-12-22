#ifndef SYMTAB_H
#define SYMTAB_H

#include <stdbool.h>   /* gives us bool, true, false */
#include "types.h" /* Type (M2) */
#include <stdio.h>


typedef struct Symbol Symbol;
typedef struct Scope Scope;

/* What category of symbol this is */
typedef enum
{
    SYM_VAR,    /* ordinary variable */
    SYM_CONST,  /* secretSauce constant */
    SYM_PARAM,  /* function parameter */
    SYM_FUNC,   /* function */
    SYM_CLASS,  /* class */
    SYM_ATTR,   /* class attribute */
    SYM_METHOD, /* class method */
    SYM_CTOR,   /* class constructor */
    SYM_OBJECT  /* object of a class */
} SymKind;

/* What kind of region a scope is */
typedef enum
{
    SC_GLOBAL,   /* top level of the file */
    SC_BLOCK,    /* a plain { } block */
    SC_FUNCTION, /* a function's parameters and body */
    SC_CLASS     /* the members of a class */
} ScopeKind;

/* One card in a scope's pile */
struct Symbol
{
    char *name;       /* the word as written, e.g. x, y, sum_list */
    char *place;      /* its name in the quadruples: the same word, or word@scope
                         when that would be mixed up with another name, e.g. i@4 */
    SymKind kind;     /* category: variable, constant, function, ... */
    Type type;        /* what the value means: int, float, bool, ... */
    int scope_id;     /* id of the scope this symbol lives in */
    int line;         /* line where it was declared (for error messages) */
    bool initialized; /* has a value been assigned yet? */
    bool used;        /* has it been read yet? (for the unused warning) */
    Symbol *next;     /* next card in the same scope's pile */
    /* Only for M4 to Use*/
    int param_count;  /* how many parameters there are. 0 for no parameters, and for anything that isn't a function. */
    Type *param_type; /* the start of an array of Type values, in order. The first parameter's type is element 0. NULL when there are none.*/
    Scope *members;   /* the class's own scope. NULL for anything that isn't a class. */
};

/* One box: a region of the program with its own pile of cards */
struct Scope
{
    int id;               /* number shown in the printed table */
    ScopeKind kind;       /* global, block, function or class */
    char *owner;          /* whose scope it is, e.g. main, Point */
    Scope *parent;        /* the scope that contains this one (NULL for global) */
    Symbol *first_symbol; /* start of this scope's pile of cards */
    Symbol *last_symbol;  /* end of this scope's pile of cards */
    Scope *next;          /* next scope in the list of ALL scopes, for printing */
};

// tools that will be used by parser action functions to list inside the table

Scope *scope_enter(ScopeKind k, const char *owner);                /* Opens a new scope inside the current one, makes it current, and RETURNS it (M4: store it in a class symbol's members; others may ignore it) */
void scope_exit(void);                                             /* reports unused variables */
Symbol *sym_insert(const char *name, SymKind k, Type t, int line); /* NULL = duplicate */
Symbol *sym_lookup(const char *name);                              /* innermost to global */
Symbol *sym_lookup_local(const char *name);
Symbol *class_lookup(const char *name);
Symbol *class_member(Symbol *cls, const char *name);
void symtab_print(FILE *out);

/*
M4's func_def    : opens FUNCTION scope, adds params, sets flag = 1
my block rule    : sees flag = 1 → skips scope_enter, sets flag = 0
                   (a normal block finds flag = 0 → opens its own scope)
M4's func_def    : at the end, closes the FUNCTION scope
*/

extern bool in_function_body;

#endif /* SYMTAB_H */
