# Bond Grammar

This document specifies the Bond language: its lexical conventions, its grammar, and the order in
which operands are evaluated. The bytecode that the compiler generates is described in
[`instruction-set.md`](instruction-set.md).

## Contents

1. [Notation](#1-notation)
2. [Lexical conventions](#2-lexical-conventions)
3. [External definitions](#3-external-definitions)
4. [Declarations](#4-declarations)
5. [Statements](#5-statements)
6. [Expressions](#6-expressions)
7. [Evaluation order](#7-evaluation-order)

---

## 1. Notation

- A rule is written as the name of a nonterminal, followed by its alternatives, each introduced by
  `:` or `|`.
- `[x]` means `x` is optional, `x*` means zero or more of `x`, and `x+` means one or more of `x`.
- Quoted punctuation, such as `'{'` or `'::'`, is a literal token.
- UPPERCASE names are terminals: keywords (`STRUCT`, `CONST`, ...) and the token classes
  `IDENTIFIER`, `STRING`, `CONSTANT` and `CONST_UINT`.

## 2. Lexical conventions

Source files are encoded in UTF-8, optionally starting with a UTF-8 byte order mark, which is
ignored. A file starting with a UTF-16 or UTF-32 byte order mark is rejected. Invalid UTF-8 is an
error anywhere in a source file, including in comments and literals.

Keywords, identifiers, numbers and punctuation are ASCII. Non-ASCII characters may appear only in
string literals and comments.

The keywords, which cannot be used as identifiers, are:

```
alignof    bool       break      case       cast       char       const      continue
default    do         double     else       enum       false      float      for
if         include    int        long       namespace  native     null       return
short      sizeof     struct     switch     this       true       uchar      uint
ulong      ushort     using      void       while
```

The following words are reserved. They have no meaning in Bond, and using one outside of a comment or
a literal is an error:

```
assert         auto           catch          class          defer          delegate
delete         export         extern         function       goto           import
inline         interface      new            offsetof       operator       private
public         static         static_assert  template       throw          try
typedef        typeof         union          virtual        yield
```

A char literal holds a single byte, so it must be an ASCII character or an escape sequence that
produces a single byte. A string literal evaluates to UTF-8 bytes.

Escape sequences in char and string literals:

| Sequence | Produces |
|---|---|
| `\a` `\b` `\f` `\n` `\r` `\t` `\v` `\'` `\"` `\\` `\?` | The same byte as in C. |
| `\ooo` | 1 or more octal digits: an arbitrary byte, 0 to 377. |
| `\xhh` | 1 or more hex digits: an arbitrary byte, 0 to FF. |
| `\uXXXX` | Exactly 4 hex digits: the UTF-8 encoding of the code point. |
| `\UXXXXXXXX` | Exactly 8 hex digits: the UTF-8 encoding of the code point. |

A Unicode escape must not be a UTF-16 surrogate (D800 to DFFF) or exceed 10FFFF. In a char literal,
it must not exceed 7F. Octal and hex escapes may produce bytes that are not valid UTF-8.

## 3. External definitions

```
translation_unit
  : include_directive_or_external_declaration*

include_directive_or_external_declaration
  : include_directive
  | external_declaration

include_directive
  : INCLUDE STRING ';'

external_declaration
  : namespace_definition
  | native_block
  | enum_declaration
  | struct_declaration
  | function_definition
  | const_declarative_statement

namespace_definition
  : NAMESPACE IDENTIFIER '{' external_declaration* '}'

function_definition
  : function_prototype compound_statement

native_block
  : NATIVE '{' external_declaration* '}'
```

Inside a native block, including any namespaces nested in it, functions are declared with
`native_function_declaration` instead of `function_definition`, and structs with
`native_struct_declaration` instead of `struct_declaration`.

All of the files of a compilation share one global scope. They are the input files, i.e. those given
to the compiler, and the files that they include, directly or indirectly:

- Every declaration at file or namespace scope is visible in all of the files, whatever the order of
  the files and of the declarations in them. No declaration is private to a file. Declaring a name
  twice in the same scope is an error, even in different files, but a namespace can be defined in
  several places.
- An include directive adds a file to the compilation, unless the file is already part of it. It has no
  other effect, so input files can refer to each other's declarations without including each other.
- Code is generated only for the input files. The code of the other files must come from another CBO
  file that is loaded along with this one.

## 4. Declarations

```
native_function_declaration
  : function_prototype ';'

function_prototype
  : type_descriptor IDENTIFIER '(' [parameter_list] ')'

parameter_list
  : parameter
  | parameter_list ',' parameter

parameter
  : type_descriptor IDENTIFIER

enum_declaration
  : ENUM IDENTIFIER '{' enumerator_list [','] '}' ';'

enumerator_list
  : enumerator
  | enumerator_list ',' enumerator

enumerator
  : IDENTIFIER ['=' const_expression]

struct_declaration
  : STRUCT IDENTIFIER '{' struct_member_declaration* '}' ';'

struct_member_declaration
  : type_descriptor identifier_list ';'
  | function_prototype [CONST] compound_statement

native_struct_declaration
  : STRUCT IDENTIFIER [ '<' CONST_UINT [ ',' CONST_UINT ] '>' ] '{' native_struct_member_declaration* '}' ';'
  | STRUCT IDENTIFIER '<' CONST_UINT [ ',' CONST_UINT ] '>' ';'

native_struct_member_declaration
  : type_descriptor identifier_list ';'
  | function_prototype [CONST] ';'

type_descriptor
  : CONST type_specifier
  | type_specifier [CONST]
  | type_descriptor '*' [CONST]
  | type_descriptor '[' [const_expression] ']'

type_specifier
  : primitive_type_specifier
  | qualified_id

primitive_type_specifier
  : VOID
  | BOOL
  | CHAR
  | UCHAR
  | SHORT
  | USHORT
  | INT
  | UINT
  | LONG
  | ULONG
  | FLOAT
  | DOUBLE

named_initializer_list
  : named_initializer
  | named_initializer_list ',' named_initializer

named_initializer
  : IDENTIFIER ['=' initializer]

initializer_list
  : initializer
  | initializer_list ',' initializer

initializer
  : assignment_expression
  | '{' initializer_list [','] '}'

identifier_list
  : IDENTIFIER
  | identifier_list ',' IDENTIFIER

qualified_id
  : IDENTIFIER
  | IDENTIFIER '::' qualified_id
```

## 5. Statements

```
statement
  : compound_statement
  | if_statement
  | switch_statement
  | while_statement
  | do_statement
  | for_statement
  | jump_statement
  | using_statement
  | declarative_statement
  | expression_statement

compound_statement
  : '{' statement* '}'

if_statement
  : IF '(' expression ')' statement [ELSE statement]

switch_statement
  : SWITCH '(' expression ')' '{' switch_section* '}'

switch_section
  : switch_label+ statement+

switch_label
  : CASE const_expression ':'
  | DEFAULT ':'

while_statement
  : WHILE '(' expression ')' statement

do_statement
  : DO statement WHILE '(' expression ')' ';'

for_statement
  : FOR '(' for_init [expression] ';' [expression] ')' statement

for_init
  : declarative_statement
  | expression_statement

jump_statement
  : CONTINUE ';'
  | BREAK ';'
  | RETURN [expression] ';'

using_statement
  : USING NAMESPACE qualified_id ';'
  | USING qualified_id ';'
```

A using statement takes effect from the point where it appears to the end of the enclosing block.

```
declarative_statement
  : type_descriptor named_initializer_list ';'
```

In a function body, including a `for` statement's initializer, every `named_initializer` must have
an initializer. Empty braces, `{}`, zero-initialize an array or struct, including a native struct.

A statement that starts with a non-const user-defined type name followed only by `*` and array
suffixes, such as `A * b;` or `A[n] * b;`, can also be read as an expression. It is a declaration
only if its first `named_initializer` has an initializer, since `A * b = c` can't be an expression.
Otherwise it is an `expression_statement`. Parentheses, as in `(a * b);`, always make an expression.

```
const_declarative_statement
  : declarative_statement
```

This is a declaration at file or namespace scope. Global variables are not allowed, only constants,
which the semantic analyzer enforces rather than the grammar:

- The outermost part of the type must be `const`. A global pointer must itself be `const`, as in
  `const char *const NAME = "Bond";`, whether or not it points to `const` data.
- Every `named_initializer` must have an initializer. It doesn't have to be a constant expression. If
  its value is not known at compile time, a static initializer computes it when the application calls
  `CodeSegment::CallStaticInitializers`.

[The Bond Architecture](https://www.bondscripting.com/architecture.html#globals) explains the reasons
for this rule.

```
expression_statement
  : [expression] ';'
```

## 6. Expressions

```
primary_expression
  : qualified_id
  | CONSTANT
  | THIS
  | '(' expression ')'

postfix_expression
  : primary_expression
  | postfix_expression '[' expression ']'
  | postfix_expression '(' [argument_expression_list] ')'
  | postfix_expression '.' IDENTIFIER
  | postfix_expression '->' IDENTIFIER
  | postfix_expression '++'
  | postfix_expression '--'

argument_expression_list
  : assignment_expression
  | argument_expression_list ',' assignment_expression

unary_expression
  : postfix_expression
  | '++' unary_expression
  | '--' unary_expression
  | '&' cast_expression
  | '*' cast_expression
  | '+' cast_expression
  | '-' cast_expression
  | '~' cast_expression
  | '!' cast_expression
  | ALIGNOF unary_expression
  | ALIGNOF '<' type_descriptor '>'
  | SIZEOF unary_expression
  | SIZEOF '<' type_descriptor '>'

cast_expression
  : unary_expression
  | CAST '<' type_descriptor '>' '(' expression ')'

multiplicative_expression
  : cast_expression
  | multiplicative_expression '*' cast_expression
  | multiplicative_expression '/' cast_expression
  | multiplicative_expression '%' cast_expression

additive_expression
  : multiplicative_expression
  | additive_expression '+' multiplicative_expression
  | additive_expression '-' multiplicative_expression

shift_expression
  : additive_expression
  | shift_expression '<<' additive_expression
  | shift_expression '>>' additive_expression

relational_expression
  : shift_expression
  | relational_expression '<' shift_expression
  | relational_expression '>' shift_expression
  | relational_expression '<=' shift_expression
  | relational_expression '>=' shift_expression

equality_expression
  : relational_expression
  | equality_expression '==' relational_expression
  | equality_expression '!=' relational_expression

and_expression
  : equality_expression
  | and_expression '&' equality_expression

exclusive_or_expression
  : and_expression
  | exclusive_or_expression '^' and_expression

inclusive_or_expression
  : exclusive_or_expression
  | inclusive_or_expression '|' exclusive_or_expression

logical_and_expression
  : inclusive_or_expression
  | logical_and_expression '&&' inclusive_or_expression

logical_or_expression
  : logical_and_expression
  | logical_or_expression '||' logical_and_expression

conditional_expression
  : logical_or_expression
  | logical_or_expression '?' expression ':' conditional_expression

assignment_expression
  : conditional_expression
  | unary_expression '=' assignment_expression
  | unary_expression '<<=' assignment_expression
  | unary_expression '>>=' assignment_expression
  | unary_expression '+=' assignment_expression
  | unary_expression '-=' assignment_expression
  | unary_expression '*=' assignment_expression
  | unary_expression '/=' assignment_expression
  | unary_expression '%=' assignment_expression
  | unary_expression '&=' assignment_expression
  | unary_expression '^=' assignment_expression
  | unary_expression '|=' assignment_expression
```

In an assignment, the right operand is evaluated before the left one. See
[Evaluation order](#7-evaluation-order).

```
expression
  : assignment_expression
  | expression ',' assignment_expression

const_expression
  : conditional_expression
```

## 7. Evaluation order

Bond follows the C++17 rules for the order in which the operands of these operators are evaluated:

- In a simple assignment `a = b`, `b` is evaluated before `a`. This holds for structs as well as
  scalars: the value is computed, then the location that receives it. For example, in
  `p->x = f(&p)`, the call can change `p`, and the value is stored through the new `p`. In
  `a[i++] = i`, the value is the value of `i` before the increment.

- In a compound assignment `a op= b`, `b` is evaluated before `a`, and `a` is evaluated only once.
  The current value of `a` is read after `b` is evaluated, so it includes any change that `b`
  makes to it. For example, after `int x = 5; x -= g(&x);`, where `g` doubles `*x` and returns 1,
  `x` is 9. A pointer compound assignment `p += n` evaluates `n` before `p` in the same way.

- The left operand of `&&`, `||`, `?:` and `,` is evaluated first, and the right operand only as
  the operator requires.

- In `E1[E2]`, `E1 << E2` and `E1 >> E2`, `E1` is evaluated before `E2`.

The order in which the operands of other binary operators (such as `+` or `<`) and the arguments of
a function call are evaluated is unspecified. A program must not depend on it.

An expression with no side effects (no assignment, `++`, `--`, function call or read of a native
struct member) can be evaluated at any point relative to the other operands without a visible
difference, so the compiler may reorder such expressions. The one visible difference is which
access faults first when two operands would both fault, such as two reads through null pointers.
Which one does is unspecified.
