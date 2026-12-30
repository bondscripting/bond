#include "bond/io/memoryoutputstream.h"
#include "bond/stl/algorithm.h"
#include "bond/systems/assert.h"
#include "bond/systems/error.h"
#include "bond/systems/exception.h"
#include "bond/vm/codesegment.h"
#include "bond/vm/vm.h"
#include "private/debuginfo.h"

namespace Bond
{

SourceLocation Function::FindSourceLocation(size_t pc) const
{
	const DebugInfo *debugInfo = (mConstantTables != nullptr) ? mConstantTables->mDebugInfo : nullptr;
	if ((debugInfo == nullptr) || (pc >= mCodeSize))
	{
		return SourceLocation();
	}

	// The line table is empty if the function has no debug information.
	BOND_ASSERT(mDebugInfoIndex < debugInfo->mFunctionCount);
	const FunctionDebugInfo &functionDebugInfo = debugInfo->mFunctionTable[mDebugInfoIndex];

	// The instruction belongs to the last entry that doesn't start after it.
	auto comparator = [](const LineEntry &a, size_t b) { return a.mCodeOffset <= b; };
	const LineEntry *firstLine = functionDebugInfo.mLineTable;
	const LineEntry *lastLine = firstLine + functionDebugInfo.mLineCount;
	const LineEntry *line = lower_bound(firstLine, lastLine, pc, comparator);
	return (line == firstLine) ? SourceLocation() : SourceLocation(line[-1].mFileName, line[-1].mLine);
}


const Function *CodeSegment::FindFunction(const QualifiedName &qualifiedName) const
{
	auto comparator = [](const Function &a, const QualifiedName &b) { return a.mName < b; };
	const Function *first = mFunctionTable;
	const Function *last = first + mFunctionCount;
	const Function *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? &mFunctionTable[target - first] : nullptr;
}


const Function *CodeSegment::FindFunction(const char *qualifiedName) const
{
	auto comparator = [](const Function &a, const char *b) { return a.mName < b; };
	const Function *first = mFunctionTable;
	const Function *last = first + mFunctionCount;
	const Function *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? &mFunctionTable[target - first] : nullptr;
}


int32_t CodeSegment::GetFunctionIndex(const QualifiedName &qualifiedName) const
{
	auto comparator = [](const Function &a, const QualifiedName &b) { return a.mName < b; };
	const Function *first = mFunctionTable;
	const Function *last = first + mFunctionCount;
	const Function *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? int32_t(target - first) : int32_t(-1);
}


int32_t CodeSegment::GetFunctionIndex(const char *qualifiedName) const
{
	auto comparator = [](const Function &a, const char *b) { return a.mName < b; };
	const Function *first = mFunctionTable;
	const Function *last = first + mFunctionCount;
	const Function *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? int32_t(target - first) : int32_t(-1);
}


const DataEntry *CodeSegment::FindDataEntry(const QualifiedName &qualifiedName) const
{
	auto comparator = [](const DataEntry &a, const QualifiedName &b) { return a.mName < b; };
	const DataEntry *first = mDataTable;
	const DataEntry *last = first + mDataCount;
	const DataEntry *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? &mDataTable[target - first] : nullptr;
}


const DataEntry *CodeSegment::FindDataEntry(const char *qualifiedName) const
{
	auto comparator = [](const DataEntry &a, const char *b) { return a.mName < b; };
	const DataEntry *first = mDataTable;
	const DataEntry *last = first + mDataCount;
	const DataEntry *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? &mDataTable[target - first] : nullptr;
}


int32_t CodeSegment::GetDataEntryIndex(const QualifiedName &qualifiedName) const
{
	auto comparator = [](const DataEntry &a, const QualifiedName &b) { return a.mName < b; };
	const DataEntry *first = mDataTable;
	const DataEntry *last = first + mDataCount;
	const DataEntry *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? int32_t(target - first) : int32_t(-1);
}


int32_t CodeSegment::GetDataEntryIndex(const char *qualifiedName) const
{
	auto comparator = [](const DataEntry &a, const char *b) { return a.mName < b; };
	const DataEntry *first = mDataTable;
	const DataEntry *last = first + mDataCount;
	const DataEntry *target = lower_bound(first, last, qualifiedName, comparator);
	return ((target < last) && (target->mName == qualifiedName)) ? int32_t(target - first) : int32_t(-1);
}


void CodeSegment::CallStaticInitializers(VM &vm) const
{
	for (size_t i = 0; i < mStaticInitializerCount; ++i)
	{
		vm.CallVoidFunction(mStaticInitializerTable[i]);
	}
}


const DataEntry &CodeSegment::GetExistingDataEntry(const QualifiedName &qualifiedName) const
{
	const DataEntry *dataEntry = FindDataEntry(qualifiedName);
	if (dataEntry == nullptr)
	{
		char buffer[Exception::MESSAGE_BUFFER_LENGTH];
		MemoryOutputStream stream(buffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));
		qualifiedName.PrintTo(stream);
		BOND_ERROR_FORMAT(Exception::UNRESOLVED_SYMBOL, "Failed to look up data '%s'.", buffer);
	}
	return *dataEntry;
}


const DataEntry &CodeSegment::GetExistingDataEntry(const char *qualifiedName) const
{
	const DataEntry *dataEntry = FindDataEntry(qualifiedName);
	BOND_CHECK_FORMAT(dataEntry != nullptr, Exception::UNRESOLVED_SYMBOL, "Failed to look up data '%s'.", qualifiedName);
	return *dataEntry;
}


void CodeSegment::ThrowDataTypeMismatch(const DataEntry &dataEntry)
{
	char nameBuffer[Exception::MESSAGE_BUFFER_LENGTH];
	MemoryOutputStream stream(nameBuffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));
	dataEntry.mName.PrintTo(stream);
	char typeBuffer[64];
	BOND_ERROR_FORMAT(
		Exception::API_MISUSE,
		"Attempt to access data '%s' using wrong type. Expected '%s'.",
		nameBuffer,
		ExpandApiTypeMnemonic(typeBuffer, sizeof(typeBuffer), SignatureType(dataEntry.mType), dataEntry.mSize));
}


namespace Private
{

char *FormatFunctionSignature(char *buffer, size_t length, const Function &function)
{
	MemoryOutputStream stream(buffer, Stream::pos_t(length));
	const ReturnSignature &ret = function.mReturnSignature;
	stream.Print(GetApiTypeMnemonic(SignatureType(ret.mType)), ret.mSize);
	stream.Print(" (");
	for (uint32_t i = 0; i < function.mParamListSignature.mParamCount; ++i)
	{
		const ParamSignature &param = function.mParamListSignature.mParamSignatures[i];
		if (i > 0)
		{
			stream.Print(", ");
		}
		stream.Print(GetApiTypeMnemonic(SignatureType(param.mType)), param.mSize);
	}
	stream.Print(")");
	return buffer;
}

}

}
