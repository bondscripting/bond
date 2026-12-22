#ifndef BOND_SYSTEMS_ERROR_H
#define BOND_SYSTEMS_ERROR_H

/// \file
/// \brief Runtime error detection macros that are always enabled.
///
/// - BOND_CHECK(condition, code), BOND_CHECK_MESSAGE(condition, code, message) and
///   BOND_CHECK_FORMAT(condition, code, format, ...) throw a Bond::Exception when the condition is
///   false.
/// - BOND_ERROR(code), BOND_ERROR_MESSAGE(code, message) and BOND_ERROR_FORMAT(code, format, ...)
///   unconditionally throw a Bond::Exception.
///
/// The code is the Bond::Exception::Code that Bond::Exception::GetCode() returns, e.g.
/// Bond::Exception::IO_ERROR.
///
/// These macros are intended for conditions that depend on program input, such as malformed CBO
/// files, unresolved names or files that fail to open, and are never compiled out. For catching
/// logic errors during development, use the debugging asserts in bond/systems/assert.h instead.
///
/// The default implementation can be replaced by defining BOND_USER_ERROR_HEADER. A replacement
/// must define all six macros. Bond relies on them not returning when they report an error. A
/// replacement should throw Bond::Exception, or a class derived from it, constructed with the given
/// code, since applications rely on the code to tell errors apart. In addition, FrontEnd catches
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
