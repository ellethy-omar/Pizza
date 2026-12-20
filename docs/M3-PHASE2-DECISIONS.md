# M3 Phase 2: Decisions and Status

Working notes for the symbol table (`symtab.h`, `symtab.c`). Companion to [M3-PHASE2-ROADMAP.md](M3-PHASE2-ROADMAP.md). Update it as decisions change.

## Status

- [x] Part 0: groundwork (`%union`, `%type`, `$$`/`$1`, why `Type` exists)
- [x] Part 1: `symtab.h` designed. **Still to do: message M2 and M4** (see "To tell the team")
- [x] Part 2: `scope_enter`, `scope_exit`, `sym_insert`, `sym_lookup`, `sym_lookup_local`. `tests/unit/test_symtab.c` passes 44/44 (including class_lookup, class_member and symtab_print)
- [x] Part 3: `class_member`, `class_lookup`, `symtab_print` (with a `scopekind` column), all in `symtab.c`
- [ ] Part 4 onward: see the roadmap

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

## To tell the team (not sent yet)

- **M2:** the `Type` copy follows plan §6.2 exactly; please do not change its shape. `symtab.h` is ready to read.
- **M4:** the flag protocol above; `Symbol` has `param_count`, `param_type`, `members`; `Scope` gained `last_symbol`. Ask how an object declaration (`Point p;`) is stored (`SYM_OBJECT` or `SYM_VAR`). `scope_enter` now **returns** the new `Scope *`, so M4 can write `cls->members = scope_enter(SC_CLASS, "Point");`. This is already in `symtab.h`.
- **M1:** `diag_warning(line, col, ...)` needs a column, but `Symbol` only has `line`. Today unused warnings use `fprintf(stderr, ...)` as a stub. Also: `strdup` is not standard C; check it builds with WinFlexBison, or replace with `malloc` + `strcpy`.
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
| `types_tmp.h` | Temporary `Type` (delete when M2's `types.h` lands) |
| `tests/unit/test_symtab.c` | Standalone checks, not part of `make test`. Run: `gcc -Wall -Wextra -I. tests/unit/test_symtab.c symtab.c -o /tmp/test_symtab && /tmp/test_symtab` (WSL) |
