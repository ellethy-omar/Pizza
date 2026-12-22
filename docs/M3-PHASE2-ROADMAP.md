# M3 Phase 2 Roadmap: Symbol Table, Scopes, Control Flow

**Owner:** M3 · **Tasks:** T3.1–T3.9 (28 pts) · **Source plan:** [Phase2-Work-Division.md](Phase2-Work-Division.md) §5 (Member 3), §6.2 contracts, §6.3 quads

There are 12 parts. Do them in order: each one uses what the previous one built. For each part, think through the questions under "Understand first" before you write any code.

## Progress

- [x] Part 0: Groundwork
- [x] Part 1: Design `symtab.h` (push early, others wait on it). Note: the message to M1, M2 and M4 is still to be sent
- [x] Part 2: Core of `symtab.c`, scopes and lookup
- [x] Part 3: Class support and printing (module complete; `tests/unit/test_symtab.c` passes 44/44)
- [x] Part 4: Block scopes in `parser.y` (0 conflicts; scopes not yet checked in a real run because nothing inserts symbols until M2's `decl` lands)
- [~] Part 5: Jumps in one pass, first construct `while`. Code done (`start_while`, `JZ` mid-rule action, `JMP`/`LABEL` end action), 0 conflicts, 113 tests pass. **Still open:** check the quads against the plan's layout once M2's real `quad` module and `expr` values exist (`JZ` uses the placeholder `"T1"`; stand-in files `quad_tmp.h/.c` and a `Makefile` entry)
- [~] Part 6: `if`, if-else, else-if. Code done (`start_if`, `if_then`), 0 conflicts, 113 tests pass. **Still open:** same as Part 5: check the quads once M2's real `quad` module and `expr` values exist (`JZ` uses the placeholder `"C"`)
- [~] Part 7: `repeat-until`. Code done, 0 conflicts. **Still open:** quad check (needs M2)
- [~] Part 8: `for`, with its own scope for the loop variable. Code done, 0 conflicts. **Still open:** quad check (needs M2)
- [~] Part 9: Break and continue (loop stack). Code done. **Still open:** quad check; errors go through `fprintf` until M1's `diag`
- [~] Part 10: `switch`: dispatch, fall-through, `default`, nesting. Code done, 0 conflicts, 113 tests pass. **Still open:** quad check; `"C"` stands for the subject until M2
- [~] Part 11: Control-flow checks. Done: `enough`/`skip` outside a loop, duplicate case labels. **Waiting on M2:** boolean conditions, case type against the subject
- [ ] Part 12: Tests and documentation

---

## Part 0: Groundwork (reading, no code)

**Goal:** understand the tools before you use them.

**Understand first**
- What is a quadruple? Why `OP a1, a2, result` and not just text like `x = a + b`?
- In Bison, what are `$$`, `$1` and `$2`? Where does `%union` come in, and what does `%type` attach to a nonterminal?
- Read the contracts in §6.2 and the quad table in §6.3 of the plan. Which functions will **you** call, and which will others call on **you**?

**Done when:** you can explain how a value travels from `expr` up into your `if_stmt` action.

---

## Part 1: Design `symtab.h` (T3.1, Day 1–2), others are waiting on this

**Goal:** the data shapes and function list. Declarations only, no bodies.

**Understand first**
- What is a **scope** in your design: a node in a tree, or an entry on a stack? Why does the plan keep scopes after you exit them?
- What does each symbol *kind* (`VAR`, `PARAM`, `FUNC`, `CLASS`, `ATTR`, …) need that the others don't?
- How will a function symbol store its parameter types in order? How will a class symbol point to its members?

**Build:** `symtab.h`, plus a temporary `Type` copied exactly from the contract until M2 pushes `types.h`.

**Done when:** M2 and M4 have read it and agreed to it, and the function-body scope flag is settled with M4.

---

## Part 2: Core of `symtab.c`, scopes and lookup

**Goal:** `scope_enter`, `scope_exit`, `sym_insert`, `sym_lookup`, `sym_lookup_local`.

**Understand first**
- Where is the "current scope" kept?
- How does lookup walk outward? What stops it?
- Which lookup does insert use to detect duplicates, and why does that still allow shadowing?

**Build:** the functions, plus a throwaway test `main` with no Bison.

**Done when:** your test shows all three of these:
- An inner variable is not visible after exit.
- Shadowing works.
- A duplicate in the same scope returns NULL.

---

## Part 3: Class support and printing

**Goal:** `class_lookup`, `class_member`, `symtab_print`.

**Understand first**
- A class's members live in their own scope. How does `class_member` search only that scope?
- Since scopes are kept after exit, how do you visit **every** scope at print time?

**Build:** the remaining functions and the print format (name, kind, type, scope id and owner, line, initialized, used, signature).

**Done when:** a hand-built table with a class, a method and nested blocks prints cleanly.

**Milestone:** the module is complete. Push it. M2 and M4 are unblocked.

---

## Part 4: Block scopes in `parser.y` (T3.2)

**Goal:** `{` opens a scope and `}` closes it. Unused variables give a warning on exit.

**Understand first**
- Why must the scope open at `{` and not when the whole `block` reduces? (Think about when the declarations inside get inserted.)
- `block` has four alternatives. Do you add the enter action four times, or is there a cleaner way?
- Function bodies: how does your flag stop a second scope from opening on top of the parameter scope?

**Done when:**
- `make` still gives **0 conflicts**.
- The old tests still pass.
- The symbol table shows nested block scopes.

---

## Part 5: How jumps work in a one-pass parser (concept + first construct: `while`)

**Goal:** learn the core trick of the whole phase on the simplest loop.

**Understand first**
- `while` needs a label **before** the condition is evaluated. The parser emits quads as it goes. So at what moment must that label be created and emitted?
- What is a **mid-rule action**? What is an **empty marker nonterminal**? Why does the plan prefer the second? (Hint: think about what Bison must decide when it sees `KW_WHILE`.)
- How does a label created early reach the action at the end of the rule?

**Build:** `while` only. Use a literal condition if M2's `expr` isn't ready yet.

**Done when:** the quads match the plan's `while` layout and Bison still reports 0 conflicts.

---

## Part 6: `if`, if-else and else-if chains (T3.3)

**Understand first**
- Plain `if` needs one label. `if-else` needs two. Where does each jump go?
- In an else-if chain the inner `if_stmt` is a separate statement. Does it need its own end label, or should it share the outer one? Which is simpler? Does either produce wrong code?

**Done when:** all three shapes produce correct quads. Trace them by hand on paper first.

---

## Part 7: `repeat-until` (T3.3)

**Understand first**
- The body comes first and the loop stops when the condition is **true**. Which conditional jump goes back to the start, `JZ` or `JNZ`? Check that against the plan's layout.

**Done when:** a countdown loop's quads read correctly.

---

## Part 8: `for` (T3.4), the hardest loop

**Understand first**
- The step is *parsed* before the body but must *run* after it. You can't reorder quads after emitting them. How does the plan's layout (`Lcond`, `Lstep`, `Lbody`, `Lend`) get around that using only jumps?
- Draw the control flow as boxes and arrows before writing anything.
- Where does the `for` init variable's scope begin and end?

**Done when:** you can trace the quads by hand for 3 iterations, and the output matches.

---

## Part 9: Break and continue (T3.6)

Do this **before** `switch`, because a switch also pushes a break label.

**Understand first**
- Why is a **stack** the right structure? Think about nested loops.
- A `switch` gives `enough` a target. Does it give `skip` one too? What does `skip` inside a switch inside a loop jump to?
- In a `for`, does `skip` go to `Lcond` or `Lstep`? Why?

**Done when:** nested loops with `enough` and `skip` jump to the right labels.

---

## Part 10: `switch` (T3.5)

**Understand first**
- The tests come **after** the case bodies in the plan's layout. Why does that make fall-through free?
- You need the list of all case labels **at the end** of the switch. Where do you collect them while parsing, and how does that list travel up through `cases`?
- Where does `default` jump, and what happens if there is no default?

**Done when:** fall-through, `enough`, default and a nested switch all produce correct quads.

---

## Part 11: Control-flow checks (T3.7)

**Understand first**
- The required check is that every condition must be `bool`. Where do you get the condition's type from?
- Why should `T_ERROR` **not** trigger a second error?
- Bonus checks:
  - `enough` or `skip` with an empty stack;
  - duplicate case labels, using the list from Part 10;
  - a label type that differs from the switch subject.

**Tip:** add the bool check to each construct as you finish it in Parts 5–10, so this part is mostly the bonuses.

**Done when:** each check gives exactly one error, with a line number.

---

## Part 12: Tests and documentation (T3.8, T3.9)

**Build**
- Golden quad files for every construct, including a test nested 3 deep with `enough` and `skip`.
- One error test per check.
- A doc section with the symbol table format and a printed example, plus one annotated quad example per construct.

**Done when:** `make test` passes and M1 has your section by Day 9.

---

## Timeline

| Days | Parts |
|---|---|
| 1–2 | 0, 1 (push the header!) |
| 3 | 2, 3 |
| 4 | 4, 5, 6, 7 |
| 5 | 8 |
| 6 | 9, 10 |
| 7 | 11 (feature freeze) |
| 8–9 | 12 |
