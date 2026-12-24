#ifndef BOND_API_LIBSTRING_H
#define BOND_API_LIBSTRING_H

#include "bond/api/nativebinding.h"

#include "bond/conf.h"

namespace Bond
{
extern BOND_API const Bond::NativeBindingCollection STRING_BINDING_COLLECTION;
}

namespace Bond
{
BOND_API void Strlen(Bond::StackFrame &frame);
BOND_API void Strcmp(Bond::StackFrame &frame);
BOND_API void Strncmp(Bond::StackFrame &frame);
BOND_API void Strlcpy(Bond::StackFrame &frame);
BOND_API void Strlcat(Bond::StackFrame &frame);
BOND_API void Strchr(Bond::StackFrame &frame);
BOND_API void Strrchr(Bond::StackFrame &frame);
BOND_API void Strstr(Bond::StackFrame &frame);
BOND_API void Utf8Length(Bond::StackFrame &frame);
BOND_API void Utf8IsValid(Bond::StackFrame &frame);
BOND_API void Utf8Decode(Bond::StackFrame &frame);
BOND_API void Utf8Encode(Bond::StackFrame &frame);
BOND_API void TryParseInt(Bond::StackFrame &frame);
BOND_API void TryParseLong(Bond::StackFrame &frame);
BOND_API void TryParseFloat(Bond::StackFrame &frame);
BOND_API void TryParseDouble(Bond::StackFrame &frame);
}

#endif
