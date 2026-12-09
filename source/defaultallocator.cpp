#include "bond/systems/defaultallocator.h"
#include "bond/systems/math.h"

namespace Bond
{

void *DefaultAllocator::AllocateAligned(size_t size, size_t align)
{
	// RoundUpToPowerOfTwo32 is only correct up to 2^31, which is plenty for any alignment.
	const size_t MAX_ALIGN = size_t(1) << 31;
	if (align > MAX_ALIGN)
	{
		throw std::bad_alloc();
	}

	// The block is padded with room for the pointer to the start of the allocation and for the
	// alignment, which must not overflow.
	const size_t allocAlign = max(RoundUpToPowerOfTwo32(align), sizeof(void *));
	const size_t padding = sizeof(void *) + allocAlign - 1;
	if (size > (BOND_SIZE_MAX - padding))
	{
		throw std::bad_alloc();
	}

	char *mem = Alloc<char>(size + padding);
	void *buffer = AlignPointerUp(mem + sizeof(void*), allocAlign);
	reinterpret_cast<void **>(buffer)[-1] = mem;
	return buffer;
}


void DefaultAllocator::FreeAligned(void *buffer)
{
	if (buffer != nullptr)
	{
		Free(reinterpret_cast<void **>(buffer)[-1]);
	}
}

}
