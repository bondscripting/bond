#include "private/stdioseek.h" // Must come first.
#include "bond/io/stdiooutputstream.h"
#include "bond/systems/error.h"

namespace Bond
{

 StdioOutputStream::StdioOutputStream(const char *fileName):
		mHandle(fileName, "wb"),
		mFile(mHandle.GetFile())
{
	if (!IsBound())
	{
		BOND_ERROR_FORMAT(Exception::IO_ERROR, "Failed to open file '%s' for writing.", fileName);
	}
}


void StdioOutputStream::Close()
{
	// If we have a file, but not handle, close it explicitly, otherwise let the handle take care of it.
	if (IsBound() && !mHandle.IsBound())
	{
		fclose(mFile);
	}
	mHandle = nullptr;
	mFile = nullptr;
}


Stream::pos_t StdioOutputStream::GetPosition() const
{
	return Private::TellStdioFile(mFile);
}


Stream::pos_t StdioOutputStream::GetEndPosition() const
{
	const pos_t pos = Private::TellStdioFile(mFile);
	Private::SeekStdioFile(mFile, 0, SEEK_END);
	const pos_t end = Private::TellStdioFile(mFile);
	Private::SeekStdioFile(mFile, pos, SEEK_SET);
	return end;
}


void StdioOutputStream::SetPosition(pos_t position)
{
	Private::SeekStdioFile(mFile, position, SEEK_SET);
}


void StdioOutputStream::SetPositionFromEnd(off_t offset)
{
	Private::SeekStdioFile(mFile, offset, SEEK_END);
}


void StdioOutputStream::AddOffset(off_t offset)
{
	Private::SeekStdioFile(mFile, offset, SEEK_CUR);
}


StdioOutputStream &StdioOutputStream::operator=(StdioOutputStream &&other)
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
