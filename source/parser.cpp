#include "bond/compiler/compilererror.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/tokenstream.h"
#include "bond/stl/autostack.h"
#include "bond/systems/allocator.h"

namespace Bond
{

class ParserCore
{
public:
	ParserCore(Allocator &allocator, CompilerErrorBuffer &errorBuffer, ParseNodeStore &store, TokenStream &stream):
		mAllocator(allocator),
		mErrorBuffer(errorBuffer),
		mStore(store),
		mStream(stream),
		mNumErrorsDetected(0),
		mHasUnrecoveredError(false)
	{}

	ParserCore(const ParserCore &other) = delete;
	ParserCore &operator=(const ParserCore &other) = delete;

	TranslationUnit *Parse();

private:
	typedef AutoStack<Scope> ScopeStack;

	// Parser state saved before parsing speculatively, so that the parse can be undone.
	struct Checkpoint
	{
		int mStreamPos;
		size_t mStorePos;
		CompilerErrorBuffer::Checkpoint mErrorBufferCheckpoint;
		size_t mNumErrorsDetected;
		bool mHasUnrecoveredError;
	};

	TranslationUnit *ParseTranslationUnit();

	void ParseIncludeDirectiveAndExternalDeclarationLists(
		IncludeDirective **includeDirectiveList,
		ListParseNode **externalDeclarationList);

	IncludeDirective *ParseIncludeDirective();
	ListParseNode *ParseExternalDeclarationList();
	ListParseNode *ParseExternalDeclaration();
	NamespaceDefinition *ParseNamespaceDefinition();
	NativeBlock *ParseNativeBlock();
	EnumDeclaration *ParseEnumDeclaration();
	Enumerator *ParseEnumerator(TypeDescriptor &typeDescriptor);
	StructDeclaration *ParseStructDeclaration();

	ListParseNode *ParseFunctionOrDeclarativeStatement(StructDeclaration *structDeclaration = nullptr);
	void ParseFunctionOrDeclarativeStatement(
		StructDeclaration *structDeclaration,
		FunctionDefinition **functionDefinition,
		DeclarativeStatement **declarativeStatement);

	Parameter *ParseParameterList();
	Parameter *ParseParameter();
	TypeDescriptor *ParseRelaxedTypeDescriptor();
	TypeDescriptor *ParseTypeDescriptor(bool isRelaxedTypeDescriptor = false);
	TypeSpecifier *ParseTypeSpecifier();
	TypeSpecifier *ParsePrimitiveTypeSpecifier();
	NamedInitializer *ParseNamedInitializerList(TypeDescriptor *typeDescriptor);
	NamedInitializer *ParseNamedInitializer(TypeDescriptor *typeDescriptor);
	Initializer *ParseInitializer();
	QualifiedIdentifier *ParseQualifiedIdentifier();
	ListParseNode *ParseStatement();
	ListParseNode *ParseUsingStatement();
	CompoundStatement *ParseCompoundStatement();
	IfStatement *ParseIfStatement();
	SwitchStatement *ParseSwitchStatement();
	SwitchSection *ParseSwitchSection();
	SwitchLabel *ParseSwitchLabel();
	WhileStatement *ParseWhileStatement();
	WhileStatement *ParseDoWhileStatement();
	ForStatement *ParseForStatement();
	JumpStatement *ParseJumpStatement();
	ListParseNode *ParseExpressionOrDeclarativeStatement();
	DeclarativeStatement *CompleteLocalDeclarativeStatement(TypeDescriptor *descriptor, NamedInitializer *initializerList);
	ExpressionStatement *ParseExpressionStatement(const Token *declaratorName = nullptr);
	Expression *ParseConstExpression();
	Expression *ParseExpression();
	Expression *ParseAssignmentExpression();
	Expression *ParseConditionalExpression();
	Expression *ParseLogicalOrExpression();
	Expression *ParseLogicalAndExpression();
	Expression *ParseInclusiveOrExpression();
	Expression *ParseExclusiveOrExpression();
	Expression *ParseAndExpression();
	Expression *ParseEqualityExpression();
	Expression *ParseRelationalExpression();
	Expression *ParseShiftExpression();
	Expression *ParseAdditiveExpression();
	Expression *ParseMultiplicativeExpression();
	Expression *ParseCastExpression();
	Expression *ParseUnaryExpression();
	Expression *ParsePostfixExpression();
	Expression *ParsePrimaryExpression();
	Expression *ParseArgumentList();

	void SyncToIncludeAndDeclarationTerminator();
	void ExpectDeclarationTerminator();
	void SyncToDeclarationTerminator();
	void SyncToEnumeratorDelimiter();
	void SyncToStructMemberTerminator();
	void SyncToInitializerDelimiter();
	void ExpectStatementTerminator();
	void SyncToStatementTerminator();
	void ExpectLabelTerminator();

	void Recover(const TokenTypeSet &recoveryTypes);

	const Token *ExpectToken(Token::TokenType expectedType);
	const Token *ExpectToken(const TokenTypeSet &expectedTypes);
	void ExpectNode(ParseNode *node);
	void ExpectNonConstContext(CompilerError::Type type, const Token *token);
	void ExpectNonVoidType(const TypeDescriptor *typeDescriptor);
	void PushUnrecoveredError(CompilerError::Type errorType, const Token *token, const void *arg = nullptr);
	void PushError(CompilerError::Type errorType, const Token *token, const void *arg = nullptr);

	Checkpoint SaveCheckpoint() const;
	void RestoreCheckpoint(const Checkpoint &checkpoint);
	bool HasErrorsSince(const Checkpoint &checkpoint) const { return mNumErrorsDetected != checkpoint.mNumErrorsDetected; }

	template<typename T, typename... Args>
	T *CreateNode(Args&&... args)
	{
		auto nodeHandle = mAllocator.AllocOwnedObject<T>(Bond::forward<Args>(args)...);
		T *node = nodeHandle.get();
		mStore.emplace_back(Bond::move(nodeHandle));
		return node;
	}

	Allocator &mAllocator;
	CompilerErrorBuffer &mErrorBuffer;
	ParseNodeStore &mStore;
	TokenStream &mStream;

	ScopeStack mScope;
	BoolStack mParseConstExpressions;
	BoolStack mInNativeBlock;

	// Counts every error detected, including those that are not added to the error buffer because
	// it is full. Used to tell whether a speculative parse succeeded.
	size_t mNumErrorsDetected;
	bool mHasUnrecoveredError;
};


TranslationUnit *Parser::Parse(TokenCollection &collection)
{
	TokenStream stream = collection.GetTokenStream();
	return Parse(stream);
}


TranslationUnit *Parser::Parse(TokenStream &stream)
{
	ParserCore parser(mAllocator, mErrorBuffer, mStore, stream);
	return parser.Parse();
}


TranslationUnit *ParserCore::Parse()
{
	return ParseTranslationUnit();
}


// translation_unit
//   : include_directive_or_external_declaration*
TranslationUnit *ParserCore::ParseTranslationUnit()
{
	auto scopeElement = mScope.Push(SCOPE_GLOBAL);
	auto parseConstExpressionsElement = mParseConstExpressions.Push(false);
	auto inNativeBlockElement = mInNativeBlock.Push(false);
	IncludeDirective *includeDirectives = nullptr;
	ListParseNode *declarations = nullptr;
	ParseIncludeDirectiveAndExternalDeclarationLists(&includeDirectives, &declarations);
	TranslationUnit *unit = CreateNode<TranslationUnit>(includeDirectives, declarations);
	ExpectToken(Token::END);
	return unit;
}


// include_directive_or_external_declaration
//   : include_directive
//   | external_declaration
void ParserCore::ParseIncludeDirectiveAndExternalDeclarationLists(
		IncludeDirective **includeDirectiveList,
		ListParseNode **externalDeclarationList)
{
	*includeDirectiveList = nullptr;
	*externalDeclarationList = nullptr;

	ParseNodeList<IncludeDirective> includeList;
	ParseNodeList<ListParseNode> declarationList;

	while (mStream.PeekIf(Token::END) == nullptr)
	{
		// A '}' cannot start a declaration at file scope. Report it and keep parsing, rather than
		// silently dropping the rest of the file. No recovery is needed, since the brace is consumed.
		const Token *strayBrace = mStream.NextIf(Token::CBRACE);
		if (strayBrace != nullptr)
		{
			PushError(CompilerError::UNEXPECTED_TOKEN, strayBrace, "declaration");
		}
		// Eat up superfluous semicolons.
		else if (mStream.NextIf(Token::SEMICOLON) == nullptr)
		{
			ListParseNode *externalDeclaration = ParseExternalDeclaration();
			if (externalDeclaration != nullptr)
			{
				declarationList.Append(externalDeclaration);
			}
			else
			{
				IncludeDirective *includeDirective = ParseIncludeDirective();
				ExpectNode(includeDirective);
				includeList.Append(includeDirective);
			}
			SyncToIncludeAndDeclarationTerminator();
		}
	}

	*includeDirectiveList = includeList.GetHead();
	*externalDeclarationList = declarationList.GetHead();
}


// include_directive
//   : INCLUDE STRING ';'
IncludeDirective *ParserCore::ParseIncludeDirective()
{
	IncludeDirective *includeDirective = nullptr;

	if (mStream.NextIf(Token::KEY_INCLUDE) != nullptr)
	{
		const Token *includePath = ExpectToken(Token::CONST_STRING);
		ExpectToken(Token::SEMICOLON);
		includeDirective = CreateNode<IncludeDirective>(includePath);
	}

	return includeDirective;
}


ListParseNode *ParserCore::ParseExternalDeclarationList()
{
	ParseNodeList<ListParseNode> declarationList;

	while (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
	{
		// Eat up superfluous semicolons.
		if (mStream.NextIf(Token::SEMICOLON) == nullptr)
		{
			ListParseNode *next = ParseExternalDeclaration();
			ExpectNode(next);
			SyncToDeclarationTerminator();
			declarationList.Append(next);
		}
	}

	return declarationList.GetHead();
}


// external_declaration
//   : namespace_definition
//   | native_block
//   | enum_declaration
//   | struct_declaration
//   | function_definition
//   | const_declarative_statement
ListParseNode *ParserCore::ParseExternalDeclaration()
{
	ListParseNode *declaration = nullptr;

	switch (mStream.Peek()->GetTokenType())
	{
		case Token::KEY_NAMESPACE:
			declaration = ParseNamespaceDefinition();
			break;

		case Token::KEY_NATIVE:
			declaration = ParseNativeBlock();
			break;

		case Token::KEY_ENUM:
			declaration = ParseEnumDeclaration();
			break;

		case Token::KEY_STRUCT:
			declaration = ParseStructDeclaration();
			break;

		default:
			declaration = ParseFunctionOrDeclarativeStatement();
			break;
	}

	return declaration;
}


// namespace_definition
//   : NAMESPACE IDENTIFIER '{' external_declaration* '}'
NamespaceDefinition *ParserCore::ParseNamespaceDefinition()
{
	NamespaceDefinition *space = nullptr;

	if (mStream.NextIf(Token::KEY_NAMESPACE) != nullptr)
	{
		const Token *name = ExpectToken(Token::IDENTIFIER);
		ExpectToken(Token::OBRACE);
		ListParseNode *declarations = ParseExternalDeclarationList();
		ExpectToken(Token::CBRACE);
		space = CreateNode<NamespaceDefinition>(name, declarations);
	}

	return space;
}


NativeBlock *ParserCore::ParseNativeBlock()
{
	NativeBlock *block = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_NATIVE);

	if (keyword != nullptr)
	{
		ExpectToken(Token::OBRACE);
		auto inNativeBlockElement = mInNativeBlock.Push(true);
		ListParseNode *declarations = ParseExternalDeclarationList();
		ExpectToken(Token::CBRACE);
		block = CreateNode<NativeBlock>(keyword, declarations);
	}

	return block;
}


// enum_declaration
//   : ENUM IDENTIFIER '{' enumerator_list [',] '}' ';'
//
// enumerator_list
//   : enumerator
//   | enumerator_list ',' enumerator
EnumDeclaration *ParserCore::ParseEnumDeclaration()
{
	EnumDeclaration *enumeration = nullptr;

	if (mStream.NextIf(Token::KEY_ENUM) != nullptr)
	{
		const Token *name = ExpectToken(Token::IDENTIFIER);
		enumeration = CreateNode<EnumDeclaration>(name);
		ExpectToken(Token::OBRACE);
		ParseNodeList<Enumerator> enumeratorList;

		while (mStream.PeekIf(ENUM_DELIMITERS_TYPESET) == nullptr)
		{
			Enumerator *next = ParseEnumerator(enumeration->GetTypeDescriptor());
			ExpectNode(next);
			SyncToEnumeratorDelimiter();

			// Note that the comma on the last enumerator is optional.
			if (mStream.PeekIf(ENUM_DELIMITERS_TYPESET) == nullptr)
			{
				ExpectToken(Token::COMMA);
			}

			enumeratorList.Append(next);
		}

		enumeration->SetEnumeratorList(enumeratorList.GetHead());
		ExpectToken(Token::CBRACE);
		ExpectDeclarationTerminator();
	}

	return enumeration;
}


// enumerator
//   : IDENTIFIER ['=' const_expression]
Enumerator *ParserCore::ParseEnumerator(TypeDescriptor &typeDescriptor)
{
	Enumerator *enumerator = nullptr;
	const Token *name = mStream.NextIf(Token::IDENTIFIER);

	if (name != nullptr)
	{
		Expression *value = nullptr;
		if (mStream.NextIf(Token::ASSIGN) != nullptr)
		{
			value = ParseConstExpression();
			ExpectNode(value);
		}
		enumerator = CreateNode<Enumerator>(name, typeDescriptor, value);
	}

	return enumerator;
}


// struct_declaration
//   : STRUCT IDENTIFIER '{' struct_member_declaration* '}' ';'
//
// native_struct_declaration
//   : STRUCT IDENTIFIER [ '<' CONST_UINT [ ',' CONST_UINT ] '>' ] '{' native_struct_member_declaration* '}' ';'
//   | STRUCT IDENTIFIER '<' CONST_UINT [ ',' CONST_UINT ] '>' ';'
StructDeclaration *ParserCore::ParseStructDeclaration()
{
	StructDeclaration *declaration = nullptr;

	if (mStream.NextIf(Token::KEY_STRUCT) != nullptr)
	{
		auto scopeElement = mScope.Push(SCOPE_STRUCT_MEMBER);
		const bool isNative = mInNativeBlock.GetTop();
		const Token *name = ExpectToken(Token::IDENTIFIER);
		const Token *size = nullptr;
		const Token *alignment = nullptr;
		bool isStub = false;

		if (mStream.NextIf(Token::OP_LT) != nullptr)
		{
			size = mStream.PeekIf(MOST32_INTEGER_CONSTANTS_TYPESET);
			if (!isNative && (size != nullptr))
			{
				PushError(CompilerError::SIZE_AND_ALIGNMENT_NOT_ALLOWED, size);
			}

			ExpectToken(MOST32_INTEGER_CONSTANTS_TYPESET);

			if (mStream.NextIf(Token::COMMA))
			{
				alignment = ExpectToken(MOST32_INTEGER_CONSTANTS_TYPESET);
			}

			ExpectToken(Token::OP_GT);
			isStub = mStream.NextIf(Token::SEMICOLON) != nullptr;
		}

		declaration = CreateNode<StructDeclaration>(
			name,
			size,
			alignment,
			nullptr,
			nullptr,
			isNative ?
				(isStub ? StructDeclaration::VARIANT_NATIVE_STUB : StructDeclaration::VARIANT_NATIVE) :
				StructDeclaration::VARIANT_BOND);

		if (!isStub)
		{
			ExpectToken(Token::OBRACE);

			ParseNodeList<FunctionDefinition> memberFunctionList;
			ParseNodeList<DeclarativeStatement> memberVariableList;

			while (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
			{
				// Eat up superfluous semicolons.
				if (mStream.NextIf(Token::SEMICOLON) == nullptr)
				{
					FunctionDefinition *functionDefinition = nullptr;
					DeclarativeStatement *declarativeStatement = nullptr;
					ParseFunctionOrDeclarativeStatement(declaration, &functionDefinition, &declarativeStatement);
					if (functionDefinition != nullptr)
					{
						memberFunctionList.Append(functionDefinition);
					}
					else
					{
						ExpectNode(declarativeStatement);
						memberVariableList.Append(declarativeStatement);
					}
					SyncToStructMemberTerminator();
				}
			}

			declaration->SetMemberFunctionList(memberFunctionList.GetHead());
			declaration->SetMemberVariableList(memberVariableList.GetHead());
			ExpectToken(Token::CBRACE);
			ExpectDeclarationTerminator();
		}
	}

	return declaration;
}


// function_definition
//   : function_prototype compound_statement
//
// native_function_declaration
//   : function_prototype ';'
//
// function_prototype
//   : type_descriptor IDENTIFIER '(' [parameter_list] ')'
//
// const_declarative_statement
//   : declarative_statement
//   With restrictions regarding constness enforced by the semantic analyser, not the grammar of the language.
ListParseNode *ParserCore::ParseFunctionOrDeclarativeStatement(StructDeclaration *structDeclaration)
{
	FunctionDefinition *functionDefinition = nullptr;
	DeclarativeStatement *declarativeStatement = nullptr;
	ParseFunctionOrDeclarativeStatement(structDeclaration, &functionDefinition, &declarativeStatement);
	if (functionDefinition != nullptr)
	{
		return functionDefinition;
	}
	return declarativeStatement;
}


void ParserCore::ParseFunctionOrDeclarativeStatement(
	StructDeclaration *structDeclaration,
	FunctionDefinition **functionDefinition,
	DeclarativeStatement **declarativeStatement)
{
	*functionDefinition = nullptr;
	*declarativeStatement = nullptr;
	const auto streamPos = mStream.GetPosition();
	const auto storePos = mStore.size();
	TypeDescriptor *descriptor = ParseTypeDescriptor();

	// Could be a function declaration, function definition or a constant declarative statement.
	if (descriptor != nullptr)
	{
		const auto namePos = mStream.GetPosition();
		const Token *name = ExpectToken(Token::IDENTIFIER);

		if (name != nullptr)
		{
			if (mStream.NextIf(Token::OPAREN) != nullptr)
			{
				const bool isNative = mInNativeBlock.GetTop();
				Parameter *parameterList = ParseParameterList();
				ExpectToken(Token::CPAREN);
				const Token *keywordConst = mStream.NextIf(Token::KEY_CONST);
				bool isConst = keywordConst != nullptr;
				TypeDescriptor *thisTypeDescriptor = nullptr;

				if (structDeclaration != nullptr)
				{
					thisTypeDescriptor = isConst ?
						&structDeclaration->GetConstThisTypeDescriptor() :
						&structDeclaration->GetThisTypeDescriptor();
				}
				else if (isConst)
				{
					PushError(CompilerError::CONST_NON_MEMBER_FUNCTION, keywordConst, name);
					isConst = false;
				}

				if (descriptor->IsArrayType())
				{
					PushError(CompilerError::FUNCTION_RETURNS_ARRAY, name);
				}

				FunctionPrototype *prototype = CreateNode<FunctionPrototype>(name, descriptor, parameterList, isConst);
				CompoundStatement *body = nullptr;
				const Token *obrace = mStream.PeekIf(Token::OBRACE);

				if (obrace != nullptr)
				{
					auto scopeElement = mScope.Push(SCOPE_LOCAL);
					body = ParseCompoundStatement();
					if (isNative)
					{
						PushError(CompilerError::NATIVE_FUNCTION_DEFINITION, name);
					}
				}
				else
				{
					ExpectDeclarationTerminator();
					if (!isNative)
					{
						PushError(CompilerError::NON_NATIVE_FUNCTION_DECLARATION, name);
					}
				}

				*functionDefinition = CreateNode<FunctionDefinition>(prototype, body, thisTypeDescriptor, mScope.GetTop());
			}
			else
			{
				// Put the name back into the stream since ParseNamedInitializerList will consume it.
				mStream.SetPosition(namePos);
				NamedInitializer *initializerList = ParseNamedInitializerList(descriptor);
				if (initializerList != nullptr)
				{
					ExpectNonVoidType(descriptor);
					if ((structDeclaration != nullptr) && (structDeclaration->IsNative()))
					{
						descriptor->SetUnaddressableLValue();
					}
					else
					{
						descriptor->SetAddressable();
					}
					*declarativeStatement = CreateNode<DeclarativeStatement>(descriptor, initializerList);
					ExpectDeclarationTerminator();
				}
			}
		}
		else
		{
			// We can't tell what this is. Undo everything and bail.
			mStream.SetPosition(streamPos);
			mStore.resize(storePos);
		}
	}
}


// parameter_list
//   : parameter
//   | parameter_list ',' parameter
Parameter *ParserCore::ParseParameterList()
{
	Parameter *head = ParseParameter();
	Parameter *current = head;

	while ((current != nullptr) && (mStream.NextIf(Token::COMMA) != nullptr))
	{
		Parameter *next = ParseParameter();
		ExpectNode(next);
		current->SetNextNode(next);
		current = next;
	}

	return head;
}


// parameter
//   : type_descriptor IDENTIFIER
Parameter *ParserCore::ParseParameter()
{
	Parameter *parameter = nullptr;
	TypeDescriptor *descriptor = ParseTypeDescriptor();

	if (descriptor != nullptr)
	{
		if (descriptor->IsArrayType())
		{
			descriptor->DecayToPointer();
		}
		ExpectNonVoidType(descriptor);
		descriptor->SetAddressable();
		const Token *name = ExpectToken(Token::IDENTIFIER);
		parameter = CreateNode<Parameter>(name, descriptor);
	}

	return parameter;
}


// type_descriptor
//   : CONST type_specifier
//   | type_specifier [CONST]
//   | type_descriptor '*' [CONST]
//   | type_descriptor '[' [const_expression] ']'
TypeDescriptor *ParserCore::ParseRelaxedTypeDescriptor()
{
	return ParseTypeDescriptor(true);
}
TypeDescriptor *ParserCore::ParseTypeDescriptor(bool isRelaxedTypeDescriptor)
{
	TypeDescriptor *descriptor = nullptr;
	const auto pos = mStream.GetPosition();
	const bool isConst1 = mStream.NextIf(Token::KEY_CONST) != nullptr;
	TypeSpecifier *specifier = ParseTypeSpecifier();

	if (specifier != nullptr)
	{
		const Token *const2 = mStream.NextIf(Token::KEY_CONST);
		const bool isConst2 = const2 != nullptr;
		if (isConst1 && isConst2)
		{
			PushError(CompilerError::DUPLICATE_CONST, const2);
		}

		descriptor = CreateNode<TypeDescriptor>(specifier, isConst1 || isConst2);
		Expression *lengthTail = nullptr;

		const Token *token = mStream.NextIf(INDIRECTION_TYPESET);
		while (token != nullptr)
		{
			// This loop gets tricky. Suppose we have the following type descriptor:
			//
			// int [1][2][3] * [4][5][6]
			//
			// We need to chain the nodes together as follows in order to get the array dimensions
			// to be consistent with C.
			//
			// 4 -> 5 -> 6 -> * -> 1 -> 2 -> 3 -> int
			//
			// Moreover, all nodes in the chain except for the head need to be designated as l-values.
			// Whether the head should be an l-value is context sensitive and is dealt with in the
			// appropriate places in the parser.
			if (token->GetTokenType() == Token::OP_STAR)
			{
				const bool isConst = mStream.NextIf(Token::KEY_CONST) != nullptr;
				descriptor->SetAddressable();
				descriptor = CreateNode<TypeDescriptor>(descriptor, isConst);
				lengthTail = nullptr;
			}
			else
			{
				Expression *length = isRelaxedTypeDescriptor ? ParseExpression() : ParseConstExpression();

				const bool lengthAbsent = length == nullptr;
				if (lengthAbsent)
				{
					length = CreateNode<EmptyExpression>();
				}

				ExpectToken(Token::CBRACKET);
				if (lengthTail == nullptr)
				{
					if (descriptor->IsVoidType())
					{
						PushError(CompilerError::ARRAY_OF_VOID, token);
					}
					descriptor->ConvertToArray(length);
				}
				else
				{
					if (lengthAbsent)
					{
						PushError(CompilerError::MULTIDIMENSIONAL_ARRAY_BOUNDS, token);
					}
					lengthTail->SetNextNode(length);
				}
				lengthTail = length;
			}
			token = mStream.NextIf(INDIRECTION_TYPESET);
		}
	}
	else
	{
		mStream.SetPosition(pos);
	}

	return descriptor;
}


// type_specifier
//   : primitive_type_specifier
//   | qualified_id
TypeSpecifier *ParserCore::ParseTypeSpecifier()
{
	TypeSpecifier *specifier = ParsePrimitiveTypeSpecifier();

	if (specifier == nullptr)
	{
		QualifiedIdentifier *identifier = ParseQualifiedIdentifier();
		if (identifier != nullptr)
		{
			specifier = CreateNode<TypeSpecifier>(identifier);
		}
	}

	return specifier;
}


// primitive_type_specifier
//   : VOID
//   | BOOL
//   | CHAR
//   | UCHAR
//   | SHORT
//   | USHORT
//   | INT
//   | UINT
//   | LONG
//   | ULONG
//   | FLOAT
//   | DOUBLE
TypeSpecifier *ParserCore::ParsePrimitiveTypeSpecifier()
{
	TypeSpecifier *specifier = nullptr;
	const Token *primitiveType = mStream.NextIf(PRIMITIVE_TYPE_SPECIFIERS_TYPESET);

	if (primitiveType != nullptr)
	{
		specifier = CreateNode<TypeSpecifier>(primitiveType);
	}

	return specifier;
}


// named_initializer_list
//   : named_initializer
//   | named_initializer_list ',' named_initializer
NamedInitializer *ParserCore::ParseNamedInitializerList(TypeDescriptor *typeDescriptor)
{
	NamedInitializer *head = ParseNamedInitializer(typeDescriptor);
	NamedInitializer *current = head;

	while ((current != nullptr) && (mStream.NextIf(Token::COMMA) != nullptr))
	{
		NamedInitializer *next = ParseNamedInitializer(typeDescriptor);
		ExpectNode(next);
		current->SetNextNode(next);
		current = next;
	}

	return head;
}


// named_initializer
//   : IDENTIFIER ['=' initializer]
NamedInitializer *ParserCore::ParseNamedInitializer(TypeDescriptor *typeDescriptor)
{
	NamedInitializer *namedInitializer = nullptr;
	const Token *name = mStream.NextIf(Token::IDENTIFIER);

	if (name != nullptr)
	{
		const Token *assign = mStream.NextIf(Token::ASSIGN);
		Initializer *initializer = nullptr;

		if (assign != nullptr)
		{
			initializer = ParseInitializer();
			if (mScope.GetTop() == SCOPE_STRUCT_MEMBER)
			{
				PushError(CompilerError::INITIALIZER_NOT_ALLOWED, assign);
			}
			ExpectNode(initializer);
		}

		namedInitializer = CreateNode<NamedInitializer>(name, initializer, typeDescriptor, mScope.GetTop(), mInNativeBlock.GetTop());
	}

	return namedInitializer;
}


// initializer_list
//   : initializer
//   | initializer_list ',' initializer
//
// initializer
//   : assignment_expression
//   | '{' initializer_list [','] '}'
Initializer *ParserCore::ParseInitializer()
{
	Initializer *initializer = nullptr;
	const Token *openBrace = mStream.NextIf(Token::OBRACE);

	if (openBrace != nullptr)
	{
		ParseNodeList<Initializer> initializerList;

		while (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
		{
			Initializer *next = ParseInitializer();
			ExpectNode(next);
			SyncToInitializerDelimiter();

			// Note that the comma on the last initializer is optional.
			if (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
			{
				ExpectToken(Token::COMMA);
			}

			initializerList.Append(next);
		}

		ExpectToken(Token::CBRACE);
		initializer = CreateNode<Initializer>(openBrace, initializerList.GetHead());
	}
	else
	{
		Expression *expression = ParseAssignmentExpression();
		if (expression != nullptr)
		{
			initializer = CreateNode<Initializer>(expression);
		}
	}

	return initializer;
}


// qualified_id
//   : IDENTIFIER
//   | qualified_id '::' IDENTIFIER
QualifiedIdentifier *ParserCore::ParseQualifiedIdentifier()
{
	QualifiedIdentifier *head = nullptr;
	const Token *name = mStream.NextIf(Token::IDENTIFIER);

	if (name != nullptr)
	{
		head = CreateNode<QualifiedIdentifier>(name);
		QualifiedIdentifier *current = head;

		while ((current != nullptr) && mStream.NextIf(Token::SCOPE))
		{
			name = ExpectToken(Token::IDENTIFIER);
			QualifiedIdentifier *next = CreateNode<QualifiedIdentifier>(name);
			current->SetNextNode(next);
			current = next;
		}
	}

	return head;
}


// statement
//   : compound_statement
//   | if_statement
//   | switch_statement
//   | while_statement
//   | do_statement
//   | for_statement
//   | jump_statement
//   | labeled_statement
//   | declarative_statement
//   | expression_statement
ListParseNode *ParserCore::ParseStatement()
{
	ListParseNode *statement = nullptr;

	switch (mStream.Peek()->GetTokenType())
	{
		case Token::OBRACE:
			statement = ParseCompoundStatement();
			break;

		case Token::KEY_IF:
			statement = ParseIfStatement();
			break;

		case Token::KEY_SWITCH:
			statement = ParseSwitchStatement();
			break;

		case Token::KEY_WHILE:
			statement = ParseWhileStatement();
			break;

		case Token::KEY_DO:
			statement = ParseDoWhileStatement();
			break;

		case Token::KEY_FOR:
			statement = ParseForStatement();
			break;

		case Token::KEY_BREAK:
		case Token::KEY_CONTINUE:
		case Token::KEY_RETURN:
			statement = ParseJumpStatement();
			break;

		case Token::KEY_USING:
			statement = ParseUsingStatement();
			break;

		default:
			statement = ParseExpressionOrDeclarativeStatement();
			break;
	}

	return statement;
}


// compound_statement
//   : '{' statement* '}'
CompoundStatement *ParserCore::ParseCompoundStatement()
{
	CompoundStatement *compoundStatement = nullptr;

	if (mStream.NextIf(Token::OBRACE))
	{
		ParseNodeList<ListParseNode> statementList;

		while (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
		{
			ListParseNode *next = ParseStatement();
			ExpectNode(next);
			SyncToStatementTerminator();
			statementList.Append(next);
		}

		const Token *closeBrace = ExpectToken(Token::CBRACE);
		compoundStatement = CreateNode<CompoundStatement>(statementList.GetHead(), closeBrace);
	}

	return compoundStatement;
}


// if_statement
//   : IF '(' expression ')' statement [ELSE statement]
IfStatement *ParserCore::ParseIfStatement()
{
	IfStatement *ifStatement = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_IF);

	if (keyword != nullptr)
	{
		ExpectToken(Token::OPAREN);
		Expression *condition = ParseExpression();
		ExpectNode(condition);
		ExpectToken(Token::CPAREN);
		ParseNode *thenStatement = ParseStatement();
		ExpectNode(thenStatement);
		ParseNode *elseStatement = nullptr;

		if (mStream.NextIf(Token::KEY_ELSE))
		{
			elseStatement = ParseStatement();
			ExpectNode(elseStatement);
		}

		ifStatement = CreateNode<IfStatement>(keyword, condition, thenStatement, elseStatement);
	}

	return ifStatement;
}


// switch_statement
//   : SWITCH '(' expression ')' '{' switch_section* '}'
SwitchStatement *ParserCore::ParseSwitchStatement()
{
	SwitchStatement *switchStatement = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_SWITCH);

	if (keyword != nullptr)
	{
		ExpectToken(Token::OPAREN);
		Expression *control = ParseExpression();
		ExpectNode(control);
		ExpectToken(Token::CPAREN);
		ExpectToken(Token::OBRACE);

		ParseNodeList<SwitchSection> sectionList;
		while (mStream.PeekIf(BLOCK_DELIMITERS_TYPESET) == nullptr)
		{
			SwitchSection *next = ParseSwitchSection();
			sectionList.Append(next);
		}

		ExpectToken(Token::CBRACE);

		if (sectionList.GetHead() == nullptr)
		{
			PushError(CompilerError::EMPTY_SWITCH_STATEMENT, keyword);
		}

		switchStatement = CreateNode<SwitchStatement>(keyword, control, sectionList.GetHead());
	}

	return switchStatement;
}


// switch_section
//   : switch_label+ statement+
SwitchSection *ParserCore::ParseSwitchSection()
{
	SwitchSection *section = nullptr;
	SwitchLabel *labelList = ParseSwitchLabel();
	SwitchLabel *currentLabel = labelList;
	while (currentLabel != nullptr)
	{
		SwitchLabel *next = ParseSwitchLabel();
		currentLabel->SetNextNode(next);
		currentLabel = next;
	}

	if (labelList == nullptr)
	{
		PushError(CompilerError::EMPTY_SWITCH_LABEL_LIST, mStream.Peek());
	}

	ParseNodeList<ListParseNode> statementList;
	while (mStream.PeekIf(SWITCH_SECTION_DELIMITERS_TYPESET) == nullptr)
	{
		ListParseNode *next = ParseStatement();
		ExpectNode(next);
		SyncToStatementTerminator();
		statementList.Append(next);
	}

	section = CreateNode<SwitchSection>(labelList, statementList.GetHead());

	return section;
}


// switch_label
//   : CASE const_expression ':'
//   | DEFAULT ':'
SwitchLabel *ParserCore::ParseSwitchLabel()
{
	SwitchLabel *label = nullptr;
	const Token *labelToken = mStream.NextIf(SWITCH_LABELS_TYPESET);

	if (labelToken != nullptr)
	{
		if (labelToken->GetTokenType() == Token::KEY_CASE)
		{
			Expression *expression = ParseConstExpression();
			ExpectNode(expression);
			label = CreateNode<SwitchLabel>(labelToken, expression);
		}
		else
		{
			label = CreateNode<SwitchLabel>(labelToken);
		}

		ExpectLabelTerminator();
	}

	return label;
}


// while_statement
//   : WHILE '(' expression ')' statement
WhileStatement *ParserCore::ParseWhileStatement()
{
	WhileStatement *whileStatement = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_WHILE);

	if (keyword != nullptr)
	{
		ExpectToken(Token::OPAREN);
		Expression *condition = ParseExpression();
		ExpectNode(condition);
		ExpectToken(Token::CPAREN);
		ParseNode *body = ParseStatement();
		ExpectNode(body);
		whileStatement = CreateNode<WhileStatement>(keyword, condition, body);
	}

	return whileStatement;
}


// do_statement
//   : DO statement WHILE '(' expression ')' ';'
WhileStatement *ParserCore::ParseDoWhileStatement()
{
	WhileStatement *whileStatement = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_DO);

	if (keyword != nullptr)
	{
		ParseNode *body = ParseStatement();
		ExpectNode(body);
		ExpectToken(Token::KEY_WHILE);
		ExpectToken(Token::OPAREN);
		Expression *condition = ParseExpression();
		ExpectNode(condition);
		ExpectToken(Token::CPAREN);
		ExpectToken(Token::SEMICOLON);
		whileStatement = CreateNode<WhileStatement>(keyword, condition, body);
	}

	return whileStatement;
}


// for_statement
//   : FOR '(' for_init [expression] ';' [expression] ')' statement
//
// for_init
//   : declarative_statement
//   | expression_statement
ForStatement *ParserCore::ParseForStatement()
{
	ForStatement *forStatement = nullptr;
	const Token *keyword = mStream.NextIf(Token::KEY_FOR);

	if (keyword != nullptr)
	{
		ExpectToken(Token::OPAREN);
		ParseNode *initializer = ParseExpressionOrDeclarativeStatement();
		ExpectNode(initializer);
		Expression *condition = ParseExpression();
		ExpectToken(Token::SEMICOLON);
		Expression *iterationExpression = ParseExpression();
		ExpectToken(Token::CPAREN);
		ParseNode *body = ParseStatement();
		ExpectNode(body);
		forStatement = CreateNode<ForStatement>(keyword, initializer, condition, iterationExpression, body);
	}

	return forStatement;
}


// jump_statement
//   : CONTINUE ';'
//   | BREAK ';'
//   | RETURN [expression] ';'
JumpStatement *ParserCore::ParseJumpStatement()
{
	JumpStatement *jumpStatement = nullptr;
	const Token *keyword = mStream.NextIf(JUMP_KEYWORDS_TYPESET);

	if (keyword != nullptr)
	{
		Expression *rhs = nullptr;
		if (keyword->GetTokenType() == Token::KEY_RETURN)
		{
			rhs = ParseExpression();
		}
		ExpectStatementTerminator();
		jumpStatement = CreateNode<JumpStatement>(keyword, rhs);
	}

	return jumpStatement;
}


// using_statement
//   : USING NAMESPACE qualified_id ';'
//   | USING qualified_id ';'
ListParseNode *ParserCore::ParseUsingStatement()
{
	ListParseNode *statement = nullptr;

	if (mStream.NextIf(Token::KEY_USING) != nullptr)
	{
		const bool isNamespace = mStream.NextIf(Token::KEY_NAMESPACE) != nullptr;
		QualifiedIdentifier *identifier = ParseQualifiedIdentifier();
		ExpectNode(identifier);

		if (identifier != nullptr)
		{
			statement = isNamespace ?
				static_cast<ListParseNode *>(CreateNode<UsingDirective>(identifier)) :
				static_cast<ListParseNode *>(CreateNode<UsingDeclaration>(identifier));
		}

		ExpectStatementTerminator();
	}

	return statement;
}


// Returns whether a type descriptor parsed at the start of a statement could also be the start of an
// expression: a non-const, non-primitive type name followed by '*' and array suffixes, e.g. 'A * b'
// or 'A[i] * b'. A type descriptor with any other shape (e.g. 'int', 'const A *' or plain 'A') can't
// be followed by an identifier in an expression.
static bool IsAmbiguousDeclarationShape(const TypeDescriptor *descriptor)
{
	if (!descriptor->IsPointerType() && !descriptor->IsArrayType())
	{
		return false;
	}

	while (descriptor != nullptr)
	{
		if (descriptor->IsConst())
		{
			return false;
		}
		const TypeSpecifier *specifier = descriptor->GetTypeSpecifier();
		if (specifier != nullptr)
		{
			return specifier->GetPrimitiveTypeToken() == nullptr;
		}
		descriptor = descriptor->GetInnerType();
	}

	return false;
}


// declarative_statement
//   : type_descriptor named_initializer_list ';'
//
// Local variables must be initialized. That resolves the ambiguity between declarations and
// expressions such as 'A * b;', which could declare a pointer or multiply two variables. Since
// 'A * b = c' can't be an expression, a statement with that shape is a declaration only if its
// first declarator has an initializer.
ListParseNode *ParserCore::ParseExpressionOrDeclarativeStatement()
{
	const Checkpoint start = SaveCheckpoint();
	TypeDescriptor *descriptor = ParseRelaxedTypeDescriptor();

	if (descriptor == nullptr)
	{
		return ParseExpressionStatement();
	}

	NamedInitializer *initializerList = ParseNamedInitializerList(descriptor);

	if (initializerList == nullptr)
	{
		// The tokens that looked like a type descriptor must be part of an expression.
		const auto descriptorPos = mStream.GetPosition();
		RestoreCheckpoint(start);
		ListParseNode *statement = ParseExpressionStatement();

		if (statement == nullptr)
		{
			// Uh, oh. Looks like we're even worse off.
			mStream.SetPosition(descriptorPos);
			ExpectNode(statement);
			ExpectStatementTerminator();
		}
		return statement;
	}

	if (!IsAmbiguousDeclarationShape(descriptor) || (initializerList->GetInitializer() != nullptr))
	{
		return CompleteLocalDeclarativeStatement(descriptor, initializerList);
	}

	// The statement could be an uninitialized declaration or an expression. Prefer the expression.
	// If the declaration parsed cleanly, remember the name it would declare, so that the semantic
	// analyzer can report a missing initializer if the leading name turns out to be a type.
	const bool isCleanDeclaration = !HasErrorsSince(start) && (mStream.PeekIf(Token::SEMICOLON) != nullptr);
	const Token *declaratorName = isCleanDeclaration ? initializerList->GetName() : nullptr;
	RestoreCheckpoint(start);

	ExpressionStatement *statement = ParseExpressionStatement(declaratorName);
	if ((statement == nullptr) || HasErrorsSince(start))
	{
		if (isCleanDeclaration)
		{
			// The tokens can only be a declaration (e.g. 'A[2] b;'). Parse it again as such, which
			// leads to the missing initializer being reported.
			RestoreCheckpoint(start);
			descriptor = ParseRelaxedTypeDescriptor();
			initializerList = ParseNamedInitializerList(descriptor);
			return CompleteLocalDeclarativeStatement(descriptor, initializerList);
		}

		if (statement == nullptr)
		{
			ExpectNode(statement);
			ExpectStatementTerminator();
		}
	}

	return statement;
}


DeclarativeStatement *ParserCore::CompleteLocalDeclarativeStatement(TypeDescriptor *descriptor, NamedInitializer *initializerList)
{
	ExpectNonVoidType(descriptor);
	descriptor->SetAddressable();
	DeclarativeStatement *statement = CreateNode<DeclarativeStatement>(descriptor, initializerList);
	ExpectStatementTerminator();
	return statement;
}


// expression_statement
//   : [expression] ';'
ExpressionStatement *ParserCore::ParseExpressionStatement(const Token *declaratorName)
{
	ExpressionStatement *expressionStatement = nullptr;
	Expression *expression = ParseExpression();

	if (expression != nullptr)
	{
		ExpectStatementTerminator();
		expressionStatement = CreateNode<ExpressionStatement>(expression, declaratorName);
	}
	else if (mStream.NextIf(Token::SEMICOLON))
	{
		expressionStatement = CreateNode<ExpressionStatement>(nullptr);
	}

	return expressionStatement;
}


// const_expression
//   : conditional_expression
//
// expression
//   : assignment_expression
//   | expression ',' assignment_expression
Expression *ParserCore::ParseConstExpression()
{
	auto parseConstExpressionsElement = mParseConstExpressions.Push(true);
	return ParseExpression();
}
Expression *ParserCore::ParseExpression()
{
	Expression *expression = nullptr;

	if (mParseConstExpressions.GetTop())
	{
		expression = ParseConditionalExpression();
	}
	else
	{
		expression = ParseAssignmentExpression();

		if (expression != nullptr)
 		{
			const Token *token = mStream.NextIf(Token::COMMA);
			while (token != nullptr)
			{
				Expression *rhs = ParseAssignmentExpression();
				ExpectNode(rhs);
				expression = CreateNode<BinaryExpression>(token, expression, rhs);
				token = mStream.NextIf(Token::COMMA);
			}
 		}
 	}

 	return expression;
}


// assignment_expression
//   : conditional_expression
//   | unary_expression '=' assignment_expression
//   | unary_expression '<<=' assignment_expression
//   | unary_expression '>>=' assignment_expression
//   | unary_expression '+=' assignment_expression
//   | unary_expression '-=' assignment_expression
//   | unary_expression '*=' assignment_expression
//   | unary_expression '/=' assignment_expression
//   | unary_expression '%=' assignment_expression
//   | unary_expression '&=' assignment_expression
//   | unary_expression '^=' assignment_expression
//   | unary_expression '|=' assignment_expression
Expression *ParserCore::ParseAssignmentExpression()
{
	Expression *expression = ParseConditionalExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(ASSIGNMENT_OPERATORS_TYPESET);
		if (token != nullptr)
		{
			ExpectNonConstContext(CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, token);
			Expression *rhs = ParseAssignmentExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
		}
	}

	return expression;
}


// conditional_expression
//   : logical_or_expression
//   | logical_or_expression '?' expression ':' conditional_expression
Expression *ParserCore::ParseConditionalExpression()
{
	Expression *expression = ParseLogicalOrExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_TERNARY);
		if (token != nullptr)
		{
			Expression *trueExpression = ParseExpression();
			ExpectNode(trueExpression);
			ExpectToken(Token::COLON);
			Expression *falseExpression = ParseConditionalExpression();
			ExpectNode(falseExpression);
			expression = CreateNode<ConditionalExpression>(token, expression, trueExpression, falseExpression);
		}
	}

	return expression;
}


// logical_or_expression
//   : logical_and_expression
//   | logical_or_expression '||' logical_and_expression
Expression *ParserCore::ParseLogicalOrExpression()
{
	Expression *expression = ParseLogicalAndExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_LOGICAL_OR);
		while (token != nullptr)
		{
			Expression *rhs = ParseLogicalAndExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(Token::OP_LOGICAL_OR);
		}
	}

	return expression;
}


// logical_and_expression
//   : inclusive_or_expression
//   | logical_and_expression '&&' inclusive_or_expression
Expression *ParserCore::ParseLogicalAndExpression()
{
	Expression *expression = ParseInclusiveOrExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_LOGICAL_AND);
		while (token != nullptr)
		{
			Expression *rhs = ParseInclusiveOrExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(Token::OP_LOGICAL_AND);
		}
	}

	return expression;
}


// inclusive_or_expression
//   : exclusive_or_expression
//   | inclusive_or_expression '|' exclusive_or_expression
Expression *ParserCore::ParseInclusiveOrExpression()
{
	Expression *expression = ParseExclusiveOrExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_BIT_OR);
		while (token != nullptr)
		{
			Expression *rhs = ParseExclusiveOrExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(Token::OP_BIT_OR);
		}
	}

	return expression;
}


// exclusive_or_expression
//   : and_expression
//   | exclusive_or_expression '^' and_expression
Expression *ParserCore::ParseExclusiveOrExpression()
{
	Expression *expression = ParseAndExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_BIT_XOR);
		while (token != nullptr)
		{
			Expression *rhs = ParseAndExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(Token::OP_BIT_XOR);
		}
	}

	return expression;
}


// and_expression
//   : equality_expression
//   | and_expression '&' equality_expression
Expression *ParserCore::ParseAndExpression()
{
	Expression *expression = ParseEqualityExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(Token::OP_AMP);
		while (token != nullptr)
		{
			Expression *rhs = ParseEqualityExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(Token::OP_AMP);
		}
	}

	return expression;
}


// equality_expression
//   : relational_expression
//   | equality_expression '==' relational_expression
//   | equality_expression '!=' relational_expression
Expression *ParserCore::ParseEqualityExpression()
{
	Expression *expression = ParseRelationalExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(EQUALITY_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			Expression *rhs = ParseRelationalExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(EQUALITY_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// relational_expression
//   : shift_expression
//   | relational_expression '<' shift_expression
//   | relational_expression '>' shift_expression
//   | relational_expression '<=' shift_expression
//   | relational_expression '>=' shift_expression
Expression *ParserCore::ParseRelationalExpression()
{
	Expression *expression = ParseShiftExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(RELATIONAL_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			Expression *rhs = ParseShiftExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(RELATIONAL_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// shift_expression
//   : additive_expression
//   | shift_expression '<<' additive_expression
//   | shift_expression '>>' additive_expression
Expression *ParserCore::ParseShiftExpression()
{
	Expression *expression = ParseAdditiveExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(SHIFT_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			Expression *rhs = ParseAdditiveExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(SHIFT_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// additive_expression
//   : multiplicative_expression
//   | additive_expression '+' multiplicative_expression
//   | additive_expression '-' multiplicative_expression
Expression *ParserCore::ParseAdditiveExpression()
{
	Expression *expression = ParseMultiplicativeExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(ADDITIVE_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			Expression *rhs = ParseMultiplicativeExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(ADDITIVE_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// multiplicative_expression
//   : cast_expression
//   | multiplicative_expression '*' cast_expression
//   | multiplicative_expression '/' cast_expression
//   | multiplicative_expression '%' cast_expression
Expression *ParserCore::ParseMultiplicativeExpression()
{
	Expression *expression = ParseCastExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(MULTIPLICATIVE_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			Expression *rhs = ParseCastExpression();
			ExpectNode(rhs);
			expression = CreateNode<BinaryExpression>(token, expression, rhs);
			token = mStream.NextIf(MULTIPLICATIVE_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// cast_expression
//   : unary_expression
//   | CAST '<' type_descriptor '>' '(' expression ')'
Expression *ParserCore::ParseCastExpression()
{
	Expression *expression = nullptr;
	const Token *token = mStream.NextIf(Token::KEY_CAST);

	if (token != nullptr)
	{
		ExpectToken(Token::OP_LT);
		TypeDescriptor *descriptor = ParseTypeDescriptor();
		ExpectNode(descriptor);
		ExpectNonVoidType(descriptor);
		ExpectToken(Token::OP_GT);
		ExpectToken(Token::OPAREN);
		Expression *rhs = ParseExpression();
		ExpectNode(rhs);
		ExpectToken(Token::CPAREN);
		expression = CreateNode<CastExpression>(token, descriptor, rhs);
	}
	else
	{
		expression = ParseUnaryExpression();
	}

	return expression;
}


// unary_expression
//   : postfix_expression
//   | '++' unary_expression
//   | '--' unary_expression
//   | '&' cast_expression
//   | '*' cast_expression
//   | '+' cast_expression
//   | '-' cast_expression
//   | '~' cast_expression
//   | '!' cast_expression
//   | ALIGNOF unary_expression
//   | ALIGNOF '<' type_descriptor '>'
//   | SIZEOF unary_expression
//   | SIZEOF '<' type_descriptor '>'
Expression *ParserCore::ParseUnaryExpression()
{
	Expression *expression = nullptr;
	const Token *op = nullptr;

	if ((op = mStream.NextIf(UNARY_OPERATORS_TYPESET)) != nullptr)
	{
		Expression *rhs = nullptr;

		switch (op->GetTokenType())
		{
			case Token::OP_INC:
			case Token::OP_DEC:
				rhs = ParseUnaryExpression();
				ExpectNonConstContext(CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, op);
				break;

			default:
				rhs = ParseCastExpression();
				break;
		}

		ExpectNode(rhs);
		expression = CreateNode<UnaryExpression>(op, rhs);
	}

	else if ((op = mStream.NextIf(PROPERTYOF_OPERATORS_TYPESET)) != nullptr)
	{
		if (mStream.NextIf(Token::OP_LT) != nullptr)
		{
			TypeDescriptor *descriptor = ParseTypeDescriptor();
			ExpectNode(descriptor);
			ExpectNonVoidType(descriptor);
			ExpectToken(Token::OP_GT);
			expression = CreateNode<PropertyofExpression>(op, descriptor);
		}
		else
		{
			Expression *unary = ParseUnaryExpression();
			ExpectNode(unary);
			expression = CreateNode<PropertyofExpression>(op, unary);
		}
	}
	else
	{
		expression = ParsePostfixExpression();
	}

	return expression;
}


// postfix_expression
//   : primary_expression
//   | postfix_expression '[' expression ']'
//   | postfix_expression '(' [argument_expression_list] ')'
//   | postfix_expression '.' IDENTIFIER
//   | postfix_expression '->' IDENTIFIER
//   | postfix_expression '++'
//   | postfix_expression '--'
Expression *ParserCore::ParsePostfixExpression()
{
	Expression *expression = ParsePrimaryExpression();

	if (expression != nullptr)
	{
		const Token *token = mStream.NextIf(POSTFIX_OPERATORS_TYPESET);
		while (token != nullptr)
		{
			switch (token->GetTokenType())
			{
				case Token::OBRACKET:
				{
					Expression *index = ParseExpression();
					expression = CreateNode<ArraySubscriptExpression>(token, expression, index);
					ExpectToken(Token::CBRACKET);
				}
				break;

				case Token::OPAREN:
				{
					Expression *argumentList = ParseArgumentList();
					expression = CreateNode<FunctionCallExpression>(token, expression, argumentList);
					ExpectNonConstContext(CompilerError::FUNCTION_CALL_IN_CONST_EXPRESSION, token);
					ExpectToken(Token::CPAREN);
				}
				break;

				case Token::OP_ARROW:
				case Token::PERIOD:
				{
					const Token *memberName = ExpectToken(Token::IDENTIFIER);
					expression = CreateNode<MemberExpression>(token, memberName, expression);
				}
				break;

				default:
				{
					expression = CreateNode<PostfixExpression>(token, expression);
					ExpectNonConstContext(CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, token);
				}
				break;
			}
			token = mStream.NextIf(POSTFIX_OPERATORS_TYPESET);
		}
	}

	return expression;
}


// primary_expression
//   : qualified_id
//   | CONSTANT
//   | THIS
//   | '(' expression ')'
Expression *ParserCore::ParsePrimaryExpression()
{
	Expression *expression = nullptr;
	const Token *token = mStream.NextIf(CONSTANT_LITERALS_TYPESET);

	if (token != nullptr)
	{
		expression = CreateNode<ConstantLiteralExpression>(token);
	}
	else if ((token = mStream.NextIf(Token::KEY_THIS)) != nullptr)
	{
		expression = CreateNode<ThisExpression>(token);
	}
	else if (mStream.NextIf(Token::OPAREN) != nullptr)
	{
		expression = ParseExpression();
		ExpectNode(expression);
		ExpectToken(Token::CPAREN);
	}
	else
	{
		QualifiedIdentifier *identifier = ParseQualifiedIdentifier();
		if (identifier != nullptr)
		{
			expression = CreateNode<IdentifierExpression>(identifier);
		}
	}

	return expression;
}


// argument_expression_list
//   : assignment_expression
//   | argument_expression_list ',' assignment_expression
Expression *ParserCore::ParseArgumentList()
{
	Expression *head = ParseAssignmentExpression();
	Expression *current = head;

	while ((current != nullptr) && (mStream.NextIf(Token::COMMA) != nullptr))
	{
		Expression *next = ParseAssignmentExpression();
		ExpectNode(next);
		current->SetNextNode(next);
		current = next;
	}

	return head;
}


void ParserCore::SyncToIncludeAndDeclarationTerminator()
{
	if (mHasUnrecoveredError)
	{
		Recover(INCLUDE_AND_DECLARATION_RECOVERY_TYPESET);
		mStream.NextIf(Token::SEMICOLON);
	}
}


void ParserCore::ExpectDeclarationTerminator()
{
	Recover(DECLARATION_RECOVERY_TYPESET);
	ExpectToken(Token::SEMICOLON);
	Recover(DECLARATION_RECOVERY_TYPESET);
}


void ParserCore::SyncToDeclarationTerminator()
{
	if (mHasUnrecoveredError)
	{
		Recover(DECLARATION_RECOVERY_TYPESET);
		mStream.NextIf(Token::SEMICOLON);
	}
}


void ParserCore::SyncToEnumeratorDelimiter()
{
	Recover(ENUMERATOR_RECOVERY_TYPESET);
}


void ParserCore::SyncToStructMemberTerminator()
{
	if (mHasUnrecoveredError)
	{
		Recover(STRUCT_MEMBER_RECOVERY_TYPESET);
		mStream.NextIf(Token::SEMICOLON);
	}
}


void ParserCore::SyncToInitializerDelimiter()
{
	Recover(INITIALIZER_RECOVERY_TYPESET);
}


void ParserCore::ExpectStatementTerminator()
{
	Recover(STATEMENT_RECOVERY_TYPESET);
	ExpectToken(Token::SEMICOLON);
	Recover(STATEMENT_RECOVERY_TYPESET);
}


void ParserCore::SyncToStatementTerminator()
{
	if (mHasUnrecoveredError)
	{
		Recover(STATEMENT_RECOVERY_TYPESET);
		mStream.NextIf(Token::SEMICOLON);
	}
}


void ParserCore::ExpectLabelTerminator()
{
	Recover(LABEL_RECOVERY_TYPESET);
	ExpectToken(Token::COLON);
	Recover(LABEL_RECOVERY_TYPESET);
}


void ParserCore::Recover(const TokenTypeSet &recoveryTypes)
{
	if (mHasUnrecoveredError)
	{
		mStream.SkipTo(recoveryTypes);
		mHasUnrecoveredError = false;
	}
}


const Token *ParserCore::ExpectToken(Token::TokenType expectedType)
{
	const Token *token = mStream.NextIf(expectedType);
	if (token == nullptr)
	{
		PushUnrecoveredError(CompilerError::UNEXPECTED_TOKEN, mStream.Peek(), Token::GetTokenTypeName(expectedType));
	}
	return token;
}


const Token *ParserCore::ExpectToken(const TokenTypeSet &expectedTypes)
{
	const Token *token = mStream.NextIf(expectedTypes);
	if (token == nullptr)
	{
		PushUnrecoveredError(CompilerError::UNEXPECTED_TOKEN, mStream.Peek(), expectedTypes.GetName());
	}
	return token;
}


void ParserCore::ExpectNode(ParseNode *node)
{
	if (node == nullptr)
	{
		PushUnrecoveredError(CompilerError::PARSE_ERROR, mStream.Peek());
	}
}


void ParserCore::ExpectNonConstContext(CompilerError::Type errorType, const Token *context)
{
	if (mParseConstExpressions.GetTop())
	{
		PushError(errorType, context);
	}
}


void ParserCore::ExpectNonVoidType(const TypeDescriptor *typeDescriptor)
{
	if ((typeDescriptor != nullptr) && typeDescriptor->IsVoidType())
	{
		PushError(CompilerError::VOID_NOT_ALLOWED, typeDescriptor->GetContextToken());
	}
}


void ParserCore::PushUnrecoveredError(CompilerError::Type type, const Token *context, const void *arg)
{
	if (!mHasUnrecoveredError)
	{
		mErrorBuffer.PushError(type, context, arg);
		++mNumErrorsDetected;
		mHasUnrecoveredError = true;
	}
}


void ParserCore::PushError(CompilerError::Type type, const Token *context, const void *arg)
{
	if (!mHasUnrecoveredError)
	{
		mErrorBuffer.PushError(type, context, arg);
		++mNumErrorsDetected;
	}
}


ParserCore::Checkpoint ParserCore::SaveCheckpoint() const
{
	Checkpoint checkpoint;
	checkpoint.mStreamPos = mStream.GetPosition();
	checkpoint.mStorePos = mStore.size();
	checkpoint.mErrorBufferCheckpoint = mErrorBuffer.SaveCheckpoint();
	checkpoint.mNumErrorsDetected = mNumErrorsDetected;
	checkpoint.mHasUnrecoveredError = mHasUnrecoveredError;
	return checkpoint;
}


void ParserCore::RestoreCheckpoint(const Checkpoint &checkpoint)
{
	mStream.SetPosition(checkpoint.mStreamPos);
	mStore.resize(checkpoint.mStorePos);
	mErrorBuffer.RestoreCheckpoint(checkpoint.mErrorBufferCheckpoint);
	mNumErrorsDetected = checkpoint.mNumErrorsDetected;
	mHasUnrecoveredError = checkpoint.mHasUnrecoveredError;
}

}
