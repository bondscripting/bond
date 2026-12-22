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


Stream::pos_t StdioOutputStream::GetEndPosition() const
{
	const auto pos = ftell(mFile);
	fseek(mFile, 0, SEEK_END);
	const auto end = ftell(mFile);
	fseek(mFile, pos, SEEK_SET);
	return pos_t(end);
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
