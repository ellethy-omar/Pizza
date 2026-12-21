# M1 Phase 2: Status and Blockers

As of 2026-12-21, branch `phase2/m1`. Task IDs are from `Phase2-Work-Division.md`.

## Done

| Task | Deliverable |
|---|---|
| T1.1 Diagnostics | `diag.h`, `diag.c`. Use `diag_error(D_SEMANTIC, line, col, ...)` and `diag_warning(line, col, ...)`; a column of 0 means "unknown". |
| T1.2 Syntax error recovery | `error` productions in `parser.y`, each marked `M1 (T1.2)`. Every syntax error in a file is reported, at most one per line. |
| T1.3 Readable messages | `tokens.h`, `tokens.c` and `yyreport_syntax_error` in `parser.y`: `unexpected 'taste'`, not `unexpected KW_IF`. |
| T1.4 Driver | `main.c` prints quadruples, lexical/syntax errors, semantic errors and warnings, symbol table, summary. Options: `-o file`, `--tokens`, `--help`. |
| T1.5 Test harness | `tests/run_tests.sh` with suites `lexer`, `valid`, `invalid`, `syntax`, `semantic`, `quads`, `cli`; `--update` regenerates golden files. |
| T1.6 Build and lexer wiring | `Makefile` builds the new modules, runs unit tests and fails on any grammar conflict; the lexer reports through `diag`. |

## Blocked

| M1 task | Waiting for | Owner | Their task |
|---|---|---|---|
| **T1.9 Function calls** (argument count and type checks, `PARAM`/`CALL` quads, the shared `check_call_args` helper) | `types.h` with `type_assignable`; `ExprAttr` and an argument list type in `%union` | **M2** | T2.1 |
| | Expressions that produce `ExprAttr {type, place}` | **M2** | T2.4 |
| | The real `quad.h` / `quad.c` (the stand-in `quad_tmp` is enough to start) | **M2** | T2.2 |
| | `SYM_FUNC` symbols with `param_count` and `param_type` filled in | **M4** | T4.1 |
| **T1.7 Phase 2 document** (skeleton is in `docs/Phase2-Document.md`) | Expression and assignment quads, type rules | **M2** | T2.8 |
| | Symbol table format, control-flow quads | **M3** | T3.9 |
| | Class syntax, class tokens, class quads | **M4** | T4.7 |
| | Rows for the semantic error catalogue (message, example, test file) | **M2, M3, M4** | T2.7, T3.8, T4.6 |
| **T1.8 Integration and release** | All features merged and frozen (plan: Day 7) | **All** | — |

**Most urgent:** M2's `types.h`. With it, M1 can write `check_call_args` before M4's function symbols arrive, and M4 needs that helper for method calls (T4.5) and `bake` (T4.4).

## Follow-ups when others' work lands

| What lands | M1 follow-up |
|---|---|
| M2's `quad.c`, `types.h` | Replace `quad_tmp`/`types_tmp` in `main.c` and the `Makefile`. |
| M3's `for` and `switch` actions, M4's `func_def` actions | Re-check that the recovery alternatives still build with 0 conflicts and still close scopes correctly. |

## Requests to other members

- **M2:** `%define parse.error` is now `custom` (with `parse.lac full`) in your settings section; Bison 3.6 or newer is required. Please keep it when you edit section 0.
- **M3:** `symtab.c` prints unused-variable warnings with `fprintf(stderr, ...)`, so they are missing from the report. Replace it with `diag_warning(s->line, 0, "'%s' declared but never used", s->name);`. When you add actions to `for_stmt` and `switch_stmt`, keep the alternatives marked `M1 (T1.2)`.
- **M3, M4:** please review the `M1 (T1.2)` alternatives in your sections of `parser.y`.
- **Everyone:** put tests in `tests/semantic/NAME.pz` + `NAME.expected` (semantic error and warning lines) and `tests/quads/NAME.pz` + `NAME.quads`. Generate the expected files with `bash tests/run_tests.sh ./pizza --update` and review the diff before committing.
