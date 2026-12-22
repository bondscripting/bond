#include "bond/api/libdebug.h"

namespace Bond
{

const Bond::NativeFunctionBinding DEBUG_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.Debug.Break", Bond::Debug::Break, nullptr},
	{"Bond.Debug.IsDebuggerPresent", Bond::Debug::IsDebuggerPresent, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection DEBUG_BINDING_COLLECTION =
{
	DEBUG_BINDING_COLLECTION_FUNCTIONS,
	2
};

}
