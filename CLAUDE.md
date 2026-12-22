# Pizza compiler

Keep this file current: after any change that adds/moves/renames a file, update the map in the same commit.

One-pass compiler for the Pizza language (Flex + Bison + C): source → symbol table, semantic checks and quadruples. There is no syntax tree.

## Layout (what lives where)

```
src/main.c            driver: options, report, exit status
src/frontend/         source text -> grammar rules
  lexer.l             tokens, line/column tracking, lexical errors
  parser.y            grammar; actions are one-line calls into semantic/: sections 0/A/B (M2), C control flow (M3), D functions/classes (M4);
                      yyparse() at its end feeds the tokens (push parser) and adds a missing ';'
  tokens.*            token names for messages and --tokens
src/semantic/         meaning
  symtab.*            symbol table and scopes
  types.*             Type, ExprAttr, ArgList, type rules
  vars.*              reading a variable: used flag, use before initialization
  expr.*              literals, operators, variable declarations, assignment
  control.*           taste/knead/stir/slice/menu: labels, jumps, open loops, enough/skip
  calls.*             argument checks, PARAM/CALL quads, plain calls
  classes.*           functions, classes, objects, member access, method calls
src/ir/quad.*         quadruples, temporaries, labels
src/common/           used by every stage
  diag.*              records and prints every error and warning
  memoryAllocation.*  checked allocation
tests/run_tests.sh    suites: lexer valid invalid syntax semantic quads cli
tests/unit/           one C test per module
tests/corner_cases/   programs to try by hand, result in the last comment; run_tests.sh does not run them
gui/                  web GUI (Node, no packages); runs ./pizza as a black box, no tests
  server.js           serves the page; POST /compile runs ./pizza and returns JSON
  parseReport.js      report text and --tokens text -> objects
  samples/            programs shown as buttons
  public/             the page: app.js (behaviour), highlight.js, baker.js (drawing), style.css, fonts/
docs/                 Phase2-Document.md (.pdf is built from it), work division, member notes
docs/menus/           pictures only; BEATZA.ico is the team logo (cover of the document)
```

Dependencies go one way: frontend -> semantic -> ir -> common.
Generated, not in git: `build/` (parser, lexer, objects, unit test binaries) and `./pizza`.

## Commands

Flex and Bison are not on the Windows PATH on this machine; build inside WSL.

- `make`, `make unit`, `make test`, `make clean`
- `make gui` (inside WSL, or `wsl make gui` from Windows), then open http://localhost:3000
- `bash tests/run_tests.sh ./pizza --update` rewrites the golden files; review the diff

## Conventions

- 0 grammar conflicts; the build fails on any.
- One mistake gives one message: return `expr_error()` (`T_ERROR`) after reporting.
- Allocate with `xmalloc`/`xrealloc`/`xstrdup`/`grow_array`, not `malloc`/`strdup` directly.
- Include headers by name (`"diag.h"`); the Makefile puts every source folder on the include path.
- A new `.c` in an existing source folder is built automatically. A new folder goes in `SRC_DIRS`; a new unit test goes in `UNIT_TESTS` with the objects it links.
- The GUI reads the printed report: a change to the output format in `main.c`, `quad.c`, `symtab.c` or `diag.c` needs the same change in `gui/parseReport.js`; a new keyword also goes in `gui/public/highlight.js`.
- Tests are named by owner: `m1_*` to `m4_*`.
