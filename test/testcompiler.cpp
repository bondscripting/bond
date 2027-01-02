#include "framework/asserts.h"
#include "framework/testframework.h"
#include "framework/testvmframework.h"
#include "bond/api/libruntime.h"
#include "bond/compiler/compiler.h"
#include "bond/io/memoryinputstream.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/systems/allocator.h"
#include "bond/systems/defaultallocator.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"
#include "bond/vm/vm.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

static int gNumNewCalls = 0;


// Counts the allocations that don't go through a Bond::Allocator. With a shared Bond library on Windows,
// this only replaces the operators of the executable.
static void *CountedNew(size_t size)
{
	++gNumNewCalls;
	void *buffer = malloc((size > 0) ? size : 1);
	if (buffer == nullptr)
	{
		throw std::bad_alloc();
	}
	return buffer;
}


void *operator new(size_t size) { return CountedNew(size); }
void *operator new[](size_t size) { return CountedNew(size); }
void operator delete(void *buffer) noexcept { free(buffer); }
void operator delete[](void *buffer) noexcept { free(buffer); }
void operator delete(void *buffer, size_t) noexcept { free(buffer); }
void operator delete[](void *buffer, size_t) noexcept { free(buffer); }


namespace
{

typedef Bond::Vector<uint8_t> CboBuffer;


// An Allocator that doesn't use the new operator, and that can run out of memory.
class TestAllocator: public Bond::Allocator
{
public:
	virtual void *Allocate(size_t size) override { return AllocateAligned(size, alignof(std::max_align_t)); }

	virtual void *AllocateAligned(size_t size, size_t align) override
	{
		if (mNumCalls >= mMaxCalls)
		{
			throw std::bad_alloc();
		}

		char *block = static_cast<char *>(malloc(sizeof(Header) + align + size));
		if (block == nullptr)
		{
			throw std::bad_alloc();
		}
		++mNumCalls;
		++mNumOutstandingAllocations;

		const uintptr_t address = reinterpret_cast<uintptr_t>(block) + sizeof(Header);
		char *buffer = block + sizeof(Header) + ((align - (address % align)) % align);
		const Header header = {block, this};
		memcpy(buffer - sizeof(Header), &header, sizeof(Header));
		return buffer;
	}

	virtual void Free(void *buffer) override { FreeAligned(buffer); }

	virtual void FreeAligned(void *buffer) override
	{
		if (buffer != nullptr)
		{
			Header header;
			memcpy(&header, static_cast<char *>(buffer) - sizeof(Header), sizeof(Header));
			mNumForeignFrees += (header.mOwner == this) ? 0 : 1;
			--mNumOutstandingAllocations;
			free(header.mBlock);
		}
	}

	void SetMaxCalls(int maxCalls) { mMaxCalls = maxCalls; }
	int GetNumCalls() const { return mNumCalls; }
	int GetNumOutstandingAllocations() const { return mNumOutstandingAllocations; }
	int GetNumForeignFrees() const { return mNumForeignFrees; }

private:
	struct Header
	{
		void *mBlock;
		TestAllocator *mOwner;
	};

	int mNumCalls = 0;
	int mMaxCalls = 0x7fffffff;
	int mNumOutstandingAllocations = 0;
	int mNumForeignFrees = 0;
};


// Serves a single file, and counts the requests for other ones.
class TestStreamFactory: public Bond::StreamFactory
{
public:
	TestStreamFactory(Bond::Allocator &allocator, const char *name, const char *text):
		mAllocator(allocator),
		mName(name),
		mText(text)
	{}

	virtual Bond::InputStreamHandle CreateInputStream(const char *fileName) override
	{
		Bond::InputStreamHandle handle;
		if (strcmp(fileName, mName) == 0)
		{
			handle = mAllocator.AllocOwnedObject<Bond::MemoryInputStream>(mText, Bond::Stream::pos_t(strlen(mText)));
		}
		else
		{
			++mNumMissing;
		}
		return handle;
	}

	virtual Bond::OutputStreamHandle CreateOutputStream(const char *, bool) override { return Bond::OutputStreamHandle(); }

	int GetNumMissing() const { return mNumMissing; }

private:
	Bond::Allocator &mAllocator;
	const char *mName;
	const char *mText;
	int mNumMissing = 0;
};


const char MAIN_SOURCE[] =
	"include \"lib/helper.bond\";\n"
	"include \"string.bond\";\n"
	"const int BASE = 30;\n"
	"int Main()\n"
	"{\n"
	"	return Helper(BASE) + cast<int>(Bond::Strlen(\"four\"));\n"
	"}\n";

const char HELPER_SOURCE[] =
	"include \"../main.bond\";\n"
	"int Helper(int x) { return x + BASE / 3 - 2; }\n";


void AddTestSources(Bond::Compiler &compiler)
{
	compiler.AddSource("main.bond", MAIN_SOURCE);
	compiler.AddSource("./lib//helper.bond", HELPER_SOURCE);
}


int32_t LoadAndCall(const CboBuffer &cbo, const char *functionName)
{
	Bond::DefaultAllocator allocator;
	Bond::CboLoader cboLoader(allocator);
	Bond::AddAllLibs(cboLoader);
	cboLoader.AddCboFile(cbo.data(), cbo.size());
	Bond::CodeSegmentHandle codeSegment = cboLoader.Load();
	Bond::VM vm(allocator, *codeSegment.get(), 64 * 1024);
	codeSegment->CallStaticInitializers(vm);
	int32_t result = 0;
	vm.CallFunction(functionName, &result);
	return result;
}


void AssertSourceCompiles(const char *source, int32_t expectedResult)
{
	Bond::DefaultAllocator allocator;
	Bond::Compiler compiler(allocator);
	compiler.AddSource("test.bond", source);
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
	compiler.Compile(cbo);
	ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
	const int32_t result = LoadAndCall(cbo, "Main");
	ASSERT_FORMAT(result == expectedResult, "Expected %d, but was %d.", int(expectedResult), int(result));
}


void AssertSingleError(const Bond::CompilerErrorBuffer &errors, Bond::CompilerError::Type type)
{
	ASSERT_FORMAT(errors.GetNumErrors() == 1, "Expected 1 error, but found %d.", int(errors.GetNumErrors()));
	ASSERT_FORMAT(errors.GetEntry(0).GetType() == type, "Expected %s, but was %s.",
		Bond::CompilerError::GetErrorName(type), errors.GetEntry(0).GetErrorName());
}


bool HaveSameBytes(const CboBuffer &cbo, const uint8_t *bytes, size_t numBytes)
{
	return (cbo.size() == numBytes) && (memcmp(cbo.data(), bytes, numBytes) == 0);
}


void AppendFormat(Bond::Vector<char> &text, const char *format, ...)
{
	char buffer[128];
	va_list argList;
	va_start(argList, format);
	const int length = vsnprintf(buffer, sizeof(buffer), format, argList);
	va_end(argList);
	ASSERT_MESSAGE((length >= 0) && (length < int(sizeof(buffer))), "The formatted text doesn't fit.");
	text.insert(text.end(), buffer, buffer + length);
}


// Compiles a source that either fills a table of the CBO exactly, or has one entry too many. The position
// is that of the table's size in the CBO, or -1 if it is not in the constant table.
void AssertTableSizeLimit(const Bond::Vector<char> &source, int countPosition, bool expectError, Bond::CompilerError::Type type)
{
	Bond::DefaultAllocator allocator;
	Bond::Compiler compiler(allocator);
	compiler.AddSource("test.bond", Bond::StringView(source.data(), source.size()));
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
	compiler.Compile(cbo);

	if (expectError)
	{
		AssertSingleError(compiler.GetErrors(), type);
	}
	else
	{
		ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
		if (countPosition >= 0)
		{
			const size_t position = size_t(countPosition);
			const int count = int(cbo[position]) | (int(cbo[position + 1]) << 8);
			ASSERT_FORMAT(count == 65535, "Expected a table with 65535 entries, but it has %d.", count);
		}
		ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == 42, "Main returned the wrong value.");
	}
}

}


DEFINE_TEST(SourcesInMemory)
{
	Bond::DefaultAllocator allocator;
	Bond::Compiler compiler(allocator);
	AddTestSources(compiler);
	// Refers to the source that was already added.
	compiler.AddFile("lib/helper.bond");
	compiler.SetWarningsAsErrors(true);

	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
	const bool success = compiler.Compile(cbo);
	ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
	ASSERT_MESSAGE(success, "Compile returned false.");

	const int32_t result = LoadAndCall(cbo, "Main");
	ASSERT_FORMAT(result == 42, "Expected 42, but was %d.", int(result));
}


DEFINE_TEST(SourceTextIsNotNullTerminated)
{
	Bond::DefaultAllocator allocator;
	Bond::Compiler compiler(allocator);
	const char text[] = "int Main() { return 5; } garbage";
	compiler.AddSource("test.bond", Bond::StringView(text, strlen(text) - strlen("garbage")));
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
	compiler.Compile(cbo);
	ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
	ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == 5, "Main returned the wrong value.");
}


DEFINE_TEST(LookupOrder)
{
	Bond::DefaultAllocator allocator;
	TestStreamFactory streamFactory(allocator, "file.bond", "int FromFile() { return 3; }\n");

	Bond::Compiler compiler(allocator);
	compiler.SetStreamFactory(&streamFactory);
	compiler.AddFile("file.bond");
	// Hides the memory.bond of the Bond Standard Library.
	compiler.AddSource("memory.bond", "int FromSource() { return 4; }\n");
	compiler.AddSource("main.bond",
		"include \"file.bond\";\n"
		"include \"memory.bond\";\n"
		"include \"math.bond\";\n"
		"int Main() { return FromFile() * FromSource() * Bond::AbsI(-2); }\n");

	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
	compiler.Compile(cbo);
	ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
	ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == 24, "Main returned the wrong value.");
	ASSERT_MESSAGE(streamFactory.GetNumMissing() == 0, "The StreamFactory was asked for a file that is found before it.");
}


DEFINE_TEST(StreamFactoryReplacesDisk)
{
	Bond::DefaultAllocator allocator;
	TestStreamFactory streamFactory(allocator, "file.bond", "");
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));

	{
		Bond::Compiler compiler(allocator);
		compiler.AddIncludePath("scripts");
		compiler.SetStreamFactory(&streamFactory);
		compiler.AddFile("vm_GlobalData.bond");
		ASSERT_MESSAGE(!compiler.Compile(cbo), "A file was found on disk although a StreamFactory is set.");
		AssertSingleError(compiler.GetErrors(), Bond::CompilerError::INPUT_FILE_NOT_FOUND);
	}

	{
		Bond::Compiler compiler(allocator);
		compiler.SetStreamFactory(&streamFactory);
		compiler.SetStreamFactory(nullptr);
		compiler.AddIncludePath("scripts");
		compiler.AddFile("vm_GlobalData.bond");
		compiler.Compile(cbo);
		ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
	}
}


DEFINE_TEST(IncludePaths)
{
	Bond::DefaultAllocator allocator;
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));

	{
		Bond::Compiler compiler(allocator);
		compiler.AddFile("vm_GlobalData.bond");
		ASSERT_MESSAGE(!compiler.Compile(cbo), "A file was found without its include path.");
		AssertSingleError(compiler.GetErrors(), Bond::CompilerError::INPUT_FILE_NOT_FOUND);
	}

	{
		Bond::Compiler compiler(allocator);
		compiler.AddIncludePath("missing_directory");
		compiler.AddIncludePath("scripts");
		compiler.AddSource("main.bond", "include \"vm_GlobalData.bond\";\nint Main() { return INT_VALUE; }\n");
		compiler.AddFile("vm_GlobalData.bond");
		compiler.Compile(cbo);
		ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
		ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == -123456, "Main returned the wrong value.");
	}
}


DEFINE_TEST(MatchesSeparateParts)
{
	// The framework compiles with a FrontEnd and a CodeGenerator. Run with and without debug information.
	const char *const scriptName = "scripts/vm_GlobalData.bond";
	for (int i = 0; i < 2; ++i)
	{
		const bool emitDebugInfo = (i == 1);
		uint8_t expected[TestFramework::MAX_CBO_SIZE];
		const size_t expectedSize = TestFramework::CompileScriptToCbo(
			__FILE__, __LINE__, scriptName, expected, sizeof(expected), emitDebugInfo);

		Bond::DefaultAllocator allocator;
		CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
		{
			Bond::Compiler compiler(allocator);
			compiler.SetEmitDebugInfo(emitDebugInfo);
			compiler.AddFile(scriptName);
			ASSERT_MESSAGE(compiler.Compile(cbo), "Failed to compile to a Vector.");
			ASSERT_MESSAGE(HaveSameBytes(cbo, expected, expectedSize), "The CBO in the Vector differs.");
		}
		{
			uint8_t buffer[TestFramework::MAX_CBO_SIZE];
			Bond::MemoryOutputStream stream(buffer, sizeof(buffer));
			Bond::Compiler compiler(allocator);
			compiler.SetEmitDebugInfo(emitDebugInfo);
			compiler.AddFile(scriptName);
			ASSERT_MESSAGE(compiler.Compile(stream), "Failed to compile to a stream.");
			ASSERT_MESSAGE(HaveSameBytes(cbo, buffer, size_t(stream.GetPosition())), "The CBO in the stream differs.");
		}
	}
}


DEFINE_TEST(PointerSizes)
{
	const Bond::PointerSize pointerSizes[] = {Bond::POINTER_32BIT, Bond::POINTER_64BIT};
	for (const Bond::PointerSize pointerSize: pointerSizes)
	{
		Bond::DefaultAllocator allocator;
		Bond::Compiler compiler(allocator);
		compiler.SetPointerSize(pointerSize);
		compiler.AddSource("test.bond", "int Main() { return cast<int>(sizeof<void *>); }\n");
		CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
		compiler.Compile(cbo);
		ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());

		if (pointerSize == Bond::BOND_NATIVE_POINTER_SIZE)
		{
			ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == int32_t(sizeof(void *)), "Main returned the wrong pointer size.");
		}
		else
		{
			ASSERT_BOND_EXCEPTION(Bond::Exception::INVALID_CBO, "CBO compiled with incompatible pointer size", LoadAndCall(cbo, "Main"));
		}
	}
}


DEFINE_TEST(CompilerErrors)
{
	Bond::DefaultAllocator allocator;
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));

	{
		Bond::Compiler compiler(allocator);
		compiler.AddSource("dir/bad.bond", "int Main()\n{\n\treturn undefined;\n}\n");
		cbo.push_back(uint8_t(1));
		ASSERT_MESSAGE(!compiler.Compile(cbo), "Compile succeeded despite an error.");
		ASSERT_MESSAGE(cbo.empty(), "The Vector is not empty after an error.");

		AssertSingleError(compiler.GetErrors(), Bond::CompilerError::SYMBOL_IS_NOT_DEFINED);
		const Bond::Token *context = compiler.GetErrors().GetEntry(0).GetContext();
		ASSERT_FORMAT(strcmp(context->GetFileName(), "dir/bad.bond") == 0, "Unexpected file name '%s'.", context->GetFileName());
		ASSERT_FORMAT(context->GetStartPos().line == 3, "Expected an error on line 3, but was %d.", int(context->GetStartPos().line));
	}

	{
		Bond::Compiler compiler(allocator);
		compiler.AddSource("test.bond", "include \"missing.bond\";\n");
		ASSERT_MESSAGE(!compiler.Compile(cbo), "Compile succeeded despite a missing include file.");
		AssertSingleError(compiler.GetErrors(), Bond::CompilerError::INCLUDE_FILE_NOT_FOUND);
	}
}


DEFINE_TEST(Misuse)
{
	Bond::DefaultAllocator allocator;
	Bond::Compiler compiler(allocator);
	CboBuffer cbo((CboBuffer::allocator_type(&allocator)));

	ASSERT_BOND_EXCEPTION(Bond::Exception::API_MISUSE, "There are no sources or files to compile.", compiler.Compile(cbo));

	compiler.AddSource("a.bond", "int A() { return 1; }\n");
	ASSERT_BOND_EXCEPTION(Bond::Exception::API_MISUSE, "Source './a.bond' has already been added.", compiler.AddSource("./a.bond", ""));
	ASSERT_MESSAGE(compiler.Compile(cbo), "Failed to compile after misuse.");
	ASSERT_BOND_EXCEPTION(Bond::Exception::API_MISUSE, "A Compiler can only compile once.", compiler.Compile(cbo));
}


DEFINE_TEST(LargeCbo)
{
	// Much larger than the initial capacity of a Vector.
	Bond::DefaultAllocator allocator;
	Bond::Vector<char> source((Bond::Vector<char>::allocator_type(&allocator)));
	const int numFunctions = 1000;
	for (int i = 0; i < numFunctions; ++i)
	{
		char line[64];
		const int length = snprintf(line, sizeof(line), "int F%d(int x) { return x * %d; }\n", i, i);
		source.insert(source.end(), line, line + length);
	}
	const char mainFunction[] = "int Main() { return F999(2); }\n";
	source.insert(source.end(), mainFunction, mainFunction + sizeof(mainFunction));
	AssertSourceCompiles(source.data(), 1998);
}


DEFINE_TEST(TableSizeLimits)
{
	// The number of entries of each table is stored in 16 bits. Each source consists of numbered entries.
	struct TableTest
	{
		const char *mGroupStart;
		const char *mEntryPrefix;
		int mFirstNumber;
		const char *mEntrySuffix;
		const char *mGroupEnd;
		int mNumEntriesPerGroup;
		int mNumOtherEntries;
		int mCountPosition;
		Bond::CompilerError::Type mError;
	};

	const int maxEntries = 65535;
	const TableTest tests[] =
	{
		{"int F%d()\n{\nint x = 0;\n", "x += ", 10000000, ";\n", "return x;\n}\n",
			maxEntries + 1, 0, 14, Bond::CompilerError::VALUE32_TABLE_OVERFLOW},
		{"long F%d()\n{\nlong x = 0L;\n", "x += 99", 10000000, "L;\n", "return x;\n}\n",
			maxEntries + 1, 0, 16, Bond::CompilerError::VALUE64_TABLE_OVERFLOW},
		// The other strings are the names of the two functions, and the IDs of the List and Func blobs.
		{"const char *F%d()\n{\nconst char *x = \"0\";\n", "x = \"", 0, "\";\n", "return x;\n}\n",
			maxEntries + 1, 4, 18, Bond::CompilerError::STRING_TABLE_OVERFLOW},
		// The namespaces share the unqualified names of their functions, so that there are few strings. They
		// are small, since symbols are looked up linearly. The other names are those of Main and of the
		// static initializer.
		{"namespace N%d\n{\n", "void F", 0, "() {}\n", "}\n",
			256, 2, 20, Bond::CompilerError::QUALIFIED_NAME_TABLE_OVERFLOW},
		// The elements are too far into the stack frame for a regular instruction. The other entry is the
		// size of the array, which is set to zero. This table belongs to the function.
		{"void F%d()\n{\nint[100000] a = {};\n", "a[", 20000, "] = 1;\n", "}\n",
			maxEntries + 1, 1, -1, Bond::CompilerError::EXT_TABLE_OVERFLOW},
	};

	for (const TableTest &test: tests)
	{
		for (int numExtraEntries = 0; numExtraEntries <= 1; ++numExtraEntries)
		{
			Bond::DefaultAllocator allocator;
			Bond::Vector<char> source((Bond::Vector<char>::allocator_type(&allocator)));
			const int numEntries = maxEntries - test.mNumOtherEntries + numExtraEntries;
			AppendFormat(source, "int Main() { return 42; }\n");
			for (int i = 0; i < numEntries; ++i)
			{
				const int indexInGroup = i % test.mNumEntriesPerGroup;
				if (indexInGroup == 0)
				{
					AppendFormat(source, test.mGroupStart, i / test.mNumEntriesPerGroup);
				}
				AppendFormat(source, "%s%d%s", test.mEntryPrefix, test.mFirstNumber + indexInGroup, test.mEntrySuffix);
				if ((indexInGroup == test.mNumEntriesPerGroup - 1) || (i == numEntries - 1))
				{
					AppendFormat(source, "%s", test.mGroupEnd);
				}
			}
			AssertTableSizeLimit(source, test.mCountPosition, numExtraEntries > 0, test.mError);
		}
	}
}

DEFINE_TEST(CustomAllocator)
{
	// Make sure that calls are counted at all.
	const int numControlCalls = gNumNewCalls;
	::operator delete(::operator new(1));
	ASSERT_MESSAGE(gNumNewCalls == numControlCalls + 1, "The new operator was not replaced.");

	// Compile a source with an error the second time, to unwind from another state.
	const char *const extraSources[] = {"int Extra() { return 1; }\n", "int Extra() { return undefined; }\n"};
	for (const char *extraSource: extraSources)
	{
		TestAllocator compilerAllocator;
		TestAllocator cboAllocator;
		{
			CboBuffer cbo((CboBuffer::allocator_type(&cboAllocator)));
			{
				const int numNewCalls = gNumNewCalls;
				Bond::Compiler compiler(compilerAllocator);
				compiler.AddIncludePath("scripts");
				AddTestSources(compiler);
				compiler.AddSource("extra.bond", extraSource);
				compiler.AddFile("vm_GlobalData.bond");
				const bool success = compiler.Compile(cbo);
				const int numBypasses = gNumNewCalls - numNewCalls;

				ASSERT_MESSAGE(success == (extraSource == extraSources[0]), "Compile returned the wrong value.");
				ASSERT_FORMAT(numBypasses == 0, "%d allocations bypassed the allocator.", numBypasses);
				ASSERT_MESSAGE(compilerAllocator.GetNumOutstandingAllocations() > 0, "The Compiler did not use its allocator.");
			}
			ASSERT_FORMAT(compilerAllocator.GetNumOutstandingAllocations() == 0, "The Compiler leaked %d allocations.",
				compilerAllocator.GetNumOutstandingAllocations());

			// The CBO remains valid without the Compiler.
			if (!cbo.empty())
			{
				ASSERT_MESSAGE(cboAllocator.GetNumCalls() > 0, "The CBO was not allocated from the allocator of the Vector.");
				ASSERT_MESSAGE(LoadAndCall(cbo, "Main") == 42, "Main returned the wrong value.");
			}
		}
		ASSERT_FORMAT(cboAllocator.GetNumOutstandingAllocations() == 0, "The Vector leaked %d allocations.",
			cboAllocator.GetNumOutstandingAllocations());
		ASSERT_MESSAGE((compilerAllocator.GetNumForeignFrees() == 0) && (cboAllocator.GetNumForeignFrees() == 0),
			"Memory was freed by the wrong allocator.");
	}
}


DEFINE_TEST(OutOfMemory)
{
#if defined(_ITERATOR_DEBUG_LEVEL) && (_ITERATOR_DEBUG_LEVEL > 0)
	// The containers of the MSVC debug library allocate in functions that are noexcept.
	printf("\tOutOfMemory: skipped with checked iterators; run a Release configuration.\n");
#else
	// Fail at each allocation in turn, until there are enough.
	bool success = false;
	int maxCalls = 0;
	for (; !success; ++maxCalls)
	{
		TestAllocator allocator;
		allocator.SetMaxCalls(maxCalls);
		try
		{
			Bond::Compiler compiler(allocator);
			compiler.AddIncludePath("scripts");
			compiler.AddSource("helper.bond", "int Helper(int x) { return x + 1; }\n");
			compiler.AddSource("main.bond", "include \"helper.bond\";\nint Main() { return Helper(41); }\n");
			CboBuffer cbo((CboBuffer::allocator_type(&allocator)));
			success = compiler.Compile(cbo);
			ASSERT_NO_COMPILER_ERRORS(compiler.GetErrors());
		}
		catch (const std::bad_alloc &)
		{
		}
		ASSERT_FORMAT(allocator.GetNumOutstandingAllocations() == 0, "Leaked %d allocations when allocation %d failed.",
			allocator.GetNumOutstandingAllocations(), maxCalls);
	}
	ASSERT_FORMAT(maxCalls > 20, "Only %d allocations were needed.", maxCalls - 1);
#endif
}


#define TEST_ITEMS                              \
  TEST_ITEM(SourcesInMemory)                    \
  TEST_ITEM(SourceTextIsNotNullTerminated)      \
  TEST_ITEM(LookupOrder)                        \
  TEST_ITEM(StreamFactoryReplacesDisk)          \
  TEST_ITEM(IncludePaths)                       \
  TEST_ITEM(MatchesSeparateParts)               \
  TEST_ITEM(PointerSizes)                       \
  TEST_ITEM(CompilerErrors)                     \
  TEST_ITEM(Misuse)                             \
  TEST_ITEM(LargeCbo)                           \
  TEST_ITEM(TableSizeLimits)                    \
  TEST_ITEM(CustomAllocator)                    \
  TEST_ITEM(OutOfMemory)                        \

RUN_TESTS(Compiler, TEST_ITEMS)
