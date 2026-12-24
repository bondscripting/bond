#ifndef BOND_SYSTEMS_EXCEPTION_H
#define BOND_SYSTEMS_EXCEPTION_H

#include "bond/conf.h"
#include "bond/types/types.h"

/// \brief An X-macro that lists every code of a Bond::Exception.
///
/// To use it, define BOND_EXCEPTION_CODE(code), expand BOND_EXCEPTION_CODE_LIST and then undefine
/// BOND_EXCEPTION_CODE. The values of the codes are stable, so new ones must be added at the end.
/// See Bond::Exception::Code for their meanings.
///
/// \ingroup systems
#define BOND_EXCEPTION_CODE_LIST          \
  BOND_EXCEPTION_CODE(UNSPECIFIED)        \
  BOND_EXCEPTION_CODE(INVALID_CBO)        \
  BOND_EXCEPTION_CODE(UNRESOLVED_SYMBOL)  \
  BOND_EXCEPTION_CODE(DUPLICATE_SYMBOL)   \
  BOND_EXCEPTION_CODE(STACK_OVERFLOW)     \
  BOND_EXCEPTION_CODE(INTERRUPTED)        \
  BOND_EXCEPTION_CODE(SCRIPT_ERROR)       \
  BOND_EXCEPTION_CODE(API_MISUSE)         \
  BOND_EXCEPTION_CODE(IO_ERROR)           \


BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

/// \brief Exception thrown for all types of errors in the Bond Runtime Library.
///
/// Exception does not derive from std::exception. It is typically thrown with the macros in
/// bond/systems/error.h. Compiler errors in Bond source code are not reported with exceptions;
/// they are pushed to a CompilerErrorBuffer instead.
///
/// Bond reports errors with two families of exceptions, so an application that calls into Bond
/// should catch both:
/// - Bond::Exception, for invalid input, such as malformed CBO files, unresolved names and files
///   that fail to open, for errors detected while executing Bond code, and for misuse of the API
///   detected when BOND_RUNTIME_CHECKS_ENABLED is non-zero.
/// - std::bad_alloc, or an exception derived from it, when memory cannot be allocated. It is
///   thrown by the Allocator, or by Bond when an Allocator returns null or a requested size
///   overflows.
///
/// Exceptions thrown by native functions, including those implemented by the application,
/// propagate through the VM to the caller of VM::CallFunction or Invocation::Call.
/// Throwing out of a native function is safe: the VM's call stack is unwound, the objects
/// registered with the Collector of each unwound StackFrame are destroyed and the VM can be used
/// again afterwards. Changes that the unwound functions made to global data and to memory are
/// not rolled back.
///
/// When Bond is built as a shared library, exceptions and other C++ objects cross the boundary
/// between the library and the application, so both must be built with compatible compilers and
/// the same C++ runtime library, e.g. the same Visual C++ toolset and the /MD runtime.
/// \ingroup systems
class BOND_API Exception
{
public:
	/// \brief Length of the buffer for the encapsulated error message.
	static const size_t MESSAGE_BUFFER_LENGTH = 2048;

	/// \brief An enumeration identifying the kinds of errors, so that an application can tell them
	/// apart without parsing the message.
	///
	/// The values are stable. New ones may be added at the end, so handle unknown codes, e.g. with
	/// a default case.
	/// - UNSPECIFIED: An error that fits none of the other codes. It is never thrown by Bond itself.
	/// - INVALID_CBO: A CBO is malformed, of an unsupported version or compiled for a different
	///   pointer size.
	/// - UNRESOLVED_SYMBOL: A function or global does not exist, or a native function is not bound.
	/// - DUPLICATE_SYMBOL: A function or global is defined more than once.
	/// - STACK_OVERFLOW: The frame of a function call does not fit on the VM stack, or the call would
	///   exceed VM::GetNativeStackLimit().
	/// - INTERRUPTED: The application interrupted the call with VM::RequestInterrupt(), which is only
	///   available when BOND_INTERRUPTS_ENABLED is non-zero.
	/// - SCRIPT_ERROR: Bond code made an invalid request, such as passing a null string to a function
	///   in the standard library. Native functions implemented by an application should also use it
	///   to reject invalid arguments.
	/// - API_MISUSE: Native code used the Bond API incorrectly, e.g. by passing an argument of the
	///   wrong type.
	/// - IO_ERROR: A file failed to open.
	enum Code: int32_t
	{
#define BOND_EXCEPTION_CODE(code) code,
		BOND_EXCEPTION_CODE_LIST
#undef BOND_EXCEPTION_CODE
	};

	/// \brief Constructs an Exception with an empty message.
	/// \param code The kind of error.
	explicit Exception(Code code): mCode(code) { mMessage[0] = '\0'; }

	/// \brief Constructs an Exception with a formatted message. The arguments are forwarded
	/// to vsnprintf to write the message to the encapsulated error message buffer.
	/// \param code The kind of error.
	/// \param format A printf-style format string. The formatted message is truncated if it does
	///        not fit in MESSAGE_BUFFER_LENGTH bytes, including the terminating null.
	Exception(Code code, const char *format, ...);

	/// \brief Returns the code that identifies the kind of error.
	Code GetCode() const { return mCode; }

	/// \brief Returns the name of the Exception's code, e.g. "STACK_OVERFLOW".
	const char *GetCodeName() const { return GetCodeName(mCode); }

	/// \brief Returns the name of the given code, e.g. "STACK_OVERFLOW", or "UNKNOWN" if it is not
	/// one of the enumerators.
	static const char *GetCodeName(Code code);

	/// \brief Returns the encapsulated error message.
	const char *GetMessageText() const { return mMessage; }

	/// \brief Returns the encapsulated error message. Equivalent to GetMessageText(), named like
	/// std::exception::what() for use in generic code.
	const char *what() const { return mMessage; }

private:
	Code mCode;
	char mMessage[MESSAGE_BUFFER_LENGTH];
};

}

BOND_EXPORT_WARNINGS_POP()

#endif
