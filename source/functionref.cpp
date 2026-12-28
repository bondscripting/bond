#include "bond/io/memoryoutputstream.h"
#include "bond/systems/error.h"
#include "bond/vm/functionref.h"

namespace Bond
{

namespace Private
{

FunctionRefBase::FunctionRefBase(const CodeSegment &codeSegment, const char *functionName):
	mFunction(codeSegment.FindFunction(functionName))
{
	BOND_CHECK_FORMAT(mFunction != nullptr, Exception::UNRESOLVED_SYMBOL, "Failed to look up function '%s'.", functionName);
}


FunctionRefBase::FunctionRefBase(const CodeSegment &codeSegment, const QualifiedName &functionName):
	mFunction(codeSegment.FindFunction(functionName))
{
	if (mFunction == nullptr)
	{
		char buffer[Exception::MESSAGE_BUFFER_LENGTH];
		MemoryOutputStream stream(buffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));
		functionName.PrintTo(stream);
		BOND_ERROR_FORMAT(Exception::UNRESOLVED_SYMBOL, "Failed to look up function '%s'.", buffer);
	}
}


void FunctionRefBase::ThrowSignatureMismatch() const
{
	char nameBuffer[Exception::MESSAGE_BUFFER_LENGTH];
	MemoryOutputStream nameStream(nameBuffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));
	mFunction->mName.PrintTo(nameStream);
	char signatureBuffer[Exception::MESSAGE_BUFFER_LENGTH];
	BOND_ERROR_FORMAT(
		Exception::API_MISUSE,
		"Attempt to reference function '%s' using wrong signature. Expected '%s'.",
		nameBuffer,
		FormatFunctionSignature(signatureBuffer, sizeof(signatureBuffer), *mFunction));
}


void FunctionRefBase::ValidateCall(const VM &vm) const
{
	if (mFunction == nullptr)
	{
		vm.RaiseError(Exception::API_MISUSE, "Attempt to call an empty FunctionRef.");
	}

	// Compare addresses as integers, since the function may be in the table of another CodeSegment.
	const CodeSegment &codeSegment = vm.GetCodeSegment();
	const uintptr_t table = reinterpret_cast<uintptr_t>(codeSegment.GetFunctionTable());
	const uintptr_t offset = reinterpret_cast<uintptr_t>(mFunction) - table;
	if (offset >= (codeSegment.GetFunctionCount() * sizeof(Function)))
	{
		vm.RaiseError(Exception::API_MISUSE, "Attempt to call a function that does not belong to the code segment of the VM.");
	}
}

}

}
