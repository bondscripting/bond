#include "bond/io/memoryinputstream.h"
#include "bond/stl/cstdlib.h"
#include "bond/systems/error.h"
#include "bond/systems/math.h"
#include <cstddef>
#include <cstring>

namespace Bond
{

namespace
{

// The longest number that VScan can read, which is documented in the header.
const size_t MAX_NUMBER_LENGTH = 511;


// The sizes of the values that a conversion stores, depending on whether it is an integer, floating
// point or character conversion. A size of 0 means that the length modifier is not supported.
struct LengthModifier
{
	size_t mIntegerSize;
	size_t mFloatSize;
	size_t mCharSize;
};


// Does not depend on the C locale, unlike isspace.
bool IsWhitespace(char c)
{
	return (c == ' ') || ((c >= '\t') && (c <= '\r'));
}


bool IsDecimalDigit(char c)
{
	return (c >= '0') && (c <= '9');
}


// Parses an optional length modifier and moves the format string past it. I32 and I64 are
// extensions of Microsoft's C library.
LengthModifier ParseLengthModifier(const char **format)
{
	struct Item
	{
		const char *mName;
		LengthModifier mModifier;
	};

	// A name must come before its own prefixes.
	const Item ITEMS[] =
	{
		{"hh", {sizeof(char), 0, 0}},
		{"h", {sizeof(short), 0, 0}},
		{"ll", {sizeof(long long), 0, 0}},
		{"l", {sizeof(long), sizeof(double), 0}},
		{"j", {sizeof(intmax_t), 0, 0}},
		{"z", {sizeof(size_t), 0, 0}},
		{"t", {sizeof(ptrdiff_t), 0, 0}},
		{"I32", {sizeof(int32_t), 0, 0}},
		{"I64", {sizeof(int64_t), 0, 0}},
	};

	for (const Item &item: ITEMS)
	{
		const size_t length = strlen(item.mName);
		if (strncmp(*format, item.mName, length) == 0)
		{
			*format += length;
			return item.mModifier;
		}
	}
	return {sizeof(int), sizeof(float), sizeof(char)};
}


// Stores the low bytes of an integer in a destination of the given size, unless it is null.
void StoreInteger(void *dest, size_t destSize, uint64_t value)
{
	if (dest != nullptr)
	{
		switch (destSize)
		{
			case 1:
				*static_cast<uint8_t *>(dest) = uint8_t(value);
				break;
			case 2:
				*static_cast<uint16_t *>(dest) = uint16_t(value);
				break;
			case 4:
				*static_cast<uint32_t *>(dest) = uint32_t(value);
				break;
			default:
				*static_cast<uint64_t *>(dest) = value;
				break;
		}
	}
}

}


MemoryInputStream::MemoryInputStream(const void *buffer, pos_t size):
	mBuffer(static_cast<const uint8_t *>(buffer)),
	mSize(size),
	mCurrent(0)
{}


// This does not use vsscanf because it requires a null-terminated string, which the buffer may not
// be, and because it does not report how many characters it consumed, which is needed to advance the
// stream. Appending %n to the format would need an extra argument in argList, which is not portable.
void MemoryInputStream::VScan(const char *format, va_list argList)
{
	const pos_t start = mCurrent;
	while (*format != '\0')
	{
		if (IsWhitespace(*format))
		{
			SkipWhitespace();
			++format;
			continue;
		}

		if (*format != '%')
		{
			if (!MatchCharacter(*format))
			{
				return;
			}
			++format;
			continue;
		}

		++format;
		const bool isSuppressed = *format == '*';
		if (isSuppressed)
		{
			++format;
		}

		// An explicit width of 0 matches nothing, unlike no width.
		const bool hasWidth = IsDecimalDigit(*format);
		size_t width = hasWidth ? 0 : BOND_SIZE_MAX;
		while (IsDecimalDigit(*format))
		{
			const size_t digit = size_t(*format++ - '0');
			width = (width > ((BOND_SIZE_MAX - digit) / 10)) ? BOND_SIZE_MAX : ((width * 10) + digit);
		}

		const LengthModifier modifier = ParseLengthModifier(&format);
		const char conversion = *format;
		size_t destSize = 0;
		switch (conversion)
		{
			case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'n':
				destSize = modifier.mIntegerSize;
				break;
			case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
				destSize = modifier.mFloatSize;
				break;
			case 'c': case 's': case '%':
				destSize = modifier.mCharSize;
				break;
			default:
				break;
		}
		if (destSize == 0)
		{
			BOND_ERROR_MESSAGE(Exception::API_MISUSE, "MemoryInputStream::VScan does not support a conversion in the format string.");
		}
		++format;

		if (conversion == '%')
		{
			SkipWhitespace();
			if (!MatchCharacter('%'))
			{
				return;
			}
			continue;
		}

		// The null pointer of a suppressed conversion is never written to.
		void *dest = isSuppressed ? nullptr : va_arg(argList, void *);

		if (conversion == 'n')
		{
			StoreInteger(dest, destSize, uint64_t(mCurrent - start));
			continue;
		}

		if (conversion == 'c')
		{
			const size_t length = hasWidth ? width : 1;
			if (length > size_t(mSize - mCurrent))
			{
				mCurrent = mSize;
				return;
			}
			if (dest != nullptr)
			{
				memcpy(dest, mBuffer + mCurrent, length);
			}
			mCurrent += pos_t(length);
			continue;
		}

		SkipWhitespace();

		if (conversion == 's')
		{
			const size_t maxLength = min(width, size_t(mSize - mCurrent));
			const uint8_t *str = mBuffer + mCurrent;
			size_t length = 0;
			while ((length < maxLength) && !IsWhitespace(char(str[length])))
			{
				++length;
			}
			if (length == 0)
			{
				return;
			}
			if (dest != nullptr)
			{
				memcpy(dest, str, length);
				static_cast<char *>(dest)[length] = '\0';
			}
			mCurrent += pos_t(length);
			continue;
		}

		char number[MAX_NUMBER_LENGTH + 1];
		if (PeekNumber(number, sizeof(number), width) == 0)
		{
			return;
		}
		const char *end = number;

		switch (conversion)
		{
			case 'd':
			case 'i':
			{
				const int64_t value = ParseInt64(number, &end, (conversion == 'd') ? 10 : 0, nullptr);
				if (end != number)
				{
					StoreInteger(dest, destSize, uint64_t(value));
				}
			}
			break;

			case 'u':
			case 'x':
			case 'X':
			case 'o':
			{
				const int base = (conversion == 'u') ? 10 : (conversion == 'o') ? 8 : 16;
				const uint64_t value = ParseUInt64(number, &end, base, nullptr);
				if (end != number)
				{
					StoreInteger(dest, destSize, value);
				}
			}
			break;

			default:
				if (destSize == sizeof(float))
				{
					const float value = ParseFloat(number, &end, nullptr);
					if ((end != number) && (dest != nullptr))
					{
						*static_cast<float *>(dest) = value;
					}
				}
				else
				{
					const double value = ParseDouble(number, &end, nullptr);
					if ((end != number) && (dest != nullptr))
					{
						*static_cast<double *>(dest) = value;
					}
				}
				break;
		}

		if (end == number)
		{
			return;
		}
		mCurrent += pos_t(end - number);
	}
}


void MemoryInputStream::SkipWhitespace()
{
	while ((mCurrent < mSize) && IsWhitespace(char(mBuffer[mCurrent])))
	{
		++mCurrent;
	}
}


// Consumes the next character if it is the given one, and returns whether it was.
bool MemoryInputStream::MatchCharacter(char c)
{
	const bool matches = (mCurrent < mSize) && (char(mBuffer[mCurrent]) == c);
	if (matches)
	{
		++mCurrent;
	}
	return matches;
}


// Copies the upcoming characters that may belong to a number without consuming them, so that they
// can be parsed as a null-terminated string. Returns the number of characters copied.
size_t MemoryInputStream::PeekNumber(char *number, size_t numberSize, size_t width) const
{
	const size_t maxLength = min(min(width, numberSize - 1), size_t(mSize - mCurrent));
	size_t length = 0;
	while ((length < maxLength) && !IsWhitespace(char(mBuffer[mCurrent + pos_t(length)])))
	{
		number[length] = char(mBuffer[mCurrent + pos_t(length)]);
		++length;
	}
	number[length] = '\0';
	return length;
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
