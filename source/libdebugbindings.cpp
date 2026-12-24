#include "bond/api/libdebug.h"

namespace Bond
{

const Bond::NativeFunctionBinding DEBUG_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.Debug.Break", Bond::Debug::Break, nullptr},
	{"Bond.Debug.IsDebuggerPresent", Bond::Debug::IsDebuggerPresent, nullptr},
	{"Bond.Debug.Assert", Bond::Debug::Assert, nullptr},
	{"Bond.Debug.Fail", Bond::Debug::Fail, nullptr},
	{"Bond.Debug.PrintCallStack", Bond::Debug::PrintCallStack, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection DEBUG_BINDING_COLLECTION =
{
	DEBUG_BINDING_COLLECTION_FUNCTIONS,
	5
};

}
