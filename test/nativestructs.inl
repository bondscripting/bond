#include "nativestructs.h"


const Bond::NativeFunctionBinding NATIVE_STRUCTS_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Vector3.Dot", Vector3__Dot, nullptr},
	{"Vector3.X.@get", Vector3__X__get, nullptr},
	{"Vector3.X.@set", Vector3__X__set, nullptr},
	{"Vector3.Y.@get", Vector3__Y__get, nullptr},
	{"Vector3.Y.@set", Vector3__Y__set, nullptr},
	{"Vector3.Z.@get", Vector3__Z__get, nullptr},
	{"Vector3.Z.@set", Vector3__Z__set, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection NATIVE_STRUCTS_BINDING_COLLECTION =
{
	NATIVE_STRUCTS_BINDING_COLLECTION_FUNCTIONS,
	7
};

