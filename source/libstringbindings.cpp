#include "bond/api/libstring.h"

namespace Bond
{

const Bond::NativeFunctionBinding STRING_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.Strlen", Bond::Strlen, nullptr},
	{"Bond.Strcmp", Bond::Strcmp, nullptr},
	{"Bond.Strncmp", Bond::Strncmp, nullptr},
	{"Bond.Strlcpy", Bond::Strlcpy, nullptr},
	{"Bond.Strlcat", Bond::Strlcat, nullptr},
	{"Bond.Strchr", Bond::Strchr, nullptr},
	{"Bond.Strrchr", Bond::Strrchr, nullptr},
	{"Bond.Strstr", Bond::Strstr, nullptr},
	{"Bond.Utf8Length", Bond::Utf8Length, nullptr},
	{"Bond.Utf8IsValid", Bond::Utf8IsValid, nullptr},
	{"Bond.Utf8Decode", Bond::Utf8Decode, nullptr},
	{"Bond.Utf8Encode", Bond::Utf8Encode, nullptr},
	{"Bond.TryParseInt", Bond::TryParseInt, nullptr},
	{"Bond.TryParseLong", Bond::TryParseLong, nullptr},
	{"Bond.TryParseFloat", Bond::TryParseFloat, nullptr},
	{"Bond.TryParseDouble", Bond::TryParseDouble, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection STRING_BINDING_COLLECTION =
{
	STRING_BINDING_COLLECTION_FUNCTIONS,
	16
};

}
