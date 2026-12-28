#include "framework/testvmframework.h"
#include "bond/api/libruntime.h"
#include "bond/systems/defaultallocator.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>

const char *const TEMP_FILE_NAME = "vm_LibIO_Temp.bin";
const char *const INPUT_FILE_NAME = "scripts/vm_Collector_Input.txt";
const char *const MISSING_FILE_NAME = "scripts/vm_LibIO_NoSuchFile.txt";


// Removes the temporary file before and after a test, whether or not the test passes.
class TempFileGuard
{
public:
	TempFileGuard() { remove(TEMP_FILE_NAME); }
	~TempFileGuard() { remove(TEMP_FILE_NAME); }
};


// RunVMTest always gives the VM a DefaultAllocator.
int32_t GetNumVMAllocations(Bond::VM &vm)
{
	return int32_t(static_cast<Bond::DefaultAllocator &>(vm.GetAllocator()).GetNumOutstandingAllocations());
}


void GetNumAllocations(Bond::StackFrame &frame)
{
	frame.SetReturnValue(GetNumVMAllocations(frame.GetVM()));
}


const Bond::NativeFunctionBinding ALLOCATION_COUNT_BINDING_FUNCTIONS[] =
{
	{"GetNumAllocations", GetNumAllocations, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection ALLOCATION_COUNT_BINDING_COLLECTION = {ALLOCATION_COUNT_BINDING_FUNCTIONS, 1};


// Calls a Bond function that takes a file name and asserts that it returns 0, then that all of the
// memory it allocated was released when it returned.
#define VALIDATE_RELEASED_ON_RETURN(functionName, fileName)                                    \
  {                                                                                            \
    const int32_t baseline = GetNumVMAllocations(vm);                                          \
    VALIDATE_FUNCTION_CALL(int32_t, functionName, int32_t(0), (fileName));                     \
    ASSERT_FORMAT(GetNumVMAllocations(vm) == baseline, "%s did not release its allocations.", functionName); \
  }


template <typename T>
bool IsAligned(T *ptr, size_t alignment)
{
	return (reinterpret_cast<uintptr_t>(ptr) % alignment) == 0;
}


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


DEFINE_VM_TEST(Math, "scripts/sanalyzer_IncludeLibraries.bond")
{
	using namespace Bond;

	const double PI = 3.14159265358979323846;
	const double TWO_PI = PI * 2.0;
	const double HALF_PI = PI / 2.0;
	const double THIRD_PI = PI / 3.0;
	const double SIXTH_PI = PI / 6.0;

	//const float PI_F = float(3.14159265358979323846);
	const float TWO_PI_F = float(PI * 2.0);
	const float HALF_PI_F = float(PI / 2.0);
	const float THIRD_PI_F = float(PI / 3.0);
	const float SIXTH_PI_F = float(PI / 6.0);

	VALIDATE_FUNCTION_CALL(double, "Bond.SinD", 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(double, "Bond.SinD", 1.0, HALF_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.SinD", 0.5, SIXTH_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.SinD", -1.0, -HALF_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.SinD", -0.5, TWO_PI - SIXTH_PI);

	VALIDATE_FUNCTION_CALL(float, "Bond.SinF", 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(float, "Bond.SinF", 1.0f, HALF_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.SinF", 0.5f, SIXTH_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.SinF", -1.0f, -HALF_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.SinF", -0.5f, TWO_PI_F - SIXTH_PI_F);

	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", 1.0, 0.0);
	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", 0.0, HALF_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", 0.5, THIRD_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", 0.0, -HALF_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", 0.5, TWO_PI - THIRD_PI);
	VALIDATE_FUNCTION_CALL(double, "Bond.CosD", -0.5, HALF_PI + SIXTH_PI);

	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", 1.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", 0.0f, HALF_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", 0.5f, THIRD_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", 0.0f, -HALF_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", 0.5f, TWO_PI_F - THIRD_PI_F);
	VALIDATE_FUNCTION_CALL(float, "Bond.CosF", -0.5f, HALF_PI_F + SIXTH_PI_F);

	VALIDATE_FUNCTION_CALL(double, "Bond.CoshD", 1.0, 0.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.CoshF", 1.0f, 0.0f);

	VALIDATE_FUNCTION_CALL(double, "Bond.SqrtD", 4.0, 16.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.SqrtF", 4.0f, 16.0f);
	VALIDATE_FUNCTION_CALL(double, "Bond.CbrtD", -3.0, -27.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.CbrtF", -3.0f, -27.0f);
	VALIDATE_FUNCTION_CALL(double, "Bond.HypotD", 5.0, 3.0, 4.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.HypotF", 5.0f, 3.0f, 4.0f);

	VALIDATE_FUNCTION_CALL(double, "Bond.CeilD", 4.0, PI);
	VALIDATE_FUNCTION_CALL(float, "Bond.CeilF", 4.0f, float(PI));
	VALIDATE_FUNCTION_CALL(double, "Bond.FloorD", -2.0, -1.5);
	VALIDATE_FUNCTION_CALL(float, "Bond.FloorF", -2.0f, -1.5f);
	VALIDATE_FUNCTION_CALL(double, "Bond.TruncD", -1.0, -1.5);
	VALIDATE_FUNCTION_CALL(float, "Bond.TruncF", -1.0f, -1.5f);
	VALIDATE_FUNCTION_CALL(double, "Bond.RoundD", 3.0, 2.5);
	VALIDATE_FUNCTION_CALL(float, "Bond.RoundF", -3.0f, -2.5f);
	VALIDATE_FUNCTION_CALL(double, "Bond.RintD", 2.0, 2.5);
	VALIDATE_FUNCTION_CALL(float, "Bond.NearbyintF", 4.0f, 3.5f);

	VALIDATE_FUNCTION_CALL(double, "Bond.AbsD", 2.5, -2.5);
	VALIDATE_FUNCTION_CALL(float, "Bond.AbsF", 2.5f, -2.5f);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.AbsC", 7, int8_t(-7));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.AbsS", 7, int16_t(-7));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.AbsI", 7, int32_t(-7));
	VALIDATE_FUNCTION_CALL(int64_t, "Bond.AbsL", 7, int64_t(-7));

	VALIDATE_FUNCTION_CALL(double, "Bond.LdexpD", 12.0, 1.5, int32_t(3));
	VALIDATE_FUNCTION_CALL(float, "Bond.LdexpF", 12.0f, 1.5f, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IlogbD", 3, 12.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IlogbF", -1, 0.5f);
	VALIDATE_FUNCTION_CALL(int64_t, "Bond.LroundD", int64_t(-3), -2.5);
	VALIDATE_FUNCTION_CALL(int64_t, "Bond.LroundF", int64_t(3), 2.5f);

	int32_t exponent = 0;
	VALIDATE_FUNCTION_CALL(double, "Bond.FrexpD", 0.75, 12.0, &exponent);
	ASSERT_FORMAT(exponent == 4, "Expected exponent 4, but was %" BOND_PRId32 ".", exponent);
	VALIDATE_FUNCTION_CALL(float, "Bond.FrexpF", -0.5f, -0.25f, &exponent);
	ASSERT_FORMAT(exponent == -1, "Expected exponent -1, but was %" BOND_PRId32 ".", exponent);

	double integralD = 0.0;
	VALIDATE_FUNCTION_CALL(double, "Bond.ModfD", -0.25, -3.25, &integralD);
	ASSERT_FORMAT(integralD == -3.0, "Expected integral part -3, but was %f.", integralD);
	float integralF = 0.0f;
	VALIDATE_FUNCTION_CALL(float, "Bond.ModfF", 0.5f, 2.5f, &integralF);
	ASSERT_FORMAT(integralF == 2.0f, "Expected integral part 2, but was %f.", double(integralF));

	int32_t quotient = 0;
	VALIDATE_FUNCTION_CALL(double, "Bond.RemquoD", -1.0, 11.0, 4.0, &quotient);
	ASSERT_FORMAT((quotient & 7) == 3, "Expected quotient bits 3, but quotient was %" BOND_PRId32 ".", quotient);
	VALIDATE_FUNCTION_CALL(float, "Bond.RemquoF", 1.0f, 9.0f, 4.0f, &quotient);
	ASSERT_FORMAT((quotient & 7) == 2, "Expected quotient bits 2, but quotient was %" BOND_PRId32 ".", quotient);

	VALIDATE_FUNCTION_CALL(double, "Bond.FmodD", 1.5, 7.5, 2.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.FmodF", 1.5f, 7.5f, 2.0f);
	VALIDATE_FUNCTION_CALL(double, "Bond.CopySignD", -3.0, 3.0, -0.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.CopySignF", 3.0f, -3.0f, 1.0f);

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsNaND", int32_t(1), std::nan(""));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsNaND", int32_t(0), 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsInfF", int32_t(1), std::numeric_limits<float>::infinity());
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsFiniteD", int32_t(0), std::numeric_limits<double>::infinity());
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.SignBitD", int32_t(1), -0.0);

	VALIDATE_FUNCTION_CALL(double, "Bond.MinD", 1.0, 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.MaxF", 2.0f, 1.0f, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.MinI", -3, -3, 5);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.MaxI", 5, -3, 5);
	VALIDATE_FUNCTION_CALL(int64_t, "Bond.MinL", -3, int64_t(-3), int64_t(5));
	VALIDATE_FUNCTION_CALL(uint64_t, "Bond.MaxUL", uint64_t(5), uint64_t(3), uint64_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.MinUC", 3, uint8_t(3), uint8_t(200));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.MaxUS", 200, uint16_t(3), uint16_t(200));

	VALIDATE_FUNCTION_CALL(double, "Bond.ClampD", 1.0, 5.0, 0.0, 1.0);
	VALIDATE_FUNCTION_CALL(float, "Bond.ClampF", 0.5f, 0.5f, 0.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ClampI", 0, -5, 0, 10);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ClampS", 10, int16_t(15), int16_t(0), int16_t(10));
}


DEFINE_VM_TEST(Type, "scripts/sanalyzer_IncludeLibraries.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlnum", int32_t(isalnum('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlnum", int32_t(isalnum('4') != 0), int32_t('4'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlnum", int32_t(isalnum(' ') != 0), int32_t(' '));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlpha", int32_t(isalpha('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlpha", int32_t(isalpha('4') != 0), int32_t('4'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsCntrl", int32_t(iscntrl('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsCntrl", int32_t(iscntrl(0x07) != 0), int32_t(0x07));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsDigit", int32_t(isdigit('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsDigit", int32_t(isdigit('4') != 0), int32_t('4'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsGraph", int32_t(isgraph('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsGraph", int32_t(isgraph(' ') != 0), int32_t(' '));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsLower", int32_t(islower('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsLower", int32_t(islower('W') != 0), int32_t('W'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsLower", int32_t(islower('4') != 0), int32_t('4'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsPrint", int32_t(isprint('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsPrint", int32_t(isprint(0x07) != 0), int32_t(0x07));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsPunct", int32_t(ispunct('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsPunct", int32_t(ispunct('.') != 0), int32_t('.'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsSpace", int32_t(isspace('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsSpace", int32_t(isspace(' ') != 0), int32_t(' '));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsUpper", int32_t(isupper('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsUpper", int32_t(isupper('W') != 0), int32_t('W'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsUpper", int32_t(isupper('4') != 0), int32_t('4'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsXDigit", int32_t(isxdigit('w') != 0), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsXDigit", int32_t(isxdigit('a') != 0), int32_t('a'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToLower", int32_t(tolower('w')), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToLower", int32_t(tolower('W')), int32_t('W'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToLower", int32_t(tolower('4')), int32_t('4'));

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToUpper", int32_t(toupper('w')), int32_t('w'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToUpper", int32_t(toupper('W')), int32_t('W'));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToUpper", int32_t(toupper('4')), int32_t('4'));

	// Bond chars are signed, so the bytes of a UTF-8 character such as "\xC3\xA9" are negative.
	// Non-ASCII values are never classified, and are returned unchanged by the case conversions.
	const int32_t UTF8_LEAD = int32_t(int8_t(0xC3));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlnum", int32_t(0), UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlpha", int32_t(0), UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsCntrl", int32_t(0), UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsPrint", int32_t(0), UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsSpace", int32_t(0), UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlpha", int32_t(0), int32_t(0xC3));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.IsAlpha", int32_t(0), int32_t(0x10000));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToLower", UTF8_LEAD, UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToUpper", UTF8_LEAD, UTF8_LEAD);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.ToUpper", int32_t(0xE9), int32_t(0xE9));
}


DEFINE_VM_TEST(Debug, "scripts/vm_LibDebug.bond")
{
	using namespace Bond;
	using namespace TestFramework;

	// The tests are not normally run under a debugger, in which case Break must return without
	// trapping. Under a debugger, the script does not call Break, so the run is not interrupted.
	int32_t attached = -1;
	vm.CallFunction("Bond.Debug.IsDebuggerPresent", &attached);
	ASSERT_MESSAGE((attached == 0) || (attached == 1), "Bond.Debug.IsDebuggerPresent returned a non-bool value.");
	VALIDATE_FUNCTION_CALL(int32_t, "BreakWithoutDebugger", int32_t(1 - attached));

	int32_t result = 0;
	const char *const NULL_STRING = nullptr;
	VALIDATE_FUNCTION_CALL(int32_t, "CheckPositive", int32_t(3), int32_t(3));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, "Assertion failed: 100% positive\nvoid Bond.Debug.Assert(false, ",
		vm.CallFunction("CheckPositive", &result, int32_t(-3)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, "Assertion failed.\n", vm.CallFunction("AssertWithoutMessage", &result));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, "50% %s done\nvoid Bond.Debug.Fail(",
		vm.CallFunction("FailWithMessage", &result, "50% %s done"));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, "Script failed.\n", vm.CallFunction("FailWithMessage", &result, NULL_STRING));

	VALIDATE_FUNCTION_CALL(int32_t, "PrintStack", int32_t(7), int32_t(7));
	const char *const stack = static_cast<const CapturedOutputStream *>(vm.GetStdErr().GetStream())->GetBuffer();
	ASSERT_FORMAT(strncmp(stack, "void Bond.Debug.PrintCallStack()\nint PrintStack(7) @ pc ", 56) == 0, "Unexpected call stack: %s", stack);
}


DEFINE_VM_TEST(Collector, "scripts/vm_Collector.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "RunCollectorTest", int32_t(1));
}


DEFINE_VM_TEST(String, "scripts/sanalyzer_IncludeLibraries.bond")
{
	using namespace Bond;

	const char *const NULL_STRING = nullptr;
	const int32_t SUCCESS = 1;
	const int32_t FAILURE = 0;

	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlen", uint32_t(0), "");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlen", uint32_t(1), "a");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlen", uint32_t(11), "Hello World");

	// The magnitude of the result of Strcmp is implementation defined.
	const auto strcmpResult = [&vm](const char *str1, const char *str2)
	{
		int32_t result = 0;
		vm.CallFunction("Bond.Strcmp", &result, str1, str2);
		return result;
	};
	ASSERT_MESSAGE(strcmpResult("abc", "abd") < 0, "Expected \"abc\" < \"abd\".");
	ASSERT_MESSAGE(strcmpResult("abd", "abc") > 0, "Expected \"abd\" > \"abc\".");
	ASSERT_MESSAGE(strcmpResult("abc", "abc") == 0, "Expected \"abc\" == \"abc\".");
	ASSERT_MESSAGE(strcmpResult("", "") == 0, "Expected \"\" == \"\".");
	ASSERT_MESSAGE(strcmpResult("ab", "abc") < 0, "Expected \"ab\" < \"abc\".");
	ASSERT_MESSAGE(strcmpResult("abc", "ab") > 0, "Expected \"abc\" > \"ab\".");

	const auto strncmpResult = [&vm](const char *str1, const char *str2, uint32_t maxLength)
	{
		int32_t result = 0;
		vm.CallFunction("Bond.Strncmp", &result, str1, str2, maxLength);
		return result;
	};
	ASSERT_MESSAGE(strncmpResult("abc", "abd", 2) == 0, "Expected the first 2 bytes to be equal.");
	ASSERT_MESSAGE(strncmpResult("abc", "abd", 3) < 0, "Expected \"abc\" < \"abd\".");
	ASSERT_MESSAGE(strncmpResult("ab", "abc", 9) < 0, "Expected \"ab\" < \"abc\".");
	ASSERT_MESSAGE(strncmpResult("a", "b", 0) == 0, "Expected empty prefixes to be equal.");

	// The rest of the buffer must be left alone, so check all of it.
	const auto validateCopy = [&vm](const char *function, const char *initial, const char *src, uint32_t bufferSize, uint32_t expectedLength, const char *expected)
	{
		char buffer[8];
		char expectedBuffer[8];
		memset(buffer, '#', sizeof(buffer));
		memset(expectedBuffer, '#', sizeof(expectedBuffer));
		memcpy(buffer, initial, strlen(initial) + 1);
		memcpy(expectedBuffer, initial, strlen(initial) + 1);
		memcpy(expectedBuffer, expected, strlen(expected) + 1);
		uint32_t length = 99;
		vm.CallFunction(function, &length, static_cast<char *>(buffer), src, bufferSize);
		ASSERT_FORMAT(length == expectedLength, "%s: Expected length %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", function, expectedLength, length);
		ASSERT_FORMAT(memcmp(buffer, expectedBuffer, sizeof(buffer)) == 0, "%s: Expected \"%s\", but was \"%.8s\".", function, expected, buffer);
	};
	validateCopy("Bond.Strlcpy", "", "abc", 8, 3, "abc");
	validateCopy("Bond.Strlcpy", "", "abc", 4, 3, "abc");
	validateCopy("Bond.Strlcpy", "", "abc", 3, 3, "ab");
	validateCopy("Bond.Strlcpy", "xyz", "abc", 1, 3, "");
	validateCopy("Bond.Strlcpy", "xyz", "abc", 0, 3, "xyz");
	validateCopy("Bond.Strlcpy", "xyz", "", 8, 0, "");
	validateCopy("Bond.Strlcat", "ab", "cd", 8, 4, "abcd");
	validateCopy("Bond.Strlcat", "ab", "cd", 5, 4, "abcd");
	validateCopy("Bond.Strlcat", "ab", "cd", 4, 4, "abc");
	validateCopy("Bond.Strlcat", "ab", "cd", 3, 4, "ab");
	validateCopy("Bond.Strlcat", "", "cd", 8, 2, "cd");
	validateCopy("Bond.Strlcat", "abcd", "ef", 2, 4, "abcd"); // Not terminated within the buffer.
	validateCopy("Bond.Strlcat", "ab", "cd", 0, 2, "ab");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlcpy", uint32_t(3), static_cast<char *>(nullptr), "abc", uint32_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlcat", uint32_t(3), static_cast<char *>(nullptr), "abc", uint32_t(0));

	const char *const HAYSTACK = "abcabc";
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strchr", HAYSTACK + 1, HAYSTACK, int8_t('b'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strchr", HAYSTACK + 6, HAYSTACK, int8_t('\0'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strchr", NULL_STRING, HAYSTACK, int8_t('d'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strrchr", HAYSTACK + 4, HAYSTACK, int8_t('b'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strrchr", HAYSTACK + 6, HAYSTACK, int8_t('\0'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strrchr", NULL_STRING, HAYSTACK, int8_t('d'));
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strstr", HAYSTACK + 2, HAYSTACK, "cab");
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strstr", HAYSTACK, HAYSTACK, "");
	VALIDATE_FUNCTION_CALL(const char *, "Bond.Strstr", NULL_STRING, HAYSTACK, "cb");

	// Strlen counts bytes, and Strcmp orders UTF-8 strings by code point.
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlen", uint32_t(5), "caf\xC3\xA9");
	ASSERT_MESSAGE(strcmpResult("\xC3\xA9", "\xE2\x82\xAC") < 0, "Expected U+00E9 < U+20AC.");

	// Each invalid sequence counts as one code point, as if replaced with U+FFFD. The truncated
	// sequence E2 82 is one maximal invalid subpart.
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(0), "");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(3), "abc");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(4), "caf\xC3\xA9");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(3), "a\xF0\x9F\x98\x80" "b");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(3), "a\xE2\x82" "b");
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Utf8Length", uint32_t(2), "\x80\x80");

	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", SUCCESS, "");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", SUCCESS, "caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80 \xF4\x8F\xBF\xBF");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", FAILURE, "\xC0\xAF");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", FAILURE, "\xED\xA0\x80");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", FAILURE, "\xF4\x90\x80\x80");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", FAILURE, "a\xE2\x82");
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Utf8IsValid", FAILURE, "\xFF");

	const auto validateDecode = [&vm](const char *str, uint32_t expectedLength, uint32_t expectedCodePoint)
	{
		uint32_t length = 99;
		uint32_t codePoint = 0;
		vm.CallFunction("Bond.Utf8Decode", &length, str, &codePoint);
		ASSERT_FORMAT((length == expectedLength) && (codePoint == expectedCodePoint),
			"Expected length %" BOND_PRIu32 " and U+%04" BOND_PRIX32 ", but was %" BOND_PRIu32 " and U+%04" BOND_PRIX32 ".",
			expectedLength, expectedCodePoint, length, codePoint);
	};
	validateDecode("A", 1, 0x41);
	validateDecode("\xC3\xA9z", 2, 0xE9);
	validateDecode("\xE2\x82\xAC", 3, 0x20AC);
	validateDecode("\xF0\x9F\x98\x80", 4, 0x1F600);
	validateDecode("\xE2\x82" "A", 2, 0xFFFD);
	validateDecode("\xC0\xAF", 1, 0xFFFD);
	validateDecode("\xED\xA0\x80", 1, 0xFFFD);

	uint32_t decodeLength = 99;
	uint32_t codePoint = 1234;
	vm.CallFunction("Bond.Utf8Decode", &decodeLength, "", &codePoint);
	ASSERT_FORMAT((decodeLength == 0) && (codePoint == 1234), "Expected 0 at the end of the string, but was %" BOND_PRIu32 ".", decodeLength);
	vm.CallFunction("Bond.Utf8Decode", &decodeLength, "\xC3\xA9", static_cast<uint32_t *>(nullptr));
	ASSERT_FORMAT(decodeLength == 2, "Expected 2 with a null code point, but was %" BOND_PRIu32 ".", decodeLength);

	const auto validateEncode = [&vm](uint32_t cp, const char *expected)
	{
		char buffer[5] = {0, 0, 0, 0, 0};
		uint32_t length = 99;
		vm.CallFunction("Bond.Utf8Encode", &length, cp, static_cast<char *>(buffer));
		const size_t expectedLength = strlen(expected);
		ASSERT_FORMAT((length == expectedLength) && (memcmp(buffer, expected, expectedLength) == 0) && (buffer[length] == '\0'),
			"Expected %d bytes for U+%04" BOND_PRIX32 ", but was %" BOND_PRIu32 ".", int(expectedLength), cp, length);

		uint32_t nullBufferLength = 99;
		vm.CallFunction("Bond.Utf8Encode", &nullBufferLength, cp, static_cast<char *>(nullptr));
		ASSERT_FORMAT(nullBufferLength == expectedLength, "Expected %d bytes for U+%04" BOND_PRIX32 " with a null buffer, but was %" BOND_PRIu32 ".",
			int(expectedLength), cp, nullBufferLength);
	};
	validateEncode(0x41, "A");
	validateEncode(0xE9, "\xC3\xA9");
	validateEncode(0x20AC, "\xE2\x82\xAC");
	validateEncode(0x1F600, "\xF0\x9F\x98\x80");
	validateEncode(0x10FFFF, "\xF4\x8F\xBF\xBF");
	validateEncode(0xD800, "");
	validateEncode(0x110000, "");

	int32_t intResult = -1;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", SUCCESS, "42", &intResult);
	ASSERT_FORMAT(intResult == 42, "Expected 42, but was %" BOND_PRId32 ".", intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", SUCCESS, "-42", &intResult);
	ASSERT_FORMAT(intResult == -42, "Expected -42, but was %" BOND_PRId32 ".", intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", SUCCESS, "2147483647", &intResult);
	ASSERT_FORMAT(intResult == BOND_INT_MAX, "Expected INT_MAX, but was %" BOND_PRId32 ".", intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", SUCCESS, "-2147483648", &intResult);
	ASSERT_FORMAT(intResult == BOND_INT_MIN, "Expected INT_MIN, but was %" BOND_PRId32 ".", intResult);

	intResult = 99;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, "2147483648", &intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, "-2147483649", &intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, "", &intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, "abc", &intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, NULL_STRING, &intResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseInt", FAILURE, "42", static_cast<int32_t *>(nullptr));
	ASSERT_FORMAT(intResult == 99, "Expected result to be unchanged, but was %" BOND_PRId32 ".", intResult);

	int64_t longResult = -1;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", SUCCESS, "-42", &longResult);
	ASSERT_FORMAT(longResult == -42, "Expected -42, but was %" BOND_PRId64 ".", longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", SUCCESS, "9223372036854775807", &longResult);
	ASSERT_FORMAT(longResult == BOND_LONG_MAX, "Expected LONG_MAX, but was %" BOND_PRId64 ".", longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", SUCCESS, "-9223372036854775808", &longResult);
	ASSERT_FORMAT(longResult == BOND_LONG_MIN, "Expected LONG_MIN, but was %" BOND_PRId64 ".", longResult);

	longResult = 99;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, "9223372036854775808", &longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, "-9223372036854775809", &longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, "", &longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, "abc", &longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, NULL_STRING, &longResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseLong", FAILURE, "42", static_cast<int64_t *>(nullptr));
	ASSERT_FORMAT(longResult == 99, "Expected result to be unchanged, but was %" BOND_PRId64 ".", longResult);

	float floatResult = -1.0f;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseFloat", SUCCESS, "-1.5", &floatResult);
	ASSERT_FORMAT(floatResult == -1.5f, "Expected -1.5, but was %f.", double(floatResult));

	floatResult = 99.0f;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseFloat", FAILURE, "", &floatResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseFloat", FAILURE, "abc", &floatResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseFloat", FAILURE, NULL_STRING, &floatResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseFloat", FAILURE, "1.5", static_cast<float *>(nullptr));
	ASSERT_FORMAT(floatResult == 99.0f, "Expected result to be unchanged, but was %f.", double(floatResult));

	double doubleResult = -1.0;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseDouble", SUCCESS, "2.25", &doubleResult);
	ASSERT_FORMAT(doubleResult == 2.25, "Expected 2.25, but was %f.", doubleResult);

	doubleResult = 99.0;
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseDouble", FAILURE, "", &doubleResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseDouble", FAILURE, "abc", &doubleResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseDouble", FAILURE, NULL_STRING, &doubleResult);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.TryParseDouble", FAILURE, "1.5", static_cast<double *>(nullptr));
	ASSERT_FORMAT(doubleResult == 99.0, "Expected result to be unchanged, but was %f.", doubleResult);
}


DEFINE_VM_TEST_WITH_BINDING(MemoryRoundTrip, "scripts/vm_LibMemory.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "AllocateWriteReadFree", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CopyMemory", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "MoveSetCompare", int32_t(0));

	// A size that does not fit in a size_t is an error rather than being truncated.
	if (sizeof(size_t) < sizeof(uint64_t))
	{
		const char *const SIZE_ERROR = "Attempt to access a block of memory that is too large.";
		const uint64_t LARGE_SIZE = (uint64_t(1) << 32) + 1;
		char dest = 'd';
		char src = 's';
		void *destPointer = &dest;
		const void *srcPointer = &src;
		int32_t result = 0;
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SIZE_ERROR, vm.CallVoidFunction("Bond.Memcpy", destPointer, srcPointer, LARGE_SIZE));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SIZE_ERROR, vm.CallVoidFunction("Bond.Memmove", destPointer, srcPointer, LARGE_SIZE));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SIZE_ERROR, vm.CallVoidFunction("Bond.Memset", destPointer, int32_t(0), LARGE_SIZE));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SIZE_ERROR, vm.CallFunction("Bond.Memcmp", &result, srcPointer, srcPointer, LARGE_SIZE));
		ASSERT_MESSAGE(dest == 'd', "A failed operation changed the destination.");
	}
}


DEFINE_VM_TEST_WITH_BINDING(MemoryAligned, "scripts/vm_LibMemory.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	const int32_t baseline = GetNumVMAllocations(vm);

	const uint32_t ALIGNMENTS[] = {uint32_t(4), uint32_t(16), uint32_t(64), uint32_t(256), uint32_t(4096)};
	for (const uint32_t alignment: ALIGNMENTS)
	{
		void *ptr = nullptr;
		vm.CallFunction("Bond.AllocateAligned", &ptr, uint64_t(32), alignment);
		ASSERT_FORMAT(IsAligned(ptr, alignment), "Pointer %p is not aligned to %" BOND_PRIu32 ".", ptr, alignment);
		memset(ptr, 0xcd, 32);
		vm.CallVoidFunction("Bond.FreeAligned", ptr);
		ASSERT_MESSAGE(GetNumVMAllocations(vm) == baseline, "FreeAligned did not release the allocation.");
	}

	// Called from C++, these use the VM's outermost collector, which is released with the VM.
	Collector *collector = nullptr;
	vm.CallFunction("Bond.GetCollector", &collector);
	ASSERT_MESSAGE(collector != nullptr, "Expected a collector.");

	for (const uint32_t alignment: ALIGNMENTS)
	{
		void *ptr = nullptr;
		vm.CallFunction("Bond.AllocateAlignedCollected", &ptr, uint64_t(32), alignment);
		ASSERT_FORMAT(IsAligned(ptr, alignment), "Pointer %p is not aligned to %" BOND_PRIu32 ".", ptr, alignment);
		memset(ptr, 0xcd, 32);

		ptr = nullptr;
		vm.CallFunction("Bond.AllocateAlignedWithCollector", &ptr, collector, uint64_t(32), alignment);
		ASSERT_FORMAT(IsAligned(ptr, alignment), "Pointer %p is not aligned to %" BOND_PRIu32 ".", ptr, alignment);
		memset(ptr, 0xcd, 32);
	}

	// Collected memory follows a Collectable header, which must not reduce the alignment that the
	// allocator provides.
	const uint32_t defaultAlignment = uint32_t(alignof(std::max_align_t));
	void *ptr = nullptr;
	vm.CallFunction("Bond.AllocateCollected", &ptr, uint64_t(32));
	ASSERT_FORMAT(IsAligned(ptr, defaultAlignment), "Pointer %p is not aligned to %" BOND_PRIu32 ".", ptr, defaultAlignment);
	memset(ptr, 0xcd, 32);

	ptr = nullptr;
	vm.CallFunction("Bond.AllocateWithCollector", &ptr, collector, uint64_t(32));
	ASSERT_FORMAT(IsAligned(ptr, defaultAlignment), "Pointer %p is not aligned to %" BOND_PRIu32 ".", ptr, defaultAlignment);
	memset(ptr, 0xcd, 32);
}


DEFINE_VM_TEST_WITH_BINDING(MemorySizeOverflow, "scripts/vm_LibMemory.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	// Sizes that overflow once a header or alignment padding is added must fail with
	// std::bad_alloc rather than return a smaller block than requested.
	const int32_t baseline = GetNumVMAllocations(vm);
	const uint64_t HUGE_SIZE = BOND_ULONG_MAX - uint64_t(8);
	const uint32_t ALIGNMENT = uint32_t(16);
	Collector *const NULL_COLLECTOR = nullptr;
	void *ptr = nullptr;

	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.Allocate", &ptr, HUGE_SIZE); }),
		"Allocate did not throw for a huge size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.AllocateCollected", &ptr, HUGE_SIZE); }),
		"AllocateCollected did not throw for a huge size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.AllocateWithCollector", &ptr, NULL_COLLECTOR, HUGE_SIZE); }),
		"AllocateWithCollector did not throw for a huge size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.AllocateAligned", &ptr, HUGE_SIZE, ALIGNMENT); }),
		"AllocateAligned did not throw for a huge size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.AllocateAlignedCollected", &ptr, HUGE_SIZE, ALIGNMENT); }),
		"AllocateAlignedCollected did not throw for a huge size.");
	ASSERT_MESSAGE(ThrowsBadAlloc([&]() { vm.CallFunction("Bond.AllocateAlignedWithCollector", &ptr, NULL_COLLECTOR, HUGE_SIZE, ALIGNMENT); }),
		"AllocateAlignedWithCollector did not throw for a huge size.");
	ASSERT_MESSAGE(ptr == nullptr, "A failed allocation returned a pointer.");
	ASSERT_FORMAT(GetNumVMAllocations(vm) == baseline, "Failed allocations leaked %d allocations.", GetNumVMAllocations(vm) - baseline);

	// The VM is still usable after the exceptions.
	VALIDATE_FUNCTION_CALL(int32_t, "AllocateWriteReadFree", int32_t(1));
}


DEFINE_VM_TEST_WITH_BINDING(MemoryCollector, "scripts/vm_LibMemory.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	const char *const FUNCTIONS[] =
	{
		"AllocateCollectedHeldByFrame",
		"CollectorOutlivesCallee",
		"NullCollectorUsesCaller",
		"AlignedCollectedHeldByFrame"
	};

	for (const char *function: FUNCTIONS)
	{
		const int32_t baseline = GetNumVMAllocations(vm);
		VALIDATE_FUNCTION_CALL(int32_t, function, int32_t(1));
		ASSERT_FORMAT(GetNumVMAllocations(vm) == baseline, "%s did not release its allocations.", function);
	}
}


DEFINE_VM_TEST_WITH_BINDING(IOPrint, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	vm.CallVoidFunction("PrintText");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "abc def");

	vm.CallVoidFunction("PrintBools");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "10true false");

	vm.CallVoidFunction("PrintIntegers");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "-2147483648 4294967295 -9223372036854775808 18446744073709551615");

	vm.CallVoidFunction("PrintBases");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "ff 0xff 17 017 ff");

	vm.CallVoidFunction("PrintWidths");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "00042|42   |   42|   ab7");

	vm.CallVoidFunction("PrintFloats");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "1.5 0.25 1.500 1.50e+03 2.00");

	vm.CallVoidFunction("PrintBytes");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "wxyz");

	VALIDATE_FUNCTION_CALL(int32_t, "CheckFormatState", int32_t(0));
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), ".        ");

	vm.CallVoidFunction("PrintError");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdErr(), "err");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "");
}


DEFINE_VM_TEST_WITH_BINDING(IOMissingFile, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "MissingInputStream", int32_t(1), MISSING_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "MissingInputStreamCollected", int32_t(1), MISSING_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "MissingInputStreamWithCollector", int32_t(1), MISSING_FILE_NAME);
}


DEFINE_VM_TEST_WITH_BINDING(IOFile, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	TempFileGuard tempFileGuard;

	VALIDATE_FUNCTION_CALL(int32_t, "WriteFile", int32_t(0), TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "ReadFile", int32_t(0), TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "LargePositions", int32_t(0), TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "AppendToFile", int32_t(0), TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "TruncateFile", int32_t(0), TEMP_FILE_NAME);
}


DEFINE_VM_TEST_WITH_BINDING(IOCollectedStreams, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	TempFileGuard tempFileGuard;

	VALIDATE_RELEASED_ON_RETURN("InputCollected", INPUT_FILE_NAME);
	VALIDATE_RELEASED_ON_RETURN("InputWithCollector", INPUT_FILE_NAME);
	VALIDATE_RELEASED_ON_RETURN("InputWithNullCollector", INPUT_FILE_NAME);

	// Releasing a collected output stream must also close it, flushing what was written.
	VALIDATE_RELEASED_ON_RETURN("OutputCollected", TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "ReadFirstByte", int32_t('c'), TEMP_FILE_NAME);
	VALIDATE_RELEASED_ON_RETURN("OutputWithCollector", TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "ReadFirstByte", int32_t('w'), TEMP_FILE_NAME);
	VALIDATE_RELEASED_ON_RETURN("OutputWithNullCollector", TEMP_FILE_NAME);
	VALIDATE_FUNCTION_CALL(int32_t, "ReadFirstByte", int32_t('n'), TEMP_FILE_NAME);
}


DEFINE_VM_TEST_WITH_BINDING(IOMemoryStreams, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	const int32_t initialCount = GetNumVMAllocations(vm);
	VALIDATE_FUNCTION_CALL(int32_t, "FormatToMemory", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ScanMemory", int32_t(0));
	ASSERT_MESSAGE(GetNumVMAllocations(vm) == initialCount, "The memory streams were not freed.");

	VALIDATE_RELEASED_ON_RETURN("MemoryInputCollected", "abc");
	VALIDATE_RELEASED_ON_RETURN("MemoryOutputCollected", "abc");

	// Nothing past the given size is read, and the memory does not need to be null terminated.
	InputStreamAdaptor *stream = nullptr;
	const void *digits = "1234";
	vm.CallFunction("Bond.CreateMemoryInputStream", &stream, digits, uint64_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.InputStream.ScanI", int32_t(12), stream);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.InputStream.Get", int32_t(-1), stream);
	vm.CallVoidFunction("Bond.FreeInputStream", stream);

	const void *const NULL_POINTER = nullptr;
	vm.CallFunction("Bond.CreateMemoryInputStream", &stream, NULL_POINTER, uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.InputStream.ScanI", int32_t(0), stream);
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.InputStream.Get", int32_t(-1), stream);
	vm.CallVoidFunction("Bond.FreeInputStream", stream);
}


DEFINE_VM_TEST_WITH_BINDING(IOScanLine, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	TempFileGuard tempFileGuard;

	const char *const LINES = "ab\n\ncd\r\n12345678\n1234\n12345\nend";
	VALIDATE_FUNCTION_CALL(int32_t, "ScanLinesFromMemory", int32_t(0), LINES);
	VALIDATE_FUNCTION_CALL(int32_t, "WriteLines", int32_t(0), TEMP_FILE_NAME, LINES);
	VALIDATE_FUNCTION_CALL(int32_t, "ScanLinesFromFile", int32_t(0), TEMP_FILE_NAME);

	// The conversions of memory and file streams must agree.
	uint64_t ulongResult = 0;
	InputStreamAdaptor *stream = nullptr;
	VALIDATE_FUNCTION_CALL(int32_t, "WriteLines", int32_t(0), TEMP_FILE_NAME, "18446744073709551615 010");
	vm.CallFunction("Bond.CreateInputStream", &stream, TEMP_FILE_NAME);
	vm.CallFunction("Bond.InputStream.ScanUL", &ulongResult, stream);
	ASSERT_FORMAT(ulongResult == BOND_ULONG_MAX, "Expected ULONG_MAX, but was %" BOND_PRIu64 ".", ulongResult);
	vm.CallFunction("Bond.InputStream.ScanUL", &ulongResult, stream);
	ASSERT_FORMAT(ulongResult == 10, "Expected 10, but was %" BOND_PRIu64 ".", ulongResult);
	vm.CallVoidFunction("Bond.FreeInputStream", stream);
}


#if BOND_RUNTIME_CHECKS_ENABLED

const char *const NULL_STRING_ERROR = "Attempt to pass a null string.";
const char *const NULL_STRING_BUFFER_ERROR = "Attempt to write a string to a null buffer.";
const char *const NULL_MEMORY_ERROR = "Attempt to access memory using a null pointer.";
const char *const MEMORY_STREAM_ERROR = "Attempt to create a memory stream with an invalid buffer.";
const char *const NULL_STREAM_ERROR = "Attempt to use a null or closed stream.";
const char *const NULL_FACTORY_ERROR = "Attempt to open a stream without a stream factory.";
const char *const NULL_FILE_NAME_ERROR = "Attempt to open a stream with a null file name.";
const char *const SCAN_BUFFER_ERROR = "Attempt to scan into an invalid buffer.";
const char *const NULL_BYTES_ERROR = "Attempt to transfer bytes using a null pointer.";
const char *const FREE_STANDARD_STREAM_ERROR = "Attempt to free a standard stream.";

DEFINE_VM_TEST_WITH_BINDING(RuntimeValidation, "scripts/vm_LibIO.bond", &ALLOCATION_COUNT_BINDING_COLLECTION)
{
	using namespace Bond;

	TempFileGuard tempFileGuard;

	const char *const NULL_STRING = nullptr;
	char *const NULL_BUFFER = nullptr;
	void *const NULL_POINTER = nullptr;
	uint8_t *const NULL_BYTES = nullptr;
	Collector *const NULL_COLLECTOR = nullptr;
	InputStreamAdaptor *const NULL_INPUT = nullptr;
	OutputStreamAdaptor *const NULL_OUTPUT = nullptr;

	uint32_t uintResult = 0;
	int32_t intResult = 0;
	int64_t longResult = 0;
	InputStreamAdaptor *inputResult = nullptr;
	OutputStreamAdaptor *outputResult = nullptr;
	OutputStreamAdaptor *stdOut = &vm.GetStdOut();

	// string
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strlen", &uintResult, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strcmp", &intResult, NULL_STRING, "a"));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strcmp", &intResult, "a", NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Utf8Length", &uintResult, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Utf8IsValid", &intResult, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Utf8Decode", &uintResult, NULL_STRING, &uintResult));
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.Strlen", uint32_t(3), "abc");

	const char *stringResult = nullptr;
	char stringBuffer[4] = "xyz";
	char *stringPointer = stringBuffer;
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strncmp", &intResult, NULL_STRING, "a", uint32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strncmp", &intResult, "a", NULL_STRING, uint32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strlcpy", &uintResult, stringPointer, NULL_STRING, uint32_t(4)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strlcat", &uintResult, stringPointer, NULL_STRING, uint32_t(4)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_BUFFER_ERROR, vm.CallFunction("Bond.Strlcpy", &uintResult, NULL_BUFFER, "a", uint32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_BUFFER_ERROR, vm.CallFunction("Bond.Strlcat", &uintResult, NULL_BUFFER, "a", uint32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strchr", &stringResult, NULL_STRING, int8_t('a')));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strrchr", &stringResult, NULL_STRING, int8_t('a')));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strstr", &stringResult, NULL_STRING, "a"));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.Strstr", &stringResult, "a", NULL_STRING));

	// memory
	char dest = 'd';
	char src = 's';
	void *destPointer = &dest;
	void *srcPointer = &src;
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallVoidFunction("Bond.Memcpy", NULL_POINTER, srcPointer, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallVoidFunction("Bond.Memcpy", destPointer, NULL_POINTER, uint64_t(1)));
	vm.CallVoidFunction("Bond.Memcpy", NULL_POINTER, NULL_POINTER, uint64_t(0));
	ASSERT_MESSAGE(dest == 'd', "Memcpy of zero bytes changed the destination.");
	vm.CallVoidFunction("Bond.Memcpy", destPointer, srcPointer, uint64_t(1));
	ASSERT_MESSAGE(dest == 's', "Memcpy did not copy.");
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallVoidFunction("Bond.Memmove", NULL_POINTER, srcPointer, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallVoidFunction("Bond.Memmove", destPointer, NULL_POINTER, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallVoidFunction("Bond.Memset", NULL_POINTER, int32_t(0), uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallFunction("Bond.Memcmp", &intResult, NULL_POINTER, srcPointer, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_MEMORY_ERROR, vm.CallFunction("Bond.Memcmp", &intResult, srcPointer, NULL_POINTER, uint64_t(1)));
	vm.CallVoidFunction("Bond.Memmove", NULL_POINTER, NULL_POINTER, uint64_t(0));
	vm.CallVoidFunction("Bond.Memset", NULL_POINTER, int32_t(0), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Bond.Memcmp", int32_t(0), NULL_POINTER, NULL_POINTER, uint64_t(0));

	// Memory streams.
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryInputStream", &inputResult, NULL_POINTER, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryInputStream", &inputResult, srcPointer, BOND_ULONG_MAX));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryInputStreamCollected", &inputResult, NULL_POINTER, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryInputStreamWithCollector", &inputResult, NULL_COLLECTOR, NULL_POINTER, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryOutputStream", &outputResult, NULL_POINTER, uint64_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryOutputStream", &outputResult, destPointer, uint64_t(0)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryOutputStreamCollected", &outputResult, destPointer, uint64_t(0)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, MEMORY_STREAM_ERROR, vm.CallFunction("Bond.CreateMemoryOutputStreamWithCollector", &outputResult, NULL_COLLECTOR, destPointer, uint64_t(0)));

	// Null streams.
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallVoidFunction("Bond.InputStream.Close", NULL_INPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.Get", &intResult, NULL_INPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.ScanI", &intResult, NULL_INPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.GetFlags", &intResult, NULL_INPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.GetPosition", &longResult, NULL_INPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallVoidFunction("Bond.OutputStream.Close", NULL_OUTPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallVoidFunction("Bond.OutputStream.Flush", NULL_OUTPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.OutputStream.PrintI", &outputResult, NULL_OUTPUT, int32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.OutputStream.GetFlags", &intResult, NULL_OUTPUT));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.OutputStream.GetPosition", &longResult, NULL_OUTPUT));

	// RunVMTest gives the VM stdout and stderr, but not stdin.
	InputStreamAdaptor *stdIn = nullptr;
	vm.CallFunction("Bond.StdIn", &stdIn);
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.Get", &intResult, stdIn));

	// Closed streams.
	vm.CallVoidFunction("CloseInputTwice", INPUT_FILE_NAME);
	vm.CallVoidFunction("CloseOutputTwice", TEMP_FILE_NAME);
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("UseClosedInput", &intResult, INPUT_FILE_NAME));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallVoidFunction("UseClosedOutput", TEMP_FILE_NAME));

	// Null file names.
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateInputStream", &inputResult, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateInputStreamCollected", &inputResult, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateInputStreamWithCollector", &inputResult, NULL_COLLECTOR, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateOutputStream", &outputResult, NULL_STRING, false));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateOutputStreamCollected", &outputResult, NULL_STRING, false));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FILE_NAME_ERROR, vm.CallFunction("Bond.CreateOutputStreamWithCollector", &outputResult, NULL_COLLECTOR, NULL_STRING, false));

	// Null buffers.
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STRING_ERROR, vm.CallFunction("Bond.OutputStream.PrintStr", &outputResult, stdOut, NULL_STRING));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_BYTES_ERROR, vm.CallFunction("Bond.OutputStream.Write", &outputResult, stdOut, NULL_BYTES, uint32_t(1)));
	vm.CallFunction("Bond.OutputStream.Write", &outputResult, stdOut, NULL_BYTES, uint32_t(0));
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "");

	InputStreamAdaptor *input = nullptr;
	vm.CallFunction("Bond.CreateInputStream", &input, INPUT_FILE_NAME);
	ASSERT_MESSAGE(input != nullptr, "Failed to open the input file.");

	char buffer[4];
	char *bufferPointer = buffer;
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SCAN_BUFFER_ERROR, vm.CallVoidFunction("Bond.InputStream.ScanStr", input, NULL_BUFFER, uint32_t(4)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SCAN_BUFFER_ERROR, vm.CallVoidFunction("Bond.InputStream.ScanStr", input, bufferPointer, uint32_t(0)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SCAN_BUFFER_ERROR, vm.CallFunction("Bond.InputStream.ScanLine", &intResult, input, NULL_BUFFER, uint32_t(4)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, SCAN_BUFFER_ERROR, vm.CallFunction("Bond.InputStream.ScanLine", &intResult, input, bufferPointer, uint32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_BYTES_ERROR, vm.CallFunction("Bond.InputStream.Read", &uintResult, input, NULL_BYTES, uint32_t(1)));
	VALIDATE_FUNCTION_CALL(uint32_t, "Bond.InputStream.Read", uint32_t(0), input, NULL_BYTES, uint32_t(0));

	vm.CallVoidFunction("Bond.FreeInputStream", input);

	// Standard streams.
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, FREE_STANDARD_STREAM_ERROR, vm.CallVoidFunction("Bond.FreeInputStream", &vm.GetStdIn()));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, FREE_STANDARD_STREAM_ERROR, vm.CallVoidFunction("Bond.FreeOutputStream", &vm.GetStdOut()));
	ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, FREE_STANDARD_STREAM_ERROR, vm.CallVoidFunction("Bond.FreeOutputStream", &vm.GetStdErr()));

	// Null is accepted, and the VM's stdout still works after all of the above.
	vm.CallVoidFunction("Bond.FreeInputStream", NULL_INPUT);
	vm.CallVoidFunction("Bond.FreeOutputStream", NULL_OUTPUT);
	vm.CallVoidFunction("PrintText");
	ASSERT_CAPTURED_OUTPUT(vm.GetStdOut(), "abc def");
}


DEFINE_TEST(VMWithoutStreams)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBuffer[MAX_CBO_SIZE];
	const size_t cboSize = CompileScriptToCbo(
		__FILE__, __LINE__, "scripts/sanalyzer_IncludeLibraries.bond", cboBuffer, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	DefaultAllocator vmAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> vmLeakGuard(vmAllocator, "VM", __FILE__, __LINE__);

	try
	{
		CboLoader cboLoader(cboLoaderAllocator);
		AddAllLibs(cboLoader);
		cboLoader.AddCboFile(cboBuffer, cboSize);
		CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		VM vm(vmAllocator, *codeSegmentHandle.get(), 96 * 1024);
		codeSegmentHandle.get()->CallStaticInitializers(vm);

		int32_t intResult = 0;
		InputStreamAdaptor *input = nullptr;
		OutputStreamAdaptor *output = nullptr;
		Collector *const NULL_COLLECTOR = nullptr;

		vm.CallFunction("Bond.StdIn", &input);
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.InputStream.Get", &intResult, input));

		vm.CallFunction("Bond.StdOut", &output);
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.OutputStream.PrintI", &output, output, int32_t(1)));

		vm.CallFunction("Bond.StdErr", &output);
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_STREAM_ERROR, vm.CallFunction("Bond.OutputStream.PrintI", &output, output, int32_t(1)));

		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateInputStream", &input, INPUT_FILE_NAME));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateInputStreamCollected", &input, INPUT_FILE_NAME));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateInputStreamWithCollector", &input, NULL_COLLECTOR, INPUT_FILE_NAME));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateOutputStream", &output, TEMP_FILE_NAME, false));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateOutputStreamCollected", &output, TEMP_FILE_NAME, false));
		ASSERT_BOND_EXCEPTION(Exception::SCRIPT_ERROR, NULL_FACTORY_ERROR, vm.CallFunction("Bond.CreateOutputStreamWithCollector", &output, NULL_COLLECTOR, TEMP_FILE_NAME, false));
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(__FILE__, __LINE__, "%s", e.GetMessageText());
	}
}

#define RUNTIME_CHECK_TEST_ITEMS                \
  TEST_ITEM(RuntimeValidation)                  \
  TEST_ITEM(VMWithoutStreams)                   \

#else

#define RUNTIME_CHECK_TEST_ITEMS

#endif


#define TEST_ITEMS                              \
  TEST_ITEM(Math)                               \
  TEST_ITEM(Type)                               \
  TEST_ITEM(Debug)                              \
  TEST_ITEM(Collector)                          \
  TEST_ITEM(String)                             \
  TEST_ITEM(MemoryRoundTrip)                    \
  TEST_ITEM(MemoryAligned)                      \
  TEST_ITEM(MemorySizeOverflow)                 \
  TEST_ITEM(MemoryCollector)                    \
  TEST_ITEM(IOPrint)                            \
  TEST_ITEM(IOMissingFile)                      \
  TEST_ITEM(IOFile)                             \
  TEST_ITEM(IOCollectedStreams)                 \
  TEST_ITEM(IOMemoryStreams)                    \
  TEST_ITEM(IOScanLine)                         \
  RUNTIME_CHECK_TEST_ITEMS                      \

RUN_TESTS(Libraries, TEST_ITEMS)
