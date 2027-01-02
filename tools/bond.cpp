#include "bond/api/libruntime.h"
#include "bond/compiler/compiler.h"
#include "bond/compiler/compilererror.h"
#include "bond/io/stdioinputstream.h"
#include "bond/io/stdiooutputstream.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/stl/vector.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/exception.h"
#include "bond/tools/commandline.h"
#include "bond/version.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"
#include "bond/vm/vm.h"
#include <cstdlib>
#include <cstring>
#include <exception>

const size_t MIN_STACK_SIZE = 1;
const size_t DEFAULT_STACK_SIZE = 256;

// Leaves a quarter of the main thread's stack in reserve on Windows, where it is 1 MB.
const size_t NATIVE_STACK_LIMIT = 768 * 1024;
const char *const DEFAULT_ENTRY_POINT = "main";
const char *const SOURCE_EXTENSION = ".bond";
typedef Bond::Vector<const char *> StringList;
typedef Bond::Vector<Bond::StdioInputStream> InputStreamList;
typedef Bond::Vector<uint8_t> CboBuffer;


static bool IsSourceFile(const char *fileName)
{
	const size_t length = strlen(fileName);
	const size_t extensionLength = strlen(SOURCE_EXTENSION);
	return (length > extensionLength) && (strcmp(fileName + length - extensionLength, SOURCE_EXTENSION) == 0);
}


// Compiles the source files among the given files, and prints any errors and warnings.
static bool CompileSourceFiles(Bond::Allocator &allocator, const StringList &fileNameList, const StringList &includePathList, CboBuffer &cbo)
{
	Bond::Compiler compiler(allocator);
	compiler.SetEmitDebugInfo(true);

	for (const char *includePath: includePathList)
	{
		compiler.AddIncludePath(includePath);
	}

	for (const char *fileName: fileNameList)
	{
		if (IsSourceFile(fileName))
		{
			compiler.AddFile(fileName);
		}
	}

	const bool success = compiler.Compile(cbo);
	Bond::StdErrOutputStream errorStream;
	compiler.GetErrors().Print(errorStream);
	return success;
}


int main(int argc, const char *argv[])
{
	Bond::DefaultAllocator allocator;
	Bond::Utf8ConsoleOutput consoleOutput;
	Bond::CommandLineArgs commandLine(allocator, argc, argv);
	argc = commandLine.GetArgc();
	argv = commandLine.GetArgv();

	StringList fileNameList((StringList::allocator_type(&allocator)));
	StringList includePathList((StringList::allocator_type(&allocator)));
	StringList argList((StringList::allocator_type(&allocator)));
	size_t stackSize = DEFAULT_STACK_SIZE;
	const char *entryPoint = DEFAULT_ENTRY_POINT;
	int32_t exitCode = 0;
	bool pushingApplicationArgs = false;
	bool error = false;
	bool entryPointSet = false;
	bool stackSizeSet = false;
	bool hasSourceFile = false;

	fileNameList.reserve(size_t(argc));
	argList.reserve(size_t(argc));

	for (int i = 1; i < argc; ++i)
	{
		if (pushingApplicationArgs)
		{
			argList.push_back(argv[i]);
		}
		else if (strcmp(argv[i], "-") == 0)
		{
			pushingApplicationArgs = true;
		}
		else if (strcmp(argv[i], "-e") == 0)
		{
			if (entryPointSet)
			{
				fprintf(stderr, "Option '-e' specified more than once\n");
				error = true;
			}
			else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
			{
				entryPoint = argv[++i];
				entryPointSet = true;
			}
			else
			{
				fprintf(stderr, "Missing argument to -e\n");
				error = true;
			}
		}
		else if (strcmp(argv[i], "-s") == 0)
		{
			if (stackSizeSet)
			{
				fprintf(stderr, "Option '-s' specified more than once\n");
				error = true;
			}
			else if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
			{
				++i;
				stackSize = size_t(atol(argv[i]));
				stackSizeSet = true;
				if (stackSize < MIN_STACK_SIZE)
				{
					fprintf(stderr, "Stack size must be at least %u kB.\n", unsigned(MIN_STACK_SIZE));
					error = true;
				}
			}
			else
			{
				fprintf(stderr, "Missing argument to -s\n");
				error = true;
			}
		}
		else if (strcmp(argv[i], "-I") == 0)
		{
			if ((i + 1 < argc) && (argv[i + 1][0] != '-'))
			{
				includePathList.push_back(argv[++i]);
			}
			else
			{
				fprintf(stderr, "Missing argument to -I\n");
				error = true;
			}
		}
		else if (strcmp(argv[i], "-v") == 0)
		{
			printf("%s\n", Bond::VERSION_STRING);
			return 0;
		}
		else if (argv[i][0] == '-')
		{
			fprintf(stderr, "Unknown option '%s'\n", argv[i]);
			error = true;
		}
		else
		{
			fileNameList.push_back(argv[i]);
			hasSourceFile = hasSourceFile || IsSourceFile(argv[i]);
		}
	}

	if (fileNameList.empty())
	{
		fprintf(stderr, "No input files specified\n");
		error = true;
	}

	if (error)
	{
		return 1;
	}

	try
	{
		Bond::CodeSegmentHandle codeSegmentHandle;
		{
			CboBuffer sourceCbo((CboBuffer::allocator_type(&allocator)));
			if (hasSourceFile && !CompileSourceFiles(allocator, fileNameList, includePathList, sourceCbo))
			{
				return 1;
			}

			Bond::CboLoader cboLoader(allocator);
			InputStreamList cboStreamList((InputStreamList::allocator_type(&allocator)));
			cboStreamList.reserve(fileNameList.size());

			Bond::AddAllLibs(cboLoader);

			// The source files form a single CBO, which is loaded in the place of the first one.
			bool sourceCboAdded = false;
			for (const char *fileName: fileNameList)
			{
				if (!IsSourceFile(fileName))
				{
					cboStreamList.emplace_back(fileName);
					cboLoader.AddCboFile(cboStreamList.back());
				}
				else if (!sourceCboAdded)
				{
					cboLoader.AddCboFile(sourceCbo.data(), sourceCbo.size());
					sourceCboAdded = true;
				}
			}

			codeSegmentHandle = cboLoader.Load();
		}

		const uint32_t numArgs = uint32_t(argList.size());
		const char **args = (numArgs > uint32_t(0)) ? &argList[0] : nullptr;
		Bond::StdInInputStream inStream;
		Bond::StdOutOutputStream outStream;
		Bond::StdErrOutputStream errStream;
		Bond::StdioStreamFactory streamFactory(allocator, nullptr, nullptr, false);
		Bond::VM vm(allocator, *codeSegmentHandle.get(), stackSize * 1024, &inStream, &outStream, &errStream, &streamFactory);
		vm.SetNativeStackLimit(NATIVE_STACK_LIMIT);
		codeSegmentHandle->CallStaticInitializers(vm);

		const Bond::Function *entryFunction = codeSegmentHandle->FindFunction(entryPoint);
		if (entryFunction != nullptr)
		{
			if (entryFunction->mParamListSignature.mParamCount == 0)
			{
				vm.CallFunction(*entryFunction, &exitCode);
			}
			else
			{
				vm.CallFunction(*entryFunction, &exitCode, numArgs, args);
			}
		}
		else
		{
			error = true;
			fprintf(stderr, "Failed to find entry point function: %s\n", entryPoint);
		}
	}
	catch (const Bond::Exception &e)
	{
		error = true;
		fprintf(stderr, "%s\n", e.GetMessageText());
	}
	catch (const std::exception &e)
	{
		// E.g. std::bad_alloc when the program allocates more memory than is available.
		error = true;
		fprintf(stderr, "%s\n", e.what());
	}

	return error ? 1 : exitCode;
}
