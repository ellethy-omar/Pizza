#include "symtab.h"
#include <stdlib.h>
#include <string.h>

/* ---- file-private state (static) ---- */
static Scope *current_scope = NULL; /* scope the parser is inside right now */
static Scope *first_scope = NULL;   /* start of the list of ALL scopes */
static Scope *last_scope = NULL;    /* end of that list, for appending new scopes */
static int next_scope_id = 1;       /* id the next new scope gets (1, 2, 3, ...) */

/* ---- shared with M4 (declared extern in symtab.h) ---- */
bool in_function_body = false;

/* == Helpers == */

/* make one scope, make it current, and hand it back to the caller */
static Scope *make_scope(ScopeKind k, const char *owner)
{
    /* 1. Create the new scope in memory */
    Scope *s = malloc(sizeof(Scope));
    if (s == NULL)
    {
        fprintf(stderr, "make_scope: out of memory\n");
        exit(1);
    }

    /* 2. Fill in its fields */
    s->id = next_scope_id++;
    s->kind = k;
    s->owner = owner ? strdup(owner) : NULL;
    s->parent = current_scope; /* NULL for the global scope */
    s->first_symbol = NULL;
    s->last_symbol = NULL; /* empty pile has no last card either */
    s->next = NULL;

    /* 3. Add it to the end of the list of ALL scopes */
    if (last_scope)
        last_scope->next = s;
    else
        first_scope = s;
    last_scope = s;

    /* 4. Make it the current scope */
    current_scope = s;

    /* 5. Give it back, so callers can keep a pointer to it */
    return s;
}

/* make sure the global scope exists */
static void ensure_global(void)
{
    if (current_scope == NULL)
        make_scope(SC_GLOBAL, "global");
}

/* which kinds of symbols get an "unused" warning */
/* if the variable is in scope and not used i should warn user about it*/
static bool should_check_unused(const Symbol *s)
{
    switch (s->kind)
    {
    case SYM_VAR:
    case SYM_CONST:
        return true;
    default:
        return false; /* params, funcs, classes, members */
    }
}

/* search ONE scope's pile for a name (pure search, no side effects) */
static Symbol *find_in_scope(const Scope *scope, const char *name)
{
    /* 1. Nothing to search, or nothing to search for */
    if (scope == NULL || name == NULL)
        return NULL;

    /* 2. Walk the pile from first_symbol, following next */
    for (Symbol *s = scope->first_symbol; s != NULL; s = s->next)
    {
        /* 3. Compare names; return the matching card */
        if (strcmp(s->name, name) == 0)
            return s;
    }

    /* 4. Loop ended: not in this scope */
    return NULL;
}

static const char *sym_kind_name(SymKind k)
{
    switch (k)
    {
    case SYM_VAR:
        return "VAR";
    case SYM_CONST:
        return "CONST";
    case SYM_PARAM:
        return "PARAM";
    case SYM_FUNC:
        return "FUNC";
    case SYM_CLASS:
        return "CLASS";
    case SYM_ATTR:
        return "ATTR";
    case SYM_METHOD:
        return "METHOD";
    case SYM_CTOR:
        return "CTOR";
    case SYM_OBJECT:
        return "OBJECT";
    }
    return "?"; /* unknown value */
}

static const char *scope_kind_name(ScopeKind k)
{
    switch (k)
    {
    case SC_GLOBAL:
        return "global";
    case SC_BLOCK:
        return "block";
    case SC_FUNCTION:
        return "function";
    case SC_CLASS:
        return "class";
    }
    return "?";
}

/* == Core functions == */

/* Opens a new scope inside the current one, makes it current, and returns it
 * (M4 stores it in a class symbol's `members`; everyone else can ignore it). */
Scope *scope_enter(ScopeKind k, const char *owner)
{
    ensure_global();
    return make_scope(k, owner);
}

/* reports unused variables */
void scope_exit(void)
{
    // a safeguard to prevent exit before creating global variable
    ensure_global();

    // 1. if it is a global scope, skip it we wont create another one
    if (current_scope->parent == NULL)
        return;

    // 2. Go through the cards of the current scope
    for (Symbol *s = current_scope->first_symbol; s != NULL; s = s->next)
    {
        // 3. Warn about cards that should be checked and were never used
        if (should_check_unused(s) && !s->used)
            fprintf(stderr, "warning: line %d: '%s' declared but never used\n",   /* TODO(M1): diag_warning (needs a column too) */
                    s->line, s->name);
    }

    // 4. Go back to the parent scope
    current_scope = current_scope->parent;
}

/* NULL = duplicate */
Symbol *sym_insert(const char *name, SymKind k, Type t, int line)
{
    /* Make sure a current scope exists */
    ensure_global();

    /* No name, nothing to insert */
    if (name == NULL)
        return NULL;

    /* Duplicate in this scope only (shadowing an outer name is allowed) */
    if (sym_lookup_local(name) != NULL)
        return NULL;

    /* allocate the card */
    Symbol *s = malloc(sizeof(Symbol));
    if (s == NULL)
    {
        fprintf(stderr, "sym_insert: out of memory\n");
        exit(1);
    }

    /* fill in every field */
    s->name = strdup(name); /* own copy of the string */
    s->kind = k;
    s->type = t; /* struct copied by value */
    s->scope_id = current_scope->id;
    s->line = line;
    s->initialized = false;
    s->used = false;
    s->next = NULL;
    s->param_count = 0; /* M4 fills these in for functions */
    s->param_type = NULL;
    s->members = NULL; /* set for classes */

    if (s->name == NULL) /* strdup can fail too */
    {
        fprintf(stderr, "sym_insert: out of memory\n");
        exit(1);
    }

    /* add it to the end of the pile */
    if (current_scope->last_symbol == NULL)
        current_scope->first_symbol = s; /* pile was empty */
    else
        current_scope->last_symbol->next = s; /* link after the old last card */

    current_scope->last_symbol = s; /* s is the new last card */

    return s;
}

/* innermost to global */
Symbol *sym_lookup(const char *name)
{
    // a safeguard to prevent lookup without creating a scope
    ensure_global();
    Scope *sc = current_scope;

    // when i reach to the parent of global (NULL) stop
    while (sc != NULL)
    {
        Symbol *s = find_in_scope(sc, name);

        // if u found something return it
        if (s != NULL)
        {
            return s;
        }

        // we still didnt find, go to the parent
        sc = sc->parent;
    }

    return NULL;
}

Symbol *sym_lookup_local(const char *name)
{
    // a safeguard to prevent lookup without creating a scope
    ensure_global();
    return find_in_scope(current_scope, name);
}

Symbol *class_lookup(const char *name)
{
    // safeguard for the name
    if (name == NULL)
        return NULL;

    // nearest card with that name (walks outward through the parents)
    Symbol *found = sym_lookup(name);

    // nothing found: not declared anywhere *
    if (found == NULL)
        return NULL;

    // Only a class counts
    if (found->kind == SYM_CLASS)
        return found;

    return NULL; /* a variable, function, ... with that name */
}

Symbol *class_member(Symbol *cls, const char *name)
{
    // not a class, or the class has no members scope yet
    if (cls == NULL || cls->kind != SYM_CLASS || cls->members == NULL)
        return NULL;

    // nothing to search for
    if (name == NULL)
        return NULL;

    // search ONLY the class's own scope
    return find_in_scope(cls->members, name);
}

void symtab_print(FILE *out)
{
    if (out == NULL)
        return;

    /* header line: always printed, so the output has the same shape */
    fprintf(out, "%-14s %-8s %-12s %-5s %-9s %-14s %-5s %-5s %-5s %s\n",
            "name", "kind", "type", "scope", "scopekind", "owner", "line", "init", "used", "signature");

    /* outer loop: every scope, in creation order */
    for (Scope *sc = first_scope; sc != NULL; sc = sc->next)
    {
        /* inner loop: every card in this scope, in declaration order */
        for (Symbol *s = sc->first_symbol; s != NULL; s = s->next)
        {
            fprintf(out, "%-14s %-8s %-12s %-5d %-9s %-14s %-5d %-5s %-5s ",
                    s->name,
                    sym_kind_name(s->kind),
                    type_name(s->type),
                    sc->id,
                    scope_kind_name(sc->kind),
                    sc->owner ? sc->owner : "-",
                    s->line,
                    s->initialized ? "yes" : "no",
                    s->used ? "yes" : "no");

            /* signature: only functions, methods and constructors */
            if (s->kind == SYM_FUNC || s->kind == SYM_METHOD || s->kind == SYM_CTOR)
            {
                fputc('(', out);
                for (int i = 0; i < s->param_count; i++)
                {
                    if (i > 0)
                        fputs(", ", out);
                    fputs(type_name(s->param_type[i]), out);
                }
                fputc(')', out);
            }
            else
            {
                fputc('-', out);
            }

            fputc('\n', out);
        }
    }
}