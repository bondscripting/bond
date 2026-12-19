#include "framework/asserts.h"
#include "framework/testparserframework.h"
#include "bond/compiler/parsenodeutil.h"

#define ASSERT_BINARY(expression, expectedOperator) \
  AssertBinary(__FILE__, __LINE__, (expression), (expectedOperator))

#define ASSERT_UNARY(expression, expectedOperator) \
  AssertUnary(__FILE__, __LINE__, (expression), (expectedOperator))

#define ASSERT_CONDITIONAL(expression) \
  AssertConditional(__FILE__, __LINE__, (expression))


/// \brief Returns the initializer expression of the first name declared by the given top-level
/// declarative statement, or null if it doesn't have one.
static const Bond::Expression *GetInitializerExpression(const Bond::ListParseNode *declaration)
{
	const Bond::DeclarativeStatement *statement = Bond::CastNode<Bond::DeclarativeStatement>(declaration);
	if (statement == nullptr)
	{
		return nullptr;
	}
	const Bond::NamedInitializer *namedInitializer = statement->GetNamedInitializerList();
	const Bond::Initializer *initializer = (namedInitializer != nullptr) ? namedInitializer->GetInitializer() : nullptr;
	return (initializer != nullptr) ? initializer->GetExpression() : nullptr;
}


static const Bond::BinaryExpression *AssertBinary(
	const char *assertFile,
	int assertLine,
	const Bond::Expression *expression,
	Bond::Token::TokenType expectedOperator)
{
	const Bond::BinaryExpression *binary = Bond::CastNode<Bond::BinaryExpression>(expression);
	TestFramework::Assert(binary != nullptr, assertFile, assertLine,
		"Expected a binary %s expression.", Bond::Token::GetTokenTypeName(expectedOperator));
	const Bond::Token *op = binary->GetOperator();
	TestFramework::Assert(op->GetTokenType() == expectedOperator, assertFile, assertLine,
		"Expected binary operator %s, but was %s.", Bond::Token::GetTokenTypeName(expectedOperator), op->GetTokenTypeName());
	return binary;
}


static const Bond::UnaryExpression *AssertUnary(
	const char *assertFile,
	int assertLine,
	const Bond::Expression *expression,
	Bond::Token::TokenType expectedOperator)
{
	const Bond::UnaryExpression *unary = Bond::CastNode<Bond::UnaryExpression>(expression);
	TestFramework::Assert(unary != nullptr, assertFile, assertLine,
		"Expected a unary %s expression.", Bond::Token::GetTokenTypeName(expectedOperator));
	const Bond::Token *op = unary->GetOperator();
	TestFramework::Assert(op->GetTokenType() == expectedOperator, assertFile, assertLine,
		"Expected unary operator %s, but was %s.", Bond::Token::GetTokenTypeName(expectedOperator), op->GetTokenTypeName());
	return unary;
}


static const Bond::ConditionalExpression *AssertConditional(
	const char *assertFile,
	int assertLine,
	const Bond::Expression *expression)
{
	const Bond::ConditionalExpression *conditional = Bond::CastNode<Bond::ConditionalExpression>(expression);
	TestFramework::Assert(conditional != nullptr, assertFile, assertLine, "Expected a conditional expression.");
	return conditional;
}


DEFINE_PARSER_TEST(Namespaces, "scripts/parser_Namespaces.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mNamespaceDefinition = 4;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(Enums, "scripts/parser_Enums.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mEnumDeclaration = 4;
	expectedCount.mEnumerator = 9;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(FunctionDeclarations, "scripts/parser_FunctionDeclarations.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mFunctionPrototype = 4;
	expectedCount.mFunctionDefinition = 4;
	expectedCount.mCompoundStatement = 0;
	expectedCount.mParameter = 5;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(FunctionDefinitions, "scripts/parser_FunctionDefinitions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mFunctionPrototype = 8;
	expectedCount.mFunctionDefinition = 8;
	expectedCount.mCompoundStatement = 4;
	expectedCount.mParameter = 10;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(DeclarativeAndExpressionStatements, "scripts/parser_DeclarativeAndExpressionStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mDeclarativeStatement = 8;
	expectedCount.mExpressionStatement = 10;
	expectedCount.mNamedInitializer = 10;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(Initializers, "scripts/parser_Initializers.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mDeclarativeStatement = 10;
	expectedCount.mNamedInitializer = 11;
	expectedCount.mInitializer = 25;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(Structs, "scripts/parser_Structs.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mStructDeclaration = 7;
	expectedCount.mDeclarativeStatement = 7;
	expectedCount.mFunctionPrototype = 8;
	expectedCount.mFunctionDefinition = 8;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(IfStatements, "scripts/parser_IfStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mIfStatement = 8;
	expectedCount.mCompoundStatement = 2;
	expectedCount.mExpressionStatement = 11;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(WhileStatements, "scripts/parser_WhileStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mWhileStatement = 6;
	expectedCount.mCompoundStatement = 3;
	expectedCount.mExpressionStatement = 6;
	expectedCount.mUnaryExpression = 4;
	expectedCount.mBinaryExpression = 4;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(ForStatements, "scripts/parser_ForStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mForStatement = 7;
	expectedCount.mCompoundStatement = 2;
	expectedCount.mDeclarativeStatement = 3;
	expectedCount.mExpressionStatement = 11;
	expectedCount.mUnaryExpression = 5;
	expectedCount.mBinaryExpression = 4;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(SwitchStatements, "scripts/parser_SwitchStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mSwitchStatement = 1;
	expectedCount.mSwitchSection = 2;
	expectedCount.mSwitchLabel = 3;
	expectedCount.mJumpStatement = 2;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(JumpStatements, "scripts/parser_JumpStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mJumpStatement = 6;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(UsingStatements, "scripts/parser_UsingStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mUsingDirective = 9;    // lines 38, 44, 50, 56, 75, 76, 95, 96, 101
	expectedCount.mUsingDeclaration = 6;  // lines 63, 69, 81, 87, 88, 102

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(Expressions, "scripts/parser_Expressions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mCastExpression = 4;
	expectedCount.mPropertyofExpression = 5;
	expectedCount.mConditionalExpression = 4;
	expectedCount.mThisExpression = 2;
	expectedCount.mMemberExpression = 5;
	expectedCount.mArraySubscriptExpression = 1;
	expectedCount.mFunctionCallExpression = 1;
	expectedCount.mUnaryExpression = 7;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(PrintEdgeCases, "scripts/parser_PrintEdgeCases.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mUsingDeclaration = 1;
	expectedCount.mUsingDirective = 1;
	expectedCount.mEmptyExpression = 1;
	expectedCount.mCastExpression = 7;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(OperatorPrecedence, "scripts/parser_OperatorPrecedence.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::ListParseNode *declaration = translationUnit->GetExternalDeclarationList();

	// P1 = 1 + 2 * 3
	const Bond::BinaryExpression *binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_PLUS);
	ASSERT_BINARY(binary->GetRhs(), Bond::Token::OP_STAR);
	declaration = declaration->GetNextNode();

	// P2 = 1 - 2 - 3 (left associative)
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_MINUS);
	ASSERT_BINARY(binary->GetLhs(), Bond::Token::OP_MINUS);
	declaration = declaration->GetNextNode();

	// P3 = 1 << 2 + 3
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_SHIFT_LEFT);
	ASSERT_BINARY(binary->GetRhs(), Bond::Token::OP_PLUS);
	declaration = declaration->GetNextNode();

	// P4 = 1 | 2 ^ 3 & 4
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_BIT_OR);
	binary = ASSERT_BINARY(binary->GetRhs(), Bond::Token::OP_BIT_XOR);
	ASSERT_BINARY(binary->GetRhs(), Bond::Token::OP_AMP);
	declaration = declaration->GetNextNode();

	// P5 = 1 < 2 == true
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_EQUAL);
	ASSERT_BINARY(binary->GetLhs(), Bond::Token::OP_LT);
	declaration = declaration->GetNextNode();

	// P6 = true || false && false
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_LOGICAL_OR);
	ASSERT_BINARY(binary->GetRhs(), Bond::Token::OP_LOGICAL_AND);
	declaration = declaration->GetNextNode();

	// P7 = false ? 1 : true ? 2 : 3 (right associative)
	const Bond::ConditionalExpression *conditional = ASSERT_CONDITIONAL(GetInitializerExpression(declaration));
	ASSERT_CONDITIONAL(conditional->GetFalseExpression());
	declaration = declaration->GetNextNode();

	// P8 = -2 * 3
	binary = ASSERT_BINARY(GetInitializerExpression(declaration), Bond::Token::OP_STAR);
	ASSERT_UNARY(binary->GetLhs(), Bond::Token::OP_MINUS);
	declaration = declaration->GetNextNode();

	ASSERT_MESSAGE(declaration == nullptr, "Expected no more declarations.");
}


DEFINE_PARSER_TEST(IncludeDirectives, "scripts/parser_IncludeDirectives.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mIncludeDirective = 2;
	expectedCount.mFunctionDefinition = 1;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);

	const char *const EXPECTED_PATHS[] = { "math.bond", "scripts/sanalyzer_IncludeUserHelper.bond" };
	const int NUM_PATHS = sizeof(EXPECTED_PATHS) / sizeof(*EXPECTED_PATHS);

	const Bond::IncludeDirective *include = translationUnit->GetIncludeDirectiveList();
	for (int i = 0; i < NUM_PATHS; ++i)
	{
		ASSERT_FORMAT(include != nullptr, "Expected include directive for \"%s\".", EXPECTED_PATHS[i]);
		const Bond::StringView actual = include->GetIncludePath()->GetStringValue();
		ASSERT_FORMAT(actual == Bond::StringView(EXPECTED_PATHS[i]), "Expected include path \"%s\", but was \"%.*s\".",
			EXPECTED_PATHS[i], int(actual.size()), actual.data());
		include = Bond::CastNode<Bond::IncludeDirective>(include->GetNextNode());
	}
	ASSERT_MESSAGE(include == nullptr, "Expected no more include directives.");
}


DEFINE_PARSER_TEST(UnclosedFunctionErrors, "scripts/parser_UnclosedFunctionErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::END, 4},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	// The partially parsed function survives.
	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mFunctionDefinition = 1;
	expectedCount.mCompoundStatement = 1;
	expectedCount.mDeclarativeStatement = 1;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(StrayBraceErrors, "scripts/parser_StrayBraceErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::CBRACE, 2},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::CBRACE, 4},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::CBRACE, 5},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	// Each stray '}' at file scope is reported and skipped, and the declarations after it survive.
	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mFunctionDefinition = 3;
	expectedCount.mNamespaceDefinition = 1;
	expectedCount.mDeclarativeStatement = 1;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(EnumErrors, "scripts/parser_EnumErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::COMMA, 6},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OBRACE, 11},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::SEMICOLON, 20},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mDeclarativeStatement = 2;
	expectedCount.mEnumDeclaration = 3;
	expectedCount.mEnumerator = 6;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(StructErrors, "scripts/parser_StructErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INITIALIZER_NOT_ALLOWED, Bond::Token::ASSIGN, 6},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::SEMICOLON, 9},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OP_DIV, 12},
		{Bond::CompilerError::NON_NATIVE_FUNCTION_DECLARATION, Bond::Token::IDENTIFIER, 15},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OBRACE, 19},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::KEY_INT, 26},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::SEMICOLON, 32},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::COMMA, 34},
		{Bond::CompilerError::SIZE_AND_ALIGNMENT_NOT_ALLOWED, Bond::Token::CONST_INT, 37},
		{Bond::CompilerError::NATIVE_FUNCTION_DEFINITION, Bond::Token::IDENTIFIER, 43},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mDeclarativeStatement = 6;
	expectedCount.mStructDeclaration = 6;
	expectedCount.mFunctionPrototype = 4;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


DEFINE_PARSER_TEST(MiscErrors, "scripts/parser_MiscErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_CONST, Bond::Token::KEY_CONST, 3},
		{Bond::CompilerError::PARSE_ERROR, Bond::Token::OP_DIV, 5},
		{Bond::CompilerError::FUNCTION_CALL_IN_CONST_EXPRESSION, Bond::Token::OPAREN, 10},
		{Bond::CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, Bond::Token::OP_INC, 13},
		{Bond::CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, Bond::Token::OP_DEC, 16},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::IDENTIFIER, 21},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::IDENTIFIER, 22},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::KEY_INT, 23},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OBRACE, 26},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OBRACE, 27},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::OBRACE, 28},
		{Bond::CompilerError::PARSE_ERROR, Bond::Token::CPAREN, 31},
		{Bond::CompilerError::PARSE_ERROR, Bond::Token::CPAREN, 32},
		{Bond::CompilerError::PARSE_ERROR, Bond::Token::SEMICOLON, 33},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::IDENTIFIER, 36},
		{Bond::CompilerError::UNEXPECTED_TOKEN, Bond::Token::IDENTIFIER, 39},
		{Bond::CompilerError::MULTIDIMENSIONAL_ARRAY_BOUNDS, Bond::Token::OBRACKET, 44},
		{Bond::CompilerError::MULTIDIMENSIONAL_ARRAY_BOUNDS, Bond::Token::OBRACKET, 45},
		{Bond::CompilerError::ARRAY_OF_VOID, Bond::Token::OBRACKET, 51},
		{Bond::CompilerError::VOID_NOT_ALLOWED, Bond::Token::KEY_VOID, 54},
		{Bond::CompilerError::EMPTY_SWITCH_STATEMENT, Bond::Token::KEY_SWITCH, 57},
		{Bond::CompilerError::EMPTY_SWITCH_LABEL_LIST, Bond::Token::IDENTIFIER, 62},
		{Bond::CompilerError::VOID_NOT_ALLOWED, Bond::Token::KEY_VOID, 66},
		{Bond::CompilerError::CONST_NON_MEMBER_FUNCTION, Bond::Token::KEY_CONST, 67},
		{Bond::CompilerError::NON_NATIVE_FUNCTION_DECLARATION, Bond::Token::IDENTIFIER, 68},
		{Bond::CompilerError::FUNCTION_RETURNS_ARRAY, Bond::Token::IDENTIFIER, 71},
		{Bond::CompilerError::NATIVE_FUNCTION_DEFINITION, Bond::Token::IDENTIFIER, 72},
		{Bond::CompilerError::VOID_NOT_ALLOWED, Bond::Token::KEY_VOID, 77},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	Bond::ParseNodeCount expectedCount(-1);
	expectedCount.mDeclarativeStatement = 12;
	expectedCount.mIfStatement = 3;
	expectedCount.mSwitchStatement = 3;
	expectedCount.mWhileStatement = 3;
	expectedCount.mForStatement = 5;

	ASSERT_PARSE_NODE_COUNT(translationUnit, expectedCount);
}


#define TEST_ITEMS                              \
  TEST_ITEM(Namespaces)                         \
  TEST_ITEM(Enums)                              \
  TEST_ITEM(FunctionDeclarations)               \
  TEST_ITEM(FunctionDefinitions)                \
  TEST_ITEM(DeclarativeAndExpressionStatements) \
  TEST_ITEM(Initializers)                       \
  TEST_ITEM(Structs)                            \
  TEST_ITEM(IfStatements)                       \
  TEST_ITEM(WhileStatements)                    \
  TEST_ITEM(ForStatements)                      \
  TEST_ITEM(SwitchStatements)                   \
  TEST_ITEM(JumpStatements)                     \
  TEST_ITEM(UsingStatements)                    \
  TEST_ITEM(Expressions)                        \
  TEST_ITEM(PrintEdgeCases)                     \
  TEST_ITEM(OperatorPrecedence)                 \
  TEST_ITEM(IncludeDirectives)                  \
  TEST_ITEM(EnumErrors)                         \
  TEST_ITEM(StructErrors)                       \
  TEST_ITEM(MiscErrors)                         \
  TEST_ITEM(UnclosedFunctionErrors)             \
  TEST_ITEM(StrayBraceErrors)                   \


RUN_TESTS(Parser, TEST_ITEMS)
