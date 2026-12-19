#include "bond/compiler/parsenodeutil.h"
#include "bond/compiler/symboltable.h"
#include "bond/systems/math.h"

namespace Bond
{

Value CastValue(const Value &value, Token::TokenType fromType, Token::TokenType toType);

uint32_t GetListLength(const ListParseNode *list)
{
	uint32_t length = 0;
	const ListParseNode *current = list;
	while (current != nullptr)
	{
		++length;
		current = current->GetNextNode();
	}
	return length;
}


Token::TokenType GetPrimitiveType(const Token &token)
{
	// Assumes that the token is a literal value.
	switch (token.GetTokenType())
	{
		case Token::CONST_BOOL:
			return Token::KEY_BOOL;
		case Token::CONST_CHAR:
			return Token::KEY_CHAR;
		case Token::CONST_INT:
			return Token::KEY_INT;
		case Token::CONST_UINT:
			return Token::KEY_UINT;
		case Token::CONST_LONG:
			return Token::KEY_LONG;
		case Token::CONST_ULONG:
			return Token::KEY_ULONG;
		case Token::CONST_FLOAT:
			return Token::KEY_FLOAT;
		case Token::CONST_DOUBLE:
			return Token::KEY_DOUBLE;
		default:
			break;
	}
	return Token::INVALID;
}


bool AreCompatiblePointerTypes(const TypeDescriptor &typeA, const TypeDescriptor &typeB)
{
	if (!typeA.IsPointerLikeType() || !typeB.IsPointerLikeType())
	{
		return false;
	}
	if (typeA.IsImplicitlyConvertiblePointerType() || typeB.IsImplicitlyConvertiblePointerType())
	{
		return true;
	}

	// Only the const of the pointees themselves is ignored. Deeper levels must match exactly, so
	// compare in both directions, since IsSameTypeAllowingAddedConst lets the destination add
	// const.
	TypeDescriptor pointeeA = typeA.GetDereferencedType();
	TypeDescriptor pointeeB = typeB.GetDereferencedType();
	pointeeA.ClearConst();
	pointeeB.ClearConst();
	return IsSameTypeAllowingAddedConst(pointeeA, pointeeB) && IsSameTypeAllowingAddedConst(pointeeB, pointeeA);
}


bool AreComparableTypes(const TypeDescriptor &typeA, const TypeDescriptor &typeB)
{
	return
		AreCompatiblePointerTypes(typeA, typeB) ||
		(typeA.IsNumericType() && typeB.IsNumericType()) ||
		(typeA.IsBooleanType() && typeB.IsBooleanType());
}


bool AreConvertibleTypes(const TypeDescriptor &fromType, const TypeDescriptor &toType)
{
	// Unlike a comparison, an explicit conversion may change the type that a pointer points to.
	return
		(fromType.IsPointerLikeType() && toType.IsPointerLikeType()) ||
		AreComparableTypes(fromType, toType) ||
		(fromType.IsValueType() &&
		 toType.IsValueType() &&
		 (fromType.GetTypeSpecifier()->GetDefinition() != nullptr) &&
		 (toType.GetTypeSpecifier()->GetDefinition() != nullptr) &&
		 (fromType.GetTypeSpecifier()->GetDefinition() == toType.GetTypeSpecifier()->GetDefinition()));
}


bool IsSameTypeAllowingAddedConst(const TypeDescriptor &fromType, const TypeDescriptor &toType)
{
	if (fromType.IsConst() && !toType.IsConst())
	{
		return false;
	}
	else if (fromType.IsPointerLikeType() && toType.IsPointerLikeType())
	{
		if (fromType.IsArrayType() && toType.IsArrayType())
		{
			const uint32_t fromLength = fromType.GetLengthExpressionList()->GetTypeAndValue().GetUIntValue();
			const uint32_t toLength = toType.GetLengthExpressionList()->GetTypeAndValue().GetUIntValue();
			if (fromLength != toLength)
			{
				return false;
			}
		}
		const TypeDescriptor fromInnerType = fromType.GetDereferencedType();
		const TypeDescriptor toInnerType = toType.GetDereferencedType();
		return IsSameTypeAllowingAddedConst(fromInnerType, toInnerType);
	}
	else if (fromType.IsValueType() && toType.IsValueType())
	{
		return
			(fromType.GetPrimitiveType() == toType.GetPrimitiveType()) &&
			(fromType.GetTypeSpecifier()->GetDefinition() == toType.GetTypeSpecifier()->GetDefinition());
	}
	return false;
}


bool AreAssignableTypes(const TypeDescriptor &fromType, const TypeDescriptor &toType)
{
	if (!toType.IsAssignable())
	{
		return false;
	}
	if (fromType.IsPointerLikeType() && toType.IsPointerLikeType())
	{
		if (fromType.IsNullType())
		{
			return true;
		}
		else if (fromType.IsVoidPointerType() || toType.IsVoidPointerType())
		{
			// Conversions to and from void pointers may add const to the pointee, but not remove it.
			return !fromType.GetDereferencedType().IsConst() || toType.GetDereferencedType().IsConst();
		}
		else
		{
			const TypeDescriptor fromInnerType = fromType.GetDereferencedType();
			const TypeDescriptor toInnerType = toType.GetDereferencedType();
			return IsSameTypeAllowingAddedConst(fromInnerType, toInnerType);
		}
	}
	else if (fromType.IsValueType() && toType.IsValueType())
	{
		return AreConvertibleTypes(fromType, toType);
	}
	return false;
}


bool IsLossyConversion(Token::TokenType fromType, Token::TokenType toType)
{
	switch (toType)
	{
		case Token::KEY_CHAR:
			switch (fromType)
			{
				case Token::KEY_CHAR:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_UCHAR:
			switch (fromType)
			{
				case Token::KEY_UCHAR:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_SHORT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_UCHAR:
				case Token::KEY_SHORT:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_USHORT:
			switch (fromType)
			{
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_INT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_UCHAR:
				case Token::KEY_SHORT:
				case Token::KEY_USHORT:
				case Token::KEY_INT:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_UINT:
			switch (fromType)
			{
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return false;
				default:
					return true;
			}
			break;

		case Token::KEY_LONG:
			switch (fromType)
			{
				case Token::KEY_ULONG:
				case Token::KEY_FLOAT:
				case Token::KEY_DOUBLE:
					return true;
				default:
					return false;
			}
			break;

		case Token::KEY_ULONG:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
				case Token::KEY_LONG:
				case Token::KEY_FLOAT:
				case Token::KEY_DOUBLE:
					return true;
				default:
					return false;
			}
			break;
		case Token::KEY_FLOAT:
			switch (fromType)
			{
				case Token::KEY_INT:
				case Token::KEY_UINT:
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
				case Token::KEY_DOUBLE:
					return true;
				default:
					return false;
			}
			break;

		case Token::KEY_DOUBLE:
			switch (fromType)
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					return true;
				default:
					return false;
			}
			break;

		default:
			break;
	}
	return false;
}


bool IsLossyConversion(const Value &value, Token::TokenType fromType, Token::TokenType toType)
{
	switch (toType)
	{
		case Token::KEY_CHAR:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<int8_t>(value.mInt);
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<int8_t>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<int8_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<int8_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<int8_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<int8_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_UCHAR:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<uint8_t>(value.mInt);
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<uint8_t>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<uint8_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<uint8_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<uint8_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<uint8_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_SHORT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<int16_t>(value.mInt);
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<int16_t>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<int16_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<int16_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<int16_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<int16_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_USHORT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<uint16_t>(value.mInt);
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<uint16_t>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<uint16_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<uint16_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<uint16_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<uint16_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_INT:
			switch (fromType)
			{
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<int32_t>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<int32_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<int32_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<int32_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<int32_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_UINT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<uint32_t>(value.mInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<uint32_t>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<uint32_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<uint32_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<uint32_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_LONG:
			switch (fromType)
			{
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<int64_t>(value.mULong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<int64_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<int64_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_ULONG:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<uint64_t>(value.mInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<uint64_t>(value.mLong);
				case Token::KEY_FLOAT:
					return !IsExactlyRepresentable<uint64_t>(value.mFloat);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<uint64_t>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_FLOAT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					return !IsExactlyRepresentable<float>(value.mInt);
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					return !IsExactlyRepresentable<float>(value.mUInt);
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<float>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<float>(value.mULong);
				case Token::KEY_DOUBLE:
					return !IsExactlyRepresentable<float>(value.mDouble);
				default:
					break;
			}
			break;

		case Token::KEY_DOUBLE:
			switch (fromType)
			{
				case Token::KEY_LONG:
					return !IsExactlyRepresentable<double>(value.mLong);
				case Token::KEY_ULONG:
					return !IsExactlyRepresentable<double>(value.mULong);
				default:
					break;
			}
			break;

		default:
			break;
	}
	return false;
}


bool IsLossyConversion(const TypeAndValue &fromTav, const TypeDescriptor &toType)
{
	const TypeDescriptor &fromType = fromTav.GetTypeDescriptor();
	if (fromType.IsNumericType() && toType.IsNumericType())
	{
		if (fromTav.IsValueDefined())
		{
			return IsLossyConversion(fromTav.GetValue(), fromType.GetPrimitiveType(), toType.GetPrimitiveType());
		}
		else
		{
			return IsLossyConversion(fromType.GetPrimitiveType(), toType.GetPrimitiveType());
		}
	}
	return false;
}


TypeDescriptor PromoteType(const TypeDescriptor &type)
{
	// Follows C's integer promotions. Types narrower than int promote to int, since int can represent
	// all of their values. Narrow values are held sign or zero extended in 32-bit stack slots, so the
	// promotion never requires a conversion instruction.
	const Token::TokenType t = type.GetPrimitiveType();
	TypeDescriptor result = TypeDescriptor::GetIntType();

	if (type.IsPointerLikeType())
	{
		result = type;
		result.DecayToPointer();
		result.ClearLValue();
	}
	else if (t == Token::KEY_FLOAT)
	{
		result = TypeDescriptor::GetFloatType();
	}
	else if (t == Token::KEY_DOUBLE)
	{
		result = TypeDescriptor::GetDoubleType();
	}
	else if (t == Token::KEY_LONG)
	{
		result = TypeDescriptor::GetLongType();
	}
	else if (t == Token::KEY_ULONG)
	{
		result = TypeDescriptor::GetULongType();
	}
	else if (t == Token::KEY_UINT)
	{
		result = TypeDescriptor::GetUIntType();
	}
	else if (INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(t))
	{
		result = TypeDescriptor::GetIntType();
	}
	else if (t == Token::KEY_BOOL)
	{
		result = TypeDescriptor::GetBoolType();
	}

	return result;
}


TypeDescriptor CombineOperandTypes(const TypeDescriptor &typeA, const TypeDescriptor &typeB)
{
 	const Token::TokenType a = typeA.GetPrimitiveType();
	const Token::TokenType b = typeB.GetPrimitiveType();
	TypeDescriptor result = TypeDescriptor::GetIntType();

	if (typeA.IsPointerLikeType())
	{
		result = typeA;
		result.DecayToPointer();
		result.ClearLValue();
	}
	else if (typeB.IsPointerLikeType())
	{
		result = typeB;
		result.DecayToPointer();
		result.ClearLValue();
	}
	else if ((a == Token::KEY_DOUBLE) || (b == Token::KEY_DOUBLE))
	{
		result = TypeDescriptor::GetDoubleType();
	}
	else if ((a == Token::KEY_FLOAT) || (b == Token::KEY_FLOAT))
	{
		result = TypeDescriptor::GetFloatType();
	}
	else if (INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(a) ||
	         INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(b))
	{
		// Follows C's usual arithmetic conversions. After promotion, the wider type wins. When both
		// types have the same width, the unsigned type wins. Mixing a possibly negative signed operand
		// with an unsigned result type is rejected by the validation pass.
		const Token::TokenType pa = PromoteType(typeA).GetPrimitiveType();
		const Token::TokenType pb = PromoteType(typeB).GetPrimitiveType();
		if ((pa == Token::KEY_ULONG) || (pb == Token::KEY_ULONG))
		{
			result = TypeDescriptor::GetULongType();
		}
		else if ((pa == Token::KEY_LONG) || (pb == Token::KEY_LONG))
		{
			result = TypeDescriptor::GetLongType();
		}
		else if ((pa == Token::KEY_UINT) || (pb == Token::KEY_UINT))
		{
			result = TypeDescriptor::GetUIntType();
		}
		else
		{
			result = TypeDescriptor::GetIntType();
		}
	}
	else if ((a == Token::KEY_BOOL) || (b == Token::KEY_BOOL))
	{
		result = TypeDescriptor::GetBoolType();
	}
	else if (AreConvertibleTypes(typeA, typeB))
	{
		result = typeA;
	}

	return result;
}


bool MayConvertNegativeToUnsigned(const TypeAndValue &operandTav, const TypeDescriptor &operationType)
{
	const TypeDescriptor &operandType = operandTav.GetTypeDescriptor();
	const Token::TokenType operationPrimitiveType = operationType.GetPrimitiveType();
	return
		!operationType.IsPointerLikeType() &&
		((operationPrimitiveType == Token::KEY_UINT) || (operationPrimitiveType == Token::KEY_ULONG)) &&
		!operandType.IsPointerLikeType() &&
		SIGNED_INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(operandType.GetPrimitiveType()) &&
		!(operandTav.IsValueDefined() && (operandTav.AsLongValue() >= 0));
}


Value CastValue(const Value &value, Token::TokenType fromType, Token::TokenType toType)
{
	Value resultValue;

	switch (toType)
	{
		case Token::KEY_BOOL:
			switch (fromType)
			{
				case Token::KEY_BOOL:
					resultValue.mBool = static_cast<bool>(value.mBool);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_CHAR:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mInt = static_cast<int8_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mInt = static_cast<int8_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mInt = static_cast<int8_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mInt = static_cast<int8_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mInt = static_cast<int8_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mInt = static_cast<int8_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_UCHAR:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mUInt = static_cast<uint8_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mUInt = static_cast<uint8_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mUInt = static_cast<uint8_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mUInt = static_cast<uint8_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mUInt = static_cast<uint8_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mUInt = static_cast<uint8_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_SHORT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mInt = static_cast<int16_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mInt = static_cast<int16_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mInt = static_cast<int16_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mInt = static_cast<int16_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mInt = static_cast<int16_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mInt = static_cast<int16_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_USHORT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mUInt = static_cast<uint16_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mUInt = static_cast<uint16_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mUInt = static_cast<uint16_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mUInt = static_cast<uint16_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mUInt = static_cast<uint16_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mUInt = static_cast<uint16_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_INT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mInt = static_cast<int32_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mInt = static_cast<int32_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mInt = static_cast<int32_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mInt = static_cast<int32_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mInt = static_cast<int32_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mInt = static_cast<int32_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_UINT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mUInt = static_cast<uint32_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mUInt = static_cast<uint32_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mUInt = static_cast<uint32_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mUInt = static_cast<uint32_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mUInt = static_cast<uint32_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mUInt = static_cast<uint32_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_LONG:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mLong = static_cast<int64_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mLong = static_cast<int64_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mLong = static_cast<int64_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mLong = static_cast<int64_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mLong = static_cast<int64_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mLong = static_cast<int64_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_ULONG:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mULong = static_cast<uint64_t>(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mULong = static_cast<uint64_t>(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mULong = static_cast<uint64_t>(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mULong = static_cast<uint64_t>(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mULong = static_cast<uint64_t>(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mULong = static_cast<uint64_t>(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_FLOAT:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mFloat = float(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mFloat = float(value.mUInt);
					break;
				case Token::KEY_LONG:
					resultValue.mFloat = float(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mFloat = float(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mFloat = float(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mFloat = float(value.mDouble);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_DOUBLE:
			switch (fromType)
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					resultValue.mDouble = double(value.mInt);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					resultValue.mDouble = double(value.mUInt);
					break;
				case Token::KEY_LONG:
				case Token::CONST_LONG:
					resultValue.mDouble = double(value.mLong);
					break;
				case Token::KEY_ULONG:
					resultValue.mDouble = double(value.mULong);
					break;
				case Token::KEY_FLOAT:
					resultValue.mDouble = double(value.mFloat);
					break;
				case Token::KEY_DOUBLE:
					resultValue.mDouble = double(value.mDouble);
					break;
				default:
					break;
			}
			break;

		default:
			break;
	}

	return resultValue;
}


Value CastValue(const Token &fromValue, Token::TokenType toType)
{
	// This function assumes that it is only called for tokens that are constant literals.
	return CastValue(fromValue.GetValue(), GetPrimitiveType(fromValue), toType);
}


Value CastValue(const TypeAndValue &fromTav, const TypeDescriptor &toType)
{
	// This function assumes that it is only called for valid casts on defined values.
	return CastValue(fromTav.GetValue(), fromTav.GetTypeDescriptor().GetPrimitiveType(), toType.GetPrimitiveType());
}


bool IsNegativeIntegerConstant(const Token &token)
{
	return
		SIGNED_INTEGER_CONSTANTS_TYPESET.Contains(token.GetTokenType()) &&
		(CastValue(token, Token::KEY_LONG).mLong < 0);
}

}
