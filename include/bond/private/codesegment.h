#ifndef BOND_PRIVATE_CODESEGMENT_H
#define BOND_PRIVATE_CODESEGMENT_H

#include "bond/stl/typetraits.h"

namespace Bond
{

namespace Private
{

inline bool IsIntegerSignatureType(SignatureType signatureType)
{
	switch (signatureType)
	{
		case SIG_BOOL:
		case SIG_CHAR:
		case SIG_UCHAR:
		case SIG_SHORT:
		case SIG_USHORT:
		case SIG_INT:
		case SIG_UINT:
		case SIG_LONG:
		case SIG_ULONG:
			return true;
		default:
			return false;
	}
}


/// \brief Returns whether a value of native type T can be stored in, or read from, a Bond value
/// with the given signature type and size. Integers match any integer signature type of the same
/// size, regardless of signedness. Unsupported types are rejected at compile time.
template <typename T>
bool MatchesSignatureType(size_t size, SignatureType signatureType)
{
	if constexpr (Bond::is_enum_v<T>)
	{
		return MatchesSignatureType<Bond::underlying_type_t<T>>(size, signatureType);
	}
	else
	{
		static_assert(
			Bond::is_integral_v<T> || Bond::is_same_v<T, float> || Bond::is_same_v<T, double> || Bond::is_pointer_v<T> ||
			((Bond::is_class_v<T> || Bond::is_union_v<T>) && Bond::is_trivially_copyable_v<T>),
			"Type cannot be passed to or returned from Bond.");

		bool typeMatches;
		if constexpr (Bond::is_integral_v<T>)
		{
			typeMatches = IsIntegerSignatureType(signatureType);
		}
		else if constexpr (Bond::is_same_v<T, float>)
		{
			typeMatches = signatureType == SIG_FLOAT;
		}
		else if constexpr (Bond::is_same_v<T, double>)
		{
			typeMatches = signatureType == SIG_DOUBLE;
		}
		else if constexpr (Bond::is_pointer_v<T>)
		{
			typeMatches = signatureType == SIG_POINTER;
		}
		else
		{
			typeMatches = signatureType == SIG_AGGREGATE;
		}
		return typeMatches && (sizeof(T) == size);
	}
}


/// \brief Returns whether a global variable with the given signature type and size can be read as
/// native type T. Unlike function arguments and return values, globals can also be arrays, which
/// are aggregates whose element type is unknown.
template <typename T>
bool MatchesDataType(size_t size, SignatureType signatureType)
{
	if constexpr (Bond::is_array_v<T>)
	{
		static_assert(Bond::is_trivially_copyable_v<T>, "Array elements must be trivially copyable.");
		return (signatureType == SIG_AGGREGATE) && (sizeof(T) == size);
	}
	else
	{
		return MatchesSignatureType<T>(size, signatureType);
	}
}


template <typename T>
bool MatchesParamSignature(const ParamSignature &param)
{
	return MatchesSignatureType<T>(size_t(param.mSize), SignatureType(param.mType));
}


/// \brief Returns whether the return value and the parameters of a function match the given native
/// types, according to MatchesSignatureType. ReturnType may be void.
template <typename ReturnType, typename... Args>
bool MatchesFunctionSignature(const Function &function)
{
	const ReturnSignature &ret = function.mReturnSignature;
	bool matches = function.mParamListSignature.mParamCount == sizeof...(Args);
	if constexpr (Bond::is_same_v<ReturnType, void>)
	{
		matches = matches && (ret.mType == SIG_VOID);
	}
	else
	{
		matches = matches && MatchesSignatureType<ReturnType>(size_t(ret.mSize), SignatureType(ret.mType));
	}

	// The parameters are only visited if there are as many as there are types.
	[[maybe_unused]] const ParamSignature *param = function.mParamListSignature.mParamSignatures;
	return (matches && ... && MatchesParamSignature<Args>(*param++));
}


/// \brief Writes the signature of a function with the names of the types in the C++ API to the given
/// buffer, e.g. "int32_t (void *, float)", truncating it if it does not fit.
/// \returns The buffer.
char *FormatFunctionSignature(char *buffer, size_t length, const Function &function);

}


template <typename DataType>
inline const DataType &CodeSegment::GetData(const QualifiedName &qualifiedName) const
{
	return GetData<DataType>(GetExistingDataEntry(qualifiedName));
}


template <typename DataType>
inline const DataType &CodeSegment::GetData(const char *qualifiedName) const
{
	return GetData<DataType>(GetExistingDataEntry(qualifiedName));
}


template <typename DataType>
inline const DataType &CodeSegment::GetData(const DataEntry &dataEntry) const
{
#if BOND_RUNTIME_CHECKS_ENABLED
	if (!Private::MatchesDataType<DataType>(size_t(dataEntry.mSize), SignatureType(dataEntry.mType)))
	{
		ThrowDataTypeMismatch(dataEntry);
	}
#endif

	return *static_cast<const DataType *>(dataEntry.mData);
}

}

#endif
