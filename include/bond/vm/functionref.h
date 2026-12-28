#ifndef BOND_VM_FUNCTIONREF_H
#define BOND_VM_FUNCTIONREF_H

#include "bond/conf.h"
#include "bond/vm/vm.h"

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

namespace Private
{

/// \brief The parts of FunctionRef that do not depend on the signature of the function.
///
/// They are compiled once, into the Bond library, rather than for every signature. They can therefore
/// use functions that a shared build of the library does not export, such as FormatFunctionSignature.
class BOND_API FunctionRefBase
{
protected:
	FunctionRefBase(): mFunction(nullptr) {}
	explicit FunctionRefBase(const Function &function): mFunction(&function) {}
	FunctionRefBase(const CodeSegment &codeSegment, const char *functionName);
	FunctionRefBase(const CodeSegment &codeSegment, const QualifiedName &functionName);

	[[noreturn]] void ThrowSignatureMismatch() const;

	// Raises an error if there is no function or if it does not belong to the CodeSegment of the VM.
	void ValidateCall(const VM &vm) const;

	const Function *mFunction;
};

}

/// \addtogroup vm
/// @{

/// \brief A typed handle to a function in a CodeSegment, which native code calls like a C++ function.
///
/// \code
/// const Bond::FunctionRef<int32_t(int32_t, float)> update(codeSegment, "Game.Update");
/// const int32_t result = update(vm, 1, 2.0f);
/// \endcode
///
/// The function is looked up and its signature is checked once, by the constructor, rather than by
/// every call as with VM::CallFunction. The arguments are converted to the parameter types of
/// Signature, and integers smaller than 32 bits are returned as they are, without widening.
///
/// The types in Signature must match those of the Bond function according to the rules of
/// StackFrame::GetArg. References are not supported. Structs that are returned by value must have a
/// default constructor.
///
/// A FunctionRef is a pointer to a function that belongs to the CodeSegment, so it is cheap to copy, it
/// is valid for the lifetime of the CodeSegment and it can be used with every VM that executes the
/// CodeSegment.
///
/// To call a function that a script may or may not define, look it up with CodeSegment::FindFunction()
/// and construct a FunctionRef from the result if it is not null.
///
/// \tparam Signature The C++ type of the function, e.g. `int32_t(int32_t, float)`.
/// \sa BindNative, Invocation, VM::CallFunction
template <typename Signature>
class FunctionRef;

template <typename ReturnType, typename... Args>
class FunctionRef<ReturnType(Args...)>: private Private::FunctionRefBase
{
public:
	/// \brief Constructs an empty FunctionRef, which must not be called.
	FunctionRef() {}

	/// \brief Constructs a FunctionRef to the function with the given name.
	///
	/// A Bond::Exception is thrown if there is no such function or if its signature does not match.
	/// \param codeSegment The CodeSegment containing the function.
	/// \param functionName The fully qualified name of the function with its elements separated by
	///        the '.' character, e.g. "Namespace.Function".
	FunctionRef(const CodeSegment &codeSegment, const char *functionName);

	/// \brief Constructs a FunctionRef to the function with the given name.
	///
	/// A Bond::Exception is thrown if there is no such function or if its signature does not match.
	/// \param codeSegment The CodeSegment containing the function.
	/// \param functionName The fully qualified name of the function.
	FunctionRef(const CodeSegment &codeSegment, const QualifiedName &functionName);

	/// \brief Constructs a FunctionRef to the given function.
	///
	/// A Bond::Exception is thrown if its signature does not match.
	/// \param function The function, which must be in the function table of a CodeSegment.
	explicit FunctionRef(const Function &function);

	/// \brief Returns whether the FunctionRef refers to a function.
	explicit operator bool() const { return mFunction != nullptr; }

	/// \brief Returns the function, or null if the FunctionRef is empty.
	const Function *GetFunction() const { return mFunction; }

	/// \brief Calls the function.
	///
	/// The FunctionRef must not be empty. When BOND_RUNTIME_CHECKS_ENABLED is non-zero, a
	/// Bond::Exception is thrown if it is, or if the function does not belong to the CodeSegment of the
	/// VM. Errors in the call itself are reported as by VM::CallFunction.
	/// \param vm The VM on which the function is invoked.
	/// \param args The arguments passed to the function.
	/// \returns The return value of the function.
	ReturnType operator()(VM &vm, Args... args) const;

private:
	void ValidateSignature() const;
	void Call(VM &vm, void *returnPointer, const Args &... args) const;
};

/// @}

}

#include "bond/private/functionref.h"

BOND_EXPORT_WARNINGS_POP()

#endif
