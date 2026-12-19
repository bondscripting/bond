#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/systems/math.h"
#include "bond/types/opcodes.h"

namespace Bond
{

bool Symbol::IsTypeDefinition() const
{
	SymbolType type = GetSymbolType();
	return (type == TYPE_ENUM) || (type == TYPE_STRUCT);
}


void Symbol::SetParentSymbol(Symbol *parent)
{
	mParentSymbol = parent;
}


Symbol *Symbol::FindSymbol(const StringView &name)
{
	Symbol *symbol = mSymbolList;

	while ((symbol != nullptr) && !symbol->Matches(name))
	{
		symbol = symbol->mNextSymbol;
	}

	return (symbol != nullptr) ? symbol->Resolve() : nullptr;
}


const Symbol *Symbol::FindSymbol(const StringView &name) const
{
	const Symbol *symbol = mSymbolList;

	while ((symbol != nullptr) && !symbol->Matches(name))
	{
		symbol = symbol->mNextSymbol;
	}

	return (symbol != nullptr) ? symbol->Resolve() : nullptr;
}


Symbol *Symbol::FindSymbol(const QualifiedIdentifier *identifier)
{
	bool isAmbiguous = false;
	return FindSymbol(identifier, isAmbiguous);
}


const Symbol *Symbol::FindSymbol(const QualifiedIdentifier *identifier) const
{
	bool isAmbiguous = false;
	return FindSymbol(identifier, isAmbiguous);
}


Symbol *Symbol::FindSymbol(const QualifiedIdentifier *identifier, bool &isAmbiguous)
{
	Symbol *symbol = nullptr;

	for (Symbol *scope = this; (scope != nullptr) && (symbol == nullptr) && !isAmbiguous; scope = scope->mParentSymbol)
	{
		symbol = scope->FindQualifiedSymbol(identifier, this, isAmbiguous);
	}

	return symbol;
}


const Symbol *Symbol::FindSymbol(const QualifiedIdentifier *identifier, bool &isAmbiguous) const
{
	const Symbol *symbol = nullptr;

	for (const Symbol *scope = this; (scope != nullptr) && (symbol == nullptr) && !isAmbiguous; scope = scope->mParentSymbol)
	{
		symbol = scope->FindQualifiedSymbol(identifier, this, isAmbiguous);
	}

	return symbol;
}


Symbol *Symbol::FindQualifiedSymbol(const QualifiedIdentifier *identifier, Symbol *origin, bool &isAmbiguous)
{
	Symbol *symbol = nullptr;

	if (identifier->IsTerminal())
	{
		symbol = FindScopeMember(identifier->GetName()->GetText(), origin, isAmbiguous);
	}
	else if (GetSymbolType() == TYPE_NAMESPACE)
	{
		Symbol *nextScope = FindScopeMember(identifier->GetName()->GetText(), origin, isAmbiguous);
		if (nextScope != nullptr)
		{
			if (isAmbiguous)
			{
				// The first segment itself is ambiguous; don't compound it by descending further.
				symbol = nextScope;
			}
			else
			{
				// Qualified lookup into nextScope only sees its own members, so it is also the origin.
				const QualifiedIdentifier *nextIdentifier = identifier->GetNextIdentifier();
				symbol = nextScope->FindQualifiedSymbol(nextIdentifier, nextScope, isAmbiguous);
			}
		}
	}

	return symbol;
}


const Symbol *Symbol::FindQualifiedSymbol(const QualifiedIdentifier *identifier, const Symbol *origin, bool &isAmbiguous) const
{
	const Symbol *symbol = nullptr;

	if (identifier->IsTerminal())
	{
		symbol = FindScopeMember(identifier->GetName()->GetText(), origin, isAmbiguous);
	}
	else if (GetSymbolType() == TYPE_NAMESPACE)
	{
		const Symbol *nextScope = FindScopeMember(identifier->GetName()->GetText(), origin, isAmbiguous);
		if (nextScope != nullptr)
		{
			if (isAmbiguous)
			{
				// The first segment itself is ambiguous; don't compound it by descending further.
				symbol = nextScope;
			}
			else
			{
				// Qualified lookup into nextScope only sees its own members, so it is also the origin.
				const QualifiedIdentifier *nextIdentifier = identifier->GetNextIdentifier();
				symbol = nextScope->FindQualifiedSymbol(nextIdentifier, nextScope, isAmbiguous);
			}
		}
	}

	return symbol;
}


Symbol *Symbol::FindScopeMember(const StringView &name, Symbol *origin, bool &isAmbiguous)
{
	Symbol *symbol = FindSymbol(name);

	// As in C++, a using-directive makes the opened namespace's members visible as though they were
	// members of the nearest namespace enclosing both the directive and the opened namespace. Gather
	// the directives between the lookup's origin and this scope whose enclosing namespace is this one.
	if (GetSymbolType() == TYPE_NAMESPACE)
	{
		for (Symbol *scope = origin; (scope != nullptr) && (scope != this) && !isAmbiguous; scope = scope->mParentSymbol)
		{
			for (UsingDirective *usingDirective = scope->GetUsingDirectiveList();
				(usingDirective != nullptr) && !isAmbiguous;
				usingDirective = usingDirective->GetNextUsingDirective())
			{
				if (usingDirective->GetEnclosingNamespace() == this)
				{
					Symbol *candidate = usingDirective->GetNamespace()->FindSymbol(name);
					if (candidate != nullptr)
					{
						if (symbol == nullptr)
						{
							symbol = candidate;
						}
						else if (candidate != symbol)
						{
							isAmbiguous = true;
						}
					}
				}
			}
		}
	}

	return symbol;
}


const Symbol *Symbol::FindScopeMember(const StringView &name, const Symbol *origin, bool &isAmbiguous) const
{
	const Symbol *symbol = FindSymbol(name);

	if (GetSymbolType() == TYPE_NAMESPACE)
	{
		for (const Symbol *scope = origin; (scope != nullptr) && (scope != this) && !isAmbiguous; scope = scope->mParentSymbol)
		{
			for (const UsingDirective *usingDirective = scope->GetUsingDirectiveList();
				(usingDirective != nullptr) && !isAmbiguous;
				usingDirective = usingDirective->GetNextUsingDirective())
			{
				if (usingDirective->GetEnclosingNamespace() == this)
				{
					const Symbol *candidate = usingDirective->GetNamespace()->FindSymbol(name);
					if (candidate != nullptr)
					{
						if (symbol == nullptr)
						{
							symbol = candidate;
						}
						else if (candidate != symbol)
						{
							isAmbiguous = true;
						}
					}
				}
			}
		}
	}

	return symbol;
}


void Symbol::InsertSymbol(Symbol *symbol)
{
	symbol->SetParentSymbol(this);
	symbol->mNextSymbol = mSymbolList;
	mSymbolList = symbol;
}


bool Symbol::Matches(const StringView &name) const
{
	const Token *n = GetName();
	return !IsAnonymous() && (n->GetText() == name);
}


const Token *TypeDescriptor::GetContextToken() const
{
	if (mTypeSpecifier != nullptr)
	{
		return mTypeSpecifier->GetContextToken();
	}
	if (mInnerType != nullptr)
	{
		return mInnerType->GetContextToken();
	}
	return nullptr;
}


void TypeDescriptor::ConvertToArray(Expression *expressionList)
{
	const uint32_t constFlag = mFlags & FLAG_CONST;
	mFlags = ((mFlags | FLAG_ADDRESSABLE) << INNER_TYPE_SHIFT) | FLAG_ARRAY | constFlag;
	mLengthExpressionList = expressionList;
}


void TypeDescriptor::DecayToPointer()
{
	if (IsArrayType())
	{
		mFlags = (mFlags << INNER_TYPE_SHIFT) | FLAG_POINTER | FLAG_CONST;
	}
}


TypeDescriptor TypeDescriptor::GetDereferencedType() const
{
	TypeDescriptor typeDescriptor;

	if (IsArrayType())
	{
		Expression *nextLength = NextNode(mLengthExpressionList);
		if (nextLength != nullptr)
		{
			typeDescriptor = *this;
			typeDescriptor.mLengthExpressionList = nextLength;
		}
		else if (HasFlattenedInnerType())
		{
			typeDescriptor = *this;
			typeDescriptor.mFlags = mFlags >> INNER_TYPE_SHIFT;
			typeDescriptor.mLengthExpressionList = nullptr;
		}
		else
		{
			typeDescriptor = *mInnerType;
		}
	}
	else if (IsPointerType())
	{
		if (HasFlattenedInnerType())
		{
			typeDescriptor = *this;
			typeDescriptor.mFlags = mFlags >> INNER_TYPE_SHIFT;
			if (typeDescriptor.IsArrayType())
			{
				typeDescriptor = typeDescriptor.GetDereferencedType();
			}
		}
		else
		{
			typeDescriptor = *mInnerType;
		}
	}

	return typeDescriptor;
}


TypeDescriptor TypeDescriptor::GetArrayElementType() const
{
	TypeDescriptor typeDescriptor;

	if (IsArrayType())
	{
		if (HasFlattenedInnerType())
		{
			typeDescriptor = *this;
			typeDescriptor.mFlags = mFlags >> INNER_TYPE_SHIFT;
			typeDescriptor.mLengthExpressionList = nullptr;
		}
		else
		{
			typeDescriptor = *mInnerType;
		}
	}
	return typeDescriptor;
}


TypeDescriptor TypeDescriptor::GetUndecayedArrayType() const
{
	TypeDescriptor typeDescriptor = *this;
	if (IsDecayedArrayType())
	{
		typeDescriptor.mFlags = mFlags >> INNER_TYPE_SHIFT;
	}
	return typeDescriptor;
}


bool TypeDescriptor::IsResolved() const
{
	const Expression *lengthExpressionList = mLengthExpressionList;
	while (lengthExpressionList != nullptr)
	{
		if (!lengthExpressionList->GetTypeAndValue().IsValueDefined())
		{
			return false;
		}
		lengthExpressionList = NextNode(lengthExpressionList);
	}
	return
		(((mInnerType == nullptr) || mInnerType->IsResolved()) &&
		 ((mTypeSpecifier == nullptr) || (mTypeSpecifier->IsResolved())));
}


bool TypeDescriptor::HasUndefinedTypeName() const
{
	if ((mTypeSpecifier != nullptr) &&
	    (mTypeSpecifier->GetIdentifier() != nullptr) &&
	    (mTypeSpecifier->GetDefinition() == nullptr))
	{
		return true;
	}
	return (mInnerType != nullptr) && mInnerType->HasUndefinedTypeName();
}


bool TypeDescriptor::IsInstantiable() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsInstantiable();
	}
	else if (IsArrayType())
	{
		const TypeDescriptor elementType = GetDereferencedType();
		return elementType.IsInstantiable();
	}
	return true;
}


uint32_t TypeDescriptor::GetStackSize(PointerSize pointerSize) const
{
	if (IsPointerLikeType())
	{
		return BOND_SLOT_SIZE;
	}
	else
	{
		return AlignUp(GetSize(pointerSize), uint32_t(BOND_SLOT_SIZE));
	}
}


uint32_t TypeDescriptor::GetSize(PointerSize pointerSize) const
{
	if (IsValueType())
	{
		return mTypeSpecifier->GetSize(pointerSize);
	}
	else if (IsPointerType())
	{
		return GetPointerSizeInBytes(pointerSize);
	}
	else if (IsArrayType())
	{
		const TypeDescriptor elementType = GetDereferencedType();
		const uint32_t elementSize = elementType.GetSize(pointerSize);
		const uint32_t arraySize = mLengthExpressionList->GetTypeAndValue().GetUIntValue();
		const uint32_t size = arraySize * elementSize;
		return size;
	}
	return 0;
}


uint32_t TypeDescriptor::GetAlignment(PointerSize pointerSize) const
{
	if (IsValueType())
	{
		return mTypeSpecifier->GetAlignment();
	}
	else if (IsPointerType())
	{
		return GetSize(pointerSize);
	}
	else if (IsArrayType())
	{
		const TypeDescriptor elementType = GetArrayElementType();
		return elementType.GetAlignment(pointerSize);
	}
	return 0;
}


SignatureType TypeDescriptor::GetSignatureType() const
{
	if (IsPointerType())
	{
		return SIG_POINTER;
	}
	else if (IsArrayType())
	{
		return SIG_AGGREGATE;
	}
	return mTypeSpecifier->GetSignatureType();
}


Token::TokenType TypeDescriptor::GetPrimitiveType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->GetPrimitiveType();
	}
	return Token::INVALID;
}


bool TypeDescriptor::IsBooleanType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsBooleanType();
	}
	return false;
}


bool TypeDescriptor::IsCharType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsCharType();
	}
	return false;
}


bool TypeDescriptor::IsIntegerType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsIntegerType();
	}
	return false;
}


bool TypeDescriptor::IsLeast32IntegerType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsLeast32IntegerType();
	}
	return false;
}


bool TypeDescriptor::IsMost32IntegerType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsMost32IntegerType();
	}
	return false;
}


bool TypeDescriptor::IsNumericType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsNumericType();
	}
	return false;
}


bool TypeDescriptor::IsVoidType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsVoidType();
	}
	return false;
}


bool TypeDescriptor::IsVoidPointerType() const
{
	if (IsPointerType())
	{
		const TypeDescriptor pointeeType = GetDereferencedType();
		return pointeeType.IsVoidType();
	}
	return false;
}


bool TypeDescriptor::IsStructType() const
{
	if (IsValueType())
	{
		return mTypeSpecifier->IsStructType();
	}
	return false;
}


bool TypeDescriptor::IsStringType() const
{
	if (IsPointerLikeType())
	{
		TypeDescriptor typeDescriptor = GetDereferencedType();
		return typeDescriptor.IsCharType();
	}
	return false;
}


TypeDescriptor TypeDescriptor::GetVoidType()
{
	return TypeDescriptor(&VOID_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetBoolType()
{
	return TypeDescriptor(&BOOL_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetCharType()
{
	return TypeDescriptor(&CHAR_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetIntType()
{
	return TypeDescriptor(&INT_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetUIntType()
{
	return TypeDescriptor(&UINT_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetLongType()
{
	return TypeDescriptor(&LONG_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetULongType()
{
	return TypeDescriptor(&ULONG_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetFloatType()
{
	return TypeDescriptor(&FLOAT_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetDoubleType()
{
	return TypeDescriptor(&DOUBLE_TYPE_SPECIFIER, FLAG_VALUE);
}


TypeDescriptor TypeDescriptor::GetStringType()
{
	return GetPointerToConstType(&CHAR_TYPE_SPECIFIER);
}


TypeDescriptor TypeDescriptor::GetVoidPointerType()
{
	return GetPointerToConstType(&VOID_TYPE_SPECIFIER);
}


TypeDescriptor TypeDescriptor::GetPointerType(const TypeSpecifier *specifier)
{
	return TypeDescriptor(specifier, ((FLAG_VALUE | FLAG_ADDRESSABLE) << INNER_TYPE_SHIFT) | FLAG_POINTER);
}


TypeDescriptor TypeDescriptor::GetPointerToConstType(const TypeSpecifier *specifier)
{
	return TypeDescriptor(specifier, ((FLAG_VALUE | FLAG_CONST | FLAG_ADDRESSABLE) << INNER_TYPE_SHIFT) | FLAG_POINTER);
}


TypeDescriptor TypeDescriptor::GetNullType()
{
	return TypeDescriptor(nullptr, FLAG_NULL);
}


const Token *TypeSpecifier::GetContextToken() const
{
	if (mPrimitiveType != nullptr)
	{
		return mPrimitiveType;
	}
	if (mIdentifier != nullptr)
	{
		return mIdentifier->GetContextToken();
	}
	return nullptr;
}


bool TypeSpecifier::IsResolved() const
{
	return (mDefinition == nullptr) || (mDefinition->IsResolved());
}


bool TypeSpecifier::IsInstantiable() const
{
	const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(mDefinition);
	if (structDeclaration != nullptr)
	{
		return structDeclaration->IsInstantiable();
	}
	return true;
}


uint32_t TypeSpecifier::GetSize(PointerSize pointerSize) const
{
	switch (GetPrimitiveType())
	{
		case Token::KEY_VOID:
			return BOND_VOID_SIZE;
		case Token::KEY_BOOL:
			return BOND_BOOL_SIZE;
		case Token::KEY_CHAR:
			return BOND_CHAR_SIZE;
		case Token::KEY_UCHAR:
			return BOND_UCHAR_SIZE;
		case Token::KEY_SHORT:
			return BOND_SHORT_SIZE;
		case Token::KEY_USHORT:
			return BOND_USHORT_SIZE;
		case Token::KEY_INT:
			return BOND_INT_SIZE;
		case Token::KEY_UINT:
			return BOND_UINT_SIZE;
		case Token::KEY_LONG:
			return BOND_LONG_SIZE;
		case Token::KEY_ULONG:
			return BOND_ULONG_SIZE;
		case Token::KEY_FLOAT:
			return BOND_FLOAT_SIZE;
		case Token::KEY_DOUBLE:
			return BOND_DOUBLE_SIZE;

		default:
		{
			const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(mDefinition);
			if (structDeclaration != nullptr)
			{
				return structDeclaration->GetSize();
			}
		}
	}
	return 0;
}


uint32_t TypeSpecifier::GetAlignment() const
{
	switch (GetPrimitiveType())
	{
		case Token::KEY_VOID:
			return BOND_VOID_SIZE;
		case Token::KEY_BOOL:
			return BOND_BOOL_SIZE;
		case Token::KEY_CHAR:
			return BOND_CHAR_SIZE;
		case Token::KEY_UCHAR:
			return BOND_UCHAR_SIZE;
		case Token::KEY_SHORT:
			return BOND_SHORT_SIZE;
		case Token::KEY_USHORT:
			return BOND_USHORT_SIZE;
		case Token::KEY_INT:
			return BOND_INT_SIZE;
		case Token::KEY_UINT:
			return BOND_UINT_SIZE;
		case Token::KEY_LONG:
			return BOND_LONG_SIZE;
		case Token::KEY_ULONG:
			return BOND_ULONG_SIZE;
		case Token::KEY_FLOAT:
			return BOND_FLOAT_SIZE;
		case Token::KEY_DOUBLE:
			return BOND_DOUBLE_SIZE;

		default:
		{
			const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(mDefinition);
			if (structDeclaration != nullptr)
			{
				return structDeclaration->GetAlignment();
			}
		}
	}
	return 0;
}


SignatureType TypeSpecifier::GetSignatureType() const
{
	switch (GetPrimitiveType())
	{
		case Token::KEY_BOOL:
			return SIG_BOOL;
		case Token::KEY_CHAR:
			return SIG_CHAR;
		case Token::KEY_UCHAR:
			return SIG_UCHAR;
		case Token::KEY_SHORT:
			return SIG_SHORT;
		case Token::KEY_USHORT:
			return SIG_USHORT;
		case Token::KEY_INT:
			return SIG_INT;
		case Token::KEY_UINT:
			return SIG_UINT;
		case Token::KEY_LONG:
			return SIG_LONG;
		case Token::KEY_ULONG:
			return SIG_ULONG;
		case Token::KEY_FLOAT:
			return SIG_FLOAT;
		case Token::KEY_DOUBLE:
			return SIG_DOUBLE;

		default:
		{
			const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(mDefinition);
			if (structDeclaration != nullptr)
			{
				return SIG_AGGREGATE;
			}
		}
	}
	return SIG_VOID;
}


Token::TokenType TypeSpecifier::GetPrimitiveType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return primitiveType->GetTokenType();
	}
	return Token::INVALID;
}


bool TypeSpecifier::IsBooleanType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return BOOLEAN_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsCharType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return CHAR_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsIntegerType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsLeast32IntegerType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return LEAST32_INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsMost32IntegerType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return MOST32_INTEGER_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsNumericType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return NUMERIC_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


bool TypeSpecifier::IsVoidType() const
{
	const Token *primitiveType = GetResolvedPrimitiveTypeToken();
	if (primitiveType != nullptr)
	{
		return VOID_TYPE_SPECIFIERS_TYPESET.Contains(primitiveType->GetTokenType());
	}
	return false;
}


const Token *TypeSpecifier::GetResolvedPrimitiveTypeToken() const
{
	if (mPrimitiveType != nullptr)
	{
		return mPrimitiveType;
	}
	const EnumDeclaration *enumDeclaration = CastNode<EnumDeclaration>(mDefinition);
	if (enumDeclaration != nullptr)
	{
		return enumDeclaration->GetTypeDescriptor().GetTypeSpecifier()->GetPrimitiveTypeToken();
	}
	return nullptr;
}


bool TypeSpecifier::IsStructType() const
{
	return GetSignatureType() == SIG_AGGREGATE;
}


bool StructDeclaration::IsResolved() const
{
	return (mSize > 0) || !IsInstantiable();
}


const Token *Initializer::GetContextToken() const
{
	if (mExpression != nullptr)
	{
		return mExpression->GetContextToken();
	}
	else if (mOpenBrace != nullptr)
	{
		return mOpenBrace;
	}
	else if (mInitializerList != nullptr)
	{
		return mInitializerList->GetContextToken();
	}
	return nullptr;
}


bool Initializer::IsResolved() const
{
	if (mExpression != nullptr)
	{
		return mExpression->GetTypeAndValue().IsResolved();
	}
	else
	{
		const Initializer *initializer = mInitializerList;
		while (initializer != nullptr)
		{
			if (!initializer->IsResolved())
			{
				return false;
			}
			initializer = NextNode(initializer);
		}
	}

	return true;
}


void CompoundStatement::AddUsingDirective(UsingDirective *usingDirective)
{
	usingDirective->SetNextUsingDirective(mUsingDirectiveList);
	mUsingDirectiveList = usingDirective;
}


void SwitchSection::AddUsingDirective(UsingDirective *usingDirective)
{
	usingDirective->SetNextUsingDirective(mUsingDirectiveList);
	mUsingDirectiveList = usingDirective;
}


void ForStatement::AddUsingDirective(UsingDirective *usingDirective)
{
	usingDirective->SetNextUsingDirective(mUsingDirectiveList);
	mUsingDirectiveList = usingDirective;
}


UsingDeclaration::UsingDeclaration(QualifiedIdentifier *identifier):
	mIdentifier(identifier),
	mNameToken(nullptr),
	mTarget(nullptr)
{
	// The name introduced into local scope is the last segment of the qualified identifier.
	const QualifiedIdentifier *segment = identifier;
	while (!segment->IsTerminal())
	{
		segment = segment->GetNextIdentifier();
	}
	mNameToken = segment->GetName();
}



const TypeSpecifier VOID_TYPE_SPECIFIER(&VOID_TOKEN);
const TypeSpecifier BOOL_TYPE_SPECIFIER(&BOOL_TOKEN);
const TypeSpecifier CHAR_TYPE_SPECIFIER(&CHAR_TOKEN);
const TypeSpecifier INT_TYPE_SPECIFIER(&INT_TOKEN);
const TypeSpecifier UINT_TYPE_SPECIFIER(&UINT_TOKEN);
const TypeSpecifier LONG_TYPE_SPECIFIER(&LONG_TOKEN);
const TypeSpecifier ULONG_TYPE_SPECIFIER(&ULONG_TOKEN);
const TypeSpecifier FLOAT_TYPE_SPECIFIER(&FLOAT_TOKEN);
const TypeSpecifier DOUBLE_TYPE_SPECIFIER(&DOUBLE_TOKEN);

}
