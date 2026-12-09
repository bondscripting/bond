#ifndef BOND_SYSTEMS_EXCEPTION_H
#define BOND_SYSTEMS_EXCEPTION_H

#include "bond/conf.h"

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
/// propagate through the VM to the caller of VM::CallFunction or InvocationStackFrame::Call.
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

	/// \brief Constructs an Exception with an empty message.
	Exception() { mMessage[0] = '\0'; }

	/// \brief Constructs an Exception with a formatted message. The arguments are forwarded
	/// to vsnprintf to write the message to the encapsulated error message buffer.
	/// \param format A printf-style format string. The formatted message is truncated if it does
	///        not fit in MESSAGE_BUFFER_LENGTH bytes, including the terminating null.
	Exception(const char *format, ...);

	/// \brief Returns the encapsulated error message.
	const char *GetMessageText() const { return mMessage; }

	/// \brief Returns the encapsulated error message. Equivalent to GetMessageText(), named like
	/// std::exception::what() for use in generic code.
	const char *what() const { return mMessage; }

private:
	char mMessage[MESSAGE_BUFFER_LENGTH];
};

}

BOND_EXPORT_WARNINGS_POP()

#endif
