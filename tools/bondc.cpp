#include "bond/api/libinclude.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/frontend.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/memorystreamfactory.h"
#include "bond/io/stdiooutputstream.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/stl/list.h"
#include "bond/tools/commandline.h"
#include "bond/tools/nativebindinggenerator.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/exception.h"
#include "bond/version.h"
#include <cstdio>
#include <cstring>
#include <exception>

typedef Bond::List<Bond::StdioStreamFactory> StreamFactoryList;

int main(int argc, const char *argv[])
{
	Bond::DefaultAllocator argAllocator;
	Bond::Utf8ConsoleOutput consoleOutput;
	Bond::CommandLineArgs commandLine(argAllocator, argc, argv);
	argc = commandLine.GetArgc();
	argv = commandLine.GetArgv();

	bool error = false;

	try
	{
		Bond::PointerSize pointerSize = Bond::BOND_NATIVE_POINTER_SIZE;
		Bond::DefaultAllocator allocator;
		Bond::CompilerErrorBuffer errorBuffer;
		Bond::TokenCollectionStore tokenStore((Bond::TokenCollectionStore::allocator_type(&allocator)));
		Bond::ParseNodeStore parseNodeStore((Bond::ParseNodeStore::allocator_type(&allocator)));
		Bond::Lexer lexer(allocator, errorBuffer);
		Bond::Parser parser(allocator, errorBuffer, parseNodeStore);
		Bond::SemanticAnalyzer analyzer(errorBuffer);
		StreamFactoryList factoryList((StreamFactoryList::allocator_type(&allocator)));
		// The factories return null for missing files, so the FrontEnd can report them as compiler
		// errors with the location of the include directive.
		factoryList.emplace_back(allocator, nullptr, nullptr, false);
		Bond::MemoryStreamFactory stdIncludeFactory(allocator, Bond::INCLUDE_FILE_INDEX, &factoryList.back(), false);
		Bond::FrontEnd frontEnd(allocator, tokenStore, lexer, parser, analyzer, stdIncludeFactory);
		const char *cboFileName = nullptr;
		const char *cppFileName = nullptr;
		const char *hFileName = nullptr;
		const char *bindingCollectionName = nullptr;
		const char *includeName = nullptr;
		const char *exportMacro = nullptr;
		const char *exportHeader = nullptr;
		const char *nativeHeader = nullptr;
		bool generateBindings = false;
		bool pointerSizeSet = false;
		bool emitDebugInfo = false;
		int inputFileCount = 0;

		for (int i = 1; i < argc; ++i)
		{
			if (strcmp(argv[i], "-b") == 0)
			{
				if (bindingCollectionName != nullptr)
				{
					fprintf(stderr, "Option '-b' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					bindingCollectionName = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -b\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-c") == 0)
			{
				if (cppFileName != nullptr)
				{
					fprintf(stderr, "Option '-c' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					cppFileName = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -c\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-h") == 0)
			{
				if (hFileName != nullptr)
				{
					fprintf(stderr, "Option '-h' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					hFileName = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -h\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-i") == 0)
			{
				if (includeName != nullptr)
				{
					fprintf(stderr, "Option '-i' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					includeName = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -i\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-e") == 0)
			{
				if (exportMacro != nullptr)
				{
					fprintf(stderr, "Option '-e' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					exportMacro = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -e\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-x") == 0)
			{
				if (exportHeader != nullptr)
				{
					fprintf(stderr, "Option '-x' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					exportHeader = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -x\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-t") == 0)
			{
				if (nativeHeader != nullptr)
				{
					fprintf(stderr, "Option '-t' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					nativeHeader = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -t\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-I") == 0)
			{
				if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					auto &prev = factoryList.back();
					factoryList.emplace_back(allocator, argv[++i], nullptr, false);
					prev.SetDelegateFactory(&factoryList.back());
				}
				else
				{
					fprintf(stderr, "Missing argument to -I\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-o") == 0)
			{
				if (cboFileName != nullptr)
				{
					fprintf(stderr, "Option '-o' specified more than once\n");
					error = true;
				}
				else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
				{
					cboFileName = argv[++i];
				}
				else
				{
					fprintf(stderr, "Missing argument to -o\n");
					error = true;
				}
			}
			else if (strcmp(argv[i], "-p32") == 0)
			{
				if (pointerSizeSet)
				{
					fprintf(stderr, "Conflicting options -p32/-p64\n");
					error = true;
				}
				else
				{
					pointerSize = Bond::POINTER_32BIT;
					pointerSizeSet = true;
				}
			}
			else if (strcmp(argv[i], "-p64") == 0)
			{
				if (pointerSizeSet)
				{
					fprintf(stderr, "Conflicting options -p32/-p64\n");
					error = true;
				}
				else
				{
					pointerSize = Bond::POINTER_64BIT;
					pointerSizeSet = true;
				}
			}
			else if (strcmp(argv[i], "-g") == 0)
			{
				emitDebugInfo = true;
			}
			else if (strcmp(argv[i], "-v") == 0)
			{
				printf("%s\n", Bond::VERSION_STRING);
				return 0;
			}
			else if (strcmp(argv[i], "-Werror") == 0)
			{
				errorBuffer.SetWarningsAsErrors(true);
			}
			else if (argv[i][0] == '-')
			{
				fprintf(stderr, "Unknown option '%s'\n", argv[i]);
				error = true;
			}
			else
			{
				frontEnd.AddInputFile(argv[i]);
				++inputFileCount;
			}
		}

		if (inputFileCount == 0)
		{
			fprintf(stderr, "No input files specified\n");
			error = true;
		}

		if ((cppFileName != nullptr) || (hFileName != nullptr) || (bindingCollectionName != nullptr) || (includeName != nullptr))
		{
			if ((cppFileName == nullptr) || (hFileName == nullptr) || (bindingCollectionName == nullptr) || (includeName == nullptr))
			{
				fprintf(stderr, "Options -b -c -h and -i must all be specified together.\n");
				error = true;
			}
			else
			{
				generateBindings = true;
			}
		}

		if (!generateBindings && ((exportMacro != nullptr) || (exportHeader != nullptr) || (nativeHeader != nullptr)))
		{
			fprintf(stderr, "Options -e, -t and -x require -b -c -h and -i.\n");
			error = true;
		}

		if (!generateBindings && (cboFileName == nullptr))
		{
			// If no output file name specified, then compile to bond.cbo.
			cboFileName = "bond.cbo";
		}

		if (error)
		{
			return 1;
		}

		analyzer.SetPointerSize(pointerSize);

		Bond::TranslationUnit *translationUnitList = frontEnd.Analyze();

		if (!errorBuffer.HasErrors())
		{
			if (cboFileName != nullptr)
			{
				Bond::CodeGenerator generator(allocator, errorBuffer, pointerSize);
				generator.SetEmitDebugInfo(emitDebugInfo);

				// Code generation can also fail, so try it before replacing the output file. The stream
				// discards what doesn't fit.
				uint8_t unused = 0;
				Bond::MemoryOutputStream trialStream(&unused, 1);
				generator.Generate(translationUnitList, trialStream);

				if (!errorBuffer.HasErrors())
				{
					Bond::StdioOutputStream cboStream(cboFileName);
					generator.Generate(translationUnitList, cboStream);
				}
			}
			if (generateBindings && !errorBuffer.HasErrors())
			{
					Bond::StdioOutputStream cppStream(cppFileName);
					Bond::StdioOutputStream hStream(hFileName);
					Bond::NativeBindingGenerator generator;
					generator.Generate(translationUnitList, cppStream, hStream, bindingCollectionName, includeName, exportMacro, exportHeader, nativeHeader);
			}
		}

		Bond::StdErrOutputStream errorStream;
		errorBuffer.Print(errorStream);
		error = error || errorBuffer.HasErrors();
	}
	catch (const Bond::Exception &e)
	{
		fprintf(stderr, "%s\n", e.GetMessageText());
		error = true;
	}
	catch (const std::exception &e)
	{
		// E.g. std::bad_alloc when the compiler runs out of memory.
		fprintf(stderr, "%s\n", e.what());
		error = true;
	}

	return error ? 1 : 0;
}
