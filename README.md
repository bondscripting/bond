# Bond Toolset

## Overview

Bond is a small toolset consisting of:

- `bondc` - the command line Bond compiler
- `bond` - the Bond virtual machine
- `bondd` - the Bond disassembler
- `prettyprint` - the Bond pretty printer

## Documentation

The guides and API references are on the [Bond website](https://www.bondscripting.com/documentation.html):

- [The Bond Language](https://www.bondscripting.com/language.html) - language reference
- [The Bond Architecture](https://www.bondscripting.com/architecture.html) - how the runtime works, including memory, threads and pitfalls
- [Embedding Bond](https://www.bondscripting.com/embedding.html) - how to add Bond to a C++ application, with a complete example
- [C++ API](https://www.bondscripting.com/cppapi/html/index.html) and [standard library](https://www.bondscripting.com/bondapi/html/index.html) references

The following documents are maintained with the source code:

- [Grammar](docs/bond-grammar.md), [instruction set](docs/instruction-set.md) and [CBO file format](docs/cbo-file-format.md) specifications
- [Debugging Bond programs](docs/debugging.md) from a native debugger
- [Compatibility policy](docs/compatibility.md) and [changelog](CHANGELOG.md)

## Usage

### `bondc`

Compiles Bond source files into the CBO (compiled bond object) file format. Optionally generates C++ bindings for native functions callable from Bond code.

Usage: <code>bondc &lt;options&gt; &lt;source files&gt;</code>

<table>
  <tbody>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-o&nbsp;&lt;path&gt;</code></td>
      <td>Output CBO file. Defaults to "bond.cbo" if omitted. If <code>-b</code>, <code>-c</code>, <code>-h</code> and <code>-i</code> are used and <code>-o</code> is omitted, no CBO file is generated.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-b&nbsp;&lt;id&gt;</code></td>
      <td>Identifier for native binding collection inserted in generated C++ header and source files. Must be used in conjunction with <code>-c</code>, <code>-h</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-c&nbsp;&lt;path&gt;</code></td>
      <td>Generated C++ source file containing the definition of native function bindings. Must be used in conjunction with <code>-b</code>, <code>-h</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-h&nbsp;&lt;path&gt;</code></td>
      <td>Generated C++ header file containing the declaration of native function bindings. Must be used in conjunction with <code>-b</code>, <code>-c</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-i&nbsp;&lt;path&gt;</code></td>
      <td>Include path inserted in the generated C++ source file to include the generated C++ header file. Must be used in conjunction with <code>-b</code>, <code>-c</code> and <code>-h</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-e&nbsp;&lt;macro&gt;</code></td>
      <td>Export macro applied to the generated C++ header declarations, such as <code>BOND_API</code>. Must be used in conjunction with <code>-b</code>, <code>-c</code>, <code>-h</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-x&nbsp;&lt;header&gt;</code></td>
      <td>Header included by the generated C++ header file to define the export macro. Must be used in conjunction with <code>-b</code>, <code>-c</code>, <code>-h</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-t&nbsp;&lt;header&gt;</code></td>
      <td>Header, written by hand, that declares the C++ implementations of the native functions with their own parameters and return types, such as <code>int32_t Add(int32_t a, int32_t b)</code>. The generated C++ source file includes it and binds the functions with <code>Bond::BindNative</code>, and the generated C++ header file does not declare them. Must be used in conjunction with <code>-b</code>, <code>-c</code>, <code>-h</code> and <code>-i</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-I&nbsp;&lt;path&gt;</code></td>
      <td>Add the specified path to the list of directories to be searched for included Bond files.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-p32</code></td>
      <td>Generate output that targets platforms having 32 bit pointers. A CBO file only loads on platforms with the pointer size it was compiled for. Defaults to the pointer size of <code>bondc</code> itself if both <code>-p32</code> and <code>-p64</code> are omitted.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-p64</code></td>
      <td>Generate output that targets platforms having 64 bit pointers. See <code>-p32</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-g</code></td>
      <td>Add line number tables to the CBO file, so that the call stacks in error messages show source files and lines. The generated code is the same with and without them. See <a href="docs/debugging.md">docs/debugging.md</a>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-Werror</code></td>
      <td>Treat warnings as errors. The compiler does not report any warnings yet, only errors.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-v</code></td>
      <td>Print the Bond version and exit.</td>
    </tr>
  </tbody>
</table>

Errors are printed to the standard error stream in the format of the Microsoft compilers, followed by the name of the error:

```
hello.bond(3,11): error : Possible loss of data in conversion from 'int' to 'char'. [LOSSY_CONVERSION]
```

Visual Studio and MSBuild recognize this format in the output of a build step, as does the `$msCompile` problem matcher of Visual Studio Code. At most 64 errors and warnings are printed, followed by the number of those that were left out.

### `bond`

Loads and executes a Bond application from CBO files, Bond source files or both. Files with the extension `.bond` are source files. They are compiled in memory, together, with line number tables.

Usage: <code>bond &lt;vm options&gt; &lt;CBO and source files&gt; - &lt;application options&gt;</code>

<table>
  <tbody>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-e&nbsp;&lt;func&gt;</code></td>
      <td>Fully qualified function name to be called as the Bond application's entry point. Defaults to <code>main</code> if omitted. The function signature must be either <code>int &lt;func&gt;()</code> or <code>int &lt;func&gt;(int argc, const char **argv)</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-I&nbsp;&lt;path&gt;</code></td>
      <td>Add the specified path to the list of directories to be searched for source files and the files they include.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-s&nbsp;&lt;int&gt;</code></td>
      <td>VM stack size in kilobytes. Defaults to 256 if omitted. Deep recursion is also bounded by the native stack, whatever the VM stack size.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-v</code></td>
      <td>Print the Bond version and exit.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-</code></td>
      <td>All remaining command line arguments are passed through to the Bond application.</td>
    </tr>
  </tbody>
</table>

### `bondd`

Loads CBO files and displays their contents in a human readable format.

Usage: <code>bondd &lt;CBO files&gt;</code>

### `prettyprint`

Parses Bond source files and prints them back out with consistent formatting.

Usage: <code>prettyprint &lt;options&gt; &lt;source files&gt;</code>

<table>
  <tbody>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-f</code></td>
      <td>Fold constant expressions and print out their literal values. Implies <code>-s</code>.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-p</code></td>
      <td>Print the parse tree rather than Bond source.</td>
    </tr>
    <tr>
      <td nowrap style="white-space: nowrap; word-break: keep-all; overflow-wrap: normal;"><code>-s</code></td>
      <td>Enable semantic analysis and print out semantic errors.</td>
    </tr>
  </tbody>
</table>

## Building Bond

### With CMake

Bond can be built with CMake as either a static library (the default) or a shared library. Use a separate build directory for each, since the two produce conflicting library files on some platforms. The tests read the Bond scripts in `scripts/` using relative paths, so the `run_tests` target runs them from the source root.

#### Static library

Configure a build directory with:

```sh
cmake -S . -B build
```

To build the Bond static library, type:

```sh
cmake --build build --target bond_lib
```

To build the Bond toolset, type:

```sh
cmake --build build --target tools
```

To build the unit tests, type:

```sh
cmake --build build --target test
```

To build and run the unit tests, type:

```sh
cmake --build build --target run_tests
```

Add `--config Release` (or `Debug`) to the build commands when using a multi-configuration generator such as Visual Studio.

#### Shared library

Configure a build directory with `BUILD_SHARED_LIBS` turned on:

```sh
cmake -S . -B build-shared -DBUILD_SHARED_LIBS=ON
```

The build targets are the same as for the static library:

```sh
cmake --build build-shared --target tools
cmake --build build-shared --target run_tests
```

The tools and tests link against the shared library, which is placed in:

- `build-shared/lib` as `libbond.so` or `libbond.dylib` on Linux and macOS. The build tree's RPATH lets the tools and tests find it.
- `build-shared/bin` as `bond.dll` on Windows, with its import library in `build-shared/lib`. The DLL is also copied next to each test executable.

On GCC and Clang, shared builds hide all symbols that are not marked with `BOND_API`, so any public symbol missing the macro fails to link just as it would on Windows. Applications that use the shared library must be compiled with the `BOND_SHARED` definition, which CMake supplies automatically to targets that link `bond_lib`. Native bindings generated by `bondc` for use with a shared library should be generated with `-e BOND_API -x bond/conf.h`. Compile the application with the same compiler, standard library and build configuration as the library, because Bond's public types use standard library containers, and C++ exceptions cross the boundary between the library and the application.

#### Adding Bond to a CMake project

Add Bond's source tree to an application's build with `add_subdirectory()` or `FetchContent`, then link the `Bond::bond` target:

```cmake
add_subdirectory(path/to/bond)
target_link_libraries(myapp PRIVATE Bond::bond)
```

`Bond::bond` provides Bond's include directory, requires C++17 and passes on the definitions that must be the same in Bond and in the code that uses it. When Bond is not the top-level project, its tools, tests, utilities and install rules are turned off by default, it does not choose a build type, and its own targets are named with a `bond_` prefix (e.g. `bond_tools`, `bond_tests`, `bond_run_tests`) so that they do not collide with the application's targets. The short names `tools`, `test`, `run_tests`, `utils` and `framework` are only defined when Bond is built on its own.

These options configure Bond:

| Option | Default | Description |
| --- | --- | --- |
| `BOND_RUNTIME_CHECKS` | `ON` | Validates the use of the VM API at run time (`BOND_RUNTIME_CHECKS_ENABLED`). |
| `BOND_INTERRUPTS` | `OFF` | Lets an application stop running Bond code, such as an infinite loop, with `VM::RequestInterrupt()` (`BOND_INTERRUPTS_ENABLED`). It adds a check to the branch instructions that loops are made of. |
| `BOND_USER_CONFIG_HEADER` | empty | A header included by `bond/conf.h` to configure Bond, e.g. to replace its containers. |
| `BOND_BUILD_TOOLS`, `BOND_BUILD_TESTS`, `BOND_BUILD_TEST_FRAMEWORK`, `BOND_BUILD_UTILS` | `ON` only when top-level | Define the developer targets. |
| `BOND_ENABLE_DEFAULT_WARNINGS` | `ON` only when top-level | Compiles Bond's own targets with extra warnings. They are never applied to the application's targets. |
| `BOND_INSTALL` | `ON` only when top-level | Generates the install rules. |

Alternatively, install Bond and find it as a package:

```sh
cmake --build build --config Release
cmake --install build --config Release --prefix /path/to/install
```

```cmake
find_package(Bond 0.9 CONFIG REQUIRED)
target_link_libraries(myapp PRIVATE Bond::bond)
```

Bond reports errors by throwing `Bond::Exception` and, when memory cannot be allocated, `std::bad_alloc`, so an application should catch both. `Bond::Exception::GetCode()` identifies the kind of error, e.g. `STACK_OVERFLOW` or `INVALID_CBO`, and `GetMessageText()` describes it. `BOND_RUNTIME_CHECKS_ENABLED`, `BOND_INTERRUPTS_ENABLED` and the `BOND_USER_*_HEADER` macros that replace Bond's containers and atomic type must be the same in Bond and in the application. Invoking `BOND_CHECK_LIBRARY_CONFIGURATION()` from `bond/systems/configuration.h` at startup detects most mismatches.

### With make

Bond offers a few Makefiles for common platforms. First create a symbolic link to an appropriate Makefile. Do not use `Makefile.common`; it is included by the other Makefiles. For example:

```sh
ln -s Makefile.gcc Makefile
```

To build the Bond static library, type:

```sh
make
```

To build the Bond toolset, type:

```sh
make tools
```

To build and run the unit tests, type:

```sh
make test
```

### With Visual Studio

Bond also offers a Visual Studio solution for Visual Studio 2026. Install the Desktop development with C++ workload, then open `vs/bond.slnx` and build.
