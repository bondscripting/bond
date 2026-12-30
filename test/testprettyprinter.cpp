#include "framework/testframework.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/stdioinputstream.h"
#include "bond/stl/vector.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/exception.h"
#include "bond/tools/parsetreeprinter.h"
#include "bond/tools/prettyprinter.h"
#include <cstring>

namespace
{

typedef Bond::Vector<char> Text;

// Large enough for the parse tree of any of the test scripts.
const size_t MAX_TEXT_LENGTH = 16 * 1024 * 1024;

enum Analysis
{
	ANALYSIS_OFF,
	ANALYSIS_ON
};


// The output of printing a script: the pretty-printed source and its parse tree.
struct PrintOutput
{
	explicit PrintOutput(Bond::Allocator &allocator):
		mSource((Text::allocator_type(&allocator))),
		mTree((Text::allocator_type(&allocator)))
	{}

	Text mSource;
	Text mTree;
};


// Replaces the text with the output of the given function.
template <typename PrintFunction>
void PrintToText(const char *assertFile, int assertLine, Text &text, PrintFunction print)
{
	text.assign(MAX_TEXT_LENGTH, '\0');
	Bond::MemoryOutputStream stream(text.data(), Bond::Stream::pos_t(text.size()));
	print(stream);
	const size_t length = size_t(stream.GetPosition());
	TestFramework::Assert(length < (text.size() - 1), assertFile, assertLine, "Printed text is too long.");
	text.resize(length);
	text.shrink_to_fit();
}


void ReadFile(const char *assertFile, int assertLine, const char *fileName, Text &text)
{
	try
	{
		Bond::StdioInputStream stream(fileName);
		Bond::InputStream &input = stream;
		const size_t length = size_t(input.GetEndPosition());
		text.assign(length, '\0');
		const size_t numRead = input.Read(text.data(), length);
		TestFramework::Assert(numRead == length, assertFile, assertLine, "Failed to read '%s'.", fileName);
	}
	catch (const Bond::Exception &e)
	{
		throw TestFramework::AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}
}


// Lexes, parses and optionally analyzes the given source, then pretty prints it with the given
// options and prints its parse tree. Asserts that the source has no compiler errors.
void PrintSource(
	const char *assertFile,
	int assertLine,
	const char *sourceName,
	const Text &source,
	Analysis analysis,
	Bond::PrettyPrinter::Verbosity verbosity,
	Bond::PrettyPrinter::ConstantFolding folding,
	PrintOutput &output)
{
	Bond::DefaultAllocator allocator;
	Bond::CompilerErrorBuffer errorBuffer;
	Bond::Lexer lexer(allocator, errorBuffer);
	auto tokenCollectionHandle = lexer.Lex(sourceName, source.data(), source.size());

	Bond::ParseNodeStore parseNodeStore((Bond::ParseNodeStore::allocator_type(&allocator)));
	Bond::Parser parser(allocator, errorBuffer, parseNodeStore);
	Bond::TranslationUnit *translationUnit = nullptr;
	if (!errorBuffer.HasErrors())
	{
		Bond::TokenStream stream = tokenCollectionHandle->GetTokenStream();
		translationUnit = parser.Parse(stream);
	}

	if (!errorBuffer.HasErrors() && (analysis == ANALYSIS_ON))
	{
		Bond::SemanticAnalyzer analyzer(errorBuffer);
		analyzer.Analyze(translationUnit);
	}

	if (errorBuffer.HasErrors())
	{
		char message[TestFramework::AssertionFailure::MESSAGE_BUFFER_LENGTH] = {};
		Bond::MemoryOutputStream errorStream(message, Bond::Stream::pos_t(sizeof(message) - 1));
		errorBuffer.Print(errorStream);
		TestFramework::Assert(false, assertFile, assertLine, "Errors in %s:\n%s", sourceName, message);
	}

	PrintToText(assertFile, assertLine, output.mSource,
		[translationUnit, verbosity, folding](Bond::OutputStream &stream)
		{
			Bond::PrettyPrinter printer;
			printer.PrintList(translationUnit, stream, verbosity, folding);
		});

	PrintToText(assertFile, assertLine, output.mTree,
		[translationUnit](Bond::OutputStream &stream)
		{
			Bond::ParseTreePrinter printer;
			printer.PrintList(translationUnit, stream);
		});
}


// Asserts that the two texts are equal, reporting the first line at which they differ.
void AssertTextEqual(
	const char *assertFile,
	int assertLine,
	const char *sourceName,
	const char *description,
	const Text &expected,
	const Text &actual)
{
	const size_t minLength = (expected.size() < actual.size()) ? expected.size() : actual.size();
	size_t index = 0;
	size_t line = 1;
	size_t lineStart = 0;
	while ((index < minLength) && (expected[index] == actual[index]))
	{
		if (expected[index] == '\n')
		{
			++line;
			lineStart = index + 1;
		}
		++index;
	}

	if ((index == minLength) && (expected.size() == actual.size()))
	{
		return;
	}

	auto lineLength = [lineStart](const Text &text)
	{
		size_t end = lineStart;
		while ((end < text.size()) && (text[end] != '\n') && ((end - lineStart) < 200))
		{
			++end;
		}
		return int(end - lineStart);
	};

	TestFramework::Assert(false, assertFile, assertLine,
		"%s: %s differs at line %d.\nExpected: '%.*s'\nActual:   '%.*s'", sourceName, description, int(line),
		lineLength(expected), expected.data() + lineStart,
		lineLength(actual), actual.data() + lineStart);
}


// Prints the script, then parses the printed source and prints it again. Asserts that the parse
// trees of the script and of the printed source are the same, and that printing the printed source
// gives the same text. Does so with both normal and minimal verbosity.
void AssertRoundTrip(const char *assertFile, int assertLine, const char *scriptName)
{
	Bond::DefaultAllocator allocator;
	Text script((Text::allocator_type(&allocator)));
	ReadFile(assertFile, assertLine, scriptName, script);

	const Bond::PrettyPrinter::Verbosity VERBOSITIES[] =
	{
		Bond::PrettyPrinter::VERBOSITY_NORMAL,
		Bond::PrettyPrinter::VERBOSITY_MINIMAL
	};

	for (const Bond::PrettyPrinter::Verbosity verbosity : VERBOSITIES)
	{
		const bool isMinimal = verbosity == Bond::PrettyPrinter::VERBOSITY_MINIMAL;

		PrintOutput original(allocator);
		PrintSource(assertFile, assertLine, scriptName, script, ANALYSIS_OFF, verbosity,
			Bond::PrettyPrinter::CONSTANT_FOLDING_OFF, original);

		PrintOutput printed(allocator);
		PrintSource(assertFile, assertLine, isMinimal ? "the minimally printed source" : "the printed source",
			original.mSource, ANALYSIS_OFF, verbosity, Bond::PrettyPrinter::CONSTANT_FOLDING_OFF, printed);

		AssertTextEqual(assertFile, assertLine, scriptName,
			isMinimal ? "The parse tree of the minimally printed source" : "The parse tree of the printed source",
			original.mTree, printed.mTree);
		AssertTextEqual(assertFile, assertLine, scriptName,
			isMinimal ? "The minimally reprinted source" : "The reprinted source",
			original.mSource, printed.mSource);
	}
}


// Prints the script with constant folding, then analyzes the printed source and prints it again
// with constant folding. Asserts that the printed source has no errors and that printing it gives
// the same text. The script must not include other files.
void AssertFoldedRoundTrip(const char *assertFile, int assertLine, const char *scriptName)
{
	Bond::DefaultAllocator allocator;
	Text script((Text::allocator_type(&allocator)));
	ReadFile(assertFile, assertLine, scriptName, script);

	PrintOutput original(allocator);
	PrintSource(assertFile, assertLine, scriptName, script, ANALYSIS_ON,
		Bond::PrettyPrinter::VERBOSITY_NORMAL, Bond::PrettyPrinter::CONSTANT_FOLDING_ON, original);

	PrintOutput printed(allocator);
	PrintSource(assertFile, assertLine, "the folded source", original.mSource, ANALYSIS_ON,
		Bond::PrettyPrinter::VERBOSITY_NORMAL, Bond::PrettyPrinter::CONSTANT_FOLDING_ON, printed);

	AssertTextEqual(assertFile, assertLine, scriptName, "The refolded source", original.mSource, printed.mSource);
}


void AssertParseTree(const char *assertFile, int assertLine, const char *source, const char *expectedTree)
{
	Bond::DefaultAllocator allocator;
	Text sourceText(source, source + strlen(source), Text::allocator_type(&allocator));
	Text expected(expectedTree, expectedTree + strlen(expectedTree), Text::allocator_type(&allocator));

	PrintOutput output(allocator);
	PrintSource(assertFile, assertLine, "the source", sourceText, ANALYSIS_OFF,
		Bond::PrettyPrinter::VERBOSITY_NORMAL, Bond::PrettyPrinter::CONSTANT_FOLDING_OFF, output);

	AssertTextEqual(assertFile, assertLine, "The source", "The parse tree", expected, output.mTree);
}


template <size_t N>
void AssertRoundTrips(const char *assertFile, int assertLine, const char *const (&scriptNames)[N])
{
	for (const char *scriptName : scriptNames)
	{
		AssertRoundTrip(assertFile, assertLine, scriptName);
	}
}


template <size_t N>
void AssertFoldedRoundTrips(const char *assertFile, int assertLine, const char *const (&scriptNames)[N])
{
	for (const char *scriptName : scriptNames)
	{
		AssertFoldedRoundTrip(assertFile, assertLine, scriptName);
	}
}

}


#define ASSERT_ROUND_TRIPS(scriptNames) \
  AssertRoundTrips(__FILE__, __LINE__, (scriptNames))

#define ASSERT_FOLDED_ROUND_TRIPS(scriptNames) \
  AssertFoldedRoundTrips(__FILE__, __LINE__, (scriptNames))

#define ASSERT_PARSE_TREE(source, expectedTree) \
  AssertParseTree(__FILE__, __LINE__, (source), (expectedTree))


DEFINE_TEST(ParserScripts)
{
	const char *const SCRIPTS[] =
	{
		"scripts/parser_DeclarativeAndExpressionStatements.bond",
		"scripts/parser_Enums.bond",
		"scripts/parser_Expressions.bond",
		"scripts/parser_ForStatements.bond",
		"scripts/parser_FunctionDeclarations.bond",
		"scripts/parser_FunctionDefinitions.bond",
		"scripts/parser_IfStatements.bond",
		"scripts/parser_IncludeDirectives.bond",
		"scripts/parser_Initializers.bond",
		"scripts/parser_JumpStatements.bond",
		"scripts/parser_Namespaces.bond",
		"scripts/parser_OperatorPrecedence.bond",
		"scripts/parser_PrintEdgeCases.bond",
		"scripts/parser_Structs.bond",
		"scripts/parser_SwitchStatements.bond",
		"scripts/parser_UsingStatements.bond",
		"scripts/parser_WhileStatements.bond",
	};
	ASSERT_ROUND_TRIPS(SCRIPTS);
}


DEFINE_TEST(SemanticAnalyzerScripts)
{
	const char *const SCRIPTS[] =
	{
		"scripts/sanalyzer_IncludeCycleA.bond",
		"scripts/sanalyzer_IncludeCycleB.bond",
		"scripts/sanalyzer_IncludeLibraries.bond",
		"scripts/sanalyzer_IncludeMissing.bond",
		"scripts/sanalyzer_IncludeRelative.bond",
		"scripts/sanalyzer_IncludeSpellings.bond",
		"scripts/sanalyzer_IncludeUser.bond",
		"scripts/sanalyzer_IncludeUserHelper.bond",
		"scripts/sanalyzer_LosslessConversions.bond",
		"scripts/sanalyzer_LossyConversions1.bond",
		"scripts/sanalyzer_LossyConversions2.bond",
		"scripts/sanalyzer_LossyConversions3.bond",
		"scripts/sanalyzer_LossyConversions4.bond",
		"scripts/sanalyzer_MultiFileA.bond",
		"scripts/sanalyzer_MultiFileB.bond",
		"scripts/sanalyzer_PointerConversions.bond",
		"scripts/sanalyzer_Shadowing.bond",
		"scripts/sanalyzer_Signedness.bond",
		"scripts/sanalyzer_StructLayout.bond",
		"scripts/sanalyzer_TypeEvaluation.bond",
		"scripts/sanalyzer_UsingLookup.bond",
		"scripts/sanalyzer_Validation.bond",
	};
	ASSERT_ROUND_TRIPS(SCRIPTS);
}


DEFINE_TEST(VmScripts)
{
	const char *const SCRIPTS[] =
	{
		"scripts/vm_ArithmeticConversions.bond",
		"scripts/vm_BaseOnTopIndexing.bond",
		"scripts/vm_BinaryOperators.bond",
		"scripts/vm_BlockCopies.bond",
		"scripts/vm_Branches.bond",
		"scripts/vm_CboLoader.bond",
		"scripts/vm_CboLoaderBinding.bond",
		"scripts/vm_CboLoaderData.bond",
		"scripts/vm_CboLoaderExt.bond",
		"scripts/vm_CboLoaderSwitch.bond",
		"scripts/vm_CodeGenOptimizations.bond",
		"scripts/vm_Collector.bond",
		"scripts/vm_ComparisonOperators.bond",
		"scripts/vm_CompoundAssignmentOperators.bond",
		"scripts/vm_Constants.bond",
		"scripts/vm_DebugCallStack.bond",
		"scripts/vm_DeepCallStack.bond",
		"scripts/vm_Enums.bond",
		"scripts/vm_FarFrameOffsets.bond",
		"scripts/vm_FunctionCalls.bond",
		"scripts/vm_FusedBranches.bond",
		"scripts/vm_FusedLoads.bond",
		"scripts/vm_GlobalData.bond",
		"scripts/vm_IncrementThroughPointer.bond",
		"scripts/vm_Initializers.bond",
		"scripts/vm_InitOrderFirst.bond",
		"scripts/vm_InitOrderInFile.bond",
		"scripts/vm_InitOrderSecond.bond",
		"scripts/vm_LibDebug.bond",
		"scripts/vm_LibIO.bond",
		"scripts/vm_LibMemory.bond",
		"scripts/vm_LineNumbers.bond",
		"scripts/vm_LineNumbersInitA.bond",
		"scripts/vm_LineNumbersInitB.bond",
		"scripts/vm_MemoryOperations.bond",
		"scripts/vm_MultiFileA.bond",
		"scripts/vm_MultiFileB.bond",
		"scripts/vm_NativeStructs.bond",
		"scripts/vm_NativeTypes.bond",
		"scripts/vm_OffsetLoads.bond",
		"scripts/vm_OffsetStores.bond",
		"scripts/vm_Pointers.bond",
		"scripts/vm_PropertyofOperators.bond",
		"scripts/vm_RuntimeErrors.bond",
		"scripts/vm_StackOperations.bond",
		"scripts/vm_Structs.bond",
		"scripts/vm_TailBreakLoops.bond",
		"scripts/vm_TypeConversions.bond",
		"scripts/vm_TypedNatives.bond",
		"scripts/vm_UnaryOperators.bond",
		"scripts/vm_ValueFirstStores.bond",
		"scripts/vm_WideTruthTests.bond",
	};
	ASSERT_ROUND_TRIPS(SCRIPTS);
}


DEFINE_TEST(StandardLibraries)
{
	const char *const SCRIPTS[] =
	{
		"lib/include/debug.bond",
		"lib/include/io.bond",
		"lib/include/math.bond",
		"lib/include/memory.bond",
		"lib/include/string.bond",
		"lib/include/type.bond",
	};
	ASSERT_ROUND_TRIPS(SCRIPTS);
}


DEFINE_TEST(FoldedConstants)
{
	// Scripts that include no other files, so that they can be analyzed on their own.
	const char *const SCRIPTS[] =
	{
		"scripts/parser_OperatorPrecedence.bond",
		"scripts/parser_PrintEdgeCases.bond",
		"scripts/vm_ArithmeticConversions.bond",
		"scripts/vm_Constants.bond",
		"scripts/vm_Enums.bond",
		"scripts/vm_TypeConversions.bond",
		"scripts/vm_UnaryOperators.bond",
	};
	ASSERT_FOLDED_ROUND_TRIPS(SCRIPTS);
}


DEFINE_TEST(ParseTreeDetails)
{
	ASSERT_PARSE_TREE(
		"native\n"
		"{\n"
		"	struct Stub<4, 4>;\n"
		"	struct Native<8> { int GetX() const; };\n"
		"}\n"
		"void F(const char * const p, int[] a, int[2][3] b)\n"
		"{\n"
		"	using namespace N;\n"
		"	using N::M;\n"
		"	A * c;\n"
		"}\n",

		"TranslationUnit\n"
		"\tNativeBlock\n"
		"\t\tStructDeclaration: Stub<4, 4> (native stub)\n"
		"\t\tStructDeclaration: Native<8> (native)\n"
		"\t\t\tFunctionDefinition\n"
		"\t\t\t\tFunctionPrototype: GetX const\n"
		"\t\t\t\t\t(return type)\n"
		"\t\t\t\t\tTypeDescriptor: value\n"
		"\t\t\t\t\t\tTypeSpecifier: int\n"
		"\tFunctionDefinition\n"
		"\t\tFunctionPrototype: F\n"
		"\t\t\t(return type)\n"
		"\t\t\tTypeDescriptor: value\n"
		"\t\t\t\tTypeSpecifier: void\n"
		"\t\t\tParameter: p\n"
		"\t\t\t\tTypeDescriptor: pointer const\n"
		"\t\t\t\t\tTypeDescriptor: value const\n"
		"\t\t\t\t\t\tTypeSpecifier: char\n"
		"\t\t\tParameter: a\n"
		"\t\t\t\tTypeDescriptor: decayed array\n"
		"\t\t\t\t\tTypeDescriptor: array\n"
		"\t\t\t\t\t\t(lengths)\n"
		"\t\t\t\t\t\tEmptyExpression\n"
		"\t\t\t\t\t\t(element)\n"
		"\t\t\t\t\t\tTypeDescriptor: value\n"
		"\t\t\t\t\t\t\tTypeSpecifier: int\n"
		"\t\t\tParameter: b\n"
		"\t\t\t\tTypeDescriptor: decayed array\n"
		"\t\t\t\t\tTypeDescriptor: array\n"
		"\t\t\t\t\t\t(lengths)\n"
		"\t\t\t\t\t\tConstantLiteralExpression: 2\n"
		"\t\t\t\t\t\tConstantLiteralExpression: 3\n"
		"\t\t\t\t\t\t(element)\n"
		"\t\t\t\t\t\tTypeDescriptor: value\n"
		"\t\t\t\t\t\t\tTypeSpecifier: int\n"
		"\t\tCompoundStatement\n"
		"\t\t\tUsingDirective: N\n"
		"\t\t\tUsingDeclaration: N::M\n"
		"\t\t\tExpressionStatement (declarator: c)\n"
		"\t\t\t\tBinaryExpression: *\n"
		"\t\t\t\t\tIdentifierExpression: A\n"
		"\t\t\t\t\tIdentifierExpression: c\n");
}


#define TEST_ITEMS                   \
  TEST_ITEM(ParserScripts)           \
  TEST_ITEM(SemanticAnalyzerScripts) \
  TEST_ITEM(VmScripts)               \
  TEST_ITEM(StandardLibraries)       \
  TEST_ITEM(FoldedConstants)         \
  TEST_ITEM(ParseTreeDetails)        \


RUN_TESTS(PrettyPrinter, TEST_ITEMS)
