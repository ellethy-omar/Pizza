#ifndef CLASSES_H
#define CLASSES_H

#include <stdbool.h>
#include "types.h"

typedef struct
{
    char *name;
    Type type;
    int line;
    int col;
} Param;

typedef struct
{
    int count;
    int capacity;
    Param *items;
} ParamList;

ParamList *paramlist_new(void);
ParamList *paramlist_append(ParamList *list, Type type, char *name, int line, int col);

char *func_begin(Type ret, const char *name, const ParamList *params, int line, int col);
char *ctor_begin(const char *name, const ParamList *params, int line, int col);
void func_end(const char *label);
void func_abandon(void);
void func_return(const ExprAttr *value, int line, int col);

char *class_begin(char *name, int line, int col);
void class_end(const char *name);
void class_abandon(void);
void attr_declare(Type type, const char *name, bool is_const, const ExprAttr *init, int line, int col);
Type check_class_type(const char *name, int line, int col);
ExprAttr object_new(const char *name, const ArgList *args, int line, int col);

ExprAttr name_value(const char *name, int line, int col);
ExprAttr this_value(int line, int col);
ExprAttr member_read(ExprAttr object, const char *name, int line, int col);
void member_assign(ExprAttr object, const char *name, ExprAttr value, int line, int col);
ExprAttr method_call(ExprAttr object, const char *name, const ArgList *args, int line, int col);

#endif
