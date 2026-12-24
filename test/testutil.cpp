#include "framework/testframework.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/io/memoryinputstream.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/path.h"
#include "bond/io/stdiofilehandle.h"
#include "bond/io/stdioinputstream.h"
#include "bond/io/stdiooutputstream.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/exception.h"
#include "bond/systems/math.h"
#include <cstdio>
#include <cstring>
#include <new>

#if defined(_WIN32)
#include <wchar.h>
#endif

DEFINE_TEST(JoinAndNormalizePath)
{
	struct Case
	{
		const char *directory;
		const char *path;
		const char *expected;
	};

	const Case CASES[] =
	{
		{"", "a/b", "a/b"},
		{"", "a/./b", "a/b"},
		{"", "./a", "a"},
		{"", "a//b", "a/b"},
		{"", "a/b/", "a/b"},
		{"", "a\\b", "a/b"},
		{"", "a/b/../c", "a/c"},
		{"", "../a", "../a"},
		{"", "../../a", "../../a"},
		{"", "a/../../b", "../b"},
		{"", "/../a", "/a"},
		{"", "/a/..", "/"},
		{"", "C:\\x\\..\\y", "C:/y"},
		{"", "C:x", "C:x"},
		{"", "C:..\\x", "C:../x"},
		{"", "//server/share/./f", "//server/share/f"},
		{"", "\\\\server\\share\\f", "//server/share/f"},
		{"", "", "."},
		{"", ".", "."},
		{"", "a/..", "."},
		{"scripts/", "x.bond", "scripts/x.bond"},
		{"scripts", "x.bond", "scripts/x.bond"},
		{"scripts/", "../lib/x.bond", "lib/x.bond"},
		{"scripts/", "../../x.bond", "../x.bond"},
		{"/root/", "../../x.bond", "/x.bond"},
		{"C:\\dir\\", "sub/x.bond", "C:/dir/sub/x.bond"},
	};
	const size_t NUM_CASES = sizeof(CASES) / sizeof(*CASES);

	Bond::DefaultAllocator allocator;
	TestFramework::AllocationLeakGuard<Bond::DefaultAllocator> leakGuard(allocator, "JoinAndNormalizePath", __FILE__, __LINE__);
	{
		Bond::Vector<char> result((Bond::Vector<char>::allocator_type(&allocator)));
		for (size_t i = 0; i < NUM_CASES; ++i)
		{
			const Case &c = CASES[i];
			Bond::JoinAndNormalizePath(c.directory, c.path, result);
			const size_t expectedLength = strlen(c.expected);
			ASSERT_FORMAT((result.size() == (expectedLength + 1)) && (result.back() == '\0'),
				"Expected \"%s\" + \"%s\" to give a null terminated result of length %d.",
				c.directory, c.path, int(expectedLength));
			ASSERT_FORMAT(strcmp(result.data(), c.expected) == 0,
				"Expected \"%s\" + \"%s\" to normalize to \"%s\", but was \"%s\".",
				c.directory, c.path, c.expected, result.data());
		}
	}
}


DEFINE_TEST(IsAbsolutePath)
{
	const char *const ABSOLUTE_PATHS[] = {"/a", "\\a", "//server/share", "C:a", "C:/a", "c:\\a"};
	const char *const RELATIVE_PATHS[] = {"", "a", "./a", "../a", "a/b", "1:a", ":a"};

	for (const char *path: ABSOLUTE_PATHS)
	{
		ASSERT_FORMAT(Bond::IsAbsolutePath(path), "Expected \"%s\" to be absolute.", path);
	}

	for (const char *path: RELATIVE_PATHS)
	{
		ASSERT_FORMAT(!Bond::IsAbsolutePath(path), "Expected \"%s\" to be relative.", path);
	}
}


DEFINE_TEST(GetPathDirectory)
{
	struct Case
	{
		const char *path;
		const char *expected;
	};

	const Case CASES[] =
	{
		{"a/b/c.bond", "a/b/"},
		{"c.bond", ""},
		{"", ""},
		{"/c.bond", "/"},
		{"a\\c.bond", "a\\"},
		{"a/b\\c.bond", "a/b\\"},
		{"a/b/", "a/b/"},
	};

	for (const Case &c: CASES)
	{
		const Bond::StringView actual = Bond::GetPathDirectory(c.path);
		ASSERT_FORMAT(actual == Bond::StringView(c.expected),
			"Expected the directory of \"%s\" to be \"%s\", but was \"%.*s\".",
			c.path, c.expected, int(actual.size()), actual.data());
	}
}


#define ASSERT_IN_RANGE(RangeType, value, expected)                                  \
  ASSERT_MESSAGE(Bond::IsExactlyRepresentable<RangeType>(value) == (expected),       \
    "Expected IsExactlyRepresentable<" #RangeType ">(" #value ") to be " #expected ".")

DEFINE_TEST(IsExactlyRepresentable)
{
	const float FLOAT_NAN = std::numeric_limits<float>::quiet_NaN();
	const float FLOAT_INF = std::numeric_limits<float>::infinity();
	const double DOUBLE_NAN = std::numeric_limits<double>::quiet_NaN();
	const double DOUBLE_INF = std::numeric_limits<double>::infinity();

	// Integral to integral.
	ASSERT_IN_RANGE(int8_t, int32_t(127), true);
	ASSERT_IN_RANGE(int8_t, int32_t(128), false);
	ASSERT_IN_RANGE(int8_t, int32_t(-128), true);
	ASSERT_IN_RANGE(int8_t, int32_t(-129), false);
	ASSERT_IN_RANGE(int8_t, uint32_t(127), true);
	ASSERT_IN_RANGE(int8_t, uint32_t(128), false);
	ASSERT_IN_RANGE(int8_t, int64_t(-129), false);
	ASSERT_IN_RANGE(int8_t, Bond::BOND_ULONG_MAX, false);
	ASSERT_IN_RANGE(uint8_t, int32_t(-1), false);
	ASSERT_IN_RANGE(uint8_t, int32_t(255), true);
	ASSERT_IN_RANGE(uint8_t, int32_t(256), false);
	ASSERT_IN_RANGE(uint8_t, uint32_t(255), true);
	ASSERT_IN_RANGE(uint8_t, uint32_t(256), false);
	ASSERT_IN_RANGE(uint8_t, Bond::BOND_LONG_MIN, false);
	ASSERT_IN_RANGE(uint16_t, size_t(65535), true);
	ASSERT_IN_RANGE(uint16_t, size_t(65536), false);
	ASSERT_IN_RANGE(int32_t, uint32_t(0x7FFFFFFF), true);
	ASSERT_IN_RANGE(int32_t, uint32_t(0x80000000), false);
	ASSERT_IN_RANGE(int32_t, int64_t(Bond::BOND_INT_MIN), true);
	ASSERT_IN_RANGE(int32_t, int64_t(Bond::BOND_INT_MIN) - 1, false);
	ASSERT_IN_RANGE(uint32_t, int32_t(-1), false);
	ASSERT_IN_RANGE(uint32_t, Bond::BOND_INT_MAX, true);
	ASSERT_IN_RANGE(uint32_t, int64_t(0xFFFFFFFF), true);
	ASSERT_IN_RANGE(uint32_t, int64_t(0x100000000), false);
	ASSERT_IN_RANGE(int64_t, uint64_t(Bond::BOND_LONG_MAX), true);
	ASSERT_IN_RANGE(int64_t, uint64_t(Bond::BOND_LONG_MAX) + 1, false);
	ASSERT_IN_RANGE(int64_t, Bond::BOND_LONG_MIN, true);
	ASSERT_IN_RANGE(uint64_t, int64_t(-1), false);
	ASSERT_IN_RANGE(uint64_t, Bond::BOND_LONG_MAX, true);
	ASSERT_IN_RANGE(uint64_t, int32_t(-1), false);
	ASSERT_IN_RANGE(uint64_t, Bond::BOND_ULONG_MAX, true);

	// Floating point to integral.
	ASSERT_IN_RANGE(int8_t, 127.0f, true);
	ASSERT_IN_RANGE(int8_t, 128.0f, false);
	ASSERT_IN_RANGE(int8_t, -128.0f, true);
	ASSERT_IN_RANGE(int8_t, -129.0f, false);
	ASSERT_IN_RANGE(int8_t, 0.5f, false);
	ASSERT_IN_RANGE(int8_t, -0.0f, true);
	ASSERT_IN_RANGE(int8_t, FLOAT_NAN, false);
	ASSERT_IN_RANGE(int8_t, FLOAT_INF, false);
	ASSERT_IN_RANGE(int8_t, -FLOAT_INF, false);
	ASSERT_IN_RANGE(uint8_t, -1.0, false);
	ASSERT_IN_RANGE(uint8_t, -0.5, false);
	ASSERT_IN_RANGE(uint8_t, 255.0, true);
	ASSERT_IN_RANGE(uint8_t, 256.0, false);
	ASSERT_IN_RANGE(uint8_t, std::numeric_limits<double>::denorm_min(), false);
	ASSERT_IN_RANGE(int32_t, 2147483520.0f, true);
	ASSERT_IN_RANGE(int32_t, 2147483648.0f, false);
	ASSERT_IN_RANGE(int32_t, -2147483648.0f, true);
	ASSERT_IN_RANGE(int32_t, 2147483647.0, true);
	ASSERT_IN_RANGE(int32_t, 2147483648.0, false);
	ASSERT_IN_RANGE(int32_t, -2147483649.0, false);
	ASSERT_IN_RANGE(uint32_t, 4294967040.0f, true);
	ASSERT_IN_RANGE(uint32_t, 4294967296.0f, false);
	ASSERT_IN_RANGE(uint32_t, 4294967295.0, true);
	ASSERT_IN_RANGE(uint32_t, 4294967296.0, false);
	ASSERT_IN_RANGE(int64_t, 9223372036854774784.0, true);
	ASSERT_IN_RANGE(int64_t, 9223372036854775808.0, false);
	ASSERT_IN_RANGE(int64_t, -9223372036854775808.0, true);
	ASSERT_IN_RANGE(uint64_t, 18446744073709549568.0, true);
	ASSERT_IN_RANGE(uint64_t, 18446744073709551616.0, false);
	ASSERT_IN_RANGE(uint64_t, 1.0e300, false);
	ASSERT_IN_RANGE(uint64_t, DOUBLE_NAN, false);

	// Integral to floating point.
	ASSERT_IN_RANGE(float, int32_t(16777216), true);
	ASSERT_IN_RANGE(float, int32_t(16777217), false);
	ASSERT_IN_RANGE(float, Bond::BOND_INT_MIN, true);
	ASSERT_IN_RANGE(float, Bond::BOND_INT_MAX, false);
	ASSERT_IN_RANGE(float, uint32_t(0xFFFFFF00), true);
	ASSERT_IN_RANGE(float, Bond::BOND_UINT_MAX, false);
	ASSERT_IN_RANGE(float, Bond::BOND_LONG_MIN, true);
	ASSERT_IN_RANGE(float, Bond::BOND_LONG_MAX, false);
	ASSERT_IN_RANGE(float, uint64_t(1) << 63, true);
	ASSERT_IN_RANGE(float, Bond::BOND_ULONG_MAX, false);
	ASSERT_IN_RANGE(double, int64_t(1) << 53, true);
	ASSERT_IN_RANGE(double, (int64_t(1) << 53) + 1, false);
	ASSERT_IN_RANGE(double, Bond::BOND_LONG_MIN, true);
	ASSERT_IN_RANGE(double, Bond::BOND_LONG_MAX, false);
	ASSERT_IN_RANGE(double, uint64_t(0xFFFFFFFFFFFFF800), true);
	ASSERT_IN_RANGE(double, Bond::BOND_ULONG_MAX, false);
	ASSERT_IN_RANGE(double, uint64_t(0), true);

	// Floating point to floating point.
	ASSERT_IN_RANGE(float, 0.5, true);
	ASSERT_IN_RANGE(float, 0.1, false);
	ASSERT_IN_RANGE(float, 1.0e300, false);
	ASSERT_IN_RANGE(float, double(std::numeric_limits<float>::max()), true);
	ASSERT_IN_RANGE(float, -double(std::numeric_limits<float>::max()), true);
	ASSERT_IN_RANGE(float, double(std::numeric_limits<float>::denorm_min()), true);
	ASSERT_IN_RANGE(float, std::numeric_limits<double>::denorm_min(), false);
	ASSERT_IN_RANGE(float, DOUBLE_NAN, false);
	ASSERT_IN_RANGE(float, DOUBLE_INF, false);
	ASSERT_IN_RANGE(double, 0.1f, true);
}

#undef ASSERT_IN_RANGE


// "util_Café_Temp.bin", as escaped UTF-8 bytes so that editors and git cannot alter them.
const char *const UTF8_TEMP_FILE_NAME = "util_Caf\xC3\xA9_Temp.bin";
#if defined(_WIN32)
const wchar_t *const WIDE_TEMP_FILE_NAME = L"util_Café_Temp.bin";
#endif


// Removes the temporary file before and after a test, whether or not the test passes.
class Utf8TempFileGuard
{
public:
	Utf8TempFileGuard() { Remove(); }
	~Utf8TempFileGuard() { Remove(); }

private:
	static void Remove()
	{
#if defined(_WIN32)
		_wremove(WIDE_TEMP_FILE_NAME);
#else
		remove(UTF8_TEMP_FILE_NAME);
#endif
	}
};


DEFINE_TEST(StdioUtf8FileName)
{
	Utf8TempFileGuard tempFileGuard;
	const uint8_t CONTENT[] = {'B', 'o', 'n', 'd'};
	const size_t CONTENT_SIZE = sizeof(CONTENT);

	{
		Bond::StdioOutputStream outputStream(UTF8_TEMP_FILE_NAME);
		outputStream.Write(CONTENT, CONTENT_SIZE);
	}

	{
		Bond::StdioInputStream inputStream(UTF8_TEMP_FILE_NAME);
		uint8_t buffer[CONTENT_SIZE + 1];
		const size_t numRead = inputStream.Read(buffer, sizeof(buffer));
		ASSERT_FORMAT(numRead == CONTENT_SIZE, "Expected %u bytes, but read %u.", unsigned(CONTENT_SIZE), unsigned(numRead));
		ASSERT_MESSAGE(memcmp(buffer, CONTENT, CONTENT_SIZE) == 0, "File content does not match what was written.");
	}

#if defined(_WIN32)
	// The UTF-8 name must reach the file system as U+00E9, not as ANSI mojibake.
#if defined(_MSC_VER)
	FILE *wideFile = nullptr;
	_wfopen_s(&wideFile, WIDE_TEMP_FILE_NAME, L"rb");
#else
	FILE *wideFile = _wfopen(WIDE_TEMP_FILE_NAME, L"rb");
#endif
	ASSERT_MESSAGE(wideFile != nullptr, "File was not created under its UTF-16 name.");
	if (wideFile != nullptr)
	{
		fclose(wideFile);
	}

	// A name that is not valid UTF-8 fails to open rather than being reinterpreted.
	Bond::StdioFileHandle invalidHandle("util_\xFF_Temp.bin", "wb");
	ASSERT_MESSAGE(!invalidHandle.IsBound(), "Opened a file with an invalid UTF-8 name.");

	// A name whose terminating null does not fit in BOND_MAX_PATH_LENGTH fails to open.
	char longName[BOND_MAX_PATH_LENGTH + 1];
	memset(longName, 'a', BOND_MAX_PATH_LENGTH);
	longName[BOND_MAX_PATH_LENGTH] = '\0';
	Bond::StdioFileHandle longHandle(longName, "rb");
	ASSERT_MESSAGE(!longHandle.IsBound(), "Opened a file whose name exceeds BOND_MAX_PATH_LENGTH.");
#endif
}


static_assert(sizeof(Bond::Stream::pos_t) == 8, "Stream positions must be 64-bit on every platform.");
static_assert(sizeof(Bond::Stream::off_t) == 8, "Stream offsets must be 64-bit on every platform.");


// Seeks beyond the range of 32 bits. Nothing is written there, so the file does not grow.
void AssertLargePositions(Bond::Stream &stream, Bond::Stream::pos_t expectedEnd)
{
	const Bond::Stream::pos_t LARGE_POSITION = 5000000000;
	stream.SetPosition(LARGE_POSITION);
	ASSERT_FORMAT(stream.GetPosition() == LARGE_POSITION, "Unexpected position after SetPosition: %" BOND_PRId64 ".", stream.GetPosition());
	stream.AddOffset(-1);
	ASSERT_FORMAT(stream.GetPosition() == (LARGE_POSITION - 1), "Unexpected position after AddOffset: %" BOND_PRId64 ".", stream.GetPosition());
	ASSERT_FORMAT(stream.GetEndPosition() == expectedEnd, "Unexpected end position: %" BOND_PRId64 ".", stream.GetEndPosition());
	ASSERT_FORMAT(stream.GetPosition() == (LARGE_POSITION - 1), "GetEndPosition changed the position to %" BOND_PRId64 ".", stream.GetPosition());
	stream.SetPositionFromEnd(LARGE_POSITION);
	ASSERT_FORMAT(stream.GetPosition() == (expectedEnd + LARGE_POSITION), "Unexpected position after SetPositionFromEnd: %" BOND_PRId64 ".", stream.GetPosition());
}


DEFINE_TEST(StdioLargePositions)
{
	Utf8TempFileGuard tempFileGuard;

	{
		Bond::StdioOutputStream outputStream(UTF8_TEMP_FILE_NAME);
		outputStream.Print("abc");
		AssertLargePositions(outputStream, 3);
	}

	{
		Bond::StdioInputStream inputStream(UTF8_TEMP_FILE_NAME);
		AssertLargePositions(inputStream, 3);
	}
}


DEFINE_TEST(StdioStreamFactoryLongPath)
{
	Bond::DefaultAllocator allocator;
	Bond::StdioStreamFactory factory(allocator, nullptr, nullptr, false);

	// The full path, with its terminating null, is one byte too long, so it must not be
	// truncated to a shorter name and opened.
	char longName[BOND_MAX_PATH_LENGTH + 1];
	memset(longName, 'a', BOND_MAX_PATH_LENGTH);
	longName[BOND_MAX_PATH_LENGTH] = '\0';
	Bond::InputStreamHandle stream = factory.CreateInputStream(longName);
	ASSERT_MESSAGE(!stream, "Opened a path that exceeds BOND_MAX_PATH_LENGTH.");
}


DEFINE_TEST(MemoryStreams)
{
	// SetPositionFromEnd moves to the end position plus the offset, as fseek with SEEK_END does.
	const char INPUT[] = "abcdefg";
	Bond::MemoryInputStream inputStream(INPUT, Bond::Stream::pos_t(sizeof(INPUT) - 1));
	inputStream.SetPositionFromEnd(-2);
	ASSERT_FORMAT(inputStream.GetPosition() == 5, "Expected input position 5, but was %" BOND_PRId64 ".", inputStream.GetPosition());
	ASSERT_MESSAGE(inputStream.Read() == 'f', "Expected to read 'f' two bytes before the end.");
	inputStream.SetPositionFromEnd(1);
	ASSERT_FORMAT(inputStream.GetPosition() == 7, "Expected input position to clamp to 7, but was %" BOND_PRId64 ".", inputStream.GetPosition());

	// Formatted output advances the end position, as unformatted output does.
	char buffer[16];
	Bond::MemoryOutputStream outputStream(buffer, Bond::Stream::pos_t(sizeof(buffer)));
	outputStream.Print("abc");
	ASSERT_FORMAT(outputStream.GetEndPosition() == 3, "Expected end position 3 after Print, but was %" BOND_PRId64 ".", outputStream.GetEndPosition());
	outputStream.SetPositionFromEnd(-1);
	ASSERT_FORMAT(outputStream.GetPosition() == 2, "Expected output position 2, but was %" BOND_PRId64 ".", outputStream.GetPosition());

	// Positions beyond the range of 32 bits are clamped rather than wrapped.
	const Bond::Stream::pos_t LARGE_POSITION = (Bond::Stream::pos_t(1) << 32) + 1;
	inputStream.SetPosition(LARGE_POSITION);
	ASSERT_FORMAT(inputStream.GetPosition() == 7, "Expected input position to clamp to 7, but was %" BOND_PRId64 ".", inputStream.GetPosition());
	inputStream.AddOffset(-LARGE_POSITION);
	ASSERT_FORMAT(inputStream.GetPosition() == 0, "Expected input position to clamp to 0, but was %" BOND_PRId64 ".", inputStream.GetPosition());
	outputStream.SetPosition(LARGE_POSITION);
	ASSERT_FORMAT(outputStream.GetPosition() == 16, "Expected output position to clamp to 16, but was %" BOND_PRId64 ".", outputStream.GetPosition());
}


// Scans text that is followed by characters that would match if they were read.
struct TextScanner
{
	explicit TextScanner(const char *text): mBuffer(), mStream(mBuffer, Bond::Stream::pos_t(strlen(text)))
	{
		memset(mBuffer, '7', sizeof(mBuffer));
		memcpy(mBuffer, text, strlen(text));
	}

	char mBuffer[1024];
	Bond::MemoryInputStream mStream;
};


DEFINE_TEST(MemoryStreamScan)
{
	using namespace Bond;

	{
		TextScanner scanner(" -12 34 ff 17 0x1F 010 5");
		int d = 0;
		unsigned int u = 0;
		unsigned int x = 0;
		unsigned int o = 0;
		int i1 = 0;
		int i2 = 0;
		int i3 = 0;
		int n = 0;
		scanner.mStream.Scan("%d%u%x%o%i%i%i%n", &d, &u, &x, &o, &i1, &i2, &i3, &n);
		ASSERT_FORMAT((d == -12) && (u == 34) && (x == 255) && (o == 15) && (i1 == 31) && (i2 == 8) && (i3 == 5) && (n == 24),
			"Unexpected values: %d %u %u %u %d %d %d %d.", d, u, x, o, i1, i2, i3, n);
	}

	{
		// The macros expand to different length modifiers on different platforms.
		TextScanner scanner("-2147483648 4294967295 -9223372036854775808 18446744073709551615 -1 -2 -3");
		int32_t i32 = 0;
		uint32_t u32 = 0;
		int64_t i64 = 0;
		uint64_t u64 = 0;
		signed char c = 0;
		short s = 0;
		long l = 0;
		scanner.mStream.Scan("%" BOND_SCNd32 "%" BOND_SCNu32 "%" BOND_SCNd64 "%" BOND_SCNu64 "%hhd%hd%ld", &i32, &u32, &i64, &u64, &c, &s, &l);
		ASSERT_MESSAGE((i32 == BOND_INT_MIN) && (u32 == 4294967295u) && (i64 == BOND_LONG_MIN) && (u64 == BOND_ULONG_MAX), "Unexpected fixed size values.");
		ASSERT_FORMAT((c == -1) && (s == -2) && (l == -3), "Unexpected values: %d %d %ld.", int(c), int(s), l);
	}

	{
		TextScanner scanner("1.5 -2.5e2 x");
		float f = 0.0f;
		double lf = 0.0;
		double unchanged = 99.0;
		scanner.mStream.Scan("%f %lf %lf", &f, &lf, &unchanged);
		ASSERT_FORMAT((f == 1.5f) && (lf == -250.0) && (unchanged == 99.0), "Unexpected values: %f %f %f.", double(f), lf, unchanged);
		ASSERT_FORMAT(scanner.mStream.Read() == 'x', "%s", "Expected the mismatched character to be left in the stream.");
	}

	{
		// Widths limit numbers and strings, and strings can end at the end of the stream.
		TextScanner scanner("12345abcdef gh");
		int a = 0;
		int b = 0;
		char s1[4] = "";
		char s2[8] = "";
		char s3[8] = "";
		scanner.mStream.Scan("%2d%3d%3s%7s%7s", &a, &b, s1, s2, s3);
		ASSERT_FORMAT((a == 12) && (b == 345), "Unexpected values: %d %d.", a, b);
		ASSERT_FORMAT((strcmp(s1, "abc") == 0) && (strcmp(s2, "def") == 0) && (strcmp(s3, "gh") == 0), "Unexpected strings: %s %s %s.", s1, s2, s3);
	}

	{
		// Characters are not terminated and whitespace is only skipped when the format says so.
		TextScanner scanner(" a  bcd");
		char c1 = '\0';
		char c2 = '\0';
		char c3[4] = "xyz";
		scanner.mStream.Scan("%c%*c %c%2c", &c1, &c2, c3);
		ASSERT_FORMAT((c1 == ' ') && (c2 == 'b') && (strcmp(c3, "cdz") == 0), "Unexpected characters: '%c' '%c' '%s'.", c1, c2, c3);
	}

	{
		// Suppressed conversions take no argument, and literals must match.
		TextScanner scanner("7,skip:50% end");
		int percent = 0;
		int n = -1;
		scanner.mStream.Scan("%*d,%*4s:%d%% en%n!%n", &percent, &n, &percent);
		ASSERT_FORMAT((percent == 50) && (n == 13), "Unexpected values: %d %d.", percent, n);
		ASSERT_FORMAT(scanner.mStream.GetPosition() == 13, "Unexpected position: %" BOND_PRId64 ".", scanner.mStream.GetPosition());
	}

	{
		// A width of 0 matches nothing, so nothing is written.
		TextScanner scanner("abc");
		char s[4] = "xyz";
		scanner.mStream.Scan("%0s", s);
		ASSERT_FORMAT((strcmp(s, "xyz") == 0) && (scanner.mStream.GetPosition() == 0), "Expected no change, but was \"%s\".", s);
	}

	{
		// Long numbers are read in pieces rather than overflowing the internal buffer.
		char text[601];
		memset(text, '0', 600);
		text[600] = '\0';
		TextScanner scanner(text);
		int value = 99;
		scanner.mStream.Scan("%d", &value);
		ASSERT_FORMAT((value == 0) && (scanner.mStream.GetPosition() == 511), "Unexpected value %d.", value);
	}

	const char *const UNSUPPORTED[] = {"%[a-z]", "%p", "%ls", "%Lf", "%hf", "%", "%5", "%l", "%y"};
	for (const char *format: UNSUPPORTED)
	{
		TextScanner scanner("abc");
		char dest[16];
		bool thrown = false;
		try
		{
			scanner.mStream.Scan(format, dest);
		}
		catch (const Exception &e)
		{
			thrown = e.GetCode() == Exception::API_MISUSE;
		}
		ASSERT_FORMAT(thrown, "Expected the format \"%s\" to be rejected.", format);
	}
}


DEFINE_TEST(MathAndConstants)
{
	ASSERT_MESSAGE(!Bond::IsPowerOfTwo(0u), "Expected 0 not to be a power of two.");
	ASSERT_MESSAGE(Bond::IsPowerOfTwo(1u), "Expected 1 to be a power of two.");
	ASSERT_MESSAGE(!Bond::IsPowerOfTwo(6u), "Expected 6 not to be a power of two.");
	ASSERT_MESSAGE(Bond::IsPowerOfTwo(8u), "Expected 8 to be a power of two.");

	// A long constant that does not fit in an int must not be reported as negative.
	Bond::Token longToken("0x80000000L", Bond::Token::CONST_LONG);
	longToken.SetLongValue(int64_t(0x80000000));
	ASSERT_MESSAGE(!Bond::IsNegativeIntegerConstant(longToken), "Expected 0x80000000L not to be negative.");

	Bond::Token negativeLongToken("long", Bond::Token::CONST_LONG);
	negativeLongToken.SetLongValue(int64_t(-1));
	ASSERT_MESSAGE(Bond::IsNegativeIntegerConstant(negativeLongToken), "Expected -1L to be negative.");

	Bond::Token intToken("int", Bond::Token::CONST_INT);
	intToken.SetIntValue(-1);
	ASSERT_MESSAGE(Bond::IsNegativeIntegerConstant(intToken), "Expected -1 to be negative.");

	Bond::Token uintToken("uint", Bond::Token::CONST_UINT);
	uintToken.SetUIntValue(0xFFFFFFFFu);
	ASSERT_MESSAGE(!Bond::IsNegativeIntegerConstant(uintToken), "Expected an unsigned constant not to be negative.");
}


// An Allocator that reports every failure by returning null, which the Allocator contract permits.
class NullAllocator: public Bond::Allocator
{
public:
	virtual void *Allocate(size_t) override { return nullptr; }
	virtual void *AllocateAligned(size_t, size_t) override { return nullptr; }
	virtual void Free(void *) override {}
	virtual void FreeAligned(void *) override {}
};


template <typename Function>
bool ThrowsBadAlloc(Function function)
{
	try
	{
		function();
	}
	catch (const std::bad_alloc &)
	{
		return true;
	}
	return false;
}


DEFINE_TEST(AllocationFailures)
{
	// The typed helpers convert a null allocation to std::bad_alloc, so that callers such as
	// AllocObject never construct an object at a null address.
	NullAllocator nullAllocator;
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.Alloc<int32_t>(); }), "Alloc did not throw for a null allocation.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.Alloc<int32_t>(4); }), "Alloc did not throw for a null array allocation.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.AllocAligned<int32_t>(16); }), "AllocAligned did not throw for a null allocation.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.AllocAligned<int32_t>(4, 16); }), "AllocAligned did not throw for a null array allocation.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.AllocObject<int32_t>(7); }), "AllocObject did not throw for a null allocation.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { nullAllocator.AllocOwnedAlignedObject<int32_t>(16, 7); }), "AllocOwnedAlignedObject did not throw for a null allocation.");
	ASSERT_MESSAGE(nullAllocator.Alloc<int32_t>(0) == nullptr, "An empty allocation did not return null.");

	// Array sizes and the padding of aligned allocations must not overflow into small allocations.
	Bond::DefaultAllocator allocator;
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { allocator.Alloc<uint64_t>((Bond::BOND_SIZE_MAX / 4) + 1); }), "Alloc did not throw for an overflowing array size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { allocator.AllocAligned<uint64_t>((Bond::BOND_SIZE_MAX / 4) + 1, 16); }), "AllocAligned did not throw for an overflowing array size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { allocator.AllocateAligned(Bond::BOND_SIZE_MAX - 8, 64); }), "AllocateAligned did not throw for an overflowing padded size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { allocator.AllocateAligned(16, (size_t(1) << 31) + 1); }), "AllocateAligned did not throw for an excessive alignment.");
	ASSERT_FORMAT(allocator.GetNumOutstandingAllocations() == 0, "Leaked %d allocations.", allocator.GetNumOutstandingAllocations());
}


#define TEST_ITEMS                              \
  TEST_ITEM(JoinAndNormalizePath)               \
  TEST_ITEM(IsAbsolutePath)                     \
  TEST_ITEM(GetPathDirectory)                   \
  TEST_ITEM(IsExactlyRepresentable)             \
  TEST_ITEM(StdioUtf8FileName)                  \
  TEST_ITEM(StdioLargePositions)                \
  TEST_ITEM(StdioStreamFactoryLongPath)         \
  TEST_ITEM(MemoryStreams)                      \
  TEST_ITEM(MemoryStreamScan)                   \
  TEST_ITEM(MathAndConstants)                   \
  TEST_ITEM(AllocationFailures)                 \

RUN_TESTS(Util, TEST_ITEMS)
