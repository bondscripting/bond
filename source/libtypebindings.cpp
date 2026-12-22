#include "bond/api/libtype.h"

namespace Bond
{

const Bond::NativeFunctionBinding TYPE_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.IsAlnum", Bond::IsAlnum, nullptr},
	{"Bond.IsAlpha", Bond::IsAlpha, nullptr},
	{"Bond.IsBlank", Bond::IsBlank, nullptr},
	{"Bond.IsCntrl", Bond::IsCntrl, nullptr},
	{"Bond.IsDigit", Bond::IsDigit, nullptr},
	{"Bond.IsGraph", Bond::IsGraph, nullptr},
	{"Bond.IsLower", Bond::IsLower, nullptr},
	{"Bond.IsPrint", Bond::IsPrint, nullptr},
	{"Bond.IsPunct", Bond::IsPunct, nullptr},
	{"Bond.IsSpace", Bond::IsSpace, nullptr},
	{"Bond.IsUpper", Bond::IsUpper, nullptr},
	{"Bond.IsXDigit", Bond::IsXDigit, nullptr},
	{"Bond.ToLower", Bond::ToLower, nullptr},
	{"Bond.ToUpper", Bond::ToUpper, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection TYPE_BINDING_COLLECTION =
{
	TYPE_BINDING_COLLECTION_FUNCTIONS,
	14
};

}
