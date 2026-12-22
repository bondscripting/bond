#include "bond/api/libruntime.h"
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
typedef Bond::Vector<const char *> StringList;
typedef Bond::Vector<Bond::StdioInputStream> InputStreamList;

int main(int argc, const char *argv[])
{
	Bond::DefaultAllocator allocator;
	Bond::Utf8ConsoleOutput consoleOutput;
	Bond::CommandLineArgs commandLine(allocator, argc, argv);
	argc = commandLine.GetArgc();
	argv = commandLine.GetArgv();

	StringList cboFileNameList((StringList::allocator_type(&allocator)));
	StringList argList((StringList::allocator_type(&allocator)));
	size_t stackSize = DEFAULT_STACK_SIZE;
	const char *entryPoint = DEFAULT_ENTRY_POINT;
	int32_t exitCode = 0;
	bool pushingApplicationArgs = false;
	bool error = false;
	bool entryPointSet = false;
	bool stackSizeSet = false;

	cboFileNameList.reserve(size_t(argc));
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
			cboFileNameList.push_back(argv[i]);
		}
	}

	if (cboFileNameList.empty())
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
			Bond::CboLoader cboLoader(allocator);
			InputStreamList cboStreamList((InputStreamList::allocator_type(&allocator)));
			cboStreamList.reserve(cboFileNameList.size());

			Bond::AddAllLibs(cboLoader);

			for (const auto &cboFileName: cboFileNameList)
			{
				cboStreamList.emplace_back(cboFileName);
				cboLoader.AddCboFile(cboStreamList.back());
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
