#ifndef BOND_PRIVATE_BINDNATIVE_H
#define BOND_PRIVATE_BINDNATIVE_H

#include "bond/stl/typetraits.h"
#include "bond/stl/utility.h"

namespace Bond
{

namespace Private
{

/// \brief Gives NativeThunk access to the arguments and return value of a StackFrame without the
/// validation that CboLoader has already done.
struct NativeFrameAccess
{
	template <typename ArgType>
	static const ArgType &GetArg(const StackFrame &frame, size_t index) { return frame.GetArgStorage<ArgType>(index); }

	template <typename ReturnType>
	static void SetReturnValue(StackFrame &frame, const ReturnType &returnValue) { frame.StoreReturnValue(returnValue); }
};


/// \brief The NativeFunction that calls FUNCTION, and the matcher of its signature.
/// \tparam IS_MEMBER Whether FUNCTION is a member function, called on the first of Params.
/// \tparam TAKES_FRAME Whether the first parameter of FUNCTION is a StackFrame, not in Params.
/// \tparam Params The types of the parameters of the Bond function.
template <auto FUNCTION, bool IS_MEMBER, bool TAKES_FRAME, typename ReturnType, typename... Params>
struct NativeThunk
{
	static void Invoke(StackFrame &frame)
	{
		InvokeWithArgs(frame, Bond::index_sequence_for<Params...>());
	}

	static bool MatchesSignature(const Function &function)
	{
		return MatchesFunctionSignature<ReturnType, Params...>(function);
	}

private:
	template <size_t... INDICES>
	static void InvokeWithArgs(StackFrame &frame, Bond::index_sequence<INDICES...>)
	{
		if constexpr (Bond::is_same_v<ReturnType, void>)
		{
			Call(frame, NativeFrameAccess::GetArg<Params>(frame, INDICES)...);
		}
		else
		{
			NativeFrameAccess::SetReturnValue<ReturnType>(frame, Call(frame, NativeFrameAccess::GetArg<Params>(frame, INDICES)...));
		}
	}

	static ReturnType Call(StackFrame &frame, const Params &... args)
	{
		if constexpr (IS_MEMBER)
		{
			return CallMember(frame, args...);
		}
		else if constexpr (TAKES_FRAME)
		{
			return FUNCTION(frame, args...);
		}
		else
		{
			(void)frame;
			return FUNCTION(args...);
		}
	}

	template <typename Receiver, typename... Args>
	static ReturnType CallMember(StackFrame &frame, const Receiver &receiver, const Args &... args)
	{
		if constexpr (TAKES_FRAME)
		{
			return (receiver->*FUNCTION)(frame, args...);
		}
		else
		{
			(void)frame;
			return (receiver->*FUNCTION)(args...);
		}
	}
};


/// \brief Selects the NativeThunk of a function given its return and parameter types.
template <typename ReturnType, typename... Args>
struct FreeFunctionTraits
{
	static constexpr bool NEEDS_THUNK = true;

	template <auto FUNCTION>
	using Thunk = NativeThunk<FUNCTION, false, false, ReturnType, Args...>;
};


template <typename ReturnType, typename... Args>
struct FreeFunctionTraits<ReturnType, StackFrame &, Args...>
{
	/// A void(StackFrame &) function is already a NativeFunction. It is bound as it is, and its
	/// signature is not checked.
	static constexpr bool NEEDS_THUNK = !Bond::is_same_v<ReturnType, void> || (sizeof...(Args) != 0);

	template <auto FUNCTION>
	using Thunk = NativeThunk<FUNCTION, false, true, ReturnType, Args...>;
};


/// \brief Selects the NativeThunk of a member function given the type of the pointer that it is called
/// on, and its return and parameter types.
template <typename Receiver, typename ReturnType, typename... Args>
struct MemberFunctionTraits
{
	static constexpr bool NEEDS_THUNK = true;

	template <auto FUNCTION>
	using Thunk = NativeThunk<FUNCTION, true, false, ReturnType, Receiver, Args...>;
};


template <typename Receiver, typename ReturnType, typename... Args>
struct MemberFunctionTraits<Receiver, ReturnType, StackFrame &, Args...>
{
	static constexpr bool NEEDS_THUNK = true;

	template <auto FUNCTION>
	using Thunk = NativeThunk<FUNCTION, true, true, ReturnType, Receiver, Args...>;
};


template <typename FunctionType>
struct NativeTraits
{
	static_assert(sizeof(FunctionType) == 0, "BindNative requires a pointer to a function or member function.");
};

template <typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (*)(Args...)>: FreeFunctionTraits<ReturnType, Args...> {};

template <typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (*)(Args...) noexcept>: FreeFunctionTraits<ReturnType, Args...> {};

template <typename Class, typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (Class::*)(Args...)>: MemberFunctionTraits<Class *, ReturnType, Args...> {};

template <typename Class, typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (Class::*)(Args...) noexcept>: MemberFunctionTraits<Class *, ReturnType, Args...> {};

template <typename Class, typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (Class::*)(Args...) const>: MemberFunctionTraits<const Class *, ReturnType, Args...> {};

template <typename Class, typename ReturnType, typename... Args>
struct NativeTraits<ReturnType (Class::*)(Args...) const noexcept>: MemberFunctionTraits<const Class *, ReturnType, Args...> {};

}


template <auto FUNCTION>
constexpr NativeFunctionBinding BindNative(const char *name, void *userData)
{
	using Traits = Private::NativeTraits<decltype(FUNCTION)>;
	if constexpr (Traits::NEEDS_THUNK)
	{
		using Thunk = typename Traits::template Thunk<FUNCTION>;
		return NativeFunctionBinding{name, &Thunk::Invoke, userData, &Thunk::MatchesSignature};
	}
	else
	{
		return NativeFunctionBinding{name, FUNCTION, userData, nullptr};
	}
}

}

#endif
