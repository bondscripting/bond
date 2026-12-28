#ifndef BOND_API_NATIVEBINDING_H
#define BOND_API_NATIVEBINDING_H

#include "bond/conf.h"
#include "bond/types/types.h"

namespace Bond
{

class StackFrame;
struct Function;

/// \addtogroup api
/// @{

/// \brief A C++ function that implements a function declared native in Bond.
///
/// The function reads its arguments from, and sets its return value through, the StackFrame of
/// its invocation. Plain C++ functions, which receive their arguments as parameters, can be bound with
/// BindNative() instead.
/// \sa BindNative, StackFrame::GetArg, StackFrame::SetReturnValue
typedef void (*NativeFunction)(StackFrame &frame);


/// \brief Returns whether the signature of a native Bond function matches that of the C++ function to
/// which it is bound.
typedef bool (*NativeSignatureMatcher)(const Function &function);


/// \brief Binds a native Bond function to its C++ implementation.
///
/// BindNative() creates the binding of a plain C++ function. The binding of a NativeFunction can also be
/// written as an aggregate of the first three members.
struct NativeFunctionBinding
{
	/// \brief The fully qualified name of the Bond function with its elements separated by the '.'
	/// character, e.g. "Namespace.Function".
	const char *mName;

	/// \brief The C++ implementation of the function.
	NativeFunction mFunction;

	/// \brief An application-defined pointer, or null, passed unchanged to the C++ implementation
	/// through StackFrame::GetNativeUserData(). It lets one C++ function implement several native
	/// functions.
	///
	/// It is copied into the CodeSegment, so it is the same in every VM that executes the
	/// CodeSegment and it must remain valid for as long as they call the function. Use
	/// VM::GetUserData() for data that belongs to a particular VM.
	void *mUserData;

	/// \brief Checks the signature of the function when the CboLoader binds it, or null to not check
	/// it. It is set by BindNative().
	NativeSignatureMatcher mSignatureMatcher = nullptr;
};


/// \brief A collection of NativeFunctionBindings, typically one per library, passed to
/// CboLoader::AddNativeBindingCollection.
///
/// Collections for Bond source files that declare native functions can be generated with a
/// NativeBindingGenerator.
struct NativeBindingCollection
{
	/// \brief Pointer to the array of function bindings.
	const NativeFunctionBinding *mFunctionBindings;

	/// \brief Number of entries in the array of function bindings.
	uint32_t mFunctionBindingCount;
};

/// @}

}

#endif
