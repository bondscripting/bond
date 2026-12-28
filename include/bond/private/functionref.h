#ifndef BOND_PRIVATE_FUNCTIONREF_H
#define BOND_PRIVATE_FUNCTIONREF_H

#include "bond/stl/typetraits.h"

namespace Bond
{

namespace Private
{

/// \brief Returns whether T is an integer or enum smaller than 32 bits, which Bond functions return
/// widened to 32 bits.
template <typename T>
constexpr bool IsWidenedReturnType()
{
	if constexpr (Bond::is_enum_v<T>)
	{
		return IsWidenedReturnType<Bond::underlying_type_t<T>>();
	}
	else
	{
		return Bond::is_integral_v<T> && (sizeof(T) < sizeof(int32_t));
	}
}

}


template <typename ReturnType, typename... Args>
inline FunctionRef<ReturnType(Args...)>::FunctionRef(const CodeSegment &codeSegment, const char *functionName):
	FunctionRefBase(codeSegment, functionName)
{
	ValidateSignature();
}


template <typename ReturnType, typename... Args>
inline FunctionRef<ReturnType(Args...)>::FunctionRef(const CodeSegment &codeSegment, const QualifiedName &functionName):
	FunctionRefBase(codeSegment, functionName)
{
	ValidateSignature();
}


template <typename ReturnType, typename... Args>
inline FunctionRef<ReturnType(Args...)>::FunctionRef(const Function &function):
	FunctionRefBase(function)
{
	ValidateSignature();
}


template <typename ReturnType, typename... Args>
inline ReturnType FunctionRef<ReturnType(Args...)>::operator()(VM &vm, Args... args) const
{
	if constexpr (Bond::is_same_v<ReturnType, void>)
	{
		Call(vm, nullptr, args...);
	}
	else if constexpr (Private::IsWidenedReturnType<ReturnType>())
	{
		int32_t result = 0;
		Call(vm, &result, args...);
		return ReturnType(result);
	}
	else
	{
		ReturnType result{};
		Call(vm, &result, args...);
		return result;
	}
}


template <typename ReturnType, typename... Args>
inline void FunctionRef<ReturnType(Args...)>::ValidateSignature() const
{
	if (!Private::MatchesFunctionSignature<ReturnType, Args...>(*mFunction))
	{
		ThrowSignatureMismatch();
	}
}


template <typename ReturnType, typename... Args>
inline void FunctionRef<ReturnType(Args...)>::Call(VM &vm, void *returnPointer, const Args &... args) const
{
#if BOND_RUNTIME_CHECKS_ENABLED
	ValidateCall(vm);
#endif

	Invocation invocation(vm, *mFunction, returnPointer, Invocation::SignatureChecked());
	(invocation.StoreArg(args), ...);
	invocation.Call();
}

}

#endif
