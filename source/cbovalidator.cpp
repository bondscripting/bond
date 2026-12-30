#include "bond/io/memoryinputstream.h"
#include "bond/systems/error.h"
#include "bond/systems/math.h"
#include "bond/tools/cboutil.h"
#include "bond/tools/cbovalidator.h"
#include "bond/types/opcodes.h"
#include "bond/types/value.h"

namespace Bond
{

class CboValidatorCore
{
public:
	explicit CboValidatorCore(InputStream &stream):
		mStream(stream),
		mStreamEnd(size_t(stream.GetEndPosition()))
	{}

	CboValidatorCore(const CboValidatorCore &other) = delete;
	CboValidatorCore &operator=(const CboValidatorCore &other) = delete;

	CboValidator::Result Validate();

private:
	size_t ValidateBlobHeader(size_t &idIndex);
	void ValidateBlob();
	void ValidateListBlob();
	void ValidateFunctionBlob(size_t blobEnd);
	void ValidateBranchTarget(int32_t offset, size_t codeStart, size_t codeSize);
	void ValidateDataBlob(size_t blobEnd);
	void ValidateMetadataBlob(size_t codeSize, bool &hasLineTable);
	void ValidateLineBlob(size_t blobEnd, size_t codeSize);
	size_t ValidateQualifiedNameIndex();
	void ValidateSizeAndType(uint32_t &size, SignatureType &type);
	void ValidateSizeAndType();
	void ValidateParamListSignature();

	Value16 ReadValue16();
	Value32 ReadValue32();

	void AssertBytesRemaining(size_t numBytes) const;
	void AssertEntriesRemaining(uint64_t numEntries, size_t entrySize) const;
	void FunctionIsInvalid() const;
	void CodeIsInvalid() const;
	void CboIsInvalid() const;

	size_t GetPosition() const { return size_t(mStream.GetPosition()); }
	void SetPosition(size_t pos) { mStream.SetPosition(Stream::pos_t(pos)); }
	void Skip(size_t numBytes) { mStream.AddOffset(Stream::off_t(numBytes)); }

	CboValidator::Result mResult;
	InputStream& mStream;
	size_t mStreamEnd;
};


CboValidator::Result CboValidator::Validate(const void *byteCode, size_t length)
{
	MemoryInputStream stream(byteCode, Stream::pos_t(length));
	CboValidatorCore validator(stream);
	return validator.Validate();
}


CboValidator::Result CboValidator::Validate(InputStream &stream)
{
	CboValidatorCore validator(stream);
	return validator.Validate();
}


CboValidator::Result CboValidatorCore::Validate()
{
	const uint32_t magicNumber = ReadValue32().mUInt;
	const uint32_t majorVersion = ReadValue16().mUShort;
	const uint32_t minorVersion = ReadValue16().mUShort;
	const uint16_t flags = ReadValue16().mUShort;
	const size_t tableStart = GetPosition();
	const size_t tableSize = ReadValue32().mUInt;
	const size_t value32Count = ReadValue16().mUShort;
	const size_t value64Count = ReadValue16().mUShort;
	const size_t stringCount = ReadValue16().mUShort;
	const size_t qualifiedNameCount = ReadValue16().mUShort;

	BOND_CHECK_FORMAT(magicNumber == CBO_MAGIC_NUMBER, Exception::INVALID_CBO, "CBO file contains invalid magic number: 0x%" BOND_PRIx32 ".", magicNumber);
	BOND_CHECK_FORMAT(IsCboFormatLoadable(majorVersion, minorVersion), Exception::INVALID_CBO, "Unsupported CBO file format version: %" BOND_PRIu32 ".%" BOND_PRIu32 ". Only CBO file format versions in the range %" BOND_PRIu32 ".%" BOND_PRIu32 " through %" BOND_PRIu32 ".XX are supported.", majorVersion, minorVersion, CBO_MIN_SUPPORTED_MAJOR_VERSION, CBO_MIN_SUPPORTED_MINOR_VERSION, CBO_MAX_SUPPORTED_MAJOR_VERSION);

	mResult.mMajorVersion = majorVersion;
	mResult.mMinorVersion = minorVersion;
	mResult.mPointerSize = DecodePointerSize(flags);
	mResult.mValue32Count = value32Count;
	mResult.mValue64Count = value64Count;
	mResult.mStringCount = stringCount;
	mResult.mQualifiedNameCount = qualifiedNameCount;

	const size_t valueSize = (value32Count * sizeof(Value32)) + (value64Count * sizeof(Value64));
	AssertBytesRemaining(tableSize - (GetPosition() - tableStart));
	AssertBytesRemaining(valueSize);

	Skip((value32Count * sizeof(Value32)) + (value64Count * sizeof(Value64)));

	size_t stringByteCount = 0;
	for (size_t i = 0; i < stringCount; ++i)
	{
		AssertBytesRemaining(sizeof(Value16));
		const size_t stringLength = ReadValue16().mUShort;
		stringByteCount += stringLength;

		AssertBytesRemaining(stringLength);
		if (stringLength == BOND_BLOB_ID_LENGTH)
		{
			char str[BOND_BLOB_ID_LENGTH];
			mStream.Read(str, BOND_BLOB_ID_LENGTH);
			const StringView sv(str, BOND_BLOB_ID_LENGTH);
			if (sv == BOND_LIST_BLOB_ID)
			{
				mResult.mListBlobIdIndex = i;
			}
			else if (sv == BOND_FUNCTION_BLOB_ID)
			{
				mResult.mFunctionBlobIdIndex = i;
			}
			else if (sv == BOND_DATA_BLOB_ID)
			{
				mResult.mDataBlobIdIndex = i;
			}
			else if (sv == BOND_LINE_BLOB_ID)
			{
				mResult.mLineBlobIdIndex = i;
			}
		}
		else
		{
			mStream.AddOffset(Stream::pos_t(stringLength));
		}
	}
	mResult.mStringByteCount = stringByteCount;

	size_t qualifiedNameElementCount = 0;
	for (size_t i = 0; i < qualifiedNameCount; ++i)
	{
		AssertBytesRemaining(sizeof(Value16));
		const size_t numElements = ReadValue16().mUShort;
		AssertBytesRemaining(numElements * sizeof(Value16));
		qualifiedNameElementCount += numElements;

		if (numElements == 0)
		{
			mResult.mStaticInitializerNameIndex = i;
		}

		for (size_t j = 0; j < numElements; ++j)
		{
			const size_t elementIndex = ReadValue16().mUShort;
			if (elementIndex >= stringCount)
			{
				CboIsInvalid();
			}
		}
	}
	mResult.mQualifiedNameElementCount = qualifiedNameElementCount;

	const size_t tableEnd = tableStart + tableSize;
	if (GetPosition() != tableEnd)
	{
		CboIsInvalid();
		return mResult;
	}

	mResult.mDataAlignment = size_t(BOND_SLOT_SIZE);
	ValidateBlob();

	if (GetPosition() != mStreamEnd)
	{
		CboIsInvalid();
	}

	return mResult;
}


// Returns the position of the end of the blob, which is never before that of the end of its header.
size_t CboValidatorCore::ValidateBlobHeader(size_t &idIndex)
{
	const size_t headerSize = sizeof(Value32) + sizeof(Value16);
	AssertBytesRemaining(headerSize);
	const size_t blobSize = ReadValue32().mUInt;
	idIndex = ReadValue16().mUShort;

	if (blobSize < headerSize)
	{
		CboIsInvalid();
	}
	AssertBytesRemaining(blobSize - headerSize);
	return GetPosition() + (blobSize - headerSize);
}


void CboValidatorCore::ValidateBlob()
{
	size_t idIndex;
	const size_t blobEnd = ValidateBlobHeader(idIndex);

	if (idIndex == mResult.mListBlobIdIndex)
	{
		ValidateListBlob();
	}
	else if (idIndex == mResult.mFunctionBlobIdIndex)
	{
		ValidateFunctionBlob(blobEnd);
	}
	else if (idIndex == mResult.mDataBlobIdIndex)
	{
		ValidateDataBlob(blobEnd);
	}
	else
	{
		SetPosition(blobEnd);
	}

	if (GetPosition() != blobEnd)
	{
		CboIsInvalid();
	}
}


void CboValidatorCore::ValidateListBlob()
{
	AssertBytesRemaining(sizeof(Value32));
	const size_t numBlobs = ReadValue32().mUInt;
	for (size_t i = 0; i < numBlobs; ++i)
	{
		ValidateBlob();
	}
}


void CboValidatorCore::ValidateFunctionBlob(size_t blobEnd)
{
	const size_t functionNameIndex = ValidateQualifiedNameIndex();
	ValidateSizeAndType();
	ValidateParamListSignature();

	AssertBytesRemaining(6 * sizeof(Value32));
	const uint32_t argSize = ReadValue32().mUInt;
	const uint32_t packedArgSize = ReadValue32().mUInt;
	const uint32_t localSize = ReadValue32().mUInt;
	Skip(sizeof(Value32)); // Ignore the stack size.
	const uint32_t framePointerAlignment = ReadValue32().mUInt;
	const size_t codeSize = ReadValue32().mUInt;

	if ((packedArgSize > argSize) ||
	    ((argSize % BOND_SLOT_SIZE) != 0) ||
	    ((packedArgSize % BOND_SLOT_SIZE) != 0) ||
	    ((localSize % BOND_SLOT_SIZE) != 0) ||
	    !IsPowerOfTwo(framePointerAlignment) ||
	    (framePointerAlignment < uint32_t(BOND_SLOT_SIZE)))
	{
		FunctionIsInvalid();
	}

	if (functionNameIndex == mResult.mStaticInitializerNameIndex)
	{
		++mResult.mStaticInitializerCount;
	}
	else
	{
		++mResult.mFunctionCount;
	}

	// Check the code size on its own before using it, since adding to it could overflow.
	AssertBytesRemaining(codeSize);
	mResult.mCodeByteCount += AlignUp(codeSize, sizeof(Value32));
	const size_t codeStart = GetPosition();
	const size_t codeEnd = codeStart + codeSize;

	// The extended instruction table follows the code. Validate its entries first, since the
	// bytecode refers to them.
	SetPosition(codeEnd);
	AssertBytesRemaining(sizeof(Value16));
	const size_t extCount = ReadValue16().mUShort;
	AssertBytesRemaining(extCount * BOND_EXT_ENTRY_SIZE);
	const size_t extTableStart = GetPosition();
	const size_t extTableEnd = extTableStart + (extCount * BOND_EXT_ENTRY_SIZE);

	if ((codeSize == 0) && (extCount != 0))
	{
		FunctionIsInvalid();
	}

	for (size_t i = 0; i < extCount; ++i)
	{
		const uint32_t extOpCode = ReadValue16().mUShort;
		Skip(sizeof(Value32));
		if (!IsExtOpCode(extOpCode))
		{
			CodeIsInvalid();
		}
	}
	mResult.mExtEntryCount += extCount;

	// Do a validation pass on the bytecode.
	SetPosition(codeStart);
	while (GetPosition() < codeEnd)
	{
		const uint32_t opCodeValue = uint32_t(mStream.Read());
		if (opCodeValue >= uint32_t(NUM_OPCODES))
		{
			CodeIsInvalid();
		}
		const OpCode opCode = static_cast<OpCode>(opCodeValue);
		const OpCodeParam param = GetOpCodeParamType(opCode);

		switch (param)
		{
			case OC_PARAM_NONE:
				break;
			case OC_PARAM_CHAR:
			case OC_PARAM_UCHAR:
				AssertBytesRemaining(1);
				Skip(1);
				break;
			case OC_PARAM_SHORT_CHAR:
				AssertBytesRemaining(sizeof(Value16) + 1);
				Skip(sizeof(Value16) + 1);
				break;
			case OC_PARAM_SHORT_SHORT:
				AssertBytesRemaining(2 * sizeof(Value16));
				Skip(2 * sizeof(Value16));
				break;
			case OC_PARAM_SHORT_SHORT_CHAR:
				AssertBytesRemaining((2 * sizeof(Value16)) + 1);
				Skip((2 * sizeof(Value16)) + 1);
				break;
			case OC_PARAM_SHORT:
			case OC_PARAM_USHORT:
				AssertBytesRemaining(sizeof(Value16));
				ReadValue16();
				break;
			case OC_PARAM_VAL32:
			{
				AssertBytesRemaining(sizeof(Value16));
				const size_t valueIndex = ReadValue16().mUShort;
				if (valueIndex >= mResult.mValue32Count)
				{
					CodeIsInvalid();
				}
			}
			break;
			case OC_PARAM_VAL64:
			{
				AssertBytesRemaining(sizeof(Value16));
				const size_t valueIndex = ReadValue16().mUShort;
				if (valueIndex >= mResult.mValue64Count)
				{
					CodeIsInvalid();
				}
			}
			break;
			case OC_PARAM_OFF16:
			{
				AssertBytesRemaining(sizeof(Value16));
				const int32_t offset = ReadValue16().mShort;
				ValidateBranchTarget(offset, codeStart, codeSize);
			}
			break;
			case OC_PARAM_EXT:
			{
				AssertBytesRemaining(sizeof(Value16));
				const size_t extIndex = ReadValue16().mUShort;
				if (extIndex >= extCount)
				{
					CodeIsInvalid();
				}

				// A branch offset is relative to the end of the ext instruction. An entry can be
				// shared by several ext instructions, so the target is checked at each of them.
				const size_t pos = GetPosition();
				SetPosition(extTableStart + (extIndex * BOND_EXT_ENTRY_SIZE));
				const OpCode extOpCode = static_cast<OpCode>(ReadValue16().mUShort);
				const int32_t operand = ReadValue32().mInt;
				SetPosition(pos);
				if (GetOpCodeParamType(extOpCode) == OC_PARAM_OFF16)
				{
					ValidateBranchTarget(operand, codeStart, codeSize);
				}
			}
			break;
			case OC_PARAM_STRING:
			{
				AssertBytesRemaining(sizeof(Value16));
				const size_t stringIndex = ReadValue16().mUShort;
				if (stringIndex >= mResult.mStringCount)
				{
					CodeIsInvalid();
				}
			}
			break;
			case OC_PARAM_NAME:
			{
				AssertBytesRemaining(sizeof(Value16));
				const size_t nameIndex = ReadValue16().mUShort;
				if (nameIndex >= mResult.mQualifiedNameCount)
				{
					CodeIsInvalid();
				}
			}
			break;
			case OC_PARAM_LOOKUPSWITCH:
			{
				Skip(AlignUpDelta(GetPosition() - codeStart, sizeof(Value32)));
				AssertBytesRemaining(2 * sizeof(Value32));
				const int32_t defaultOffset = ReadValue32().mInt;
				const uint32_t numMatches = ReadValue32().mUInt;
				AssertEntriesRemaining(numMatches, 2 * sizeof(Value32));
				const size_t tableSize = size_t(numMatches) * 2 * sizeof(Value32);
				const int64_t baseAddress = int64_t(GetPosition() + tableSize - codeStart);
				const int64_t defaultAddress = baseAddress + defaultOffset;

				if ((defaultAddress < 0) || (uint64_t(defaultAddress) > codeSize))
				{
					CodeIsInvalid();
				}

				for (uint32_t i = 0; i < numMatches; ++i)
				{
					// Skip the match.
					Skip(sizeof(Value32));
					const int32_t offset = ReadValue32().mInt;
					const int64_t targetAddress = baseAddress + offset;
					if ((targetAddress < 0) || (uint64_t(targetAddress) > codeSize))
					{
						CodeIsInvalid();
					}
				}
			}
			break;
			case OC_PARAM_TABLESWITCH:
			{
				Skip(AlignUpDelta(GetPosition() - codeStart, sizeof(Value32)));
				AssertBytesRemaining(3 * sizeof(Value32));
				const int32_t defaultOffset = ReadValue32().mInt;
				const int32_t minMatch = ReadValue32().mInt;
				const int32_t maxMatch = ReadValue32().mInt;
				if (minMatch > maxMatch)
				{
					CodeIsInvalid();
				}

				// There can be up to 2^32 matches, which doesn't fit in 32 bits.
				const uint64_t numMatches = uint64_t(int64_t(maxMatch) - int64_t(minMatch)) + 1;
				AssertEntriesRemaining(numMatches, sizeof(Value32));
				const size_t tableSize = size_t(numMatches) * sizeof(Value32);
				const int64_t baseAddress = int64_t(GetPosition() + tableSize - codeStart);
				const int64_t defaultAddress = baseAddress + defaultOffset;

				if ((defaultAddress < 0) || (uint64_t(defaultAddress) > codeSize))
				{
					CodeIsInvalid();
				}

				for (uint64_t i = 0; i < numMatches; ++i)
				{
					const int32_t offset = ReadValue32().mInt;
					const int64_t targetAddress = baseAddress + offset;
					if ((targetAddress < 0) || (uint64_t(targetAddress) > codeSize))
					{
						CodeIsInvalid();
					}
				}
			}
			break;
		}
	}

	// The last instruction must not extend into the extended instruction table.
	if (GetPosition() != codeEnd)
	{
		CodeIsInvalid();
	}
	SetPosition(extTableEnd);

	// Validate the optional metadata blob.
	if (GetPosition() < blobEnd)
	{
		bool hasLineTable = false;
		ValidateMetadataBlob(codeSize, hasLineTable);
	}
}


void CboValidatorCore::ValidateBranchTarget(int32_t offset, size_t codeStart, size_t codeSize)
{
	// The offset is relative to the current position, which is the end of the branch instruction.
	const int64_t targetAddress = int64_t(GetPosition() - codeStart) + int64_t(offset);
	if ((targetAddress < 0) || (uint64_t(targetAddress) > uint64_t(codeSize)))
	{
		CodeIsInvalid();
	}
}


void CboValidatorCore::ValidateDataBlob(size_t blobEnd)
{
	++mResult.mDataCount;

	ValidateQualifiedNameIndex();

	uint32_t size;
	SignatureType type;
	ValidateSizeAndType(size, type);
	AssertBytesRemaining(sizeof(Value32));
	const Value32 payload = ReadValue32();
	size_t alignment = size_t(BOND_SLOT_SIZE);

	switch (type)
	{
		case SIG_LONG:
		case SIG_ULONG:
		case SIG_DOUBLE:
		{
			if ((payload.mUInt != BOND_UINT_MAX) && (payload.mUInt >= mResult.mValue64Count))
			{
				CboIsInvalid();
			}
		}
		break;

		case SIG_VOID:
		case SIG_POINTER:
		case SIG_AGGREGATE:
		{
			// The payload is the alignment of the data. The CboLoader aligns the data to it.
			if (!IsPowerOfTwo(payload.mUInt))
			{
				CboIsInvalid();
			}
			alignment = max(alignment, size_t(payload.mUInt));
		}
		break;

		default:
			break;
	}

	mResult.mDataSize = AlignUp(mResult.mDataSize, alignment);
	mResult.mDataSize += size;
	mResult.mDataAlignment = max(mResult.mDataAlignment, alignment);

	// Validate the optional metadata blob.
	if (GetPosition() < blobEnd)
	{
		bool hasLineTable = false;
		ValidateMetadataBlob(0, hasLineTable);
	}
}


// Validates a blob nested in a function or data blob. codeSize is the size of the function's code, or
// 0 for native functions and data, which can't have a line number table.
void CboValidatorCore::ValidateMetadataBlob(size_t codeSize, bool &hasLineTable)
{
	size_t idIndex;
	const size_t blobEnd = ValidateBlobHeader(idIndex);

	if (idIndex == mResult.mListBlobIdIndex)
	{
		AssertBytesRemaining(sizeof(Value32));
		const size_t numBlobs = ReadValue32().mUInt;
		for (size_t i = 0; i < numBlobs; ++i)
		{
			ValidateMetadataBlob(codeSize, hasLineTable);
		}
	}
	else if (idIndex == mResult.mLineBlobIdIndex)
	{
		if (hasLineTable || (codeSize == 0))
		{
			CboIsInvalid();
		}
		hasLineTable = true;
		ValidateLineBlob(blobEnd, codeSize);
	}
	else if ((idIndex == mResult.mFunctionBlobIdIndex) || (idIndex == mResult.mDataBlobIdIndex))
	{
		// The CboLoader doesn't load functions and data from metadata.
		CboIsInvalid();
	}
	else
	{
		SetPosition(blobEnd);
	}

	if (GetPosition() != blobEnd)
	{
		CboIsInvalid();
	}
}


void CboValidatorCore::ValidateLineBlob(size_t blobEnd, size_t codeSize)
{
	AssertBytesRemaining(sizeof(Value32));
	const size_t lineCount = ReadValue32().mUInt;

	// Divide the size of the table, since the size computed from a malformed count could overflow.
	const size_t position = GetPosition();
	const size_t tableSize = (position <= blobEnd) ? (blobEnd - position) : 0;
	if ((position > blobEnd) ||
	    ((tableSize % BOND_LINE_ENTRY_SIZE) != 0) ||
	    ((tableSize / BOND_LINE_ENTRY_SIZE) != lineCount))
	{
		CboIsInvalid();
	}

	size_t minCodeOffset = 0;
	for (size_t i = 0; i < lineCount; ++i)
	{
		const size_t codeOffset = ReadValue32().mUInt;
		const uint32_t line = ReadValue32().mUInt;
		Skip(sizeof(Value16)); // Reserved for the column.
		const size_t fileNameIndex = ReadValue16().mUShort;

		if ((codeOffset < minCodeOffset) ||
		    (codeOffset >= codeSize) ||
		    (line == 0) ||
		    (fileNameIndex >= mResult.mStringCount))
		{
			CboIsInvalid();
		}
		minCodeOffset = codeOffset + 1;
	}

	++mResult.mLineTableCount;
	mResult.mLineEntryCount += lineCount;
	if (mResult.mLineTableCount > BOND_MAX_LINE_TABLE_COUNT)
	{
		CboIsInvalid();
	}
}


size_t CboValidatorCore::ValidateQualifiedNameIndex()
{
	AssertBytesRemaining(sizeof(Value16));
	const size_t nameIndex = ReadValue16().mUShort;
	if (nameIndex >= mResult.mQualifiedNameCount)
	{
		CboIsInvalid();
	}
	return nameIndex;
}


void CboValidatorCore::ValidateSizeAndType(uint32_t &size, SignatureType &type)
{
	AssertBytesRemaining(sizeof(Value32));
	const uint32_t sizeAndType = ReadValue32().mUInt;
	DecodeSizeAndType(sizeAndType, size, type);

	// The VM and the CboLoader access values according to their type, so the size must agree.
	bool isValid;
	switch (type)
	{
		case SIG_VOID: isValid = size == BOND_VOID_SIZE; break;
		case SIG_BOOL: isValid = size == BOND_BOOL_SIZE; break;
		case SIG_CHAR: isValid = size == BOND_CHAR_SIZE; break;
		case SIG_UCHAR: isValid = size == BOND_UCHAR_SIZE; break;
		case SIG_SHORT: isValid = size == BOND_SHORT_SIZE; break;
		case SIG_USHORT: isValid = size == BOND_USHORT_SIZE; break;
		case SIG_INT: isValid = size == BOND_INT_SIZE; break;
		case SIG_UINT: isValid = size == BOND_UINT_SIZE; break;
		case SIG_LONG: isValid = size == BOND_LONG_SIZE; break;
		case SIG_ULONG: isValid = size == BOND_ULONG_SIZE; break;
		case SIG_FLOAT: isValid = size == BOND_FLOAT_SIZE; break;
		case SIG_DOUBLE: isValid = size == BOND_DOUBLE_SIZE; break;
		case SIG_POINTER: isValid = size == GetPointerSizeInBytes(mResult.mPointerSize); break;
		case SIG_AGGREGATE: isValid = true; break;
		default: isValid = false; break;
	}

	if (!isValid)
	{
		CboIsInvalid();
	}
}


void CboValidatorCore::ValidateSizeAndType()
{
	uint32_t size;
	SignatureType type;
	ValidateSizeAndType(size, type);
}


void CboValidatorCore::ValidateParamListSignature()
{
	AssertBytesRemaining(sizeof(Value16));
	const size_t numParams = ReadValue16().mUShort;
	AssertBytesRemaining(numParams * 2 * sizeof(Value32));
	++mResult.mParamListSignatureCount;
	mResult.mParamSignatureCount += numParams;

	int32_t prevOffset = 0;
	for (size_t i = 0; i < numParams; ++i)
	{
		const int32_t offset = ReadValue32().mInt;
		if (offset >= prevOffset)
		{
			FunctionIsInvalid();
		}
		prevOffset = offset;

		ValidateSizeAndType();
	}
}


Value16 CboValidatorCore::ReadValue16()
{
	Value16 value;
	mStream.Read(value.mBytes, sizeof(Value16));
	return value;
}


Value32 CboValidatorCore::ReadValue32()
{
	Value32 value;
	mStream.Read(value.mBytes, sizeof(Value32));
	return value;
}


void CboValidatorCore::AssertBytesRemaining(size_t numBytes) const
{
	// Subtract rather than add, since the sum could overflow if numBytes comes from a malformed file.
	const size_t position = GetPosition();
	if ((position > mStreamEnd) || (numBytes > (mStreamEnd - position)))
	{
		CboIsInvalid();
	}
}


// Compares the number of entries rather than their size in bytes, which could overflow if the number
// comes from a malformed file.
void CboValidatorCore::AssertEntriesRemaining(uint64_t numEntries, size_t entrySize) const
{
	const size_t position = GetPosition();
	const size_t bytesRemaining = (position < mStreamEnd) ? (mStreamEnd - position) : 0;
	if (numEntries > (bytesRemaining / entrySize))
	{
		CboIsInvalid();
	}
}


void CboValidatorCore::FunctionIsInvalid() const
{
	BOND_ERROR_MESSAGE(Exception::INVALID_CBO, "CBO file contains an invalid function blob");
}


void CboValidatorCore::CodeIsInvalid() const
{
	BOND_ERROR_MESSAGE(Exception::INVALID_CBO, "CBO file contains invalid bytecode");
}


void CboValidatorCore::CboIsInvalid() const
{
	BOND_ERROR_MESSAGE(Exception::INVALID_CBO, "CBO file is incomplete or malformed.");
}

}
