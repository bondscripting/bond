#ifndef BOND_SYSTEMS_ERROR_H
#define BOND_SYSTEMS_ERROR_H

/// \file
/// \brief Runtime error detection macros that are always enabled.
///
/// - BOND_CHECK(condition), BOND_CHECK_MESSAGE(condition, message) and
///   BOND_CHECK_FORMAT(condition, format, ...) throw a Bond::Exception when the condition is false.
/// - BOND_ERROR(), BOND_ERROR_MESSAGE(message) and BOND_ERROR_FORMAT(format, ...) unconditionally
///   throw a Bond::Exception.
///
/// These macros are intended for conditions that depend on program input, such as malformed CBO
/// files, unresolved names or files that fail to open, and are never compiled out. For catching
/// logic errors during development, use the debugging asserts in bond/systems/assert.h instead.
///
/// The default implementation can be replaced by defining BOND_USER_ERROR_HEADER. A replacement
/// must define all six macros. Bond relies on them not returning when they report an error. A
/// replacement should throw Bond::Exception or a class derived from it: FrontEnd catches
/// Bond::Exception when a StreamFactory fails to open a file while it probes the directories in
/// which an included file may be found, so any other exception, or terminating the program, makes
/// such a failure fatal.
///
/// \ingroup error

#include "bond/conf.h"

#ifdef BOND_USER_ERROR_HEADER

#include BOND_USER_ERROR_HEADER

#else

#include "bond/private/error.h"

#endif

#endif
