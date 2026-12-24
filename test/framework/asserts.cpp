#include "framework/asserts.h"
#include "bond/io/memoryoutputstream.h"

namespace TestFramework
{

void AssertNoCompilerErrors(
	const char *assertFile,
	int assertLine,
	const Bond::CompilerErrorBuffer &errorBuffer)
{
	// Warnings are unexpected too.
	if ((errorBuffer.GetNumEntries() > 0) || errorBuffer.HasErrors())
	{
		char buffer[768];
		Bond::MemoryOutputStream stream(buffer, sizeof(buffer));
		errorBuffer.Print(stream);
		Assert(false, assertFile, assertLine, "Unexpected compiler errors:\n\t\t%s", buffer);
	}
}


void AssertCompilerErrors(
	const char *assertFile,
	int assertLine,
	const Bond::CompilerErrorBuffer &errorBuffer,
	const ExpectedCompilerError *expectedErrors,
	size_t numErrors)
{
	const size_t count = (errorBuffer.GetNumEntries() < numErrors) ? errorBuffer.GetNumEntries() : numErrors;

	for (size_t i = 0; i < count; ++i)
	{
		const ExpectedCompilerError *expected = expectedErrors + i;
		const Bond::CompilerError &actual = errorBuffer.GetEntry(i);
		const Bond::Token *context = actual.GetContext();
		Assert(actual.GetSeverity() == Bond::CompilerError::DIAGNOSTIC_ERROR, assertFile, assertLine,
			"Expected entry %d to be an error but it was a warning.", int(i));
		Assert(context != nullptr, assertFile, assertLine, "Error %d has no context.", int(i));
		const Bond::StreamPos &pos = context->GetStartPos();
		Assert(expected->errorType == actual.GetType(), assertFile, assertLine,
			"Expected type of error %d to be %s but was %s.", int(i),
			Bond::CompilerError::GetErrorName(expected->errorType),
			actual.GetErrorName());
		Assert(expected->context == context->GetTokenType(), assertFile, assertLine,
			"Expected context of error %d to be %s but was %s.", int(i),
			Bond::Token::GetTokenTypeName(expected->context), context->GetTokenTypeName());
		Assert(expected->line == pos.line, assertFile, assertLine,
			"Expected error %d to be on line %d but was on %d.", int(i), int(expected->line), int(pos.line));
	}

	Assert(errorBuffer.GetNumErrors() == numErrors, assertFile, assertLine,
		"Expected %d errors but found %d.", int(numErrors), int(errorBuffer.GetNumErrors()));
	Assert(errorBuffer.GetNumWarnings() == 0, assertFile, assertLine,
		"Expected no warnings but found %d.", int(errorBuffer.GetNumWarnings()));
	Assert(errorBuffer.GetNumDropped() == 0, assertFile, assertLine,
		"Expected no dropped errors but %d were dropped.", int(errorBuffer.GetNumDropped()));
}

}
