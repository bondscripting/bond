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
const char *const SWITCH_SCRIPT_NAME = "scripts/vm_CboLoaderSwitch.bond";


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


void CompileCbo(const char *assertFile, int assertLine, const char *scriptName, Cbo &cbo, bool emitDebugInfo = false)
{
	cbo.mSize = TestFramework::CompileScriptToCbo(
		assertFile, assertLine, scriptName, cbo.mBytes, sizeof(cbo.mBytes), emitDebugInfo);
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
	size_t mBlobOffset;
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
				return DataBlob{offset, offset + 8, offset + 12};
			}
			--index;
		}
		offset += ReadLE32(cbo, offset);
	}
	throw TestFramework::AssertionFailure(assertFile, assertLine, "CBO contains too few data blobs.");
}


/// \brief Returns the offset of the metadata of a function blob, which is also that of the end of the
/// blob if it has none.
size_t GetMetadataOffset(const Cbo &cbo, const FunctionBlob &blob)
{
	return blob.mExtTableOffset + (ReadLE16(cbo, blob.mExtCountOffset) * Bond::BOND_EXT_ENTRY_SIZE);
}


/// \brief Metadata blobs to put in a function or data blob of a CBO.
struct Metadata
{
	void Append16(uint32_t value)
	{
		mBytes[mSize++] = uint8_t(value);
		mBytes[mSize++] = uint8_t(value >> 8);
	}

	void Append32(uint32_t value)
	{
		Append16(value);
		Append16(value >> 16);
	}

	void AppendBytes(const uint8_t *bytes, size_t numBytes)
	{
		memcpy(mBytes + mSize, bytes, numBytes);
		mSize += numBytes;
	}

	/// \brief Starts a blob whose contents, of the given size, are appended after it.
	void AppendBlobHeader(size_t idIndex, size_t contentSize)
	{
		Append32(uint32_t(BLOB_HEADER_SIZE + contentSize));
		Append16(uint32_t(idIndex));
	}

	void AppendLineEntry(uint32_t codeOffset, uint32_t line, size_t fileNameIndex, uint32_t reserved = 0)
	{
		Append32(codeOffset);
		Append32(line);
		Append16(reserved);
		Append16(uint32_t(fileNameIndex));
	}

	static const size_t BLOB_HEADER_SIZE = 6;

	uint8_t mBytes[512];
	size_t mSize = 0;
};


/// \brief Replaces the metadata of the function or data blob at blobOffset, which starts at
/// metadataOffset.
void SetMetadata(Cbo &cbo, size_t blobOffset, size_t metadataOffset, const Metadata &metadata)
{
	const size_t listBlobOffset = GetListBlobOffset(cbo);
	const size_t oldBlobSize = ReadLE32(cbo, blobOffset);
	const size_t oldBlobEnd = blobOffset + oldBlobSize;
	const size_t newBlobEnd = metadataOffset + metadata.mSize;

	WriteLE32(cbo, blobOffset, uint32_t(newBlobEnd - blobOffset));
	WriteLE32(cbo, listBlobOffset, uint32_t(ReadLE32(cbo, listBlobOffset) + newBlobEnd - oldBlobEnd));
	memmove(cbo.mBytes + newBlobEnd, cbo.mBytes + oldBlobEnd, cbo.mSize - oldBlobEnd);
	memcpy(cbo.mBytes + metadataOffset, metadata.mBytes, metadata.mSize);
	cbo.mSize = cbo.mSize + newBlobEnd - oldBlobEnd;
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

#define COMPILE_DEBUG_INFO_CBO(scriptName, cbo)                                                \
  CompileCbo(__FILE__, __LINE__, (scriptName), (cbo), true)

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

	// Sizes that overflow on 32-bit hosts if anything is added to them. The end of the code would then
	// lie before its start, where the last bytes of the size and the zeros after them would be read as
	// an extended instruction table that fits in the file.
	const size_t PADDING = 4096;
	memset(cbo.mBytes + blob.mCodeOffset, 0, blob.mCodeSize);
	memset(cbo.mBytes + cbo.mSize, 0, PADDING);
	cbo.mSize += PADDING;
	const uint32_t codeSizes[] = {uint32_t(-1), uint32_t(-2), uint32_t(-3), uint32_t(-4), 0x80000000};
	for (const uint32_t codeSize: codeSizes)
	{
		WriteLE32(cbo, blob.mCodeSizeOffset, codeSize);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, DEFAULT_LOAD_OPTIONS);
	}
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


DEFINE_TEST(TableSwitchRange)
{
	Cbo original;
	COMPILE_CBO(SWITCH_SCRIPT_NAME, original);
	ASSERT_LOAD_SUCCEEDS(original, EXT_LOAD_OPTIONS);

	FunctionBlob blob;
	ASSERT_MESSAGE(GetFunctionBlob(original, 0, blob), "The CBO contains no function.");
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, original, Bond::OC_PARAM_TABLESWITCH);
	const size_t tableOffset = blob.mCodeOffset + Bond::AlignUp(operandOffset - blob.mCodeOffset, sizeof(Bond::Value32));
	const size_t codeEnd = blob.mCodeOffset + blob.mCodeSize;
	ASSERT_MESSAGE(tableOffset < codeEnd, "The tableswitch is not in the first function.");

	// Every offset in the table is 0, and the rest of the code is nops, so that the code is valid
	// however few matches the validator believes there to be.
	memset(original.mBytes + tableOffset, int(Bond::OPCODE_NOP), codeEnd - tableOffset);

	struct
	{
		int32_t mMinMatch;
		int32_t mMaxMatch;
		const char *mExpectedError;
	}
	const cases[] =
	{
		{0, 0, nullptr},
		{-1, 1, nullptr},
		{Bond::BOND_INT_MIN, Bond::BOND_INT_MIN, nullptr},
		{Bond::BOND_INT_MAX, Bond::BOND_INT_MAX, nullptr},
		{1, 0, INVALID_BYTECODE},
		{Bond::BOND_INT_MAX, Bond::BOND_INT_MIN, INVALID_BYTECODE},
		{0, 0xffff, MALFORMED_CBO},
		// The number of matches is 2^32, which overflows to 0.
		{Bond::BOND_INT_MIN, Bond::BOND_INT_MAX, MALFORMED_CBO},
		// The size of the table in bytes overflows 32 bits.
		{0, 0x3fffffff, MALFORMED_CBO},
		{0, 0x40000000, MALFORMED_CBO},
		{0, Bond::BOND_INT_MAX, MALFORMED_CBO},
		{Bond::BOND_INT_MIN, -1, MALFORMED_CBO},
		{Bond::BOND_INT_MIN, 0, MALFORMED_CBO},
	};
	for (const auto &testCase: cases)
	{
		Cbo cbo = original;
		WriteLE32(cbo, tableOffset + sizeof(Bond::Value32), uint32_t(testCase.mMinMatch));
		WriteLE32(cbo, tableOffset + (2 * sizeof(Bond::Value32)), uint32_t(testCase.mMaxMatch));
		if (testCase.mExpectedError == nullptr)
		{
			ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);
		}
		else
		{
			ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, testCase.mExpectedError, cbo, EXT_LOAD_OPTIONS);
		}
	}
}


DEFINE_TEST(LookupSwitchCount)
{
	Cbo original;
	COMPILE_CBO(SWITCH_SCRIPT_NAME, original);
	ASSERT_LOAD_SUCCEEDS(original, EXT_LOAD_OPTIONS);

	FunctionBlob blob;
	ASSERT_MESSAGE(GetFunctionBlob(original, 1, blob), "The CBO contains too few functions.");
	const size_t operandOffset = FindOperand(__FILE__, __LINE__, original, Bond::OC_PARAM_LOOKUPSWITCH);
	const size_t tableOffset = blob.mCodeOffset + Bond::AlignUp(operandOffset - blob.mCodeOffset, sizeof(Bond::Value32));
	const size_t entriesOffset = tableOffset + (2 * sizeof(Bond::Value32));
	const size_t codeEnd = blob.mCodeOffset + blob.mCodeSize;
	ASSERT_MESSAGE((operandOffset > blob.mCodeOffset) && (entriesOffset < codeEnd), "The lookupswitch is not in the second function.");

	// The entries must not be read, since there are too many of them. Make their offsets invalid, so
	// that a validator that does read them stops at the first one rather than at the last.
	memset(original.mBytes + entriesOffset, 0x80, codeEnd - entriesOffset);

	// The size of the entries in bytes overflows 32 bits, except for the first count.
	const uint32_t matchCounts[] = {0xffff, 0x20000000, 0x20000001, 0x40000000, 0x80000000, 0x80000001, uint32_t(-1)};
	for (const uint32_t matchCount: matchCounts)
	{
		Cbo cbo = original;
		WriteLE32(cbo, tableOffset, 0);
		WriteLE32(cbo, tableOffset + sizeof(Bond::Value32), matchCount);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, EXT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(LineTableLoads)
{
	// The functions of each CBO have their own line tables, which refer to their own strings.
	Cbo cbo;
	COMPILE_DEBUG_INFO_CBO(SCRIPT_NAME, cbo);
	Cbo extCbo;
	COMPILE_DEBUG_INFO_CBO(EXT_SCRIPT_NAME, extCbo);

	Bond::DefaultAllocator allocator;
	TestFramework::AllocationLeakGuard<Bond::DefaultAllocator> leakGuard(allocator, "CBO loader", __FILE__, __LINE__);
	{
		Bond::CboLoader cboLoader(allocator);
		Bond::AddAllLibs(cboLoader);
		cboLoader.AddNativeBindingCollection(UNBOUND_NATIVE_BINDING_COLLECTION);
		cboLoader.AddCboFile(cbo.mBytes, cbo.mSize);
		cboLoader.AddCboFile(extCbo.mBytes, extCbo.mSize);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();

		struct
		{
			const char *mFunctionName;
			const char *mFileName;
			uint32_t mFirstLine;
			uint32_t mLastLine;
		}
		const expectations[] =
		{
			{"GetLargeConstant", SCRIPT_NAME, 12, 12},
			{"CallGetLargeConstant", SCRIPT_NAME, 17, 17},
			{"CallSqrt", SCRIPT_NAME, 22, 22},
			{"CallUnboundNative", SCRIPT_NAME, 27, 27},
			{"FarLocal", EXT_SCRIPT_NAME, 6, 9},
		};
		for (const auto &expectation: expectations)
		{
			const Bond::Function *function = codeSegmentHandle->FindFunction(expectation.mFunctionName);
			ASSERT_FORMAT(function != nullptr, "Function '%s' is missing.", expectation.mFunctionName);
			const Bond::SourceLocation first = function->FindSourceLocation(0);
			const Bond::SourceLocation last = function->FindSourceLocation(function->mCodeSize - 1);
			ASSERT_FORMAT(first.IsValid() && (strcmp(first.mFileName, expectation.mFileName) == 0) && (first.mLine == expectation.mFirstLine),
				"The first instruction of '%s' is on line %d.", expectation.mFunctionName, int(first.mLine));
			ASSERT_FORMAT(last.IsValid() && (strcmp(last.mFileName, expectation.mFileName) == 0) && (last.mLine == expectation.mLastLine),
				"The last instruction of '%s' is on line %d.", expectation.mFunctionName, int(last.mLine));
		}
	}
}


DEFINE_TEST(FunctionWithoutLineTable)
{
	Cbo original;
	COMPILE_DEBUG_INFO_CBO(SCRIPT_NAME, original);

	// The functions that have code, in the order of their blobs. Each is on a single line.
	struct
	{
		const char *mFunctionName;
		uint32_t mLine;
	}
	const functions[] = {{"GetLargeConstant", 12}, {"CallGetLargeConstant", 17}, {"CallSqrt", 22}, {"CallUnboundNative", 27}};
	const size_t numFunctions = sizeof(functions) / sizeof(*functions);

	size_t numScriptBlobs = 0;
	FunctionBlob blob;
	for (size_t i = 0; GetFunctionBlob(original, i, blob); ++i)
	{
		if (blob.mCodeSize == 0)
		{
			continue;
		}

		// Remove the line table of a function. The others must keep theirs.
		Cbo cbo = original;
		SetMetadata(cbo, blob.mBlobOffset, GetMetadataOffset(cbo, blob), Metadata());

		Bond::DefaultAllocator allocator;
		Bond::CboLoader cboLoader(allocator);
		Bond::AddAllLibs(cboLoader);
		cboLoader.AddNativeBindingCollection(UNBOUND_NATIVE_BINDING_COLLECTION);
		cboLoader.AddCboFile(cbo.mBytes, cbo.mSize);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();

		for (size_t j = 0; j < numFunctions; ++j)
		{
			const Bond::Function *function = codeSegmentHandle->FindFunction(functions[j].mFunctionName);
			ASSERT_FORMAT(function != nullptr, "Function '%s' is missing.", functions[j].mFunctionName);
			const uint32_t expectedLine = (j == numScriptBlobs) ? 0 : functions[j].mLine;
			for (size_t pc = 0; pc < function->mCodeSize; ++pc)
			{
				const Bond::SourceLocation location = function->FindSourceLocation(pc);
				ASSERT_FORMAT((location.mLine == expectedLine) && (location.IsValid() == (expectedLine != 0)),
					"Expected pc %d of '%s' to be on line %d, but was %d.",
					int(pc), functions[j].mFunctionName, int(expectedLine), int(location.mLine));
			}
		}
		++numScriptBlobs;
	}
	ASSERT_FORMAT(numScriptBlobs == numFunctions, "Expected %d functions, but was %d.", int(numFunctions), int(numScriptBlobs));
}


DEFINE_TEST(FunctionCopyKeepsLines)
{
	Cbo cbo;
	COMPILE_DEBUG_INFO_CBO(EXT_SCRIPT_NAME, cbo);

	Bond::DefaultAllocator allocator;
	Bond::CboLoader cboLoader(allocator);
	cboLoader.AddCboFile(cbo.mBytes, cbo.mSize);
	Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
	const Bond::Function *function = codeSegmentHandle->FindFunction("FarLocal");
	ASSERT_MESSAGE(function != nullptr, "Function 'FarLocal' is missing.");

	const Bond::Function copy = *function;
	for (size_t pc = 0; pc < function->mCodeSize; ++pc)
	{
		const Bond::SourceLocation expected = function->FindSourceLocation(pc);
		const Bond::SourceLocation actual = copy.FindSourceLocation(pc);
		ASSERT_FORMAT(expected.IsValid() && (actual.mFileName == expected.mFileName) && (actual.mLine == expected.mLine),
			"Expected pc %d to be on line %d, but was %d.", int(pc), int(expected.mLine), int(actual.mLine));
	}
}


// Builds a CBO with static initializers that contain a single instruction, the i'th of which is on
// line i + 1. Valid files have at most one, but the names of other functions would have to be unique.
Bond::Allocator::Handle<uint8_t> BuildStaticInitializerCbo(Bond::Allocator &allocator, size_t numInitializers, size_t &cboSize)
{
	const char *const strings[] = {"List", "Func", "Line", "a.bond"};
	Metadata table;
	for (const char *str: strings)
	{
		table.Append16(uint32_t(strlen(str)));
		table.AppendBytes(reinterpret_cast<const uint8_t *>(str), strlen(str));
	}
	table.Append16(0); // The qualified name of static initializers has no elements.

	Metadata function;
	const size_t lineBlobSize = Metadata::BLOB_HEADER_SIZE + sizeof(Bond::Value32) + Bond::BOND_LINE_ENTRY_SIZE;
	function.AppendBlobHeader(1, (2 * sizeof(Bond::Value16)) + (7 * sizeof(Bond::Value32)) + 1 + sizeof(Bond::Value16) + lineBlobSize);
	function.Append16(0);
	function.Append32(Bond::EncodeSizeAndType(0, Bond::SIG_VOID));
	function.Append16(0);
	const uint32_t sizes[] = {0, 0, 0, 0, uint32_t(Bond::BOND_SLOT_SIZE), 1};
	for (const uint32_t size: sizes)
	{
		function.Append32(size);
	}
	const uint8_t code = uint8_t(Bond::OPCODE_RETURN);
	function.AppendBytes(&code, 1);
	function.Append16(0);
	function.AppendBlobHeader(2, sizeof(Bond::Value32) + Bond::BOND_LINE_ENTRY_SIZE);
	function.Append32(1);

	Metadata header;
	header.Append32(Bond::CBO_MAGIC_NUMBER);
	header.Append16(Bond::CBO_MAJOR_VERSION);
	header.Append16(Bond::CBO_MINOR_VERSION);
	header.Append16(Bond::EncodePointerSize(0, Bond::BOND_NATIVE_POINTER_SIZE));
	header.Append32(uint32_t(VALUE32_TABLE_OFFSET - TABLE_SIZE_OFFSET + table.mSize));
	header.Append16(0);
	header.Append16(0);
	header.Append16(4);
	header.Append16(1);
	header.AppendBytes(table.mBytes, table.mSize);
	const size_t functionSize = function.mSize + Bond::BOND_LINE_ENTRY_SIZE;
	header.AppendBlobHeader(0, sizeof(Bond::Value32) + (numInitializers * functionSize));
	header.Append32(uint32_t(numInitializers));

	cboSize = header.mSize + (numInitializers * functionSize);
	auto cbo = allocator.AllocOwned<uint8_t>(cboSize);
	memcpy(cbo.get(), header.mBytes, header.mSize);
	uint8_t *destination = cbo.get() + header.mSize;
	for (size_t i = 0; i < numInitializers; ++i)
	{
		Metadata initializer = function;
		initializer.AppendLineEntry(0, uint32_t(i + 1), 3);
		memcpy(destination, initializer.mBytes, initializer.mSize);
		destination += initializer.mSize;
	}
	return cbo;
}


DEFINE_TEST(LineTableLimit)
{
	Bond::DefaultAllocator allocator;
	{
		size_t size = 0;
		auto cbo = BuildStaticInitializerCbo(allocator, Bond::BOND_MAX_LINE_TABLE_COUNT, size);
		Bond::CboLoader cboLoader(allocator);
		cboLoader.AddCboFile(cbo.get(), size);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		ASSERT_FORMAT(codeSegmentHandle->GetStaticInitializerCount() == Bond::BOND_MAX_LINE_TABLE_COUNT,
			"Expected %d static initializers, but was %d.", int(Bond::BOND_MAX_LINE_TABLE_COUNT), int(codeSegmentHandle->GetStaticInitializerCount()));
		for (uint32_t i = 0; i < uint32_t(Bond::BOND_MAX_LINE_TABLE_COUNT); ++i)
		{
			const Bond::SourceLocation location = codeSegmentHandle->GetStaticInitializerAtIndex(i).FindSourceLocation(0);
			ASSERT_FORMAT(location.IsValid() && (location.mLine == (i + 1)),
				"Expected static initializer %d to be on line %d, but was %d.", int(i), int(i + 1), int(location.mLine));
		}
	}

	size_t size = 0;
	auto cbo = BuildStaticInitializerCbo(allocator, Bond::BOND_MAX_LINE_TABLE_COUNT + 1, size);
	Bond::CboLoader cboLoader(allocator);
	cboLoader.AddCboFile(cbo.get(), size);
	ASSERT_BOND_EXCEPTION(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cboLoader.Load());
}


DEFINE_TEST(LineTableTruncation)
{
	Cbo cbo;
	COMPILE_DEBUG_INFO_CBO(EXT_SCRIPT_NAME, cbo);
	ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);
	const size_t size = cbo.mSize;

	for (size_t length = 0; length < size; ++length)
	{
		cbo.mSize = length;
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, nullptr, cbo, EXT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(LineTableDoesNotAffectCode)
{
	// The functions are the same with and without line tables, including the indices in their code.
	const char *const scriptNames[] = {SCRIPT_NAME, EXT_SCRIPT_NAME};
	for (const char *scriptName: scriptNames)
	{
		Cbo cbo;
		COMPILE_CBO(scriptName, cbo);
		Cbo debugCbo;
		COMPILE_DEBUG_INFO_CBO(scriptName, debugCbo);

		FunctionBlob blob;
		FunctionBlob debugBlob;
		size_t i = 0;
		for (; GetFunctionBlob(cbo, i, blob); ++i)
		{
			ASSERT_FORMAT(GetFunctionBlob(debugCbo, i, debugBlob), "Function %d of '%s' is missing.", int(i), scriptName);
			const size_t size = GetMetadataOffset(cbo, blob) - blob.mNameOffset;
			const size_t debugSize = GetMetadataOffset(debugCbo, debugBlob) - debugBlob.mNameOffset;
			ASSERT_FORMAT((size == debugSize) && (memcmp(cbo.mBytes + blob.mNameOffset, debugCbo.mBytes + debugBlob.mNameOffset, size) == 0),
				"Function %d of '%s' differs.", int(i), scriptName);

			const bool hasMetadata = (blob.mBlobOffset + ReadLE32(cbo, blob.mBlobOffset)) != GetMetadataOffset(cbo, blob);
			const bool debugHasMetadata = (debugBlob.mBlobOffset + ReadLE32(debugCbo, debugBlob.mBlobOffset)) != GetMetadataOffset(debugCbo, debugBlob);
			ASSERT_FORMAT(!hasMetadata, "Function %d of '%s' has unexpected metadata.", int(i), scriptName);
			ASSERT_FORMAT(debugHasMetadata == (debugBlob.mCodeSize > 0), "Function %d of '%s' has the wrong metadata.", int(i), scriptName);
		}
		ASSERT_FORMAT((i > 0) && !GetFunctionBlob(debugCbo, i, debugBlob), "'%s' has the wrong number of functions.", scriptName);
	}
}


DEFINE_TEST(InvalidLineTable)
{
	Cbo original;
	COMPILE_DEBUG_INFO_CBO(EXT_SCRIPT_NAME, original);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, original);
	const size_t metadataOffset = GetMetadataOffset(original, blob);
	const size_t lineIndex = FindStringIndex(original, Bond::BOND_LINE_BLOB_ID);
	const size_t fileNameIndex = FindStringIndex(original, EXT_SCRIPT_NAME);
	const size_t stringCount = ReadLE16(original, STRING_COUNT_OFFSET);
	const uint32_t codeSize = uint32_t(blob.mCodeSize);
	ASSERT_MESSAGE((lineIndex < stringCount) && (fileNameIndex < stringCount), "The CBO lacks the strings of the line table.");

	struct
	{
		bool mIsValid;
		uint32_t mLineCount;
		uint32_t mCodeOffsets[2];
		uint32_t mLine;
		size_t mFileNameIndex;
		uint32_t mReserved;
	}
	const cases[] =
	{
		{true, 2, {0, codeSize - 1}, 1, fileNameIndex, 0},
		// The first entry may start after the beginning of the code, and the reserved field is ignored.
		{true, 2, {1, 2}, uint32_t(-1), stringCount - 1, 0xffff},
		// The count must match the size of the blob, also if the size that it implies overflows 32 bits.
		{false, 1, {0, 1}, 1, fileNameIndex, 0},
		{false, 3, {0, 1}, 1, fileNameIndex, 0},
		{false, 0x40000002, {0, 1}, 1, fileNameIndex, 0},
		{false, uint32_t(-1), {0, 1}, 1, fileNameIndex, 0},
		// The offsets must increase and lie within the code.
		{false, 2, {1, 1}, 1, fileNameIndex, 0},
		{false, 2, {2, 1}, 1, fileNameIndex, 0},
		{false, 2, {0, codeSize}, 1, fileNameIndex, 0},
		{false, 2, {0, uint32_t(-1)}, 1, fileNameIndex, 0},
		{false, 2, {uint32_t(-1), 0}, 1, fileNameIndex, 0},
		{false, 2, {0, 1}, 0, fileNameIndex, 0},
		{false, 2, {0, 1}, 1, stringCount, 0},
	};
	for (const auto &testCase: cases)
	{
		Metadata metadata;
		metadata.AppendBlobHeader(lineIndex, sizeof(Bond::Value32) + (2 * Bond::BOND_LINE_ENTRY_SIZE));
		metadata.Append32(testCase.mLineCount);
		metadata.AppendLineEntry(testCase.mCodeOffsets[0], 1, fileNameIndex);
		metadata.AppendLineEntry(testCase.mCodeOffsets[1], testCase.mLine, testCase.mFileNameIndex, testCase.mReserved);
		Cbo cbo = original;
		SetMetadata(cbo, blob.mBlobOffset, metadataOffset, metadata);
		if (testCase.mIsValid)
		{
			ASSERT_LOAD_SUCCEEDS(cbo, EXT_LOAD_OPTIONS);
		}
		else
		{
			ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, EXT_LOAD_OPTIONS);
		}
	}

	// Blobs whose sizes don't leave room for a header, a count or a whole number of entries.
	const uint32_t blobSizes[] = {0, 5, 6, 9, 11, 21, 23, uint32_t(-1)};
	for (const uint32_t blobSize: blobSizes)
	{
		Metadata metadata;
		metadata.Append32(blobSize);
		metadata.Append16(uint32_t(lineIndex));
		metadata.Append32(1);
		metadata.AppendLineEntry(0, 1, fileNameIndex);
		Cbo cbo = original;
		SetMetadata(cbo, blob.mBlobOffset, metadataOffset, metadata);
		ASSERT_LOAD_FAILS(Bond::Exception::INVALID_CBO, MALFORMED_CBO, cbo, EXT_LOAD_OPTIONS);
	}
}


DEFINE_TEST(MetadataBlobs)
{
	Cbo original;
	COMPILE_DEBUG_INFO_CBO(SCRIPT_NAME, original);
	const size_t listIndex = FindStringIndex(original, Bond::BOND_LIST_BLOB_ID);
	const size_t lineIndex = FindStringIndex(original, Bond::BOND_LINE_BLOB_ID);
	const size_t fileNameIndex = FindStringIndex(original, SCRIPT_NAME);

	// A blob identified by any other string is of an unknown kind.
	const size_t unknownIndex = fileNameIndex;

	FunctionBlob scriptBlob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, original);
	FunctionBlob nativeBlob = GetFirstFunctionBlob(__FILE__, __LINE__, original);
	for (size_t i = 0; nativeBlob.mCodeSize != 0; ++i)
	{
		ASSERT_MESSAGE(GetFunctionBlob(original, i, nativeBlob), "The CBO contains no native function.");
	}
	const DataBlob dataBlob = GetDataBlob(__FILE__, __LINE__, original, 0);

	struct
	{
		const char *mDescription;
		size_t mBlobOffset;
		size_t mMetadataOffset;
		bool mAcceptsLineTable;
	}
	const targets[] =
	{
		{"function", scriptBlob.mBlobOffset, GetMetadataOffset(original, scriptBlob), true},
		{"native function", nativeBlob.mBlobOffset, GetMetadataOffset(original, nativeBlob), false},
		{"data", dataBlob.mBlobOffset, dataBlob.mPayloadOffset + sizeof(Bond::Value32), false},
	};

	Metadata unknown;
	unknown.AppendBlobHeader(unknownIndex, 3);
	unknown.AppendBytes(reinterpret_cast<const uint8_t *>("\xff\xff\xff"), 3);

	Metadata lineTable;
	lineTable.AppendBlobHeader(lineIndex, sizeof(Bond::Value32) + Bond::BOND_LINE_ENTRY_SIZE);
	lineTable.Append32(1);
	lineTable.AppendLineEntry(0, 1, fileNameIndex);

	// Well-formed function and data blobs, which are only allowed outside of metadata.
	Metadata nestedFunction;
	nestedFunction.AppendBytes(original.mBytes + nativeBlob.mBlobOffset, ReadLE32(original, nativeBlob.mBlobOffset));
	Metadata nestedData;
	nestedData.AppendBytes(original.mBytes + dataBlob.mBlobOffset, ReadLE32(original, dataBlob.mBlobOffset));

	// Lists of one and two blobs, and a list that claims more blobs than it holds.
	Metadata listOfUnknown;
	listOfUnknown.AppendBlobHeader(listIndex, sizeof(Bond::Value32) + unknown.mSize);
	listOfUnknown.Append32(1);
	listOfUnknown.AppendBytes(unknown.mBytes, unknown.mSize);

	Metadata listOfFunction;
	listOfFunction.AppendBlobHeader(listIndex, sizeof(Bond::Value32) + nestedFunction.mSize);
	listOfFunction.Append32(1);
	listOfFunction.AppendBytes(nestedFunction.mBytes, nestedFunction.mSize);

	Metadata listOfBoth;
	listOfBoth.AppendBlobHeader(listIndex, sizeof(Bond::Value32) + listOfUnknown.mSize + lineTable.mSize);
	listOfBoth.Append32(2);
	listOfBoth.AppendBytes(listOfUnknown.mBytes, listOfUnknown.mSize);
	listOfBoth.AppendBytes(lineTable.mBytes, lineTable.mSize);

	Metadata listOfTwoTables;
	listOfTwoTables.AppendBlobHeader(listIndex, sizeof(Bond::Value32) + (2 * lineTable.mSize));
	listOfTwoTables.Append32(2);
	listOfTwoTables.AppendBytes(lineTable.mBytes, lineTable.mSize);
	listOfTwoTables.AppendBytes(lineTable.mBytes, lineTable.mSize);

	Metadata listWithWrongCount;
	listWithWrongCount.AppendBlobHeader(listIndex, sizeof(Bond::Value32) + unknown.mSize);
	listWithWrongCount.Append32(2);
	listWithWrongCount.AppendBytes(unknown.mBytes, unknown.mSize);

	// Metadata is a single blob, so several of them must be in a list.
	Metadata twoBlobs;
	twoBlobs.AppendBytes(unknown.mBytes, unknown.mSize);
	twoBlobs.AppendBytes(unknown.mBytes, unknown.mSize);

	enum Outcome { ACCEPTED, REJECTED, ACCEPTED_WITH_CODE };
	struct
	{
		const char *mDescription;
		const Metadata *mMetadata;
		Outcome mOutcome;
	}
	const cases[] =
	{
		{"unknown blob", &unknown, ACCEPTED},
		{"list of an unknown blob", &listOfUnknown, ACCEPTED},
		{"line table", &lineTable, ACCEPTED_WITH_CODE},
		{"list of an unknown blob and a line table", &listOfBoth, ACCEPTED_WITH_CODE},
		{"two line tables", &listOfTwoTables, REJECTED},
		{"list with a wrong count", &listWithWrongCount, REJECTED},
		{"two blobs", &twoBlobs, REJECTED},
		{"function", &nestedFunction, REJECTED},
		{"list of a function", &listOfFunction, REJECTED},
		{"data", &nestedData, REJECTED},
	};

	for (const auto &target: targets)
	{
		for (const auto &testCase: cases)
		{
			Cbo cbo = original;
			SetMetadata(cbo, target.mBlobOffset, target.mMetadataOffset, *testCase.mMetadata);
			const bool isValid = (testCase.mOutcome == ACCEPTED) ||
				((testCase.mOutcome == ACCEPTED_WITH_CODE) && target.mAcceptsLineTable);
			bool loaded = true;
			Bond::DefaultAllocator allocator;
			try
			{
				LoadCbo(allocator, cbo, DEFAULT_LOAD_OPTIONS);
			}
			catch (const Bond::Exception &e)
			{
				loaded = false;
				ASSERT_FORMAT((e.GetCode() == Bond::Exception::INVALID_CBO) && (strcmp(e.GetMessageText(), MALFORMED_CBO) == 0),
					"Unexpected error for a %s in the metadata of a %s: %s", testCase.mDescription, target.mDescription, e.GetMessageText());
			}
			ASSERT_FORMAT(loaded == isValid, "Expected a %s in the metadata of a %s to be %s.",
				testCase.mDescription, target.mDescription, isValid ? "accepted" : "rejected");
			ASSERT_MESSAGE(allocator.GetNumOutstandingAllocations() == 0, "Memory leak.");
		}
	}

	// The line table is also found in a list, and it doesn't describe the code before its first entry.
	Cbo cbo;
	COMPILE_DEBUG_INFO_CBO(EXT_SCRIPT_NAME, cbo);
	const FunctionBlob blob = GetFirstScriptFunctionBlob(__FILE__, __LINE__, cbo);
	Metadata lateTable;
	lateTable.AppendBlobHeader(FindStringIndex(cbo, Bond::BOND_LIST_BLOB_ID), sizeof(Bond::Value32) + 34);
	lateTable.Append32(1);
	lateTable.AppendBlobHeader(FindStringIndex(cbo, Bond::BOND_LINE_BLOB_ID), sizeof(Bond::Value32) + (2 * Bond::BOND_LINE_ENTRY_SIZE));
	lateTable.Append32(2);
	lateTable.AppendLineEntry(3, 70, FindStringIndex(cbo, EXT_SCRIPT_NAME));
	lateTable.AppendLineEntry(7, 80, FindStringIndex(cbo, EXT_SCRIPT_NAME));
	SetMetadata(cbo, blob.mBlobOffset, GetMetadataOffset(cbo, blob), lateTable);

	Bond::DefaultAllocator allocator;
	{
		Bond::CboLoader cboLoader(allocator);
		cboLoader.AddCboFile(cbo.mBytes, cbo.mSize);
		Bond::CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		const Bond::Function *function = codeSegmentHandle->FindFunction("FarLocal");
		for (size_t pc = 0; pc <= function->mCodeSize; ++pc)
		{
			const uint32_t expectedLine = ((pc < 3) || (pc == function->mCodeSize)) ? 0 : ((pc < 7) ? 70 : 80);
			const Bond::SourceLocation location = function->FindSourceLocation(pc);
			ASSERT_FORMAT((location.mLine == expectedLine) && (location.IsValid() == (expectedLine != 0)),
				"Expected pc %d to be on line %d, but was %d.", int(pc), int(expectedLine), int(location.mLine));
		}
	}
	ASSERT_MESSAGE(allocator.GetNumOutstandingAllocations() == 0, "Memory leak.");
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
  TEST_ITEM(TableSwitchRange)                   \
  TEST_ITEM(LookupSwitchCount)                  \
  TEST_ITEM(LineTableLoads)                     \
  TEST_ITEM(FunctionWithoutLineTable)           \
  TEST_ITEM(FunctionCopyKeepsLines)             \
  TEST_ITEM(LineTableLimit)                     \
  TEST_ITEM(LineTableTruncation)                \
  TEST_ITEM(LineTableDoesNotAffectCode)         \
  TEST_ITEM(InvalidLineTable)                   \
  TEST_ITEM(MetadataBlobs)                      \

RUN_TESTS(CboLoader, TEST_ITEMS)
