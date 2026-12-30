#include "framework/testvmframework.h"
#include "framework/asserts.h"
#include "bond/api/libinclude.h"
#include "bond/api/libruntime.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/frontend.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/memorystreamfactory.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/exception.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"

namespace TestFramework
{

void RunVMTest(
	const char *assertFile,
	int assertLine,
	const char *scriptName,
	VMValidationFunction *validationFunction,
	const Bond::NativeBindingCollection *nativeBinding)
{
	RunVMTest(assertFile, assertLine, &scriptName, 1, validationFunction, nativeBinding);
}


void RunVMTest(
	const char *assertFile,
	int assertLine,
	const char *const *scriptNames,
	size_t numScripts,
	VMValidationFunction *validationFunction,
	const Bond::NativeBindingCollection *nativeBinding,
	bool emitDebugInfo)
{
	Assert(validationFunction != nullptr, assertFile, assertLine, "Validation function is NULL.");

	uint8_t cboBuffer[MAX_CBO_SIZE];
	const size_t cboSize = CompileScriptsToCbo(assertFile, assertLine, scriptNames, numScripts, cboBuffer, MAX_CBO_SIZE, emitDebugInfo);

	Bond::DefaultAllocator cboLoaderAllocator;
	Bond::DefaultAllocator vmAllocator;
	AllocationLeakGuard<Bond::DefaultAllocator> cboLoaderLeakGuard(
		cboLoaderAllocator, "CBO loader", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> vmLeakGuard(vmAllocator, "VM", assertFile, assertLine);

	try
	{
		Bond::CboLoader cboLoader(cboLoaderAllocator);
		Bond::AddAllLibs(cboLoader);
		if (nativeBinding != nullptr)
		{
			cboLoader.AddNativeBindingCollection(*nativeBinding);
		}
		cboLoader.AddCboFile(cboBuffer, cboSize);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		Bond::StdioStreamFactory vmStreamFactory(vmAllocator, nullptr, nullptr, false);
		CapturedOutputStream stdOut;
		CapturedOutputStream stdErr;
		Bond::VM vm(vmAllocator, *codeSegmentHandle.get(), 96 * 1024, nullptr, &stdOut, &stdErr, &vmStreamFactory);
		codeSegmentHandle.get()->CallStaticInitializers(vm);
		validationFunction(vm);
	}
	catch (const Bond::Exception &e)
	{
		throw AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}
}


void RunVMTestOnSource(
	const char *assertFile,
	int assertLine,
	const char *sourceName,
	const char *source,
	size_t sourceLength,
	VMValidationFunction *validationFunction,
	const Bond::NativeBindingCollection *nativeBinding,
	bool emitDebugInfo)
{
	Assert(validationFunction != nullptr, assertFile, assertLine, "Validation function is NULL.");

	Bond::DefaultAllocator compilerAllocator;
	Bond::DefaultAllocator cboLoaderAllocator;
	Bond::DefaultAllocator vmAllocator;
	AllocationLeakGuard<Bond::DefaultAllocator> compilerLeakGuard(compilerAllocator, "Compiler", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> cboLoaderLeakGuard(
		cboLoaderAllocator, "CBO loader", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> vmLeakGuard(vmAllocator, "VM", assertFile, assertLine);

	try
	{
		// Every function needs fewer CBO bytes than its source, plus a header and constant tables.
		const size_t bufferSize = sourceLength + (64 * 1024);
		auto cboBuffer = compilerAllocator.AllocOwned<uint8_t>(bufferSize);
		size_t cboSize = 0;

		{
			// The code generator uses the symbol tables owned by the semantic analyzer, so it must
			// outlive code generation.
			Bond::CompilerErrorBuffer errorBuffer;
			Bond::Lexer lexer(compilerAllocator, errorBuffer);
			Bond::ParseNodeStore parseNodeStore((Bond::ParseNodeStore::allocator_type(&compilerAllocator)));
			Bond::Parser parser(compilerAllocator, errorBuffer, parseNodeStore);
			Bond::SemanticAnalyzer analyzer(errorBuffer);
			Bond::TokenCollectionHandle tokenCollectionHandle = lexer.Lex(sourceName, source, sourceLength);
			Bond::TranslationUnit *translationUnit = nullptr;

			if (!errorBuffer.HasErrors())
			{
				Bond::TokenStream stream = tokenCollectionHandle->GetTokenStream();
				translationUnit = parser.Parse(stream);
			}

			if (!errorBuffer.HasErrors())
			{
				translationUnit->SetRequiresCodeGeneration(true);
				analyzer.Analyze(translationUnit);
			}

			if (!errorBuffer.HasErrors())
			{
				Bond::MemoryOutputStream cboStream(cboBuffer.get(), Bond::Stream::pos_t(bufferSize));
				Bond::CodeGenerator generator(compilerAllocator, errorBuffer);
				generator.SetEmitDebugInfo(emitDebugInfo);
				generator.Generate(translationUnit, cboStream);
				cboSize = size_t(cboStream.GetPosition());
				Assert(cboSize < bufferSize, assertFile, assertLine,
					"CBO for '%s' exceeds the %d byte buffer.", sourceName, int(bufferSize));
			}

			if (errorBuffer.HasErrors())
			{
				throw AssertionFailure(assertFile, assertLine, "Failed to compile '%s'.", sourceName);
			}
		}

		Bond::CboLoader cboLoader(cboLoaderAllocator);
		if (nativeBinding != nullptr)
		{
			cboLoader.AddNativeBindingCollection(*nativeBinding);
		}
		cboLoader.AddCboFile(cboBuffer.get(), cboSize);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		Bond::StdioStreamFactory vmStreamFactory(vmAllocator, nullptr, nullptr, false);
		CapturedOutputStream stdOut;
		CapturedOutputStream stdErr;
		Bond::VM vm(vmAllocator, *codeSegmentHandle.get(), 96 * 1024, nullptr, &stdOut, &stdErr, &vmStreamFactory);
		codeSegmentHandle.get()->CallStaticInitializers(vm);
		validationFunction(vm);
	}
	catch (const Bond::Exception &e)
	{
		throw AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}
}


size_t CompileScriptToCbo(
	const char *assertFile,
	int assertLine,
	const char *scriptName,
	uint8_t *cboBuffer,
	size_t bufferSize,
	bool emitDebugInfo)
{
	return CompileScriptsToCbo(assertFile, assertLine, &scriptName, 1, cboBuffer, bufferSize, emitDebugInfo);
}


size_t CompileScriptsToCbo(
	const char *assertFile,
	int assertLine,
	const char *const *scriptNames,
	size_t numScripts,
	uint8_t *cboBuffer,
	size_t bufferSize,
	bool emitDebugInfo)
{
	for (size_t i = 0; i < numScripts; ++i)
	{
		Assert(scriptNames[i] != nullptr, assertFile, assertLine, "Script name is NULL.");
	}

	Bond::DefaultAllocator lexerAllocator;
	Bond::DefaultAllocator parserAllocator;
	Bond::DefaultAllocator streamFactoryAllocator;
	Bond::DefaultAllocator frontEndAllocator;
	Bond::DefaultAllocator codeGeneratorAllocator;
	AllocationLeakGuard<Bond::DefaultAllocator> lexerLeakGuard(lexerAllocator, "Lexer", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> parserLeakGuard(parserAllocator, "Parser", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> streamFactoryLeakGuard(
		streamFactoryAllocator, "Stream factory", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> frontEndLeakGuard(
		frontEndAllocator, "Front end", assertFile, assertLine);
	AllocationLeakGuard<Bond::DefaultAllocator> codeGeneratorLeakGuard(
		codeGeneratorAllocator, "Code generator", assertFile, assertLine);

	size_t cboSize = 0;

	try
	{
		Bond::CompilerErrorBuffer errorBuffer;
		Bond::TokenCollectionStore tokenStore((Bond::TokenCollectionStore::allocator_type(&lexerAllocator)));
		Bond::ParseNodeStore parseNodeStore((Bond::ParseNodeStore::allocator_type(&parserAllocator)));
		Bond::Lexer lexer(lexerAllocator, errorBuffer);
		Bond::Parser parser(parserAllocator, errorBuffer, parseNodeStore);
		Bond::SemanticAnalyzer analyzer(errorBuffer);
		Bond::StdioStreamFactory streamFactory(streamFactoryAllocator, nullptr, nullptr, false);
		Bond::MemoryStreamFactory stdLibFactory(streamFactoryAllocator, Bond::INCLUDE_FILE_INDEX, &streamFactory, false);
		Bond::FrontEnd frontEnd(frontEndAllocator, tokenStore, lexer, parser, analyzer, stdLibFactory);

		for (size_t i = 0; i < numScripts; ++i)
		{
			frontEnd.AddInputFile(scriptNames[i]);
		}
		Bond::TranslationUnit *translationUnitList = frontEnd.Analyze();

		if (!errorBuffer.HasErrors())
		{
			Bond::MemoryOutputStream cboStream(cboBuffer, Bond::Stream::pos_t(bufferSize));
			Bond::CodeGenerator generator(codeGeneratorAllocator, errorBuffer);
			generator.SetEmitDebugInfo(emitDebugInfo);
			generator.Generate(translationUnitList, cboStream);
			cboSize = size_t(cboStream.GetPosition());
			Assert(cboSize < bufferSize, assertFile, assertLine,
				"CBO for '%s' exceeds the %d byte test buffer.", scriptNames[0], int(bufferSize));
		}

		if (errorBuffer.HasErrors())
		{
			throw AssertionFailure(assertFile, assertLine, "Failed to compile '%s'.", scriptNames[0]);
		}
	}
	catch (const Bond::Exception &e)
	{
		throw AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}

	return cboSize;
}


void AssertCapturedOutput(
	const char *assertFile,
	int assertLine,
	Bond::OutputStreamAdaptor &stream,
	const char *expectedOutput)
{
	CapturedOutputStream *captured = static_cast<CapturedOutputStream *>(stream.GetStream());
	const size_t length = size_t(captured->GetPosition());
	const char *buffer = captured->GetBuffer();
	Assert((length == strlen(expectedOutput)) && (memcmp(buffer, expectedOutput, length) == 0),
		assertFile, assertLine, "Expected output \"%s\", but was \"%.*s\".", expectedOutput, int(length), buffer);
	captured->SetPosition(0);
}

}
