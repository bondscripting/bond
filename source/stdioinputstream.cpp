#include "private/stdioseek.h" // Must come first.
#include "bond/io/stdioinputstream.h"
#include "bond/systems/error.h"

namespace Bond
{

StdioInputStream::StdioInputStream(const char *fileName):
		mHandle(fileName, "rb"),
		mFile(mHandle.GetFile())
{
	if (!IsBound())
	{
		BOND_ERROR_FORMAT(Exception::IO_ERROR, "Failed to open file '%s' for reading.", fileName);
	}
}


void StdioInputStream::Close()
{
	// If we have a file, but not handle, close it explicitly, otherwise let the handle take care of it.
	if (IsBound() && !mHandle.IsBound())
	{
		fclose(mFile);
	}
	mHandle = nullptr;
	mFile = nullptr;
}


Stream::pos_t StdioInputStream::GetPosition() const
{
	return Private::TellStdioFile(mFile);
}


Stream::pos_t StdioInputStream::GetEndPosition() const
{
	const pos_t pos = Private::TellStdioFile(mFile);
	Private::SeekStdioFile(mFile, 0, SEEK_END);
	const pos_t end = Private::TellStdioFile(mFile);
	Private::SeekStdioFile(mFile, pos, SEEK_SET);
	return end;
}


void StdioInputStream::SetPosition(pos_t position)
{
	Private::SeekStdioFile(mFile, position, SEEK_SET);
}


void StdioInputStream::SetPositionFromEnd(off_t offset)
{
	Private::SeekStdioFile(mFile, offset, SEEK_END);
}


void StdioInputStream::AddOffset(off_t offset)
{
	Private::SeekStdioFile(mFile, offset, SEEK_CUR);
}


StdioInputStream &StdioInputStream::operator=(StdioInputStream &&other)
{
	if (this != &other)
	{
		mHandle = Bond::move(other.mHandle);
		mFile = other.mFile;
		other.mFile = nullptr;
	}
	return *this;
}

}
