#include "bond/io/memoryinputstream.h"
#include "bond/systems/error.h"
#include "bond/systems/math.h"
#include <cstring>

namespace Bond
{

MemoryInputStream::MemoryInputStream(const void *buffer, pos_t size):
	mBuffer(static_cast<const uint8_t *>(buffer)),
	mSize(size),
	mCurrent(0)
{}


void MemoryInputStream::VScan(const char *format, va_list argList)
{
	BOND_ERROR_MESSAGE(Exception::API_MISUSE, "MemoryInputStream::VScan is not implemented.");
}


size_t MemoryInputStream::Read(uint8_t *bytes, size_t numBytes)
{
	const size_t n = min(numBytes, size_t(mSize - mCurrent));
	memcpy(bytes, mBuffer + mCurrent, n);
	mCurrent += pos_t(n);
	return n;
}


int MemoryInputStream::Read()
{
	int value = Eof;
	if (mCurrent < mSize)
	{
		value = int(mBuffer[mCurrent++]);
	}
	return value;
}


void MemoryInputStream::SetPosition(pos_t position)
{
	const pos_t current = min(max(position, pos_t(0)), mSize);
	mCurrent = current;
}


void MemoryInputStream::SetPositionFromEnd(off_t offset)
{
	SetPosition(pos_t(mSize + offset));
}


void MemoryInputStream::AddOffset(off_t offset)
{
	SetPosition(pos_t(mCurrent + offset));
}

}
