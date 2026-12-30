#include "framework/asserts.h"
#include "framework/testlexerframework.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/stl/stringview.h"
#include "bond/systems/math.h"
#include <limits>

#define ASSERT_TOKEN(token, expectedType, expectedText, expectedLine, expectedColumn) \
  AssertToken(__FILE__, __LINE__, (token), (expectedType), (expectedText), (expectedLine), (expectedColumn))


/// \brief Asserts a token's type, text and start position. A null expectedText skips the text check.
static void AssertToken(
	const char *assertFile,
	int assertLine,
	const Bond::Token *token,
	Bond::Token::TokenType expectedType,
	const char *expectedText,
	int expectedLine,
	int expectedColumn)
{
	TestFramework::Assert(token->GetTokenType() == expectedType, assertFile, assertLine,
		"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(expectedType), token->GetTokenTypeName());

	if (expectedText != nullptr)
	{
		const Bond::StringView actual = token->GetText();
		TestFramework::Assert(actual == Bond::StringView(expectedText), assertFile, assertLine,
			"Expected text \"%s\", but was \"%.*s\".", expectedText, int(actual.size()), actual.data());
	}

	const Bond::StreamPos pos = token->GetStartPos();
	TestFramework::Assert((int(pos.line) == expectedLine) && (int(pos.column) == expectedColumn),
		assertFile, assertLine, "Expected %s at line %d column %d, but was at line %d column %d.",
		token->GetTokenTypeName(), expectedLine, expectedColumn, int(pos.line), int(pos.column));
}


DEFINE_LEXER_TEST(KeywordAndPunctuationTokens, "scripts/lexer_KeywordAndPunctuationTokens.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::Token::TokenType EXPECTED_TYPES[] =
	{
		Bond::Token::KEY_ALIGNOF,
		Bond::Token::KEY_BOOL,
		Bond::Token::KEY_BREAK,
		Bond::Token::KEY_CASE,
		Bond::Token::KEY_CAST,
		Bond::Token::KEY_CHAR,
		Bond::Token::KEY_CONST,
		Bond::Token::KEY_CONTINUE,
		Bond::Token::KEY_DEFAULT,
		Bond::Token::KEY_DO,
		Bond::Token::KEY_DOUBLE,
		Bond::Token::KEY_ELSE,
		Bond::Token::KEY_ENUM,
		Bond::Token::KEY_FLOAT,
		Bond::Token::KEY_FOR,
		Bond::Token::KEY_IF,
		Bond::Token::KEY_INCLUDE,
		Bond::Token::KEY_INT,
		Bond::Token::KEY_LONG,
		Bond::Token::KEY_NAMESPACE,
		Bond::Token::KEY_NATIVE,
		Bond::Token::KEY_RETURN,
		Bond::Token::KEY_SHORT,
		Bond::Token::KEY_SIZEOF,
		Bond::Token::KEY_STRUCT,
		Bond::Token::KEY_SWITCH,
		Bond::Token::KEY_THIS,
		Bond::Token::KEY_UCHAR,
		Bond::Token::KEY_UINT,
		Bond::Token::KEY_ULONG,
		Bond::Token::KEY_USHORT,
		Bond::Token::KEY_USING,
		Bond::Token::KEY_VOID,
		Bond::Token::KEY_WHILE,
		Bond::Token::OP_PLUS,
		Bond::Token::OP_MINUS,
		Bond::Token::OP_STAR,
		Bond::Token::OP_DIV,
		Bond::Token::OP_MOD,
		Bond::Token::OP_INC,
		Bond::Token::OP_DEC,
		Bond::Token::OP_LT,
		Bond::Token::OP_LTE,
		Bond::Token::OP_GT,
		Bond::Token::OP_GTE,
		Bond::Token::OP_SHIFT_LEFT,
		Bond::Token::OP_SHIFT_RIGHT,
		Bond::Token::OP_EQUAL,
		Bond::Token::OP_NOT_EQUAL,
		Bond::Token::OP_LOGICAL_NOT,
		Bond::Token::OP_LOGICAL_AND,
		Bond::Token::OP_LOGICAL_OR,
		Bond::Token::OP_AMP,
		Bond::Token::OP_BIT_OR,
		Bond::Token::OP_BIT_XOR,
		Bond::Token::OP_BIT_NOT,
		Bond::Token::OP_TERNARY,
		Bond::Token::OP_ARROW,
		Bond::Token::ASSIGN,
		Bond::Token::ASSIGN_SHIFT_RIGHT,
		Bond::Token::ASSIGN_SHIFT_LEFT,
		Bond::Token::ASSIGN_PLUS,
		Bond::Token::ASSIGN_MINUS,
		Bond::Token::ASSIGN_MULT,
		Bond::Token::ASSIGN_DIV,
		Bond::Token::ASSIGN_MOD,
		Bond::Token::ASSIGN_BIT_AND,
		Bond::Token::ASSIGN_BIT_OR,
		Bond::Token::ASSIGN_BIT_XOR,
		Bond::Token::OPAREN,
		Bond::Token::CPAREN,
		Bond::Token::OBRACE,
		Bond::Token::CBRACE,
		Bond::Token::OBRACKET,
		Bond::Token::CBRACKET,
		Bond::Token::PERIOD,
		Bond::Token::SEMICOLON,
		Bond::Token::SCOPE,
		Bond::Token::COLON,
		Bond::Token::COMMA,
	};

	const int NUM_TOKENS = sizeof(EXPECTED_TYPES) / sizeof(*EXPECTED_TYPES);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();

	for (int i = 0; i < NUM_TOKENS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(EXPECTED_TYPES[i] == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(EXPECTED_TYPES[i]), token->GetTokenTypeName());
	}

	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


DEFINE_LEXER_TEST(LiteralTokens, "scripts/lexer_LiteralTokens.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const bool EXPECTED_BOOLS[] = { true, false };
	const int NUM_BOOLS = sizeof(EXPECTED_BOOLS) / sizeof(*EXPECTED_BOOLS);

	const int32_t EXPECTED_INTS[] = { 98765, 07777, 0x7fffffff, int32_t(0xffffffff) };
	const int NUM_INTS = sizeof(EXPECTED_INTS) / sizeof(*EXPECTED_INTS);

	const uint32_t EXPECTED_UINTS[] = { 98765u, 07777u, 0x7fffffffu, 0xffffffffu };
	const int NUM_UINTS = sizeof(EXPECTED_UINTS) / sizeof(*EXPECTED_UINTS);

	const int64_t EXPECTED_LONGS[] = { 98765, 07777, 0x7fffffff, 0xffffffff, Bond::BOND_LONG_MAX };
	const int NUM_LONGS = sizeof(EXPECTED_LONGS) / sizeof(*EXPECTED_LONGS);

	const uint64_t EXPECTED_ULONGS[] = { 98765u, 07777u, 0x7fffffffu, 0xffffffffu, Bond::BOND_ULONG_MAX, Bond::BOND_ULONG_MAX };
	const int NUM_ULONGS = sizeof(EXPECTED_ULONGS) / sizeof(*EXPECTED_ULONGS);

	const float EXPECTED_FLOATS[] = { 3.0f, 3.0f, 3.1f, 15.75f, 1.575E1f, 1575e-2f, 2.5e-3f, 25E-4f, .0075e+2f };
	const int NUM_FLOATS = sizeof(EXPECTED_FLOATS) / sizeof(*EXPECTED_FLOATS);

	const double EXPECTED_DOUBLES[] = { 15.75, 1.575E1, 1575e-2, 2.5e-3, 25E-4, .0075e+2, 0.1, 3.141592653589793 };
	const int NUM_DOUBLES = sizeof(EXPECTED_DOUBLES) / sizeof(*EXPECTED_DOUBLES);

	const char EXPECTED_CHARS[] = { 'z', '\t', '\'', '"', '\"', '\0', 'A', 'A', '\\' };
	const int NUM_CHARS = sizeof(EXPECTED_CHARS) / sizeof(*EXPECTED_CHARS);

	const Bond::StringView EXPECTED_STRINGS[] = {
		Bond::StringView("string"),
		Bond::StringView("\""),
		Bond::StringView("\'"),
		Bond::StringView("\\"),
		Bond::StringView("\x7e \0 \176", 5),
		Bond::StringView("\a\b\f\n\r\t\v\?\'\"\\"),
		// A hex escape consumes only hex digits, so the 'x' after "\x0" is a separate character.
		Bond::StringView("\0x41", 4)
	};
	const int NUM_STRINGS = sizeof(EXPECTED_STRINGS) / sizeof(*EXPECTED_STRINGS);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();

	for (int i = 0; i < NUM_BOOLS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_BOOL == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_BOOL), token->GetTokenTypeName());

		const bool expected = EXPECTED_BOOLS[i];
		const bool actual = token->GetBoolValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", expected, actual);
	}

	const Bond::Token *nullToken = stream.Next();
	ASSERT_FORMAT(Bond::Token::CONST_NULL == nullToken->GetTokenType(),
		"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_NULL), nullToken->GetTokenTypeName());

	for (int i = 0; i < NUM_INTS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_INT == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_INT), token->GetTokenTypeName());

		const int32_t expected = EXPECTED_INTS[i];
		const int32_t actual = token->GetIntValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", expected, actual);
	}

	for (int i = 0; i < NUM_UINTS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_UINT == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_UINT), token->GetTokenTypeName());

		const uint32_t expected = EXPECTED_UINTS[i];
		const uint32_t actual = token->GetUIntValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", expected, actual);
	}

	for (int i = 0; i < NUM_LONGS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_LONG == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_LONG), token->GetTokenTypeName());

		const int64_t expected = EXPECTED_LONGS[i];
		const int64_t actual = token->GetLongValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", expected, actual);
	}

	for (int i = 0; i < NUM_ULONGS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_ULONG == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_ULONG), token->GetTokenTypeName());

		const uint64_t expected = EXPECTED_ULONGS[i];
		const uint64_t actual = token->GetULongValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", expected, actual);
	}

	for (int i = 0; i < NUM_FLOATS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_FLOAT == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_FLOAT), token->GetTokenTypeName());

		const float expected = EXPECTED_FLOATS[i];
		const float actual = token->GetFloatValue();
		ASSERT_FORMAT(Bond::Abs(actual - expected) <= (Bond::Abs(expected) * std::numeric_limits<float>::epsilon()),
			"Expected %.9g, but was %.9g.", double(expected), double(actual));
	}

	for (int i = 0; i < NUM_DOUBLES; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_DOUBLE == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_DOUBLE), token->GetTokenTypeName());

		const double expected = EXPECTED_DOUBLES[i];
		const double actual = token->GetDoubleValue();
		ASSERT_FORMAT(expected == actual, "Expected %.17g, but was %.17g.", expected, actual);
	}

	for (int i = 0; i < NUM_CHARS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_CHAR == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_CHAR), token->GetTokenTypeName());

		const int32_t expected = EXPECTED_CHARS[i];
		const int32_t actual = token->GetIntValue();
		ASSERT_FORMAT(expected == actual, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", expected, actual);
	}

	for (int i = 0; i < NUM_STRINGS; ++i)
	{
		const Bond::Token *token = stream.Next();
		ASSERT_FORMAT(Bond::Token::CONST_STRING == token->GetTokenType(),
			"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::CONST_STRING), token->GetTokenTypeName());

		const Bond::StringView &expected = EXPECTED_STRINGS[i];
		const Bond::StringView actual = token->GetStringValue();
		ASSERT_FORMAT(expected == actual, "Expected \"%.*s\", but was \"%.*s\".",
			int(expected.size()), expected.data(), int(actual.size()), actual.data());
	}

	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


DEFINE_LEXER_TEST(InvalidTokens, "scripts/lexer_InvalidTokens.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_INT, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_OCTAL_INT, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_HEX_INT, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_FLOAT, Bond::Token::INVALID, 2},
		{Bond::CompilerError::INVALID_FLOAT, Bond::Token::INVALID, 2},
		{Bond::CompilerError::INVALID_FLOAT, Bond::Token::INVALID, 2},
		{Bond::CompilerError::INVALID_FLOAT, Bond::Token::INVALID, 2},
		{Bond::CompilerError::INVALID_FLOAT, Bond::Token::INVALID, 2},
		{Bond::CompilerError::EMPTY_CHARACTER_CONSTANT, Bond::Token::INVALID, 3},
		{Bond::CompilerError::MULTI_CHARACTER_CONSTANT, Bond::Token::INVALID, 3},
		{Bond::CompilerError::INVALID_ESCAPE, Bond::Token::INVALID, 3},
		{Bond::CompilerError::MULTI_CHARACTER_CONSTANT, Bond::Token::INVALID, 3},
		{Bond::CompilerError::INVALID_ESCAPE, Bond::Token::INVALID, 3},
		{Bond::CompilerError::MISSING_HEX_ESCAPE, Bond::Token::INVALID, 4},
		{Bond::CompilerError::MISSING_HEX_ESCAPE, Bond::Token::INVALID, 4},
		{Bond::CompilerError::OCTAL_ESCAPE_RANGE, Bond::Token::INVALID, 5},
		{Bond::CompilerError::HEX_ESCAPE_RANGE, Bond::Token::INVALID, 5},
		{Bond::CompilerError::OCTAL_ESCAPE_RANGE, Bond::Token::INVALID, 5},
		{Bond::CompilerError::HEX_ESCAPE_RANGE, Bond::Token::INVALID, 5},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 6},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 7},
		{Bond::CompilerError::INT_OUT_OF_RANGE, Bond::Token::INVALID, 7},
		{Bond::CompilerError::FLOAT_OUT_OF_RANGE, Bond::Token::INVALID, 7},
		{Bond::CompilerError::FLOAT_OUT_OF_RANGE, Bond::Token::INVALID, 7},
		{Bond::CompilerError::INVALID_HEX_INT, Bond::Token::INVALID, 8},
		{Bond::CompilerError::INVALID_HEX_INT, Bond::Token::INVALID, 8},
		{Bond::CompilerError::INVALID_HEX_INT, Bond::Token::INVALID, 8},
		{Bond::CompilerError::INVALID_HEX_INT, Bond::Token::INVALID, 8},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_LEXER_TEST(ReservedKeywords, "scripts/lexer_ReservedKeywords.bond")
{
	// The script has one reserved keyword per line.
	const size_t NUM_ERRORS = 29;
	TestFramework::ExpectedCompilerError expectedErrors[NUM_ERRORS];

	for (size_t i = 0; i < NUM_ERRORS; ++i)
	{
		expectedErrors[i] = {Bond::CompilerError::RESERVED_KEYWORD, Bond::Token::INVALID, i + 1};
	}

	ASSERT_COMPILER_ERRORS(errorBuffer, expectedErrors, NUM_ERRORS);
}


DEFINE_LEXER_TEST(UnterminatedCharacter,"scripts/lexer_UnterminatedCharacter.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNTERMINATED_CHARACTER, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_LEXER_TEST(UnterminatedString, "scripts/lexer_UnterminatedString.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNTERMINATED_STRING, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_LEXER_TEST(UnterminatedComment, "scripts/lexer_UnterminatedComment.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNTERMINATED_COMMENT, Bond::Token::INVALID, 3},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_LEXER_TEST(EndOfStream1, "scripts/lexer_EndOfStream1.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();

	ASSERT_FORMAT(stream.GetLength() == 2, "Expected 2 tokens but found %d.", stream.GetLength());

	const Bond::Token *token = stream.Next();
	ASSERT_FORMAT(Bond::Token::KEY_BREAK == token->GetTokenType(),
		"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::KEY_BREAK), token->GetTokenTypeName());

	stream.SetPosition(1);
	token = stream.Next();
	ASSERT_FORMAT(Bond::Token::END == token->GetTokenType(),
		"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::END), token->GetTokenTypeName());

	Bond::StreamPos pos = token->GetStartPos();
	ASSERT_FORMAT((pos.line == 3) && (pos.column == 2),
		"Expected EOF at line 3 column 2 but was at line %d column %d.", int(pos.line), int(pos.column));
}


DEFINE_LEXER_TEST(EndOfStream2, "scripts/lexer_EndOfStream2.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();

	ASSERT_FORMAT(stream.GetLength() == 1, "Expected 1 token but found %d.", stream.GetLength());

	const Bond::Token *token = stream.Next();
	ASSERT_FORMAT(Bond::Token::END == token->GetTokenType(),
		"Expected %s, but was %s.", Bond::Token::GetTokenTypeName(Bond::Token::END), token->GetTokenTypeName());

	Bond::StreamPos pos = token->GetStartPos();
	ASSERT_FORMAT((pos.line == 1) && (pos.column == 2),
		"Expected EOF at line 1 column 2 but was at line %d column %d.", int(pos.line), int(pos.column));
}


DEFINE_LEXER_TEST(IdentifiersAndPositions, "scripts/lexer_IdentifiersAndPositions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "foo", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "_bar", 1, 5);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "baz9", 1, 10);
	// A keyword prefix must not be split off an identifier.
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "intx", 2, 3);
	ASSERT_TOKEN(stream.Next(), Bond::Token::KEY_INT, "int", 2, 8);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x_1", 2, 12);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// C-style comments don't nest: the first "*/" closes the comment, so "b */" is lexed as tokens.
DEFINE_LEXER_BUFFER_TEST(Comments, "a /* /* */ b */ c")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "a", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "b", 1, 12);
	ASSERT_TOKEN(stream.Next(), Bond::Token::OP_STAR, "*", 1, 14);
	ASSERT_TOKEN(stream.Next(), Bond::Token::OP_DIV, "/", 1, 15);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "c", 1, 17);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// A line comment that ends at end of file, with no trailing newline.
DEFINE_LEXER_BUFFER_TEST(LineCommentAtEof, "x // no newline")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_FORMAT(stream.GetLength() == 2, "Expected 2 tokens but found %d.", stream.GetLength());
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::END, nullptr, 1, 17);
}


// CRLF line endings: '\r' is whitespace and must not skew line or column tracking.
DEFINE_LEXER_BUFFER_TEST(CrlfLineEndings, "a\r\n  b\r\n\r\nc")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "a", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "b", 2, 3);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "c", 4, 1);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


#define ASSERT_ERROR_MESSAGE(errorBuffer, index, expectedMessage) \
  AssertErrorMessage(__FILE__, __LINE__, (errorBuffer), (index), (expectedMessage))


/// \brief Asserts the full printed message of the error at the given index, including its location.
static void AssertErrorMessage(
	const char *assertFile,
	int assertLine,
	const Bond::CompilerErrorBuffer &errorBuffer,
	size_t index,
	const char *expectedMessage)
{
	char buffer[256];
	Bond::MemoryOutputStream stream(buffer, Bond::Stream::pos_t(sizeof(buffer)));
	errorBuffer.GetEntry(index).Print(stream);
	const Bond::StringView actual(buffer, size_t(stream.GetPosition()));
	const Bond::StringView expected(expectedMessage);
	TestFramework::Assert(actual == expected, assertFile, assertLine, "Expected message \"%.*s\", but was \"%.*s\".",
		int(expected.size()), expected.data(), int(actual.size()), actual.data());
}


// Source files may start with a UTF-8 byte order mark. It is skipped and does not count as a column.
// The non-ASCII bytes in these tests are written as escapes, since MSVC reads source files using the
// system code page unless /utf-8 is specified.
DEFINE_LEXER_BUFFER_TEST(Utf8ByteOrderMark, "\xEF\xBB\xBF" "int x;\nfoo")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::KEY_INT, "int", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x", 1, 5);
	ASSERT_TOKEN(stream.Next(), Bond::Token::SEMICOLON, ";", 1, 6);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "foo", 2, 1);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// A byte order mark is only recognized at the start of the file.
DEFINE_LEXER_BUFFER_TEST(Utf8ByteOrderMarkNotAtStart, "x \xEF\xBB\xBF")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_CHARACTER, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0, "Utf8ByteOrderMarkNotAtStart(1,3): error : Invalid character '\xEF\xBB\xBF' (U+FEFF). [INVALID_CHARACTER]");
}


// UTF-8 is already passed through unchanged in string literals and comments.
DEFINE_LEXER_BUFFER_TEST(Utf8StringsAndComments, "// caf\xC3\xA9\n\"caf\xC3\xA9 \xE2\x86\x92 \xF0\x9F\x98\x80\" /* \xE6\x97\xA5 */ x")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	const Bond::Token *token = stream.Next();
	ASSERT_TOKEN(token, Bond::Token::CONST_STRING, nullptr, 2, 1);
	const Bond::StringView expected("caf\xC3\xA9 \xE2\x86\x92 \xF0\x9F\x98\x80");
	ASSERT_MESSAGE(token->GetStringValue() == expected, "Expected the string's UTF-8 bytes to be preserved.");
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x", 2, 20);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// Characters that can't start a token are reported once each, even when they are multi-byte.
// Identifiers and numbers end before a non-ASCII character rather than absorbing it.
DEFINE_LEXER_BUFFER_TEST(Utf8InvalidCharacters, "a @ \xC3\xA9 x\xE2\x86\x92y 12\xC3\xA9")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_CHARACTER, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_CHARACTER, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_CHARACTER, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_CHARACTER, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0, "Utf8InvalidCharacters(1,3): error : Invalid character '@' (U+0040). [INVALID_CHARACTER]");
	ASSERT_ERROR_MESSAGE(errorBuffer, 1, "Utf8InvalidCharacters(1,5): error : Invalid character '\xC3\xA9' (U+00E9). [INVALID_CHARACTER]");

	// Columns count code points, so each multi-byte character occupies a single column.
	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "a", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "@", 1, 3);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\xC3\xA9", 1, 5);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x", 1, 7);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\xE2\x86\x92", 1, 8);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "y", 1, 9);
	ASSERT_TOKEN(stream.Next(), Bond::Token::CONST_INT, "12", 1, 11);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\xC3\xA9", 1, 13);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// Malformed UTF-8: a stray lead byte, a truncated sequence, orphaned continuation bytes, an overlong
// encoding of '/' and an encoded UTF-16 surrogate.
DEFINE_LEXER_BUFFER_TEST(Utf8InvalidSequences, "\xFF \xC3 \x80\x80 \xC0\xAF \xED\xA0\x80")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


// Invalid UTF-8 is reported inside string literals, character literals and comments. Comments are not
// tokens, so an invalid sequence within one is reported as a token of its own, and the comment resumes.
DEFINE_LEXER_BUFFER_TEST(Utf8InvalidInLiteralsAndComments, "\"a\xC3\" // b\xFF" "c\n/* \xE2\x82 */ x '\xC3'")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 2},
		{Bond::CompilerError::INVALID_UTF8, Bond::Token::INVALID, 2},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\"a\xC3\"", 1, 1);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\xFF", 1, 10);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "\xE2\x82", 2, 4);
	ASSERT_TOKEN(stream.Next(), Bond::Token::IDENTIFIER, "x", 2, 9);
	ASSERT_TOKEN(stream.Next(), Bond::Token::INVALID, "'\xC3'", 2, 11);
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


// \u and \U escapes are encoded in UTF-8. In character literals, they must be ASCII.
DEFINE_LEXER_BUFFER_TEST(UnicodeEscapes, "\"\\u00e9\\U0001F600\\u0041z\" '\\u0041'")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	const Bond::Token *token = stream.Next();
	ASSERT_TOKEN(token, Bond::Token::CONST_STRING, nullptr, 1, 1);
	const Bond::StringView expected("\xC3\xA9\xF0\x9F\x98\x80" "Az");
	const Bond::StringView actual = token->GetStringValue();
	ASSERT_FORMAT(expected == actual, "Expected \"%.*s\", but was \"%.*s\".",
		int(expected.size()), expected.data(), int(actual.size()), actual.data());

	token = stream.Next();
	ASSERT_TOKEN(token, Bond::Token::CONST_CHAR, nullptr, 1, 27);
	ASSERT_FORMAT(token->GetIntValue() == 'A', "Expected 65, but was %" BOND_PRId32 ".", token->GetIntValue());
	ASSERT_MESSAGE(stream.Next()->GetTokenType() == Bond::Token::END, "Expected end of stream.");
}


DEFINE_LEXER_BUFFER_TEST(UnicodeEscapeErrors, "\"\\u12\" \"\\uD800\" \"\\U00110000\" '\\u00E9' '\\u12'")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_UNICODE_ESCAPE, Bond::Token::INVALID, 1},
		{Bond::CompilerError::UNICODE_ESCAPE_RANGE, Bond::Token::INVALID, 1},
		{Bond::CompilerError::UNICODE_ESCAPE_RANGE, Bond::Token::INVALID, 1},
		{Bond::CompilerError::NON_ASCII_CHARACTER_CONSTANT, Bond::Token::INVALID, 1},
		{Bond::CompilerError::INVALID_UNICODE_ESCAPE, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 3, "UnicodeEscapeErrors(1,30): error : Character constant '\\u00E9' is U+00E9, "
		"which is 2 bytes in UTF-8. A char holds a single byte; use a string literal. [NON_ASCII_CHARACTER_CONSTANT]");
}


// A character literal can't hold a multi-byte UTF-8 character.
DEFINE_LEXER_BUFFER_TEST(NonAsciiCharLiteral, "'\xC3\xA9' '\xE2\x82\xAC'")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::NON_ASCII_CHARACTER_CONSTANT, Bond::Token::INVALID, 1},
		{Bond::CompilerError::NON_ASCII_CHARACTER_CONSTANT, Bond::Token::INVALID, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0, "NonAsciiCharLiteral(1,1): error : Character constant '\xC3\xA9' is U+00E9, "
		"which is 2 bytes in UTF-8. A char holds a single byte; use a string literal. [NON_ASCII_CHARACTER_CONSTANT]");
	ASSERT_ERROR_MESSAGE(errorBuffer, 1, "NonAsciiCharLiteral(1,5): error : Character constant '\xE2\x82\xAC' is U+20AC, "
		"which is 3 bytes in UTF-8. A char holds a single byte; use a string literal. [NON_ASCII_CHARACTER_CONSTANT]");
}


// \x and octal escapes still produce arbitrary bytes, even ones that aren't valid UTF-8.
DEFINE_LEXER_BUFFER_TEST(RawByteEscapes, "\"\\xFF\\200\\x41\"")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	const Bond::Token *token = stream.Next();
	ASSERT_TOKEN(token, Bond::Token::CONST_STRING, nullptr, 1, 1);
	ASSERT_MESSAGE(token->GetStringValue() == Bond::StringView("\xFF\x80" "A"), "Expected the bytes FF 80 41.");
}


// Files with a UTF-16 or UTF-32 byte order mark produce a single error and no tokens.
DEFINE_LEXER_BUFFER_TEST(Utf16LEByteOrderMark, "\xFF\xFE" "i\0n\0t\0")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNSUPPORTED_ENCODING, Bond::Token::END, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0,
		"Utf16LEByteOrderMark(1,2): error : Source file is encoded as UTF-16LE. Bond source files must be UTF-8. [UNSUPPORTED_ENCODING]");

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	ASSERT_FORMAT(stream.GetLength() == 1, "Expected 1 token but found %d.", stream.GetLength());
}


DEFINE_LEXER_BUFFER_TEST(Utf16BEByteOrderMark, "\xFE\xFF" "\0i\0n\0t")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNSUPPORTED_ENCODING, Bond::Token::END, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0,
		"Utf16BEByteOrderMark(1,2): error : Source file is encoded as UTF-16BE. Bond source files must be UTF-8. [UNSUPPORTED_ENCODING]");
}


DEFINE_LEXER_BUFFER_TEST(Utf32LEByteOrderMark, "\xFF\xFE\0\0" "i\0\0\0")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNSUPPORTED_ENCODING, Bond::Token::END, 1},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_ERROR_MESSAGE(errorBuffer, 0,
		"Utf32LEByteOrderMark(1,2): error : Source file is encoded as UTF-32LE. Bond source files must be UTF-8. [UNSUPPORTED_ENCODING]");
}


DEFINE_LEXER_BUFFER_TEST(DiagnosticFormat, "x\n  foo")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::TokenStream stream = tokenCollection.GetTokenStream();
	stream.Next();
	const Bond::Token *token = stream.Next();

	Bond::CompilerErrorBuffer buffer;
	buffer.PushError(Bond::CompilerError::PARSE_ERROR, token);
	buffer.PushWarning(Bond::CompilerError::UNREACHABLE_CODE, token);
	buffer.PushError(Bond::CompilerError::INPUT_FILE_NOT_FOUND, nullptr, "foo.bond");
	ASSERT_ERROR_MESSAGE(buffer, 0, "DiagnosticFormat(2,3): error : Parse error near 'foo'. [PARSE_ERROR]");
	ASSERT_ERROR_MESSAGE(buffer, 1, "DiagnosticFormat(2,3): warning : Unreachable code. [UNREACHABLE_CODE]");
	ASSERT_ERROR_MESSAGE(buffer, 2, "error : Failed to open input file 'foo.bond'. [INPUT_FILE_NOT_FOUND]");
}


#define ASSERT_COUNTS(errorBuffer, numEntries, numErrors, numWarnings, numDropped) \
  AssertCounts(__FILE__, __LINE__, (errorBuffer), (numEntries), (numErrors), (numWarnings), (numDropped))


/// \brief Asserts the numbers of errors and warnings that a CompilerErrorBuffer reports.
static void AssertCounts(
	const char *assertFile,
	int assertLine,
	const Bond::CompilerErrorBuffer &errorBuffer,
	size_t numEntries,
	size_t numErrors,
	size_t numWarnings,
	size_t numDropped)
{
	TestFramework::Assert(
		(errorBuffer.GetNumEntries() == numEntries) && (errorBuffer.GetNumErrors() == numErrors) &&
		(errorBuffer.GetNumWarnings() == numWarnings) && (errorBuffer.GetNumDropped() == numDropped),
		assertFile, assertLine,
		"Expected %d entries, %d errors, %d warnings and %d dropped, but found %d, %d, %d and %d.",
		int(numEntries), int(numErrors), int(numWarnings), int(numDropped),
		int(errorBuffer.GetNumEntries()), int(errorBuffer.GetNumErrors()),
		int(errorBuffer.GetNumWarnings()), int(errorBuffer.GetNumDropped()));
	TestFramework::Assert(errorBuffer.HasErrors() == (numErrors > 0), assertFile, assertLine,
		"Expected HasErrors() to depend on errors only.");
}


DEFINE_LEXER_BUFFER_TEST(ErrorBufferSeverity, "x")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	Bond::CompilerErrorBuffer source;
	source.PushWarning(Bond::CompilerError::UNREACHABLE_CODE);
	ASSERT_COUNTS(source, 1, 0, 1, 0);
	source.PushError(Bond::CompilerError::INTERNAL_ERROR);
	source.PushErrorInt(Bond::CompilerError::DUPLICATE_CASE_IN_SWITCH, nullptr, 7);
	ASSERT_COUNTS(source, 3, 2, 1, 0);

	Bond::CompilerErrorBuffer buffer;
	buffer.Append(source);
	ASSERT_COUNTS(buffer, 3, 2, 1, 0);
	ASSERT_MESSAGE(buffer.GetEntry(0).GetSeverity() == Bond::CompilerError::DIAGNOSTIC_WARNING, "Expected a warning.");
	ASSERT_MESSAGE(buffer.GetEntry(1).GetSeverity() == Bond::CompilerError::DIAGNOSTIC_ERROR, "Expected an error.");

	// Turning warnings into errors applies to pushed and appended warnings, and survives a reset.
	buffer.SetWarningsAsErrors(true);
	buffer.Reset();
	ASSERT_COUNTS(buffer, 0, 0, 0, 0);
	buffer.PushWarning(Bond::CompilerError::UNREACHABLE_CODE);
	ASSERT_COUNTS(buffer, 1, 1, 0, 0);
	ASSERT_ERROR_MESSAGE(buffer, 0, "error : Unreachable code. [UNREACHABLE_CODE]");
	buffer.Append(source);
	ASSERT_COUNTS(buffer, 4, 4, 0, 0);
	ASSERT_ERROR_MESSAGE(buffer, 1, "error : Unreachable code. [UNREACHABLE_CODE]");
}


DEFINE_LEXER_BUFFER_TEST(ErrorBufferOverflow, "x")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const size_t CAPACITY = 64;
	Bond::CompilerErrorBuffer source;
	for (size_t i = 0; i < CAPACITY; ++i)
	{
		source.PushWarning(Bond::CompilerError::UNREACHABLE_CODE);
	}
	ASSERT_COUNTS(source, CAPACITY, 0, CAPACITY, 0);

	// An error that is dropped because warnings filled the buffer must still stop compilation.
	const Bond::CompilerErrorBuffer::Checkpoint checkpoint = source.SaveCheckpoint();
	source.PushError(Bond::CompilerError::INTERNAL_ERROR);
	ASSERT_COUNTS(source, CAPACITY, 1, CAPACITY, 1);

	char text[8192];
	Bond::MemoryOutputStream stream(text, Bond::Stream::pos_t(sizeof(text)));
	source.Print(stream);
	const size_t length = size_t(stream.GetPosition());
	const Bond::StringView expected("[UNREACHABLE_CODE]\n1 more diagnostic was not shown.\n");
	ASSERT_MESSAGE((length < sizeof(text)) && (length >= expected.size()) &&
		(Bond::StringView(text + length - expected.size(), expected.size()) == expected),
		"Expected the number of dropped diagnostics to be printed last.");

	source.RestoreCheckpoint(checkpoint);
	ASSERT_COUNTS(source, CAPACITY, 0, CAPACITY, 0);

	source.PushError(Bond::CompilerError::INTERNAL_ERROR);
	source.PushWarning(Bond::CompilerError::UNREACHABLE_CODE);
	ASSERT_COUNTS(source, CAPACITY, 1, CAPACITY + 1, 2);

	// What the other buffer dropped is still counted, even when this one has room.
	Bond::CompilerErrorBuffer buffer;
	buffer.Append(source);
	ASSERT_COUNTS(buffer, CAPACITY, 1, CAPACITY + 1, 2);
	buffer.Append(source);
	ASSERT_COUNTS(buffer, CAPACITY, 2, 2 * (CAPACITY + 1), CAPACITY + 4);

	buffer.Reset();
	ASSERT_COUNTS(buffer, 0, 0, 0, 0);
	buffer.SetWarningsAsErrors(true);
	buffer.Append(source);
	ASSERT_COUNTS(buffer, CAPACITY, CAPACITY + 2, 0, 2);
}


#define TEST_ITEMS                       \
  TEST_ITEM(KeywordAndPunctuationTokens) \
  TEST_ITEM(LiteralTokens)               \
  TEST_ITEM(InvalidTokens)               \
  TEST_ITEM(ReservedKeywords)            \
  TEST_ITEM(UnterminatedCharacter)       \
  TEST_ITEM(UnterminatedString)          \
  TEST_ITEM(UnterminatedComment)         \
  TEST_ITEM(EndOfStream1)                \
  TEST_ITEM(EndOfStream2)                \
  TEST_ITEM(IdentifiersAndPositions)     \
  TEST_ITEM(Comments)                    \
  TEST_ITEM(LineCommentAtEof)            \
  TEST_ITEM(CrlfLineEndings)             \
  TEST_ITEM(Utf8ByteOrderMark)           \
  TEST_ITEM(Utf8ByteOrderMarkNotAtStart) \
  TEST_ITEM(Utf8StringsAndComments)      \
  TEST_ITEM(Utf8InvalidCharacters)       \
  TEST_ITEM(Utf8InvalidSequences)        \
  TEST_ITEM(Utf8InvalidInLiteralsAndComments) \
  TEST_ITEM(UnicodeEscapes)              \
  TEST_ITEM(UnicodeEscapeErrors)         \
  TEST_ITEM(NonAsciiCharLiteral)         \
  TEST_ITEM(RawByteEscapes)              \
  TEST_ITEM(Utf16LEByteOrderMark)        \
  TEST_ITEM(Utf16BEByteOrderMark)        \
  TEST_ITEM(Utf32LEByteOrderMark)        \
  TEST_ITEM(DiagnosticFormat)            \
  TEST_ITEM(ErrorBufferSeverity)         \
  TEST_ITEM(ErrorBufferOverflow)         \


RUN_TESTS(Lexer, TEST_ITEMS)
