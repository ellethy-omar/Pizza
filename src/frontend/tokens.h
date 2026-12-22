/* tokens.h - names of the parser's tokens for people (owner: M1, task T1.3).
 *
 * Two names per multi-character token:
 *   contract name  KW_IF, IDENT, EQ ...  (as declared in parser.y; used by
 *                  `pizza --tokens` and the lexer golden files)
 *   display name   'taste', identifier, '==' ...  (what the programmer
 *                  wrote; used in syntax error messages)
 * Single-character tokens such as ';' are their own character code and are
 * not in the table.
 */
#ifndef TOKENS_H
#define TOKENS_H

/* Contract name of token number tok, or NULL for a single-character token. */
const char *token_contract_name(int tok);

/* Display name for a contract name ("KW_IF" -> "'taste'"), or NULL if the
 * name is not a multi-character token of the contract. */
const char *token_display_name(const char *contract_name);

#endif /* TOKENS_H */
