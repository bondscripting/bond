#include "bond/io/memoryinputstream.h"
#include "bond/io/outputstream.h"
#include "bond/stl/stringview.h"
#include "bond/stl/vector.h"
#include "bond/systems/math.h"
#include "bond/tools/cboutil.h"
#include "bond/tools/cbovalidator.h"
#include "bond/tools/disassembler.h"
#include "bond/types/opcodes.h"
#include "bond/types/qualifiedname.h"
#include "bond/types/value.h"
#include "bond/version.h"
#include "private/utf8.h"

namespace Bond
{

class DisassemblerCore
{
public:
	DisassemblerCore(
			const CboValidator::Result &validationResult,
			Allocator &allocator,
			InputStream &cboStream,
			OutputStream &outputStream):
		mValue32Table(validationResult.mValue32Count, Value32(), Value32Table::allocator_type(&allocator)),
		mValue64Table(validationResult.mValue64Count, Value64(), Value64Table::allocator_type(&allocator)),
		mStringTable(validationResult.mStringCount, StringView(), StringTable::allocator_type(&allocator)),
		mStringBytes(validationResult.mStringByteCount + validationResult.mStringCount, char(), StringBytes::allocator_type(&allocator)),
		mQualifiedNameTable(validationResult.mQualifiedNameCount, QualifiedName(), QualifiedNameTable::allocator_type(&allocator)),
		mQualifiedNameElementTable(validationResult.mQualifiedNameElementCount + validationResult.mQualifiedNameCount, nullptr, QualifiedNameElementTable::allocator_type(&allocator)),
		mValidationResult(validationResult),
		mCboStream(cboStream),
		mOutStream(outputStream)
	{}

	DisassemblerCore(const DisassemblerCore &other) = delete;
	DisassemblerCore &operator=(const DisassemblerCore &other) = delete;

	void Disassemble();

private:
	typedef Vector<Value32> Value32Table;
	typedef Vector<Value64> Value64Table;
	typedef Vector<StringView> StringTable;
	typedef Vector<char> StringBytes;
	typedef Vector<QualifiedName> QualifiedNameTable;
	typedef Vector<const char *> QualifiedNameElementTable;

	void DisassembleBlob();
	void DisassembleListBlob();
	void DisassembleFunctionBlob(size_t blobEnd);
	void DisassembleDataBlob(size_t blobEnd);
	size_t FindLineTable();
	void DisassembleParamListSignature();
	SignatureType DisassembleSizeAndType();
	void WriteAbbreviatedString(const StringView &str);
	void WriteEscapedString(const char *str, size_t length);

	Value16 ReadValue16();
	Value32 ReadValue32();
	Value64 ReadValue64();

	size_t GetPosition() const { return size_t(mCboStream.GetPosition()); }
	void SetPosition(size_t pos) { mCboStream.SetPosition(Stream::pos_t(pos)); }
	void Skip(size_t numBytes) { mCboStream.AddOffset(Stream::off_t(numBytes)); }

	Value32Table mValue32Table;
	Value64Table mValue64Table;
	StringTable mStringTable;
	StringBytes mStringBytes;
	QualifiedNameTable mQualifiedNameTable;
	QualifiedNameElementTable mQualifiedNameElementTable;
	CboValidator::Result mValidationResult;
	InputStream &mCboStream;
	OutputStream &mOutStream;
};


void Disassembler::Disassemble(const void *byteCode, size_t length, OutputStream &outputStream)
{
	MemoryInputStream cboStream(byteCode, Stream::pos_t(length));
	Disassemble(cboStream, outputStream);
}


void Disassembler::Disassemble(InputStream &cboStream, OutputStream &outputStream)
{
	const auto pos = cboStream.GetPosition();
	CboValidator validator;
	CboValidator::Result result = validator.Validate(cboStream);
	cboStream.SetPosition(pos);
	DisassemblerCore disassembler(result, mAllocator, cboStream, outputStream);
	disassembler.Disassemble();
}


void DisassemblerCore::Disassemble()
{
	// Skip some header information that is already included in the validation result.
	Skip((2 * sizeof(Value32)) + (7 * sizeof(Value16)));

	mOutStream.Print("Version %" BOND_PRIu32 ".%" BOND_PRIu32 "\n", mValidationResult.mMajorVersion, mValidationResult.mMinorVersion);
	mOutStream.Print("Pointer size: %d bits\n", (mValidationResult.mPointerSize == POINTER_64BIT) ? 64 : 32);

	for (size_t i = 0; i < mValidationResult.mValue32Count; ++i)
	{
		mValue32Table[i] = ReadValue32();
	}

	for (size_t i = 0; i < mValidationResult.mValue64Count; ++i)
	{
		mValue64Table[i] = ReadValue64();
	}

	char *stringBytes = mStringBytes.data();
	for (size_t i = 0; i < mValidationResult.mStringCount; ++i)
	{
		const size_t length = ReadValue16().mUShort;
		mStringTable[i] = StringView(stringBytes, length);
		mCboStream.Read(stringBytes, length);
		stringBytes += length;
		*stringBytes++ = '\0';
	}

	QualifiedName *name = mQualifiedNameTable.data();
	const char **element = mQualifiedNameElementTable.data();
	for (size_t i = 0; i < mValidationResult.mQualifiedNameCount; ++i)
	{
		*name++ = QualifiedName(element);
		const size_t numElements = ReadValue16().mUShort;
		for (size_t j = 0; j < numElements; ++j)
		{
			const size_t elementIndex = ReadValue16().mUShort;
			*element++ = mStringTable[elementIndex].data();
		}
		*element++ = nullptr;
	}

	DisassembleBlob();
}


void DisassemblerCore::DisassembleBlob()
{
	const size_t blobStart = GetPosition();
	const size_t blobSize = ReadValue32().mUInt;
	const size_t blobEnd = blobStart + blobSize;
	const size_t idIndex = ReadValue16().mUShort;

	if (idIndex == mValidationResult.mListBlobIdIndex)
	{
		DisassembleListBlob();
	}
	else if (idIndex == mValidationResult.mFunctionBlobIdIndex)
	{
		DisassembleFunctionBlob(blobEnd);
	}
	else if (idIndex == mValidationResult.mDataBlobIdIndex)
	{
		DisassembleDataBlob(blobEnd);
	}
	else
	{
		SetPosition(blobEnd);
	}
}


void DisassemblerCore::DisassembleListBlob()
{
	const size_t numBlobs = ReadValue32().mUInt;
	for (size_t i = 0; i < numBlobs; ++i)
	{
		DisassembleBlob();
	}
}


void DisassemblerCore::DisassembleFunctionBlob(size_t blobEnd)
{
	const size_t functionNameIndex = ReadValue16().mUShort;

	mOutStream.Print("Function: ");
	DisassembleSizeAndType();
	mOutStream.Print(" ");
	mQualifiedNameTable[functionNameIndex].PrintTo(mOutStream);
	mOutStream.Print("(");
	DisassembleParamListSignature();
	mOutStream.Print(")\n");

	const uint32_t argSize = ReadValue32().mUInt;
	const uint32_t packedArgSize = ReadValue32().mUInt;
	const uint32_t localSize = ReadValue32().mUInt;
	const uint32_t stackSize = ReadValue32().mUInt;
	const uint32_t framePointerAlignment = ReadValue32().mUInt;
	const uint32_t codeSize = ReadValue32().mUInt;
	const size_t codeStart = GetPosition();
	const size_t codeEnd = codeStart + codeSize;

	// The extended instruction table follows the code. Its entries are read where an ext
	// instruction refers to them.
	SetPosition(codeEnd);
	const size_t extCount = ReadValue16().mUShort;
	const size_t extTableStart = GetPosition();
	const size_t extTableEnd = extTableStart + (extCount * BOND_EXT_ENTRY_SIZE);

	// So does the optional metadata blob, which may hold a line number table.
	SetPosition(extTableEnd);
	size_t linePos = (extTableEnd < blobEnd) ? FindLineTable() : 0;
	size_t numLines = 0;
	if (linePos != 0)
	{
		SetPosition(linePos);
		numLines = ReadValue32().mUInt;
		linePos = GetPosition();
	}
	SetPosition(codeStart);
	mOutStream.Print(
		"\targ size: %" BOND_PRIu32 "\n"
		"\tpacked arg size: %" BOND_PRIu32 "\n"
		"\tlocal size: %" BOND_PRIu32 "\n"
		"\tstack size: %" BOND_PRIu32 "\n"
		"\tframe pointer alignment: %" BOND_PRIu32 "\n"
		"\tcode size: %" BOND_PRIu32 "\n",
		argSize, packedArgSize, localSize, stackSize, framePointerAlignment, codeSize);

	while (GetPosition() < codeEnd)
	{
		const uint32_t opCodeAddress = uint32_t(GetPosition() - codeStart);

		// Print the source line of the instruction if an entry in the line number table starts at it.
		for (; numLines > 0; --numLines)
		{
			SetPosition(linePos);
			if (ReadValue32().mUInt > opCodeAddress)
			{
				break;
			}
			const uint32_t line = ReadValue32().mUInt;
			Skip(sizeof(Value16)); // Reserved for the column.
			const size_t fileNameIndex = ReadValue16().mUShort;
			mOutStream.Print("        ; %s(%" BOND_PRIu32 ")\n", mStringTable[fileNameIndex].data(), line);
			linePos += BOND_LINE_ENTRY_SIZE;
		}
		SetPosition(codeStart + opCodeAddress);

		const OpCode opCode = static_cast<OpCode>(mCboStream.Read());
		const OpCodeParam param = GetOpCodeParamType(opCode);

		// Mnemonics are padded to 12 columns. A longer one, such as store32_indx, is followed by a single
		// space instead.
		mOutStream.Print("%6" BOND_PRIu32 ": %-11s ", opCodeAddress, GetOpCodeMnemonic(opCode));

		switch (param)
		{
			case OC_PARAM_NONE:
				break;
			case OC_PARAM_CHAR:
				mOutStream.Print("%" BOND_PRId32, int32_t(int8_t(mCboStream.Read())));
				break;
			case OC_PARAM_UCHAR:
				mOutStream.Print("%" BOND_PRIu32, uint32_t(mCboStream.Read()));
				break;
			case OC_PARAM_SHORT_CHAR:
			{
				const int32_t offset = int32_t(ReadValue16().mShort);
				const int32_t value = int32_t(int8_t(mCboStream.Read()));
				mOutStream.Print("%" BOND_PRId32 ", %" BOND_PRId32, offset, value);
			}
				break;
			case OC_PARAM_SHORT_SHORT:
			{
				const int32_t offset = int32_t(ReadValue16().mShort);
				const int32_t field = int32_t(ReadValue16().mShort);
				mOutStream.Print("%" BOND_PRId32 ", %" BOND_PRId32, offset, field);
			}
				break;
			case OC_PARAM_SHORT_SHORT_CHAR:
			{
				const int32_t offset = int32_t(ReadValue16().mShort);
				const int32_t field = int32_t(ReadValue16().mShort);
				const int32_t value = int32_t(int8_t(mCboStream.Read()));
				mOutStream.Print("%" BOND_PRId32 ", %" BOND_PRId32 ", %" BOND_PRId32, offset, field, value);
			}
				break;
			case OC_PARAM_SHORT:
				mOutStream.Print("%" BOND_PRId32, int32_t(ReadValue16().mShort));
				break;
			case OC_PARAM_USHORT:
				mOutStream.Print("%" BOND_PRIu32, uint32_t(ReadValue16().mUShort));
				break;
			case OC_PARAM_VAL32:
			{
				const size_t valueIndex = ReadValue16().mUShort;
				const uint32_t value = mValue32Table[valueIndex].mUInt;
				mOutStream.Print("0x%" BOND_PRIx32, value);
			}
			break;
			case OC_PARAM_VAL64:
			{
				const size_t valueIndex = ReadValue16().mUShort;
				const uint64_t value = mValue64Table[valueIndex].mULong;
				mOutStream.Print("0x%" BOND_PRIx64, value);
			}
			break;
			case OC_PARAM_OFF16:
			{
				const int32_t offset = ReadValue16().mShort;
				const uint32_t baseAddress = uint32_t(GetPosition() - codeStart);
				mOutStream.Print("%" BOND_PRId32 " (%" BOND_PRIu32 ")", offset, baseAddress + offset);
			}
			break;
			case OC_PARAM_EXT:
			{
				// Print the embedded instruction and its full operand. A branch offset is relative
				// to the end of the ext instruction.
				const size_t extIndex = ReadValue16().mUShort;
				const size_t pos = GetPosition();
				SetPosition(extTableStart + (extIndex * BOND_EXT_ENTRY_SIZE));
				const OpCode extOpCode = static_cast<OpCode>(ReadValue16().mUShort);
				const int32_t operand = ReadValue32().mInt;
				SetPosition(pos);
				mOutStream.Print("%s %" BOND_PRId32, GetOpCodeMnemonic(extOpCode), operand);
				if (GetOpCodeParamType(extOpCode) == OC_PARAM_OFF16)
				{
					const uint32_t baseAddress = uint32_t(pos - codeStart);
					mOutStream.Print(" (%" BOND_PRIu32 ")", baseAddress + uint32_t(operand));
				}
			}
			break;
			case OC_PARAM_STRING:
			{
				const size_t stringIndex = ReadValue16().mUShort;
				WriteAbbreviatedString(mStringTable[stringIndex]);
			}
			break;
			case OC_PARAM_NAME:
			{
				const size_t nameIndex = ReadValue16().mUShort;
				mQualifiedNameTable[nameIndex].PrintTo(mOutStream);
			}
			break;
			case OC_PARAM_LOOKUPSWITCH:
			{
				Skip(AlignUpDelta(GetPosition() - codeStart, sizeof(Value32)));
				const int32_t defaultOffset = ReadValue32().mInt;
				const uint32_t numMatches = ReadValue32().mUInt;
				const size_t tableSize = numMatches * 2 * sizeof(Value32);
				const int32_t baseAddress = int32_t(GetPosition() + tableSize - codeStart);
				mOutStream.Print("\n%16s: %" BOND_PRId32 " (%" BOND_PRIu32 ")", "default", defaultOffset, baseAddress + defaultOffset);

				for (uint32_t i = 0; i < numMatches; ++i)
				{
					const int32_t match = ReadValue32().mInt;
					const int32_t offset = ReadValue32().mInt;
					mOutStream.Print("\n%16" BOND_PRId32 ": %" BOND_PRId32 " (%" BOND_PRIu32 ")", match, offset, baseAddress + offset);
				}
			}
			break;
			case OC_PARAM_TABLESWITCH:
			{
				Skip(AlignUpDelta(GetPosition() - codeStart, sizeof(Value32)));
				const int32_t defaultOffset = ReadValue32().mInt;
				const int32_t minMatch = ReadValue32().mInt;
				const int32_t maxMatch = ReadValue32().mInt;
				const uint32_t numMatches = maxMatch - minMatch + 1;
				const size_t tableSize = numMatches * sizeof(Value32);
				const int32_t baseAddress = int32_t(GetPosition() + tableSize - codeStart);
				mOutStream.Print("\n%16s: %" BOND_PRId32 " (%" BOND_PRIu32 ")", "default", defaultOffset, baseAddress + defaultOffset);

				for (uint32_t i = 0; i < numMatches; ++i)
				{
					const int32_t match = minMatch + i;
					const int32_t offset = ReadValue32().mInt;
					mOutStream.Print("\n%16" BOND_PRId32 ": %" BOND_PRId32 " (%" BOND_PRIu32 ")", match, offset, baseAddress + offset);
				}
			}
			break;
		}
		mOutStream.Print("\n");
	}

	// The extended instruction table and the metadata have already been printed along with the code.
	SetPosition(blobEnd);
}


// Searches the metadata blob at the current position for a line number table. Returns the position of
// its contents, or 0 if there is none. The position in the stream is left after the last blob searched.
size_t DisassemblerCore::FindLineTable()
{
	const size_t blobStart = GetPosition();
	const size_t blobSize = ReadValue32().mUInt;
	const size_t blobEnd = blobStart + blobSize;
	const size_t idIndex = ReadValue16().mUShort;

	size_t linePos = 0;
	if (idIndex == mValidationResult.mLineBlobIdIndex)
	{
		linePos = GetPosition();
	}
	else if (idIndex == mValidationResult.mListBlobIdIndex)
	{
		const size_t numBlobs = ReadValue32().mUInt;
		for (size_t i = 0; (i < numBlobs) && (linePos == 0); ++i)
		{
			linePos = FindLineTable();
		}
	}
	SetPosition(blobEnd);
	return linePos;
}


void DisassemblerCore::DisassembleDataBlob(size_t blobEnd)
{
	const size_t nameIndex = ReadValue16().mUShort;

	mOutStream.Print("Data: ");
	const SignatureType type = DisassembleSizeAndType();
	mOutStream.Print(" ");
	mQualifiedNameTable[nameIndex].PrintTo(mOutStream);

	const Value32 payload = ReadValue32();

	switch (type)
	{
		case SIG_BOOL:
		{
			mOutStream.Print(" = %s\n", (payload.mInt == 0) ? "false" : "true");
		}
		break;

		case SIG_CHAR:
		case SIG_UCHAR:
		{
			mOutStream.Print(" = %c\n", payload.mInt);
		}
		break;

		case SIG_SHORT:
		case SIG_INT:
		{
			mOutStream.Print(" = %" BOND_PRId32 "\n", payload.mInt);
		}
		break;

		case SIG_USHORT:
		case SIG_UINT:
		{
			mOutStream.Print(" = %" BOND_PRIu32 "\n", payload.mUInt);
		}
		break;

		case SIG_LONG:
		{
			const int64_t value = (payload.mUInt < mValue64Table.size()) ? mValue64Table[payload.mUInt].mLong : 0;
			mOutStream.Print(" = %" BOND_PRId64 "\n", value);
		}
		break;

		case SIG_ULONG:
		{
			const uint64_t value = (payload.mUInt < mValue64Table.size()) ? mValue64Table[payload.mUInt].mULong : 0;
			mOutStream.Print(" = %" BOND_PRIu64 "\n", value);
		}
		break;

		case SIG_FLOAT:
		{
			mOutStream.Print(" = %f\n", payload.mFloat);
		}
		break;

		case SIG_DOUBLE:
		{
			const double value = (payload.mUInt < mValue64Table.size()) ? mValue64Table[payload.mUInt].mDouble : 0.0;
			mOutStream.Print(" = %f\n", value);
		}
		break;

		case SIG_VOID:
		case SIG_POINTER:
		case SIG_AGGREGATE:
		{
			mOutStream.Print("\n\talignment: %" BOND_PRIu32 "\n", payload.mUInt);
		}
		break;
	}

	// Skip the optional metadata blob.
	SetPosition(blobEnd);
}


void DisassemblerCore::DisassembleParamListSignature()
{
	const size_t numElements = ReadValue16().mUShort;
	for (size_t i = 0; i < numElements; ++i)
	{
		// Skip the frame pointer offset.
		Skip(sizeof(Value32));
		if (i > 0)
		{
			mOutStream.Print(", ");
		}
		DisassembleSizeAndType();
	}
}


SignatureType DisassemblerCore::DisassembleSizeAndType()
{
	const uint32_t sizeAndType = ReadValue32().mUInt;
	uint32_t size;
	SignatureType type;
	DecodeSizeAndType(sizeAndType, size, type);
	const char *str = GetBondTypeMnemonic(type);
	mOutStream.Print(str, size);
	return type;
}


void DisassemblerCore::WriteAbbreviatedString(const StringView &str)
{
	const size_t MAX_UNABBREVIATED_LENGTH = 27;
	const size_t ABBREVIATED_PART_LENGTH = 12;
	const size_t length = str.length();
	const char *s = str.data();

	mOutStream.Print("%c", '"');
	if (length <= MAX_UNABBREVIATED_LENGTH)
	{
		WriteEscapedString(s, length);
	}
	else
	{
		// Don't split a UTF-8 sequence. Back the end of the prefix off to the start of a sequence and
		// advance the start of the suffix past any continuation bytes. Sequences are at most 4 bytes
		// long, so at most 3 bytes need to be skipped.
		size_t prefixEnd = ABBREVIATED_PART_LENGTH;
		for (size_t i = 0; (i < 3) && Private::IsUtf8ContinuationByte(s[prefixEnd]); ++i)
		{
			--prefixEnd;
		}

		size_t suffixStart = length - ABBREVIATED_PART_LENGTH;
		for (size_t i = 0; (i < 3) && Private::IsUtf8ContinuationByte(s[suffixStart]); ++i)
		{
			++suffixStart;
		}

		WriteEscapedString(s, prefixEnd);
		mOutStream.Print("%s", "...");
		WriteEscapedString(s + suffixStart, length - suffixStart);
	}
	mOutStream.Print("%c", '"');
}


void DisassemblerCore::WriteEscapedString(const char *str, size_t length)
{
	size_t i = 0;
	while (i < length)
	{
		const char c = str[i];
		const uint8_t b = uint8_t(c);

		if (b >= 0x80)
		{
			const Private::Utf8Decoded decoded = Private::DecodeUtf8(str + i, length - i);
			if (decoded.valid)
			{
				for (size_t j = 0; j < decoded.length; ++j)
				{
					mOutStream.Print("%c", str[i + j]);
				}
			}
			else
			{
				for (size_t j = 0; j < decoded.length; ++j)
				{
					mOutStream.Print("\\x%02" BOND_PRIX32, uint32_t(uint8_t(str[i + j])));
				}
			}
			i += decoded.length;
			continue;
		}

		switch (c)
		{
			case '\n': mOutStream.Print("%s", "\\n"); break;
			case '\r': mOutStream.Print("%s", "\\r"); break;
			case '\t': mOutStream.Print("%s", "\\t"); break;
			case '\"': mOutStream.Print("%s", "\\\""); break;
			case '\\': mOutStream.Print("%s", "\\\\"); break;
			default:
				if ((b < 0x20) || (b == 0x7F))
				{
					mOutStream.Print("\\x%02" BOND_PRIX32, uint32_t(b));
				}
				else
				{
					mOutStream.Print("%c", c);
				}
				break;
		}
		++i;
	}
}


Value16 DisassemblerCore::ReadValue16()
{
	Value16 value;
	mCboStream.Read(value.mBytes, sizeof(Value16));
	return value;
}


Value32 DisassemblerCore::ReadValue32()
{
	Value32 value;
	mCboStream.Read(value.mBytes, sizeof(Value32));
	return value;
}


Value64 DisassemblerCore::ReadValue64()
{
	Value64 value;
	mCboStream.Read(value.mBytes, sizeof(Value64));
	return value;
}

}
