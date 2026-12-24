#include "bond/api/libio.h"
#include "bond/io/inputstream.h"
#include "bond/io/inputstreamadaptor.h"
#include "bond/stl/cstdio.h"

namespace Bond
{

void InputStreamAdaptor::Close()
{
	if (mStream != nullptr)
	{
		mStream->Close();
		mStream = nullptr;
	}
}


void InputStreamAdaptor::ScanStr(char *str, uint32_t bufferSize)
{
	if (bufferSize > 0)
	{
		--bufferSize;
	}
	char format[32];
	Bond::snprintf(format, sizeof(format), "%s%%%" BOND_PRIu32 "s", ((mFlags & IO::SkipWhite) != 0) ? " " : "", bufferSize);
	mStream->Scan(format, str);
}


bool InputStreamAdaptor::ScanLine(char *str, uint32_t bufferSize)
{
	uint32_t length = 0;
	if (bufferSize > 0)
	{
		const uint32_t maxLength = bufferSize - 1;
		while (length < maxLength)
		{
			const int value = mStream->Read();
			if (value == Stream::Eof)
			{
				break;
			}
			str[length++] = char(value);
			if (value == int('\n'))
			{
				break;
			}
		}
		str[length] = '\0';
	}
	return length > 0;
}


bool InputStreamAdaptor::ScanBool()
{
	int32_t value = 0;
	if ((mFlags & IO::BoolAlpha) != 0)
	{
		int n = 0;
		const char *format = ((mFlags & IO::SkipWhite) != 0) ? " true%n" : "true%n";
		mStream->Scan(format, &n);
		if (n >= 4)
		{
			value = 1;
		}
		else
		{
			format = ((mFlags & IO::SkipWhite) != 0) ? " false%n" : "false%n";
			mStream->Scan(format, &n);
		}
	}
	else
	{
		mStream->Scan("%" BOND_SCNi32, &value);
	}
	return value != 0;
}


int8_t InputStreamAdaptor::ScanChar()
{
	char value = 0;
	char format[16];
	Format(format, sizeof(format), "c");
	mStream->Scan(format, &value);
	return int8_t(value);
}


int32_t InputStreamAdaptor::ScanInt()
{
	int32_t value = 0;
	const char *specifier =
		((mFlags & IO::Dec) != 0) ? BOND_SCNd32 :
		((mFlags & IO::Hex) != 0) ? BOND_SCNx32 :
		((mFlags & IO::Oct) != 0) ? BOND_SCNo32 :
		BOND_SCNi32;
	char format[16];
	Format(format, sizeof(format), specifier);
	mStream->Scan(format, &value);
	return value;
}


uint32_t InputStreamAdaptor::ScanUInt()
{
	uint32_t value = 0;
	const char *specifier =
		((mFlags & IO::Dec) != 0) ? BOND_SCNu32 :
		((mFlags & IO::Hex) != 0) ? BOND_SCNx32 :
		((mFlags & IO::Oct) != 0) ? BOND_SCNo32 :
		BOND_SCNu32;
	char format[16];
	Format(format, sizeof(format), specifier);
	mStream->Scan(format, &value);
	return value;
}


int64_t InputStreamAdaptor::ScanLong()
{
	int64_t value = 0;
	const char *specifier =
		((mFlags & IO::Dec) != 0) ? BOND_SCNd64 :
		((mFlags & IO::Hex) != 0) ? BOND_SCNx64 :
		((mFlags & IO::Oct) != 0) ? BOND_SCNo64 :
		BOND_SCNi64;
	char format[16];
	Format(format, sizeof(format), specifier);
	mStream->Scan(format, &value);
	return value;
}


uint64_t InputStreamAdaptor::ScanULong()
{
	uint64_t value = 0;
	const char *specifier =
		((mFlags & IO::Dec) != 0) ? BOND_SCNu64 :
		((mFlags & IO::Hex) != 0) ? BOND_SCNx64 :
		((mFlags & IO::Oct) != 0) ? BOND_SCNo64 :
		BOND_SCNu64;
	char format[16];
	Format(format, sizeof(format), specifier);
	mStream->Scan(format, &value);
	return value;
}


double InputStreamAdaptor::ScanDouble()
{
	double value = 0.0;
	char format[16];
	Format(format, sizeof(format), "lf");
	mStream->Scan(format, &value);
	return value;
}


void InputStreamAdaptor::Format(char *format, size_t formatSize, const char *specifier) const
{
	Bond::snprintf(format, formatSize, "%s%%%s", ((mFlags & IO::SkipWhite) != 0) ? " " : "", specifier);
}

}
