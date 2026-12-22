# Pizza Compiler — Phase 2 Implementation Plan

As of 2026-12-04. Shared plan; the online copy may be edited by the team.

## 1. Executive Summary

Phase 2 turns the working Pizza parser into a one-pass translator: Bison action rules build the symbol table, run semantic checks and emit quadruples while parsing, with Bison error recovery so every syntax error in a file is reported. The work splits into four vertical slices that follow Phase 1 ownership, on top of four small shared modules frozen in the first two days.

| Member | Phase 1 role | Phase 2 role | Effort (pts, 1 pt ≈ 1 h) |
| --- | --- | --- | --- |
| Omar Gamal (M1) | Lexer and tooling | Diagnostics, syntax error recovery, function calls, driver output, test harness, final document and integration | 29 |
| AbdelRahman Mohamed (M2) | Parser core: sections A, B | Types and quadruple modules; declarations, expressions, assignment: checks and quads | 27 |
| Seif Eldin Mohamed (M3) | Control flow and blocks: section C | Symbol table module and scopes; control-flow checks and quads | 28 |
| Hazem Yasser (M4) | Functions, classes, objects: section D | Function definitions, classes, objects, member access, method calls: symbol entries, checks and quads | 27 |

Names and Phase 1 roles come from `docs/Workload Distribution.txt` and `docs/Phase1-Work-Division.md` §2. Loads range from 27 to 29 points. M1 takes plain function calls (T1.9) beside the document and integration, so his share includes compiler logic, and M4 can focus on classes and objects, which two of the five evaluation criteria grade.

Key decisions recommended here (engineering recommendations, not course requirements):

- One pass, no AST. The course asks for "action rules to produce the output quadruples" (`docs/CMPN403 - Project Document.pdf`, Requirements), and the grammar already has zero conflicts.
- Declare before use for variables, functions, classes and methods. This keeps a one-pass design sound.
- Quads are printed only when there are no syntax errors. The symbol table and all errors are always printed.

## 2. Repository and Phase 1 Assessment

Phase 1 is complete and sound: a clean build gives 0 Bison conflicts and `make test` reports 113 passed, 0 failed (checked 2026-12-04 under WSL). What it lacks is exactly the Phase 2 scope: no semantic values on nonterminals, no symbol table, no quads, and the parser stops at the first syntax error.

### 2.1 What exists

| File | Lines | State | Phase 2 relevance |
| --- | --- | --- | --- |
| `lexer.l` | 365 | Keywords (pizza spellings), literals with escapes, comments, line/column via `yylloc`, lexical errors counted in `lex_error_count` | Reused as is; error printing moves to the shared diagnostics module |
| `parser.y` | 355 | Sections 0 (tokens), A (core), B (expressions), C (control flow), D (functions, classes). `%union` holds only token values; no `%type`, no actions; `yyerror` prints one message | Every rule gains actions; `%union` and `%type` grow |
| `main.c` | 119 | Runs `yyparse()` or `--tokens` dump; exit 0/1/2 | Must print quads, errors and symbol table |
| `Makefile` | 38 | Builds 3 C files; `make test` runs `tests/run_tests.sh` | New modules to compile |
| `tests/` | 158 files | 23 valid, 39 invalid, 96 lexer files (`.pz` + `.tokens`) | Harness must also compare quads and semantic errors |

### 2.2 Language facts Phase 2 builds on

From `docs/Phase1-Document.md` §1, §4–§6 and `docs/Phase1-Work-Division.md` §4.1, verified against `parser.y`:

- Types: `mozzarella` int, `ranch` float, `oven` bool, `olive` char, `dough` string, class names; `empty` void for functions only.
- Constants: `secretSauce` with a required initializer.
- Blocks: declarations first, then statements; braces required on every control body.
- Switch case labels are literal constants only (`docs/M3-CONTROL-FLOW.md` §7.1).
- Classes: attributes, methods, constructors (`IDENT '(' params ')' block` inside a class), `bake C(...)` for `new`, `my` for `this`, chained `a.b.c().d`.
- Top level allows declarations, statements, functions and classes in any order.
- No input/output statement exists. The course does not require one.

### 2.3 Deferred to Phase 2 by the Phase 1 documents

The grammar accepts these on purpose; the Phase 2 analyzer must report them. Sources: `docs/M2-PARSER-CORE.md` §7, `docs/M3-CONTROL-FLOW.md` §8, `docs/Phase1-Work-Division.md` §6.4.

- Type mismatches, undeclared names, redeclarations, assigning to a constant.
- Non-boolean conditions; `enough` (break) and `skip` (continue) outside a loop.
- `voila` (return) outside a function; `my` (this) outside a class.
- Duplicate case labels; case label type not matching the switch expression.

### 2.4 Discrepancies between documents and code

| # | Documentation says | Code shows | Implication |
| --- | --- | --- | --- |
| 1 | `Phase1-Document.md` §8: "93 passed, 0 failed" | 113 passed, 0 failed | Stale number; refresh in the Phase 2 document |
| 2 | `Phase1-Work-Division.md` §4.3 and the section C banner name `decls stmts cases default_opt` | Rules are `declList statementList caseList default_stmt` | Use the real names in the Phase 2 ownership table |
| 3 | `M2-PARSER-CORE.md` §8–§9 refer to `tests/pending/` | Folder removed in commit c5a5873; test moved to `tests/valid/` | Stale reference only |
| 4 | `Phase1-Work-Division.md` §4.3: Section 0 (`%union`, tokens) is owned by M1 | Phase 2 must add many `%union` members and `%type` lines | Ownership of `%union`/`%type` must be reassigned (proposed: M2) and re-frozen |
| 5 | M1, M2, M3 each have a design doc in `docs/` | No M4 design doc; section D is covered only in `Phase1-Document.md` §5–§6 | No gap in content; M4 writes the class quads section in Phase 2 |
| 6 | Course lists constructors as optional | Constructors already parse | The bonus counts fully only once constructors get semantics and quads (task T4.4) |
| 7 | `Phase1-Document.md` §7: parser "stops at the first syntax error" | Confirmed: no `error` token in `parser.y` | Error recovery is new work (T1.2), not a fix |

## 3. Phase 2 Requirements Breakdown

The course document lists four Phase 2 items, eight required semantic checks, four required outputs and a document. Everything below is quoted or paraphrased from `docs/CMPN403 - Project Document.pdf` unless marked as a recommendation.

### 3.1 Mandatory requirements

| ID | Requirement (source section) | Implementing tasks |
| --- | --- | --- |
| R1 | Symbol table: "suitable and extensible format" supporting variables, constants, functions, classes, class attributes, methods and objects, with scope information (Requirements; Phase II) | T3.1, T3.2, T4.1, T4.3 |
| R2 | Action rules that produce quadruples (Requirements; Phase II) | T1.9, T2.2, T2.4, T3.3–T3.6, T4.1, T4.3–T4.5 |
| R3 | "Proper syntax error handler" (Requirements; Phase II) | T1.2, T1.3 |
| R4 | Semantic analyzer (Requirements; Phase II) — checks R4.1–R4.8 below | see each check |
| R4.1 | Variable declaration conflicts | T2.3 (variables), T4.1/T4.3 (functions, members) |
| R4.2 | Improper usage of variables regarding their type | T1.9, T2.4, T2.5, T3.7 |
| R4.3 | Used before initialized; unused variables | T2.6, T3.2 |
| R4.4 | Duplicate class declarations in the same scope | T4.3 |
| R4.5 | Usage of undeclared classes and objects | T4.4, T4.5 |
| R4.6 | Accessing undeclared attributes or methods | T4.5 |
| R4.7 | Type compatibility when assigning to object attributes | T4.5 |
| R4.8 | Correct number and types of arguments when calling class methods | T4.5 |
| R5 | Program output: quadruples, syntax errors, semantic errors, symbol table (Program evaluation) | T1.4 |
| R6 | Document: overview, tools, tokens, quadruple list with descriptions, class/object syntax, class tokens and class quads (Deliverables) | T1.7 with sections from T2.8, T3.9, T4.7 |

Evaluation criteria (same PDF): correct quadruples; syntax and semantic error handling; teamwork and documentation; correct classes and objects; class-related semantic errors.

### 3.2 Task catalogue

Effort: Low ≤ 2 pts, Medium 3–4 pts, High ≥ 5 pts (1 pt ≈ 1 hour, as in Phase 1). Kind: **M** mandatory, **S** supporting, **I** integration/testing, **O** optional/bonus.

| Task | Kind | What | Why | Effort |
| --- | --- | --- | --- | --- |
| T1.1 Diagnostics module | S | `diag.h/.c`: one place that records and prints lexical, syntax and semantic errors and warnings with line and column | R3, R4, R5 need uniform reporting | Low, 2 |
| T1.2 Syntax error recovery | M | `error` productions so parsing continues after a syntax error | R3 | High, 6 |
| T1.3 Readable syntax messages | M | Messages show `taste`, not `KW_IF` | R3 ("proper") | Low, 2 |
| T1.4 Driver output | M | `main.c` prints the four outputs | R5 | Low, 2 |
| T1.5 Test harness v2 | I | Golden-file tests for quads, errors and symbol table | Proves R2–R5 | Medium, 4 |
| T1.6 Build and lexer wiring | S | Makefile for new modules; lexer reports through `diag` | Build | Low, 2 |
| T1.7 Phase 2 document | M | Assemble and publish the document | R6 | High, 5 |
| T1.8 Integration and release | I | Clean-clone build, full test run, package | Delivery | Medium, 3 |
| T2.1 Types and `%union` contract | S | `types.h`, `%union`, `%type` | Every action depends on it | Medium, 3 |
| T2.2 Quadruple module | S | `quad.h/.c`: emit, temps, labels, print | R2 | Medium, 3 |
| T2.3 Declarations | M | Insert variables and constants; redeclaration | R1, R4.1 | Medium, 3 |
| T2.4 Expressions | M | Type rules and quads for every operator and literal | R2, R4.2 | High, 6 |
| T2.5 Assignment to names | M | Undeclared, constant, type checks; `=` quad | R2, R4.2 | Low, 2 |
| T2.6 Use before initialization | M | Init flags on read | R4.3 | Low, 1 |
| T2.7 Tests (A, B) | I | Valid and invalid semantic/quad tests | Evaluation | Medium, 4 |
| T2.8 Document sections (A, B) | M | Expression quads, type rules | R6 | Medium, 3 |
| T2.9 Merge owner | I | Reviews every `parser.y` PR | Integration | Low, 2 |
| T3.1 Symbol table module | M | `symtab.h/.c` with scopes, kinds, class members, print | R1 | High, 7 |
| T3.2 Block scopes, unused vars | M | Enter/exit scopes in `block`; unused warnings | R1, R4.3 | Low, 2 |
| T3.3 If and loops quads | M | `if`/`else`, `while`, `repeat-until` | R2 | Medium, 3 |
| T3.4 For quads | M | `for` with step after body | R2 | Low, 2 |
| T3.5 Switch quads | M | Case dispatch, fall-through, default | R2 | Medium, 3 |
| T3.6 Break and continue | M | Loop label stack | R2 | Low, 1 |
| T3.7 Control-flow checks | M+O | Boolean conditions (R4.2); break/continue placement, duplicate and mistyped case labels (bonus) | R4.2, bonus | Medium, 3 |
| T3.8 Tests (C) | I | Quad and error tests for every construct | Evaluation | Medium, 4 |
| T3.9 Document sections (C) | M | Symbol table format, control-flow quads | R1, R6 | Medium, 3 |
| T4.1 Functions | M | Function entries, parameters, `FUNC`/`RET` quads, return checks | R1, R2 | High, 5 |
| T1.9 Function calls | M | Argument checks, `PARAM`/`CALL` quads | R2, R4.2 | Medium, 3 |
| T4.3 Classes | M | Class entries, members, duplicates | R1, R4.1, R4.4 | High, 5 |
| T4.4 Objects and constructors | M+O | Object declarations, `bake`, constructor calls | R4.5, constructor bonus | Medium, 3 |
| T4.5 Member access and method calls | M | `.` read and write, method calls, `my` | R4.5–R4.8, R2 | High, 6 |
| T4.6 Tests (D) | I | Every class-related check has a test | Evaluation | Medium, 4 |
| T4.7 Document sections (D) | M | Class syntax, class tokens, class quads | R6 | Medium, 4 |

## 4. Proposed Work Distribution

Each member keeps the grammar sections they wrote in Phase 1 and adds the symbol-table entries, semantic checks and quads for those rules. Shared infrastructure is split so each member owns one module the others call: M1 diagnostics, M2 types and quads, M3 the symbol table. This keeps tightly coupled code (a rule, its check and its quads) with one person.

### 4.1 Workload distribution

| Member | Main Responsibility | Assigned Tasks | Estimated Effort | Dependencies |
| --- | --- | --- | --- | --- |
| Omar Gamal (M1) | Error handling, function calls, driver, testing, document, integration | T1.1–T1.9 | 29 pts | `diag.h` is his own; T1.4 needs `symtab_print` (M3) and `quad_print` (M2); T1.7 needs every member's doc section; T1.9 needs function symbols from T4.1 (M4) |
| AbdelRahman Mohamed (M2) | Types, quads, declarations, expressions, assignment; `parser.y` merge owner | T2.1–T2.9 | 27 pts | `symtab.h` (M3) for T2.3+; `diag.h` (M1) |
| Seif Eldin Mohamed (M3) | Symbol table, scopes, control flow | T3.1–T3.9 | 28 pts | `types.h`, `quad.h` (M2) for T3.3+; `diag.h` (M1) |
| Hazem Yasser (M4) | Functions, classes, objects, member access | T4.1, T4.3–T4.7 | 27 pts | `symtab.h` class API (M3); expression attribute and `type_assignable` (M2); check\_call\_args helper (M1) |

Plain function calls (T1.9) sit with M1: they are self-contained once T4.1 defines function symbols, and they give M1 real compiler logic beside the tooling. If M4 falls behind on classes, the fallback is that M2 takes T4.4 (object declarations and bake), which hooks into M2's decl rule anyway.

### 4.2 Task allocation

| Task ID | Task | Priority | Assigned Member | Dependencies | Deliverable |
| --- | --- | --- | --- | --- | --- |
| T2.1 | Types, `%union`, `%type` contract | P0 (blocks everyone) | M2 | — | `types.h`, `parser.y` section 0 additions |
| T3.1 | Symbol table module | P0 | M3 | T2.1 (`Type`) | `symtab.h`, `symtab.c`, `symtab_print` |
| T2.2 | Quadruple module | P0 | M2 | — | `quad.h`, `quad.c`, `quad_print` |
| T1.1 | Diagnostics module | P0 | M1 | — | `diag.h`, `diag.c` |
| T1.6 | Build and lexer wiring | P0 | M1 | T1.1, module files exist | `Makefile`, `lexer.l` error calls |
| T2.3 | Declarations | P1 | M2 | T3.1 | Section A actions |
| T2.4 | Expressions | P1 | M2 | T2.2, T3.1 | Section B actions |
| T2.5 | Assignment to names | P1 | M2 | T2.4 | `assignment`/`lvalue` actions |
| T2.6 | Use before initialization | P1 | M2 | T2.4 | Init check on `IDENT` read |
| T3.2 | Block scopes, unused variables | P1 | M3 | T3.1 | `block` actions, warnings |
| T3.3 | If and loop quads | P1 | M3 | T2.2, T2.4 | Section C actions |
| T3.4 | For quads | P1 | M3 | T3.3 | `for_stmt` actions |
| T3.5 | Switch quads | P1 | M3 | T3.3 | `switch_stmt` actions |
| T3.6 | Break and continue | P1 | M3 | T3.3 | Loop label stack |
| T3.7 | Control-flow checks | P1 / bonus parts P3 | M3 | T2.4 | Errors for conditions, placement, case labels |
| T4.1 | Functions | P1 | M4 | T3.1, T2.2 | `func_def`, `param`, `voila` actions |
| T1.9 | Function calls | P1 | M1 | T4.1, T2.4 | `call`, `args` actions for plain calls; check\_call\_args helper |
| T4.3 | Classes | P1 | M4 | T3.1, T4.1 | `class_def`, `member` actions |
| T4.4 | Objects and constructors | P1 | M4 | T4.3, T2.3 | Object decl hook, `bake`, `ctor_def` |
| T4.5 | Member access and method calls | P1 | M4 | T4.3, T2.5, T1.9 helper | `postfix`, member `lvalue`, method `call` |
| T1.2 | Syntax error recovery | P1 | M1 | T1.1; grammar frozen | `error` productions |
| T1.3 | Readable syntax messages | P2 | M1 | T1.2 | Token spelling map |
| T1.4 | Driver output | P1 | M1 | T1.1, T2.2, T3.1 | `main.c` |
| T1.5 | Test harness v2 | P1 | M1 | T1.4 | `tests/run_tests.sh`, `tests/semantic`, `tests/quads` |
| T2.7, T3.8, T4.6 | Tests per section | P1 | M2, M3, M4 | T1.5 | `.pz` + expected-output files |
| T2.8, T3.9, T4.7 | Document sections | P2 | M2, M3, M4 | Own code done | Markdown sections |
| T1.7 | Phase 2 document | P1 | M1 | T2.8, T3.9, T4.7 | `docs/Phase2-Document.md` + PDF |
| T2.9 | Merge owner for `parser.y` | P1 | M2 | — | Reviewed PRs, 0 conflicts |
| T1.8 | Integration and release | P1 | M1 | All | Tagged release, submission archive |

P0 = must merge in the first two days; P1 = mandatory; P2 = mandatory polish; P3 = bonus.

## 5. Detailed Responsibilities for Each Member

Every member writes actions only in the `parser.y` rules they own (`docs/Phase1-Work-Division.md` §4.3), plus the module they own. The one exception is M1's `error` productions (T1.2), which are reviewed by each rule's owner, and M1's plain-call alternative of the call rule in section D (T1.9), which M4 reviews. The APIs named below are defined in section 6.2.

### Member 1 — Omar Gamal: error handling, function calls, driver, testing, document, integration

**Primary responsibility:** everything the user sees when the compiler runs, and proof that it works. Continues his Phase 1 lexer, `main.c`, `Makefile` and test-runner work.

**Assigned tasks and implementation details**

1. **T1.1 Diagnostics module (2 pts).** `diag.h/.c` with `diag_error(DiagKind, line, col, fmt, ...)` and `diag_warning(...)`. Kinds: `LEXICAL`, `SYNTAX`, `SEMANTIC`. Store records in an array, keep per-kind counts, print sorted by line. Format: `[semantic] line 12, col 5: variable 'x' used before initialization`.
2. **T1.2 Syntax error recovery (6 pts).** Add Bison `error` productions at statement and declaration boundaries so the parser resynchronizes and continues:
   - `statement : error ';'` and `decl : error ';'` (missing or bad token inside a statement);
   - `block : '{' error '}'` (garbage inside a block);
   - `member : error ';'` and `class_def : KW_CLASS IDENT '{' error '}'`;
   - `top_item : error ';'` as the last resort.

   Call `yyerrok` after each recovery. Keep 0 Bison conflicts (run `bison -v` and read `parser.output`). Cap reports at one per line to avoid cascades. After any syntax error, set a flag that stops quad output (semantic checks may continue).
3. **T1.3 Readable messages (2 pts).** Bison's verbose messages say `unexpected KW_IF`. Map token names to their pizza spellings (`taste`) with a lookup table used in `yyerror` (string replacement on the message, or `%define parse.error custom` with `yyreport_syntax_error`).
4. **T1.4 Driver output (2 pts).** `main.c` runs the parse once, then prints four sections in order: quadruples (only if 0 syntax errors), syntax errors, semantic errors and warnings, symbol table. Add `-o file` to write quads to a file. Exit codes: 0 clean, 1 any error, 2 usage/IO. Keep `--tokens`.
5. **T1.5 Test harness v2 (4 pts).** Extend `tests/run_tests.sh`: `tests/semantic/*.pz` must produce the exact error lines in a matching `.expected` file; `tests/quads/*.pz` must produce the exact quads in a `.quads` file. Existing `valid`, `invalid`, `lexer` suites keep working. Add `make test` summary per suite.
6. **T1.6 Build and lexer wiring (2 pts).** Add `diag.c quad.c symtab.c` to the `Makefile`; route `lex_error` through `diag_error(LEXICAL, ...)`.
7. **T1.7 Phase 2 document (5 pts).** `docs/Phase2-Document.md` and its PDF. Structure follows the course Deliverables list: overview, tools, tokens (reuse Phase 1 §3), quadruple table with descriptions (from M2, M3, M4), symbol table format (M3), class syntax, class tokens and class quads (M4), syntax and semantic error catalogue, test results. Refresh stale facts (section 2.4).
8. **T1.8 Integration and release (3 pts).** Daily merge of `main` into a scratch build; clean-clone build on a second machine (WSL and WinFlexBison); final full test run; submission archive.
9. **T1.9 Function calls (3 pts).** `call : IDENT '(' args_opt ')'`: undeclared function, argument count and per-argument `type_assignable`. Emit `PARAM a` for each argument, then `CALL f, n, t` (result temp, empty for `empty` functions). A void call used as a value is an error. Put the argument check in a shared helper, check\_call\_args(callee, args, line), which M4 reuses for method calls and constructors. This is the plain-call alternative of section D's call rule, so M4 reviews the PR.

**Dependencies:** none for T1.1. T1.2 needs the frozen grammar. T1.4 needs `quad_print` (M2) and `symtab_print` (M3). T1.7 needs T2.8, T3.9, T4.7 by Day 9. T1.9 needs function symbols from T4.1 (M4, Day 4) and ExprAttr from M2.

**Deliverables:** `diag.h`, `diag.c`, updated `main.c`, `Makefile`, `lexer.l`, `tests/run_tests.sh`, `tests/syntax/` multi-error tests, `docs/Phase2-Document.md` and PDF.

**Estimated workload:** 29 pts.

**Definition of done**

- A file with three syntax errors on three different lines reports all three, with pizza spellings, and no spurious fourth.
- `bison` still reports 0 conflicts. A call with too few arguments, or a dough argument for a mozzarella parameter, gives exactly one semantic error; a correct call emits PARAM and CALL quads.
- `./pizza demo.pz` prints all four sections; `make test` runs every suite and prints per-suite totals.
- A clean clone builds with one `make` on two machines.
- The document covers every item in the course Deliverables list.

### Member 2 — AbdelRahman Mohamed: types, quads, declarations, expressions, assignment

**Primary responsibility:** the shared type and quad infrastructure, and sections A and B of `parser.y`. Continues as `parser.y` merge owner.

**Assigned tasks and implementation details**

1. **T2.1 Types and `%union` contract (3 pts).** `types.h`: `Type` (kind + class name), `type_name`, `type_equal`, `type_assignable` (int → float allowed, everything else exact; `T_ERROR` matches everything to suppress cascades). Extend `%union` with `Type ty`, `ExprAttr ex`, `Symbol *sym`, `int lbl`, `ArgList *args`, and add `%type` for every nonterminal that carries a value. Section 0 ownership moves from M1 to M2 for this. Push on Day 1.
2. **T2.2 Quadruple module (3 pts).** `quad.h/.c`: `quad_emit(op, a1, a2, res)`, `new_temp()` → `t1, t2, …`, `new_label()` → `L1, L2, …`, `quad_print(FILE*)`, `quad_disable()` (used by M1 after a syntax error). Opcode list is the one in section 6.3. Push on Day 2.
3. **T2.3 Declarations (3 pts).** In `decl`: insert a `SYM_VAR` or `SYM_CONST` with its type and line; report a redeclaration in the same scope (R4.1); for an initializer, check `type_assignable` and emit `ASSIGN`; mark initialized. For a class type (`type : IDENT`), call `class_lookup` and report an unknown class (shared with M4, see T4.4).
4. **T2.4 Expressions (6 pts).** Every `expr` alternative produces an `ExprAttr {type, place}` and emits one quad into a new temp:
   - arithmetic `+ - * /` on int/float (result float if either is float); `%` int only; `+` on strings is an error unless the team decides otherwise;
   - relational on numbers and chars → bool; `==`/`!=` on matching types;
   - `&&`, `||`, `!` on bool only; unary `-` on numbers;
   - literals: `place` is the literal text, no quad.

   Wrong operand types are reported as "improper usage" (R4.2) and the result type becomes `T_ERROR`.
5. **T2.5 Assignment to names (2 pts).** `lvalue : IDENT`: undeclared name, assignment to a `secretSauce` constant, type mismatch; emit `ASSIGN`; set the initialized flag. Member assignment (`postfix '.' IDENT`) belongs to M4.
6. **T2.6 Use before initialization (1 pt).** When `postfix : IDENT` resolves to a variable, M4's rule calls M2's helper `use_variable(sym, line, col)`, which reports reads of uninitialized variables and sets the used flag (needed by M3's unused check).
7. **T2.7 Tests (4 pts).** At least 8 semantic-error tests (one per check above) and 4 quad golden files.
8. **T2.8 Document sections (3 pts).** Expression and assignment quads, type rules table, `types.h` description.
9. **T2.9 Merge owner (2 pts).** Reviews every `parser.y` PR: 0 conflicts, `make test` green, no edits outside the author's section.

**Dependencies:** T2.3 onward needs `symtab.h` (M3, Day 2). Diagnostics from M1 (stub `fprintf` is fine until T1.1 lands).

**Deliverables:** `types.h`, `quad.h`, `quad.c`, sections 0, A, B of `parser.y` with actions, tests, doc sections.

**Estimated workload:** 27 pts.

**Definition of done**

- `mozzarella x = 2 + 3 * 4;` produces `MUL 3,4,t1` / `ADD 2,t1,t2` / `ASSIGN t2,,x`.
- `oven b = 5;`, `mozzarella x; x = x + 1;` (uninitialized read), `secretSauce mozzarella K = 1; K = 2;` and a duplicate declaration each produce exactly one semantic error.
- One bad sub-expression produces one error, not a chain.

### Member 3 — Seif Eldin Mohamed: symbol table, scopes, control flow

**Primary responsibility:** the symbol table (R1) and section C. Blocks and nested scopes were his Phase 1 work, so scope handling stays with him.

**Assigned tasks and implementation details**

1. **T3.1 Symbol table module (7 pts).** `symtab.h/.c`:
   - `Scope` = id, kind (`GLOBAL`, `BLOCK`, `FUNCTION`, `CLASS`), owner name, parent pointer, symbol list. Scopes are kept after exit so the full table can be printed at the end.
   - `Symbol` = name, kind (`VAR`, `CONST`, `PARAM`, `FUNC`, `CLASS`, `ATTR`, `METHOD`, `CTOR`, `OBJECT`), `Type`, scope id, line, `initialized`, `used`, plus `params` (ordered parameter types) for callables and `members` (pointer to the class scope) for classes.
   - API: `scope_enter`, `scope_exit`, `sym_insert` (returns NULL on a duplicate in the same scope), `sym_lookup` (walks parents), `sym_lookup_local`, `class_lookup`, `class_member`, `symtab_print`.
   - Print format: one row per symbol — name, kind, type, scope (id and owner), line, initialized, used, signature.
2. **T3.2 Block scopes and unused variables (2 pts).** Enter a scope at `'{'` with a mid-rule action, exit at `'}'`. On exit, warn for every `VAR` with `used == 0` (R4.3). Function bodies must not open a second scope on top of the parameter scope (agree the flag with M4).
3. **T3.3 If and loop quads (3 pts).** Marker nonterminals or mid-rule actions emit labels and jumps. `if`: `JZ cond, Lelse` … `JMP Lend` / `Lelse:` … `Lend:`. `while`: `Lstart:` cond `JZ cond, Lend` body `JMP Lstart` `Lend:`. `repeat-until`: `Lstart:` body cond `JZ cond, Lstart`.
4. **T3.4 For quads (2 pts).** One-pass layout that keeps the step after the body: init; `Lcond:` cond, `JZ Lend`, `JMP Lbody`; `Lstep:` step, `JMP Lcond`; `Lbody:` body, `JMP Lstep`; `Lend:`.
5. **T3.5 Switch quads (3 pts).** Evaluate the subject into a temp, `JMP Ltest`; emit each case body under its own label (fall-through is natural); `JMP Lend`; at `Ltest:` one `EQ` + `JNZ` per case, then `JMP Ldefault` or `Lend`. Collect case labels in a list during the parse.
6. **T3.6 Break and continue (1 pt).** A stack of `{breakLabel, continueLabel}` pushed by each loop and switch. `enough` jumps to the top break label; `skip` to the nearest loop's continue label (`Lstep` for `for`).
7. **T3.7 Control-flow checks (3 pts).** Required: condition of `if`, `while`, `until`, `for` must be bool (R4.2). Bonus: `enough`/`skip` outside a loop or switch, duplicate case labels, case label type differs from the switch subject.
8. **T3.8 Tests (4 pts).** Quad golden files for every construct, including nested loops with `enough`/`skip`, and error tests for each check.
9. **T3.9 Document sections (3 pts).** Symbol table format with a printed example; control-flow quads with one annotated example each.

**Dependencies:** T3.1 needs only `types.h` (M2, Day 1). T3.3+ need `quad.h` (M2, Day 2) and `ExprAttr` from `expr` (M2, real values by Day 4; literal conditions are enough to start).

**Deliverables:** `symtab.h`, `symtab.c`, section C of `parser.y` with actions, tests, doc sections.

**Estimated workload:** 28 pts.

**Definition of done**

- `symtab_print` shows every symbol kind with its scope after a full demo program.
- A variable declared in an inner block is not visible after `}`; shadowing an outer name is allowed; an unused variable gives one warning.
- Every control structure, nested three deep with `enough` and `skip`, produces the expected golden quads.
- `taste (5) { }` reports a non-boolean condition.

### Member 4 — Hazem Yasser: functions, classes, objects, member access

**Primary responsibility:** section D: functions, classes, objects, member access and their checks (R4.4–R4.8) and quads. This is the code behind two evaluation criteria, and he wrote its grammar in Phase 1.

**Assigned tasks and implementation details**

1. **T4.1 Functions (5 pts).** In `func_def`: insert a `FUNC` symbol (return type + parameter types) in the enclosing scope before the body (allows recursion); open a `FUNCTION` scope; insert each `param` as `PARAM` (initialized). Emit `FUNC name` … `ENDFUNC name`. In `voila`: check the value type against the return type, report `voila` outside a function, and emit `RET [value]`. Track the current function in a global.
2. **T4.3 Classes (5 pts).** `class_def`: report a duplicate class in the same scope (R4.4); insert a `CLASS` symbol whose `members` point at a new `CLASS` scope. Attributes become `ATTR`, methods `METHOD` (with signature), constructors `CTOR`. A constructor name must equal the class name (bonus check). Emit `CLASS name` … `ENDCLASS name` around method code; methods are emitted as `FUNC Class.method`.
3. **T4.4 Objects and constructors (3 pts).** Object declarations: M2's `decl` calls M4's `check_class_type(name, line)` for `type : IDENT` (R4.5). `bake C(args)`: undeclared class, constructor argument check (no constructor → 0 args), emit `NEW C, t` then `PARAM t`, argument `PARAM`s, `CALL C.C, n+1`.
4. **T4.5 Member access and method calls (6 pts).**
   - `postfix '.' IDENT` (read): left side must be a class-typed value (R4.5); member must exist (R4.6); emit `GETF obj, attr, t`.
   - `lvalue : postfix '.' IDENT` (write): same checks plus `type_assignable` against the attribute type (R4.7); emit `SETF obj, attr, value`.
   - `postfix '.' IDENT '(' args ')'`: method must exist (R4.6); argument count and types (R4.8); emit `PARAM obj`, argument `PARAM`s, `CALL Class.method, n+1, t`.
   - `my`: error outside a method or constructor; inside, its type is the current class.
   - `IDENT` in `postfix`: undeclared name; calls M2's `use_variable` (T2.6).
5. **T4.6 Tests (4 pts).** One error test per check R4.4–R4.8 plus `my` and `voila` misuse; quad golden files for the Phase 1 `Point` demo and a two-class program.
6. **T4.7 Document sections (4 pts).** Class and object syntax (update `Phase1-Document.md` §6), class-related tokens, the class quads table with examples. The course asks for these explicitly.

**Dependencies:** `symtab.h` with `members` and `params` (M3, Day 2); `ExprAttr` and `type_assignable` (M2, Day 1); `decl` hook agreed with M2; check\_call\_args from M1 (T1.9); function-scope flag agreed with M3.

**Deliverables:** section D of `parser.y` with actions, helper functions (in `parser.y` or `classes.c`), tests, doc sections.

**Estimated workload:** 27 pts.

**Definition of done**

- The `Point` demo from `Phase1-Work-Division.md` §5 (M4) produces the expected quads and a symbol table showing the class, both attributes, the method and the constructor in the class scope.
- Each of these gives exactly one semantic error: duplicate class, `Banana b;`, `p.z = 1;`, `p.x = "hi";`, `p.sum(1);`, `p.nope();`, `my.x` at top level.
- Recursion compiles; calling a function before its declaration is reported (declare-before-use).

## 6. Task Dependencies and Integration Strategy

The critical path runs through three small headers — `types.h`, `symtab.h`, `quad.h` — then M4's class work, then the document. Once the headers are merged (end of Day 2), all four members work in parallel against stubs.

```mermaid
graph LR
    subgraph "Day 1-2"
        A["M2 · T2.1 types.h, T2.2 quad.h"]
        B["M3 · T3.1 symtab.h"]
        C["M4 · Section D plan, agree hooks"]
        D["M1 · T1.1 diag.h, T1.6 Makefile"]
    end
    subgraph "Day 3-5"
        A2["M2 · T2.3-T2.6 decls, exprs"]
        B2["M3 · T3.2-T3.4 scopes, if, loops"]
        C2["M4 · T4.1 functions"]
        D2["M1 · T1.4 driver, T1.5 harness"]
    end
    subgraph "Day 6-7"
        A3["M2 · T2.7 tests, T2.9 merges"]
        B3["M3 · T3.5-T3.7 switch, jumps"]
        C3["M4 · T4.3-T4.5 classes, objects"]
        D3["M1 · T1.9 calls, T1.2-T1.3 recovery"]
    end
    subgraph "Day 8-10"
        A4["M2 · T2.8 doc section"]
        B4["M3 · T3.8 tests, T3.9 doc"]
        C4["M4 · T4.6 tests, T4.7 doc"]
        D4["M1 · T1.7 document, T1.8 release"]
    end
    A ==> B ==> C2 ==> C3 ==> C4 ==> D4
    A --> A2 --> A3 --> A4
    B --> B2 --> B3 --> B4
    C --> C2
    D --> D2 --> D3 --> D4
    C2 --> D3
```

Thick arrows = critical path. Gates: headers frozen end of Day 2; feature freeze end of Day 7.

Only T2.1 and T3.1 block anyone outright. Everything right of the Day 2 gate can run in parallel against stubs; the class lane (T4.3–T4.5) is the longest chain and feeds the document.

### 6.1 Shared files and conflict hot spots

| File | Owner | Others touch it how | Conflict risk and rule |
| --- | --- | --- | --- |
| `parser.y` section 0 (`%union`, `%type`) | M2 (moved from M1) | Everyone needs new `%type` lines | High. Request additions in the PR description; M2 adds them in one place |
| `parser.y` sections A–D | M2, M2, M3, M4 | M1 adds `error` productions and the plain-call alternative of call (T1.9) | Medium. M1's PR lands after Day 6 when actions are in; each owner reviews |
| `types.h`, `quad.h`, `symtab.h`, `diag.h` | M2, M2, M3, M1 | Included everywhere | High if changed late. Freeze on Day 2; later changes are additions only |
| `main.c`, `Makefile`, `tests/run_tests.sh` | M1 | Others add tests only | Low |
| `tests/` | Each member, own prefix (`m2_`, `m3_`, `m4_`) | — | Low |
| `docs/Phase2-Document.md` | M1 | Others send their sections as separate files under `docs/` | Low |

The Phase 1 git rules still apply (`Phase1-Work-Division.md` §4.4): one branch per member, PR with one reviewer, 0 Bison conflicts, all tests pass, never `%expect`.

### 6.2 Interface contracts (freeze by end of Day 2)

These are recommendations; the names may change, but they must be agreed and merged before section work starts.

```c
/* types.h (M2) */
typedef enum { T_INT, T_FLOAT, T_BOOL, T_CHAR, T_STRING, T_VOID, T_CLASS, T_ERROR } TypeKind;
typedef struct { TypeKind kind; const char *cls; } Type;   /* cls set only for T_CLASS */
int  type_equal(Type a, Type b);
int  type_assignable(Type dst, Type src);   /* int->float ok; T_ERROR matches all */
const char *type_name(Type t);
typedef struct { Type type; char *place; } ExprAttr;      /* place = temp, name or literal */

/* quad.h (M2) */
void  quad_emit(const char *op, const char *a1, const char *a2, const char *res);
char *new_temp(void);    /* "t1", "t2", ... */
char *new_label(void);   /* "L1", "L2", ... */
void  quad_disable(void);
void  quad_print(FILE *out);

/* symtab.h (M3) */
typedef enum { SC_GLOBAL, SC_BLOCK, SC_FUNCTION, SC_CLASS } ScopeKind;
typedef enum { SYM_VAR, SYM_CONST, SYM_PARAM, SYM_FUNC, SYM_CLASS,
               SYM_ATTR, SYM_METHOD, SYM_CTOR, SYM_OBJECT } SymKind;
typedef struct Symbol Symbol;   /* name, kind, type, scope, line, initialized, used,
                                   params (Type list), members (Scope*) */
void    scope_enter(ScopeKind k, const char *owner);
void    scope_exit(void);                       /* reports unused variables */
Symbol *sym_insert(const char *name, SymKind k, Type t, int line); /* NULL = duplicate */
Symbol *sym_lookup(const char *name);           /* innermost to global */
Symbol *sym_lookup_local(const char *name);
Symbol *class_lookup(const char *name);
Symbol *class_member(Symbol *cls, const char *name);
void    symtab_print(FILE *out);

/* diag.h (M1) */
typedef enum { D_LEXICAL, D_SYNTAX, D_SEMANTIC } DiagKind;
void diag_error(DiagKind k, int line, int col, const char *fmt, ...);
void diag_warning(int line, int col, const char *fmt, ...);
int  diag_count(DiagKind k);
void diag_print(FILE *out);
```

Cross-member helper calls (agreed names): `use_variable(sym, line, col)` by M2, called from M4's `postfix : IDENT`; `check_class_type(name, line)` by M4, called from M2's `decl`; a `current_function` / `current_class` global owned by M4, read by M3's checks; check\_call\_args(callee, args, line) by M1, called from M4's method calls and bake.

### 6.3 Quadruple set

Printed as `OP arg1, arg2, result`, one per line, empty fields left blank. The `ITOF`/`FTOI` rows are the optional conversion bonus.

| Quadruple | Description | Owner |
| --- | --- | --- |
| `ASSIGN a, , r` | r = a | M2 |
| `ADD/SUB/MUL/DIV/MOD a, b, r` | r = a op b | M2 |
| `NEG a, , r` | r = −a | M2 |
| `LT/GT/LE/GE/EQ/NE a, b, r` | r = (a op b), bool | M2 |
| `AND/OR a, b, r`, `NOT a, , r` | Logical operators | M2 |
| `ITOF a, , r`, `FTOI a, , r` | Type conversion (bonus) | M2 |
| `LABEL , , L` | Defines label L | M3 |
| `JMP , , L` | Unconditional jump to L | M3 |
| `JZ c, , L` / `JNZ c, , L` | Jump to L if c is false / true | M3 |
| `FUNC f` / `ENDFUNC f` | Start / end of function or method `Class.method` | M4 |
| `PARAM a` | Push an argument (object first for methods) | M1 (functions), M4 (methods) |
| `CALL f, n, r` | Call f with n arguments; result in r (blank for void) | M1 (functions), M4 (methods) |
| `RET a` | Return, with optional value | M4 |
| `CLASS C` / `ENDCLASS C` | Start / end of class C's code | M4 |
| `NEW C, , r` | r = new object of class C | M4 |
| `GETF o, f, r` | r = o.f | M4 |
| `SETF o, f, v` | o.f = v | M4 |

### 6.4 Integration points

1. **Day 2 — headers merged.** All four headers compile with stub bodies; `make` passes; old tests still pass.
2. **Day 5 — first vertical slice.** Declarations, expressions, `if`/`while`, functions merged; quads printed end to end for a small program.
3. **Day 7 — feature freeze.** Classes, switch, `for`, error recovery merged. After this only fixes and tests.
4. **Day 9 — release candidate.** All suites green, document assembled. Day 10 is buffer.

## 7. Timeline and Suggested Implementation Order

Ten working days, ending at least two days before the week 14 deadline (`docs/CMPN403 - Project Document.pdf`, Due Dates). Calendar dates are not in the repository; set Day 1 at the kickoff meeting. The diagram in section 6 shows the same plan by lane.

| Day | M1 Omar | M2 AbdelRahman | M3 Seif | M4 Hazem |
| --- | --- | --- | --- | --- |
| 1 | Kickoff; T1.1 `diag.h` | Kickoff; **T2.1 `types.h`, `%union`** | Kickoff; draft `symtab.h` | Kickoff; section D action plan, agree hooks with M2 and M3 |
| 2 | T1.6 Makefile, lexer wiring | **T2.2 `quad.h`** | **T3.1 `symtab.h` merged**, start `symtab.c` | Write class error tests (no code needed) |
| 3 | T1.4 driver | T2.3 declarations | T3.1 `symtab.c`, `symtab_print` | T4.1 functions |
| 4 | T1.5 test harness | T2.4 expressions | T3.2 scopes, T3.3 if/while/repeat | T4.1; start T4.3 |
| 5 | T1.5; first slice integration | T2.5, T2.6 | T3.4 for | T4.3 classes |
| 6 | T1.9 function calls; start T1.2 | T2.7 tests; T2.9 reviews | T3.5 switch, T3.6 jumps | T4.4 objects, constructors |
| 7 | T1.2, T1.3 | T2.9 reviews; bonus `ITOF` if green | T3.7 checks | T4.5 member access, methods |
| 8 | T1.7 document skeleton | T2.8 doc section | T3.8 tests | T4.5, T4.6 tests |
| 9 | T1.7 assemble; T1.8 release candidate | Bug fixes | T3.9 doc section | T4.7 doc section |
| 10 | T1.8 clean-clone build, package | Buffer | Buffer | Buffer |

Order rules:

1. Headers before rules: nobody writes actions until T2.1, T2.2, T3.1 headers are merged.
2. Simple before nested: expressions and `if` before `for`, `switch` and classes.
3. Error recovery last among features (Day 6–7): `error` productions are easier to place once the rules carry actions.
4. Tests alongside code: each PR adds its own tests; Day 8 is for gaps, not for the first tests.

## 8. Bonus Features and Extra-Credit Opportunities

The course document names four bonus sources: constructors, type-conversion quads, a GUI, and "any semantic checks implemented other than the ones mentioned" (Notes: "Anything listed as optional will be considered a bonus"). The best return is extra semantic checks: each costs under an hour and most fall naturally inside code a member already owns. No bonus starts before Day 7 and the feature freeze.

### 8.1 Bonus allocation

| Bonus | Mandatory/Optional | Value | Complexity | Recommended Member | Justification |
| --- | --- | --- | --- | --- | --- |
| Constructors: semantics and quads | Optional, documented (Requirements, Classes) | High | Low, \~1 pt beyond T4.4 | M4 | Grammar exists since Phase 1; T4.4 already emits `NEW` + `CALL C.C` |
| Type-conversion quads (`ITOF`, `FTOI`) | Optional, documented (Semantic analyzer) | High | Low–Medium, 3 pts | M2 | Inserted where `type_assignable` allows int → float, which M2 owns |
| Assignment to a `secretSauce` constant | Extra check (recommendation; deferred by `M2-PARSER-CORE.md` §7) | Medium | Low, <1 pt | M2 | Same rule as T2.5 |
| `enough`/`skip` outside a loop or switch | Extra check (`M3-CONTROL-FLOW.md` §8) | Medium | Low, 1 pt | M3 | The label stack (T3.6) is empty there |
| Duplicate case labels; case label type | Extra check (`M3-CONTROL-FLOW.md` §8) | Medium | Low, 1 pt | M3 | Case list is already collected in T3.5 |
| `voila` outside a function; return type mismatch; missing return in non-void function | Extra check (`Phase1-Work-Division.md` §6.4 for the first) | Medium | Low–Medium, 2 pts | M4 | Uses `current_function` from T4.1 |
| `my` outside a class | Extra check (`Phase1-Work-Division.md` §6.4) | Medium | Low, <1 pt | M4 | Uses `current_class` from T4.3 |
| Constructor name differs from class name | Extra check (recommendation) | Low–Medium | Low, <1 pt | M4 | One string compare in `ctor_def` |
| Argument checks on plain function calls | Extra check (course lists only methods) | Medium | Included in T1.9 | M1 | Same helper M4 reuses for method calls |
| Division or modulo by literal zero | Extra check (recommendation) | Low–Medium | Low, <1 pt | M2 | Inside the `/` and `%` actions |
| Unreachable code after `voila`/`enough` (warning) | Extra check (recommendation) | Low | Medium, 2 pts | M3 | Needs a per-block "terminated" flag |
| Simple GUI | Optional, documented | Medium | High, 6–8 pts | M1 | Separate program that runs `./pizza` and shows its four outputs in panes; touches no compiler code |
| Constant folding of literal expressions | Recommendation, not listed | Low | Medium, 2 pts | M2 | Optimization is not graded; risks changing golden quad files |

### 8.2 Priority

1. **High value, low effort — do once the Day 7 freeze is green:** constructors, constant assignment, `enough`/`skip` placement, duplicate and mistyped case labels, `voila` and `my` misuse, constructor name check, function-call argument checks, conversion quads.
2. **High value, high effort — only if every suite is green by Day 8:** the GUI. It is the only item that can run fully in parallel because it treats the compiler as a black box, so M1 can build it while others fix bugs, but never at the expense of T1.7.
3. **Low priority — skip unless idle:** constant folding, unreachable-code warnings, division by literal zero.

Every bonus check needs its own error test and a line in the document's semantic error catalogue; an undocumented bonus is unlikely to be credited.

## 9. Risks, Bottlenecks, and Mitigation Strategies

The biggest risk is a late change to a shared header; the second is error recovery adding grammar conflicts. Both are handled by freezing early and landing recovery after the actions.

| Risk | Likelihood | Impact | Mitigation | Owner |
| --- | --- | --- | --- | --- |
| `types.h`, `symtab.h` or `quad.h` change after Day 2 and break three branches | Medium | High | Freeze on Day 2; later changes are additions only, announced to all four | M2, M3 |
| Mid-rule actions or marker nonterminals in section C add shift/reduce conflicts | Medium | High | Prefer empty marker nonterminals (`M : %empty { $$ = new_label(); }`); run `bison -v` on every PR; never `%expect` | M3, M2 reviews |
| `error` productions add conflicts or cascades of messages | High | Medium | Place them only at `;` and `}` boundaries; land on Day 6–7; one report per line | M1 |
| Section 0 ownership confusion (`%union` was M1's) | Medium | Medium | Reassign to M2 at kickoff and record it in `Phase1-Work-Division.md` successor | M2 |
| Function-body scope opened twice (parameter scope plus block scope) | Medium | Medium | One flag agreed between M3 and M4 on Day 1 | M3, M4 |
| M4 overloaded (class lane, two evaluation criteria) | Medium | High | Function calls sit with M1 (T1.9); if M4 slips past Day 5, M2 takes T4.4; class error tests written early on Day 2 | M4, M2 |
| One-pass design cannot call a method or function defined later | Certain | Low | Declare-before-use is a stated language rule in the document; recursion still works because the symbol is inserted before the body | M4, M1 (doc) |
| Golden quad files churn when temp or label numbering changes | Medium | Medium | Fix numbering rules in T2.2 on Day 2; regenerate golden files only through a script | M1, M2 |
| Windows vs WSL build differences (`win_bison` version, CRLF) | Low | Medium | `.gitattributes` already exists; T1.8 builds on both | M1 |
| Document assembled too late | Medium | High | Sections due Day 9 at the latest; skeleton on Day 8 | M1 |

## 10. Final Recommendations

Agree the four headers and three language rules at kickoff, then let each member finish their own vertical slice.

- [ ] Kickoff decisions: one-pass translation; declare-before-use; quads suppressed after syntax errors; `+` on `dough` strings allowed or not.
- [ ] Reassign `parser.y` section 0 (`%union`, `%type`) from M1 to M2.
- [ ] Merge `types.h`, `quad.h`, `symtab.h`, `diag.h` by end of Day 2.
- [ ] Every PR: 0 Bison conflicts, `make test` green, own tests included.
- [ ] Feature freeze on Day 7; bonuses only after it, starting with the high-value, low-effort checks in section 8.2.
- [ ] Document sections from M2, M3, M4 to M1 by Day 9.
- [ ] Clean-clone build on WSL and WinFlexBison before submission.

Open questions for the team: the calendar date of Day 1, and whether the instructor expects quads printed even when syntax errors exist.
