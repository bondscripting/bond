#ifndef BOND_CONF_H
#define BOND_CONF_H

/// \file
/// \brief Compile-time configuration of Bond.
///
/// The configuration macros below can be overridden by defining them on the command line, or in a
/// header named by the BOND_USER_CONFIG_HEADER macro, which conf.h includes before giving them
/// their default values. The older name USER_BOND_CONFIG_HEADER is still accepted. Bond only
/// supports little endian targets.
///
/// BOND_RUNTIME_CHECKS_ENABLED, BOND_INTERRUPTS_ENABLED and the BOND_USER_*_HEADER macros that
/// replace the containers and the atomic type used by Bond change the code and the layout of Bond's
/// classes, so the Bond library and all of the code that uses it must be compiled with the same
/// values. With CMake, set them with the BOND_RUNTIME_CHECKS, BOND_INTERRUPTS and
/// BOND_USER_CONFIG_HEADER options, which apply them to every target that links Bond.
/// BOND_CHECK_LIBRARY_CONFIGURATION() in bond/systems/configuration.h detects most mismatches at run
/// time, and MSVC detects them when linking with a static Bond library.

#include <cstddef>
#include <new>

/// \def BOND_API
/// \brief Marks a class or function as part of the public interface of the Bond library.
///
/// When Bond is built as a shared library (BOND_BUILD_SHARED is defined), it exports the symbol.
/// When Bond is used as a shared library (BOND_SHARED is defined), it imports the symbol on
/// Windows. Otherwise, it expands to nothing.

/// \def BOND_LOCAL
/// \brief Marks a class or function as internal to the Bond library. It hides the symbol when
/// Bond is built or used as a shared library with GCC or Clang, and expands to nothing otherwise.

#if defined(BOND_SHARED) || defined(BOND_BUILD_SHARED)
  #if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(BOND_BUILD_SHARED)
      #define BOND_API __declspec(dllexport)
    #else
      #define BOND_API __declspec(dllimport)
    #endif
    #define BOND_LOCAL
  #else
    #if defined(__GNUC__) && __GNUC__ >= 4
      #define BOND_API   __attribute__((visibility("default")))
      #define BOND_LOCAL __attribute__((visibility("hidden")))
    #else
      #define BOND_API
      #define BOND_LOCAL
    #endif
  #endif
#else
  #define BOND_API
  #define BOND_LOCAL
#endif

/// \def BOND_EXPORT_WARNINGS_PUSH
/// \brief Begins a region of a Bond header in which the MSVC warnings C4251 and C4275 are disabled.
///
/// The warnings report that the members and base classes of an exported class are not exported
/// themselves, which is harmless since an application must use the same C++ runtime library as a
/// shared Bond library. BOND_EXPORT_WARNINGS_POP() ends the region and restores the warning state
/// of the code that includes the header. Both expand to nothing unless Bond is built or used as a
/// shared library with MSVC.

/// \def BOND_EXPORT_WARNINGS_POP
/// \brief Ends a region begun by BOND_EXPORT_WARNINGS_PUSH().

#if defined(_MSC_VER) && (defined(BOND_SHARED) || defined(BOND_BUILD_SHARED))
  #define BOND_EXPORT_WARNINGS_PUSH() __pragma(warning(push)) __pragma(warning(disable: 4251 4275))
  #define BOND_EXPORT_WARNINGS_POP() __pragma(warning(pop))
#else
  #define BOND_EXPORT_WARNINGS_PUSH()
  #define BOND_EXPORT_WARNINGS_POP()
#endif

/// \brief Implementation detail of BOND_STRINGIFY.
#define BOND_STRINGIFY_DETAIL(x) #x

/// \brief Expands the given macro argument and converts the result to a string literal.
#define BOND_STRINGIFY(x) BOND_STRINGIFY_DETAIL(x)

/// \def BOND_NOINLINE
/// \brief Prevents the compiler from inlining a function, e.g. to keep rarely executed code out
/// of a hot loop.
#if defined(_MSC_VER)
  #define BOND_NOINLINE __declspec(noinline)
#elif defined(__GNUC__)
  #define BOND_NOINLINE __attribute__((noinline))
#else
  #define BOND_NOINLINE
#endif

/// \def BOND_FORCEINLINE
/// \brief Asks the compiler to inline a function even where its heuristics would not, e.g. a helper
/// of a hot loop whose call would cost more than its body. Implies \c inline.
#if defined(_MSC_VER)
  #define BOND_FORCEINLINE __forceinline
#elif defined(__GNUC__)
  #define BOND_FORCEINLINE __attribute__((always_inline)) inline
#else
  #define BOND_FORCEINLINE inline
#endif

/// \def BOND_UNREACHABLE
/// \brief Tells the compiler that execution never reaches this point, so that it can omit code,
/// e.g. the range check of a switch whose default case is impossible. Reaching it is undefined
/// behaviour, so precede it with a BOND_ASSERT_FAIL() that traps in builds with asserts.
#if defined(_MSC_VER)
  #define BOND_UNREACHABLE() __assume(0)
#elif defined(__GNUC__)
  #define BOND_UNREACHABLE() __builtin_unreachable()
#else
  #define BOND_UNREACHABLE() do {} while (false)
#endif

#if !defined(BOND_USER_CONFIG_HEADER) && defined(USER_BOND_CONFIG_HEADER)
#define BOND_USER_CONFIG_HEADER USER_BOND_CONFIG_HEADER
#endif

#ifdef BOND_USER_CONFIG_HEADER
#include BOND_USER_CONFIG_HEADER
#endif

// Accept the older USER_BOND_*_HEADER names of the replacement headers, which may also be defined
// in the configuration header.
#if !defined(BOND_USER_ALGORITHM_HEADER) && defined(USER_BOND_ALGORITHM_HEADER)
#define BOND_USER_ALGORITHM_HEADER USER_BOND_ALGORITHM_HEADER
#endif
#if !defined(BOND_USER_ASSERT_HEADER) && defined(USER_BOND_ASSERT_HEADER)
#define BOND_USER_ASSERT_HEADER USER_BOND_ASSERT_HEADER
#endif
#if !defined(BOND_USER_CMATH_HEADER) && defined(USER_BOND_CMATH_HEADER)
#define BOND_USER_CMATH_HEADER USER_BOND_CMATH_HEADER
#endif
#if !defined(BOND_USER_CSTDIO_HEADER) && defined(USER_BOND_CSTDIO_HEADER)
#define BOND_USER_CSTDIO_HEADER USER_BOND_CSTDIO_HEADER
#endif
#if !defined(BOND_USER_CSTDLIB_HEADER) && defined(USER_BOND_CSTDLIB_HEADER)
#define BOND_USER_CSTDLIB_HEADER USER_BOND_CSTDLIB_HEADER
#endif
#if !defined(BOND_USER_ERROR_HEADER) && defined(USER_BOND_ERROR_HEADER)
#define BOND_USER_ERROR_HEADER USER_BOND_ERROR_HEADER
#endif
#if !defined(BOND_USER_LIST_HEADER) && defined(USER_BOND_LIST_HEADER)
#define BOND_USER_LIST_HEADER USER_BOND_LIST_HEADER
#endif
#if !defined(BOND_USER_MAP_HEADER) && defined(USER_BOND_MAP_HEADER)
#define BOND_USER_MAP_HEADER USER_BOND_MAP_HEADER
#endif
#if !defined(BOND_USER_MEMORY_HEADER) && defined(USER_BOND_MEMORY_HEADER)
#define BOND_USER_MEMORY_HEADER USER_BOND_MEMORY_HEADER
#endif
#if !defined(BOND_USER_STLALLOCATOR_HEADER) && defined(USER_BOND_STLALLOCATOR_HEADER)
#define BOND_USER_STLALLOCATOR_HEADER USER_BOND_STLALLOCATOR_HEADER
#endif
#if !defined(BOND_USER_STRINGVIEW_HEADER) && defined(USER_BOND_STRINGVIEW_HEADER)
#define BOND_USER_STRINGVIEW_HEADER USER_BOND_STRINGVIEW_HEADER
#endif
#if !defined(BOND_USER_TYPES_HEADER) && defined(USER_BOND_TYPES_HEADER)
#define BOND_USER_TYPES_HEADER USER_BOND_TYPES_HEADER
#endif
#if !defined(BOND_USER_TYPETRAITS_HEADER) && defined(USER_BOND_TYPETRAITS_HEADER)
#define BOND_USER_TYPETRAITS_HEADER USER_BOND_TYPETRAITS_HEADER
#endif
#if !defined(BOND_USER_UTILITY_HEADER) && defined(USER_BOND_UTILITY_HEADER)
#define BOND_USER_UTILITY_HEADER USER_BOND_UTILITY_HEADER
#endif
#if !defined(BOND_USER_VECTOR_HEADER) && defined(USER_BOND_VECTOR_HEADER)
#define BOND_USER_VECTOR_HEADER USER_BOND_VECTOR_HEADER
#endif

#ifndef BOND_RUNTIME_CHECKS_ENABLED
/// \brief Whether the VM validates the use of its API at runtime, such as the types and number
/// of arguments passed to and read from functions. Violations throw a Bond::Exception. Defaults
/// to 1.
#define BOND_RUNTIME_CHECKS_ENABLED 1
#endif

#ifndef BOND_INTERRUPTS_ENABLED
/// \brief Whether an application can interrupt running Bond code with VM::RequestInterrupt(), e.g.
/// to stop an infinite loop. It adds a check to the branch instructions that loops are made of, so
/// it is opt-in. The functions that control interrupts are only declared when it is non-zero.
/// Defaults to 0.
#define BOND_INTERRUPTS_ENABLED 0
#endif

#ifndef BOND_ASSERTS_ENABLED
/// \brief Whether the BOND_ASSERT* macros are enabled. Defaults to 1.
/// \sa assert
#define BOND_ASSERTS_ENABLED 1
#endif

// Make the MSVC linker fail with error LNK2038 if object files compiled with different values of
// the settings that must match are linked together, as when an application is linked with a
// static Bond library. The values of undefined replacement header macros are their own names.
// BOND_ASSERTS_ENABLED is not checked, since a mismatch only changes which asserts run.
#if defined(_MSC_VER)
  #pragma detect_mismatch("bond_runtime_checks_enabled", BOND_STRINGIFY(BOND_RUNTIME_CHECKS_ENABLED))
  #pragma detect_mismatch("bond_interrupts_enabled", BOND_STRINGIFY(BOND_INTERRUPTS_ENABLED))
  #pragma detect_mismatch("bond_user_atomic_header", BOND_STRINGIFY(BOND_USER_ATOMIC_HEADER))
  #pragma detect_mismatch("bond_user_list_header", BOND_STRINGIFY(BOND_USER_LIST_HEADER))
  #pragma detect_mismatch("bond_user_map_header", BOND_STRINGIFY(BOND_USER_MAP_HEADER))
  #pragma detect_mismatch("bond_user_memory_header", BOND_STRINGIFY(BOND_USER_MEMORY_HEADER))
  #pragma detect_mismatch("bond_user_stlallocator_header", BOND_STRINGIFY(BOND_USER_STLALLOCATOR_HEADER))
  #pragma detect_mismatch("bond_user_stringview_header", BOND_STRINGIFY(BOND_USER_STRINGVIEW_HEADER))
  #pragma detect_mismatch("bond_user_types_header", BOND_STRINGIFY(BOND_USER_TYPES_HEADER))
  #pragma detect_mismatch("bond_user_vector_header", BOND_STRINGIFY(BOND_USER_VECTOR_HEADER))
#endif

// Bond only supports little endian targets. C++17 has no standard way to detect the byte order at
// compile time, so rely on compiler-specific predefined macros.
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
  #if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
    #error Bond only supports little endian targets.
  #endif
  #if defined(__FLOAT_WORD_ORDER__) && (__FLOAT_WORD_ORDER__ != __ORDER_LITTLE_ENDIAN__)
    #error Bond requires floating point values to be stored in little endian byte order.
  #endif
#elif defined(_MSC_VER)
  // All targets supported by MSVC are little endian.
#else
  #error Unable to determine the target byte order. Bond only supports little endian targets.
#endif

#ifndef BOND_PATH_SEPARATOR
#ifdef _WIN32

/// \brief The separator between the elements of a file path, as a string literal. Defaults to
/// "\\" on Windows and "/" elsewhere. If it is overridden, BOND_PATH_SEPARATOR_CHAR must be
/// overridden as well.
#define BOND_PATH_SEPARATOR "\\"

/// \brief The separator between the elements of a file path, as a character literal.
#define BOND_PATH_SEPARATOR_CHAR '\\'

#else

#define BOND_PATH_SEPARATOR "/"
#define BOND_PATH_SEPARATOR_CHAR '/'

#endif // _WIN32
#endif // BOND_PATH_SEPARATOR

#ifndef BOND_FILESYSTEM_PREFIX
/// \brief A string literal prepended to every file name opened by a StdioStreamFactory. Defaults
/// to "".
#define BOND_FILESYSTEM_PREFIX ""
#endif

#ifndef BOND_MAX_PATH_LENGTH
/// \brief Maximum length of a file path in bytes, including the terminating null. Longer paths
/// fail to open. Defaults to 1024.
#define BOND_MAX_PATH_LENGTH 1024
#endif

#endif // BOND_CONF_H
