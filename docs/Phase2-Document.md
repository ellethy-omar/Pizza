# Pizza Language: Phase II Document

CMP(N)403 Languages and Compilers. Phase II deliverable: symbol table, quadruples, syntax error handling and semantic analysis on top of the Phase I lexer and parser.

### Team

| Member | Phase II responsibility | Sections of this document |
|---|---|---|
| Omar Gamal (M1) | Diagnostics, syntax error recovery, readable messages, function calls, driver, test harness, integration | 1, 2, 3, 4.7 (calls), 7, 9, 10 |
| AbdelRahman Mohamed (M2) | Types and quadruple modules; declarations, expressions, assignment, use before initialization | 2.2, 4.1–4.5, 8.1, 8.5–8.7 |
| Seif Eldin Mohamed (M3) | Symbol table and scopes; unused variables; control flow quadruples and checks | 4.6, 5, 8.2 |
| Hazem Yasser (M4) | Functions, classes, objects, constructors, member access, method calls | 4.7 (functions), 6, 8.3, 8.4 |

Every example in this document is real output of `./pizza` on the submitted code.

## 1. Project Overview

Pizza is a small, statically typed, C-like language whose keywords are pizza-making terms (`mozzarella` is `int`, `taste` is `if`, `recipe` is `class`). Phase II turns the Phase I parser into a one-pass translator: Bison action rules build the symbol table, run the semantic checks and emit quadruples while parsing. There is no syntax tree.

Language rules Phase II relies on:

- **Declare before use** for variables, functions, classes and methods. A function's symbol is entered before its body, so recursion works.
- **Quadruples are produced only for programs with no lexical or syntax errors.** The symbol table and every error are always printed.

### 1.1 Running the compiler

```sh
make                          # builds ./pizza (Bison >= 3.6 required)
./pizza program.pz            # full report (four sections + summary)
./pizza -o out.quad program.pz  # same, and the quadruples also go to out.quad
./pizza --tokens program.pz   # token stream only (lexer test mode)
make test                     # unit tests + every test suite
```

The report goes to standard output, in the order the course lists under *Program evaluation*:

```
==================== Quadruples ====================
(not generated: the program has lexical or syntax errors)
==================== Lexical and Syntax Errors ====================
Syntax error at line 3, column 16: unexpected ';'
Syntax error at line 4, column 9: unexpected '*'
Syntax error at line 7, column 12: unexpected ';'
==================== Semantic Errors and Warnings ====================
Semantic error at line 7, column 5: 'b' is not declared
==================== Symbol Table ====================
name           kind     type         scope scopekind owner          line  init  used  signature
a              VAR      mozzarella   1     global    global         2     yes   yes   -
c              VAR      mozzarella   1     global    global         5     yes   yes   -
==================== Summary ====================
0 lexical, 3 syntax, 1 semantic error(s); 0 warning(s)
```

(This is the report of `tests/syntax/m1_three_errors.pz`. The semantic error follows from the first broken line, which should have declared `b`.)

Exit status: **0** no errors (warnings allowed), **1** any lexical, syntax or semantic error, **2** usage or I/O error (bad option, missing file, unwritable `-o` file, or `-o` naming the source file itself).

### 1.2 Web interface

`make gui` starts a local web page at `http://localhost:3000`. The program is typed or picked from the samples, and its tokens, errors, symbol table and quadruples are shown in tabs, stage by stage. The page only runs `./pizza` and displays its report, so it always agrees with the command line.

## 2. Tools and Technologies Used

| Tool | Version tested | Purpose |
|---|---|---|
| Flex | 2.6.4 | Generates the lexical analyzer (`lex.yy.c`) from `lexer.l` |
| GNU Bison | 3.8.2 (3.6 or newer required) | Generates the LALR(1) parser from `parser.y`; uses `parse.error custom` and `parse.lac full` |
| GCC | C99 or later | Compiles the generated code and the modules |
| GNU Make | any | `make`, `make test`, `make unit`, `make clean` |
| Bash | any | Runs `tests/run_tests.sh` |
| Node.js | any recent version, no packages | Only for the web interface (`make gui`) |
| Git / GitHub | any | Version control and team collaboration |

On Windows, build inside WSL or with WinFlexBison: `make FLEX=win_flex BISON=win_bison`. The build fails on any grammar conflict (`-Werror=conflicts-sr -Werror=conflicts-rr`).

### 2.1 Source modules

The source is split by compiler stage. A folder uses only the ones below it in this table, and `common/` uses none of them:

| Folder | Stage |
|---|---|
| `src/` | `main.c`: runs the stages and prints the report |
| `src/frontend/` | Source text to grammar rules: lexer, parser, token names |
| `src/semantic/` | Meaning: symbol table, types, checks |
| `src/ir/` | Intermediate representation: quadruples |
| `src/common/` | Services every stage uses: diagnostics, memory |

The web interface is separate, in `gui/`; no compiler module depends on it.

Generated files and objects go to `build/`; only the `pizza` executable is written to the project root.

| File | Folder | Owner | Role |
|---|---|---|---|
| `lexer.l` | `src/frontend/` | M1 | Tokens, line/column tracking, lexical errors (reported through `diag`) |
| `parser.y` | `src/frontend/` | M2 (sections 0, A, B), M3 (C), M4 (D); M1 error recovery | Grammar, syntax error recovery and reporting. Almost every action is one call to a module of `src/semantic/` |
| `diag.h/.c` | `src/common/` | M1 | Records and prints every error and warning, sorted by position |
| `tokens.h/.c` | `src/frontend/` | M1 | Token names: contract names (`KW_IF`) and display names (`'taste'`) |
| `symtab.h/.c` | `src/semantic/` | M3 | Symbol table and scopes |
| `types.h/.c` | `src/semantic/` | M2 | `Type`, type compatibility (`type_assignable`), expression values (`ExprAttr`), argument lists (`ArgList`) |
| `quad.h/.c` | `src/ir/` | M2 | Records, numbers (`t1`, `L1`) and prints quadruples; follows their jumps to see whether the end of a function can be reached (`quad_end_reachable`) |
| `vars.h/.c` | `src/semantic/` | M2 | Reading a variable: marks it used, checks use before initialization |
| `expr.h/.c` | `src/semantic/` | M2 | Literals, operators (type checks and quads), variable declarations, assignment |
| `control.h/.c` | `src/semantic/` | M3 | `taste`, `knead`, `stir`, `slice`, `menu`: condition checks, labels and jumps, the open loops that `enough` and `skip` refer to |
| `classes.h/.c` | `src/semantic/` | M4 | Functions, classes, objects, constructors, member access, method calls: symbol entries, checks and quads |
| `calls.h/.c` | `src/semantic/` | M1 | Shared call helpers: argument count and type check (`check_call_args`), `PARAM`/`CALL` quads (`emit_call`), plain function calls (`function_call`); used for functions, methods and constructors |
| `memoryAllocation.h/.c` | `src/common/` | shared | Checked allocation for every module: `xmalloc`, `xrealloc`, `xstrdup`, growing arrays (`grow_array`) |
| `main.c` | `src/` | M1 | Driver: options, report, exit status |

### 2.2 Shared data: `types.h` (M2)

`types.h` holds the data that grammar rules pass to each other. It is included by `symtab.h` and, through `%code requires`, by `parser.tab.h`, so every module sees the same definitions.

| Name | What it is |
|---|---|
| `TypeKind`, `Type` | The type of a value: `T_INT`, `T_FLOAT`, `T_BOOL`, `T_CHAR`, `T_STRING`, `T_VOID`, `T_CLASS` (with the class name in `Type.cls`), or `T_ERROR` (an error already reported: matches every type). |
| `type_make(k)`, `type_class(name)`, `type_error()` | Build a type. |
| `type_name(t)` | The word used in a program: `"mozzarella"`, `"ranch"`, …, or the class name; used in messages and the symbol table. |
| `type_equal(a, b)` | Same kind, and the same class for objects; `T_ERROR` equals anything. |
| `type_assignable(dst, src)` | May a `src` value be stored in a `dst`? Equal types, or int into float. |
| `ExprAttr` | The value of every expression: `type`, `place` (temporary, name or literal) and `sym` (the variable's symbol when the expression is a plain name). |
| `LValue` | The left side of `=` for a plain name: the target's `type`, `name` and `sym`. |
| `ArgList` | The arguments of a call, in order; used for functions, methods and `bake`. |

The `%union` in `parser.y` carries these values between rules:

| `%union` member | Used by |
|---|---|
| `sval`, `ival`, `fval` | token values from the lexer, control-flow labels and flags |
| `ty` (`Type`) | `type`, `prim_type` |
| `ex` (`ExprAttr`) | `expr`, `literal`, `postfix`, `call` |
| `lv` (`LValue`) | `lvalue` |
| `sym` (`Symbol *`) | symbol-table entries (functions, classes) |
| `args` (`ArgList *`) | `args`, `args_opt` |
| `params` (`ParamList *`) | `params`, `params_opt` and the two rules for broken parameter lists |
| `flabels` (`ForLabels`) | `for_cond`: the labels of a `slice` |

## 3. Tokens

The token names below are the ones declared in `parser.y`. The spelling column is what the programmer writes.

### 3.1 Data type keywords

| Token | Spelling | Description |
|---|---|---|
| `KW_INT` | `mozzarella` | Integer type |
| `KW_FLOAT` | `ranch` | Floating-point (real) type |
| `KW_BOOL` | `oven` | Boolean type |
| `KW_CHAR` | `olive` | Character type |
| `KW_STRING` | `dough` | String type |
| `KW_VOID` | `empty` | No value: function return type, or an empty parameter list |
| `KW_CONST` | `secretSauce` | Marks a declaration as a constant; an initializer is required |

### 3.2 Control flow keywords

| Token | Spelling | Description |
|---|---|---|
| `KW_IF` | `taste` | Starts an if statement |
| `KW_ELSE` | `otherwise` | Else branch of an if statement |
| `KW_WHILE` | `knead` | While loop |
| `KW_REPEAT` | `stir` | Starts a repeat-until loop |
| `KW_UNTIL` | `until` | Ends a repeat-until loop with its condition |
| `KW_FOR` | `slice` | For loop |
| `KW_SWITCH` | `menu` | Switch statement |
| `KW_CASE` | `dish` | Case label inside a switch |
| `KW_DEFAULT` | `houseSpecial` | Default label inside a switch |
| `KW_BREAK` | `enough` | Leaves the nearest loop or switch |
| `KW_CONTINUE` | `skip` | Jumps to the next iteration of the nearest loop |
| `KW_RETURN` | `voila` | Returns from a function, with or without a value |

### 3.3 Class and object keywords

| Token | Spelling | Description |
|---|---|---|
| `KW_CLASS` | `recipe` | Starts a class declaration |
| `KW_NEW` | `bake` | Creates a new object: `bake Point(1, 2)` |
| `KW_THIS` | `my` | Refers to the current object inside a method or constructor |

### 3.4 Identifiers and literals

| Token | Pattern | Example | Description |
|---|---|---|---|
| `IDENT` | `[A-Za-z_][A-Za-z0-9_]*` | `total`, `Point`, `_tmp1` | Names of variables, constants, functions, classes, attributes, methods. Case-sensitive. A class name used as a type is also an `IDENT` |
| `INT_LIT` | `[0-9]+` | `0`, `42` | Integer literal. Unsigned; a minus sign is the unary `-` operator. Values that do not fit in 64 bits are an error |
| `FLOAT_LIT` | `[0-9]+"."[0-9]+` | `3.14`, `0.5` | Real literal. Digits are required on both sides of the dot |
| `CHAR_LIT` | `'c'` | `'a'`, `'\n'` | One character between single quotes |
| `STRING_LIT` | `"..."` | `"Margherita"` | Text between double quotes, on one line |
| `BOOL_LIT` | `hot` / `cold` | `hot` | Boolean true / false |

Escape sequences allowed in character and string literals: `\n`, `\t`, `\r`, `\0`, `\\`, `\"`, `\'`.

### 3.5 Operators

| Token | Spelling | Description |
|---|---|---|
| `'+'` | `+` | Addition |
| `'-'` | `-` | Subtraction, and unary minus |
| `'*'` | `*` | Multiplication |
| `'/'` | `/` | Division |
| `'%'` | `%` | Remainder (modulo) |
| `'<'` | `<` | Less than |
| `'>'` | `>` | Greater than |
| `LE` | `<=` | Less than or equal |
| `GE` | `>=` | Greater than or equal |
| `EQ` | `==` | Equal |
| `NE` | `!=` | Not equal |
| `AND` | `&&` | Logical and |
| `OR` | `\|\|` | Logical or |
| `'!'` | `!` | Logical not |
| `'='` | `=` | Assignment |
| `'.'` | `.` | Member access: attribute or method of an object |

Operator precedence, from lowest to highest (all binary operators are left-associative):

| Level | Operators |
|---|---|
| 1 (lowest) | `\|\|` |
| 2 | `&&` |
| 3 | `==` `!=` |
| 4 | `<` `>` `<=` `>=` |
| 5 | `+` `-` |
| 6 | `*` `/` `%` |
| 7 | unary `-`, `!` |
| 8 (highest) | `( )`, function call, `.` member access, `bake` |

### 3.6 Punctuation

| Token | Spelling | Description |
|---|---|---|
| `'('` `')'` | `( )` | Grouping, conditions, parameter and argument lists |
| `'{'` `'}'` | `{ }` | Blocks, class bodies, switch bodies |
| `';'` | `;` | Ends a declaration or statement |
| `','` | `,` | Separates parameters and arguments |
| `':'` | `:` | Ends a `dish` or `houseSpecial` label |

### 3.7 Ignored input

| Element | Form | Description |
|---|---|---|
| Whitespace | space, tab, newline, `\r`, `\f`, `\v` | Separates tokens. Windows (CRLF) line endings are supported |
| Line comment | `// ...` | Until the end of the line |
| Block comment | `/* ... */` | May span lines; does not nest |

### 3.8 Lexical errors

Each error is printed as `Lexical error at line L, column C: message`. The lexer reports the error and continues, so every lexical error in the file is reported. A bad character (illegal or non-ASCII) is skipped. A bad literal (malformed or out-of-range number, unterminated or invalid string or character literal) is still returned as a literal token with value 0 or `""`. The parser then sees a complete expression, so one mistake gives one message and not an extra syntax error. Quadruples are not generated when there is any lexical error, so the placeholder value never reaches the output.

| Error | Example |
|---|---|
| Illegal character | `@`, `#`, `$`, a single `&` or `\|` |
| Non-ASCII character outside a string or comment | `x = 5 × 2;` |
| Unterminated string literal | `"hello` |
| Unterminated character literal | `'a` |
| Invalid character literal (empty or more than one character) | `''`, `'ab'` |
| Invalid escape sequence | `"\q"` |
| Unterminated block comment | `/* ...` until end of file |
| Malformed number | `12abc`, `3.5x` |
| Integer out of range | `99999999999999999999` |


## 4. Quadruples

### 4.1 Format and numbering (M2)

Each quadruple is printed on one line as `OP arg1, arg2, result`:

- the opcode is padded to 8 columns so the operands line up;
- an empty field in the middle is left blank: `ASSIGN   t2, , x`;
- empty fields at the end are dropped: `FUNC     main`, and an opcode with no fields stands alone: `RET`.

Temporaries are named `t1, t2, …` and labels `L1, L2, …`. They are numbered in the order they are created over the whole program and never reused.

Quadruples are not printed for a program with lexical or syntax errors (the first syntax error calls `quad_disable()`). A program with only semantic errors still gets its quadruples, so the code around a mistake can still be inspected.

### 4.2 Expressions and assignment (M2)

| Quadruple | Description |
|---|---|
| `ASSIGN a, , r` | r = a. Used for an initialized declaration and for an assignment to a name |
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

### 4.3 Operands (M2)

An operand is a temporary (`t3`), a variable or constant name (`x`), or a literal. A literal needs no quadruple of its own: it appears directly as an operand.

| Literal | Written in a quadruple as | Example |
|---|---|---|
| `mozzarella` (int) | decimal digits | `5` |
| `ranch` (float) | shortest exact form, always with a `.` | `2.5`, `3.0` |
| `olive` (char) | in single quotes, escapes kept | `'a'`, `'\n'` |
| `dough` (string) | in double quotes, escapes kept | `"say \"cheese\""` |
| `oven` (bool) | `true` / `false` | `hot` is written `true`, `cold` is written `false` |

The quadruples use `true`/`false` rather than `hot`/`cold`, just as they use `ADD` rather than `+`: they describe meaning, not spelling.

**Names.** A variable is written with its own name, unless that name would be mixed up with another one. Then its scope id is added, as in `x@2`; `@` cannot appear in a Pizza name, so the result is always unique. This happens when the variable hides one of an enclosing scope, when a function above has a variable of the same name, or when the name is a word of the quadruples themselves (`t1`, `L1`, `true`, `false`). The id is the `scope` column of the symbol table.

```
mozzarella x = 1;                  ASSIGN   1, , x
{ mozzarella x = 50;               ASSIGN   50, , x@2         another variable: the outer x
  x = x + 1; }                     ADD      x@2, 1, t1        keeps its value
                                   ASSIGN   t1, , x@2
mozzarella t1 = x + 2;             ADD      x, 2, t2
                                   ASSIGN   t2, , t1@1        not the temporary t1
```

### 4.4 Annotated example: expressions (M2)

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
x = x + 1;                         ADD      x, 1, t11         the value is computed first,
                                   ASSIGN   t11, , x          then stored
f = x;                             ASSIGN   x, , f            int to float: see 4.5
```

### 4.5 Conversions (M2)

The only automatic conversion is int to float, in an assignment, an initializer, an argument or a mixed arithmetic operation (`1 + 2.5` is a float). No conversion quadruple is emitted: `f = x;` gives `ASSIGN x, , f`.

### 4.6 Control flow (M3)

The translator works in one pass: a jump to code that has not been emitted yet uses a label created in advance, and the `LABEL` quadruple is emitted when that code is reached.

| Quadruple | Description |
|---|---|
| `LABEL , , L` | Marks position L |
| `JMP , , L` | Jumps to L |
| `JZ c, , L` | Jumps to L if c is false |
| `JNZ c, , L` | Jumps to L if c is true (used by `menu` dispatch) |

Layout of each construct (`c` is the condition's place, `enough` = break, `skip` = continue):

| Construct | Quadruples |
|---|---|
| `taste (c) S` | c · `JZ c, , Lend` · S · `LABEL Lend` |
| `taste (c) S1 otherwise S2` | c · `JZ c, , Lelse` · S1 · `JMP Lend` · `LABEL Lelse` · S2 · `LABEL Lend` |
| `knead (c) S` (while) | `LABEL Ltop` · c · `JZ c, , Lend` · S · `JMP Ltop` · `LABEL Lend`. `skip` → `JMP Ltop`, `enough` → `JMP Lend` |
| `stir S until (c);` (repeat) | `LABEL Ltop` · S · `LABEL Lcond` · c · `JZ c, , Ltop` · `LABEL Lend`. `skip` → `JMP Lcond`, `enough` → `JMP Lend` |
| `slice (init; c; step) S` (for) | init · `LABEL Lcond` · c · `JZ c, , Lend` · `JMP Lbody` · `LABEL Lstep` · step · `JMP Lcond` · `LABEL Lbody` · S · `JMP Lstep` · `LABEL Lend`. `skip` → `JMP Lstep`, `enough` → `JMP Lend` |
| `menu (x) { dish v: S ... houseSpecial: D }` | `JMP Ldispatch` · for each case `LABEL Lcase` · S · … · `LABEL Ldefault` · D · `JMP Lend` · `LABEL Ldispatch` · for each case `EQ x, v, t` · `JNZ t, , Lcase` · `JMP Ldefault` (or `Lend`) · `LABEL Lend`. `enough` → `JMP Lend`; a case without `enough` falls through to the next one |

The step of a `for` loop is read before its body, so in one pass it is emitted first and jumped around. The cases of a `menu` are read before the dispatch is known, so the dispatch is emitted after them. `enough` and `skip` use a stack of loop labels, so they always jump out of the innermost loop (or `menu`, for `enough`).

Example (`tests/quads/m3_if.pz` and `m3_loops.pz`):

```
taste (x > 0) { a = 2; }           GT       x, 0, t2
otherwise { a = 3; }               JZ       t2, , L2          false: go to else
                                   ASSIGN   2, , a
                                   JMP      , , L3            skip the else part
                                   LABEL    , , L2
                                   ASSIGN   3, , a
                                   LABEL    , , L3

slice (mozzarella i = 5;           ASSIGN   5, , i            init
       i > 0;                      LABEL    , , L5            condition
                                   GT       i, 0, t3
                                   JZ       t3, , L6          false: leave the loop
                                   JMP      , , L7            go to the body
       i = i - 1)                  LABEL    , , L8            step
                                   SUB      i, 1, t4
                                   ASSIGN   t4, , i
                                   JMP      , , L5            back to the condition
{ mozzarella a = i; }              LABEL    , , L7            body
                                   ASSIGN   i, , a
                                   JMP      , , L8            to the step
                                   LABEL    , , L6            end
```

Example (`tests/quads/m3_switch.pz`), with fall-through from `dish -2` into `houseSpecial`:

```
menu (x) {                         JMP      , , L1            to the dispatch
  dish 1: { a = 1; } enough;       LABEL    , , L3
                                   ASSIGN   1, , a
                                   JMP      , , L2            enough
  dish -2: { b = 2; }              LABEL    , , L4
                                   ASSIGN   2, , b            no enough: falls through
  houseSpecial: enough;            LABEL    , , L5
                                   JMP      , , L2
}                                  JMP      , , L2
                                   LABEL    , , L1            dispatch
                                   EQ       x, 1, t1
                                   JNZ      t1, , L3
                                   EQ       x, -2, t2
                                   JNZ      t2, , L4
                                   JMP      , , L5            no match: default
                                   LABEL    , , L2            end
```

### 4.7 Functions and calls (M4, M1)

| Quadruple | Description |
|---|---|
| `FUNC name` | Start of a function. Methods are named `Class.method`, constructors `Class.Class` |
| `ENDFUNC name` | End of the function |
| `RET v` / `RET` | Return v / return with no value (`voila;`) |
| `PARAM a` | Pushes one argument, left to right |
| `CALL f, n, t` | Calls f with the last n arguments; the result goes to t. For an `empty` function t is left out |

Parameters need no quadruple: they are entered in the function's scope (section 5). A method call pushes its object first, and that object is counted in n (section 6.4).

Example (`tests/quads/m1_calls.pz`): a recursive function and nested calls.

```
mozzarella fact(mozzarella n) {    FUNC     fact
    taste (n <= 1) { voila 1; }    LE       n, 1, t3
                                   JZ       t3, , L1
                                   RET      1
                                   LABEL    , , L1
    voila n * fact(n - 1);         SUB      n, 1, t4
                                   PARAM    t4
                                   CALL     fact, 1, t5       recursion works: fact is declared
                                   MUL      n, t5, t6         before its body
                                   RET      t6
}                                  ENDFUNC  fact
...
mozzarella r = add(add(1, 2),      PARAM    1                 inner calls first
                   add(3, fact(4)));
                                   PARAM    2
                                   CALL     add, 2, t11
                                   PARAM    4
                                   CALL     fact, 1, t12
                                   PARAM    3
                                   PARAM    t12
                                   CALL     add, 2, t13
                                   PARAM    t11
                                   PARAM    t13
                                   CALL     add, 2, t14
                                   ASSIGN   t14, , r
log("hi");                         PARAM    "hi"
                                   CALL     log, 1            empty function: no result
```

## 5. Symbol Table (M3)

### 5.1 Structure

The symbol table is a tree of **scopes**. Each scope has an id (printed in the table), a kind, an owner, a parent, and its list of symbols in declaration order.

| Scope kind | Opened by | Owner |
|---|---|---|
| `global` | the start of the program (scope 1) | `global` |
| `class` | `recipe Name {` | the class name |
| `function` | a function, method or constructor; holds its parameters **and** its body (the body's `{` does not open a second scope) | `name`, or `Class.method` |
| `block` | a plain `{ }` block, a block of `taste`/`knead`/`stir`/`menu`, and each `slice` header (so the loop variable belongs to the loop) | `-` |

Lookup goes from the innermost scope out to the global scope, so an inner declaration hides an outer one. Redeclaration is checked only in the current scope. A scope is closed at its `}` but kept in memory, so the full table can be printed at the end; closing a scope reports its unused variables.

| Symbol kind | What it is |
|---|---|
| `VAR` | variable |
| `CONST` | `secretSauce` constant |
| `PARAM` | parameter of a function, method or constructor |
| `FUNC` | function |
| `CLASS` | class (its members are in its own `class` scope) |
| `ATTR` | attribute of a class |
| `METHOD` | method of a class |
| `CTOR` | constructor of a class |
| `OBJECT` | variable whose type is a class |

### 5.2 Printed format

The table is printed after the semantic errors, one row per symbol, scope by scope:

| Column | Meaning |
|---|---|
| `name` | the identifier |
| `kind` | the symbol kind (above) |
| `type` | `mozzarella`, `ranch`, `oven`, `olive`, `dough`, `empty` or the class name; the return type for functions and methods |
| `scope`, `scopekind`, `owner` | the scope the symbol lives in |
| `line` | line of the declaration |
| `init` | `yes` once a value is stored (initializer, assignment, `bake`); parameters and attributes count as initialized |
| `used` | `yes` once a variable, constant, parameter or attribute is read, or a function is called |
| `signature` | parameter types, for functions, methods and constructors |

Example (a full program):

```
secretSauce mozzarella SIZE = 8;
recipe Pizza {
    ranch price;
    Pizza(ranch p) { my.price = p; }
    ranch half() { voila my.price / 2.0; }
}
mozzarella add(mozzarella a, mozzarella b) { voila a + b; }
Pizza margherita = bake Pizza(9.5);
mozzarella total = 0;
slice (mozzarella i = 0; i < SIZE; i = i + 1) {
    total = add(total, i);
}
{ oven spare = hot; }
```

```
==================== Semantic Errors and Warnings ====================
Warning at line 13: 'spare' declared but never used
==================== Symbol Table ====================
name           kind     type         scope scopekind owner          line  init  used  signature
SIZE           CONST    mozzarella   1     global    global         1     yes   yes   -
Pizza          CLASS    Pizza        1     global    global         2     no    no    -
add            FUNC     mozzarella   1     global    global         7     no    yes   (mozzarella, mozzarella)
margherita     OBJECT   Pizza        1     global    global         8     yes   no    -
total          VAR      mozzarella   1     global    global         9     yes   yes   -
price          ATTR     ranch        2     class     Pizza          3     yes   yes   -
Pizza          CTOR     empty        2     class     Pizza          4     no    no    (ranch)
half           METHOD   ranch        2     class     Pizza          5     no    no    ()
p              PARAM    ranch        3     function  Pizza.Pizza    4     yes   yes   -
a              PARAM    mozzarella   5     function  add            7     yes   yes   -
b              PARAM    mozzarella   5     function  add            7     yes   yes   -
i              VAR      mozzarella   6     block     -              10    yes   yes   -
spare          VAR      oven         8     block     -              13    yes   no    -
```

Scopes with no symbols (the body of `half`, the body of the `slice`) have an id but print no rows.

### 5.3 Unused variables

When a scope closes, every `VAR` and `CONST` in it that was never read gets one warning: `Warning at line L: 'name' declared but never used`. Storing a value is not a use: `{ oven spare = hot; }` above is reported. Parameters, functions, classes and members are not reported. Warnings do not change the exit status. The other warning, a function that may end without a `voila`, is row 41 of section 8.3.

## 6. Classes and Objects (M4)

### 6.1 Syntax

| Construct | Example |
|---|---|
| Class declaration | `recipe Point { ... }`: attributes, methods and constructors in any order |
| Attribute, with or without initializer, constant | `mozzarella x;`, `mozzarella y = 7;`, `secretSauce dough NAME = "p";` |
| Method | `mozzarella sum() { voila my.x + my.y; }` |
| Constructor (bonus) | `Point(mozzarella a, mozzarella b) { my.x = a; my.y = b; }`: same name as the class, no return type |
| Object declaration | `Point q;` (declared only), `Point p = bake Point(1, 2);` (created) |
| Read / write an attribute | `p.x`, `p.x = 5;`, `my.x = a;` |
| Method call | `p.add(s);`, `mozzarella s = p.sum() + 1;` |
| Chains | `l.from.y = 3;`, `l.start().sum()`, `bake Point(1, 2).sum()` |

### 6.2 Class-related tokens

| Token | Spelling | Role |
|---|---|---|
| `KW_CLASS` | `recipe` | Starts a class declaration |
| `IDENT` | `Point` | Class name; also a type, and the constructor name |
| `KW_NEW` | `bake` | Creates an object |
| `KW_THIS` | `my` | The current object, inside a method or constructor |
| `'.'` | `.` | Accesses an attribute or calls a method |

### 6.3 Rules

- A class is entered in the scope where it is declared; its members go in its own `class` scope. A class name, like every name, must be declared before it is used.
- Inside a class, attributes are reached only through `my` (`my.x`, not `x`), and methods are called through an object (`my.sum()`, not `sum()`).
- A class has at most one constructor. `bake C(args)` is checked against the constructor's parameters; a class with no constructor takes no arguments. Inside its own class, a constructor must be declared before an object of that class is created.
- An object may be stored only in a variable of the same class.

### 6.4 Quadruples for classes and objects

| Quadruple | Description |
|---|---|
| `CLASS C` / `ENDCLASS C` | Start and end of a class; its methods (`FUNC C.m`) appear in between |
| `SETF my, a, v` (inside `CLASS`) | Attribute initializer: every new object starts with a = v |
| `NEW C, , t` | Creates an object of class C in t |
| `GETF o, a, t` | t = o.a |
| `SETF o, a, v` | o.a = v |
| `PARAM o` · `PARAM args` · `CALL C.m, n, t` | Method call: the object is the first parameter, counted in n |
| `NEW C, , t` · `PARAM t` · `PARAM args` · `CALL C.C, n` | `bake C(args)` with a constructor; the result is t |

Example (`tests/quads/m4_dot.pz`):

```
recipe Point {                     CLASS    Point
    mozzarella x; mozzarella y;
    Point(mozzarella a,            FUNC     Point.Point
          mozzarella b)
    { my.x = a; my.y = b; }        SETF     my, x, a
                                   SETF     my, y, b
                                   ENDFUNC  Point.Point
    mozzarella sum()               FUNC     Point.sum
    { voila my.x + my.y; }         GETF     my, x, t1
                                   GETF     my, y, t2
                                   ADD      t1, t2, t3
                                   RET      t3
                                   ENDFUNC  Point.sum
    ...
}                                  ENDCLASS Point
...
Point p = bake Point(1, 2);        NEW      Point, , t7
                                   PARAM    t7                the new object is the constructor's my
                                   PARAM    1
                                   PARAM    2
                                   CALL     Point.Point, 3
                                   ASSIGN   t7, , p@1         p@1: a constructor has a parameter p
p.x = 5;                           SETF     p@1, x, 5
mozzarella s = p.sum();            PARAM    p@1               object first
                                   CALL     Point.sum, 1, t8
                                   ASSIGN   t8, , s
l.from.y = 3;                      GETF     l, from, t10      chain: read l.from, then write .y
                                   SETF     t10, y, 3
mozzarella c =                     PARAM    l
    l.start().sum() * 2;           CALL     Line.start, 1, t11
                                   PARAM    t11
                                   CALL     Point.sum, 1, t12
                                   MUL      t12, 2, t13
                                   ASSIGN   t13, , c
```

## 7. Syntax Error Handling

Owner: M1 (tasks T1.2, T1.3).

### 7.1 Reporting

Every error goes through one module, `diag`, which stores it and prints all records sorted by line, then column, then report order. One format for every kind:

```
Lexical error at line 2, column 18: illegal character '@'
Syntax error at line 4, column 7: unexpected identifier 'x', expecting '('
Semantic error at line 9, column 5: <message>
Warning at line 2: <message>
Warning at line 5, column 12: <message>
```

The column is left out when it is unknown. Syntax messages are written by `yyreport_syntax_error` (Bison `parse.error custom`) and show what the programmer wrote, not internal token names:

| Unexpected token | Shown as |
|---|---|
| keyword (`KW_IF`) | `'taste'` |
| operator (`EQ`) or punctuation | `'=='`, `';'` |
| identifier / literal | `identifier 'x'`, `integer literal 42`, `string literal "hi"` (long lexemes cut at 32 characters) |
| end of input | `end of file` |

The `expecting ...` list is added when it has at most five tokens. Lookahead correction (`parse.lac full`) makes the list exact: it never names a token that would fail one step later.

### 7.2 Recovery

The parser does not stop at the first error. `error` productions at statement, block and header boundaries let it resynchronize and continue, so one run reports every syntax error in the file. After each recovery `yyerrok` re-enables reporting at once.

| Where | Production | Skips to |
|---|---|---|
| A statement or declaration that lacks only its `;` | none: `yyparse()` at the end of `parser.y` gives the parser the `;` | nothing is skipped; the next statement is parsed normally |
| A function or class inside a block, or a class inside a class | `declList : misplaced_def` and similar | nothing is skipped; it is parsed and declared as usual. Message: `function 'f' cannot be declared inside a block` |
| `slice` header with a missing `;`, or a `,` in its place | none: `yyparse()` gives the parser the `;` | nothing is skipped, so the loop variable is declared |
| A declaration after a statement of its block, or directly in a `dish` | `statementList : statementList misplaced_decl` | nothing is skipped; the name is declared. Message: `declaration of 'x' must be at the beginning of a block, before any statement` |
| Top level, block, class body: broken declaration or statement | `decl : error ';'` | the next `;` |
| Top level: stray block or unmatched `}` | `top_item : error '}'` | the next `}` |
| Inside a block | `block_rest : error '}'` (`block` then closes the scope) | the block's `}` |
| Inside a class | `class_rest : members_opt error '}'` | the class's `}` |
| `taste`, `knead`, `slice`, `menu` headers | `KW_IF '(' error ')'` and the same for the others | the header's `)`; the body is still parsed |
| The same headers when the `(` is never closed: `knead (x > 3 {` | `KW_WHILE start_while '(' unclosed_open`, where `unclosed_open : error '{'`, and the same for the others | the body's `{`; the body is still parsed |
| `menu` body (bad `dish` label or case statement) | `switch_stmt : switch_open error '}'` | the switch's `}` |
| Function, method and constructor parameter lists | `type IDENT '(' error ')'` and `type IDENT '(' error '{'`, both also after `params` | the list's `)`, or the body's `{` if it is never closed; the body is still parsed with the parameters read so far |

Rules that keep the output useful:

- **One syntax error per line.** A second error on a line that already has one is not reported; it is almost always a consequence of the first.
- **No quadruples after a syntax error.** The first syntax error calls `quad_disable()`; the report says why the section is empty. Semantic checks and the symbol table still run.
- **0 grammar conflicts.** Recovery points are placed only where the error token cannot be read two ways; the build enforces this.
- An error at end of file (for example a block never closed) is reported once, at the position where the file ends, and parsing stops.

Example (`tests/syntax/m1_three_errors.pz`): three broken lines give exactly three syntax errors.

```
mozzarella b = ;          -> Syntax error at line 3, column 16: unexpected ';'
a = a + * 2;              -> Syntax error at line 4, column 9: unexpected '*'
    b = a +;  (in a block) -> Syntax error at line 7, column 12: unexpected ';'
```

## 8. Semantic Errors

Every message is printed as `Semantic error at line L, column C: message` (warnings: `Warning at line L: message`, with the column when it is known). Each check has a test in `tests/semantic/`: the file starts with correct lines (no message expected), followed by wrong lines that give exactly one message each.

**Required checks of the course document, and where each one is covered:**

| Course requirement | Rows below |
|---|---|
| Variable declaration conflicts (redeclaration) | 1 |
| Improper usage of variable types | 2, 4, 7, 12–14, 21–23 |
| Variables used before initialization and unused variables | 8, 9 |
| Duplicate class declarations in the same scope | 26 |
| Undeclared classes or objects | 3, 5, 27 |
| Undeclared attributes or methods | 28, 29 |
| Type of a value assigned to an attribute | 31 |
| Number and types of method arguments | 32 |

### 8.1 Declarations, expressions and assignment (M2)

| # | Check | Message | Example | Test file |
|---|---|---|---|---|
| 1 | Name declared twice in one scope | `'count' is already declared in this scope (line 4)` | `mozzarella count; ranch count = 2.5;` | `m2_redeclare.pz` |
| 2 | Initializer of the wrong type | `cannot initialize 'ready' of type oven with a value of type mozzarella` | `oven ready = 5;` | `m2_init_type.pz` |
| 3 | Undeclared class used as a type | `'Banana' is not a declared class` | `Banana b;` | `m2_unknown_class.pz` |
| 4 | Operator applied to the wrong types | `improper use of '+': operands are dough and mozzarella`; `improper use of '!': operand is mozzarella` | `"pizza" + 1`, `!5` | `m2_operand_types.pz` |
| 5 | Undeclared name | `'missing' is not declared` | `missing = 1;` | `m2_assign_undeclared.pz` |
| 6 | Assignment to a constant (extra) | `cannot assign to constant 'SIZE' (declared with secretSauce at line 4)` | `SIZE = 31;` | `m2_assign_const.pz` |
| 7 | Assigned value of the wrong type | `cannot assign a value of type ranch to 'n' of type mozzarella` | `n = 2.5;` | `m2_assign_type.pz` |
| 8 | Variable read before it has a value | `'x' is used before it is given a value (declared at line 25)` | `mozzarella x; x = x + 1;` | `m2_use_before_init.pz` |
| 40 | Division or modulo by a literal zero (extra) | `division by zero`; `modulo by zero` | `x / 0`, `x / 0.0`, `x % 0`, `x / -0` | `m2_div_by_zero.pz` |

### 8.2 Scopes and control flow (M3)

| # | Check | Message | Example | Test file |
|---|---|---|---|---|
| 9 | Unused variable (warning) | `'unused' declared but never used` | `{ mozzarella unused = 1; }` | `m3_scopes.pz` |
| 10 | Name used outside its scope | `'i' is not declared` | the loop variable of a `slice`, read after the loop | `m3_scopes.pz` |
| 11 | Redeclaration in a block (shadowing an outer name is allowed) | `'a' is already declared in this scope (line 5)` | `{ mozzarella a = 1; mozzarella a = 2; }` | `m3_scopes.pz` |
| 12 | Condition that is not a bool | `condition of 'taste' must be oven, not mozzarella` (also `knead`, `until`, `slice`) | `taste (x) { }` | `m3_checks.pz` |
| 13 | `enough` / `skip` outside a loop (extra) | `'enough' used outside of a loop or switch`; `'skip' used outside of a loop` | `enough;` at top level; `skip` in a `menu` | `m3_checks.pz` |
| 14 | Case label of the wrong type (extra) | `case 'a' is olive but the menu tests mozzarella` | `menu (x) { dish 'a': ... }` | `m3_checks.pz` |
| 15 | Duplicate case label (extra) | `duplicate case 1` | `dish 1: ... dish 1: ...` | `m3_checks.pz` |

### 8.3 Functions and calls (M4, M1)

| # | Check | Message | Example | Test file |
|---|---|---|---|---|
| 16 | Function or parameter declared twice | `'one' is already declared in this scope (line 1)` | two functions `one`; `twice(mozzarella a, dough a)` | `m4_functions.pz` |
| 17 | Return value of the wrong type (extra) | `'wrongType' must return mozzarella, not dough` | `mozzarella wrongType() { voila "hi"; }` | `m4_functions.pz` |
| 18 | Missing return value (extra) | `'forgotten' must return a value of type mozzarella` | `mozzarella forgotten(mozzarella a) { }` | `m4_functions.pz` |
| 41 | Function that returns on some paths only (extra, a warning) | `'g' may end without a 'voila'`; found by following the jumps of its quadruples (`quad_end_reachable`), not reported after a syntax error | `mozzarella g(mozzarella a) { taste (a > 1) { voila 1; } }` | `m4_missing_voila.pz` |
| 19 | Value returned from an `empty` function or a constructor (extra) | `'noValue' cannot return a value` | `empty noValue() { voila 5; }` | `m4_functions.pz` |
| 20 | `voila` outside a function (extra) | `return outside a function` | `voila 3;` at top level | `m4_functions.pz` |
| 21 | Undeclared function | `function 'nope' is not declared` | `nope(1)` | `m1_calls.pz` |
| 22 | Wrong number or types of arguments | `function 'add' expects 2 arguments, but 1 was given`; `argument 1 of function 'add': expected mozzarella, got oven` | `add(1)`, `add(hot, 2)` | `m1_calls.pz` |
| 23 | Calling something that is not a function | `'v' is not a function or method` | `v(2)` where `v` is a variable | `m1_calls.pz` |
| 24 | Result of an `empty` call used as a value (extra) | `the call returns no value ('empty') but is used as a value` | `mozzarella r = log("x");` | `m1_calls.pz` |
| 25 | Method called without an object | `method 'getX' must be called through an object, as my.getX(...)` | `getX()` inside the class | `m1_calls.pz` |

### 8.4 Classes and objects (M4)

| # | Check | Message | Example | Test file |
|---|---|---|---|---|
| 26 | Duplicate class, or class with the name of a function | `'Point' is already declared in this scope (line 1)` | two `recipe Point` | `m4_classes.pz` |
| 27 | Undeclared class or object | `'Kiwi' is not a declared class`; `'q' is not declared` | `bake Kiwi()`, `q.x` | `m4_objects.pz`, `m4_dot.pz` |
| 28 | Undeclared attribute | `class 'Point' has no attribute 'z'` | `p.z = 1;` | `m4_dot.pz` |
| 29 | Undeclared method | `class 'Point' has no method 'nope'` | `p.nope();` | `m4_dot.pz` |
| 30 | Attribute used as a method or method as an attribute | `'x' is an attribute of class 'Point', not a method`; `'sum' is a method of class 'Point', not an attribute` | `p.x();`, `p.sum` | `m4_dot.pz` |
| 31 | Value of the wrong type assigned to an attribute | `cannot assign a value of type dough to attribute 'x' of type mozzarella` | `p.x = "hi";` | `m4_dot.pz` |
| 32 | Number and types of method arguments | `method 'sum' expects 1 argument, but 0 were given`; `argument 1 of method 'sum': expected mozzarella, got oven` | `p.sum();`, `p.sum(hot);` | `m4_dot.pz` |
| 33 | Assignment to a constant attribute (extra) | `cannot assign to constant attribute 'MAX'` | `p.MAX = 3;` | `m4_dot.pz` |
| 34 | `.` on a value that is not an object | `cannot access 'x': a value of type mozzarella is not an object` | `n.x` | `m4_dot.pz` |
| 35 | `my` outside a class; attribute without `my` | `'my' used outside a class`; `'x' is an attribute, use 'my.x'` | `my.x` at top level; `voila x;` in a method | `m4_dot.pz` |
| 36 | Class name used as a value | `'Point' is not a variable` | `mozzarella e9 = Point;` | `m4_dot.pz` |
| 37 | Constructor arguments (bonus) | `constructor 'Point' expects 2 arguments, but 1 was given`; `no constructor is declared for class 'Plain', so it takes no arguments` | `bake Point(1)`, `bake Plain(1)` | `m4_objects.pz` |
| 38 | Constructor name and count (bonus) | `constructor 'Dot' must have the same name as its class 'Point'`; `class 'Point' already has a constructor (line 7)` | `Dot() { }` inside `Point` | `m4_classes.pz` |
| 39 | Object created before its class's constructor is declared (bonus) | `constructor 'Early' must be declared before the object created at line 20` | `bake Early()` in a method above `Early() { }` | `m4_objects.pz` |

### 8.5 Type rules (M2)

Messages name types as the program does: `mozzarella` is int, `ranch` float, `oven` bool, `olive` char and `dough` string.

| Operators | Operand types allowed | Result type |
|---|---|---|
| `+` `-` `*` `/` | int or float, in any mix | float if either operand is float, else int |
| `%` | int and int | int |
| `<` `>` `<=` `>=` | two numbers (int/float in any mix), or two chars | bool |
| `==` `!=` | two numbers, or two values of the same type | bool |
| `&&` `\|\|` | bool and bool | bool |
| `!` | bool | bool |
| unary `-` | int or float | the operand's type |

There is no arithmetic on `char`, `bool` or `string` (`+` does not join strings). **Storing a value** (initializer, assignment, argument, return value): the value's type must equal the target's type, with one exception: an int may be stored in a float. A float is never stored in an int automatically, and an object may only be stored in a variable of the same class.

### 8.6 One mistake, one message (M2, all)

A value whose error was already reported gets the type `T_ERROR`, and every check accepts `T_ERROR` silently. So a mistake is reported once, where it happens, and not again by each operator, declaration, assignment or call around it.

```
mozzarella a = ("x" + 1) * 2 + 3 - -4;   -> only: improper use of '+': operands are dough and mozzarella
SIZE = "big";                            -> only: cannot assign to constant 'SIZE' ...
Calzone c = pizza;                       -> only: 'Calzone' is not a declared class
mozzarella r8 = add(ghost, 1);           -> only: 'ghost' is not declared
```

A comparison or logical operator always gives `bool`, even after an error, because its type does not depend on its operands; the expression around it is still checked normally.

### 8.7 Design decisions of a one-pass compiler (M2)

1. **"Used before initialization" follows program text order, not run order.** A variable counts as having a value once an initializer or an assignment to it appears *above* the read, whichever branch or loop that assignment is in. Each variable is reported once, at its first uninitialized read. Constants and parameters always have a value.
2. **Objects are not checked for use before initialization**; only plain variables are.
3. **Variables with the same name stay apart in the quadruples**, through the scope id described in section 4.3. A name may therefore be declared again in any inner scope, also the variable of a `slice` in its own body, without changing the outer one.
4. **Assignment is a statement, not an expression.** `a = b = c;` is a syntax error.
5. **Relational chains are type errors.** `a < b < c` parses as `(a < b) < c` and is rejected because a bool is compared with a number.
6. **Declare before use** for variables, functions and classes. A function's symbol is entered before its body, so recursion works; calling a function declared further down is reported as undeclared.
7. **A missing `voila` is a warning, not an error, when the function has one on some path.** Values are not computed at compile time, so `taste (a > 1) { ... } otherwise taste (a <= 1) { ... }` gets the warning although it covers every case.
8. **Both sides of `&&` and `||` are always evaluated.** They are ordinary operators (`AND`, `OR`), so `cold && f()` still calls `f`.
9. **Arguments are passed by name.** `PARAM x` reads `x` when it runs, so a call later in the same argument list that changes `x` affects it: in `add(x, bump())` the first argument is the value of `x` after `bump()`.

## 9. Testing

Owner: M1 (task T1.5). `make test` builds the compiler, runs the unit tests, then `tests/run_tests.sh`, which prints a line per suite and a total.

| Suite | What is checked |
|---|---|
| `tests/unit/` | `test_diag`, `test_symtab`, `test_types`, `test_quad`, `test_calls`: one per module, compiled without Bison |
| `tests/lexer/` | `--tokens` output equals the `.tokens` file; exit 1 for `err_*` files |
| `tests/valid/` | compiles with no errors (exit 0) |
| `tests/invalid/` | rejected (exit 1) |
| `tests/syntax/` | the lexical and syntax error lines equal the `.expected` file exactly |
| `tests/semantic/` | the semantic error and warning lines equal the `.expected` file exactly |
| `tests/quads/` | the quadruples written with `-o` equal the `.quads` file exactly |
| cli | bad options and missing or unwritable files exit 2; `-o` with the source file exits 2 and leaves it unchanged; `--help` exits 0 |

Golden files are regenerated only with `bash tests/run_tests.sh ./pizza --update`, and the resulting diff is reviewed before it is committed.

Each member wrote the tests for their own part: `m1_*` (calls, recovery, stress), `m2_*` (declarations, expressions, assignment), `m3_*` (scopes, control flow), `m4_*` (functions, classes, objects).

**Current result** (clean build, Bison 3.8.2, Flex 2.6.4, GCC; 0 grammar conflicts):

| Suite | Passed |
|---|---|
| unit: `test_diag` / `test_symtab` / `test_types` / `test_quad` / `test_calls` | 12 / 44 / 31 / 18 / 36 |
| lexer | 48 |
| valid | 28 |
| invalid | 38 |
| syntax | 20 |
| semantic | 20 |
| quads | 16 |
| cli | 16 |
| **Total (suites)** | **186 passed, 0 failed** |

**Robustness.** The compiler was also built with AddressSanitizer and UndefinedBehaviorSanitizer and tested outside the regular suite:

- **Extreme inputs:** empty files, CRLF line endings, NUL bytes, non-ASCII text, 1000 nested loops, 5000 nested parentheses, 5000 parameters, a menu with 5000 dishes, and 40,000 errors in one file.
- **Broken programs:** 15,363 random mutations of the test programs (tokens deleted, inserted, swapped and repeated, files cut and joined) in the last run. No run crashed, hung or produced a sanitizer report.
- **Correct quadruples:** random valid programs (integer arithmetic, functions, loops, menus, and names reused in many scopes) were compiled, their quadruples executed by a small interpreter, and the results compared with the expected values. All 4,232 programs of the last run gave the right result. Classes are covered by the regular suites only.

Nested loops and menu cases have no fixed limit. Nesting is limited only by Bison's parser stack, at about 10,000 levels; beyond that the error is `memory exhausted`, with its position. The `m1_stress_*` and `m3_stress_*` files in `tests/valid/` keep the deep cases in the regular suite.

## 10. Changes Since Phase I

- The parser no longer stops at the first syntax error (section 7.2).
- Syntax messages use pizza spellings (section 7.1); Phase I printed Bison's token names, e.g. `unexpected KW_IF`.
- `main.c` prints the four-section report instead of `Parsing succeeded.` / `Parsing failed.`
- The Phase I document's test count (93) was stale; the Phase I suite had 113 tests when Phase II started.
- Action rules now build the symbol table (section 5), run the semantic checks (section 8) and emit quadruples (section 4) while parsing. Small marker rules (for example `block_open : '{'`, which opens a scope) were added for one-pass translation; they accept exactly the same programs, and the grammar still has 0 conflicts.
- A bad literal (malformed or out-of-range number, unterminated or invalid string or character literal) is still passed to the parser as a literal, so it gives one lexical error and no extra syntax error (section 3.8).
- A web interface shows every stage of the compiler (section 1.2).
