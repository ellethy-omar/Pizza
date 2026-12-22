# M2 Phase II sections: types, quadruples, declarations, expressions, assignment

Owner: M2 (tasks T2.1–T2.8). Written to be merged by M1 into `docs/Phase2-Document.md` (T1.7). Section numbers say where each part goes. Every example below is real output of `./pizza`.

---

## For section 4: Quadruples

### 4.1 Format and numbering (`quad.h`, `quad.c`)

Each quadruple is printed on one line as `OP arg1, arg2, result`:

- the opcode is padded to 8 columns so the operands line up;
- an empty field in the middle is left blank: `ASSIGN   t2, , x`;
- empty fields at the end are dropped: `FUNC     main`, and an opcode with no fields stands alone: `RET`.

Temporaries are named `t1, t2, …` and labels `L1, L2, …`, numbered in the order they are created over the whole program and never reused. The format and the numbering are fixed because the golden files in `tests/quads/` compare against them exactly.

Quadruples are not printed for a program with lexical or syntax errors (the first syntax error calls `quad_disable()`). A program with only semantic errors still gets its quadruples, so the code around a mistake can still be inspected.

| Function | Purpose |
|---|---|
| `quad_emit(op, a1, a2, res)` | Records one quadruple; `NULL` means an empty field. The strings are copied. |
| `new_temp()`, `new_label()` | Return the next `tN` / `LN` as a new string. |
| `quad_disable()` | Stops recording (called after a syntax error). |
| `quad_print(out)` | Prints every recorded quadruple in order. |
| `quad_count()`, `quad_reset()` | Number recorded; forget everything (unit tests). |

### 4.2 Quadruples for expressions and assignment

| Quadruple | Description |
|---|---|
| `ASSIGN a, , r` | r = a. Used for an initialized declaration and for an assignment to a name. |
| `ADD a, b, r` | r = a + b |
| `SUB a, b, r` | r = a − b |
| `MUL a, b, r` | r = a × b |
| `DIV a, b, r` | r = a / b |
| `MOD a, b, r` | r = a mod b (integers only) |
| `NEG a, , r` | r = −a (unary minus) |
| `LT a, b, r` / `GT` / `LE` / `GE` | r = (a < b), (a > b), (a ≤ b), (a ≥ b); r is a bool |
| `EQ a, b, r` / `NE` | r = (a == b), (a != b); r is a bool |
| `AND a, b, r` / `OR` | r = a && b, a \|\| b |
| `NOT a, , r` | r = !a |

Assignment to an object's attribute (`p.size = v;`) produces `SETF p, size, v`; it is documented with the class quadruples (section 6, M4).

### 4.3 Operands: where a value is (its *place*)

An operand is a temporary (`t3`), a variable or constant name (`x`), or a literal written as follows. A literal needs no quadruple of its own: it appears directly as an operand.

| Literal | Written in a quadruple as | Example |
|---|---|---|
| `mozzarella` (int) | decimal digits | `5` |
| `ranch` (float) | shortest exact form, always with a `.` | `2.5`, `3.0`, `0.1` |
| `olive` (char) | in single quotes, escapes kept | `'a'`, `'\n'` |
| `dough` (string) | in double quotes, escapes kept | `"say \"cheese\""` |
| `oven` (bool) | `true` / `false` | `hot` is written `true`, `cold` is written `false` |

The quadruples use `true`/`false` rather than the source spellings `hot`/`cold`, in the same way that they use operator names (`ADD`) rather than source symbols: they describe meaning, not spelling.

### 4.4 Annotated example

Evaluation order follows the precedence table (section 3.5): the deepest operation is emitted first, and its temporary is used by the operation above it.

```
mozzarella x = 2 + 3 * 4;          MUL      3, 4, t1          t1 = 3 * 4      (* before +)
                                   ADD      2, t1, t2         t2 = 2 + t1
                                   ASSIGN   t2, , x           x = t2
ranch f = x / 2.0;                 DIV      x, 2.0, t3
                                   ASSIGN   t3, , f
oven ok = x >= 10 && !(f == 7.0) || cold;
                                   GE       x, 10, t4
                                   EQ       f, 7.0, t5        parentheses first
                                   NOT      t5, , t6          ! binds tighter than &&
                                   AND      t4, t6, t7        && before ||
                                   OR       t7, false, t8     cold is false
                                   ASSIGN   t8, , ok
mozzarella n = -(x % 3);           MOD      x, 3, t9
                                   NEG      t9, , t10
                                   ASSIGN   t10, , n
olive c = '\n';                    ASSIGN   '\n', , c         a literal is used directly
x = x + 1;                         ADD      x, 1, t11         the value is computed first,
                                   ASSIGN   t11, , x          then stored
f = x;                             ASSIGN   x, , f            int to float: see 4.5
```

### 4.5 Conversions

The only automatic conversion is int to float, in an assignment, an initializer or a mixed arithmetic operation (`1 + 2.5` is a float). No conversion quadruple is emitted: `f = x;` gives `ASSIGN x, , f`. The `ITOF`/`FTOI` quadruples in the plan are an optional bonus and are not implemented.

---

## For section 8: Semantic errors (M2 rows)

Every message is printed as `Semantic error at line L, column C: message`. Each check has its own test file in `tests/semantic/`, which starts with correct lines (no message expected) followed by wrong lines (exactly one message each).

| # | Check (course requirement) | Message | Example | Test file |
|---|---|---|---|---|
| 1 | Variable declaration conflict (R4.1) | `'count' is already declared in this scope (line 4)` | `mozzarella count; ranch count = 2.5;` | `m2_redeclare.pz` |
| 2 | Initializer of the wrong type (R4.2) | `cannot initialize 'ready' of type bool with a value of type int` | `oven ready = 5;` | `m2_init_type.pz` |
| 3 | Undeclared class used as a type (R4.5; check by M4's `check_class_type`) | `'Banana' is not a declared class` | `Banana b;` | `m2_unknown_class.pz` |
| 4 | Improper use of a type by an operator (R4.2) | `improper use of '+': operands are string and int`<br>`improper use of '!': operand is int` | `"pizza" + 1`, `!5` | `m2_operand_types.pz` |
| 5 | Assignment to an undeclared name | `'missing' is not declared` | `missing = 1;` | `m2_assign_undeclared.pz` |
| 6 | Assignment to a constant (extra check) | `cannot assign to constant 'SIZE' (declared with secretSauce at line 4)` | `SIZE = 31;` | `m2_assign_const.pz` |
| 7 | Assigned value of the wrong type (R4.2) | `cannot assign a value of type float to 'n' of type int` | `n = 2.5;` | `m2_assign_type.pz` |
| 8 | Variable used before initialization (R4.3) | `'x' is used before it is given a value (declared at line 25)` | `mozzarella x; x = x + 1;` | `m2_use_before_init.pz` |
| — | One mistake gives one message (see 8.2) | — | `("x" + 1) * 2 + 3` reports only the first `+` | `m2_one_error.pz` |

### 8.1 Type rules

**Operators.** A mismatch is reported at the operator as check 4.

| Operators | Operand types allowed | Result type |
|---|---|---|
| `+` `-` `*` `/` | int or float, in any mix | float if either operand is float, else int |
| `%` | int and int | int |
| `<` `>` `<=` `>=` | two numbers (int/float in any mix), or two chars | bool |
| `==` `!=` | two numbers, or two values of the same type (two strings, two objects of the same class, …) | bool |
| `&&` `\|\|` | bool and bool | bool |
| `!` | bool | bool |
| unary `-` | int or float | the operand's type |

There is no arithmetic on `char`, `bool` or `string` (in particular, `+` does not join strings).

**Storing a value** (initializer, assignment, argument): the value's type must equal the target's type, with one exception: an int may be stored in a float. A float is never stored in an int automatically, and an object may only be stored in a variable of the same class.

### 8.2 One mistake, one message

A value whose error was already reported gets the type `T_ERROR`. Every check accepts `T_ERROR` silently, so a mistake is reported once, where it happens, and not again by each operator, declaration or assignment around it.

- A bad arithmetic operation gives `T_ERROR` (its type, int or float, is unknown).
- A comparison or logical operator always gives `bool`, even after an error, because its type does not depend on its operands. The expression around it can therefore still be checked normally.
- An undeclared name, an unknown class, or an assignment to a constant gives `T_ERROR`, so the initializer or value is not reported a second time.

```
mozzarella a = ("x" + 1) * 2 + 3 - -4;   -> only: improper use of '+': operands are string and int
SIZE = "big";                            -> only: cannot assign to constant 'SIZE' ...
Calzone c = pizza;                       -> only: 'Calzone' is not a declared class
```

### 8.3 Design decisions and known limits

These are deliberate choices of a one-pass compiler, stated so the behaviour is not mistaken for a bug.

1. **"Used before initialization" follows program text order, not run order.** A variable counts as having a value once a declaration with `=` or an assignment to it appears *above* the read, whichever branch or loop that assignment is in. A one-pass compiler sees the program once, from top to bottom, and cannot follow every path a run might take. So this is accepted:

   ```
   mozzarella g;
   taste (a > 0) { g = 1; }
   mozzarella h = g;          // accepted: the assignment to g appears above
   ```

   Inside a loop, a read that appears before the loop's own assignment is reported, because that assignment appears below it. Each variable is reported once, at its first uninitialized read. Constants and parameters always have a value.

2. **Objects are not checked for use before initialization.** Reading an object declared without `bake` (`Box b; b.size = 1;`) is not reported. Only plain variables (`SYM_VAR`) are checked. Extending the check to objects is a decision shared with M4 (object creation), left open.

3. **A shadowed name looks the same in the quadruples.** An inner block may declare a name that hides an outer one, and both are written with the same name in the quadruples: `x = 1` inside and outside the block both give `ASSIGN 1, , x`. The symbol table keeps them apart (different scope numbers), but the quadruples alone do not. A possible fix is to add the scope number to the name (`x@2`); it is not implemented.

4. **No conversion quadruples.** int to float is allowed but not shown as a separate `ITOF` step (section 4.5).

5. **Assignment is a statement, not an expression.** `a = b = c;` and `x = (y = 1);` are syntax errors, so an assignment never has a value or a type of its own.

6. **Relational chains are type errors, not syntax errors.** `a < b < c` parses as `(a < b) < c` (left-associative, like C) and is then rejected because a bool is compared with a number.

7. **Declare before use.** A name declared below its first use is reported as undeclared, for variables (`later = 4; mozzarella later;`) and for classes (`Later l; recipe Later { }`).

---

## For a new section (after 2.1): `types.h`

`types.h` holds the data that grammar rules pass to each other. It is included by `symtab.h` and, through `%code requires`, by `parser.tab.h`, so every module sees the same definitions.

| Name | What it is |
|---|---|
| `TypeKind`, `Type` | The type of a value: `T_INT`, `T_FLOAT`, `T_BOOL`, `T_CHAR`, `T_STRING`, `T_VOID`, `T_CLASS` (with the class name in `Type.cls`), or `T_ERROR` (already reported: matches every type). |
| `type_make(k)`, `type_class(name)`, `type_error()` | Build a type. |
| `type_name(t)` | `"int"`, `"float"`, …, or the class name; used in messages and the symbol table. |
| `type_equal(a, b)` | Same kind, and the same class for objects; `T_ERROR` equals anything. |
| `type_assignable(dst, src)` | May a `src` value be stored in a `dst`? Equal types, or int into float. |
| `type_is_numeric(t)`, `type_is_error(t)` | Shortcuts for the checks. |
| `ExprAttr` | The value of every expression: `type`, `place` (temporary, name or literal; always a heap string) and `sym` (the variable's symbol when the expression is a plain name, else `NULL`). |
| `LValue` | The left side of `=` for a plain name: the target's `type`, `name` and `sym`. (Its `object` field was meant for member targets; member assignment is now its own rule, M4's `member_assign`, so `object` is always `NULL`.) |
| `ArgList` | The arguments of a call, in order (`arglist_new`, `arglist_append`); used for functions, methods and `bake`. |

The `%union` in `parser.y` (section 0, owned by M2) carries these values between rules:

| `%union` member | Used by |
|---|---|
| `sval`, `ival`, `fval` | token values from the lexer (Phase I), M3's labels and flags |
| `ty` (`Type`) | `type`, `prim_type` |
| `ex` (`ExprAttr`) | `expr`, `literal`, `postfix`, `call` |
| `lv` (`LValue`) | `lvalue` |
| `sym` (`Symbol *`) | symbol-table entries (M4) |
| `args` (`ArgList *`) | `args`, `args_opt` |

`vars.h` / `vars.c` (also M2) holds `use_variable(sym, line, col)`, called by M4's `postfix : IDENT` whenever a variable is read: it marks the variable used (for M3's unused-variable warning) and performs check 8.

---

## For section 9: M2 tests

| Suite | Files |
|---|---|
| `tests/semantic/` | one file per check, as in section 8: `m2_redeclare`, `m2_init_type`, `m2_unknown_class`, `m2_operand_types`, `m2_assign_undeclared`, `m2_assign_const`, `m2_assign_type`, `m2_use_before_init`, and `m2_one_error` |
| `tests/quads/` | `m2_decl_expr` (declarations and every operator), `m2_assign` (assignments, int to float, nested blocks), `m2_member_assign` (`SETF`), `m2_program` (a small realistic program) |
| `tests/unit/` | `test_types` (type rules, `ExprAttr`, `ArgList`), `test_quad` (format, numbering, empty fields, disabling) |
| `tests/valid/`, `tests/invalid/` | Phase I `m2_*` files, kept valid under the Phase II checks |
