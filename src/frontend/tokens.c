/* tokens.c - token name table (owner: M1, task T1.3). See tokens.h.
 *
 * Written by hand so it does not depend on Bison-internal tables. When a
 * keyword spelling changes in lexer.l, change its display name here too. */
#include <string.h>
#include "parser.tab.h"
#include "tokens.h"

typedef struct
{
    int tok;
    const char *contract; /* name in parser.y */
    const char *display;  /* name in error messages */
} TokenName;

static const TokenName table[] = {
    {KW_INT, "KW_INT", "'mozzarella'"},
    {KW_FLOAT, "KW_FLOAT", "'ranch'"},
    {KW_BOOL, "KW_BOOL", "'oven'"},
    {KW_CHAR, "KW_CHAR", "'olive'"},
    {KW_STRING, "KW_STRING", "'dough'"},
    {KW_VOID, "KW_VOID", "'empty'"},
    {KW_CONST, "KW_CONST", "'secretSauce'"},
    {KW_IF, "KW_IF", "'taste'"},
    {KW_ELSE, "KW_ELSE", "'otherwise'"},
    {KW_WHILE, "KW_WHILE", "'knead'"},
    {KW_REPEAT, "KW_REPEAT", "'stir'"},
    {KW_UNTIL, "KW_UNTIL", "'until'"},
    {KW_FOR, "KW_FOR", "'slice'"},
    {KW_SWITCH, "KW_SWITCH", "'menu'"},
    {KW_CASE, "KW_CASE", "'dish'"},
    {KW_DEFAULT, "KW_DEFAULT", "'houseSpecial'"},
    {KW_BREAK, "KW_BREAK", "'enough'"},
    {KW_CONTINUE, "KW_CONTINUE", "'skip'"},
    {KW_RETURN, "KW_RETURN", "'voila'"},
    {KW_CLASS, "KW_CLASS", "'recipe'"},
    {KW_NEW, "KW_NEW", "'bake'"},
    {KW_THIS, "KW_THIS", "'my'"},
    {IDENT, "IDENT", "identifier"},
    {INT_LIT, "INT_LIT", "integer literal"},
    {FLOAT_LIT, "FLOAT_LIT", "float literal"},
    {CHAR_LIT, "CHAR_LIT", "character literal"},
    {STRING_LIT, "STRING_LIT", "string literal"},
    {BOOL_LIT, "BOOL_LIT", "boolean literal"},
    {EQ, "EQ", "'=='"},
    {NE, "NE", "'!='"},
    {LE, "LE", "'<='"},
    {GE, "GE", "'>='"},
    {AND, "AND", "'&&'"},
    {OR, "OR", "'||'"},
};

#define TABLE_SIZE ((int)(sizeof table / sizeof table[0]))

const char *token_contract_name(int tok)
{
    for (int i = 0; i < TABLE_SIZE; i++)
        if (table[i].tok == tok)
            return table[i].contract;
    
    return NULL;
}

const char *token_display_name(const char *contract_name)
{
    if (contract_name == NULL)
        return NULL;
    
    for (int i = 0; i < TABLE_SIZE; i++)
        if (strcmp(table[i].contract, contract_name) == 0)
            return table[i].display;
    
    return NULL;
}
