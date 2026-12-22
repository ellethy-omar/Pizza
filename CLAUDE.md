# Pizza compiler

Keep this file current: after any change that adds/moves/renames a file, update the map in the same commit.

One-pass compiler for the Pizza language (Flex + Bison + C): source → symbol table, semantic checks and quadruples. There is no syntax tree.

## Layout (what lives where)

```
lexer.l               tokens, line/column tracking, lexical errors
parser.y              grammar + actions: sections 0/A/B (M2), C control flow (M3), D functions/classes (M4)
main.c                driver: options, report, exit status
diag.*                records and prints every error and warning
symtab.*              symbol table and scopes
types.*               Type, ExprAttr, ArgList, type rules
quad.*                quadruples, temporaries, labels
vars.*                reading a variable: used flag, use before initialization
calls.*               argument checks, PARAM/CALL quads, plain calls
classes.*             functions, classes, objects, member access, method calls
tokens.*              token names for messages and --tokens
memoryAllocation.*    checked allocation shared by every module
tests/run_tests.sh    suites: lexer valid invalid syntax semantic quads cli
tests/unit/           one C test per module
docs/                 Phase2-Document.md (.pdf is built from it), work division, member notes
menus/                pictures only
```

Generated, not in git: `parser.tab.*`, `lex.yy.c`, `parser.output`, `pizza`.

## Commands

Flex and Bison are not on the Windows PATH on this machine; build inside WSL.

- `make`, `make unit`, `make test`, `make clean`
- `bash tests/run_tests.sh ./pizza --update` rewrites the golden files; review the diff

## Conventions

- 0 grammar conflicts; the build fails on any.
- One mistake gives one message: return `expr_error()` (`T_ERROR`) after reporting.
- Allocate with `xmalloc`/`xrealloc`/`xstrdup`/`grow_array`, not `malloc`/`strdup` directly.
- A new module goes in `MODULES` and `HEADERS` in the Makefile, and in the unit test rules that link it.
- Tests are named by owner: `m1_*` to `m4_*`.
