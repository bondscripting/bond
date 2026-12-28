#include "framework/testvmframework.h"
#include "bond/api/bindnative.h"
#include "bond/api/libruntime.h"
#include "bond/systems/defaultallocator.h"
#include "bond/tools/cboutil.h"
#include "bond/types/opcodes.h"
#include "bond/types/value.h"
#include "bond/version.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"
#include <cstring>

// Offsets of fields in the CBO header and constant table. See docs/cbo-file-format.md.
const size_t MAGIC_NUMBER_OFFSET = 0;
const size_t MAJOR_VERSION_OFFSET = 4;
const size_t FLAGS_OFFSET = 8;
const size_t TABLE_SIZE_OFFSET = 10;
const size_t VALUE32_COUNT_OFFSET = 14;
const size_t VALUE64_COUNT_OFFSET = 16;
const size_t STRING_COUNT_OFFSET = 18;
const size_t QUALIFIED_NAME_COUNT_OFFSET = 20;
const size_t VALUE32_TABLE_OFFSET = 22;

const char *const SCRIPT_NAME = "scripts/vm_CboLoader.bond";
const char *const DATA_SCRIPT_NAME = "scripts/vm_CboLoaderData.bond";
const char *const EXT_SCRIPT_NAME = "scripts/vm_CboLoaderExt.bond";
const char *const BINDING_SCRIPT_NAME = "scripts/vm_CboLoaderBinding.bond";


struct Cbo
{
	uint8_t mBytes[TestFramework::MAX_CBO_SIZE];
	size_t mSize;
};


struct FunctionBlob
{
	size_t mBlobOffset;
	size_t mNameOffset;
	size_t mReturnTypeOffset;
	size_t mArgSizeOffset;
	size_t mFramePointerAlignmentOffset;
	size_t mCodeSizeOffset;
	size_t mCodeOffset;
	size_t mCodeSize;
	size_t mExtCountOffset;
	size_t mExtTableOffset;
};


uint32_t ReadLE16(const Cbo &cbo, size_t offset)
{
	return uint32_t(cbo.mBytes[offset]) | (uint32_t(cbo.mBytes[offset + 1]) << 8);
}


uint32_t ReadLE32(const Cbo &cbo, size_t offset)
{
	return ReadLE16(cbo, offset) | (ReadLE16(cbo, offset + 2) << 16);
}


void WriteLE16(Cbo &cbo, size_t offset, uint32_t value)
{
	cbo.mBytes[offset] = uint8_t(value);
	cbo.mBytes[offset + 1] = uint8_t(value >> 8);
}


void WriteLE32(Cbo &cbo, size_t offset, uint32_t value)
{
	WriteLE16(cbo, offset, value);
	WriteLE16(cbo, offset + 2, value >> 16);
}


void CompileCbo(const char *assertFile, int assertLine, const char *scriptName, Cbo &cbo)
{
	cbo.mSize = TestFramework::CompileScriptToCbo(assertFile, assertLine, scriptName, cbo.mBytes, sizeof(cbo.mBytes));
}


size_t FindStringIndex(const Cbo &cbo, const Bond::StringView &str)
{
	const size_t stringCount = ReadLE16(cbo, STRING_COUNT_OFFSET);
	size_t offset = VALUE32_TABLE_OFFSET +
		(ReadLE16(cbo, VALUE32_COUNT_OFFSET) * sizeof(Bond::Value32)) +
		(ReadLE16(cbo, VALUE64_COUNT_OFFSET) * sizeof(Bond::Value64));

	for (size_t i = 0; i < stringCount; ++i)
	{
		const size_t length = ReadLE16(cbo, offset);
		offset += sizeof(Bond::Value16);
		if (Bond::StringView(reinterpret_cast<const char *>(cbo.mBytes + offset), length) == str)
		{
			return i;
		}
		offset += length;
	}
	return stringCount;
}


size_t GetListBlobOffset(const Cbo &cbo)
{
	return TABLE_SIZE_OFFSET + ReadLE32(cbo, TABLE_SIZE_OFFSET);
}


/// \brief Locates the index'th function blob in the CBO's top level list blob. Returns false if
/// there are not that many function blobs.
bool GetFunctionBlob(const Cbo &cbo, size_t index, FunctionBlob &blob)
{
	const size_t functionIdIndex = FindStringIndex(cbo, Bond::BOND_FUNCTION_BLOB_ID);
	const size_t listBlobOffset = GetListBlobOffset(cbo);
	const size_t numBlobs = ReadLE32(cbo, listBlobOffset + 6);
	size_t offset = listBlobOffset + 10;

	for (size_t i = 0; i < numBlobs; ++i)
	{
		if (ReadLE16(cbo, offset + 4) == functionIdIndex)
		{
			if (index == 0)
			{
				const size_t numParams = ReadLE16(cbo, offset + 12);
				const size_t argSizeOffset = offset + 14 + (numParams * 2 * sizeof(Bond::Value32));
				blob.mBlobOffset = offset;
				blob.mNameOffset = offset + 6;
				blob.mReturnTypeOffset = offset + 8;
				blob.mArgSizeOffset = argSizeOffset;
				blob.mFramePointerAlignmentOffset = argSizeOffset + (4 * sizeof(Bond::Value32));
				blob.mCodeSizeOffset = argSizeOffset + (5 * sizeof(Bond::Value32));
				blob.mCodeOffset = blob.mCodeSizeOffset + sizeof(Bond::Value32);
				blob.mCodeSize = ReadLE32(cbo, blob.mCodeSizeOffset);
				blob.mExtCountOffset = blob.mCodeOffset + blob.mCodeSize;
				blob.mExtTableOffset = blob.mExtCountOffset + sizeof(Bond::Value16);
				return true;
			}
			--index;
		}
		offset += ReadLE32(cbo, offset);
	}
	return false;
}


/// \brief Returns the first function blob in the CBO.
FunctionBlob GetFirstFunctionBlob(const char *assertFile, int assertLine, const Cbo &cbo)
{
	FunctionBlob blob;
	if (!GetFunctionBlob(cbo, 0, blob))
	{
		throw TestFramework::AssertionFailure(assertFile, assertLine, "CBO contains no function blobs.");
	}
	return blob;
}


/// \brief Returns the first function blob that contains bytecode.
FunctionBlob GetFirstScriptFunctionBlob(const char *assertFile, int assertLine, const Cbo &cbo)
{
	FunctionBlob blob;
	for (size_t i = 0; GetFunctionBlob(cbo, i, blob); ++i)
	{
		if (blob.mCodeSize > 0)
		{
			return blob;
		}
	}
	throw TestFramework::AssertionFailure(assertFile, assertLine, "CBO contains no function with bytecode.");
}


struct DataBlob
{
	size_t mTypeOffset;
	size_t mPayloadOffset;
};


/// \brief Returns the index'th data blob in the CBO's top level list blob.
DataBlob GetDataBlob(const char *assertFile, int assertLine, const Cbo &cbo, size_t index)
{
	const size_t dataIdIndex = FindStringIndex(cbo, Bond::BOND_DATA_BLOB_ID);
	const size_t listBlobOffset = GetListBlobOffset(cbo);
	const size_t numBlobs = ReadLE32(cbo, listBlobOffset + 6);
	size_t offset = listBlobOffset + 10;

	for (size_t i = 0; i < numBlobs; ++i)
	{
		if (ReadLE16(cbo, offset + 4) == dataIdIndex)
		{
			if (index == 0)
			{
				// Blob size, id index and name index precede the type and payload.
				return DataBlob{offset + 8, offset + 12};
			}
			--index;
		}
		offset += ReadLE32(cbo, offset);
	}
	throw TestFramework::AssertionFailure(assertFile, assertLine, "CBO contains too few data blobs.");
}


/// \brief Returns the offset of the operand of the first instruction in the CBO whose operand
/// is of the given type.
size_t FindOperand(const char *assertFile, int assertLine, const Cbo &cbo, Bond::OpCodeParam operandType)
{
	FunctionBlob blob;
	for (size_t i = 0; GetFunctionBlob(cbo, i, blob); ++i)
	{
		const size_t codeEnd = blob.mCodeOffset + blob.mCodeSize;
		size_t offset = blob.mCodeOffset;
		while (offset < codeEnd)
		{
			const Bond::OpCodeParam param = Bond::GetOpCodeParamType(Bond::OpCode(cbo.mBytes[offset++]));
			if (param == operandType)
			{
				return offset;
			}

			switch (param)
			{
				case Bond::OC_PARAM_NONE:
					break;
				case Bond::OC_PARAM_CHAR:
				case Bond::OC_PARAM_UCHAR:
					offset += 1;
					break;
				case Bond::OC_PARAM_SHORT_CHAR:
					offset += sizeof(Bond::Value16) + 1;
					break;
				case Bond::OC_PARAM_SHORT_SHORT:
					offset += 2 * sizeof(Bond::Value16);
					break;
				case Bond::OC_PARAM_SHORT_SHORT_CHAR:
					offset += (2 * sizeof(Bond::Value16)) + 1;
					break;
				case Bond::OC_PARAM_SHORT:
				case Bond::OC_PARAM_USHORT:
				case Bond::OC_PARAM_VAL32:
				case Bond::OC_PARAM_VAL64:
				case Bond::OC_PARAM_OFF16:
				case Bond::OC_PARAM_STRING:
				case Bond::OC_PARAM_NAME:
				case Bond::OC_PARAM_EXT:
					offset += sizeof(Bond::Value16);
					break;
				case Bond::OC_PARAM_LOOKUPSWITCH:
				{
					offset = blob.mCodeOffset + Bond::AlignUp(offset - blob.mCodeOffset, sizeof(Bond::Value32));
					const size_t numMatches = ReadLE32(cbo, offset + sizeof(Bond::Value32));
					offset += (2 + (2 * numMatches)) * sizeof(Bond::Value32);
				}
				break;
				case Bond::OC_PARAM_TABLESWITCH:
				{
					offset = blob.mCodeOffset + Bond::AlignUp(offset - blob.mCodeOffset, sizeof(Bond::Value32));
					const int32_t minMatch = int32_t(ReadLE32(cbo, offset + sizeof(Bond::Value32)));
					const int32_t maxMatch = int32_t(ReadLE32(cbo, offset + (2 * sizeof(Bond::Value32))));
					offset += (3 + size_t(maxMatch - minMatch + 1)) * sizeof(Bond::Value32);
				}
				break;
			}
		}
	}
	throw TestFramework::AssertionFailure(assertFile, assertLine, "CBO contains no operand of type %d.", int(operandType));
}


void UnboundNative(Bond::StackFrame &frame)
{
	frame.SetReturnValue(int32_t(0));
}


const Bond::NativeFunctionBinding UNBOUND_NATIVE_BINDINGS[] =
{
	{"UnboundNative", &UnboundNative, nullptr},
};

const Bond::NativeBindingCollection UNBOUND_NATIVE_BINDING_COLLECTION =
{
	UNBOUND_NATIVE_BINDINGS,
	1
};


struct LoadOptions
{
	size_t mNumCopies;
	bool mLoadLibs;
	const Bond::NativeBindingCollection *mBinding;
};

// Everything the script needs, so that loading fails only because of the corruption under test.
const LoadOptions DEFAULT_LOAD_OPTIONS = {1, true, &UNBOUND_NATIVE_BINDING_COLLECTION};


void LoadCbo(Bond::Allocator &allocator, const Cbo &cbo, const LoadOptions &options)
{
	Bond::CboLoader cboLoader(allocator);
	if (options.mLoadLibs)
	{
		Bond::AddAllLibs(cboLoader);
	}
	if (options.mBinding != nullptr)
	{
		cboLoader.AddNativeBindingCollection(*options.mBinding);
	}
	for (size_t i = 0; i < options.mNumCopies; ++i)
	{
		cboLoader.AddCboFile(cbo.mBytes, cbo.mSize);
	}
	Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
}


void AssertLoadSucceeds(const char *assertFile, int assertLine, const Cbo &cbo, const LoadOptions &options)
{
	Bond::DefaultAllocator allocator;
	TestFramework::AllocationLeakGuard<Bond::DefaultAllocator> leakGuard(allocator, "CBO loader", assertFile, assertLine);
	try
	{
		LoadCbo(allocator, cbo, options);
	}
	catch (const Bond::Exception &e)
	{
		throw TestFramework::AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}
}


void AssertLoadFails(
	const char *assertFile,
	int assertLine,
	Bond::Exception::Code expectedCode,
	const char *expectedPrefix,
	const Cbo &cbo,
	const LoadOptions &options)
{
	Bond::DefaultAllocator allocator;
	TestFramework::AllocationLeakGuard<Bond::DefaultAllocator> leakGuard(allocator, "CBO loader", assertFile, assertLine);
	TestFramework::AssertThrowsBondException(assertFile, assertLine, expectedCode, expectedPrefix,
		[&]() { LoadCbo(allocator, cbo, options); });
}


// Thin pass-through macros that capture __FILE__/__LINE__.
#define COMPILE_CBO(scriptName, cbo)                                                           \
  CompileCbo(__FILE__, __LINE__, (scriptName), (cbo))

#define ASSERT_LOAD_SUCCEEDS(cbo, options)                                                     \
  AssertLoadSucceeds(__FILE__, __LINE__, (cbo), (options))

#define ASSERT_LOAD_FAILS(expectedCode, expectedPrefix, cbo, options)                          \
  AssertLoadFails(__FILE__, __LINE__, (expectedCode), (expectedPrefix), (cbo), (options))


const char *const MALFORMED_CBO = "CBO file is incomplete or malformed.";
const char *const INVALID_BYTECODE = "CBO file contains invalid bytecode";


DEFINE_TEST(ValidCboLoads)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	ASSERT_LOAD_SUCCEEDS(cbo, DEFAULT_LOAD_OPTIONS);

	Cbo dataCbo;
	COMPILE_CBO(DATA_SCRIPT_NAME, dataCbo);
	const LoadOptions dataOptions = {1, false, nullptr};
	ASSERT_LOAD_SUCCEEDS(dataCbo, dataOptions);
}


DEFINE_TEST(Truncation)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const size_t size = cbo.mSize;

	for (size_t length = 0; length < size; ++length)
	{
		cbo.mSize = length;
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, nullptr, cbo, DEFAULT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(InvalidMagicNumber)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	cbo.mBytes[MAGIC_NUMBER_OFFSET] ^= 0xff;
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, "CBO file contains invalid magic number", cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(UnsupportedVersion)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	WriteLE16(cbo, MAJOR_VERSION_OFFSET, uint32_t(Bond::CBO_MAX_SUPPORTED_MAJOR_VERSION) + 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, "Unsupported CBO file format version", cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(IncompatiblePointerSize)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	WriteLE16(cbo, FLAGS_OFFSET, ReadLE16(cbo, FLAGS_OFFSET) ^ 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, "CBO compiled with incompatible pointer size", cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(BadTableSize)
{
	Cbo original;
	COMPILE_CBO(SCRIPT_NAME, original);
	const uint32_t tableSize = ReadLE32(original, TABLE_SIZE_OFFSET);

	Cbo cbo = original;
	WriteLE32(cbo, TABLE_SIZE_OFFSET, tableSize + 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);

	cbo = original;
	WriteLE32(cbo, TABLE_SIZE_OFFSET, tableSize - 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(BadBlobSize)
{
	Cbo original;
	COMPILE_CBO(SCRIPT_NAME, original);

	Cbo cbo = original;
	const size_t listBlobOffset = GetListBlobOffset(cbo);
	WriteLE32(cbo, listBlobOffset, ReadLE32(cbo, listBlobOffset) + 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);

	cbo = original;
	const FunctionBlob blob = GetFirstFunctionBlob(__FILE__, __LINE__, cbo);
	WriteLE32(cbo, blob.mBlobOffset, ReadLE32(cbo, blob.mBlobOffset) - 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(BadCodeSize)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);
	WriteLE32(cbo, blob.mCodeSizeOffset, uint32_t(blob.mCodeSize) + 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(InvalidFunctionBlob)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstFunctionBlob(__FILE__, __LINE__, cbo);
	WriteLE32(cbo, blob.mArgSizeOffset, ReadLE32(cbo, blob.mArgSizeOffset) + 1);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, "CBO file contains an invalid function blob", cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(InvalidFramePointerAlignment)
{
	Cbo original;
	COMPILE_CBO(SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstFunctionBlob(__FILE__, __LINE__, original);

	// Zero would align the frame pointer to null, 24 is not a power of two and 4 is less than a slot.
	const uint32_t invalidAlignments[] = {0, 4, 24};
	for (const uint32_t alignment: invalidAlignments)
	{
		Cbo cbo = original;
		WriteLE32(cbo, blob.mFramePointerAlignmentOffset, alignment);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, "CBO file contains an invalid function blob", cbo, DEFAULT_LOAD_OPTIONS);
	}

	Cbo cbo = original;
	WriteLE32(cbo, blob.mFramePointerAlignmentOffset, 64);
	ASSERT_LOAD_SUCCEEDS(cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(SizeAndTypeMismatch)
{
	Cbo original;
	COMPILE_CBO(SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstFunctionBlob(__FILE__, __LINE__, original);
	const uint32_t returnType = ReadLE32(original, blob.mReturnTypeOffset);
	ASSERT_MESSAGE(Bond::SignatureType(returnType & 0xf) == Bond::SIG_INT, "Expected the first function to return int.");

	// An int of size 8.
	Cbo cbo = original;
	WriteLE32(cbo, blob.mReturnTypeOffset, Bond::EncodeSizeAndType(8, Bond::SIG_INT));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);

	// A type value beyond the last signature type.
	cbo = original;
	WriteLE32(cbo, blob.mReturnTypeOffset, (returnType & ~uint32_t(0xf)) | uint32_t(Bond::SIG_AGGREGATE + 1));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(InvalidDataBlob)
{
	// The script defines Global, Long and Pointer, in that order.
	Cbo original;
	COMPILE_CBO(DATA_SCRIPT_NAME, original);
	const LoadOptions options = {1, false, nullptr};
	const DataBlob longBlob = GetDataBlob(__FILE__, __LINE__, original, 1);
	const DataBlob pointerBlob = GetDataBlob(__FILE__, __LINE__, original, 2);
	ASSERT_MESSAGE(Bond::SignatureType(ReadLE32(original, longBlob.mTypeOffset) & 0xf) == Bond::SIG_LONG, "Expected the second global to be a long.");
	ASSERT_MESSAGE(Bond::SignatureType(ReadLE32(original, pointerBlob.mTypeOffset) & 0xf) == Bond::SIG_POINTER, "Expected the third global to be a pointer.");

	// The loader writes 8 bytes for a long, whatever its declared size.
	Cbo cbo = original;
	WriteLE32(cbo, longBlob.mTypeOffset, Bond::EncodeSizeAndType(0, Bond::SIG_LONG));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, options);

	// Zero would align the data to null and 3 is not a power of two.
	const uint32_t invalidAlignments[] = {0, 3};
	for (const uint32_t alignment: invalidAlignments)
	{
		cbo = original;
		WriteLE32(cbo, pointerBlob.mPayloadOffset, alignment);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, options);
	}

	// A pointer aligned beyond a slot must be accounted for when sizing the data.
	cbo = original;
	WriteLE32(cbo, pointerBlob.mPayloadOffset, 64);
	ASSERT_LOAD_SUCCEEDS(cbo, options);
}


DEFINE_TEST(ConstantIndexOutOfRange)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, cbo, Bond::OC_PARAM_VAL32);
	WriteLE16(cbo, operandOffset, ReadLE16(cbo, VALUE32_COUNT_OFFSET));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(NameIndexOutOfRange)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, cbo, Bond::OC_PARAM_NAME);
	WriteLE16(cbo, operandOffset, ReadLE16(cbo, QUALIFIED_NAME_COUNT_OFFSET));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(FunctionNameIndexOutOfRange)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstFunctionBlob(__FILE__, __LINE__, cbo);
	WriteLE16(cbo, blob.mNameOffset, ReadLE16(cbo, QUALIFIED_NAME_COUNT_OFFSET));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
}


DEFINE_TEST(UnboundNativeFunction)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const LoadOptions options = {1, true, nullptr};
	ASSERT_LOAD_FAILS(Bond::Exception::UNRESOLVED_SYMBOL, "Native function 'UnboundNative' is not bound.", cbo, options);
}


DEFINE_TEST(UnresolvedCrossCboReference)
{
	// The script calls Bond.SqrtD, which is defined in the math library's CBO.
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const LoadOptions options = {1, false, &UNBOUND_NATIVE_BINDING_COLLECTION};
	ASSERT_LOAD_FAILS(Bond::Exception::UNRESOLVED_SYMBOL, "Unresolved qualified name 'Bond.SqrtD'.", cbo, options);
}


DEFINE_TEST(FunctionDefinedTwice)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const LoadOptions options = {2, true, nullptr};
	ASSERT_LOAD_FAILS(Bond::Exception::DUPLICATE_SYMBOL, "Function '", cbo, options);
}


DEFINE_TEST(DataDefinedTwice)
{
	Cbo cbo;
	COMPILE_CBO(DATA_SCRIPT_NAME, cbo);
	const LoadOptions options = {2, false, nullptr};
	ASSERT_LOAD_FAILS(Bond::Exception::DUPLICATE_SYMBOL, "Data 'Global' is defined multiple times.", cbo, options);
}


DEFINE_TEST(BindingTargetNotNative)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const Bond::NativeFunctionBinding bindings[] = {{"GetLargeConstant", &UnboundNative, nullptr}};
	const Bond::NativeBindingCollection bindingCollection = {bindings, 1};
	const LoadOptions options = {1, true, &bindingCollection};
	ASSERT_LOAD_FAILS(Bond::Exception::API_MISUSE, "Target function 'GetLargeConstant' of native function binding is not native.", cbo, options);
}


// These are bound to the native Bond function DoubleFromDouble, but never called. Only their signatures
// matter, and only that of the first one matches.
double DoubleFromDouble(double x) { return x; }
double DoubleFromFloat(float x) { return double(x); }
float FloatFromDouble(double x) { return float(x); }
double DoubleFromTwoDoubles(double x, double) { return x; }
double DoubleFromNothing() { return 0.0; }
void VoidFromDouble(double) {}


// The signatures of typed bindings are checked when they are bound, whatever the value of
// BOND_RUNTIME_CHECKS_ENABLED.
DEFINE_TEST(BindingSignatureMismatch)
{
	Cbo cbo;
	COMPILE_CBO(BINDING_SCRIPT_NAME, cbo);

	const Bond::NativeFunctionBinding matchingBinding = Bond::BindNative<&DoubleFromDouble>("DoubleFromDouble");
	const Bond::NativeBindingCollection matchingCollection = {&matchingBinding, 1};
	const LoadOptions matchingOptions = {1, false, &matchingCollection};
	ASSERT_LOAD_SUCCEEDS(cbo, matchingOptions);

	const Bond::NativeFunctionBinding bindings[] =
	{
		Bond::BindNative<&DoubleFromFloat>("DoubleFromDouble"),
		Bond::BindNative<&FloatFromDouble>("DoubleFromDouble"),
		Bond::BindNative<&DoubleFromTwoDoubles>("DoubleFromDouble"),
		Bond::BindNative<&DoubleFromNothing>("DoubleFromDouble"),
		Bond::BindNative<&VoidFromDouble>("DoubleFromDouble"),
	};
	for (const Bond::NativeFunctionBinding &binding: bindings)
	{
		const Bond::NativeBindingCollection bindingCollection = {&binding, 1};
		const LoadOptions options = {1, false, &bindingCollection};
		ASSERT_LOAD_FAILS(
			Bond::Exception::API_MISUSE,
			"Native function 'DoubleFromDouble' is bound to a C++ function with a different signature. Expected 'double (double)'.",
			cbo, options);
	}
}


DEFINE_TEST(BindingWithNoFunction)
{
	Cbo cbo;
	COMPILE_CBO(SCRIPT_NAME, cbo);
	const Bond::NativeFunctionBinding bindings[] = {{"NoSuchFunction", &UnboundNative, nullptr}};
	const Bond::NativeBindingCollection bindingCollection = {bindings, 1};
	const LoadOptions options = {1, true, &bindingCollection};
	ASSERT_LOAD_FAILS(Bond::Exception::UNRESOLVED_SYMBOL, "Unresolved qualified name 'NoSuchFunction'.", cbo, options);
}


// The ext script loads without the standard library.
const LoadOptions EXT_LOAD_OPTIONS = {1, false, nullptr};


DEFINE_TEST(ExtTableLoads)
{
	Cbo cbo;
	COMPILE_CBO(EXT_SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);

	// The three ext instructions share one entry: lea_fp with the far offset of x.
	ASSERT_MESSAGE(ReadLE16(cbo, blob.mExtCountOffset) == 1, "Expected one extended instruction table entry.");
	ASSERT_MESSAGE(ReadLE16(cbo, blob.mExtTableOffset) == uint32_t(Bond::OPCODE_LEA_FP), "Expected a lea_fp entry.");
	ASSERT_MESSAGE(int32_t(ReadLE32(cbo, blob.mExtTableOffset + 2)) >= 32768, "Expected a far frame offset.");
	ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);
}


DEFINE_TEST(ExtIndexOutOfRange)
{
	Cbo cbo;
	COMPILE_CBO(EXT_SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, cbo, Bond::OC_PARAM_EXT);
	WriteLE16(cbo, operandOffset, ReadLE16(cbo, blob.mExtCountOffset));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);
}


DEFINE_TEST(ExtInvalidOpCode)
{
	Cbo original;
	COMPILE_CBO(EXT_SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, original);

	// A secondary opcode, opcodes that ext can't execute, and a value beyond the last opcode.
	const uint32_t invalidOpCodes[] =
	{
		256,
		0xffff,
		uint32_t(Bond::OPCODE_ADDI),
		uint32_t(Bond::OPCODE_LEA_FP + 1),
		uint32_t(Bond::OPCODE_EXT),
		uint32_t(Bond::OPCODE_LOOKUPSWITCH),
		uint32_t(Bond::NUM_OPCODES),
	};
	for (const uint32_t opCode: invalidOpCodes)
	{
		Cbo cbo = original;
		WriteLE16(cbo, blob.mExtTableOffset, opCode);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(ExtMemOpCodes)
{
	Cbo original;
	COMPILE_CBO(EXT_SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, original);

	// The memory instructions take a size, which ext can extend to 32 bits.
	const uint32_t memOpCodes[] =
	{
		uint32_t(Bond::OPCODE_LOADMEM),
		uint32_t(Bond::OPCODE_MEMCOPY),
		uint32_t(Bond::OPCODE_MEMZERO),
		uint32_t(Bond::OPCODE_RETURNMEM),
	};
	for (const uint32_t opCode: memOpCodes)
	{
		Cbo cbo = original;
		WriteLE16(cbo, blob.mExtTableOffset, opCode);
		WriteLE32(cbo, blob.mExtTableOffset + 2, 70000);
		ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(ExtBranchTarget)
{
	Cbo original;
	COMPILE_CBO(EXT_SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, original);

	// Turn the shared lea_fp entry into a goto. Its offset is relative to the end of each ext
	// instruction, so it must be in range at every one of them. The first ext instruction ends at
	// operandOffset + 2 and the last one before the end of the code.
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, original, Bond::OC_PARAM_EXT);
	const int32_t firstEnd = int32_t(operandOffset + sizeof(Bond::Value16) - blob.mCodeOffset);
	const int32_t codeSize = int32_t(blob.mCodeSize);

	Cbo cbo = original;
	WriteLE16(cbo, blob.mExtTableOffset, uint32_t(Bond::OPCODE_GOTO));
	WriteLE32(cbo, blob.mExtTableOffset + 2, uint32_t(-firstEnd));
	ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);

	WriteLE32(cbo, blob.mExtTableOffset + 2, uint32_t(-firstEnd - 1));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);

	// Past the end of the code from the first ext instruction.
	WriteLE32(cbo, blob.mExtTableOffset + 2, uint32_t(codeSize - firstEnd + 1));
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);

	// A far offset, well out of range, as a conditional branch.
	WriteLE16(cbo, blob.mExtTableOffset, uint32_t(Bond::OPCODE_IFLTI));
	WriteLE32(cbo, blob.mExtTableOffset + 2, 40000);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);
}


DEFINE_TEST(ExtTableTruncated)
{
	// A table count that claims more entries than the blob holds.
	Cbo cbo;
	COMPILE_CBO(EXT_SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);
	WriteLE16(cbo, blob.mExtCountOffset, 2);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, nullptr, cbo, EXT_LOAD_OPTIONS);
}


DEFINE_TEST(InvalidOpCode)
{
	// A byte that isn't an opcode.
	Cbo cbo;
	COMPILE_CBO(EXT_SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);
	cbo.mBytes[blob.mCodeOffset] = uint8_t(Bond::NUM_OPCODES);
	ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, INVALID_BYTECODE, cbo, EXT_LOAD_OPTIONS);
}


#define TEST_ITEMS                              \
  TEST_ITEM(ValidCboLoads)                      \
  TEST_ITEM(Truncation)                         \
  TEST_ITEM(InvalidMagicNumber)                 \
  TEST_ITEM(UnsupportedVersion)                 \
  TEST_ITEM(IncompatiblePointerSize)            \
  TEST_ITEM(BadTableSize)                       \
  TEST_ITEM(BadBlobSize)                        \
  TEST_ITEM(BadCodeSize)                        \
  TEST_ITEM(InvalidFunctionBlob)                \
  TEST_ITEM(InvalidFramePointerAlignment)       \
  TEST_ITEM(SizeAndTypeMismatch)                \
  TEST_ITEM(InvalidDataBlob)                    \
  TEST_ITEM(ConstantIndexOutOfRange)            \
  TEST_ITEM(NameIndexOutOfRange)                \
  TEST_ITEM(FunctionNameIndexOutOfRange)        \
  TEST_ITEM(UnboundNativeFunction)              \
  TEST_ITEM(UnresolvedCrossCboReference)        \
  TEST_ITEM(FunctionDefinedTwice)               \
  TEST_ITEM(DataDefinedTwice)                   \
  TEST_ITEM(BindingTargetNotNative)             \
  TEST_ITEM(BindingSignatureMismatch)           \
  TEST_ITEM(BindingWithNoFunction)              \
  TEST_ITEM(ExtTableLoads)                      \
  TEST_ITEM(ExtIndexOutOfRange)                 \
  TEST_ITEM(ExtInvalidOpCode)                   \
  TEST_ITEM(ExtMemOpCodes)                      \
  TEST_ITEM(ExtBranchTarget)                    \
  TEST_ITEM(ExtTableTruncated)                  \
  TEST_ITEM(InvalidOpCode)                      \

RUN_TESTS(CboLoader, TEST_ITEMS)
