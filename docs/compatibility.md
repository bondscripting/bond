# Compatibility Policy

This document describes what stays compatible between versions of Bond, starting with 1.0.0. Before
that version, anything can change.

Bond's version has the form `major.minor.patch` and is defined in
[`bond/version.h`](../include/bond/version.h). Within a major version:

| | Promise |
|---|---|
| C++ API | Code written for a version compiles with later versions. |
| C++ ABI | None. Recompile the application for each minor version. |
| Bond language and standard library | Scripts that compile with a version compile with later versions. |
| CBO files | Files written by a version's compiler load in later versions of the runtime. |

A new major version can break any of these. [`CHANGELOG.md`](../CHANGELOG.md) lists the changes in each
version.

## C++ API

The promise covers the public declarations in the headers of `include/bond`. New versions can add
functions, classes, defaulted parameters, struct members and enumerators.

Applications can implement `Allocator`, `StreamFactory`, `InputStream` and `OutputStream`. New versions
don't add pure virtual functions to them or to their base classes.

The promise does not cover:

- The headers in `include/bond/private`, the `Bond::Private` namespace, and private members.
- The sizes and layouts of classes and structs, such as `Function`, `VM` and `NativeFunctionBinding`.
  A new member of a struct that applications initialize has a default value.
- The values of enumerators, such as those of `Token::TokenType`. The exception is `Exception::Code`,
  whose values are stable. New codes are added at its end, so handle unknown ones.
- The text of error messages. Use `Exception::GetCode()` and `CompilerError::GetType()` to tell errors
  apart.
- Classes that derive directly from `ParseNodeVisitor`. Each new kind of parse node adds pure virtual
  functions to it. Derive from `ParseNodeVisitorAdapter` or `ParseNodeTraverser` instead, which
  implement them.
- Headers that replace Bond's own through the `BOND_USER_*_HEADER` macros. A new minor version can
  require them to declare more names. `CHANGELOG.md` lists these names.

## C++ ABI

Bond's templates and inline functions are compiled into the application and depend on the layouts of
its classes, so an application and the library that it links must come from the same minor version.
This matters most for a shared library. On platforms that support it, the `SOVERSION` of the library
contains the minor version, so an application doesn't load a library with a different one.

The library and the application must also be compiled with the same configuration and with compatible
compilers. See
[Embedding Bond](https://www.bondscripting.com/embedding.html#configuration).

## Language and standard library

New versions can add syntax and standard library declarations. A script can stop compiling in only
these cases:

- It was invalid, and the compiler failed to report the error.
- It is compiled with warnings treated as errors (`bondc -Werror`), and a new version adds a warning.
- A new version adds a name to the `Bond` namespace that the script also declares there, or that
  `using namespace Bond;` makes ambiguous.

New syntax only uses words that are already keywords or
[reserved](bond-grammar.md#2-lexical-conventions), or that can still be used as identifiers.

The promise doesn't cover behavior that is undefined or unspecified, such as an integer division by zero
or the order in which function arguments are evaluated.

## CBO files

A runtime loads the CBO files written by the compilers of earlier versions with the same major version,
so scripts don't have to be recompiled along with the application.

The reverse is not promised. A file written by a newer compiler can use instructions that an older
runtime doesn't have, or standard library functions that it doesn't define. Such a file fails to load.

The CBO format has its own version number, which is described in the
[CBO file format](cbo-file-format.md#3-header). A CBO file also depends on the pointer size it was
compiled for, whatever its version.
