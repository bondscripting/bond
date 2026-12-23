#include "bond/io/memoryoutputstream.h"
#include "bond/stl/cstdio.h"
#include "bond/systems/math.h"
#include <cstring>

namespace Bond
{

MemoryOutputStream::MemoryOutputStream(void *buffer, pos_t size):
	mBuffer(static_cast<uint8_t *>(buffer)),
	mSize(size),
	mCurrent(0),
	mEnd(0)
{
	mBuffer[0] = uint8_t('\0');
}


void MemoryOutputStream::VPrint(const char *format, va_list argList)
{
	pos_t size = mSize - mCurrent;
	char *buffer = reinterpret_cast<char *>(mBuffer + mCurrent);
	const int n = Bond::vsnprintf(buffer, size_t(size), format, argList);

	if (n > 0)
	{
		mCurrent += pos_t(n);
		if (mCurrent >= mSize)
		{
			mCurrent = mSize;
			mBuffer[mSize - 1] = uint8_t('\0');
		}
		mEnd = max(mCurrent, mEnd);
	}
}


void MemoryOutputStream::Write(uint8_t c)
{
	if (mCurrent < mSize)
	{
		mBuffer[mCurrent++] = c;
		mEnd = max(mCurrent, mEnd);
	}
}


void MemoryOutputStream::Write(const uint8_t *bytes, size_t numBytes)
{
	const size_t n = min(numBytes, size_t(mSize - mCurrent));
	memcpy(mBuffer + mCurrent, bytes, n);
	mCurrent += pos_t(n);
	mEnd = max(mCurrent, mEnd);
}


void MemoryOutputStream::SetPosition(pos_t position)
{
	const pos_t current = min(max(position, pos_t(0)), mSize);
	mCurrent = current;
	mEnd = max(current, mEnd);
}


void MemoryOutputStream::SetPositionFromEnd(off_t offset)
{
	SetPosition(pos_t(mEnd + offset));
}


void MemoryOutputStream::AddOffset(off_t offset)
{
	SetPosition(pos_t(mCurrent + offset));
}

}
