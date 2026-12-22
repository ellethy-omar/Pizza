#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calls.h"
#include "classes.h"
#include "diag.h"
#include "memoryAllocation.h"
#include "quad.h"
#include "symtab.h"
#include "vars.h"

typedef struct FunctionContext
{
    bool active;
    char *label;
    Type ret;
    int line;
    int col;
    bool has_return;
    int first_quad; /* where its quadruples start */
    struct FunctionContext *outer; /* the function this one is (wrongly) inside */
} FunctionContext;

typedef struct ClassNode
{
    Symbol *cls;
    struct ClassNode *next;
} ClassNode;

/* What class_begin() replaces, for a class that is (wrongly) inside another
 * class or a function. */
typedef struct ClassContext
{
    const char *name;
    Symbol *symbol;
    Scope *members;
    int new_before_ctor_line;
    FunctionContext function;
    struct ClassContext *outer;
} ClassContext;

static FunctionContext current;
static ClassContext *outer_classes = NULL;
static ClassNode *declared_classes = NULL;
static const char *current_class = NULL;
static Symbol *current_class_symbol = NULL;
static Scope *current_members = NULL;
static int new_before_ctor_line = 0;

ParamList *paramlist_new(void)
{
    ParamList *list = xmalloc(sizeof *list);
    list->count = 0;
    list->capacity = 0;
    list->items = NULL;
    return list;
}

ParamList *paramlist_append(ParamList *list, Type type, char *name, int line, int col)
{
    list->items = grow_array(list->items, list->count, &list->capacity, 4, sizeof *list->items);
    Param p = {name, type, line, col};
    list->items[list->count++] = p;
    return list;
}

static char *make_label(const char *cls, const char *name)
{
    const char *owner = cls ? cls : "";
    const char *dot = cls ? "." : "";
    size_t size = strlen(owner) + strlen(dot) + strlen(name) + 1;
    char *label = xmalloc(size);
    snprintf(label, size, "%s%s%s", owner, dot, name);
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
    s->param_type = xmalloc((size_t)params->count * sizeof *s->param_type);
    for (int i = 0; i < params->count; i++)
        s->param_type[i] = params->items[i].type;
}

static char *enter_body(Type ret, const char *name, const ParamList *params, int line, int col)
{
    FunctionContext *outer = NULL;
    if (current.active)
    {
        outer = xmalloc(sizeof *outer);
        *outer = current;
    }
    current.outer = outer;
    current.active = true;
    current.label = make_label(current_class, name);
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
    current.first_quad = quad_count();
    quad_emit("FUNC", current.label, NULL, NULL);
    return current.label;
}

static void leave_body(void)
{
    scope_exit();
    in_function_body = false;
    FunctionContext *outer = current.outer;
    if (outer != NULL)
    {
        current = *outer;
        free(outer);
        return;
    }
    current.label = NULL;
    current.active = false;
}

char *func_begin(Type ret, const char *name, const ParamList *params, int line, int col)
{
    /* directly in a class, not in the body of one of its methods */
    bool is_method = current_class != NULL && !current.active;
    declare_callable(is_method ? SYM_METHOD : SYM_FUNC, ret, name, params, line, col);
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
    /* after a syntax error the body may be incomplete, and has no quadruples */
    if (current.ret.kind != T_VOID && diag_count(D_SYNTAX) == 0)
    {
        if (!current.has_return)
            diag_error(D_SEMANTIC, current.line, current.col, "'%s' must return a value of type %s",
                       label, type_name(current.ret));
        else if (quad_end_reachable(current.first_quad))
            diag_warning(current.line, current.col, "'%s' may end without a 'voila'", label);
    }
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
    {
        report_duplicate(name, line, col);
        Symbol unlisted = {.name = name, .kind = SYM_CLASS, .type = type_class(name), .line = line};
        cls = xmalloc(sizeof *cls);
        *cls = unlisted;
    }
    else
    {
        ClassNode *node = xmalloc(sizeof *node);
        node->cls = cls;
        node->next = declared_classes;
        declared_classes = node;
    }

    ClassContext *outer = xmalloc(sizeof *outer);
    *outer = (ClassContext){current_class, current_class_symbol, current_members, new_before_ctor_line, current, outer_classes};
    outer_classes = outer;
    current = (FunctionContext){0};

    current_class = name;
    current_class_symbol = cls;
    current_members = scope_enter(SC_CLASS, name);
    cls->members = current_members;
    new_before_ctor_line = 0;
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
    ClassContext *outer = outer_classes;
    current_class = outer->name;
    current_class_symbol = outer->symbol;
    current_members = outer->members;
    new_before_ctor_line = outer->new_before_ctor_line;
    current = outer->function;
    outer_classes = outer->outer;
    free(outer);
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
    quad_emit("SETF", "my", name, init->place);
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
        char *label = make_label(name, name);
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

ExprAttr name_value(const char *name, int line, int col)
{
    Symbol *s = sym_lookup(name);
    if (s == NULL)
    {
        diag_error(D_SEMANTIC, line, col, "'%s' is not declared", name);
        return expr_error();
    }
    if (s->kind == SYM_FUNC || s->kind == SYM_CLASS || s->kind == SYM_METHOD || s->kind == SYM_CTOR)
    {
        diag_error(D_SEMANTIC, line, col, "'%s' is not a variable", name);
        return expr_error();
    }
    if (current_members != NULL && s->scope_id == current_members->id)
    {
        diag_error(D_SEMANTIC, line, col, "'%s' is an attribute, use 'my.%s'", name, name);
        return expr_error();
    }
    use_variable(s, line, col); /* M2 (T2.6): marks it used; use before initialization */
    ExprAttr value = expr_attr(s->type, xstrdup(s->place));
    value.sym = s;
    return value;
}

ExprAttr this_value(int line, int col)
{
    if (current_class == NULL)
    {
        diag_error(D_SEMANTIC, line, col, "'my' used outside a class");
        return expr_error();
    }
    return expr_attr(type_class(current_class), xstrdup("my"));
}

static Symbol *class_of_type(const char *name)
{
    if (current_class != NULL && strcmp(name, current_class) == 0)
        return current_class_symbol;
    for (ClassNode *node = declared_classes; node != NULL; node = node->next)
        if (strcmp(node->cls->name, name) == 0)
            return node->cls;
    return NULL;
}

static Symbol *find_member(ExprAttr object, const char *name, bool want_method, int line, int col)
{
    if (type_is_error(object.type))
        return NULL;
    if (object.type.kind != T_CLASS)
    {
        diag_error(D_SEMANTIC, line, col, "cannot access '%s': a value of type %s is not an object",
                   name, type_name(object.type));
        return NULL;
    }

    const char *cls = object.type.cls;
    Symbol *member = class_member(class_of_type(cls), name);
    if (member == NULL || member->kind == SYM_CTOR)
    {
        diag_error(D_SEMANTIC, line, col, "class '%s' has no %s '%s'",
                   cls, want_method ? "method" : "attribute", name);
        return NULL;
    }
    if ((member->kind == SYM_METHOD) != want_method)
    {
        diag_error(D_SEMANTIC, line, col, "'%s' is %s of class '%s', not %s", name,
                   want_method ? "an attribute" : "a method", cls,
                   want_method ? "a method" : "an attribute");
        return NULL;
    }
    member->used = true;
    return member;
}

ExprAttr member_read(ExprAttr object, const char *name, int line, int col)
{
    Symbol *attr = find_member(object, name, false, line, col);
    if (attr == NULL)
        return expr_error();
    char *result = new_temp();
    quad_emit("GETF", object.place, name, result);
    return expr_attr(attr->type, result);
}

void member_assign(ExprAttr object, const char *name, ExprAttr value, int line, int col)
{
    Symbol *attr = find_member(object, name, false, line, col);
    if (attr == NULL)
        return;
    if (attr->kind == SYM_CONST)
        diag_error(D_SEMANTIC, line, col, "cannot assign to constant attribute '%s'", name);
    else if (!type_assignable(attr->type, value.type))
        diag_error(D_SEMANTIC, line, col, "cannot assign a value of type %s to attribute '%s' of type %s",
                   type_name(value.type), name, type_name(attr->type));
    quad_emit("SETF", object.place, name, value.place);
    attr->initialized = true;
}

ExprAttr method_call(ExprAttr object, const char *name, const ArgList *args, int line, int col)
{
    Symbol *method = find_member(object, name, true, line, col);
    if (method == NULL)
        return expr_error();
    if (diag_count(D_SYNTAX) == 0)
        check_call_args(method, args, line, col);
    char *label = make_label(object.type.cls, name);
    ExprAttr result = emit_call(label, object.place, args, method->type);
    free(label);
    return result;
}
