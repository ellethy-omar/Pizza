# Pizza Language: Phase II Document

CMP(N)403 Languages and Compilers. Phase II deliverable: symbol table, quadruples, syntax error handling and semantic analysis on top of the Phase I lexer and parser.

> **Status: skeleton (M1, T1.7).** Sections marked *Pending* are written by their owner (Phase2-Work-Division.md §4.2) and merged here by M1. Everything else describes code that is already merged.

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
(none)
==================== Symbol Table ====================
name           kind     type         scope scopekind owner          line  init  used  signature
==================== Summary ====================
0 lexical, 3 syntax, 0 semantic error(s); 0 warning(s)
```

Exit status: **0** no errors (warnings allowed), **1** any lexical, syntax or semantic error, **2** usage or I/O error (bad option, missing file, unwritable `-o` file).

## 2. Tools and Technologies Used

| Tool | Version tested | Purpose |
|---|---|---|
| Flex | 2.6.4 | Generates the lexical analyzer (`lex.yy.c`) from `lexer.l` |
| GNU Bison | 3.8.2 (3.6 or newer required) | Generates the LALR(1) parser from `parser.y`; uses `parse.error custom` and `parse.lac full` |
| GCC | C99 or later | Compiles the generated code and the modules |
| GNU Make | any | `make`, `make test`, `make unit`, `make clean` |
| Bash | any | Runs `tests/run_tests.sh` |
| Git / GitHub | any | Version control and team collaboration |

On Windows, build inside WSL or with WinFlexBison: `make FLEX=win_flex BISON=win_bison`. The build fails on any grammar conflict (`-Werror=conflicts-sr -Werror=conflicts-rr`).

### 2.1 Source modules

| File | Owner | Role |
|---|---|---|
| `lexer.l` | M1 | Tokens, line/column tracking, lexical errors (reported through `diag`) |
| `parser.y` | M2 (sections 0, A, B), M3 (C), M4 (D); M1 error recovery | Grammar, action rules, syntax error reporting |
| `diag.h/.c` | M1 | Records and prints every error and warning, sorted by position |
| `tokens.h/.c` | M1 | Token names: contract names (`KW_IF`) and display names (`'taste'`) |
| `symtab.h/.c` | M3 | Symbol table and scopes |
| `types.h/.c` | M2 | `Type`, type compatibility (`type_assignable`), expression values (`ExprAttr`), argument lists (`ArgList`) |
| `quad.h/.c` | M2 | Records, numbers (`t1`, `L1`) and prints quadruples |
| `calls.h/.c` | M1 | Shared call helpers: argument count and type check (`check_call_args`), `PARAM`/`CALL` quads (`emit_call`); used for functions, methods and constructors |
| `main.c` | M1 | Driver: options, report, exit status |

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

*Pending: M2 (expressions, assignment, conversions), M3 (control flow), M4 (functions, classes), M1 (plain function calls, T1.9).* Each owner sends a table in the course format (Quadruple, Description) with one annotated example per construct. Planned format: `OP arg1, arg2, result`, one per line, empty fields left blank (Phase2-Work-Division.md §6.3).

## 5. Symbol Table

*Pending: M3 (T3.9).* Format of a row, scope kinds, and a printed example after a full program.

## 6. Classes and Objects

*Pending: M4 (T4.7).* Class and object syntax (declarations, attributes, methods, constructors, `bake`, member access, `my`), the class-related tokens, and the quadruples generated for class and object operations. Phase I document §6 is the starting point.

## 7. Syntax Error Handling

Owner: M1 (tasks T1.2, T1.3).

### 7.1 Reporting

Every error goes through one module, `diag`, which stores it and prints all records sorted by line, then column, then report order. One format for every kind:

```
Lexical error at line 2, column 18: illegal character '@'
Syntax error at line 4, column 7: unexpected identifier 'x', expecting '('
Semantic error at line 9, column 5: <message>
Warning at line 2: <message>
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
| Top level, block, class body: broken declaration or statement | `decl : error ';'` | the next `;` |
| Top level: stray block or unmatched `}` | `top_item : error '}'` | the next `}` |
| Inside a block | `block : block_open error '}'` (closes the block's scope) | the block's `}` |
| Inside a class | `class_def : KW_CLASS IDENT '{' members_opt error '}'` | the class's `}` |
| `taste`, `knead`, `slice`, `menu` headers | `KW_IF '(' error ')'` and the same for the others | the header's `)`; the body is still parsed |
| `menu` body (bad `dish` label or case statement) | `KW_SWITCH '(' expr ')' '{' error '}'` | the switch's `}` |
| Function, method and constructor parameter lists | `type IDENT '(' error ')' block` and similar | the list's `)`; the body is still parsed |

Rules that keep the output useful:

- **One syntax error per line.** A second error on a line that already has one is not reported; it is almost always a consequence of the first.
- **No quadruples after a syntax error.** The first syntax error calls `quad_disable()`; the report says why the section is empty. Semantic checks and the symbol table still run.
- **0 grammar conflicts.** Recovery points are placed only where the error token cannot be read two ways; the build enforces this.
- An error at end of file (for example a block never closed) is reported once and parsing stops.

Example (`tests/syntax/m1_three_errors.pz`): three broken lines give exactly three errors.

```
mozzarella b = ;          -> Syntax error at line 3, column 16: unexpected ';'
a = a + * 2;              -> Syntax error at line 4, column 9: unexpected '*'
    b = a +;  (in a block) -> Syntax error at line 7, column 12: unexpected ';'
```

## 8. Semantic Errors

*Pending: catalogue assembled from M2, M3 and M4.* One row per check: message, example, test file. Required checks (course document): redeclaration; improper use of a type; use before initialization and unused variables; duplicate class in a scope; undeclared class or object; undeclared attribute or method; type of a value assigned to an attribute; number and types of method arguments. Every bonus check also gets a row.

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
| cli | bad options and missing or unwritable files exit 2; `--help` exits 0 |

Golden files are regenerated only with `bash tests/run_tests.sh ./pizza --update`, and the resulting diff is reviewed before it is committed.

Current result: *to be filled at release (T1.8).*

## 10. Changes Since Phase I

- The parser no longer stops at the first syntax error (section 7.2).
- Syntax messages use pizza spellings (section 7.1); Phase I printed Bison's token names, e.g. `unexpected KW_IF`.
- `main.c` prints the four-section report instead of `Parsing succeeded.` / `Parsing failed.`
- The Phase I document's test count (93) was stale; the Phase I suite had 113 tests when Phase II started.
