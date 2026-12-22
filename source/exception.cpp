#include "bond/stl/cstdio.h"
#include "bond/systems/exception.h"
#include <cstdarg>

namespace Bond
{

Exception::Exception(Code code, const char *format, ...):
	mCode(code)
{
	va_list argList;
	va_start(argList, format);
	Bond::vsnprintf(mMessage, MESSAGE_BUFFER_LENGTH, format, argList);
	va_end(argList);
	mMessage[MESSAGE_BUFFER_LENGTH - 1] = '\0';
}


const char *Exception::GetCodeName(Code code)
{
	static const char *const CODE_NAMES[] =
	{
#define BOND_EXCEPTION_CODE(code) #code,
		BOND_EXCEPTION_CODE_LIST
#undef BOND_EXCEPTION_CODE
	};

	const size_t numCodes = sizeof(CODE_NAMES) / sizeof(*CODE_NAMES);
	const size_t index = size_t(code);
	return (index < numCodes) ? CODE_NAMES[index] : "UNKNOWN";
}

}
