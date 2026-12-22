# M3 Phase 2: Decisions and Status

Working notes for the symbol table (`symtab.h`, `symtab.c`) and the control-flow actions in `parser.y` (section C). Companion to [M3-PHASE2-ROADMAP.md](M3-PHASE2-ROADMAP.md). Update it as decisions change.

## Status

- [x] Part 0: groundwork (`%union`, `%type`, `$$`/`$1`, why `Type` exists)
- [x] Part 1: `symtab.h` designed. **Still to do: message M2 and M4** (see "To tell the team")
- [x] Part 2: `scope_enter`, `scope_exit`, `sym_insert`, `sym_lookup`, `sym_lookup_local`. `tests/unit/test_symtab.c` passes 44/44 (including class_lookup, class_member and symtab_print)
- [x] Part 3: `class_member`, `class_lookup`, `symtab_print` (with a `scopekind` column), all in `symtab.c`
- [x] Part 4: block scopes in `parser.y` (`block_open`, closing action in each `block` alternative). 0 conflicts, 113 tests pass
- [~] Part 5: `while`. Code done, 0 conflicts, 113 tests pass. **Quad output not checked yet**: waiting for M2's real quad module and `expr` values (see "Control-flow quads")
- [~] Part 6: `if`, `if-else`, `else if`. Code done, 0 conflicts, 113 tests pass. Quad output checked only on a scratch copy against the target layout (see "`if`"); same open item as `while` (waiting for M2's real quad module and `expr`)
- [ ] Part 7 onward: see the roadmap

## Big picture

- **One pass, no AST.** Bison actions check, use the symbol table and emit quads while parsing (plan §1).
- The lexer says how a word is *spelled* (`KW_INT`). A `Type` says what it *means* (`T_INT`). The parser's actions connect them; the symbol table stores the `Type`.
- `%union` = the bag design, `%type` / `%token <x>` = the sticker saying which slot a symbol uses, `$$`/`$1`/`$2` = reading and writing the bags. `$n` counts **every** right-hand symbol, including `'('`.
- `symtab.h` lists the tools (prototypes only). `symtab.c` implements them. `parser.y` only **calls** them from rule actions.

## Data structure decisions

| Decision | Choice | Why |
|---|---|---|
| Pile of cards in one scope | Singly linked list, appended at the **end** | Small piles, simple code, prints in declaration order. Needed a new `last_symbol` field in `Scope` (not in the plan; an addition). |
| Scopes | Tree through a **`Scope *parent`** pointer (not an id) | Lookup walks up in one step. An id would need a search first. |
| Reaching every scope at print time | A list of **all scopes** (`first_scope`, `last_scope`, `Scope.next`), appended at the end | Closed scopes are kept, never freed, so `symtab_print` can show them. Ids 1, 2, 3 in creation order. |
| Hash table / tree for piles | Rejected | Overkill: few variables per scope, and time is short. Can be swapped later because callers only use the tool names. |
| `Type` | Temporary copy in `types_tmp.h`, copied exactly from plan §6.2 | M2 had not written `types.h`. When M2 pushes it: delete `types_tmp.h`, change one `#include` in `symtab.h`. |

`Symbol` fields: `name`, `kind`, `type`, `scope_id`, `line`, `initialized`, `used`, `next`, plus for M4 `param_count`, `param_type` (array of `Type`), `members` (`Scope *` of a class).
`Scope` fields: `id`, `kind`, `owner`, `parent`, `first_symbol`, `last_symbol`, `next`.

## Behaviour decisions

- **Global scope is created automatically** (`ensure_global`, called at the start of every function that touches `current_scope`). It has id 1 and owner `"global"`. **Nobody should call `scope_enter(SC_GLOBAL, ...)`**, or a second global would be made.
- `scope_enter` = `ensure_global` + `make_scope`. `ensure_global` calls `make_scope` directly, so there is no recursion.
- **`scope_exit` on the global scope does nothing**, so `current_scope` can never become NULL.
- **Unused-variable warning** is printed when a scope exits, for kinds `SYM_VAR` and `SYM_CONST` only. Not for params, functions, classes, attributes, methods, constructors or objects. (Plan T3.2 says `VAR`; `CONST` is an extension. Real compilers skip objects because constructors can have side effects.)
- **Unused globals are not reported** (the parser never exits the global scope). Document this in T3.9.
- **`sym_insert`** checks duplicates with `sym_lookup_local` only, so shadowing an outer name is allowed. Returns NULL on a duplicate or a NULL name. Copies the name (`strdup`). New symbols start with `initialized = false`, `used = false`, M4 fields zero/NULL. Whoever declares with an initializer sets `initialized`.
- **`sym_lookup`** walks from the current scope up through `parent` until the pointer is NULL (so the global scope is searched too). The first match wins, which is what makes shadowing work. It never changes `current_scope`.
- **`sym_lookup_local`** searches only the current scope.
- **`find_in_scope(scope, name)`** is the private helper behind all lookups. It takes the scope as an input, changes nothing, and never walks to the parent.
- **`class_member(cls, name)`**: guard (NULL, kind not `SYM_CLASS`, `members` NULL), then one call `find_in_scope(cls->members, name)`. Members include attributes **and** methods and constructors. Does not need `ensure_global`.
- **`class_lookup(name)`**: `sym_lookup(name)`, then return the card only if its kind is `SYM_CLASS`, else NULL (**option A**: the innermost declaration wins, even if it is not a class, as in C and C++; gives a clear "is a variable, not a class" error).
- **`scope_enter` returns the new `Scope *`** (decided, option A). M4 writes: `cls->members = scope_enter(SC_CLASS, "Point");`. Callers that ignore the result (M3's `block`) are unaffected. Header prototype and `symtab.c` already updated.
- **`symtab_print`** prints one row per symbol: name, kind, type (via `type_name`), scope id, scope kind, owner (`-` for blocks), line, init, used, signature (parameter types for FUNC/METHOD/CTOR, else `-`). The header line is always printed.

## Shared flag with M4 (proposal, M4 has not confirmed)

`extern bool in_function_body;` is declared in `symtab.h` and defined in `symtab.c`.

1. M4's `func_def` opens the FUNCTION scope, adds the params, sets the flag to `true`.
2. M3's `block` rule sees the flag: it clears it, does **not** call `scope_enter`, and must **not** call `scope_exit` at the matching `}`.
3. M4 closes the function scope at the end of `func_def`.

Reason: one scope per function, so `f(int a) { int a; }` is a redeclaration error and the printed table has no empty extra scope.

## Block scopes in `parser.y` (Part 4)

Bison is a bottom-up parser: a rule's action runs only when the rule is **reduced**, after everything inside it. An action at the end of `block` would therefore run *after* the declarations inside were inserted, so they would land in the **outer** scope. The scope must open right after `{`.

- **`block_open : '{'`** is a small rule that reduces right after `{`. Its action calls `scope_enter(SC_BLOCK, NULL)`. It accepts exactly the same programs as the bare `{`, so the language does not change.
- **One shared rule, not four mid-rule actions.** The four `block` alternatives all start the same way; four separate empty rules after `{` would be a reduce/reduce conflict. One rule reduced once avoids it.
- **Its value** (`%type <ival> block_open`): `1` = "I opened a scope", `0` = "I skipped" (function body, see the flag below). The bag lives on Bison's value stack while the block is parsed, so nested blocks cannot overwrite each other. A single global variable could not do this.
- **Closing:** each of the four `block` alternatives ends with `if ($1 == 1) scope_exit();`. Four identical one-liners were chosen over a shared closing rule, which would have needed advanced stack tricks to read `block_open`'s value.
- **The flag is read once and cleared** by `block_open`, so at the closing `}` it cannot tell what the opening did. That is why the opening's answer is stored in the bag.

## Control-flow quads (Part 5 onward)

Quad format (plan §6.3): `OP arg1, arg2, result`, empty fields blank. Mine: `LABEL , , L`, `JMP , , L`, `JZ c, , L`, `JNZ c, , L`.

**Method for placing hooks.** (1) Write the target quads first. (2) For each quad ask: what part of the source has the parser already read when it must be written? (3) If it can wait for the end of the rule, use a normal action. If it must be written in the middle, put a hook between those two symbols. (4) A hook that must read an earlier symbol of the same rule (`$4`) or is used once: mid-rule action. A hook shared by several alternatives: a separate rule (like `block_open`). (5) Run `bison -v`: a conflict means the hook is in a bad place.

Reading and writing a mid-rule action's value needs the slot named by hand, because the invisible symbol has no `%type`: write `$<sval>$ = x;` and read `$<sval>6`.

### `while` (done)

Target quads for `knead (cond) { body }`:

```
LABEL , , L1        <- loop start
(condition quads from expr)
JZ    c , , L2      <- condition false: leave the loop
(body quads)
JMP   , , L1        <- back to the start
LABEL , , L2        <- loop end
```

Rule: `while_stmt : KW_WHILE start_while '(' expr ')' { mid-rule } block { end }`.

| Position | Symbol | What it does |
|---|---|---|
| `$1` | `KW_WHILE` | |
| `$2` | `start_while` | separate empty rule, `%type <sval>`: creates `L1`, emits `LABEL L1`, hands `L1` up |
| `$3`, `$5` | `'('`, `')'` | |
| `$4` | `expr` | the condition (no value yet, see placeholder below) |
| `$6` | mid-rule action after `')'` | creates `L2`, emits `JZ`, hands `L2` up as `$<sval>$` |
| `$7` | `block` | the body |
| end | action after `block` | emits `JMP $2`, then `LABEL $<sval>6` |

Why each quad sits where it does: `LABEL L1` must come before the condition (so it is a hook right after `KW_WHILE`); `JZ` needs the finished condition but must come before the body (hook after `')'`); `JMP` and `LABEL L2` come after the body (end of the rule). Nested `while` works without extra rules because every label is numbered by `new_label()` in the order the hooks run, and each loop keeps its own two labels on the value stack.

Expected quads for `knead (hot) { knead (hot) { } }` (inner loop entirely inside the outer one; labels numbered in the order hooks run):

```
LABEL , , L1
JZ T1, , L2
LABEL , , L3
JZ T1, , L4
JMP , , L3
LABEL , , L4
JMP , , L1
LABEL , , L2
```

**Not done / placeholders**
- The `JZ` condition is the text `"T1"` because M2's `expr` carries no value yet. It becomes `$4`'s place (temp or literal) once M2 adds `ExprAttr`.
- The quad check is open: I will compare the printed quads with this layout when M2's real `quad` module exists. Until then `quad_tmp.h/.c` stand in; to see them, add a temporary `quad_print(stdout);` after `yyparse()` in `main.c` (not committed; M1 owns the driver).
- `quad_tmp.c` was added to the `Makefile` build line: tell M1.

### `if`, `if-else`, `else if` (done)

Target quads (plan §6.3):

```
plain if                      if-else                        else-if chain
(cond)                        (cond)                         (c1)
JZ c, , L1                    JZ c, , L1                     JZ c1, , L1
(A)                           (A)                            (A)
LABEL , , L1                  JMP , , L2                     JMP , , L2
                              LABEL , , L1                   LABEL , , L1
                              (B)                              (c2 ... the whole inner if ...)
                              LABEL , , L2                   LABEL , , L2
```

An `if` jumps only forward, so, unlike `while`, nothing is needed before the condition. The label made by `start_if` always means "where to go when the condition is false": the end for a plain `if`, the start of the else part otherwise.

Rules:

| Rule | Symbols | Action |
|---|---|---|
| `start_if` (`%type <sval>`) | `KW_IF '(' expr ')'` | creates a label, emits `JZ`, hands the label up |
| `if_then` (`%type <sval>`) | `start_if block` | creates `Lend`, emits `JMP Lend`, then `LABEL $1` (the else part starts), hands `Lend` up |
| `if_stmt`, plain | `start_if block` | emits `LABEL $1` |
| `if_stmt`, if-else | `if_then KW_ELSE block` | emits `LABEL $1` (that is `Lend`) |
| `if_stmt`, else-if | `if_then KW_ELSE if_stmt` | emits `LABEL $1` (that is `Lend`) |

Why the shared rules: the three alternatives start with the same symbols, and a hook in each would be several empty rules reducible at the same moment (reduce/reduce conflict; Bison reported 1 and dropped the else-if alternative). Moving the shared start into `start_if` and `if_then` leaves one reduction each, same idea as `block_open`. The plain `if` stays `start_if block` because `if_then` always emits a `JMP` and an extra label, which a plain `if` must not have; the parser chooses by the next token (`KW_ELSE` means `if_then`). Result: 0 conflicts.

Else-if needs no special code: the inner `if_stmt` produces its own `JZ`, labels and end, and sits entirely between `LABEL Lelse` and the outer `LABEL Lend`.

Checked output (scratch copy, `JZ C` and `JZ T1` are the placeholders): all three shapes printed the target layout, including an inner `while` inside an `if` and inside an `else`.

**Not done:** placeholder condition `"C"` (becomes `$3`'s place when M2's `expr` carries a value, which is `$3` inside `start_if`); quad check against M2's real module.

## Waiting on teammates (decided: wait, then implement)

Each place is marked in the code with `TODO(M1)`, `TODO(M2)` or `TODO(M4)`. Search for `TODO(` to find them.

| Waiting on | What is missing | What to do when it lands |
|---|---|---|
| M1 | `diag.h/.c` | Replace the `fprintf` calls with `diag_error` (`enough`/`skip` outside a loop, loops nested too deeply) and `diag_warning` (unused variable, in `symtab.c`; needs a column). Add `diag.c` to the `Makefile`. |
| M1 | `main.c` printing the quads and the symbol table | Run the quad check for `while`, `if`, `repeat-until`, `for`, `enough`, `skip`. |
| M2 | value of `expr` | Replace the `"C"` / `"T1"` placeholders in the four `JZ` lines. |
| M2 | how `expr` writes char and string literals in quads | Make `case_const` match (today a char is its number, a string has no quotes). |
| M2 | `quad.h/.c` | Change the `#include`, delete `quad_tmp.h/.c`, update the `Makefile`. |
| M2 | `types.h` | Change the `#include` in `symtab.h`, delete `types_tmp.h`. |
| M2 | `decl` inserting into the table | Test two `for` loops that both declare `i`, and the scope rules. |
| M4 | function rules setting `in_function_body` | Test that a function body opens only one scope. |

## To tell the team (not sent yet)

- **M2:** the `Type` copy follows plan §6.2 exactly; please do not change its shape. `symtab.h` is ready to read.
- **M4:** the flag protocol above; `Symbol` has `param_count`, `param_type`, `members`; `Scope` gained `last_symbol`. Ask how an object declaration (`Point p;`) is stored (`SYM_OBJECT` or `SYM_VAR`). `scope_enter` now **returns** the new `Scope *`, so M4 can write `cls->members = scope_enter(SC_CLASS, "Point");`. This is already in `symtab.h`.
- **M1:** `diag_warning(line, col, ...)` needs a column, but `Symbol` only has `line`. Today unused warnings use `fprintf(stderr, ...)` as a stub. Also: `strdup` is not standard C; check it builds with WinFlexBison, or replace with `malloc` + `strcpy`.
- **M1:** also, `symtab.c` and `quad_tmp.c` are now in the `Makefile` build line. The `%type <ival> block_open` and `%type <sval> start_while` lines were added to section 0 of `parser.y` (M2 owns that section now).
- **M2:** the stand-in `quad_tmp.h/.c` uses your §6.2 signatures (`quad_emit`, `new_temp`, `new_label`, `quad_disable`, `quad_print`), so `parser.y` only needs `#include "quad.h"` when yours lands. `while` needs `expr` to hand up its result (`place`) so `JZ` can use it instead of the `"T1"` placeholder.
- **Everyone:** nobody calls `scope_enter(SC_GLOBAL, ...)`.

## Open questions

- `class_lookup` uses option A (innermost declaration wins): mention it to M4.
- `strdup` portability on the Windows build.
- Column for warnings (above).

## Files

| File | Purpose |
|---|---|
| `symtab.h` | Shapes, enums, tool prototypes, the `in_function_body` flag |
| `symtab.c` | The implementation |
| `types_tmp.h` | Temporary `Type` and `type_name` (delete when M2's `types.h` lands) |
| `quad_tmp.h`, `quad_tmp.c` | Temporary stand-in for M2's quad module (delete when `quad.h/.c` lands; change the `#include` in `parser.y` and the `Makefile` entry) |
| `tests/unit/test_symtab.c` | Standalone checks, not part of `make test`. Run: `gcc -Wall -Wextra -I. tests/unit/test_symtab.c symtab.c -o /tmp/test_symtab && /tmp/test_symtab` (WSL) |
