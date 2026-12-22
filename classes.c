#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calls.h"
#include "classes.h"
#include "diag.h"
#include "quad.h"
#include "symtab.h"

typedef struct
{
    bool active;
    char *label;
    Type ret;
    int line;
    int col;
    bool has_return;
} FunctionContext;

static FunctionContext current;
static const char *current_class = NULL;
static Symbol *current_class_symbol = NULL;
static int new_before_ctor_line = 0;

static void *xrealloc(void *old, size_t size)
{
    void *p = realloc(old, size);
    if (p == NULL)
    {
        fprintf(stderr, "classes: out of memory\n");
        exit(2);
    }
    return p;
}

ParamList *paramlist_new(void)
{
    ParamList *list = xrealloc(NULL, sizeof *list);
    list->count = 0;
    list->capacity = 0;
    list->items = NULL;
    return list;
}

ParamList *paramlist_append(ParamList *list, Type type, char *name, int line, int col)
{
    if (list->count == list->capacity)
    {
        list->capacity = list->capacity ? 2 * list->capacity : 4;
        list->items = xrealloc(list->items, (size_t)list->capacity * sizeof *list->items);
    }
    Param p = {name, type, line, col};
    list->items[list->count++] = p;
    return list;
}

static char *make_label(const char *name)
{
    const char *cls = current_class ? current_class : "";
    const char *dot = current_class ? "." : "";
    size_t size = strlen(cls) + strlen(dot) + strlen(name) + 1;
    char *label = xrealloc(NULL, size);
    snprintf(label, size, "%s%s%s", cls, dot, name);
    return label;
}

static void report_duplicate(const char *name, int line, int col)
{
    diag_error(D_SEMANTIC, line, col, "'%s' is already declared in this scope (line %d)",
               name, sym_lookup_local(name)->line);
}

static void declare_callable(SymKind kind, Type ret, const char *name, const ParamList *params, int line, int col)
{
    Symbol *s = sym_insert(name, kind, ret, line);
    if (s == NULL)
    {
        report_duplicate(name, line, col);
        return;
    }
    if (params->count == 0)
        return;
    s->param_count = params->count;
    s->param_type = xrealloc(NULL, (size_t)params->count * sizeof *s->param_type);
    for (int i = 0; i < params->count; i++)
        s->param_type[i] = params->items[i].type;
}

static char *enter_body(Type ret, const char *name, const ParamList *params, int line, int col)
{
    current.active = true;
    current.label = make_label(name);
    current.ret = ret;
    current.line = line;
    current.col = col;
    current.has_return = false;

    scope_enter(SC_FUNCTION, current.label);
    in_function_body = true;
    for (int i = 0; i < params->count; i++)
    {
        const Param *p = &params->items[i];
        Symbol *s = sym_insert(p->name, SYM_PARAM, p->type, p->line);
        if (s == NULL)
            report_duplicate(p->name, p->line, p->col);
        else
            s->initialized = true;
    }
    quad_emit("FUNC", current.label, NULL, NULL);
    return current.label;
}

static void leave_body(void)
{
    scope_exit();
    in_function_body = false;
    current.label = NULL;
    current.active = false;
}

char *func_begin(Type ret, const char *name, const ParamList *params, int line, int col)
{
    declare_callable(current_class ? SYM_METHOD : SYM_FUNC, ret, name, params, line, col);
    return enter_body(ret, name, params, line, col);
}

char *ctor_begin(const char *name, const ParamList *params, int line, int col)
{
    Type ret = type_make(T_VOID);
    Symbol *old = sym_lookup_local(name);

    if (strcmp(name, current_class) != 0)
        diag_error(D_SEMANTIC, line, col, "constructor '%s' must have the same name as its class '%s'",
                   name, current_class);
    else if (old != NULL && old->kind == SYM_CTOR)
        diag_error(D_SEMANTIC, line, col, "class '%s' already has a constructor (line %d)",
                   name, old->line);
    else
    {
        declare_callable(SYM_CTOR, ret, name, params, line, col);
        if (new_before_ctor_line > 0)
            diag_error(D_SEMANTIC, line, col, "constructor '%s' must be declared before the object created at line %d",
                       name, new_before_ctor_line);
    }

    return enter_body(ret, name, params, line, col);
}

void func_end(const char *label)
{
    if (current.ret.kind != T_VOID && !current.has_return && diag_count(D_SYNTAX) == 0)
        diag_error(D_SEMANTIC, current.line, current.col, "'%s' must return a value of type %s",
                   label, type_name(current.ret));
    quad_emit("ENDFUNC", label, NULL, NULL);
    leave_body();
}

void func_abandon(void)
{
    leave_body();
}

void func_return(const ExprAttr *value, int line, int col)
{
    if (!current.active)
    {
        diag_error(D_SEMANTIC, line, col, "return outside a function");
        return;
    }
    current.has_return = true;

    if (value == NULL)
    {
        if (current.ret.kind != T_VOID)
            diag_error(D_SEMANTIC, line, col, "'%s' must return a value of type %s",
                       current.label, type_name(current.ret));
    }
    else if (current.ret.kind == T_VOID)
        diag_error(D_SEMANTIC, line, col, "'%s' cannot return a value", current.label);
    else if (!type_assignable(current.ret, value->type))
        diag_error(D_SEMANTIC, line, col, "'%s' must return %s, not %s",
                   current.label, type_name(current.ret), type_name(value->type));

    quad_emit("RET", value ? value->place : NULL, NULL, NULL);
}

char *class_begin(char *name, int line, int col)
{
    Symbol *cls = sym_insert(name, SYM_CLASS, type_class(name), line);
    if (cls == NULL)
        report_duplicate(name, line, col);

    current_class = name;
    current_class_symbol = cls ? cls : class_lookup(name);
    new_before_ctor_line = 0;

    Scope *members = scope_enter(SC_CLASS, name);
    if (cls != NULL)
        cls->members = members;
    quad_emit("CLASS", name, NULL, NULL);
    return name;
}

void class_end(const char *name)
{
    quad_emit("ENDCLASS", name, NULL, NULL);
    class_abandon();
}

void class_abandon(void)
{
    scope_exit();
    current_class = NULL;
    current_class_symbol = NULL;
}

void attr_declare(Type type, const char *name, bool is_const, const ExprAttr *init, int line, int col)
{
    Symbol *s = sym_insert(name, is_const ? SYM_CONST : SYM_ATTR, type, line);
    if (s == NULL)
        report_duplicate(name, line, col);
    else if (is_const)
        s->used = true;

    if (init == NULL)
        return;
    if (!type_assignable(type, init->type))
        diag_error(D_SEMANTIC, line, col, "cannot initialize '%s' of type %s with a value of type %s",
                   name, type_name(type), type_name(init->type));
    quad_emit("SETF", "this", name, init->place);
    if (s != NULL)
        s->initialized = true;
}

static Symbol *find_class(const char *name)
{
    if (current_class != NULL && strcmp(name, current_class) == 0)
        return current_class_symbol;
    return class_lookup(name);
}

Type check_class_type(const char *name, int line, int col)
{
    if (find_class(name) != NULL)
        return type_class(name);
    diag_error(D_SEMANTIC, line, col, "'%s' is not a declared class", name);
    return type_error();
}

static Symbol *find_constructor(Symbol *cls)
{
    Symbol *member = class_member(cls, cls->name);
    return member != NULL && member->kind == SYM_CTOR ? member : NULL;
}

ExprAttr object_new(const char *name, const ArgList *args, int line, int col)
{
    Type type = check_class_type(name, line, col);
    if (type_is_error(type))
        return expr_error();

    Symbol *cls = find_class(name);
    Symbol *ctor = find_constructor(cls);
    char *object = new_temp();
    quad_emit("NEW", name, NULL, object);

    if (ctor != NULL)
    {
        if (diag_count(D_SYNTAX) == 0)
            check_call_args(ctor, args, line, col);
        size_t size = 2 * strlen(name) + 2;
        char *label = xrealloc(NULL, size);
        snprintf(label, size, "%s.%s", name, name);
        emit_call(label, object, args, ctor->type);
        free(label);
    }
    else if (args->count > 0)
    {
        if (diag_count(D_SYNTAX) == 0)
            diag_error(D_SEMANTIC, line, col, "no constructor is declared for class '%s', so it takes no arguments", name);
    }
    else if (cls == current_class_symbol)
        new_before_ctor_line = line;

    return expr_attr(type, object);
}
