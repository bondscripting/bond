#include "bond/api/libmemory.h"

namespace Bond
{

const Bond::NativeFunctionBinding MEMORY_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.GetCollector", Bond::GetCollector, nullptr},
	{"Bond.Allocate", Bond::Allocate, nullptr},
	{"Bond.AllocateCollected", Bond::AllocateCollected, nullptr},
	{"Bond.AllocateWithCollector", Bond::AllocateWithCollector, nullptr},
	{"Bond.AllocateAligned", Bond::AllocateAligned, nullptr},
	{"Bond.AllocateAlignedCollected", Bond::AllocateAlignedCollected, nullptr},
	{"Bond.AllocateAlignedWithCollector", Bond::AllocateAlignedWithCollector, nullptr},
	{"Bond.Free", Bond::Free, nullptr},
	{"Bond.FreeAligned", Bond::FreeAligned, nullptr},
	{"Bond.Memcpy", Bond::Memcpy, nullptr},
	{"Bond.Memmove", Bond::Memmove, nullptr},
	{"Bond.Memset", Bond::Memset, nullptr},
	{"Bond.Memcmp", Bond::Memcmp, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection MEMORY_BINDING_COLLECTION =
{
	MEMORY_BINDING_COLLECTION_FUNCTIONS,
	13
};

}
