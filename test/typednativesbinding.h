#ifndef TYPEDNATIVESBINDING_H
#define TYPEDNATIVESBINDING_H

#include "bond/api/nativebinding.h"

namespace Typed
{
extern const Bond::NativeBindingCollection TYPED_BINDING_COLLECTION;
}

namespace Typed
{
enum Color
{
	RED = 0,
	GREEN = 5,
	BLUE = 6,
};
}

#endif
