#include "bond/api/libmemory.h"
#include "bond/stl/cmath.h"
#include "bond/systems/allocator.h"
#include "bond/systems/math.h"
#include "bond/vm/vm.h"
#include <cstddef>
#include <cstring>

namespace Bond
{

typedef WrapperCollectable<Allocator::AlignedHandle<uint8_t> > AlignedCollectable;

namespace
{

// Converts a size passed by Bond code to a size_t. Throws std::bad_alloc if it does not fit, which
// can happen on hosts with 32-bit pointers, rather than truncating it to a smaller allocation.
size_t GetAllocationSize(uint64_t size)
{
	if constexpr (sizeof(size_t) < sizeof(uint64_t))
	{
		if (size > uint64_t(BOND_SIZE_MAX))
		{
			throw std::bad_alloc();
		}
	}
	return size_t(size);
}

}


void GetCollector(Bond::StackFrame &frame)
{
	Collector *collector = &frame.GetVM().GetCallerStackFrame().GetCollector();
	frame.SetReturnValue(collector);
}


void Allocate(Bond::StackFrame &frame)
{
	Allocator &allocator = frame.GetVM().GetAllocator();
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(0));
	void *ptr = allocator.Allocate(size);
	frame.SetReturnValue(ptr);
}


void *AllocateCollected(Allocator &allocator, Collector &collector, size_t size)
{
	// Pad the header so that the returned memory keeps the alignment of the allocation. Without
	// the padding, a Collectable is 12 bytes on 32-bit hosts, which leaves 8-byte types misaligned.
	const size_t collectableSize = AlignUp(sizeof(Collectable), max(alignof(std::max_align_t), size_t(BOND_SLOT_SIZE)));
	if (size > (BOND_SIZE_MAX - collectableSize))
	{
		throw std::bad_alloc();
	}
	auto memHandle = allocator.AllocOwned<uint8_t>(collectableSize + size);
	Collectable *collectable = new (memHandle.get()) Collectable();
	void *ptr = memHandle.get() + collectableSize;
	memHandle.release();
	collector.Register(CollectableHandle(allocator, collectable));
	return ptr;
}


void AllocateCollected(Bond::StackFrame &frame)
{
	VM &vm = frame.GetVM();
	Allocator &allocator = vm.GetAllocator();
	Collector &collector = vm.GetCallerStackFrame().GetCollector();
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(0));
	void *ptr = AllocateCollected(allocator, collector, size);
	frame.SetReturnValue(ptr);
}


void AllocateWithCollector(Bond::StackFrame &frame)
{
	VM &vm = frame.GetVM();
	Allocator &allocator = vm.GetAllocator();
	Collector *collector = frame.GetArg<Collector *>(0);
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(1));
	if (collector == nullptr)
	{
		collector = &vm.GetCallerStackFrame().GetCollector();
	}
	void *ptr = AllocateCollected(allocator, *collector, size);
	frame.SetReturnValue(ptr);
}


void AllocateAligned(Bond::StackFrame &frame)
{
	Allocator &allocator = frame.GetVM().GetAllocator();
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(0));
	const size_t alignment = size_t(frame.GetArg<uint32_t>(1));
	void *ptr = allocator.AllocateAligned(size, alignment);
	frame.SetReturnValue(ptr);
}


void *AllocateAlignedCollected(Allocator &allocator, Collector &collector, size_t size, size_t alignment)
{
	auto collectableHandle = allocator.AllocOwnedObject<AlignedCollectable>(
		allocator.AllocOwnedAligned<uint8_t>(size, alignment));
	void *ptr = collectableHandle->GetContent().get();
	collector.Register(Bond::move(collectableHandle));
	return ptr;
}


void AllocateAlignedCollected(Bond::StackFrame &frame)
{
	VM &vm = frame.GetVM();
	Allocator &allocator = vm.GetAllocator();
	Collector &collector = vm.GetCallerStackFrame().GetCollector();
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(0));
	const size_t alignment = size_t(frame.GetArg<uint32_t>(1));
	void *ptr = AllocateAlignedCollected(allocator, collector, size, alignment);
	frame.SetReturnValue(ptr);
}


void AllocateAlignedWithCollector(Bond::StackFrame &frame)
{
	VM &vm = frame.GetVM();
	Allocator &allocator = vm.GetAllocator();
	Collector *collector = frame.GetArg<Collector *>(0);
	const size_t size = GetAllocationSize(frame.GetArg<uint64_t>(1));
	const size_t alignment = size_t(frame.GetArg<uint32_t>(2));
	if (collector == nullptr)
	{
		collector = &vm.GetCallerStackFrame().GetCollector();
	}
	void *ptr = AllocateAlignedCollected(allocator, *collector, size, alignment);
	frame.SetReturnValue(ptr);
}


void Free(Bond::StackFrame &frame)
{
	Allocator &allocator = frame.GetVM().GetAllocator();
	void *ptr = frame.GetArg<void *>(0);
	allocator.Free(ptr);
}


void FreeAligned(Bond::StackFrame &frame)
{
	Allocator &allocator = frame.GetVM().GetAllocator();
	void *ptr = frame.GetArg<void *>(0);
	allocator.FreeAligned(ptr);
}


void Memcpy(Bond::StackFrame &frame)
{
	void *dest = frame.GetArg<void *>(0);
	const void *src = frame.GetArg<const void *>(1);
	size_t size = size_t(frame.GetArg<uint64_t>(2));
	if (size > 0)
	{
#if BOND_RUNTIME_CHECKS_ENABLED
		if ((dest == nullptr) || (src == nullptr))
		{
			frame.GetVM().RaiseError(Exception::SCRIPT_ERROR, "Attempt to copy memory using a null pointer.");
		}
#endif
		memcpy(dest, src, size);
	}
}

}
