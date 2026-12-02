# Pizza Language: Phase I Document

CMP(N)403 Languages and Compilers. Phase I deliverable: the lexer (`lexer.l`) and the parser (`parser.y`).

## 1. Project Overview

Pizza is a small, statically typed, C-like programming language. Its keywords are named after pizza-making terms (for example `mozzarella` is `int`, `taste` is `if`, `recipe` is `class`). Its structure follows C and Java.

Phase I delivers:

- **Lexical analyzer (`lexer.l`, Flex).** Turns source text into tokens. It tracks line and column for every token and reports lexical errors (illegal characters, unterminated strings, characters and comments, malformed numbers, bad escape sequences).
- **Parser (`parser.y`, Bison).** Checks that the token stream follows the Pizza grammar. It accepts valid programs and reports the first syntax error with its line and column.
- **Driver (`main.c`).** Reads a source file, runs the parser and prints the result.

The language supports every construct the project requires:

| Required construct | Pizza support |
|---|---|
| Variable and constant declarations | `mozzarella x;`, `mozzarella x = 5;`, `secretSauce ranch PI = 3.14;` |
| Mathematical and logical expressions | `+ - * / %`, unary `-`, `< > <= >= == !=`, `&& \|\| !` |
| Assignment statements | `x = expr;`, `obj.attr = expr;` |
| If-then-else | `taste (c) { } otherwise { }`, and `otherwise taste` chains |
| While loop | `knead (c) { }` |
| Repeat-until loop | `stir { } until (c);` |
| For loop | `slice (mozzarella i = 0; i < n; i = i + 1) { }` |
| Switch statement | `menu (x) { dish 1: ... houseSpecial: ... }` |
| Block structure | `{ declarations first, then statements }`, nested to any depth |
| Functions | `mozzarella add(mozzarella a, mozzarella b) { voila a + b; }` |
| Classes and objects | `recipe`, attributes, methods, constructors (bonus), `bake`, `.` access, `my` |

Symbol table, quadruples, error recovery and semantic analysis belong to Phase II.

## 2. Tools and Technologies Used

| Tool | Version tested | Purpose |
|---|---|---|
| Flex | 2.6.4 | Generates the lexical analyzer (`lex.yy.c`) from `lexer.l` |
| GNU Bison (Yacc) | 3.8.2 | Generates the LALR(1) parser (`parser.tab.c`, `parser.tab.h`) from `parser.y` |
| GCC | (C99 or later) | Compiles the generated C code and `main.c` |
| GNU Make | any | Builds the project (`make`, `make test`, `make clean`) |
| Bash | any | Runs the test script `tests/run_tests.sh` |
| Git / GitHub | any | Version control and team collaboration |

On Windows, the project is built inside WSL (Ubuntu), or with WinFlexBison: `make FLEX=win_flex BISON=win_bison`.

### Building and running

```sh
make                         # builds ./pizza
./pizza program.pz           # parse a file: prints "Parsing succeeded." or the error
./pizza --tokens program.pz  # print the token stream only (lexer test mode)
make test                    # run all tests in tests/
```

The exit code is 0 for a valid program and 1 if there is any lexical or syntax error.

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

Each error is printed as `Lexical error at line L, column C: message`. The lexer skips the bad input and continues, so `--tokens` mode reports every lexical error in the file. In normal mode the parser stops at the first error.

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

## 4. Grammar Summary

A program is a sequence of declarations, statements, functions and classes, in any order.

```
program    : { declaration | statement | function | class }

declaration: type IDENT ;
           | type IDENT = expr ;
           | secretSauce type IDENT = expr ;          -- constant
type       : mozzarella | ranch | oven | olive | dough | ClassName

statement  : lvalue = expr ;                          -- assignment
           | call ;
           | taste ( expr ) block [ otherwise block | otherwise taste ... ]
           | knead ( expr ) block
           | stir block until ( expr ) ;
           | slice ( declaration-or-assignment ; expr ; assignment ) block
           | menu ( expr ) { dish c: ... ... [ houseSpecial: ... ] }
           | block
           | enough ; | skip ; | voila ; | voila expr ;

block      : { declarations... statements... }        -- declarations first
```

Rules worth knowing:

- **Braces are required** around every `taste`, `otherwise`, loop and function body. This removes the dangling-else ambiguity.
- **Blocks nest.** Each block is a new scope, and variables may be declared only at the beginning of a block.
- **Switch:** a `dish` label is a literal constant (integer, negative integer, character, string or boolean). There must be at least one `dish`; `houseSpecial` is optional and must come last. A case body may be empty (fall-through).
- **For loop:** the first part is a declaration or an assignment, the second a condition, the third an assignment.

The grammar has **0 shift/reduce and 0 reduce/reduce conflicts** in Bison.

Example:

```
secretSauce ranch TAX = 0.14;
mozzarella total = 0;

slice (mozzarella i = 1; i <= 10; i = i + 1) {
    taste (i % 2 == 0) {
        total = total + i;
    } otherwise taste (i == 7) {
        enough;
    }
}

stir {
    total = total - 1;
} until (total < 0 || !hot);

menu (total) {
    dish 1:
        total = 10;
        enough;
    dish -1:
    houseSpecial:
        total = 0;
}
```

## 5. Functions

```
returnType name(type param1, type param2) { body }
empty      name() { body }          -- no return value
empty      name(empty) { body }     -- explicit empty parameter list
```

- The return type is a primitive type, a class name, or `empty`.
- Functions are called as `name(arg1, arg2)`, either as a statement or inside an expression.
- `voila expr;` returns a value; `voila;` returns from an `empty` function.

```
ranch applyDiscount(ranch amount, mozzarella percent) {
    voila amount - amount * percent / 100;
}
ranch bill = applyDiscount(100.0, 5);
```

## 6. Classes and Objects

### 6.1 Class declaration

A class is declared with `recipe` followed by the class name and a body in braces. The body contains attributes, methods and constructors in any order. A class body may not contain statements or nested classes.

```
recipe Point {
    ...
}
```

### 6.2 Attributes (data members)

Attributes are declared like variables, inside the class body. They may have an initializer, and may be constants or objects of another class.

```
recipe Pizza {
    dough name;
    mozzarella slices = 8;
    ranch price;
    secretSauce mozzarella MAX = 12;
}
```

### 6.3 Methods (member functions)

Methods are written like functions, inside the class body. Inside a method, `my` refers to the current object.

```
recipe Pizza {
    ranch price;
    mozzarella slices;
    ranch pricePerSlice() { voila my.price / my.slices; }
    oven  isCheap()       { voila my.pricePerSlice() < 1.5; }
}
```

### 6.4 Constructors (bonus)

A constructor has the same name as its class and no return type. It runs when the object is created.

```
recipe Point {
    mozzarella x;
    mozzarella y;
    Point(mozzarella a, mozzarella b) { my.x = a; my.y = b; }
}
```

### 6.5 Object declaration and instantiation

The class name is used as a type. `bake ClassName(args)` creates a new object. An object can also be declared without creating it, and assigned later.

```
Point p = bake Point(1, 2);   -- declare and instantiate
Point q;                       -- declare only
q = bake Point(3, 4);          -- instantiate later
```

### 6.6 Member access with the dot operator

| Use | Example |
|---|---|
| Read an attribute | `mozzarella a = p.x;` |
| Modify an attribute | `p.x = 5;` |
| Call a method as a statement | `p.reset();` |
| Call a method in an expression | `mozzarella s = p.sum() + 1;` |
| Chained access | `order.pizza.price`, `order.pizza.isCheap()` |
| Access through `my` | `my.x = a;`, `my.pizza.price` |
| Access on a new object | `bake Point(1, 2).sum()` |

### 6.7 Class-related tokens

| Token | Spelling | Role |
|---|---|---|
| `KW_CLASS` | `recipe` | Starts a class declaration |
| `IDENT` | `Point` | Class name; also used as a type in declarations, parameters and return types; also the constructor name |
| `KW_NEW` | `bake` | Instantiates an object |
| `KW_THIS` | `my` | The current object inside a method or constructor |
| `'.'` | `.` | Accesses an attribute or calls a method |
| `'{'` `'}'` | `{ }` | Encloses the class body |
| `'('` `')'` `','` | `( ) ,` | Constructor and method parameters and arguments |

### 6.8 Full example

```
recipe Pizza {
    dough name;
    mozzarella slices;
    ranch price;

    Pizza(dough n, mozzarella sl, ranch pr) {
        my.name = n;
        my.slices = sl;
        my.price = pr;
    }

    ranch pricePerSlice() { voila my.price / my.slices; }
    oven isCheap() { voila my.pricePerSlice() < 1.5; }
}

recipe Order {
    Pizza pizza;
    mozzarella count;

    Order(Pizza pz, mozzarella c) { my.pizza = pz; my.count = c; }
    ranch total() { voila my.pizza.price * my.count; }
}

Pizza margherita = bake Pizza("Margherita", 8, 10.0);
Order order = bake Order(margherita, 3);
ranch bill = order.total();

taste (order.pizza.isCheap()) {
    bill = bill - 1.0;
}
```

## 7. Syntax Errors (Phase I)

The parser stops at the first syntax error and prints its position and what was expected:

```
Parsing failed.
Syntax error at line 1, column 25: syntax error, unexpected ';', expecting '='
```

(for `secretSauce mozzarella x;`, a constant without an initializer).

Some mistakes are valid syntax but wrong in meaning, for example `enough;` outside a loop, `voila` outside a function, `my` outside a class, or assigning to a constant. The parser accepts these; the semantic analyzer will report them in Phase II.

## 8. Testing

`make test` runs every file in `tests/`:

- `tests/valid/*.pz` must parse successfully.
- `tests/invalid/*.pz` must be rejected with a syntax error.
- `tests/lexer/*.pz` are compared token by token with the expected `.tokens` file (`--tokens` mode).

Current result: **93 passed, 0 failed.**
