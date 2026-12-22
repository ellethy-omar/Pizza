# M1 Phase 2: Status and Blockers

As of 2026-12-21 (after M2's "types and quad ready", commit c3d82fe), branch `phase2/m1`. Task IDs are from `Phase2-Work-Division.md`.

## Done

| Task | Deliverable |
|---|---|
| T1.1 Diagnostics | `diag.h`, `diag.c`. Use `diag_error(D_SEMANTIC, line, col, ...)` and `diag_warning(line, col, ...)`; a column of 0 means "unknown". |
| T1.2 Syntax error recovery | `error` productions in `parser.y`, each marked `M1 (T1.2)`. Every syntax error in a file is reported, at most one per line. |
| T1.3 Readable messages | `tokens.h`, `tokens.c` and `yyreport_syntax_error` in `parser.y`: `unexpected 'taste'`, not `unexpected KW_IF`. |
| T1.4 Driver | `main.c` prints quadruples (or `(none)`), lexical/syntax errors, semantic errors and warnings, symbol table, summary. Options: `-o file`, `--tokens`, `--help`. Now uses M2's `quad.h`. |
| T1.5 Test harness | `tests/run_tests.sh` with suites `lexer`, `valid`, `invalid`, `syntax`, `semantic`, `quads`, `cli`; `--update` regenerates golden files. |
| T1.6 Build and lexer wiring | `Makefile` builds every module and unit test and fails on any grammar conflict; the lexer reports through `diag`. |
| T1.9, part 1: shared call helpers | `calls.h`, `calls.c`, unit test `tests/unit/test_calls.c` (36 checks). `check_call_args(callee, args, line, col)` and `emit_call(name, self, args, ret)`. **M4 can use them now** for method calls (T4.5) and `bake` (T4.4); see the example at the top of `calls.h`. |
| T1.9, part 2: plain calls | `function_call()` in `calls.c`, the action of `call : IDENT '(' args_opt ')'`. Undeclared function, not callable (variable, class), method called without `my.`, argument count and types, `PARAM`/`CALL` quads, void call used as a value. One message per mistake. Tests: `tests/semantic/m1_calls.pz`, `tests/quads/m1_calls.pz`, 8 new checks in `test_calls.c`. |
| T1.9, part 3: void call used as a value | `call_as_value()` in `calls.c`, hooked into `postfix : call` (one line in M4's rule, marked `M1 (T1.9)`; M4 please review). One error, then `T_ERROR` so the surrounding expression stays quiet. A call statement `f();` is not affected. Takes effect once call actions return `T_VOID` for `empty` functions and methods. |
| Lexer: bad literals | A malformed or out-of-range number and an unterminated or invalid string or char literal are still returned as a literal token (value 0 or `""`), so they no longer cause an extra syntax error. `tests/syntax/m1_bad_literals.pz`. |
| Stress and fuzz | `tests/valid/m1_stress_*.pz` (500 nested parentheses, 200 nested calls and ifs, 60 parameters, a 100-step member chain). 3000 mutated test programs under ASan and UBSan: no crash, no hang. |

## Blocked

| M1 task | Waiting for | Owner | Their task |
|---|---|---|---|
| **T1.7 Phase 2 document** (skeleton is in `docs/Phase2-Document.md`) | Expression and assignment quads, type rules | **M2** | T2.8 |
| | Symbol table format, control-flow quads | **M3** | T3.9 |
| | Class syntax, class tokens, class quads | **M4** | T4.7 |
| | Rows for the semantic error catalogue (message, example, test file) | **M2, M3, M4** | T2.7, T3.8, T4.6 |
| **T1.8 Integration and release** | All features merged and frozen (plan: Day 7) | **All** | — |

**Most urgent:** M4's function symbols (T4.1). The moment they exist, the plain-call action is a few lines using `calls.h`.

## Follow-ups when others' work lands

| What lands | M1 follow-up |
|---|---|
| M4's `func_def` actions | Wire the plain-call action; add `tests/semantic` and `tests/quads` call tests; re-check that the `func_def` recovery alternatives still build with 0 conflicts and close scopes correctly. |
| M3's `for` and `switch` actions | Re-check the recovery alternatives (0 conflicts, scopes closed). |

## Review of M2's merge (c3d82fe), read-only

Checked: clean build with `-Wall -Wextra` (no warnings in hand-written files), `bison -Wall` (no warnings, 0 conflicts), `make test` green (unit tests `types` 29/29 and `quad` 13/13; suites 129/129). The `%union`, `%type` lines and `types.h` match the contract in `Phase2-Work-Division.md` §6.2. Nothing was changed. Notes for M2:

1. `expr_error()` sets `place` to the string literal `"?"`, while every other place is heap memory. If anyone ever frees a place, this crashes. Either document "never free a place" in `types.h`, or return a copy.
2. `strdup` in the `%code` helpers is POSIX, not C99. It builds with gcc and MinGW, so it only matters if someone compiles with `-std=c99`.
3. Binary operators still have no actions, so Bison's default `$$ = $1` passes the left operand through. This is expected until T2.4 and harmless while `postfix : IDENT` is `T_ERROR`.
4. Boolean literals are placed as `true`/`false` in quads, while the source spells them `hot`/`cold`. Fine, but say so in the T2.8 document section.

## Requests to other members

- **M3:** `symtab.c` prints unused-variable warnings with `fprintf(stderr, ...)`, so they are missing from the report. Replace it with `diag_warning(s->line, 0, "'%s' declared but never used", s->name);`. The `if` and `while` quads still use the placeholders `"C"` and `"T1"`; `ExprAttr` now exists, so use `$3.place` / `$4.place`. When you add actions to `for_stmt` and `switch_stmt`, keep the alternatives marked `M1 (T1.2)`.
- **M4:** use `check_call_args` and `emit_call` from `calls.h` for method calls and `bake` (method names in `CALL` as `Point.sum`, the object passed as `self`). Fill `param_count`/`param_type` on `SYM_FUNC`, `SYM_METHOD` and `SYM_CTOR` symbols; the helper reads them.
- **M3, M4:** please review the `M1 (T1.2)` alternatives in your sections of `parser.y`.
- **Everyone:** put tests in `tests/semantic/NAME.pz` + `NAME.expected` (semantic error and warning lines) and `tests/quads/NAME.pz` + `NAME.quads`. Generate the expected files with `bash tests/run_tests.sh ./pizza --update` and review the diff before committing.
