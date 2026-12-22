# M3: Control Flow and Blocks (`parser.y` Section C)

**Owner:** M3 · **Steps:** M3-1 to M3-7 · **Status:** grammar complete, 0 Bison conflicts, 21 tests passing

This document describes every grammar rule in Section C of `parser.y`, the Pizza syntax each rule accepts, and the design decisions behind it. It covers the requirements "If-then-else statement, while loops, repeat-until loops, for loops, switch statement" and "Block structure (nested scopes where variables may be declared at the beginning of blocks)" from the project document.

## 1. Keywords used

The grammar only uses token names. The Pizza spellings are defined in `lexer.l`.

| Concept | Token | Pizza spelling |
|---|---|---|
| if / else | `KW_IF` / `KW_ELSE` | `taste` / `otherwise` |
| while | `KW_WHILE` | `knead` |
| repeat / until | `KW_REPEAT` / `KW_UNTIL` | `stir` / `until` |
| for | `KW_FOR` | `slice` |
| switch / case / default | `KW_SWITCH` / `KW_CASE` / `KW_DEFAULT` | `menu` / `dish` / `houseSpecial` |
| break / continue / return | `KW_BREAK` / `KW_CONTINUE` / `KW_RETURN` | `enough` / `skip` / `voila` |

## 2. Rules overview

| Rule | Meaning | Used by |
|---|---|---|
| `statement` | One statement of any kind | `stmts`, `top_item` (M2) |
| `block` | `{ declarations first, then statements }` | `statement`, every control structure, function and method bodies (M4) |
| `decls` | One or more declarations | `block` |
| `stmts` | One or more statements | `block`, `case_body` |
| `if_stmt` | if / if-else / else-if chain | `statement` |
| `while_stmt` | Pre-test loop | `statement` |
| `repeat_stmt` | Post-test loop | `statement` |
| `for_stmt`, `for_init` | Counted loop and its first header part | `statement` |
| `switch_stmt`, `cases`, `case`, `case_const`, `case_body`, `default_opt` | Switch and its parts | `statement` |

Rules reused from other sections: `decl` (M2), `expr` (M2), `assignment` (M2), `call` (M4).

> **Naming note.** In the current `parser.y` four rules still carry working names: `statementList` (= `stmts`), `declList` (= `decls`), `caseList` (= `cases`) and `default_stmt` (= `default_opt`). They will be renamed to the contract names (Work Division §4.3) before the pull request. The grammar does not change.

## 3. Statements

```yacc
statement
    : assignment ';'
    | call ';'
    | if_stmt
    | while_stmt
    | repeat_stmt
    | for_stmt
    | switch_stmt
    | block
    | KW_BREAK ';'
    | KW_CONTINUE ';'
    | KW_RETURN ';'
    | KW_RETURN expr ';'
    ;
```

```
x = x + 1;        // assignment
serve();          // function call
enough;           // break
skip;             // continue
voila;            // return
voila a + b;      // return a value
```

**Decisions**

- Simple statements (assignment, call, break, continue, return) end with `;`. Control structures end with a `}`, except `repeat`, which ends with `;` (see §6).
- `block` is itself a statement, so a bare `{ ... }` can be used anywhere to open a new scope.
- `break` outside a loop or switch, and `return` outside a function, are **accepted on purpose**. They are semantic errors, checked in Phase II (Work Division §6 trap 4).

## 4. Blocks: `block`, `decls`, `stmts` (M3-1)

```yacc
block
    : '{' '}'                 // empty block
    | '{' stmts '}'           // statements only
    | '{' decls '}'           // declarations only
    | '{' decls stmts '}'     // declarations before statements
    ;

stmts : statement | stmts statement ;
decls : decl      | decls decl ;
```

```
{ }
{ mozzarella x = 1; }
{ x = 1; }
{
    mozzarella sum = 0;     // declarations first
    sum = sum + 1;          // then statements
}
```

**Decisions**

- **Declarations must come first.** The project document says variables may be declared "at the beginning of blocks". A declaration after a statement is a syntax error:

  ```
  { x = 1; mozzarella y = 2; }     // rejected
  ```

  The message is `declaration of 'y' must be at the beginning of a block, before any statement` (rule `misplaced_decl`). The name is still declared and parsing goes on, so later uses of it give no further errors. A `dish` is not a block, so a declaration directly in it gives the same message.

- **Four alternatives with non-empty lists.** The obvious form, `'{' decls stmts '}'` with lists that can be empty, causes a shift/reduce conflict. After `{`, an `IDENT` may start a declaration (`Point p;`) or a statement (`p = 1;`), and with one token of lookahead the parser cannot decide whether to close an empty `decls`. Making `decls` and `stmts` non-empty and listing the four block shapes removes the decision (Work Division §6 trap 1).
- **Left recursion** (`stmts statement`, not `statement stmts`). Bison reduces after each item, so the parser stack stays small however long the list is.
- **Nesting comes for free.** Every control structure ends in a `block`, a block contains statements, and every control structure is a statement:

  ```
  block → stmts → statement → while_stmt → block → stmts → statement → if_stmt → block → ...
  ```

  So any structure can be nested in any other, to any depth, without extra rules.
- **One `block` for everything.** Function, method and constructor bodies (M4) use the same rule, so they get the same "declarations first" layout.

## 5. If statement (M3-3)

```yacc
if_stmt
    : KW_IF '(' expr ')' block                       // if
    | KW_IF '(' expr ')' block KW_ELSE block         // if-else
    | KW_IF '(' expr ')' block KW_ELSE if_stmt       // else-if chain
    ;
```

```
taste (x > 10) {
    x = 0;
} otherwise taste (x > 5) {
    x = 1;
} otherwise {
    x = 2;
}
```

**Decisions**

- **The condition is any `expr`.** Boolean variables (`taste (ready)`), negation (`taste (!ready)`), literals, calls and combinations are all valid. The grammar does not restrict the condition to relational or logical operators. Checking that the condition is a boolean is a **type check**, done by the Phase II semantic analyzer, so `taste (5 + 3) { }` is accepted in Phase I.
- **Braces are mandatory** (Work Division §4.1). Because every body is a `block`, it is always clear which `if` an `otherwise` belongs to. There is **no dangling-else problem**, so the textbook matched/open-if technique is not needed, and Bison reports 0 conflicts.
- **Else-if chains** use the third alternative: after `otherwise`, the rest of the chain is itself an `if_stmt`. This lets `otherwise taste (...)` be written without an extra pair of braces, and chains of any length work by recursion.

## 6. Loops (M3-4, M3-5)

### 6.1 While

```yacc
while_stmt : KW_WHILE '(' expr ')' block ;
```

```
knead (n < 10) {
    n = n + 1;
}
```

Same shape as the plain `if`. Nested while loops need no extra rule: `while_stmt` ends with `block`, a block contains statements, and `while_stmt` is one of the statements.

### 6.2 Repeat-until

```yacc
repeat_stmt : KW_REPEAT block KW_UNTIL '(' expr ')' ';' ;
```

```
stir {
    n = n - 2;
} until (n <= 0);
```

**Decisions**

- It is a **do-while**: the body runs first, then the condition is checked. The loop stops when the condition becomes **true** (the opposite of `while`). That meaning matters in Phase II code generation; the grammar only fixes the shape.
- `while_stmt` cannot be reused for the ending, because it brings its own body. The condition is written out explicitly after `KW_UNTIL`.
- **It ends with `;`.** `if`, `while` and `for` end with `}`, but `repeat` ends with `)`, like an ordinary simple statement, so it needs a terminating `;`.

### 6.3 For

```yacc
for_init
    : assignment ';'
    | decl
    ;

for_stmt
    : KW_FOR '(' for_init expr ';' assignment ')' block
    ;
```

```
slice (mozzarella i = 0; i < 8; i = i + 1) { ... }   // init is a declaration
slice (i = 0; i < 8; i = i + 1) { ... }              // init is an assignment
```

The header has three parts:

| Part | Example | Rule |
|---|---|---|
| Init | `mozzarella i = 0;` or `i = 0;` | `for_init` (declaration or assignment) |
| Condition | `i < 8` | `expr` |
| Step | `i = i + 1` | `assignment` |

**Decisions**

- **Semicolon accounting.** M2's `decl` already ends with `;`, but `assignment` does not. So `for_init` adds the `;` only to the assignment option. Either way, `for_init` always consumes exactly one `;`, and `for_stmt` never needs to know which option was used.
- The **step is an `assignment` with no `;`**, which is why M2's `assignment` rule does not include one.
- `for_init` is a separate rule rather than two copies of `for_stmt`. Bison does not support inline grouping such as `(a | b)` inside a rule, and a separate rule avoids writing `expr ';' assignment ')' block` twice.
- All three parts are **required**. `slice (mozzarella i = 0; i < 8) { }` is a syntax error.

## 7. Switch (M3-6)

```yacc
case_const
    : INT_LIT
    | CHAR_LIT
    | STRING_LIT
    | BOOL_LIT
    | '-' INT_LIT
    ;

case_body
    : stmts
    | %empty
    ;

case        : KW_CASE case_const ':' case_body ;
cases       : case | cases case ;
default_opt : KW_DEFAULT ':' case_body ;      // currently default_stmt

switch_stmt
    : KW_SWITCH '(' expr ')' '{' cases '}'
    | KW_SWITCH '(' expr ')' '{' cases default_opt '}'
    ;
```

```
menu (size) {
    dish 1:
        price = 50;
        enough;
    dish 2:              // empty body: falls through to dish 3
    dish 3:
        price = 80;
        enough;
    houseSpecial:
        price = 100;
}
```

### 7.1 Case labels: literal constants only

Allowed: integers, negative integers, characters, strings and booleans.

```
dish 1:   dish -1:   dish 'L':   dish "big":   dish hot:
```

Not allowed:

| Label | Example | Why |
|---|---|---|
| Float | `dish 2.5:` | A switch compares values for **exact equality**, and floating-point arithmetic is not exact (`0.1 + 0.2` is stored as `0.30000000000000004`, so `dish 0.3:` would never match). C, C++ and Java forbid floats in a switch for the same reason. |
| Variable | `dish small:` | Case labels must be fixed values (Work Division §4.1: "`case` takes a constant"). |
| Named constant | `dish SMALL:` (declared with `secretSauce`) | The parser only sees an `IDENT` and cannot tell a constant from a variable without the symbol table, which comes in Phase II. Like C, Pizza does not allow it. |

**Why constants only.** If every label is a known constant, the compiler can detect duplicate labels (`dish 1: ... dish 1:`) and compile the switch into a jump table instead of a chain of comparisons. Languages that allow variable labels (Go, JavaScript) give up both benefits and treat a switch as an if-else chain.

**Comparison with other languages**

| Language | Floats | Strings | Variables |
|---|---|---|---|
| C | ❌ | ❌ | ❌ |
| Java | ❌ | ✅ | only `final` constants |
| **Pizza** | ❌ | ✅ | ❌ |

**Negative labels.** The lexer returns numbers without a sign (M1-4: "`-` belongs to the parser"), so `dish -1:` arrives as `'-' INT_LIT`. `case_const` has a separate alternative for it. M2's `literal` rule is not reused here because it also includes `FLOAT_LIT`.

### 7.2 Case bodies, break and fall-through

- A case body is a list of statements, or **empty**.
- **`break` (`enough`) is just a statement** inside the body, not part of the case rule. It is optional: without it, execution falls through to the next case. An empty body (`dish 2:` above) always falls through.
- The empty `case_body` causes no conflict: a case body is always followed by `dish`, `houseSpecial` or `}`, and none of those can start a statement.
- **Declarations inside a case need braces** (Work Division §4.1). `case_body` uses `stmts`, which contains no declarations, but a `block` is a statement:

  ```
  dish 1:
      mozzarella x = 5;      // rejected
  dish 2: {
      mozzarella x = 5;      // accepted: the braces make it a block
      price = x;
  }
  ```

### 7.3 Default and the number of cases

- **The default (`houseSpecial`) is optional and must come last** (Work Division §4.1). It has no label: `houseSpecial:`. A `dish` after `houseSpecial` is a syntax error.
- **A switch needs at least one `dish`.** These are rejected:

  ```
  menu (x) { }                           // no cases
  menu (x) { houseSpecial: y = 1; }      // default only
  ```

  C and Java allow both. Pizza is stricter on purpose: an empty switch does nothing, and a default-only switch is equivalent to its body, so both most likely indicate a mistake.

## 8. Phase I vs Phase II

The grammar checks **shape only**. These are accepted in Phase I and left to the Phase II semantic analyzer:

| Accepted by the grammar | Checked in Phase II |
|---|---|
| `taste (5 + 3) { }` | The condition must be boolean |
| `enough;` outside a loop or switch | `break` placement |
| `skip;` outside a loop | `continue` placement |
| `voila x;` outside a function | `return` placement |
| `dish 1: ... dish 1:` | Duplicate case labels |
| `menu (name) { dish 1: }` | Label type must match the switch expression |

## 9. Tests (M3-7)

All tests pass, and Bison reports 0 conflicts and 0 warnings.

**Valid** (`tests/valid/`, must be accepted):

| File | Covers |
|---|---|
| `m3_blocks.pz` | Four block shapes, nested blocks, `Point p;` vs `p = 1;` |
| `m3_if.pz` | if, if-else, else-if chains, condition kinds, empty bodies |
| `m3_loops.pz` | while, repeat-until, break, continue, return |
| `m3_for.pz` | Declaration and assignment init, complex conditions, empty body |
| `m3_switch.pz` | Every label kind, negative labels, fall-through, empty bodies, braces for declarations, nested switch |
| `m3_nesting.pz` | Four levels deep; every structure inside every other one |

**Invalid** (`tests/invalid/`, must be rejected with a line number):

| File | Error |
|---|---|
| `m3_decl_after_stmt.pz` | Declaration after a statement in a block |
| `m3_repeat_no_until.pz` | `stir { }` with no `until` |
| `m3_repeat_no_semicolon.pz` | Missing `;` after `until (...)` |
| `m3_if_no_braces.pz` | If body without braces |
| `m3_if_no_parens.pz` | If condition without parentheses |
| `m3_else_without_if.pz` | `otherwise` with no `taste` |
| `m3_for_missing_step.pz` | For header with two parts |
| `m3_for_extra_semicolon.pz` | `;` after the for step |
| `m3_break_no_semicolon.pz` | `enough` without `;` |
| `m3_case_float.pz` | Float case label |
| `m3_case_variable.pz` | Variable case label |
| `m3_switch_no_cases.pz` | Empty switch |
| `m3_switch_default_only.pz` | Switch with only a default |
| `m3_default_not_last.pz` | `dish` after `houseSpecial` |
| `m3_decl_in_case.pz` | Declaration in a case without braces |

To run only the M3 tests from the project root:

```bash
make
for f in tests/valid/m3_*.pz;   do ./pizza "$f" >/dev/null 2>&1 && echo "PASS $f" || echo "FAIL $f"; done
for f in tests/invalid/m3_*.pz; do ./pizza "$f" >/dev/null 2>&1; [ $? -eq 1 ] && echo "PASS $f" || echo "FAIL $f"; done
```
