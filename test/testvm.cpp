#include "framework/farbranchsource.h"
#include "framework/testvmframework.h"
#include "bond/api/libruntime.h"
#include "bond/systems/defaultallocator.h"
#include "bond/vm/cboloader.h"
#include "bond/types/opcodes.h"
#include "bond/vm/codesegment.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
// Avoids MSVC C4310 for intentionally truncating constant casts.
template <typename To, typename From>
To TruncateCast(From value)
{
	return static_cast<To>(value);
}
}


struct Char3
{
	int8_t x;
	int8_t y;
	int8_t z;
	int8_t padding;
};


struct Char3Pair
{
	Char3 first;
	Char3 second;
};


struct Vector3
{
	int32_t x;
	int32_t y;
	int32_t z;
};


struct Large
{
	int32_t a;
	int32_t b;
	int32_t c;
	int32_t d;
	int32_t e;
	int32_t f;
};


struct alignas(16) OverAligned
{
	int32_t x;
	uint8_t pad0[12];
	uint8_t pad[16];
	int32_t y;
	uint8_t pad1[12];
};

static_assert(sizeof(OverAligned) == 48, "OverAligned must match the Bond layout.");
static_assert(alignof(OverAligned) == 16, "OverAligned must match the Bond layout.");


struct ListNode
{
	ListNode *next;
	int32_t value;
};


struct TreeNode
{
	TreeNode *children[2];
	int32_t value;
};


DEFINE_VM_TEST(Constants, "scripts/vm_Constants.bond")
{
	using namespace Bond;
	VALIDATE_FUNCTION_CALL(int32_t, "Constc", int32_t(-7));
	VALIDATE_FUNCTION_CALL(uint32_t, "Constuc", uint32_t(130));
	VALIDATE_FUNCTION_CALL(int32_t, "Consts", int32_t(-345));
	VALIDATE_FUNCTION_CALL(uint32_t, "Constus", uint32_t(40000));
	VALIDATE_FUNCTION_CALL(int32_t, "Const32", int32_t(-34567));
	VALIDATE_FUNCTION_CALL(int64_t, "Const64", int64_t(-34567));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_n2", int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_n1", int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_0", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_1", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_2", int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_3", int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_4", int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "Consti_8", int32_t(8));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_n2", int64_t(-2));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_n1", int64_t(-1));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_0", int64_t(0));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_1", int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_2", int64_t(2));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_3", int64_t(3));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_4", int64_t(4));
	VALIDATE_FUNCTION_CALL(int64_t, "Constl_8", int64_t(8));
	VALIDATE_FUNCTION_CALL(float, "Constf_n2", -2.0f);
	VALIDATE_FUNCTION_CALL(float, "Constf_n1", -1.0f);
	VALIDATE_FUNCTION_CALL(float, "Constf_nh", -0.5f);
	VALIDATE_FUNCTION_CALL(float, "Constf_n0", -0.0f);
	VALIDATE_FUNCTION_CALL(float, "Constf_0", 0.0f);
	VALIDATE_FUNCTION_CALL(float, "Constf_h",  0.5f);
	VALIDATE_FUNCTION_CALL(float, "Constf_1", 1.0f);
	VALIDATE_FUNCTION_CALL(float, "Constf_2", 2.0f);
	VALIDATE_FUNCTION_CALL(double, "Constd_n2", -2.0);
	VALIDATE_FUNCTION_CALL(double, "Constd_n1", -1.0);
	VALIDATE_FUNCTION_CALL(double, "Constd_nh", -0.5);
	VALIDATE_FUNCTION_CALL(double, "Constd_n0", -0.0);
	VALIDATE_FUNCTION_CALL(double, "Constd_0", 0.0);
	VALIDATE_FUNCTION_CALL(double, "Constd_h",  0.5);
	VALIDATE_FUNCTION_CALL(double, "Constd_1", 1.0);
	VALIDATE_FUNCTION_CALL(double, "Constd_2", 2.0);
}


DEFINE_VM_TEST(StackOperations, "scripts/vm_StackOperations.bond")
{
	using namespace Bond;
	VALIDATE_FUNCTION_CALL(int32_t, "PushcPopc", int32_t(-123), int8_t(0), int8_t(0), int8_t(0), int8_t(0), int8_t(-123));
	VALIDATE_FUNCTION_CALL(uint32_t, "PushucPopc", uint32_t(234), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(234));
	VALIDATE_FUNCTION_CALL(int32_t, "PushsPops", int32_t(-1234), int16_t(0), int16_t(0), int16_t(0), int16_t(0), int16_t(-1234));
	VALIDATE_FUNCTION_CALL(uint32_t, "PushusPops", uint32_t(60000), uint16_t(0), uint16_t(0), uint16_t(0), uint16_t(0), uint16_t(60000));
	VALIDATE_FUNCTION_CALL(int32_t, "Push32Pop32", int32_t(-56789), int32_t(0), int32_t(0), int32_t(0), int32_t(0), int32_t(-56789));
	VALIDATE_FUNCTION_CALL(int64_t, "Push64Pop64", int64_t(-567890), int64_t(0), int64_t(0), int64_t(0), int64_t(0), int64_t(-567890));
}


DEFINE_VM_TEST(MemoryOperations, "scripts/vm_MemoryOperations.bond")
{
	using namespace Bond;
	int8_t chars[] = {0, -123, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(int32_t, "LoadcStorec", int32_t(-123), chars + 1, chars + 3);
	ASSERT_FORMAT(chars[1] == chars[3], "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", chars[1], chars[3]);
	ASSERT_MESSAGE((chars[0] == 0) && (chars[2] == 0) && (chars[4] == 0), "Memory stomp by LoadcStorec() detected.");

	uint8_t uchars[] = {0, 0xff, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(uint32_t, "LoaducStorec", uint32_t(0xff), uchars + 1, uchars + 3);
	ASSERT_FORMAT(uchars[1] == uchars[3], "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", uchars[1], uchars[3]);
	ASSERT_MESSAGE((uchars[0] == 0) && (uchars[2] == 0) && (uchars[4] == 0), "Memory stomp by LoaducStorec() detected.");

	int16_t shorts[] = {0, -234, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(int32_t, "LoadsStores", int32_t(-234), shorts + 1, shorts + 3);
	ASSERT_FORMAT(shorts[1] == shorts[3], "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", shorts[1], shorts[3]);
	ASSERT_MESSAGE((shorts[0] == 0) && (shorts[2] == 0) && (shorts[4] == 0), "Memory stomp by LoadsStores() detected.");

	uint16_t ushorts[] = {0, 0xffff, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(uint32_t, "LoadusStores", uint32_t(0xffff), ushorts + 1, ushorts + 3);
	ASSERT_FORMAT(ushorts[1] == ushorts[3], "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ushorts[1], ushorts[3]);
	ASSERT_MESSAGE((ushorts[0] == 0) && (ushorts[2] == 0) && (ushorts[4] == 0), "Memory stomp by LoadusStores() detected.");

	int32_t ints[] = {0, -345, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(int32_t, "Load32Store32", int32_t(-345), ints + 1, ints + 3);
	ASSERT_FORMAT(ints[1] == ints[3], "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ints[1], ints[3]);
	ASSERT_MESSAGE((ints[0] == 0) && (ints[2] == 0) && (ints[4] == 0), "Memory stomp by Load32Store32() detected.");

	int64_t longs[] = {0, -456, 0, 0, 0};
	VALIDATE_FUNCTION_CALL(int64_t, "Load64Store64", int64_t(-456), longs + 1, longs + 3);
	ASSERT_FORMAT(longs[1] == longs[3], "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", longs[1], longs[3]);
	ASSERT_MESSAGE((longs[0] == 0) && (longs[2] == 0) && (longs[4] == 0), "Memory stomp by Load64Store64() detected.");

	VALIDATE_FUNCTION_CALL(int32_t, "LeaFp", int32_t(-567), int32_t(-567));
}


DEFINE_VM_TEST(TypeConversions, "scripts/vm_TypeConversions.bond")
{
	using namespace Bond;
	VALIDATE_FUNCTION_CALL(int32_t, "Itoc", int32_t(int8_t(-17)), int32_t(-17));
	VALIDATE_FUNCTION_CALL(int32_t, "Itoc", int32_t(TruncateCast<int8_t>(0xabc)), int32_t(0xabc));
	VALIDATE_FUNCTION_CALL(int32_t, "Itoc", int32_t(TruncateCast<int8_t>(0x864)), int32_t(0x864));

	VALIDATE_FUNCTION_CALL(uint32_t, "Uitouc", uint32_t(uint8_t(17)), uint32_t(17));
	VALIDATE_FUNCTION_CALL(uint32_t, "Uitouc", uint32_t(TruncateCast<uint8_t>(0xabc)), uint32_t(0xabc));
	VALIDATE_FUNCTION_CALL(uint32_t, "Uitouc", uint32_t(TruncateCast<uint8_t>(0x864)), uint32_t(0x864));

	VALIDATE_FUNCTION_CALL(int32_t, "Itos", int32_t(int16_t(-17)), int32_t(-17));
	VALIDATE_FUNCTION_CALL(int32_t, "Itos", int32_t(int16_t(0xabc)), int32_t(0xabc));
	VALIDATE_FUNCTION_CALL(int32_t, "Itos", int32_t(TruncateCast<int16_t>(0xabcde)), int32_t(0xabcde));
	VALIDATE_FUNCTION_CALL(int32_t, "Itos", int32_t(TruncateCast<int16_t>(0x987654)), int32_t(0x987654));

	VALIDATE_FUNCTION_CALL(uint32_t, "Uitous", uint32_t(uint16_t(17)), uint32_t(17));
	VALIDATE_FUNCTION_CALL(uint32_t, "Uitous", uint32_t(uint16_t(0xabc)), uint32_t(0xabc));
	VALIDATE_FUNCTION_CALL(uint32_t, "Uitous", uint32_t(TruncateCast<uint16_t>(0xabcde)), uint32_t(0xabcde));
	VALIDATE_FUNCTION_CALL(uint32_t, "Uitous", uint32_t(TruncateCast<uint16_t>(0x987654)), uint32_t(0x987654));

	VALIDATE_FUNCTION_CALL(int32_t, "Uctoc", int32_t(-56), uint8_t(200));
	VALIDATE_FUNCTION_CALL(int32_t, "Uctoc", int32_t(100), uint8_t(100));
	VALIDATE_FUNCTION_CALL(uint32_t, "Ctouc", uint32_t(255), int8_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Ctouc", uint32_t(100), int8_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "Ustos", int32_t(-1), uint16_t(0xffff));
	VALIDATE_FUNCTION_CALL(int32_t, "Ustos", int32_t(1000), uint16_t(1000));
	VALIDATE_FUNCTION_CALL(uint32_t, "Stous", uint32_t(0xffff), int16_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Stous", uint32_t(1000), int16_t(1000));
	VALIDATE_FUNCTION_CALL(uint32_t, "Ctous", uint32_t(0xffff), int8_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Ctous", uint32_t(100), int8_t(100));

	VALIDATE_FUNCTION_CALL(int64_t, "Itol", int64_t(int32_t(-4567)), int32_t(-4567));
	VALIDATE_FUNCTION_CALL(int64_t, "Itol", int64_t(int32_t(4567)), int32_t(4567));

	VALIDATE_FUNCTION_CALL(uint64_t, "Uitoul", uint64_t(uint32_t(7654)), uint32_t(7654));

	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(0)), int32_t(0));
	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(1)), int32_t(1));
	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(2)), int32_t(2));
	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(-1)), int32_t(-1));
	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(-2)), int32_t(-2));
	VALIDATE_FUNCTION_CALL(float, "Itof", float(int32_t(-3000)), int32_t(-3000));

	VALIDATE_FUNCTION_CALL(float, "Uitof", float(uint32_t(0)), uint32_t(0));
	VALIDATE_FUNCTION_CALL(float, "Uitof", float(uint32_t(1)), uint32_t(1));
	VALIDATE_FUNCTION_CALL(float, "Uitof", float(uint32_t(2)), uint32_t(2));
	VALIDATE_FUNCTION_CALL(float, "Uitof", float(uint32_t(3000)), uint32_t(3000));

	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(0)), int32_t(0));
	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(1)), int32_t(1));
	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(2)), int32_t(2));
	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(-1)), int32_t(-1));
	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(-2)), int32_t(-2));
	VALIDATE_FUNCTION_CALL(double, "Itod", double(int32_t(-3000)), int32_t(-3000));

	VALIDATE_FUNCTION_CALL(double, "Uitod", double(uint32_t(0)), uint32_t(0));
	VALIDATE_FUNCTION_CALL(double, "Uitod", double(uint32_t(1)), uint32_t(1));
	VALIDATE_FUNCTION_CALL(double, "Uitod", double(uint32_t(2)), uint32_t(2));
	VALIDATE_FUNCTION_CALL(double, "Uitod", double(uint32_t(3000)), uint32_t(3000));

	VALIDATE_FUNCTION_CALL(int32_t, "Ltoi", int32_t(int64_t(-8745)), int64_t(-8745));
	VALIDATE_FUNCTION_CALL(int32_t, "Ltoi", TruncateCast<int32_t>(int64_t(0xabcdef) << 16), int64_t(0xabcdef) << 16);
	VALIDATE_FUNCTION_CALL(int32_t, "Ltoi", int32_t(int64_t(8745)), int64_t(8745));

	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(0)), int64_t(0));
	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(1)), int64_t(1));
	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(2)), int64_t(2));
	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(-1)), int64_t(-1));
	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(-2)), int64_t(-2));
	VALIDATE_FUNCTION_CALL(float, "Ltof", float(int64_t(-3000)), int64_t(-3000));

	VALIDATE_FUNCTION_CALL(float, "Ultof", float(uint64_t(0)), uint64_t(0));
	VALIDATE_FUNCTION_CALL(float, "Ultof", float(uint64_t(1)), uint64_t(1));
	VALIDATE_FUNCTION_CALL(float, "Ultof", float(uint64_t(2)), uint64_t(2));
	VALIDATE_FUNCTION_CALL(float, "Ultof", float(uint64_t(3000)), uint64_t(3000));

	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(0)), int64_t(0));
	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(1)), int64_t(1));
	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(2)), int64_t(2));
	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(-1)), int64_t(-1));
	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(-2)), int64_t(-2));
	VALIDATE_FUNCTION_CALL(double, "Ltod", double(int64_t(-3000)), int64_t(-3000));

	VALIDATE_FUNCTION_CALL(double, "Ultod", double(uint64_t(0)), uint64_t(0));
	VALIDATE_FUNCTION_CALL(double, "Ultod", double(uint64_t(1)), uint64_t(1));
	VALIDATE_FUNCTION_CALL(double, "Ultod", double(uint64_t(2)), uint64_t(2));
	VALIDATE_FUNCTION_CALL(double, "Ultod", double(uint64_t(3000)), uint64_t(3000));

	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(0.0f), 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(0.1f), 0.1f);
	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(1.1f), 1.1f);
	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(-0.1f), -0.1f);
	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(-1.1f), -1.1f);
	VALIDATE_FUNCTION_CALL(int32_t, "Ftoi", int32_t(1.23e9f), 1.23e9f);

	VALIDATE_FUNCTION_CALL(uint32_t, "Ftoui", uint32_t(0.0f), 0.0f);
	VALIDATE_FUNCTION_CALL(uint32_t, "Ftoui", uint32_t(0.1f), 0.1f);
	VALIDATE_FUNCTION_CALL(uint32_t, "Ftoui", uint32_t(1.1f), 1.1f);
	VALIDATE_FUNCTION_CALL(uint32_t, "Ftoui", uint32_t(1.23e9f), 1.23e9f);

	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(0.0f), 0.0f);
	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(0.1f), 0.1f);
	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(1.1f), 1.1f);
	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(-0.1f), -0.1f);
	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(-1.1f), -1.1f);
	VALIDATE_FUNCTION_CALL(int64_t, "Ftol", int64_t(1.23e10f), 1.23e10f);

	VALIDATE_FUNCTION_CALL(uint64_t, "Ftoul", uint64_t(0.0f), 0.0f);
	VALIDATE_FUNCTION_CALL(uint64_t, "Ftoul", uint64_t(0.1f), 0.1f);
	VALIDATE_FUNCTION_CALL(uint64_t, "Ftoul", uint64_t(1.1f), 1.1f);
	VALIDATE_FUNCTION_CALL(uint64_t, "Ftoul", uint64_t(1.23e10f), 1.23e10f);

	VALIDATE_FUNCTION_CALL(double, "Ftod", 0.0, 0.0f);
	VALIDATE_FUNCTION_CALL(double, "Ftod", 0.1, 0.1f);
	VALIDATE_FUNCTION_CALL(double, "Ftod", 1.1, 1.1f);
	VALIDATE_FUNCTION_CALL(double, "Ftod", -0.1, -0.1f);
	VALIDATE_FUNCTION_CALL(double, "Ftod", -1.1, -1.1f);
	VALIDATE_FUNCTION_CALL(double, "Ftod", 1.23e10, 1.23e10f);

	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(0.0), 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(0.1), 0.1);
	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(1.1), 1.1);
	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(-0.1), -0.1);
	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(-1.1), -1.1);
	VALIDATE_FUNCTION_CALL(int32_t, "Dtoi", int32_t(1.23e9), 1.23e9);

	VALIDATE_FUNCTION_CALL(uint32_t, "Dtoui", uint32_t(0.0), 0.0);
	VALIDATE_FUNCTION_CALL(uint32_t, "Dtoui", uint32_t(0.1), 0.1);
	VALIDATE_FUNCTION_CALL(uint32_t, "Dtoui", uint32_t(1.1), 1.1);
	VALIDATE_FUNCTION_CALL(uint32_t, "Dtoui", uint32_t(1.23e9), 1.23e9);

	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(0.0), 0.0);
	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(0.1), 0.1);
	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(1.1), 1.1);
	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(-0.1), -0.1);
	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(-1.1), -1.1);
	VALIDATE_FUNCTION_CALL(int64_t, "Dtol", int64_t(1.23e10), 1.23e10);

	VALIDATE_FUNCTION_CALL(uint64_t, "Dtoul", uint64_t(0.0), 0.0);
	VALIDATE_FUNCTION_CALL(uint64_t, "Dtoul", uint64_t(0.1), 0.1);
	VALIDATE_FUNCTION_CALL(uint64_t, "Dtoul", uint64_t(1.1), 1.1);
	VALIDATE_FUNCTION_CALL(uint64_t, "Dtoul", uint64_t(1.23e10), 1.23e10);

	VALIDATE_FUNCTION_CALL(float, "Dtof", 0.0f, 0.0);
	VALIDATE_FUNCTION_CALL(float, "Dtof", 0.1f, 0.1);
	VALIDATE_FUNCTION_CALL(float, "Dtof", 1.1f, 1.1);
	VALIDATE_FUNCTION_CALL(float, "Dtof", -0.1f, -0.1);
	VALIDATE_FUNCTION_CALL(float, "Dtof", -1.1f, -1.1);
	VALIDATE_FUNCTION_CALL(float, "Dtof", 1.23e10f, 1.23e10);
}


DEFINE_VM_TEST(BinaryOperators, "scripts/vm_BinaryOperators.bond")
{
	using namespace Bond;
	VALIDATE_FUNCTION_CALL(int32_t, "Addi", int32_t(-65) + int32_t(13), int32_t(-65), int32_t(13));
	VALIDATE_FUNCTION_CALL(uint32_t, "Addi", uint32_t(65) + uint32_t(13), uint32_t(65), uint32_t(13));
	VALIDATE_FUNCTION_CALL(int64_t, "Addl", (-(int64_t(65) << 40)) + (int64_t(13) << 40), (-(int64_t(65) << 40)), (int64_t(13) << 40));
	VALIDATE_FUNCTION_CALL(uint64_t, "Addl", (uint64_t(65) << 40) + (uint64_t(13) << 40), (uint64_t(65) << 40), (uint64_t(13) << 40));
	VALIDATE_FUNCTION_CALL(float, "Addf", -65.0f + 13.0f, -65.0f, 13.0f);
	VALIDATE_FUNCTION_CALL(float, "Addf", 1e20f + 0.5e20f, 1e20f, 0.5e20f);
	VALIDATE_FUNCTION_CALL(double, "Addd", -65.0 + 13.0, -65.0, 13.0);
	VALIDATE_FUNCTION_CALL(double, "Addd", 1e40 + 0.5e40, 1e40, 0.5e40);
	VALIDATE_FUNCTION_CALL(float, "Addf", -0.0f, -0.0f, -0.0f);
	VALIDATE_FUNCTION_CALL(float, "Addf", 0.0f, -0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(double, "Addd", -0.0, -0.0, -0.0);
	VALIDATE_FUNCTION_CALL(double, "Addd", 0.0, -0.0, 0.0);

	VALIDATE_FUNCTION_CALL(int32_t, "Subi", int32_t(-43) - int32_t(12), int32_t(-43), int32_t(12));
	VALIDATE_FUNCTION_CALL(uint32_t, "Subi", uint32_t(43) - uint32_t(12), uint32_t(43), uint32_t(12));
	VALIDATE_FUNCTION_CALL(int64_t, "Subl", (-(int64_t(43) << 40)) - (int64_t(12) << 40), (-(int64_t(43) << 40)), (int64_t(12) << 40));
	VALIDATE_FUNCTION_CALL(uint64_t, "Subl", (uint64_t(43) << 40) - (uint64_t(12) << 40), (uint64_t(43) << 40), (uint64_t(12) << 40));
	VALIDATE_FUNCTION_CALL(float, "Subf", -43.0f - 12.0f, -43.0f, 12.0f);
	VALIDATE_FUNCTION_CALL(float, "Subf", 1e20f - 0.5e20f, 1e20f, 0.5e20f);
	VALIDATE_FUNCTION_CALL(double, "Subd", -43.0 - 12.0, -43.0, 12.0);
	VALIDATE_FUNCTION_CALL(double, "Subd", 1e40 - 0.5e40, 1e40, 0.5e40);
	VALIDATE_FUNCTION_CALL(float, "Subf", 0.0f, 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(float, "Subf", -0.0f, -0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(double, "Subd", 0.0, 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(double, "Subd", -0.0, -0.0, 0.0);

	VALIDATE_FUNCTION_CALL(int32_t, "Muli", int32_t(-58) * int32_t(0), int32_t(-58), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Muli", int32_t(-58) * int32_t(17), int32_t(-58), int32_t(17));
	VALIDATE_FUNCTION_CALL(uint32_t, "Mului", uint32_t(58) * uint32_t(17), uint32_t(58), uint32_t(17));
	VALIDATE_FUNCTION_CALL(uint32_t, "Mului", uint32_t(0xFFFFFFFFu) * uint32_t(3), uint32_t(0xFFFFFFFFu), uint32_t(3));
	VALIDATE_FUNCTION_CALL(int64_t, "Mull", (-(int64_t(58) << 40)) * int64_t(17), (-(int64_t(58) << 40)), int64_t(17));
	VALIDATE_FUNCTION_CALL(uint64_t, "Mulul", (uint64_t(58) << 40) * uint64_t(17), (uint64_t(58) << 40), uint64_t(17));
	VALIDATE_FUNCTION_CALL(uint64_t, "Mulul", ~uint64_t(0) * uint64_t(3), ~uint64_t(0), uint64_t(3));
	VALIDATE_FUNCTION_CALL(float, "Mulf", -0.0f * 84.3f, -0.0f, 84.3f);
	VALIDATE_FUNCTION_CALL(float, "Mulf", -98.1f * 84.3f, -98.1f, 84.3f);
	VALIDATE_FUNCTION_CALL(float, "Mulf", 1e20f * 3.3e10f, 1e20f, 3.3e10f);
	VALIDATE_FUNCTION_CALL(double, "Muld", -0.0 * 84.3, -0.0, 84.3);
	VALIDATE_FUNCTION_CALL(double, "Muld", -98.1 * 84.3, -98.1, 84.3);
	VALIDATE_FUNCTION_CALL(double, "Muld", 1e40 * 3.3e20, 1e40, 3.3e20);

	VALIDATE_FUNCTION_CALL(int32_t, "Divi", int32_t(0) / int32_t(3), int32_t(0), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Divi", int32_t(-10) / int32_t(3), int32_t(-10), int32_t(3));
	VALIDATE_FUNCTION_CALL(uint32_t, "Divui", Bond::BOND_UINT_MAX / uint32_t(5678), BOND_UINT_MAX, uint32_t(5678));
	VALIDATE_FUNCTION_CALL(int64_t, "Divl", Bond::BOND_LONG_MIN / int64_t(5678), BOND_LONG_MIN, int64_t(5678));
	VALIDATE_FUNCTION_CALL(uint64_t, "Divul", Bond::BOND_ULONG_MAX / uint64_t(5678), BOND_ULONG_MAX, uint64_t(5678));
	VALIDATE_FUNCTION_CALL(float, "Divf", -0.0f / 84.3f, -0.0f, 84.3f);
	VALIDATE_FUNCTION_CALL(float, "Divf", -98.1f / 84.3f, -98.1f, 84.3f);
	VALIDATE_FUNCTION_CALL(float, "Divf", 1e20f / 3.3e10f, 1e20f, 3.3e10f);
	VALIDATE_FUNCTION_CALL(double, "Divd", -0.0 / 84.3, -0.0, 84.3);
	VALIDATE_FUNCTION_CALL(double, "Divd", -98.1 / 84.3, -98.1, 84.3);
	VALIDATE_FUNCTION_CALL(double, "Divd", 1e40 / 3.3e20, 1e40, 3.3e20);

	VALIDATE_FUNCTION_CALL(int32_t, "Remi", int32_t(0) % int32_t(3), int32_t(0), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Remi", int32_t(10) % int32_t(3), int32_t(10), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Remi", int32_t(-10) % int32_t(3), int32_t(-10), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "Remi", int32_t(2352) % int32_t(24), int32_t(2352), int32_t(24));
	VALIDATE_FUNCTION_CALL(uint32_t, "Remui", uint32_t(0) % uint32_t(3), uint32_t(0), uint32_t(3));
	VALIDATE_FUNCTION_CALL(uint32_t, "Remui", uint32_t(10) % uint32_t(3), uint32_t(10), uint32_t(3));
	VALIDATE_FUNCTION_CALL(uint32_t, "Remui", uint32_t(2352) % uint32_t(24), uint32_t(2352), uint32_t(24));
	VALIDATE_FUNCTION_CALL(uint32_t, "Remui", Bond::BOND_UINT_MAX % uint32_t(5678), BOND_UINT_MAX, uint32_t(5678));
	VALIDATE_FUNCTION_CALL(int64_t, "Reml", Bond::BOND_LONG_MIN % int64_t(5678), BOND_LONG_MIN, int64_t(5678));
	VALIDATE_FUNCTION_CALL(uint64_t, "Remul", Bond::BOND_ULONG_MAX % uint64_t(5678), BOND_ULONG_MAX, uint64_t(5678));

	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", int32_t(0) << int32_t(1), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Lshi", uint32_t(1) << uint32_t(1), uint32_t(1), uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", int32_t(1 & 1) << int32_t(31), int32_t(1), int32_t(31));
	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", int32_t(2 & 1) << int32_t(31), int32_t(2), int32_t(31));
	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", int32_t(3 & 1) << int32_t(31), int32_t(3), int32_t(31));
	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", -(int32_t(3) << int32_t(16)), int32_t(-3), int32_t(16));

	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", int64_t(0) << int64_t(1), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(uint64_t, "Lshl", uint64_t(1) << uint64_t(1), uint64_t(1), uint64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", int64_t(1 & 1) << int64_t(63), int64_t(1), int64_t(63));
	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", int64_t(2 & 1) << int64_t(63), int64_t(2), int64_t(63));
	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", int64_t(3 & 1) << int64_t(63), int64_t(3), int64_t(63));
	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", -(int64_t(3) << int64_t(16)), int64_t(-3), int64_t(16));

	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", int32_t(0) >> int32_t(1), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Rshi", uint32_t(2) >> uint32_t(1), uint32_t(2), uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", int32_t(1) >> int32_t(1), int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", int32_t(2) >> int32_t(1), int32_t(2), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", int32_t(3) >> int32_t(1), int32_t(3), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", -(int32_t(1) << 20) >> int32_t(16), -(int32_t(1) << 20), int32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "Rshui", uint32_t(-(int32_t(1) << 20)) >> uint32_t(16), uint32_t(-(int32_t(1) << 20)), uint32_t(16));

	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", int64_t(0) >> int64_t(1), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", int64_t(1) >> int64_t(1), int64_t(1), int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", int64_t(2) >> int64_t(1), int64_t(2), int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", int64_t(3) >> int64_t(1), int64_t(3), int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", -(int64_t(1) << int64_t(20)) >> int64_t(16), -(int64_t(1) << int64_t(20)), int64_t(16));
	VALIDATE_FUNCTION_CALL(uint64_t, "Rshul", uint64_t(-(int64_t(1) << int64_t(20))) >> uint64_t(16), uint64_t(-(int64_t(1) << int64_t(20))), uint64_t(16));

	// Shifts take the type of the promoted left operand.
	VALIDATE_FUNCTION_CALL(uint32_t, "RshuiInt", uint32_t(0x08000000), uint32_t(0x80000000), int32_t(4));
	VALIDATE_FUNCTION_CALL(int64_t, "LshiLong", int64_t(INT32_MIN), int32_t(1), int64_t(31));
	VALIDATE_FUNCTION_CALL(int64_t, "LshlInt", int64_t(1) << 40, int64_t(1), int32_t(40));
	VALIDATE_FUNCTION_CALL(int64_t, "LshUChar", int64_t(INT32_MIN), uint8_t(0x80), int32_t(24));
	VALIDATE_FUNCTION_CALL(int64_t, "LshUShort", int64_t(INT32_MIN), uint16_t(0x8000), int32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "RshuiConstant", uint32_t(0x08000000));
	VALIDATE_FUNCTION_CALL(int64_t, "LshiConstant", int64_t(INT32_MIN));

	VALIDATE_FUNCTION_CALL(int32_t, "Andi", int32_t(0xfff0) & int32_t(0xff), int32_t(0xfff0), int32_t(0xff));
	VALIDATE_FUNCTION_CALL(int64_t, "Andl", (int64_t(0xfff0) << 31) & (int64_t(0xff) << 31), (int64_t(0xfff0) << 31), (int64_t(0xff) << 31));
	VALIDATE_FUNCTION_CALL(int32_t, "Ori", int32_t(0xfff0) | int32_t(0xff), int32_t(0xfff0), int32_t(0xff));
	VALIDATE_FUNCTION_CALL(int64_t, "Orl", (int64_t(0xfff0) << 31) | (int64_t(0xff) << 31), (int64_t(0xfff0) << 31), (int64_t(0xff) << 31));
	VALIDATE_FUNCTION_CALL(int32_t, "Xori", int32_t(0xfff0) ^ int32_t(0xff), int32_t(0xfff0), int32_t(0xff));
	VALIDATE_FUNCTION_CALL(int64_t, "Xorl", (int64_t(0xfff0) << 31) ^ (int64_t(0xff) << 31), (int64_t(0xfff0) << 31), (int64_t(0xff) << 31));
}


DEFINE_VM_TEST(UnaryOperators, "scripts/vm_UnaryOperators.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "Negi", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Negi", int32_t(-1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Negi", int32_t(1), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Negi", int32_t(-BOND_INT_MAX), int32_t(BOND_INT_MAX));
	VALIDATE_FUNCTION_CALL(int32_t, "Negi", int32_t(BOND_INT_MAX), int32_t(-BOND_INT_MAX));

	VALIDATE_FUNCTION_CALL(int64_t, "Negl", int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int64_t, "Negl", int64_t(-1), int64_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "Negl", int64_t(1), int64_t(-1));
	VALIDATE_FUNCTION_CALL(int64_t, "Negl", int64_t(-BOND_LONG_MAX), int64_t(BOND_LONG_MAX));
	VALIDATE_FUNCTION_CALL(int64_t, "Negl", int64_t(BOND_LONG_MAX), int64_t(-BOND_LONG_MAX));

	VALIDATE_FUNCTION_CALL(float, "Negf", -0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(float, "Negf", -1.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(float, "Negf", 1.0f, -1.0f);
	VALIDATE_FUNCTION_CALL(float, "Negf", -2.34e21f, 2.34e21f);
	VALIDATE_FUNCTION_CALL(float, "Negf", 2.34e21f, -2.34e21f);

	VALIDATE_FUNCTION_CALL(double, "Negd", -0.0, 0.0);
	VALIDATE_FUNCTION_CALL(double, "Negd", -1.0, 1.0);
	VALIDATE_FUNCTION_CALL(double, "Negd", 1.0, -1.0);
	VALIDATE_FUNCTION_CALL(double, "Negd", -2.34e21, 2.34e21);
	VALIDATE_FUNCTION_CALL(double, "Negd", 2.34e21, -2.34e21);

	VALIDATE_FUNCTION_CALL(uint32_t, "Not", uint32_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "Not", uint32_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Not", uint32_t(0), uint8_t(23));

	VALIDATE_FUNCTION_CALL(int32_t, "BitNoti", int32_t(-1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "BitNoti", ~int32_t(0x12345678), int32_t(0x12345678));
	VALIDATE_FUNCTION_CALL(uint32_t, "BitNotui", ~uint32_t(0x89abcdef), uint32_t(0x89abcdef));
	VALIDATE_FUNCTION_CALL(int64_t, "BitNotl", int64_t(-1), int64_t(0));
	VALIDATE_FUNCTION_CALL(int64_t, "BitNotl", ~(int64_t(0x12345678) << 24), int64_t(0x12345678) << 24);
	VALIDATE_FUNCTION_CALL(uint64_t, "BitNotul", ~(uint64_t(0x89abcdef) << 24), uint64_t(0x89abcdef) << 24);

	VALIDATE_FUNCTION_CALL(int32_t, "Preinc1", int32_t(6), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Preinc2", int32_t(8), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "Preinc3", int32_t(10), int16_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "Preinc4", int32_t(12), int32_t(11));

	int32_t value = 13;
	VALIDATE_FUNCTION_CALL(int32_t, "Preinc5", int32_t(14), &value);
	ASSERT_FORMAT(value == int32_t(14), "Expected 14, but was %" BOND_PRId32 ".", value);

	VALIDATE_FUNCTION_CALL(int32_t, "Postinc1", int32_t(6), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Postinc2", int32_t(8), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "Postinc3", int32_t(10), int16_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "Postinc4", int32_t(12), int32_t(11));

	VALIDATE_FUNCTION_CALL(int32_t, "Postinc5", int32_t(14), &value);
	ASSERT_FORMAT(value == int32_t(15), "Expected 15, but was %" BOND_PRId32 ".", value);

	VALIDATE_FUNCTION_CALL(int32_t, "Predec1", int32_t(4), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Predec2", int32_t(6), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "Predec3", int32_t(8), int16_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "Predec4", int32_t(10), int32_t(11));

	VALIDATE_FUNCTION_CALL(int32_t, "Predec5", int32_t(14), &value);
	ASSERT_FORMAT(value == int32_t(14), "Expected 14, but was %" BOND_PRId32 ".", value);

	VALIDATE_FUNCTION_CALL(int32_t, "Postdec1", int32_t(4), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Postdec2", int32_t(6), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "Postdec3", int32_t(8), int16_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "Postdec4", int32_t(10), int32_t(11));

	VALIDATE_FUNCTION_CALL(int32_t, "Postdec5", int32_t(14), &value);
	ASSERT_FORMAT(value == int32_t(13), "Expected 13, but was %" BOND_PRId32 ".", value);

	VALIDATE_FUNCTION_CALL(int32_t, "PreincParamValue", int32_t(21), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "PostincParamValue", int32_t(20), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "PredecParamValue", int32_t(19), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "PostdecParamValue", int32_t(20), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "IncSecondParam", int32_t(32), int32_t(10), int32_t(30));

	VALIDATE_FUNCTION_CALL(int64_t, "PreincLongParam", (int64_t(5) << 40) + 1, int64_t(5) << 40);
	VALIDATE_FUNCTION_CALL(int64_t, "PostincLongParam", int64_t(5) << 40, int64_t(5) << 40);
	VALIDATE_FUNCTION_CALL(int64_t, "PredecLongParam", (int64_t(5) << 40) - 1, int64_t(5) << 40);
	VALIDATE_FUNCTION_CALL(int64_t, "PostdecLongParam", int64_t(5) << 40, int64_t(5) << 40);

	VALIDATE_FUNCTION_CALL(int32_t, "IncrementLocalMember", int32_t(0), int32_t(-17), int32_t(39));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementLocalMember", int32_t(0), int32_t(5), int32_t(BOND_INT_MAX));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementParamMember", int32_t(0), int32_t(-17), int32_t(39));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementLongMember", int32_t(0), int32_t(-17), int64_t(5) << 40);
}


DEFINE_VM_TEST(ComparisonOperators, "scripts/vm_ComparisonOperators.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqi", int32_t(1), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqi", int32_t(1), int32_t(-1), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqi", int32_t(0), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqi", int32_t(0), int32_t(8382), int32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeql", int32_t(1), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeql", int32_t(1), int64_t(-1), int64_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeql", int32_t(1), int64_t(8382) << 31, int64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeql", int32_t(0), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeql", int32_t(0), int64_t(8382) << 31, int64_t(2398) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(1), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(1), -1.0f, -1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(1), 5.67e27f, 5.67e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(0), 0.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(0), 5.67e27f, 5.68e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(1), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(1), -1.0, -1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(1), 5.67e27, 5.67e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(0), 0.0, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(0), 5.67e27, 5.68e27);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnei", int32_t(0), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnei", int32_t(0), int32_t(-1), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnei", int32_t(1), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnei", int32_t(1), int32_t(8382), int32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnel", int32_t(0), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnel", int32_t(0), int64_t(-1), int64_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnel", int32_t(0), int64_t(8382) << 31, int64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnel", int32_t(1), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnel", int32_t(1), int64_t(8382) << 31, int64_t(2398) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(0), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(0), -1.0f, -1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(0), 5.67e27f, 5.67e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(1), 0.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(1), 5.67e27f, 5.68e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(0), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(0), -1.0, -1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(0), 5.67e27, 5.67e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(1), 0.0, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(1), 5.67e27, 5.68e27);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmplti", int32_t(0), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplti", int32_t(1), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplti", int32_t(1), int32_t(-2), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplti", int32_t(0), int32_t(8382), int32_t(2398));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplti", int32_t(1), int32_t(2398), int32_t(8382));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltui", int32_t(0), uint32_t(0), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltui", int32_t(1), uint32_t(0), uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltui", int32_t(0), int32_t(-2), uint32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltui", int32_t(0), uint32_t(8382), uint32_t(2398));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltui", int32_t(1), uint32_t(2398), uint32_t(8382));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltl", int32_t(0), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltl", int32_t(1), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltl", int32_t(1), int64_t(-2), int64_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltl", int32_t(0), int64_t(8382) << 31, int64_t(2398) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltl", int32_t(1), int64_t(2938) << 31, int64_t(8382) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltul", int32_t(0), uint64_t(0), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltul", int32_t(1), uint64_t(0), uint64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltul", int32_t(0), int64_t(-2), uint64_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltul", int32_t(0), uint64_t(8382) << 31, uint64_t(2398) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltul", int32_t(1), uint64_t(2938) << 31, uint64_t(8382) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(0), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(1), 0.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(1), -2.0f, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(0), 5.68e27f, 5.67e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(1), 5.67e27f, 5.68e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(0), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(1), 0.0, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(1), -2.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(0), 5.68e27, 5.67e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(1), 5.67e27, 5.68e27);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmplei", int32_t(1), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplei", int32_t(1), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplei", int32_t(1), int32_t(-2), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplei", int32_t(0), int32_t(8382), int32_t(2398));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplei", int32_t(1), int32_t(2398), int32_t(8382));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleui", int32_t(1), uint32_t(0), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleui", int32_t(1), uint32_t(0), uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleui", int32_t(0), int32_t(-2), uint32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleui", int32_t(0), uint32_t(8382), uint32_t(2398));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleui", int32_t(1), uint32_t(2398), uint32_t(8382));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmplel", int32_t(1), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplel", int32_t(1), int64_t(0), int64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplel", int32_t(1), int64_t(-2), int64_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplel", int32_t(0), int64_t(8382) << 31, int64_t(2398) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplel", int32_t(1), int64_t(2938) << 31, int64_t(8382) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleul", int32_t(1), uint64_t(0), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleul", int32_t(1), uint64_t(0), uint64_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleul", int32_t(0), int64_t(-2), uint64_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleul", int32_t(0), uint64_t(8382) << 31, uint64_t(2398) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpleul", int32_t(1), uint64_t(2938) << 31, uint64_t(8382) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(1), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(1), 0.0f, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(1), -2.0f, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(0), 5.68e27f, 5.67e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(1), 5.67e27f, 5.68e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(1), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(1), 0.0, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(1), -2.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(0), 5.68e27, 5.67e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(1), 5.67e27, 5.68e27);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgti", int32_t(0), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgti", int32_t(1), int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgti", int32_t(1), int32_t(2), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgti", int32_t(0), int32_t(2398), int32_t(8382));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgti", int32_t(1), int32_t(8382), int32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtui", int32_t(0), uint32_t(0), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtui", int32_t(1), uint32_t(1), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtui", int32_t(0), uint32_t(2), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtui", int32_t(0), uint32_t(2398), uint32_t(8382));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtui", int32_t(1), uint32_t(8382), uint32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtl", int32_t(0), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtl", int32_t(1), int64_t(1), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtl", int32_t(1), int64_t(2), int64_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtl", int32_t(0), int64_t(2398) << 31, int64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtl", int32_t(1), int64_t(8382) << 31, int64_t(2938) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtul", int32_t(0), uint64_t(0), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtul", int32_t(1), uint64_t(1), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtul", int32_t(0), uint64_t(2), int64_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtul", int32_t(0), uint64_t(2398) << 31, uint64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtul", int32_t(1), uint64_t(8382) << 31, uint64_t(2938) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(0), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(1), 1.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(1), 2.0f, -2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(0), 5.67e27f, 5.68e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(1), 5.68e27f, 5.67e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(0), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(1), 1.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(1), 2.0, -2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(0), 5.67e27, 5.68e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(1), 5.68e27, 5.67e27);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgei", int32_t(1), int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgei", int32_t(1), int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgei", int32_t(1), int32_t(2), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgei", int32_t(0), int32_t(2398), int32_t(8382));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgei", int32_t(1), int32_t(8382), int32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeui", int32_t(1), uint32_t(0), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeui", int32_t(1), uint32_t(1), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeui", int32_t(0), uint32_t(2), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeui", int32_t(0), uint32_t(2398), uint32_t(8382));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeui", int32_t(1), uint32_t(8382), uint32_t(2398));

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgel", int32_t(1), int64_t(0), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgel", int32_t(1), int64_t(1), int64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgel", int32_t(1), int64_t(2), int64_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgel", int32_t(0), int64_t(2398) << 31, int64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgel", int32_t(1), int64_t(8382) << 31, int64_t(2938) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeul", int32_t(1), uint64_t(0), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeul", int32_t(1), uint64_t(1), uint64_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeul", int32_t(0), uint64_t(2), int64_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeul", int32_t(0), uint64_t(2398) << 31, uint64_t(8382) << 31);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgeul", int32_t(1), uint64_t(8382) << 31, uint64_t(2938) << 31);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(1), 0.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(1), 1.0f, 0.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(1), 2.0f, -2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(0), 5.67e27f, 5.68e27f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(1), 5.68e27f, 5.67e27f);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(1), 0.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(1), 1.0, 0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(1), 2.0, -2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(0), 5.67e27, 5.68e27);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(1), 5.68e27, 5.67e27);

	// Every comparison with NaN is false, except for !=.
	const float NAN_F = std::nanf("");
	const double NAN_D = std::nan("");

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(0), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(0), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqf", int32_t(0), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(0), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(0), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpeqd", int32_t(0), NAN_D, NAN_D);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(1), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(1), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpnef", int32_t(1), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(1), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(1), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpned", int32_t(1), NAN_D, NAN_D);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(0), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(0), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltf", int32_t(0), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(0), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(0), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpltd", int32_t(0), NAN_D, NAN_D);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(0), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(0), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmplef", int32_t(0), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(0), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(0), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpled", int32_t(0), NAN_D, NAN_D);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(0), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(0), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtf", int32_t(0), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(0), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(0), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgtd", int32_t(0), NAN_D, NAN_D);

	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(0), NAN_F, 1.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(0), 1.0f, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpgef", int32_t(0), NAN_F, NAN_F);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(0), NAN_D, 1.0);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(0), 1.0, NAN_D);
	VALIDATE_FUNCTION_CALL(int32_t, "Cmpged", int32_t(0), NAN_D, NAN_D);

	// The same comparisons, folded by the compiler rather than evaluated by the VM.
	VALIDATE_FUNCTION_CALL(int32_t, "CmpeqConstNaNf", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpeqConstNaNd", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpneConstNaNf", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpneConstNaNd", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpltConstNaNf", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpltConstNaNd", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpleConstNaNf", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpleConstNaNd", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgtConstNaNf", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgtConstNaNd", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgeConstNaNf", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgeConstNaNd", int32_t(0));
}


DEFINE_VM_TEST(PropertyofOperators, "scripts/vm_PropertyofOperators.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofType_12_4", uint32_t(4));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofExpression_12_4", uint32_t(4));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofType_12_4", uint32_t(12));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofExpression_12_4", uint32_t(12));

	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofType_32_16", uint32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofExpression_32_16", uint32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofType_32_16", uint32_t(32));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofExpression_32_16", uint32_t(32));

	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofType_48_16", uint32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofExpression_48_16", uint32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofType_48_16", uint32_t(48));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofExpression_48_16", uint32_t(48));

	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofArray_48_16", uint32_t(16));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofArray_48_16", uint32_t(192));

	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofType_3_1", uint32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofType_3_1", uint32_t(3));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofArray_3_1", uint32_t(12));
}


DEFINE_VM_TEST(Branches, "scripts/vm_Branches.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "ForBreak", int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "And", uint32_t(0), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "And", uint32_t(0), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "And", uint32_t(0), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "And", uint32_t(1), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(uint32_t, "Or", uint32_t(0), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "Or", uint32_t(1), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "Or", uint32_t(1), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "Or", uint32_t(1), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "AndShortCircuit", int32_t(4), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "AndShortCircuit", int32_t(5), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "OrShortCircuit", int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "OrShortCircuit", int32_t(4), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "Ternary", int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Ternary", int32_t(4), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "If", int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "If", int32_t(4), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "IfNot", int32_t(4), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNot", int32_t(5), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAAndNotB", int32_t(4), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAAndNotB", int32_t(5), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAAndNotB", int32_t(5), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAAndNotB", int32_t(5), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAOrNotB", int32_t(4), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAOrNotB", int32_t(4), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAOrNotB", int32_t(4), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotAOrNotB", int32_t(5), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "IfElse", int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfElse", int32_t(4), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "ElseIf", int32_t(6), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ElseIf", int32_t(5), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ElseIf", int32_t(4), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ElseIf", int32_t(4), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "NestedIf", int32_t(7), uint8_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIf", int32_t(6), uint8_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIf", int32_t(5), uint8_t(1), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIf", int32_t(4), uint8_t(1), uint8_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(8), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(5), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(8), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(6), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(8), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(8), int32_t(99));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(7), int32_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchDefault", int32_t(8), int32_t(101));

	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(4), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(5), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(4), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(6), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(4), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(4), int32_t(99));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(7), int32_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNoDefault", int32_t(4), int32_t(101));

	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(9), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(5), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(6), int32_t(8));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(9), int32_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(7), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(8), int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchDefault", int32_t(9), int32_t(12));

	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(4), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(5), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(6), int32_t(8));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(4), int32_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(7), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(8), int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNoDefault", int32_t(4), int32_t(12));

	VALIDATE_FUNCTION_CALL(int32_t, "SwitchBreakThenReturn", int32_t(3), int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchBreakThenReturn", int32_t(1), int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchBreakThenReturn", int32_t(2), int32_t(5), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSectionEndsWithDoWhile", int32_t(6), int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSectionEndsWithDoWhile", int32_t(-1), int32_t(2), int32_t(3));

	VALIDATE_FUNCTION_CALL(int32_t, "While", int32_t(5), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "For", int32_t(5), int32_t(5));

	VALIDATE_FUNCTION_CALL(int32_t, "NestedLoopsWithJumps", int32_t(360), int32_t(5), int32_t(8));

	// Conditions that compare against NaN. The ordinary values prove that each path is reachable.
	const float NAN_F = std::nanf("");
	const double NAN_D = std::nan("");

	VALIDATE_FUNCTION_CALL(int32_t, "IfLtf", int32_t(1), 1.0f, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "IfLtf", int32_t(2), NAN_F, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "IfLtd", int32_t(1), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "IfLtd", int32_t(2), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtf", int32_t(2), 1.0f, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtf", int32_t(1), NAN_F, 2.0f);
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtd", int32_t(2), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtd", int32_t(1), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "TernaryLt", int32_t(1), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "TernaryLt", int32_t(2), NAN_D, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "TernaryNotLt", int32_t(2), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "TernaryNotLt", int32_t(1), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "WhileLt", int32_t(3), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "WhileLt", int32_t(0), NAN_D, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileLt", int32_t(3), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileLt", int32_t(1), NAN_D, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "ForLt", int32_t(3), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "ForLt", int32_t(0), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "AndLt", int32_t(1), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "AndLt", int32_t(0), NAN_D, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "OrLt", int32_t(1), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "OrLt", int32_t(0), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "NotLtAndNotGt", int32_t(0), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "NotLtAndNotGt", int32_t(1), NAN_D, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtOrGt", int32_t(2), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "IfNotLtOrGt", int32_t(1), NAN_D, 2.0);

	VALIDATE_FUNCTION_CALL(int32_t, "ReturnNotLt", int32_t(0), 1.0, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnNotLt", int32_t(1), NAN_D, 2.0);

	// Loops whose condition is false on entry.
	VALIDATE_FUNCTION_CALL(int32_t, "While", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "While", int32_t(0), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "For", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "For", int32_t(0), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhile", int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhile", int32_t(1), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhile", int32_t(5), int32_t(5));

	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileContinue", int32_t(3), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileContinue", int32_t(312), int32_t(12));
	VALIDATE_FUNCTION_CALL(int32_t, "ForContinue", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ForContinue", int32_t(205), int32_t(5));

	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(6), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(5), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(5), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(6), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(6), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(6), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(7), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchSharedSection", int32_t(6), int32_t(7));

	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(4), int32_t(-101));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(5), int32_t(-100));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(4), int32_t(-99));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(4), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(6), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(4), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(7), int32_t(50));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchNegative", int32_t(4), int32_t(51));

	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNegative", int32_t(4), int32_t(-4));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNegative", int32_t(5), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNegative", int32_t(6), int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNegative", int32_t(7), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNegative", int32_t(4), int32_t(0));

	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchExtremes", int32_t(5), BOND_INT_MIN);
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchExtremes", int32_t(4), BOND_INT_MIN + 1);
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchExtremes", int32_t(4), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchExtremes", int32_t(4), BOND_INT_MAX - 1);
	VALIDATE_FUNCTION_CALL(int32_t, "LookupSwitchExtremes", int32_t(6), BOND_INT_MAX);

	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(4), BOND_INT_MIN);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(4), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(4), BOND_INT_MAX - 3);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(5), BOND_INT_MAX - 2);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(6), BOND_INT_MAX - 1);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMax", int32_t(7), BOND_INT_MAX);

	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(5), BOND_INT_MIN);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(6), BOND_INT_MIN + 1);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(7), BOND_INT_MIN + 2);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(4), BOND_INT_MIN + 3);
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(4), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "TableSwitchNearMin", int32_t(4), BOND_INT_MAX);
}


DEFINE_VM_TEST(Pointers, "scripts/vm_Pointers.bond")
{
	using namespace Bond;

	int32_t oneD[8];
	memset(oneD, 0, sizeof(oneD));

	vm.CallVoidFunction("SetValueAt_3", &oneD, int32_t(7));
	ASSERT_FORMAT(oneD[3] == 7, "Expected 7, but was %" BOND_PRId32 ".", oneD[3]);
	ASSERT_MESSAGE((oneD[1] == 0) && (oneD[2] == 0) && (oneD[4] == 0) && (oneD[5] == 0),
		"Memory stomp by SetValueAt_3() detected.");

	vm.CallVoidFunction("SetValueAt", &oneD, int32_t(5), int32_t(864));
	ASSERT_FORMAT(oneD[5] == 864, "Expected 864, but was %" BOND_PRId32 ".", oneD[5]);
	ASSERT_MESSAGE((oneD[3] == 7) && (oneD[4] == 0) && (oneD[6] == 0) && (oneD[7] == 0),
		"Memory stomp by SetValueAt() detected.");

	oneD[4] = 2468;
	VALIDATE_FUNCTION_CALL(int32_t, "GetValueAt_4", oneD[4], &oneD);

	oneD[6] = 753;
	VALIDATE_FUNCTION_CALL(int32_t, "GetValueAt", oneD[6], &oneD, int32_t(6));

	int32_t twoD[7][13];
	memset(twoD, 0, sizeof(twoD));

	vm.CallVoidFunction("SetValue2DAt_4_9", &twoD, int32_t(901));
	ASSERT_FORMAT(twoD[4][9] == 901, "Expected 901, but was %" BOND_PRId32 ".", twoD[4][9]);
	ASSERT_MESSAGE((twoD[3][8] == 0) && (twoD[3][9] == 0) && (twoD[3][10] == 0) &&
		(twoD[4][8] == 0) && (twoD[4][10] == 0) &&
		(twoD[5][8] == 0) && (twoD[5][9] == 0) && (twoD[5][10] == 0),
		"Memory stomp by SetValue2DAt_4_9() detected.");

	vm.CallVoidFunction("SetValue2DAt", &twoD, int32_t(2), int32_t(4), int32_t(98973));
	ASSERT_FORMAT(twoD[2][4] == 98973, "Expected 98973, but was %" BOND_PRId32 ".", twoD[2][4]);
	ASSERT_MESSAGE((twoD[1][3] == 0) && (twoD[1][4] == 0) && (twoD[1][5] == 0) &&
		(twoD[2][3] == 0) && (twoD[2][5] == 0) &&
		(twoD[3][3] == 0) && (twoD[3][4] == 0) && (twoD[3][5] == 0),
		"Memory stomp by SetValue2DAt() detected.");

	twoD[1][12] = 1357;
	VALIDATE_FUNCTION_CALL(int32_t, "GetValue2DAt_1_12", twoD[1][12], &twoD);

	twoD[6][11] = 9182;
	VALIDATE_FUNCTION_CALL(int32_t, "GetValue2DAt", twoD[6][11], &twoD, int32_t(6), int32_t(11));

	VALIDATE_FUNCTION_CALL(const void *, "PointerOffset", &twoD[1][2] + 9, &twoD[1][2], int32_t(9));
	// The pointer is never dereferenced, so compute the expected address with integer arithmetic.
	const char *uintOffsetBase = reinterpret_cast<const char *>(&twoD[0][0]);
	const char *uintOffsetResult = reinterpret_cast<const char *>(reinterpret_cast<uintptr_t>(uintOffsetBase) + uintptr_t(0x80000000u));
	VALIDATE_FUNCTION_CALL(const void *, "UIntPointerOffset", uintOffsetResult, uintOffsetBase, uint32_t(0x80000000u));
	VALIDATE_FUNCTION_CALL(int32_t, "LocalPointerDifference", int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerDifference", int32_t(&twoD[6][9] - &twoD[1][3]), &twoD[6][9], &twoD[1][3]);

	uint8_t aggregate[500000];
	VALIDATE_FUNCTION_CALL(const void *, "SmallStructPointerOffset", &aggregate[5 * 32], aggregate, int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "SmallStructPointerDifference", 9, &aggregate[9 * 32], aggregate);

	VALIDATE_FUNCTION_CALL(const void *, "LargeStructPointerOffset", &aggregate[4 * 100000], aggregate, int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "LargeStructPointerDifference", 3, &aggregate[3 * 100000], aggregate);

	VALIDATE_FUNCTION_CALL(const void *, "PreincPointerParam", &oneD[5], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "PostincPointerParam", &oneD[4], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "PredecPointerParam", &oneD[3], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "PostdecPointerParam", &oneD[4], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "AddToPointerParam", &oneD[6], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "SubFromPointerParam", &oneD[2], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "PredecLocalPointer", &oneD[3], &oneD[4]);
	VALIDATE_FUNCTION_CALL(const void *, "PostdecLocalPointer", &oneD[3], &oneD[4]);
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementPointerMember", int32_t(0));

	const int32_t *oneDPtr = &oneD[4];
	VALIDATE_FUNCTION_CALL(const void *, "PredecIndirectPointer", &oneD[3], &oneDPtr);
	ASSERT_MESSAGE(oneDPtr == &oneD[3], "PredecIndirectPointer() did not store the decremented pointer.");
	VALIDATE_FUNCTION_CALL(const void *, "PostdecIndirectPointer", &oneD[3], &oneDPtr);
	ASSERT_MESSAGE(oneDPtr == &oneD[2], "PostdecIndirectPointer() did not store the decremented pointer.");

	VALIDATE_FUNCTION_CALL(const void *, "PredecLargeStructPointer", &aggregate[2 * 100000], &aggregate[3 * 100000]);
	VALIDATE_FUNCTION_CALL(const void *, "PostdecLargeStructPointer", &aggregate[2 * 100000], &aggregate[3 * 100000]);

	VALIDATE_FUNCTION_CALL(int32_t, "LocalAlignment", int32_t(64));
	VALIDATE_FUNCTION_CALL(int32_t, "LocalOverlap", int32_t(1));

	VALIDATE_FUNCTION_CALL(uint32_t, "PointersAndConstantFolding", uint32_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "AddressOfLocalArray", int32_t(24));
	VALIDATE_FUNCTION_CALL(int32_t, "AddressOfLocalArrayIsElementAddress", int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "SizeofDereferencedArrayPointer", uint32_t(12));
	VALIDATE_FUNCTION_CALL(int32_t, "AddressOfGlobalArray", int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "AddressOfMemberArray", int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "AddressOfSubArray", int32_t(21));
}


DEFINE_VM_TEST(CompoundAssignmentOperators, "scripts/vm_CompoundAssignmentOperators.bond")
{
	using namespace Bond;

	int32_t i = -97; int32_t oi = 27; int32_t ri = i + oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Addi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	uint32_t u = 97; uint32_t ou = 27; uint32_t ru = u + ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Addi", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	int64_t l = -(int64_t(97) << 40); int64_t ol = int64_t(27) << 40; int64_t rl = l + ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Addl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	uint64_t ul = uint64_t(97) << 40; uint64_t oul = uint64_t(27) << 40; uint64_t rul = ul + oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Addl", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	float f = -97.0f; float of = 27.0f; float rf = f + of;
	VALIDATE_FUNCTION_CALL(float, "Addf", rf, &f, of);
	ASSERT_FORMAT(f == rf, "Expected %f, but was %f.", rf, f);

	double d = -97.0; double od = 27.0; double rd = d + od;
	VALIDATE_FUNCTION_CALL(double, "Addd", rd, &d, od);
	ASSERT_FORMAT(d == rd, "Expected %f, but was %f.", rd, d);


	i = -85; oi = 39; ri = i - oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Subi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	u = 85; ou = 39; ru = u - ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Subi", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = -(int64_t(85) << 40); ol = int64_t(39) << 40; rl = l - ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Subl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	ul = uint64_t(85) << 40; oul = uint64_t(39) << 40; rul = ul - oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Subl", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	f = -85.0f; of = 39.0f; rf = f - of;
	VALIDATE_FUNCTION_CALL(float, "Subf", rf, &f, of);
	ASSERT_FORMAT(f == rf, "Expected %f, but was %f.", rf, f);

	d = -85.0; od = 39.0; rd = d - od;
	VALIDATE_FUNCTION_CALL(double, "Subd", rd, &d, od);
	ASSERT_FORMAT(d == rd, "Expected %f, but was %f.", rd, d);


	i = -48; oi = 135; ri = i * oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Muli", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	u = 48; ou = 135; ru = u * ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Mului", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	u = 0xFFFFFFFFu; ou = 3; ru = u * ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Mului", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = -(int64_t(48) << 40); ol = int64_t(135) << 40; rl = l * ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Mull", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	ul = uint64_t(48) << 40; oul = uint64_t(135) << 40; rul = ul * oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Mulul", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	ul = ~uint64_t(0); oul = 3; rul = ul * oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Mulul", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	f = -48.0f; of = 135.0f; rf = f * of;
	VALIDATE_FUNCTION_CALL(float, "Mulf", rf, &f, of);
	ASSERT_FORMAT(f == rf, "Expected %f, but was %f.", rf, f);

	d = -48.0; od = 135.0; rd = d * od;
	VALIDATE_FUNCTION_CALL(double, "Muld", rd, &d, od);
	ASSERT_FORMAT(d == rd, "Expected %f, but was %f.", rd, d);


	i = -10; oi = 3; ri = i / oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Divi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	u = 10; ou = 3; ru = u / ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Divui", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = -(int64_t(10) << 40); ol = int64_t(3); rl = l / ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Divl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	ul = uint64_t(10) << 40; oul = uint64_t(3); rul = ul / oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Divul", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	f = -10.0f; of = 3.0f; rf = f / of;
	VALIDATE_FUNCTION_CALL(float, "Divf", rf, &f, of);
	ASSERT_FORMAT(f == rf, "Expected %f, but was %f.", rf, f);

	d = -10.0; od = 3.0; rd = d / od;
	VALIDATE_FUNCTION_CALL(double, "Divd", rd, &d, od);
	ASSERT_FORMAT(d == rd, "Expected %f, but was %f.", rd, d);


	i = -10; oi = 3; ri = i % oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Remi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	u = 10; ou = 3; ru = u % ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Remui", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = -(int64_t(10) << 40); ol = int64_t(34); rl = l % ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Reml", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	ul = uint64_t(10) << 40; oul = uint64_t(34); rul = ul % oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Remul", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);


	i = 7; oi = 7; ri = i << oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Lshi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	l = 7; ol = 50; rl = l << ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Lshl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);


	i = -(int32_t(1) << 20); oi = 16; ri = i >> oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Rshi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	u = uint32_t(-(int32_t(1) << 20)); ou = 16; ru = u >> ou;
	VALIDATE_FUNCTION_CALL(uint32_t, "Rshui", ru, &u, ou);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = -(int64_t(1) << 20); ol = 16; rl = l >> ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Rshl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);

	ul = uint64_t(-(int64_t(1) << 20)); oul = 16; rul = ul >> oul;
	VALIDATE_FUNCTION_CALL(uint64_t, "Rshul", rul, &ul, oul);
	ASSERT_FORMAT(ul == rul, "Expected %" BOND_PRIu64 ", but was %" BOND_PRIu64 ".", rul, ul);

	u = 0x80000000; oi = 4; ru = 0x08000000;
	VALIDATE_FUNCTION_CALL(uint32_t, "RshuiInt", ru, &u, oi);
	ASSERT_FORMAT(u == ru, "Expected %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".", ru, u);

	l = 1; oi = 40; rl = int64_t(1) << 40;
	VALIDATE_FUNCTION_CALL(int64_t, "LshlInt", rl, &l, oi);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);


	i = 0xfff0; oi = 0xff; ri = i & oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Andi", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	l = int64_t(0xfff0) << 31; ol = int64_t(0xff) << 31; rl = l & ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Andl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);


	i = 0xfff0; oi = 0xff; ri = i | oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Ori", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	l = int64_t(0xfff0) << 31; ol = int64_t(0xff) << 31; rl = l | ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Orl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);


	i = 0xfff0; oi = 0xff; ri = i ^ oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Xori", ri, &i, oi);
	ASSERT_FORMAT(i == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, i);

	l = int64_t(0xfff0) << 31; ol = int64_t(0xff) << 31; rl = l ^ ol;
	VALIDATE_FUNCTION_CALL(int64_t, "Xorl", rl, &l, ol);
	ASSERT_FORMAT(l == rl, "Expected %" BOND_PRId64 ", but was %" BOND_PRId64 ".", rl, l);


	VALIDATE_FUNCTION_CALL(int32_t, "AddFloatToLocal", int32_t(-3 + 0.5f), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "SubDoubleFromLocal", int32_t(3 - 0.5), int32_t(3));

	VALIDATE_FUNCTION_CALL(int32_t, "AddToParam", int32_t(2), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "SubFromParamValue", int32_t(-10), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int64_t, "AddToLongParam", (int64_t(3) << 40) + 100, int64_t(3) << 40);
	VALIDATE_FUNCTION_CALL(int64_t, "SubFromLongParamValue", (int64_t(3) << 40) - 100, int32_t(1), int64_t(3) << 40);

	VALIDATE_FUNCTION_CALL(int32_t, "IncrementArrayElement", int32_t(0), int32_t(-13));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementCharElement", int32_t(0), int32_t(50));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementCharElement", int32_t(0), int32_t(126));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementFarLocal", int32_t(0), int32_t(-13));
	VALIDATE_FUNCTION_CALL(int32_t, "SelfIncrementFrameLocations", int32_t(0), int32_t(-13));
	VALIDATE_FUNCTION_CALL(int32_t, "SelfIncrementFrameLocations", int32_t(0), int32_t(BOND_INT_MAX));
	VALIDATE_FUNCTION_CALL(int32_t, "SelfIncrementFallbacks", int32_t(0), int32_t(-13));
}


DEFINE_VM_TEST(FunctionCalls, "scripts/vm_FunctionCalls.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(uint32_t, "FibonacciRecursive", uint32_t(6765), uint32_t(20));
	VALIDATE_FUNCTION_CALL(uint32_t, "TestSetCharValue", uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "StrangeMath", int32_t((10 + 40) - (30 + 80)), int32_t(10), int32_t(40), int32_t(30), int32_t(80));
	VALIDATE_FUNCTION_CALL(int32_t, "TestOverAlignedFrames", int32_t(
		(-3 + 1000 - 200 + 50000) +
		(1 + (-4 + 1000 - 300 + 60000)) +
		(-5 - 400 + 70000) +
		(2 + (3 + (-6 - 500 + 80000)))));
}


DEFINE_VM_TEST(Structs, "scripts/vm_Structs.bond")
{
	using namespace Bond;

	Char3 c3;
	memset(&c3, 0, sizeof(c3));
	vm.CallVoidFunction("SetChar3", &c3, int8_t(45), int8_t(-56), int8_t(67));
	ASSERT_FORMAT(c3.x == 45, "Expected 45, but was %" BOND_PRId32 ".", c3.x);
	ASSERT_FORMAT(c3.y == -56, "Expected -56, but was %" BOND_PRId32 ".", c3.y);
	ASSERT_FORMAT(c3.z == 67, "Expected 67, but was %" BOND_PRId32 ".", c3.z);
	ASSERT_FORMAT(c3.padding == 0, "Expected 0, but was %" BOND_PRId32 ".", c3.padding);

	VALIDATE_FUNCTION_CALL(int32_t, "GetChar3X", int32_t(45), c3);
	VALIDATE_FUNCTION_CALL(int32_t, "GetChar3Y", int32_t(-56), c3);
	VALIDATE_FUNCTION_CALL(int32_t, "GetChar3Z", int32_t(67), c3);

	Char3Pair char3Pair;
	vm.CallVoidFunction("SetChar3PairX", &char3Pair, int8_t(23), int8_t(32));
	ASSERT_FORMAT(char3Pair.first.x == 23, "Expected 23, but was %" BOND_PRId32 ".", char3Pair.first.x);
	ASSERT_FORMAT(char3Pair.second.x == 32, "Expected 32, but was %" BOND_PRId32 ".", char3Pair.second.x);

	VALIDATE_FUNCTION_CALL(uint32_t, "InitializeChar3Pair", uint32_t(1));

	Vector3 v3a;
	Vector3 v3b;
	Vector3 v3c;
	memset(&v3a, 0, sizeof(v3a));
	vm.CallVoidFunction("SetVector3", &v3a, int32_t(11), int32_t(-12), int32_t(13));
	ASSERT_FORMAT(v3a.x == 11, "Expected 11, but was %" BOND_PRId32 ".", v3a.x);
	ASSERT_FORMAT(v3a.y == -12, "Expected -12, but was %" BOND_PRId32 ".", v3a.y);
	ASSERT_FORMAT(v3a.z == 13, "Expected 13, but was %" BOND_PRId32 ".", v3a.z);

	v3a.x = 88;
	v3a.y = 888;
	v3a.z = 8888;
	const char *vector3GetX[] = {"Vector3", "GetX", nullptr};
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3X", v3a.x, v3a);
	VALIDATE_FUNCTION_CALL(int32_t, QualifiedName(vector3GetX), v3a.x, &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3Y", v3a.y, v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.GetY", v3a.y, &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3Z", v3a.z, v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.GetZ", v3a.z, &v3a);

	v3a.x = 2;
	v3a.y = 3;
	v3a.z = 4;
	v3b.x = 5;
	v3b.y = -6;
	v3b.z = 7;
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.Dot", int32_t(20), &v3a, &v3b);

	vm.CallFunction("ConstructVector3", &v3a, int32_t(99), int32_t(-100), int32_t(101));
	ASSERT_FORMAT(v3a.x == 99, "Expected 99, but was %" BOND_PRId32 ".", v3a.x);
	ASSERT_FORMAT(v3a.y == -100, "Expected -100, but was %" BOND_PRId32 ".", v3a.y);
	ASSERT_FORMAT(v3a.z == 101, "Expected 101, but was %" BOND_PRId32 ".", v3a.z);

	vm.CallFunction("ConstructVector3Indirect", &v3a, int32_t(102), int32_t(-103), int32_t(104));
	ASSERT_FORMAT(v3a.x == 102, "Expected 102, but was %" BOND_PRId32 ".", v3a.x);
	ASSERT_FORMAT(v3a.y == -103, "Expected -103, but was %" BOND_PRId32 ".", v3a.y);
	ASSERT_FORMAT(v3a.z == 104, "Expected 104, but was %" BOND_PRId32 ".", v3a.z);

	VALIDATE_FUNCTION_CALL(int32_t, "ConstructVector3AndGetY", int32_t(12321), int32_t(12321));

	v3a.x = 31;
	v3a.y = 32;
	v3a.z = 33;
	v3b.x = 41;
	v3b.y = 42;
	v3b.z = 43;
	v3c.x = 51;
	v3c.y = 52;
	v3c.z = 53;

	vm.CallFunction("SelectVector3", &v3c, uint8_t(1), v3a, v3b);
	ASSERT_FORMAT(v3c.x == 31, "Expected 31, but was %" BOND_PRId32 ".", v3c.x);
	ASSERT_FORMAT(v3c.y == 32, "Expected 32, but was %" BOND_PRId32 ".", v3c.y);
	ASSERT_FORMAT(v3c.z == 33, "Expected 33, but was %" BOND_PRId32 ".", v3c.z);

	vm.CallFunction("SelectVector3", &v3c, uint8_t(0), v3a, v3b);
	ASSERT_FORMAT(v3c.x == 41, "Expected 41, but was %" BOND_PRId32 ".", v3c.x);
	ASSERT_FORMAT(v3c.y == 42, "Expected 42, but was %" BOND_PRId32 ".", v3c.y);
	ASSERT_FORMAT(v3c.z == 43, "Expected 43, but was %" BOND_PRId32 ".", v3c.z);

	// Arrays of structs passed by pointer and indexed. Elements 0 and 5 are guards.
	Vector3 v3Array[6];
	for (int32_t i = 0; i < 6; ++i)
	{
		v3Array[i].x = i;
		v3Array[i].y = 10 * i;
		v3Array[i].z = 100 * i;
	}
	VALIDATE_FUNCTION_CALL(int32_t, "SumVector3Array", int32_t(111 * (1 + 2 + 3 + 4)), &v3Array[1], uint32_t(4));
	vm.CallVoidFunction("ScaleVector3Array", &v3Array[1], uint32_t(4), int32_t(-3));
	for (int32_t i = 0; i < 6; ++i)
	{
		const int32_t scale = ((i == 0) || (i == 5)) ? 1 : -3;
		ASSERT_FORMAT((v3Array[i].x == (scale * i)) && (v3Array[i].y == (scale * 10 * i)) && (v3Array[i].z == (scale * 100 * i)),
			"Element %" BOND_PRId32 ": expected (%" BOND_PRId32 ", %" BOND_PRId32 ", %" BOND_PRId32 "), but was (%" BOND_PRId32 ", %" BOND_PRId32 ", %" BOND_PRId32 ").",
			i, scale * i, scale * 10 * i, scale * 100 * i, v3Array[i].x, v3Array[i].y, v3Array[i].z);
	}

	// Struct returns larger than 16 bytes.
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofLarge", uint32_t(sizeof(Large)));
	Large large;
	memset(&large, 0, sizeof(large));
	vm.CallFunction("MakeLarge", &large, int32_t(70));
	ASSERT_MESSAGE((large.a == 70) && (large.b == 71) && (large.c == 72) && (large.d == 73) && (large.e == 74) && (large.f == 75),
		"MakeLarge() returned incorrect fields.");
	VALIDATE_FUNCTION_CALL(int32_t, "MakeLargeAndGetE", int32_t(84), int32_t(80));

	const Large largeIn = {-1, -2, -3, -4, -5, -6};
	memset(&large, 0, sizeof(large));
	vm.CallFunction("CopyLarge", &large, largeIn);
	ASSERT_MESSAGE(memcmp(&large, &largeIn, sizeof(Large)) == 0, "CopyLarge() returned incorrect fields.");

	// Over-aligned struct returns.
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofOverAligned", uint32_t(sizeof(OverAligned)));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetAlignofOverAligned", uint32_t(alignof(OverAligned)));
	OverAligned overAligned;
	memset(&overAligned, 0, sizeof(overAligned));
	vm.CallFunction("MakeOverAligned", &overAligned, int32_t(-17), int32_t(29));
	ASSERT_FORMAT(overAligned.x == -17, "Expected -17, but was %" BOND_PRId32 ".", overAligned.x);
	ASSERT_FORMAT(overAligned.y == 29, "Expected 29, but was %" BOND_PRId32 ".", overAligned.y);
	VALIDATE_FUNCTION_CALL(int32_t, "OverAlignedRoundTrip", int32_t(8 * 1000 + 3), int32_t(3), int32_t(8));

	// Self-referential structs. The list built here checks the member offsets that the compiler
	// emits against the native layout.
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofListNode", uint32_t(sizeof(ListNode)));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetSizeofTreeNode", uint32_t(sizeof(TreeNode)));
	ListNode listNodes[3] = {{&listNodes[1], 4}, {&listNodes[2], 50}, {nullptr, 600}};
	VALIDATE_FUNCTION_CALL(int32_t, "SumListNodes", int32_t(654), &listNodes[0]);
	VALIDATE_FUNCTION_CALL(int32_t, "SumListNodes", int32_t(600), &listNodes[2]);
	VALIDATE_FUNCTION_CALL(int32_t, "BuildAndSumListNodes", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "BuildAndSumListNodes", int32_t(36), int32_t(8));
	VALIDATE_FUNCTION_CALL(int32_t, "BuildAndSumReverseListNodes", int32_t(150), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "BuildAndSumTree", int32_t(1 + 2 + 4 + 8));
	VALIDATE_FUNCTION_CALL(int32_t, "TeamRoundTrip", int32_t(42));
}


// Matches the native BytesN<N, 1> structs of vm_BlockCopies.bond.
template <size_t N>
struct BlockBytes
{
	uint8_t mBytes[N];
};


// Mirrors HashBytes() in vm_BlockCopies.bond, where char is signed.
static int32_t HashBlockBytes(const uint8_t *bytes, size_t size)
{
	int32_t hash = 17;
	for (size_t i = 0; i < size; ++i)
	{
		hash = ((hash * 31) + (int32_t(int8_t(bytes[i])) + 128)) % 1000003;
	}
	return hash;
}


// Checks that the guard bytes on either side of a block of the given size at the given offset in
// the buffer were left untouched.
static bool BlockGuardsIntact(const uint8_t *buffer, size_t bufferSize, size_t offset, size_t size, uint8_t guard)
{
	for (size_t i = 0; i < bufferSize; ++i)
	{
		if (((i < offset) || (i >= (offset + size))) && (buffer[i] != guard))
		{
			return false;
		}
	}
	return true;
}


template <size_t N>
void ValidateBlockCopies(Bond::VM &vm)
{
	using Block = BlockBytes<N>;
	const uint8_t GUARD = 0xa5;
	const size_t GUARD_SIZE = 16;
	// An odd offset, so that the VM's copies to and from the buffers are unaligned.
	const size_t OFFSET = GUARD_SIZE + 1;
	const unsigned size = unsigned(N);
	char name[32];

	// MakeBytesN: memzero and returnmem, into a block surrounded by guard bytes.
	uint8_t made[N + (2 * GUARD_SIZE) + 1];
	memset(made, GUARD, sizeof(made));
	const int32_t seed = -int32_t(N);
	snprintf(name, sizeof(name), "MakeBytes%u", size);
	vm.CallFunction(name, reinterpret_cast<Block *>(made + OFFSET), seed);
	for (size_t i = 0; i < N; ++i)
	{
		const uint8_t expected = uint8_t(int8_t(seed + int32_t(i * 7)));
		ASSERT_FORMAT(made[OFFSET + i] == expected, "%s(): byte %u is %u, expected %u.",
			name, unsigned(i), unsigned(made[OFFSET + i]), unsigned(expected));
	}
	ASSERT_FORMAT(BlockGuardsIntact(made, sizeof(made), OFFSET, N, GUARD), "%s() wrote outside the struct.", name);

	// CopyBytesN: memcopy, between two odd addresses.
	uint8_t source[N + 1];
	for (size_t i = 0; i < N; ++i)
	{
		source[i + 1] = uint8_t((i * 13) + N);
	}
	uint8_t copied[N + (2 * GUARD_SIZE) + 1];
	memset(copied, GUARD, sizeof(copied));
	snprintf(name, sizeof(name), "CopyBytes%u", size);
	vm.CallVoidFunction(name, reinterpret_cast<Block *>(copied + OFFSET), reinterpret_cast<const Block *>(source + 1));
	ASSERT_FORMAT(memcmp(copied + OFFSET, source + 1, N) == 0, "%s() copied incorrect bytes.", name);
	ASSERT_FORMAT(BlockGuardsIntact(copied, sizeof(copied), OFFSET, N, GUARD), "%s() wrote outside the struct.", name);

	// PassBytesN and PassBytesNAlign: loadmem, then invoke or invokealign.
	const int32_t hash = HashBlockBytes(source + 1, N);
	snprintf(name, sizeof(name), "PassBytes%u", size);
	VALIDATE_FUNCTION_CALL(int32_t, name, hash, reinterpret_cast<const Block *>(source + 1));
	snprintf(name, sizeof(name), "PassBytes%uAlign", size);
	VALIDATE_FUNCTION_CALL(int32_t, name, int32_t(hash + 1000), reinterpret_cast<const Block *>(source + 1));

	// ZeroBytesN: memzero over guard bytes, checked by the script.
	snprintf(name, sizeof(name), "ZeroBytes%u", size);
	VALIDATE_FUNCTION_CALL(uint32_t, name, uint32_t(1));
}


template <size_t... SIZES>
void ValidateBlockCopiesOfSizes(Bond::VM &vm)
{
	(ValidateBlockCopies<SIZES>(vm), ...);
}


DEFINE_VM_TEST(BlockCopies, "scripts/vm_BlockCopies.bond")
{
	ValidateBlockCopiesOfSizes<1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17>(vm);
}


DEFINE_VM_TEST(Initializers, "scripts/vm_Initializers.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "GetVecXAt", int32_t(121), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "GetVecYAt", int32_t(123), uint32_t(0));

	VALIDATE_FUNCTION_CALL(int32_t, "GetVecXAt", int32_t(125), uint32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "GetVecYAt", int32_t(0), uint32_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "GetVecXAt", int32_t(127), uint32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "GetVecYAt", int32_t(129), uint32_t(2));

	VALIDATE_FUNCTION_CALL(int32_t, "GetVecXAt", int32_t(0), uint32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "GetVecYAt", int32_t(0), uint32_t(3));

	VALIDATE_FUNCTION_CALL(uint32_t, "GetCollectionSize", uint32_t(4));

	const int32_t *vectors = nullptr;
	vm.CallFunction("GetCollectionVectors", &vectors);

	ASSERT_FORMAT(vectors[0] == 121, "Expected 121, but was %" BOND_PRId32 ".", vectors[0]);
	ASSERT_FORMAT(vectors[1] == 123, "Expected 123, but was %" BOND_PRId32 ".", vectors[1]);
	ASSERT_FORMAT(vectors[2] == 125, "Expected 125, but was %" BOND_PRId32 ".", vectors[2]);
	ASSERT_FORMAT(vectors[3] == 0,   "Expected 0, but was %" BOND_PRId32 ".",   vectors[3]);
	ASSERT_FORMAT(vectors[4] == 127, "Expected 127, but was %" BOND_PRId32 ".", vectors[4]);
	ASSERT_FORMAT(vectors[5] == 129, "Expected 129, but was %" BOND_PRId32 ".", vectors[5]);
	ASSERT_FORMAT(vectors[6] == 0,   "Expected 0, but was %" BOND_PRId32 ".",   vectors[6]);
	ASSERT_FORMAT(vectors[7] == 0,   "Expected 0, but was %" BOND_PRId32 ".",   vectors[7]);

	const char *testStr = nullptr;
	vm.CallFunction("GetTestString", &testStr);
	ASSERT_MESSAGE((testStr != nullptr) && (strcmp(testStr, "Hooray! The test passed!") == 0),
		"GetTestString() return an incorrect string.");

	vm.CallFunction("GetTestString2", &testStr);
	ASSERT_MESSAGE((testStr != nullptr) && (strcmp(testStr, "Hooray! This test passed too!") == 0),
		"GetTestString2() return an incorrect string.");

	VALIDATE_FUNCTION_CALL(int32_t, "TestLocalStringInitializer", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "TestEmptyInitializers", int32_t(1));
}


namespace
{

struct GlobalPoint
{
	int32_t x;
	int32_t y;
};


enum GlobalColor: int32_t
{
	GLOBAL_RED,
	GLOBAL_GREEN,
	GLOBAL_BLUE
};


// Checks the type of a global, and its value as read by every overload of GetData.
template <typename T>
void ValidateGlobal(const Bond::CodeSegment &codeSegment, const char *name, Bond::SignatureType type, T expected)
{
	const Bond::DataEntry *entry = codeSegment.FindDataEntry(name);
	ASSERT_FORMAT(entry != nullptr, "Global '%s' not found.", name);
	ASSERT_FORMAT(entry->mType == uint32_t(type), "Global '%s' has type %d, expected %d.", name, int(entry->mType), int(type));
	ASSERT_FORMAT(entry->mSize == sizeof(T), "Global '%s' has size %d, expected %d.", name, int(entry->mSize), int(sizeof(T)));
	ASSERT_FORMAT(codeSegment.GetData<T>(name) == expected, "Global '%s' has the wrong value.", name);
	ASSERT_FORMAT(&codeSegment.GetData<T>(entry->mName) == entry->mData, "Global '%s' has the wrong address by qualified name.", name);
	ASSERT_FORMAT(&codeSegment.GetData<T>(*entry) == entry->mData, "Global '%s' has the wrong address by entry.", name);
}

}


DEFINE_VM_TEST(GlobalData, "scripts/vm_GlobalData.bond")
{
	using namespace Bond;

	const CodeSegment &codeSegment = vm.GetCodeSegment();

	ValidateGlobal(codeSegment, "BOOL_VALUE", SIG_BOOL, true);
	ValidateGlobal(codeSegment, "CHAR_VALUE", SIG_CHAR, int8_t(-12));
	ValidateGlobal(codeSegment, "UCHAR_VALUE", SIG_UCHAR, uint8_t(212));
	ValidateGlobal(codeSegment, "SHORT_VALUE", SIG_SHORT, int16_t(-1234));
	ValidateGlobal(codeSegment, "USHORT_VALUE", SIG_USHORT, uint16_t(54321));
	ValidateGlobal(codeSegment, "INT_VALUE", SIG_INT, int32_t(-123456));
	ValidateGlobal(codeSegment, "UINT_VALUE", SIG_UINT, uint32_t(3456789012u));
	ValidateGlobal(codeSegment, "LONG_VALUE", SIG_LONG, int64_t(-12345678901));
	ValidateGlobal(codeSegment, "ULONG_VALUE", SIG_ULONG, uint64_t(12345678901u));
	ValidateGlobal(codeSegment, "FLOAT_VALUE", SIG_FLOAT, 1.5f);
	ValidateGlobal(codeSegment, "DOUBLE_VALUE", SIG_DOUBLE, -2.25);
	ValidateGlobal(codeSegment, "ENUM_VALUE", SIG_INT, GLOBAL_BLUE);
	ValidateGlobal(codeSegment, "COMPUTED_VALUE", SIG_INT, int32_t(144));
	ValidateGlobal(codeSegment, "Outer.Inner.NESTED_VALUE", SIG_INT, int32_t(77));

	const GlobalPoint &point = codeSegment.GetData<GlobalPoint>("POINT_VALUE");
	ASSERT_MESSAGE((point.x == 3) && (point.y == 4), "POINT_VALUE has the wrong value.");
	ValidateGlobal(codeSegment, "POINTER_VALUE", SIG_POINTER, &point);
	ASSERT_MESSAGE(strcmp(codeSegment.GetData<const char *>("STRING_VALUE"), "global string") == 0, "STRING_VALUE has the wrong value.");

	const int32_t (&values)[4] = codeSegment.GetData<int32_t[4]>("ARRAY_VALUE");
	ASSERT_MESSAGE((values[0] == 10) && (values[1] == 20) && (values[2] == 30) && (values[3] == 40), "ARRAY_VALUE has the wrong value.");

	// Integers match regardless of signedness.
	ASSERT_MESSAGE(codeSegment.GetData<uint32_t>("INT_VALUE") == uint32_t(-123456), "INT_VALUE has the wrong unsigned value.");

	const char *const missingElements[] = {"Outer", "MISSING", nullptr};
	const QualifiedName missingName(missingElements);
	ASSERT_BOND_EXCEPTION(Exception::UNRESOLVED_SYMBOL, "Failed to look up data 'Outer.MISSING'.", codeSegment.GetData<int32_t>("Outer.MISSING"));
	ASSERT_BOND_EXCEPTION(Exception::UNRESOLVED_SYMBOL, "Failed to look up data 'Outer.MISSING'.", codeSegment.GetData<int32_t>(missingName));

#if BOND_RUNTIME_CHECKS_ENABLED
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'INT_VALUE' using wrong type. Expected 'int32_t'.", codeSegment.GetData<int64_t>("INT_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'INT_VALUE' using wrong type.", codeSegment.GetData<float>("INT_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'FLOAT_VALUE' using wrong type.", codeSegment.GetData<int32_t>("FLOAT_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'LONG_VALUE' using wrong type.", codeSegment.GetData<const void *>("LONG_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'POINTER_VALUE' using wrong type.", codeSegment.GetData<uintptr_t>("POINTER_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'ARRAY_VALUE' using wrong type. Expected 'aggr<16>'.", codeSegment.GetData<GlobalPoint>("ARRAY_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'ARRAY_VALUE' using wrong type.", codeSegment.GetData<int32_t[3]>("ARRAY_VALUE"));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access data 'Outer.Inner.NESTED_VALUE' using wrong type.", codeSegment.GetData<int32_t[1]>("Outer.Inner.NESTED_VALUE"));
#endif
}


DEFINE_VM_TEST(Enums, "scripts/vm_Enums.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "GetImplicitTwo", int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "GetExplicitA", int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "GetExplicitB", int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "GetExplicitC", int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "GetExplicitD", int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "GetExplicitE", int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "GetNestedB", int32_t(40));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchOnEnum", int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchOnEnum", int32_t(2), int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchOnEnum", int32_t(3), int32_t(40));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchOnEnum", int32_t(0), int32_t(5));
	VALIDATE_FUNCTION_CALL(uint32_t, "GetArrayLength", uint32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "GetEnumLocal", int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "GetEnumParameterAndReturn", int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "GetEnumStructMember", int32_t(-1));
}


DEFINE_VM_TEST(ArithmeticConversions, "scripts/vm_ArithmeticConversions.bond")
{
	using namespace Bond;

	// The usual arithmetic conversions: an int operand converts to the unsigned type of the other operand.
	VALIDATE_FUNCTION_CALL(uint32_t, "DivuiByIntConstant", uint32_t(1500000000u), uint32_t(3000000000u));
	VALIDATE_FUNCTION_CALL(uint32_t, "RemuiByIntConstant", uint32_t(0), uint32_t(3000000000u));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgtuiIntConstant", int32_t(1), uint32_t(3000000000u));
	VALIDATE_FUNCTION_CALL(uint32_t, "DivuiAssignIntConstant", uint32_t(1500000000u), uint32_t(3000000000u));
	VALIDATE_FUNCTION_CALL(int64_t, "AdduiIntConstantToLong", int64_t(3000000001), uint32_t(3000000000u));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpgtulLongConstant", int32_t(1), uint64_t(10000000000000000000u));
	VALIDATE_FUNCTION_CALL(uint64_t, "DivulByIntConstant", uint64_t(5000000000000000000u), uint64_t(10000000000000000000u));
	VALIDATE_FUNCTION_CALL(int64_t, "AdducUiToLong", int64_t(0), uint8_t(1), BOND_UINT_MAX);

	// The integer promotions: uchar and ushort promote to int.
	VALIDATE_FUNCTION_CALL(int64_t, "SubucToLong", int64_t(-1), uint8_t(1), uint8_t(2));
	VALIDATE_FUNCTION_CALL(double, "SubusToDouble", -1.0, uint16_t(1), uint16_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "DivSubucByIntConstant", int32_t(-2), uint8_t(1), uint8_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "CmpltSubuc", int32_t(1), uint8_t(1), uint8_t(2));
	VALIDATE_FUNCTION_CALL(int64_t, "OffsetBySubuc", int64_t(-1), uint8_t(1), uint8_t(2));

	// Unary operators promote their operand.
	VALIDATE_FUNCTION_CALL(int64_t, "NegucToLong", int64_t(-1), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "NegucToUs", uint32_t(65535), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "BitNotucToLong", int64_t(-2), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "BitNotusToLong", int64_t(-2), uint16_t(1));
	VALIDATE_FUNCTION_CALL(int64_t, "TernaryNegucToLong", int64_t(-1), true, uint8_t(1), uint8_t(2));
	VALIDATE_FUNCTION_CALL(int64_t, "TernaryNegucToLong", int64_t(2), false, uint8_t(1), uint8_t(2));

	// Constant folding of unary operators on promoted operands.
	VALIDATE_FUNCTION_CALL(int32_t, "NegcConstant", int32_t(-97));
	VALIDATE_FUNCTION_CALL(int32_t, "NegsConstant", int32_t(-5));
	VALIDATE_FUNCTION_CALL(int32_t, "BitNotucConstant", int32_t(-2));
	VALIDATE_FUNCTION_CALL(int32_t, "PluscConstant", int32_t(-7));
	VALIDATE_FUNCTION_CALL(int32_t, "NegiMinConstant", BOND_INT_MIN);

	// Results that overflow a narrow type wrap when stored back into it.
	VALIDATE_FUNCTION_CALL(uint32_t, "AddUc", uint32_t(0), uint8_t(255), int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AddUc", uint32_t(255), uint8_t(0), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "AddC", int32_t(-128), int8_t(127), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "AddC", int32_t(127), int8_t(-128), int32_t(-1));
	VALIDATE_FUNCTION_CALL(int32_t, "AddS", int32_t(-32768), int16_t(32767), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "AddS", int32_t(32767), int16_t(-32768), int32_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AddUs", uint32_t(0), uint16_t(65535), int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AddUs", uint32_t(65535), uint16_t(0), int32_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "CastAddUc", uint32_t(0), uint8_t(255), int32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "PreincUc", uint32_t(0), uint8_t(255));
	VALIDATE_FUNCTION_CALL(int32_t, "PredecS", int32_t(32767), int16_t(-32768));

	uint8_t uchars[] = {0, 255, 0};
	vm.CallVoidFunction("IncUcAt", uchars + 1);
	ASSERT_FORMAT(uchars[1] == 0, "Expected 0, but was %" BOND_PRIu32 ".", uint32_t(uchars[1]));
	ASSERT_MESSAGE((uchars[0] == 0) && (uchars[2] == 0), "Memory stomp by IncUcAt() detected.");

	uint16_t ushorts[] = {0, 65535, 0};
	vm.CallVoidFunction("AddAssignUsAt", ushorts + 1, int32_t(2));
	ASSERT_FORMAT(ushorts[1] == 1, "Expected 1, but was %" BOND_PRIu32 ".", uint32_t(ushorts[1]));
	ASSERT_MESSAGE((ushorts[0] == 0) && (ushorts[2] == 0), "Memory stomp by AddAssignUsAt() detected.");
}


DEFINE_VM_TEST(RuntimeErrors, "scripts/vm_RuntimeErrors.bond")
{
	using namespace Bond;

	int32_t intResult = 0;

#if BOND_RUNTIME_CHECKS_ENABLED
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to call function with too few arguments.", vm.CallFunction("AddInts", &intResult, int32_t(1)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to call function with too many arguments.", vm.CallFunction("AddInts", &intResult, int32_t(1), int32_t(2), int32_t(3)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("AddInts", &intResult, 1.0, int32_t(2)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to call a function with incorrect return address type.", vm.CallFunction("GetDouble", &intResult));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to call a non-void function without a return address.", vm.CallVoidFunction("AddInts", int32_t(1), int32_t(2)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));
#endif

	ASSERT_BOND_EXCEPTION(Exception::UNRESOLVED_SYMBOL, "Failed to look up function 'NoSuchFunction'.", vm.CallFunction("NoSuchFunction", &intResult));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, "Stack overflow", vm.CallFunction("Recurse", &intResult, int32_t(0)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	// The native stack runs out first, with the default limit and with a smaller one.
	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, "Native stack overflow\nint RecurseSmall(", vm.CallFunction("RecurseSmall", &intResult, int32_t(0)));
	VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(20), int32_t(20));

	ASSERT_MESSAGE(vm.GetNativeStackLimit() == VM::DEFAULT_NATIVE_STACK_LIMIT, "Unexpected default native stack limit.");
	vm.SetNativeStackLimit(4 * 1024);
	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, "Native stack overflow\nint Countdown(", vm.CallFunction("Countdown", &intResult, int32_t(100)));
	vm.SetNativeStackLimit(VM::DEFAULT_NATIVE_STACK_LIMIT);
	VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(50), int32_t(50));

	// The overflow must be detected when the frame of PassHuge is set up, before loadmem copies the
	// struct past the end of the stack.
	static uint8_t hugeBuffer[131072];
	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, "Stack overflow", vm.CallFunction("PassHuge", &intResult, static_cast<void *>(hugeBuffer)));
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));

	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "VM::GetCallerStackFrame(): No caller stack frame exists.", vm.GetCallerStackFrame());
	const VM &constVm = vm;
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "VM::GetCallerStackFrame(): No caller stack frame exists.", constVm.GetCallerStackFrame());

	vm.CallVoidFunction("DoNothing");
	VALIDATE_FUNCTION_CALL(double, "GetDouble", 1.5);
	VALIDATE_FUNCTION_CALL(int32_t, "AddInts", int32_t(3), int32_t(1), int32_t(2));
}


DEFINE_VM_TEST(UndefinedDivision, "scripts/vm_UndefinedDivision.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "GuardedDivide", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "GuardedRemainder", int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "GuardedMinimum", int32_t(3), false);
	VALIDATE_FUNCTION_CALL(uint32_t, "GuardedUnsigned", uint32_t(4));
	VALIDATE_FUNCTION_CALL(int64_t, "GuardedLong", int64_t(5), false);
	VALIDATE_FUNCTION_CALL(int32_t, "DefinedDivide", int32_t(-6));
}


namespace
{
// An Allocator whose blocks start a given number of bytes past a 64-byte boundary. A VM stack
// allocated from it starts there too, which fixes the padding before an over-aligned frame pointer.
class OffsetAllocator: public Bond::Allocator
{
public:
	static const size_t BLOCK_ALIGNMENT = 64;

	explicit OffsetAllocator(size_t offset): mOffset(offset) {}

	virtual void *Allocate(size_t size) override
	{
		uint8_t *block = static_cast<uint8_t *>(mInner.AllocateAligned(size + BLOCK_ALIGNMENT, BLOCK_ALIGNMENT));
		return (block != nullptr) ? (block + mOffset) : nullptr;
	}

	virtual void *AllocateAligned(size_t size, size_t align) override { return mInner.AllocateAligned(size, align); }

	virtual void Free(void *buffer) override
	{
		if (buffer != nullptr)
		{
			mInner.FreeAligned(static_cast<uint8_t *>(buffer) - mOffset);
		}
	}

	virtual void FreeAligned(void *buffer) override { mInner.FreeAligned(buffer); }

	int GetNumOutstandingAllocations() const { return mInner.GetNumOutstandingAllocations(); }

private:
	Bond::DefaultAllocator mInner;
	size_t mOffset;
};


// Returns the stack size needed for a call to function whose arguments start argBase bytes into a
// stack that starts offset bytes past a 64-byte boundary: up to the frame pointer, which may be
// padded for alignment, then the rest of mFrameExtent. Sets operandStackStart to where the
// function's operand stack starts, which is where the arguments of the calls it makes start.
size_t GetStackRequirement(const Bond::Function &function, size_t offset, size_t argBase, size_t &operandStackStart)
{
	const size_t alignment = size_t(function.mFramePointerAlignment);
	const size_t framePointer = Bond::AlignUp(offset + argBase + function.mArgSize, alignment) - offset;
	operandStackStart = framePointer + function.mLocalSize;
	return framePointer - function.mArgSize + function.mFrameExtent;
}


// Calls function with the argument 5 on VMs whose stacks start offset bytes past a 64-byte boundary
// and hold requiredSize bytes, then one byte fewer. The call must succeed on the first, and return
// expectedResult unless the function returns void, and raise a stack overflow on the second.
void ValidateStackSize(
	const char *assertFile,
	int assertLine,
	const Bond::CodeSegment &codeSegment,
	const Bond::Function &function,
	bool returnsValue,
	int32_t expectedResult,
	size_t offset,
	size_t requiredSize)
{
	using namespace Bond;
	using namespace TestFramework;

	auto call = [&](VM &vm)
	{
		if (returnsValue)
		{
			int32_t result = 0;
			vm.CallFunction(function, &result, int32_t(5));
			Assert(result == expectedResult, assertFile, assertLine,
				"Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", expectedResult, result);
		}
		else
		{
			vm.CallVoidFunction(function, int32_t(5));
		}
	};

	for (size_t stackSize = requiredSize - 1; stackSize <= requiredSize; ++stackSize)
	{
		OffsetAllocator allocator(offset);
		{
			VM vm(allocator, codeSegment, stackSize);
			if (stackSize < requiredSize)
			{
				AssertThrowsBondException(assertFile, assertLine, Exception::STACK_OVERFLOW, "Stack overflow", [&]() { call(vm); });
			}
			else
			{
				call(vm);
			}
		}
		Assert(allocator.GetNumOutstandingAllocations() == 0, assertFile, assertLine, "The VM leaked its stack.");
	}
}


// outerName passes its argument to innerName and returns its result. Checks both calls at the
// stack boundary, from every slot-aligned offset from a 64-byte boundary, so that an over-aligned
// frame meets every padding:
// - innerName called from native code, through Invocation;
// - outerName called from native code, which calls innerName with invoke or invokealign. innerName
//   must reach further up the stack than outerName, so that its frame decides.
void ValidateStackBoundary(
	const char *assertFile,
	int assertLine,
	const Bond::CodeSegment &codeSegment,
	const char *outerName,
	const char *innerName,
	bool returnsValue,
	int32_t expectedResult)
{
	using namespace TestFramework;

	const Bond::Function *outer = codeSegment.FindFunction(outerName);
	const Bond::Function *inner = codeSegment.FindFunction(innerName);
	Assert((outer != nullptr) && (inner != nullptr), assertFile, assertLine,
		"Failed to look up '%s' or '%s'.", outerName, innerName);

	for (size_t offset = 0; offset < OffsetAllocator::BLOCK_ALIGNMENT; offset += size_t(Bond::BOND_SLOT_SIZE))
	{
		size_t operandStackStart = 0;
		const size_t innerAloneSize = GetStackRequirement(*inner, offset, 0, operandStackStart);
		ValidateStackSize(assertFile, assertLine, codeSegment, *inner, returnsValue, expectedResult, offset, innerAloneSize);

		// outerName is called from native code, so its arguments start at the base of the stack. It
		// pushes nothing but innerName's arguments, which start where its operand stack does.
		const size_t outerSize = GetStackRequirement(*outer, offset, 0, operandStackStart);
		size_t innerOperandStackStart = 0;
		const size_t nestedSize = GetStackRequirement(*inner, offset, operandStackStart, innerOperandStackStart);
		Assert(nestedSize > outerSize, assertFile, assertLine,
			"'%s' must need more stack than '%s' for the test to reach its check.", innerName, outerName);
		ValidateStackSize(assertFile, assertLine, codeSegment, *outer, returnsValue, expectedResult, offset, nestedSize);
	}
}
}


// A call whose frame ends exactly at the end of the stack succeeds, and one that needs one more byte
// raises a stack overflow, whether it is made from native code or with invoke or invokealign.
DEFINE_TEST(StackBoundary)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBuffer[MAX_CBO_SIZE];
	const size_t cboSize = CompileScriptToCbo(__FILE__, __LINE__, "scripts/vm_StackBoundary.bond", cboBuffer, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", __FILE__, __LINE__);

	try
	{
		CboLoader cboLoader(cboLoaderAllocator);
		cboLoader.AddCboFile(cboBuffer, cboSize);
		CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		const CodeSegment &codeSegment = *codeSegmentHandle.get();

		// InnerAlign must be reached with invokealign, and Nothing must have no operand stack, which
		// leaves a frame extent of one byte past its arguments and locals.
		const Function *innerAlign = codeSegment.FindFunction("InnerAlign");
		const Function *nothing = codeSegment.FindFunction("Nothing");
		ASSERT_MESSAGE((innerAlign != nullptr) && (innerAlign->mFramePointerAlignment > uint32_t(BOND_SLOT_SIZE)),
			"InnerAlign must have an over-aligned frame pointer.");
		ASSERT_MESSAGE((nothing != nullptr) && (nothing->mFrameExtent == (nothing->mArgSize + nothing->mLocalSize + 1)),
			"Nothing must have a frame extent of one byte past its arguments and locals.");

		ValidateStackBoundary(__FILE__, __LINE__, codeSegment, "Outer", "Inner", true, int32_t(9));
		ValidateStackBoundary(__FILE__, __LINE__, codeSegment, "OuterAlign", "InnerAlign", true, int32_t(7));
		ValidateStackBoundary(__FILE__, __LINE__, codeSegment, "OuterNothing", "Nothing", false, int32_t(0));
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(__FILE__, __LINE__, "%s", e.GetMessageText());
	}
}


namespace
{
void ValidateMultiFileCalls(Bond::VM &vm)
{
	VALIDATE_FUNCTION_CALL(int32_t, "CallAcrossFiles", int32_t(7), int32_t(3), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "UseStructAcrossFiles", int32_t(12), int32_t(3), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "ReadGlobalAcrossFiles", int32_t(9));
}
}


DEFINE_VM_MULTI_TEST(MultiFileOneCbo, "scripts/vm_MultiFileA.bond", "scripts/vm_MultiFileB.bond")
{
	ValidateMultiFileCalls(vm);
}


DEFINE_TEST(MultiFileTwoCbos)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBufferA[MAX_CBO_SIZE];
	uint8_t cboBufferB[MAX_CBO_SIZE];
	const size_t cboSizeA = CompileScriptToCbo(__FILE__, __LINE__, "scripts/vm_MultiFileA.bond", cboBufferA, MAX_CBO_SIZE);
	const size_t cboSizeB = CompileScriptToCbo(__FILE__, __LINE__, "scripts/vm_MultiFileB.bond", cboBufferB, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	DefaultAllocator vmAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> vmLeakGuard(vmAllocator, "VM", __FILE__, __LINE__);

	try
	{
		CboLoader cboLoader(cboLoaderAllocator);
		AddAllLibs(cboLoader);
		cboLoader.AddCboFile(cboBufferA, cboSizeA);
		cboLoader.AddCboFile(cboBufferB, cboSizeB);
		CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		VM vm(vmAllocator, *codeSegmentHandle.get(), 96 * 1024);
		codeSegmentHandle.get()->CallStaticInitializers(vm);
		ValidateMultiFileCalls(vm);
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(__FILE__, __LINE__, "%s", e.GetMessageText());
	}
}


// An included file is only analyzed. No code is generated for it, so its definitions must be
// supplied by another input file or CBO.
DEFINE_TEST(IncludeOnlyDoesNotLink)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBuffer[MAX_CBO_SIZE];
	const size_t cboSize = CompileScriptToCbo(__FILE__, __LINE__, "scripts/vm_MultiFileA.bond", cboBuffer, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", __FILE__, __LINE__);

	CboLoader cboLoader(cboLoaderAllocator);
	AddAllLibs(cboLoader);
	cboLoader.AddCboFile(cboBuffer, cboSize);
	ASSERT_BOND_EXCEPTION(Exception::UNRESOLVED_SYMBOL, "Unresolved qualified name", cboLoader.Load());
}


// Static initializers run in declaration order within a file. A global read before its initializer
// has run is zero.
DEFINE_VM_TEST(InitOrderInFile, "scripts/vm_InitOrderInFile.bond")
{
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderEarly", int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderLate", int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderAfter", int32_t(8));
}


// Static initializers run in input file order within a CBO.
DEFINE_VM_MULTI_TEST(InitOrderOneCbo, "scripts/vm_InitOrderFirst.bond", "scripts/vm_InitOrderSecond.bond")
{
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderFirst", int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderSecond", int32_t(6));
}


DEFINE_VM_MULTI_TEST(InitOrderOneCboReversed, "scripts/vm_InitOrderSecond.bond", "scripts/vm_InitOrderFirst.bond")
{
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderFirst", int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderSecond", int32_t(1));
}


namespace
{
// Static initializers run in CBO load order across CBOs.
void ValidateInitOrderTwoCbos(const char *assertFile, int assertLine, bool firstLoadedFirst, int32_t expectedSecond)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBufferFirst[MAX_CBO_SIZE];
	uint8_t cboBufferSecond[MAX_CBO_SIZE];
	const size_t cboSizeFirst = CompileScriptToCbo(assertFile, assertLine, "scripts/vm_InitOrderFirst.bond", cboBufferFirst, MAX_CBO_SIZE);
	const size_t cboSizeSecond = CompileScriptToCbo(assertFile, assertLine, "scripts/vm_InitOrderSecond.bond", cboBufferSecond, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	DefaultAllocator vmAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", assertFile, assertLine);
	AllocationLeakGuard<DefaultAllocator> vmLeakGuard(vmAllocator, "VM", assertFile, assertLine);

	try
	{
		CboLoader cboLoader(cboLoaderAllocator);
		AddAllLibs(cboLoader);
		if (firstLoadedFirst)
		{
			cboLoader.AddCboFile(cboBufferFirst, cboSizeFirst);
			cboLoader.AddCboFile(cboBufferSecond, cboSizeSecond);
		}
		else
		{
			cboLoader.AddCboFile(cboBufferSecond, cboSizeSecond);
			cboLoader.AddCboFile(cboBufferFirst, cboSizeFirst);
		}
		CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		VM vm(vmAllocator, *codeSegmentHandle.get(), 96 * 1024);
		codeSegmentHandle.get()->CallStaticInitializers(vm);
		VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderFirst", int32_t(5));
		VALIDATE_FUNCTION_CALL(int32_t, "GetInitOrderSecond", expectedSecond);
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(assertFile, assertLine, "%s", e.GetMessageText());
	}
}
}


DEFINE_TEST(InitOrderTwoCbos)
{
	ValidateInitOrderTwoCbos(__FILE__, __LINE__, true, int32_t(6));
	ValidateInitOrderTwoCbos(__FILE__, __LINE__, false, int32_t(1));
}


namespace
{
const size_t MAX_DEBUG_DUMP_LINES = 8;
char gCapturedCallStack[1024];
char gCapturedStackFrame[256];


void CaptureCallStack(Bond::StackFrame &frame)
{
	snprintf(gCapturedCallStack, sizeof(gCapturedCallStack), "%s", BondDebugDumpCallStack(&frame.GetVM()));
	snprintf(gCapturedStackFrame, sizeof(gCapturedStackFrame), "%s", BondDebugDumpStackFrame(&frame));
	frame.SetReturnValue(int32_t(0));
}


const Bond::NativeFunctionBinding DEBUG_CALL_STACK_BINDING_FUNCTIONS[] =
{
	{"CaptureCallStack", CaptureCallStack, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection DEBUG_CALL_STACK_BINDING_COLLECTION = {DEBUG_CALL_STACK_BINDING_FUNCTIONS, 1};


// Splits text into lines in place and returns the number of lines.
size_t SplitLines(char *text, char *lines[], size_t maxLines)
{
	size_t numLines = 0;
	char *line = text;
	while ((*line != '\0') && (numLines < maxLines))
	{
		lines[numLines++] = line;
		char *end = strchr(line, '\n');
		if (end == nullptr)
		{
			break;
		}
		*end = '\0';
		line = end + 1;
	}
	return numLines;
}


// Returns N for a call stack dump line of the form "<prefix> @ pc N", or -1 if the line has a
// different form.
int64_t GetCallSitePc(const char *line, const char *prefix)
{
	const char *const PC_LABEL = " @ pc ";
	const size_t prefixLength = strlen(prefix);
	const size_t labelLength = strlen(PC_LABEL);
	if ((strncmp(line, prefix, prefixLength) != 0) || (strncmp(line + prefixLength, PC_LABEL, labelLength) != 0))
	{
		return -1;
	}
	const char *digits = line + prefixLength + labelLength;
	char *end = nullptr;
	const unsigned long pc = strtoul(digits, &end, 10);
	return ((end != digits) && (*end == '\0')) ? int64_t(pc) : -1;
}


bool IsInvokeAt(const Bond::VM &vm, const char *functionName, int64_t pc)
{
	const Bond::Function *function = vm.GetCodeSegment().FindFunction(functionName);
	if ((function == nullptr) || (pc < 0) || (pc >= int64_t(function->mCodeSize)))
	{
		return false;
	}
	const Bond::OpCode opCode = static_cast<Bond::OpCode>(function->mCode[pc]);
	return (opCode == Bond::OPCODE_INVOKE) || (opCode == Bond::OPCODE_INVOKEALIGN);
}
}


DEFINE_VM_TEST_WITH_BINDING(DebugCallStack, "scripts/vm_DebugCallStack.bond", &DEBUG_CALL_STACK_BINDING_COLLECTION)
{
	using namespace Bond;

	gCapturedCallStack[0] = '\0';
	gCapturedStackFrame[0] = '\0';
	VALIDATE_FUNCTION_CALL(int32_t, "Start", int32_t(2));

	// The native function on top of the stack is not suspended in a call, so it has no call site.
	ASSERT_FORMAT(strcmp(gCapturedStackFrame, "int CaptureCallStack()\n") == 0,
		"Unexpected stack frame dump \"%s\".", gCapturedStackFrame);

	char *lines[MAX_DEBUG_DUMP_LINES];
	const size_t numLines = SplitLines(gCapturedCallStack, lines, MAX_DEBUG_DUMP_LINES);
	ASSERT_FORMAT(numLines == 5, "Expected 5 frames, but was %d.", int(numLines));
	ASSERT_FORMAT(strcmp(lines[0], "int CaptureCallStack()") == 0, "Unexpected top frame \"%s\".", lines[0]);

	// Each Bond frame below the top is suspended at an invoke instruction.
	const int64_t basePc = GetCallSitePc(lines[1], "int Recurse(0)");
	const int64_t recursePc1 = GetCallSitePc(lines[2], "int Recurse(1)");
	const int64_t recursePc2 = GetCallSitePc(lines[3], "int Recurse(2)");
	const int64_t startPc = GetCallSitePc(lines[4], "int Start()");
	ASSERT_FORMAT(IsInvokeAt(vm, "Recurse", basePc), "Unexpected frame \"%s\".", lines[1]);
	ASSERT_FORMAT(IsInvokeAt(vm, "Recurse", recursePc1), "Unexpected frame \"%s\".", lines[2]);
	ASSERT_FORMAT(IsInvokeAt(vm, "Recurse", recursePc2), "Unexpected frame \"%s\".", lines[3]);
	ASSERT_FORMAT(IsInvokeAt(vm, "Start", startPc), "Unexpected frame \"%s\".", lines[4]);
	ASSERT_MESSAGE(basePc != recursePc1, "The base case and the recursive case have the same call site.");
	ASSERT_MESSAGE(recursePc1 == recursePc2, "The recursive calls have different call sites.");

	// Once the calls return, only the VM's empty bottom frame remains.
	ASSERT_FORMAT(*BondDebugDumpCallStack(&vm) == '\0', "Unexpected call stack \"%s\".", BondDebugDumpCallStack(&vm));

	// The invoke instructions do not clear the call site when the call returns. A frame on top of
	// the stack after its calls have returned is not suspended, so it has no call site.
	{
		int32_t result = 0;
		Invocation invocation(vm, "Start", &result);
		invocation.Call();
		ASSERT_FORMAT(result == 2, "Expected 2, but was %" BOND_PRId32 ".", result);
		const char *dump = BondDebugDumpCallStack(&vm);
		ASSERT_FORMAT(strcmp(dump, "int Start()\n") == 0, "Unexpected call stack \"%s\".", dump);
	}
	ASSERT_MESSAGE(*BondDebugDumpCallStack(nullptr) == '\0', "Expected an empty dump for a null VM.");
	ASSERT_MESSAGE(*BondDebugDumpStackFrame(nullptr) == '\0', "Expected an empty dump for a null stack frame.");
}


namespace
{
const char *const OMITTED_PREFIX = "... ";
const char *const OMITTED_SUFFIX = " frames omitted ...";


struct CallStackSummary
{
	size_t mNumFrames;
	size_t mNumOmitted;
	size_t mNumOmittedLines;
	bool mEndsWithNewline;
};


// Counts the lines of a call stack dump that describe frames, and those that stand for omitted ones.
CallStackSummary SummarizeCallStack(const char *dump)
{
	CallStackSummary summary = {0, 0, 0, true};
	for (const char *line = dump; *line != '\0'; )
	{
		const char *end = strchr(line, '\n');
		summary.mEndsWithNewline = end != nullptr;
		if (strncmp(line, OMITTED_PREFIX, strlen(OMITTED_PREFIX)) == 0)
		{
			char *numberEnd = nullptr;
			summary.mNumOmitted += size_t(strtoul(line + strlen(OMITTED_PREFIX), &numberEnd, 10));
			summary.mNumOmittedLines += (strncmp(numberEnd, OMITTED_SUFFIX, strlen(OMITTED_SUFFIX)) == 0) ? 1 : 0;
		}
		else
		{
			++summary.mNumFrames;
		}
		if (end == nullptr)
		{
			break;
		}
		line = end + 1;
	}
	return summary;
}


bool EndsWith(const char *text, const char *suffix)
{
	const size_t length = strlen(text);
	const size_t suffixLength = strlen(suffix);
	return (length >= suffixLength) && (strcmp(text + length - suffixLength, suffix) == 0);
}


char gFullDeepCallStack[32768];
char gLimitedDeepCallStack[32768];
size_t gNumBadLimits = 0;


void CaptureDeepCallStack(Bond::StackFrame &frame)
{
	using namespace Bond;

	const VM &vm = frame.GetVM();
	MemoryOutputStream fullStream(gFullDeepCallStack, Stream::pos_t(sizeof(gFullDeepCallStack)));
	vm.DumpCallStack(fullStream);
	const size_t fullLength = strlen(gFullDeepCallStack);
	const size_t numFrames = SummarizeCallStack(gFullDeepCallStack).mNumFrames;

	// Whatever the limit, it is respected, and every frame is either shown or counted.
	gNumBadLimits = 0;
	for (size_t maxLength = 0; maxLength <= (fullLength + 1); ++maxLength)
	{
		MemoryOutputStream stream(gLimitedDeepCallStack, Stream::pos_t(sizeof(gLimitedDeepCallStack)));
		vm.DumpCallStack(stream, maxLength);
		const size_t length = strlen(gLimitedDeepCallStack);
		const CallStackSummary summary = SummarizeCallStack(gLimitedDeepCallStack);
		const bool isFull = strcmp(gLimitedDeepCallStack, gFullDeepCallStack) == 0;
		const bool isComplete = (summary.mNumFrames + summary.mNumOmitted) == numFrames;
		const bool isValid = (maxLength >= fullLength) ?
			isFull :
			((length == 0) ? (maxLength < 64) : (isComplete && (summary.mNumOmittedLines == 1)));
		if ((length > maxLength) || !summary.mEndsWithNewline || !isValid)
		{
			++gNumBadLimits;
		}
	}
	frame.SetReturnValue(int32_t(0));
}


const Bond::NativeFunctionBinding DEEP_CALL_STACK_BINDING_FUNCTIONS[] =
{
	{"CaptureDeepCallStack", CaptureDeepCallStack, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection DEEP_CALL_STACK_BINDING_COLLECTION = {DEEP_CALL_STACK_BINDING_FUNCTIONS, 1};
}


DEFINE_VM_TEST_WITH_BINDING(DeepCallStack, "scripts/vm_DeepCallStack.bond", &DEEP_CALL_STACK_BINDING_COLLECTION)
{
	using namespace Bond;

	// 20 calls to Deep between the native function and StartCapture.
	gFullDeepCallStack[0] = '\0';
	VALIDATE_FUNCTION_CALL(int32_t, "StartCapture", int32_t(20));
	const CallStackSummary fullSummary = SummarizeCallStack(gFullDeepCallStack);
	ASSERT_FORMAT(fullSummary.mNumFrames == 22, "Expected 22 frames, but was %d.", int(fullSummary.mNumFrames));
	ASSERT_MESSAGE(fullSummary.mNumOmittedLines == 0, "The unlimited dump omits frames.");
	ASSERT_FORMAT(gNumBadLimits == 0, "The dump is wrong for %d limits.", int(gNumBadLimits));

	// A stack overflow keeps both ends of the call stack. Each call to DeepOverflow passes the number
	// of calls below it, so the top frame, which is the first line, gives the depth.
	int32_t result = 0;
	bool caught = false;
	try
	{
		vm.CallFunction("StartOverflow", &result);
	}
	catch (const Exception &e)
	{
		caught = true;
		const char *const TOP_PREFIX = "Stack overflow\nint DeepOverflow(";
		const char *message = e.GetMessageText();
		ASSERT_FORMAT(e.GetCode() == Exception::STACK_OVERFLOW, "Unexpected code %s.", e.GetCodeName());
		ASSERT_FORMAT(strncmp(message, TOP_PREFIX, strlen(TOP_PREFIX)) == 0, "Unexpected message \"%s\".", message);
		const size_t depth = size_t(strtoul(message + strlen(TOP_PREFIX), nullptr, 10));

		const char *dump = strchr(message, '\n') + 1;
		const CallStackSummary summary = SummarizeCallStack(dump);
		ASSERT_FORMAT(summary.mNumOmittedLines == 1, "Expected one line for the omitted frames in \"%s\".", message);
		ASSERT_FORMAT((summary.mNumFrames + summary.mNumOmitted) == (depth + 2),
			"Expected %d frames, but was %d shown and %d omitted.", int(depth + 2), int(summary.mNumFrames), int(summary.mNumOmitted));

		const char *lastLine = strstr(message, "int StartOverflow() @ pc ");
		ASSERT_FORMAT((lastLine != nullptr) && EndsWith(message, "\n") && (strchr(lastLine, '\n') == (message + strlen(message) - 1)),
			"The dump does not end with StartOverflow: \"%s\".", message);
	}
	ASSERT_MESSAGE(caught, "Expected a stack overflow.");
}


// With debug information, the source line of the call follows the pc.
DEFINE_VM_DEBUG_INFO_TEST(DebugInfoCallStack, &DEBUG_CALL_STACK_BINDING_COLLECTION, "scripts/vm_DebugCallStack.bond")
{
	gCapturedCallStack[0] = '\0';
	VALIDATE_FUNCTION_CALL(int32_t, "Start", int32_t(2));

	const char *const expectedLines[][2] =
	{
		{"int CaptureCallStack()", ""},
		{"int Recurse(0) @ pc ", ", scripts/vm_DebugCallStack.bond(10)"},
		{"int Recurse(1) @ pc ", ", scripts/vm_DebugCallStack.bond(12)"},
		{"int Recurse(2) @ pc ", ", scripts/vm_DebugCallStack.bond(12)"},
		{"int Start() @ pc ", ", scripts/vm_DebugCallStack.bond(17)"},
	};
	const size_t numExpectedLines = sizeof(expectedLines) / sizeof(*expectedLines);
	char *lines[MAX_DEBUG_DUMP_LINES];
	const size_t numLines = SplitLines(gCapturedCallStack, lines, MAX_DEBUG_DUMP_LINES);
	ASSERT_FORMAT(numLines == numExpectedLines, "Expected %d frames, but was %d.", int(numExpectedLines), int(numLines));
	for (size_t i = 0; i < numLines; ++i)
	{
		// Only the digits of the pc may come between the prefix and the suffix.
		const char *const prefix = expectedLines[i][0];
		const char *const suffix = expectedLines[i][1];
		const size_t prefixLength = strlen(prefix);
		const bool hasPrefix = strncmp(lines[i], prefix, prefixLength) == 0;
		const char *const rest = lines[i] + (hasPrefix ? prefixLength : 0);
		ASSERT_FORMAT(hasPrefix && (strcmp(rest + strspn(rest, "0123456789"), suffix) == 0), "Unexpected frame \"%s\".", lines[i]);
	}
}


DEFINE_VM_DEBUG_INFO_TEST(DebugInfoErrorMessage, &DEEP_CALL_STACK_BINDING_COLLECTION, "scripts/vm_DeepCallStack.bond")
{
	using namespace Bond;

	int32_t result = 0;
	bool caught = false;
	try
	{
		vm.CallFunction("StartOverflow", &result);
	}
	catch (const Exception &e)
	{
		caught = true;
		const char *message = e.GetMessageText();
		ASSERT_FORMAT(e.GetCode() == Exception::STACK_OVERFLOW, "Unexpected code %s.", e.GetCodeName());
		ASSERT_FORMAT(strstr(message, ", scripts/vm_DeepCallStack.bond(26)\n") != nullptr, "The recursive call has no source line: \"%s\".", message);
		ASSERT_FORMAT(EndsWith(message, ", scripts/vm_DeepCallStack.bond(31)\n"), "The first call has no source line: \"%s\".", message);
	}
	ASSERT_MESSAGE(caught, "Expected a stack overflow.");
}


namespace
{
const size_t MAX_LOGGED_LOCATIONS = 32;
Bond::SourceLocation gLoggedLocations[MAX_LOGGED_LOCATIONS];
size_t gNumLoggedLocations = 0;


void LogLocation(const Bond::SourceLocation &location)
{
	if (gNumLoggedLocations < MAX_LOGGED_LOCATIONS)
	{
		gLoggedLocations[gNumLoggedLocations] = location;
	}
	++gNumLoggedLocations;
}


void Log(Bond::StackFrame &frame)
{
	LogLocation(frame.GetCallerLocation());
	frame.SetReturnValue(frame.GetArg<int32_t>(0));
}


void LogBool(Bond::StackFrame &frame)
{
	LogLocation(frame.GetCallerLocation());
	frame.SetReturnValue(frame.GetArg<bool>(0));
}


void LogSum(Bond::StackFrame &frame)
{
	LogLocation(frame.GetCallerLocation());
	frame.SetReturnValue(frame.GetArg<int32_t>(0) + frame.GetArg<int32_t>(1) + frame.GetArg<int32_t>(2));
}


void LogCaller(Bond::StackFrame &frame)
{
	LogLocation(frame.GetVM().GetCallerStackFrame().GetCallerLocation());
}


const Bond::NativeFunctionBinding LINE_NUMBERS_BINDING_FUNCTIONS[] =
{
	{"Log", Log, nullptr},
	{"LogBool", LogBool, nullptr},
	{"LogSum", LogSum, nullptr},
	{"LogCaller", LogCaller, nullptr},
};

const Bond::NativeBindingCollection LINE_NUMBERS_BINDING_COLLECTION = {LINE_NUMBERS_BINDING_FUNCTIONS, 4};

const Bond::NativeFunctionBinding LINE_NUMBERS_INIT_BINDING_FUNCTIONS[] =
{
	{"LogA", Log, nullptr},
	{"LogB", Log, nullptr},
};

const Bond::NativeBindingCollection LINE_NUMBERS_INIT_BINDING_COLLECTION = {LINE_NUMBERS_INIT_BINDING_FUNCTIONS, 2};


// Calls a function in scripts/vm_LineNumbers.bond, then checks what it returns and the lines that it
// logs, relative to the first one.
template <size_t numLines, typename... Args>
void ValidateLoggedLines(
	int assertLine,
	Bond::VM &vm,
	const char *functionName,
	int32_t expectedResult,
	const uint32_t (&expectedLines)[numLines],
	Args... args)
{
	using namespace TestFramework;

	gNumLoggedLocations = 0;
	int32_t result = 0;
	vm.CallFunction(functionName, &result, args...);
	Assert(result == expectedResult, __FILE__, assertLine, "Expected '%s' to return %d, but was %d.",
		functionName, int(expectedResult), int(result));
	Assert(gNumLoggedLocations == numLines, __FILE__, assertLine, "Expected '%s' to log %d lines, but was %d.",
		functionName, int(numLines), int(gNumLoggedLocations));

	for (size_t i = 0; i < numLines; ++i)
	{
		const Bond::SourceLocation &location = gLoggedLocations[i];
		Assert(location.IsValid() && (strcmp(location.mFileName, "scripts/vm_LineNumbers.bond") == 0),
			__FILE__, assertLine, "Line %d logged by '%s' has the wrong file.", int(i), functionName);
		const int line = int(location.mLine) - int(gLoggedLocations[0].mLine);
		Assert(line == int(expectedLines[i]), __FILE__, assertLine, "Expected line %d logged by '%s' to be %d, but was %d.",
			int(i), functionName, int(expectedLines[i]), line);
	}
}
}


DEFINE_VM_DEBUG_INFO_TEST(LineNumbers, &LINE_NUMBERS_BINDING_COLLECTION, "scripts/vm_LineNumbers.bond")
{
	// Arguments are evaluated from right to left.
	ValidateLoggedLines(__LINE__, vm, "Arguments", int32_t(10), {0, 5, 5, 4, 2, 1});
	ValidateLoggedLines(__LINE__, vm, "Operators", int32_t(3), {0, 1, 2, 3});
	ValidateLoggedLines(__LINE__, vm, "Conditions", int32_t(1), {0, 1, 2, 3, 5, 8, 9}, int32_t(7));
	ValidateLoggedLines(__LINE__, vm, "Conditions", int32_t(2), {0, 1, 8, 10}, int32_t(0));
	ValidateLoggedLines(__LINE__, vm, "Conditions", int32_t(2), {0, 1, 2, 8, 10}, int32_t(11));
	ValidateLoggedLines(__LINE__, vm, "LogicalValues", int32_t(1), {0, 1, 2}, true);
	ValidateLoggedLines(__LINE__, vm, "LogicalValues", int32_t(0), {0, 1, 4}, false);

	int32_t values[] = {1, 2};
	ValidateLoggedLines(__LINE__, vm, "Fused", int32_t(5), {0, 8, 16, 18}, &values[0], int32_t(0));
	ValidateLoggedLines(__LINE__, vm, "Fused", int32_t(5), {0, 8, 18}, &values[0], int32_t(0));

	ValidateLoggedLines(__LINE__, vm, "Loops", int32_t(3), {0, 1, 2, 5, 3, 2, 5, 3, 2, 10, 10, 19, 19});
	ValidateLoggedLines(__LINE__, vm, "Switch", int32_t(1), {0, 1, 4}, int32_t(0));
	ValidateLoggedLines(__LINE__, vm, "Switch", int32_t(4), {0, 1, 6, 12}, int32_t(1));
	ValidateLoggedLines(__LINE__, vm, "Switch", int32_t(4), {0, 1, 9, 12}, int32_t(2));
	ValidateLoggedLines(__LINE__, vm, "Initializers", int32_t(6), {0, 3, 4, 10, 9, 9, 11});
	ValidateLoggedLines(__LINE__, vm, "Members", int32_t(3), {0, 3, 4});

	// A function called by the application has no location.
	gNumLoggedLocations = 0;
	VALIDATE_FUNCTION_CALL(int32_t, "Log", int32_t(1), int32_t(1));
	ASSERT_MESSAGE((gNumLoggedLocations == 1) && !gLoggedLocations[0].IsValid(), "A call by the application has a location.");

	const Bond::CodeSegment &codeSegment = vm.GetCodeSegment();
	const Bond::Function *function = codeSegment.FindFunction("Members");
	ASSERT_MESSAGE(function->FindSourceLocation(0).IsValid(), "The first instruction has no location.");
	ASSERT_MESSAGE(function->FindSourceLocation(function->mCodeSize - 1).IsValid(), "The last instruction has no location.");
	ASSERT_MESSAGE(!function->FindSourceLocation(function->mCodeSize).IsValid(), "The end of the code has a location.");
	ASSERT_MESSAGE(!codeSegment.FindFunction("Log")->FindSourceLocation(0).IsValid(), "A native function has a location.");
	ASSERT_MESSAGE(!codeSegment.FindFunction("Bond.SqrtD")->FindSourceLocation(0).IsValid(), "A function compiled without debug information has a location.");
}


DEFINE_VM_TEST_WITH_BINDING(NoLineNumbers, "scripts/vm_LineNumbers.bond", &LINE_NUMBERS_BINDING_COLLECTION)
{
	gNumLoggedLocations = 0;
	VALIDATE_FUNCTION_CALL(int32_t, "Members", int32_t(3));
	ASSERT_FORMAT(gNumLoggedLocations == 3, "Expected 3 locations, but was %d.", int(gNumLoggedLocations));
	for (size_t i = 0; i < gNumLoggedLocations; ++i)
	{
		ASSERT_FORMAT(!gLoggedLocations[i].IsValid() && (gLoggedLocations[i].mLine == 0), "Location %d is valid without debug information.", int(i));
	}
}


// The static initializer contains code from both files. It has run by the time the test is called.
DEFINE_VM_DEBUG_INFO_TEST(LineNumbersInit, &LINE_NUMBERS_INIT_BINDING_COLLECTION,
	"scripts/vm_LineNumbersInitA.bond", "scripts/vm_LineNumbersInitB.bond")
{
	const Bond::SourceLocation expectedLocations[] =
	{
		{"scripts/vm_LineNumbersInitA.bond", 9},
		{"scripts/vm_LineNumbersInitA.bond", 10},
		{"scripts/vm_LineNumbersInitB.bond", 6},
	};
	const size_t numExpected = sizeof(expectedLocations) / sizeof(*expectedLocations);
	ASSERT_MESSAGE(vm.GetCodeSegment().GetStaticInitializerCount() == 1, "Expected one static initializer.");

	// The locations logged by previous tests come first.
	ASSERT_FORMAT((gNumLoggedLocations >= numExpected) && (gNumLoggedLocations <= MAX_LOGGED_LOCATIONS),
		"Unexpected number of locations %d.", int(gNumLoggedLocations));
	const Bond::SourceLocation *locations = &gLoggedLocations[gNumLoggedLocations - numExpected];
	for (size_t i = 0; i < numExpected; ++i)
	{
		ASSERT_FORMAT(locations[i].IsValid() &&
			(strcmp(locations[i].mFileName, expectedLocations[i].mFileName) == 0) &&
			(locations[i].mLine == expectedLocations[i].mLine),
			"Unexpected location %d on line %d.", int(i), int(locations[i].mLine));
	}
	gNumLoggedLocations = 0;
}


DEFINE_VM_TEST(CodeGenOptimizations, "scripts/vm_CodeGenOptimizations.bond")
{
	using namespace Bond;

	// Loops.
	VALIDATE_FUNCTION_CALL(int32_t, "WhileCount", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileCount", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileCount", int32_t(10), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileBreakContinue", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileBreakContinue", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileBreakContinue", int32_t(9), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileBreakContinue", int32_t(16), int32_t(8));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileBreakContinue", int32_t(1016), int32_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "ForBreakContinue", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ForBreakContinue", int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ForBreakContinue", int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "ForBreakContinue", int32_t(8), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "ForBreakContinue", int32_t(13), int32_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "DoCount", int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoCount", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "DoCount", int32_t(5), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "DoContinue", int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoContinue", int32_t(9), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "DoContinue", int32_t(9), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileTrue", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileTrue", int32_t(3), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "WhileFalse", int32_t(7), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileFalse", int32_t(11), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileFalse", int32_t(201), int32_t(200));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileTrue", int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoWhileTrue", int32_t(5), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "ForTrueAndEmpty", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ForTrueAndEmpty", int32_t(33), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "ForFalse", int32_t(6), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedLoops", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedLoops", int32_t(2), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedLoops", int32_t(413), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedLoops", int32_t(624), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopConditions", int32_t(3333), int32_t(3), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopConditions", int32_t(1303), int32_t(3), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopConditions", int32_t(1200), int32_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopConditions", int32_t(1000), int32_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfBreakConditions", int32_t(5), int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfBreakConditions", int32_t(2), int32_t(5), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "IfBreakConditions", int32_t(7), int32_t(10), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IfBreakConditions", int32_t(0), int32_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopStructCondition", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "LoopStructCondition", int32_t(10), int32_t(4));

	// Increments.
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementInt", int32_t(13), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementInt", int32_t(-2147483646), int32_t(2147483647));
	VALIDATE_FUNCTION_CALL(uint32_t, "IncrementUInt", uint32_t(6), uint32_t(5));
	VALIDATE_FUNCTION_CALL(uint32_t, "IncrementUInt", uint32_t(0), uint32_t(0xFFFFFFFF));
	VALIDATE_FUNCTION_CALL(uint32_t, "DecrementUInt", uint32_t(0xFFFFFFFF), uint32_t(0));
	VALIDATE_FUNCTION_CALL(int64_t, "IncrementLong", int64_t(16), int64_t(10));
	VALIDATE_FUNCTION_CALL(int64_t, "IncrementLong", int64_t(BOND_LONG_MIN + 5), int64_t(BOND_LONG_MAX));
	VALIDATE_FUNCTION_CALL(uint64_t, "IncrementULong", uint64_t(0), uint64_t(BOND_ULONG_MAX));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementValue", int32_t(505), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementChar", int32_t(-128), int8_t(127));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementShort", int32_t(-32768), int16_t(32767));
	VALIDATE_FUNCTION_CALL(float, "IncrementFloat", 2.5f, 1.5f);
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementOther", int32_t(6), int32_t(0), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementLarge", int32_t(72), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementThroughPointer", int32_t(7), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "IncrementField", int32_t(49), int32_t(4));

	// Gotos to return instructions.
	VALIDATE_FUNCTION_CALL(int32_t, "VoidIfElse", int32_t(1), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "VoidIfElse", int32_t(2), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnTernaryInt", int32_t(5), uint8_t(1), int32_t(5), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnTernaryInt", int32_t(6), uint8_t(0), int32_t(5), int32_t(6));
	VALIDATE_FUNCTION_CALL(int64_t, "ReturnTernaryLong", int64_t(0x100000005), uint8_t(1), int64_t(0x100000005), int64_t(6));
	VALIDATE_FUNCTION_CALL(int64_t, "ReturnTernaryLong", int64_t(6), uint8_t(0), int64_t(0x100000005), int64_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnTernaryStruct", int32_t(12), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnTernaryStruct", int32_t(34), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "VoidBreak", int32_t(2), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "VoidBreak", int32_t(103), int32_t(10));

	// No jump over the else-branch or trailing return where control can't reach them.
	VALIDATE_FUNCTION_CALL(int32_t, "VoidAllReturn", int32_t(10), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "VoidAllReturn", int32_t(20), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "VoidAllReturn", int32_t(30), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "IntIfElseReturn", int32_t(1), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "IntIfElseReturn", int32_t(-1), int32_t(-5));
	VALIDATE_FUNCTION_CALL(int32_t, "IntIfElseReturn", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ThenEndsInLoopJump", int32_t(221), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "ThenEndsInLoopJump", int32_t(1441), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIfCaller", int32_t(2), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIfCaller", int32_t(1), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedIfCaller", int32_t(-10), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchReturns", int32_t(100), int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchReturns", int32_t(110), int32_t(1), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchReturns", int32_t(220), int32_t(2), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchReturns", int32_t(320), int32_t(3), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "DoLoopReturns", int32_t(103), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "DoLoopReturns", int32_t(103), int32_t(0), int32_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "DoLoopReturns", int32_t(806), int32_t(5), int32_t(100));
	VALIDATE_FUNCTION_CALL(int32_t, "DoLoopReturns", int32_t(808), int32_t(7), int32_t(100));

	// Comparisons against zero in truth tests.
	VALIDATE_FUNCTION_CALL(uint32_t, "OrNotZero", uint32_t(1), int32_t(5), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "OrNotZero", uint32_t(1), int32_t(256), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "OrNotZero", uint32_t(0), int32_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "OrNotZero", uint32_t(1), int32_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AndNotZero", uint32_t(1), int32_t(5), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AndNotZero", uint32_t(1), int32_t(256), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "AndNotZero", uint32_t(0), int32_t(256), uint8_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "AndNotZero", uint32_t(0), int32_t(0), uint8_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "NotEqualZeroValue", uint32_t(1), int32_t(256));
	VALIDATE_FUNCTION_CALL(uint32_t, "NotEqualZeroNegated", uint32_t(1), int32_t(256));
	VALIDATE_FUNCTION_CALL(int32_t, "TruthTests", int32_t(221), int32_t(5), int8_t(1), int16_t(1), uint32_t(1), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "TruthTests", int32_t(34), int32_t(0), int8_t(0), int16_t(0), uint32_t(0), uint8_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "TruthTests", int32_t(249), int32_t(256), int8_t(0), int16_t(-32768), uint32_t(256), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "WideTruthTests", int32_t(9), int64_t(0x100000000), -0.0f, -0.0);
	VALIDATE_FUNCTION_CALL(int32_t, "WideTruthTests", int32_t(6), int64_t(0), 1.0f, 2.0);
	VALIDATE_FUNCTION_CALL(int32_t, "NullTestCaller", int32_t(2), uint8_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "NullTestCaller", int32_t(13), uint8_t(0));

	// Struct return values written directly into locals.
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnIntoLocal", int32_t(122143), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnIntoMembers", int32_t(1243));
	VALIDATE_FUNCTION_CALL(int32_t, "ReturnFromMemberFunction", int32_t(79), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "AssignCallResult", int32_t(2165));

	// Constant pointer offsets.
	VALIDATE_FUNCTION_CALL(int32_t, "FieldsThroughPointer", int32_t(1604), int32_t(5));

	int32_t digits[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	VALIDATE_FUNCTION_CALL(int32_t, "NegativeSubscripts", int32_t(20), &digits[0]);
	VALIDATE_FUNCTION_CALL(int32_t, "FieldPointerIncrements", int32_t(112421), &digits[0]);

	// p[32767] and p[32768] are also the x and y members of a BigFields at p.
	static int8_t largeBuffer[80000];
	int8_t *largeMiddle = &largeBuffer[40000];
	VALIDATE_FUNCTION_CALL(int32_t, "LargeOffsets", int32_t(4356), largeMiddle, largeMiddle);
	ASSERT_MESSAGE(largeMiddle[-32769] == 4, "LargeOffsets() stored p[-32769] at the wrong address.");
	ASSERT_MESSAGE(largeMiddle[-32768] == 3, "LargeOffsets() stored p[-32768] at the wrong address.");
	ASSERT_MESSAGE(largeMiddle[32767] == 5, "LargeOffsets() stored b->x at the wrong address.");
	ASSERT_MESSAGE(largeMiddle[32768] == 6, "LargeOffsets() stored b->y at the wrong address.");

	// The pointers are never dereferenced, so compute the expected addresses with integer arithmetic.
	const char *offsetBase = reinterpret_cast<const char *>(&digits[0]);
	const char *uintOffsetResult = reinterpret_cast<const char *>(reinterpret_cast<uintptr_t>(offsetBase) + uintptr_t(0x80000000u));
	VALIDATE_FUNCTION_CALL(const void *, "ConstUIntPointerOffset", uintOffsetResult, offsetBase);
	const char *ulongOffsetResult = reinterpret_cast<const char *>(reinterpret_cast<uintptr_t>(offsetBase) - uintptr_t(1));
	VALIDATE_FUNCTION_CALL(const void *, "ULongMaxPointerOffset", ulongOffsetResult, offsetBase);
}


DEFINE_VM_TEST(OffsetLoads, "scripts/vm_OffsetLoads.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "MixedFields", int32_t(0xFFFF), int32_t(-123456));
	VALIDATE_FUNCTION_CALL(int32_t, "MixedFields", int32_t(0xFFFF), int32_t(0x7FFFFFFF));
	VALIDATE_FUNCTION_CALL(double, "NestedFields", 7.5, 0.5);
	VALIDATE_FUNCTION_CALL(int32_t, "ListLength", int32_t(1234), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "ListLength", int32_t(12), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "ListLength", int32_t(1), int32_t(1));

	int32_t ints[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
	VALIDATE_FUNCTION_CALL(int32_t, "NegativeIntOffsets", int32_t(631), &ints[0]);
	int64_t longs[6] = { 1, 2, 3, 4, 5, 6 };
	VALIDATE_FUNCTION_CALL(int64_t, "NegativeLongOffsets", int64_t(6401), &longs[0]);

	// p[8191] and p[-8192] are the last int offsets that fit in 16 bits, p[4095] and p[-4096] the
	// last long ones.
	static int32_t intBuffer[20000];
	int32_t *intMiddle = &intBuffer[10000];
	intMiddle[8191] = 1;
	intMiddle[-8192] = 2;
	intMiddle[8192] = 3;
	intMiddle[-8193] = 4;
	VALIDATE_FUNCTION_CALL(int32_t, "IntBoundaries", int32_t(1234), intMiddle);

	static int64_t longBuffer[10000];
	int64_t *longMiddle = &longBuffer[5000];
	longMiddle[4095] = 5;
	longMiddle[-4096] = 6;
	longMiddle[4096] = 7;
	longMiddle[-4097] = 8;
	VALIDATE_FUNCTION_CALL(int64_t, "LongBoundaries", int64_t(5678), longMiddle);
}


DEFINE_VM_TEST(FusedLoads, "scripts/vm_FusedLoads.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "LocalFields", int32_t(0x7FFFFF), int32_t(-123456));
	VALIDATE_FUNCTION_CALL(int32_t, "LocalFields", int32_t(0x7FFFFF), int32_t(0x7FFFFFFF));

	int32_t ints[6] = { 1, 2, 3, 4, 5, 6 };
	VALIDATE_FUNCTION_CALL(int32_t, "IntOffsets", int32_t(324), &ints[2]);
	VALIDATE_FUNCTION_CALL(int32_t, "FarPointer", int32_t(43), &ints[2]);
	VALIDATE_FUNCTION_CALL(int32_t, "Select", int32_t(2), int32_t(1), &ints[0], &ints[3]);
	VALIDATE_FUNCTION_CALL(int32_t, "Select", int32_t(5), int32_t(0), &ints[0], &ints[3]);
	VALIDATE_FUNCTION_CALL(int32_t, "SumInts", int32_t(1234), &ints[0], int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "IntAt", int32_t(2), &ints[4], int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "IntAt", int32_t(6), &ints[4], int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "UIndex", int32_t(4), &ints[0], uint32_t(3));

	int64_t longs[6] = { 1, 2, 3, 4, 5, 6 };
	VALIDATE_FUNCTION_CALL(int64_t, "ManyLocals", int64_t(2140), &longs[1]);
	VALIDATE_FUNCTION_CALL(int64_t, "LongsBackward", int64_t(432), &longs[4], int32_t(3));

	double doubles[3] = { 0.5, 9.0, 4.0 };
	VALIDATE_FUNCTION_CALL(double, "Doubles", 3.5, &doubles[0], int32_t(1));

	float floats[3] = { 1.0f, 2.0f, 3.0f };
	VALIDATE_FUNCTION_CALL(float, "Floats", 9.0f, &floats[0], int32_t(2));

	uint32_t uints[2] = { 1u, 0xFFFFFFFFu };
	VALIDATE_FUNCTION_CALL(uint32_t, "UInts", uint32_t(0xFFFFFFFFu), &uints[0], int32_t(1));

	uint64_t ulongs[2] = { 1u, 0xFFFFFFFFFFFFFFFFull };
	VALIDATE_FUNCTION_CALL(uint64_t, "ULongs", uint64_t(0xFFFFFFFFFFFFFFFFull), &ulongs[0], int32_t(1));

	VALIDATE_FUNCTION_CALL(int32_t, "Pairs", int32_t(12), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Pairs", int32_t(56), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "Deref", int32_t(7), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "Deref", int32_t(8), int32_t(1));
}


DEFINE_VM_TEST(IncrementThroughPointer, "scripts/vm_IncrementThroughPointer.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "Integers", int32_t(0x1F), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "Integers", int32_t(0x1F), int32_t(-1000));
	VALIDATE_FUNCTION_CALL(int32_t, "Wrap", int32_t(0x3F));
	VALIDATE_FUNCTION_CALL(int32_t, "ValueContexts", int32_t(0x7), int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "Pointers", int32_t(0x7));
	VALIDATE_FUNCTION_CALL(int32_t, "Member", int32_t(0x7), int32_t(-4));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerLocal", int32_t(0x7), int32_t(20));
	VALIDATE_FUNCTION_CALL(int32_t, "FarPointer", int32_t(16), int32_t(10));
}


DEFINE_VM_TEST(ValueFirstStores, "scripts/vm_ValueFirstStores.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "FramePointerStores", int32_t(0x7FF), int32_t(-123456));
	VALIDATE_FUNCTION_CALL(int32_t, "FramePointerStores", int32_t(0x7FF), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "IndexedStores", int32_t(0xFF), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ValueContexts", int32_t(0x7F), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "ValueContexts", int32_t(0x7F), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "CompoundOrder", int32_t(0x1FF), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "CompoundOrder", int32_t(0x1FF), int32_t(-4));
	VALIDATE_FUNCTION_CALL(int32_t, "PureCompound", int32_t(0x7F), int32_t(100), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "PureCompound", int32_t(0x7F), int32_t(-50), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "AssignmentOrder", int32_t(0x7F), int32_t(11));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerCompoundOrder", int32_t(0x1F), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "NoFusion", int32_t(0x3F), true, int32_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "NoFusion", int32_t(0x3F), false, int32_t(-9));
	VALIDATE_FUNCTION_CALL(int32_t, "FarLocals", int32_t(0x7), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "GlobalInitializers", int32_t(0xF));
}


DEFINE_VM_TEST(BaseOnTopIndexing, "scripts/vm_BaseOnTopIndexing.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "Loads", int32_t(0xFF), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Stores", int32_t(0xFF), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CharLoads", int32_t(0x7), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Bases", int32_t(0x7F), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Order", int32_t(0x7F), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "Order", int32_t(0x7F), int32_t(2));

	int32_t ints[4] = { 1, 2, 3, 4 };
	VALIDATE_FUNCTION_CALL(int32_t, "FarPointer", int32_t(4), &ints[0], int32_t(2));
	ASSERT_MESSAGE((ints[1] == 2) && (ints[2] == 4) && (ints[3] == 4), "FarPointer() stored at the wrong address.");
}


DEFINE_VM_TEST(OffsetStores, "scripts/vm_OffsetStores.bond")
{
	using namespace Bond;

	VALIDATE_FUNCTION_CALL(int32_t, "StoreFields", int32_t(0x7FFF), int32_t(-123456));
	VALIDATE_FUNCTION_CALL(int32_t, "StoreFields", int32_t(0x7FFF), int32_t(0x7FFFFFFF));
	VALIDATE_FUNCTION_CALL(int64_t, "ValueContext", int64_t(2634), int32_t(5));
	VALIDATE_FUNCTION_CALL(int64_t, "ValueContext", int64_t(-598), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "Compound", int32_t(0x1FF), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "Compound", int32_t(0x1FF), int32_t(-20));
	VALIDATE_FUNCTION_CALL(int32_t, "Increments", int32_t(0xF));
	VALIDATE_FUNCTION_CALL(int32_t, "EvaluationOrder", int32_t(0x1F), int32_t(7));

	int32_t ints[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	int64_t longs[6] = { 1, 2, 3, 4, 5, 6 };
	VALIDATE_FUNCTION_CALL(int32_t, "StoreNegative", int32_t(0), &ints[0], &longs[0]);
	const int32_t expectedInts[10] = { 50, 1, 30, 3, 5, 5, 13, 7, 8, 9 };
	const int64_t expectedLongs[6] = { 400, 2, 2, 300, 5, 18 };
	for (size_t i = 0; i < 10; ++i)
	{
		ASSERT_FORMAT(ints[i] == expectedInts[i], "StoreNegative() left ints[%d] = %d, expected %d.", int(i), int(ints[i]), int(expectedInts[i]));
	}
	for (size_t i = 0; i < 6; ++i)
	{
		ASSERT_FORMAT(longs[i] == expectedLongs[i], "StoreNegative() left longs[%d] = %d, expected %d.", int(i), int(longs[i]), int(expectedLongs[i]));
	}

	static int32_t intBuffer[20000];
	static int64_t longBuffer[10000];
	int32_t *intMiddle = &intBuffer[10000];
	int64_t *longMiddle = &longBuffer[5000];
	VALIDATE_FUNCTION_CALL(int32_t, "StoreBoundaries", int32_t(0), intMiddle, longMiddle);
	ASSERT_MESSAGE(intMiddle[8191] == 1, "StoreBoundaries() stored p[8191] at the wrong address.");
	ASSERT_MESSAGE(intMiddle[-8192] == 2, "StoreBoundaries() stored p[-8192] at the wrong address.");
	ASSERT_MESSAGE(intMiddle[8192] == 3, "StoreBoundaries() stored p[8192] at the wrong address.");
	ASSERT_MESSAGE(intMiddle[-8193] == 4, "StoreBoundaries() stored p[-8193] at the wrong address.");
	ASSERT_MESSAGE(longMiddle[4095] == 5, "StoreBoundaries() stored q[4095] at the wrong address.");
	ASSERT_MESSAGE(longMiddle[-4096] == 6, "StoreBoundaries() stored q[-4096] at the wrong address.");
	ASSERT_MESSAGE(longMiddle[4096] == 7, "StoreBoundaries() stored q[4096] at the wrong address.");
	ASSERT_MESSAGE(longMiddle[-4097] == 8, "StoreBoundaries() stored q[-4097] at the wrong address.");
	ASSERT_MESSAGE((intMiddle[8190] == 0) && (intMiddle[-8191] == 0) && (longMiddle[4094] == 0) && (longMiddle[-4095] == 0),
		"StoreBoundaries() wrote next to a target.");
}


DEFINE_VM_TEST(FarFrameOffsets, "scripts/vm_FarFrameOffsets.bond")
{
	using namespace Bond;

	// Locals and parameters beyond the int16 frame offset range.
	VALIDATE_FUNCTION_CALL(int32_t, "FarChar", int32_t(13), int8_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "FarChar", int32_t(-127), int8_t(126));
	VALIDATE_FUNCTION_CALL(uint32_t, "FarUChar", uint32_t(1), uint8_t(254));
	VALIDATE_FUNCTION_CALL(int32_t, "FarShort", int32_t(-32767), int16_t(32766));
	VALIDATE_FUNCTION_CALL(uint32_t, "FarUShort", uint32_t(1), uint16_t(65534));
	VALIDATE_FUNCTION_CALL(int32_t, "FarInt", int32_t(-2147483647), int32_t(2147483646));
	VALIDATE_FUNCTION_CALL(uint32_t, "FarUInt", uint32_t(1), uint32_t(0xFFFFFFFE));
	VALIDATE_FUNCTION_CALL(int64_t, "FarLong", int64_t(BOND_LONG_MIN + 1), int64_t(BOND_LONG_MAX - 1));
	VALIDATE_FUNCTION_CALL(uint64_t, "FarULong", uint64_t(1), uint64_t(BOND_ULONG_MAX - 1));
	VALIDATE_FUNCTION_CALL(float, "FarFloat", 4.5f, 1.5f);
	VALIDATE_FUNCTION_CALL(double, "FarDouble", 2.5, -0.5);
	VALIDATE_FUNCTION_CALL(uint32_t, "FarBool", uint32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(uint32_t, "FarBool", uint32_t(0), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "FarValueContext", int32_t(44113554), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarAddressOf", int32_t(42), int32_t(21));
	VALIDATE_FUNCTION_CALL(int32_t, "FarPointer", int32_t(136423), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "FarStructMembers", int32_t(91818), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarSelfIncrement", int32_t(702), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "FarParameters", int32_t(10281028), int32_t(5));

	// Sizes beyond the uint16 range: loadmem, memcopy, memzero and returnmem executed by ext.
	const size_t FAR_SIZE = 65540;
	static uint8_t farSource[FAR_SIZE + 1];
	static uint8_t farDest[FAR_SIZE + 1];
	for (size_t i = 0; i < FAR_SIZE; ++i)
	{
		farSource[i] = uint8_t((i % 100) + 1);
	}
	farSource[FAR_SIZE] = 0xEE;

	// The byte after each struct is a guard, which must not be written.
	memset(farDest, 0xAB, sizeof(farDest));
	vm.CallVoidFunction("FarSizeCopy", static_cast<void *>(farDest), static_cast<void *>(farSource));
	ASSERT_MESSAGE(memcmp(farDest, farSource, FAR_SIZE) == 0, "FarSizeCopy() copied incorrect bytes.");
	ASSERT_MESSAGE(farDest[FAR_SIZE] == 0xAB, "FarSizeCopy() wrote past the end of the struct.");

	memset(farDest, 0xAB, sizeof(farDest));
	vm.CallVoidFunction("FarSizeZero", static_cast<void *>(farDest));
	bool isZero = true;
	for (size_t i = 0; i < FAR_SIZE; ++i)
	{
		isZero = isZero && (farDest[i] == 0);
	}
	ASSERT_MESSAGE(isZero, "FarSizeZero() didn't zero every byte.");
	ASSERT_MESSAGE(farDest[FAR_SIZE] == 0xAB, "FarSizeZero() wrote past the end of the struct.");

	// b[0] is 1 and b[65539] is (65539 % 100) + 1 = 40.
	VALIDATE_FUNCTION_CALL(int32_t, "FarSizePass", int32_t(140), static_cast<void *>(farSource));

	memset(farDest, 0xAB, sizeof(farDest));
	vm.CallVoidFunction("FarSizeReturnInto", static_cast<void *>(farDest), static_cast<void *>(farSource));
	ASSERT_MESSAGE(memcmp(farDest, farSource, FAR_SIZE) == 0, "FarSizeReturnInto() copied incorrect bytes.");
	ASSERT_MESSAGE(farDest[FAR_SIZE] == 0xAB, "FarSizeReturnInto() wrote past the end of the struct.");
}


// The bit mask returned by the relation functions in vm_FusedBranches.bond.
template <typename T>
static int32_t RelationMask(T a, T b)
{
	return
		((a == b) ? 1 : 0) +
		((a != b) ? 2 : 0) +
		((a < b) ? 4 : 0) +
		((a >= b) ? 8 : 0) +
		((a > b) ? 16 : 0) +
		((a <= b) ? 32 : 0);
}


// The result of AndOr in vm_FusedBranches.bond, where e counts the evaluations of Count(d).
static int32_t AndOrResult(int32_t a, int32_t b, int32_t c, int32_t d)
{
	const bool lhs = a < b;
	const bool rhs = c < d;
	int32_t r = 0;
	int32_t e = 0;
	e += lhs ? 1 : 0;
	r += (lhs && rhs) ? 1 : 0;
	e += lhs ? 0 : 1;
	r += (lhs || rhs) ? 2 : 0;
	e += lhs ? 1 : 0;
	r += !(lhs && rhs) ? 4 : 0;
	e += lhs ? (rhs ? 2 : 1) : 0;
	r += (lhs && rhs) ? 8 : 0;
	e += lhs ? 0 : (rhs ? 2 : 1);
	r += (lhs || rhs) ? 16 : 0;
	e += lhs ? 1 : 0;
	r += (!lhs || (c != d)) ? 32 : 0;
	return r + (e * 100);
}


DEFINE_VM_TEST(FusedBranches, "scripts/vm_FusedBranches.bond")
{
	using namespace Bond;

	const int32_t ints[] = {BOND_INT_MIN, BOND_INT_MIN + 1, -1, 0, 1, BOND_INT_MAX - 1, BOND_INT_MAX};
	for (const int32_t a: ints)
	{
		for (const int32_t b: ints)
		{
			const int32_t mask = RelationMask(a, b);
			VALIDATE_FUNCTION_CALL(int32_t, "IfRelations", mask, a, b);
			VALIDATE_FUNCTION_CALL(int32_t, "LoopRelations", mask, a, b);
			VALIDATE_FUNCTION_CALL(int32_t, "NegatedRelations", mask, a, b);
			VALIDATE_FUNCTION_CALL(int32_t, "UIntRelations", RelationMask(uint32_t(a), uint32_t(b)), uint32_t(a), uint32_t(b));
			VALIDATE_FUNCTION_CALL(uint32_t, "LessValue", uint32_t((a < b) ? 1 : 0), a, b);
		}
	}

	const int8_t chars[] = {-128, -1, 0, 1, 127};
	for (const int8_t a: chars)
	{
		for (const int8_t b: chars)
		{
			VALIDATE_FUNCTION_CALL(int32_t, "CharRelations", RelationMask(a, b), a, b);
		}
	}

	const int16_t shorts[] = {-32768, -1, 0, 1, 32767};
	for (const int16_t a: shorts)
	{
		for (const int16_t b: shorts)
		{
			VALIDATE_FUNCTION_CALL(int32_t, "ShortRelations", RelationMask(a, b), a, b);
		}
	}

	// Loops that run 0, 1 and many times.
	VALIDATE_FUNCTION_CALL(int32_t, "CountUp", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CountUp", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CountUp", int32_t(51), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "CountDown", int32_t(0), int32_t(-5));
	VALIDATE_FUNCTION_CALL(int32_t, "CountDown", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "CountDown", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "CountDown", int32_t(55), int32_t(10));

	const int32_t pairs[][2] = {{0, 1}, {1, 1}, {2, 1}};
	for (const auto &ab: pairs)
	{
		for (const auto &cd: pairs)
		{
			VALIDATE_FUNCTION_CALL(int32_t, "AndOr", AndOrResult(ab[0], ab[1], cd[0], cd[1]), ab[0], ab[1], cd[0], cd[1]);
		}
	}

	const bool bools[] = {false, true};
	for (const bool z: bools)
	{
		for (const bool x: bools)
		{
			for (const bool y: bools)
			{
				VALIDATE_FUNCTION_CALL(int32_t, "BoolEqualsAnd", int32_t((z == (x && y)) ? 1 : 0), z, x, y);
			}
		}
	}

	VALIDATE_FUNCTION_CALL(int32_t, "LessThanConditional", int32_t(1), int32_t(2), true, int32_t(3), int32_t(-5));
	VALIDATE_FUNCTION_CALL(int32_t, "LessThanConditional", int32_t(0), int32_t(2), true, int32_t(2), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "LessThanConditional", int32_t(1), int32_t(2), false, int32_t(-5), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "LessThanConditional", int32_t(0), int32_t(2), false, int32_t(5), int32_t(-3));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerEquality", int32_t(1), int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerEquality", int32_t(0), int32_t(0), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ConstantOperands", int32_t(7), int32_t(1), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "ConstantOperands", int32_t(4), int32_t(2), int32_t(1));
}


// The result of LongForms, ULongForms and PointerForms in vm_WideTruthTests.bond.
static int32_t WideFormsMask(bool isNonZero)
{
	// Tests that hold for a non-zero value, then for zero. The loop counts follow.
	return isNonZero ?
		(0x1 | 0x4 | 0x8 | 0x10 | 0x40 | 0x80) + (3 * 0x1000) + (5 * 0x10000) + (7 * 0x100000) :
		(0x2 | 0x20 | 0x100 | 0x200) + (1 * 0x100000);
}


// The result of ShortCircuit in vm_WideTruthTests.bond.
static int32_t ShortCircuitResult(int64_t a, const void *p, bool c)
{
	int32_t e = 0;
	int32_t r = 0;
	auto bump = [&e, c]() { ++e; return c; };
	if ((a != 0) && bump()) { r |= 0x1; }
	if ((p == nullptr) || bump()) { r |= 0x2; }
	if (!((a == 0) || bump())) { r |= 0x4; }
	const bool v1 = (a == 0) || bump();
	const bool v2 = (p != nullptr) && bump();
	const bool v3 = (a != 0) || bump();
	const bool v4 = (p == nullptr) && bump();
	r |= v1 ? 0x8 : 0;
	r |= v2 ? 0x10 : 0;
	r |= v3 ? 0x20 : 0;
	r |= v4 ? 0x40 : 0;
	return r + (e * 100);
}


DEFINE_VM_TEST(WideTruthTests, "scripts/vm_WideTruthTests.bond")
{
	using namespace Bond;

	// Values whose low 32 bits are zero must still test as non-zero.
	const int64_t longs[] = {0, 1, -1, int64_t(0x100000000), BOND_LONG_MIN, BOND_LONG_MAX};
	for (const int64_t x: longs)
	{
		VALIDATE_FUNCTION_CALL(int32_t, "LongForms", WideFormsMask(x != 0), x);
	}

	const uint64_t ulongs[] = {0, 1, uint64_t(0x100000000), uint64_t(0x8000000000000000), BOND_ULONG_MAX};
	for (const uint64_t x: ulongs)
	{
		VALIDATE_FUNCTION_CALL(int32_t, "ULongForms", WideFormsMask(x != 0), x);
	}

	int32_t value = 0;
	int32_t *const pointers[] = {nullptr, &value};
	for (int32_t *p: pointers)
	{
		VALIDATE_FUNCTION_CALL(int32_t, "PointerForms", WideFormsMask(p != nullptr), p);

		for (const int64_t a: {int64_t(0), int64_t(0x100000000)})
		{
			for (const bool c: {false, true})
			{
				VALIDATE_FUNCTION_CALL(int32_t, "ShortCircuit", ShortCircuitResult(a, p, c), a, p, c);
			}
		}
	}

	VALIDATE_FUNCTION_CALL(int32_t, "ListSum", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "ListSum", int32_t(12), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "ListSum", int32_t(123), int32_t(3));
}


DEFINE_VM_TEST(TailBreakLoops, "scripts/vm_TailBreakLoops.bond")
{
	using namespace Bond;

	// The body runs at least once, even when the tail condition holds on entry.
	const char *const simpleLoops[] = {"WhileTail", "DoTail", "ForTail"};
	for (const char *name: simpleLoops)
	{
		VALIDATE_FUNCTION_CALL(int32_t, name, int32_t(1), int32_t(1));
		VALIDATE_FUNCTION_CALL(int32_t, name, int32_t(5), int32_t(5));
		VALIDATE_FUNCTION_CALL(int32_t, name, int32_t(1), int32_t(-3));
	}

	VALIDATE_FUNCTION_CALL(int32_t, "ContinueTail", int32_t(16), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "ContinueTail", int32_t(16), int32_t(6));
	VALIDATE_FUNCTION_CALL(int32_t, "ContinueTail", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "BodyLocalTail", int32_t(5), int32_t(10));
	VALIDATE_FUNCTION_CALL(int32_t, "BodyLocalTail", int32_t(1), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "BlockTail", int32_t(4), int32_t(7));
	VALIDATE_FUNCTION_CALL(int32_t, "BlockTail", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedTail", int32_t(12), int32_t(3), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "NestedTail", int32_t(1), int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchTail", int32_t(122), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "SwitchTail", int32_t(1), int32_t(1));
	VALIDATE_FUNCTION_CALL(int32_t, "EarlyBreakTail", int32_t(2), int32_t(5), int32_t(2));
	VALIDATE_FUNCTION_CALL(int32_t, "EarlyBreakTail", int32_t(5), int32_t(5), int32_t(9));
	VALIDATE_FUNCTION_CALL(int32_t, "EarlyBreakTail", int32_t(0), int32_t(5), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "InnerConditionalLoop", int32_t(12), int32_t(3), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "InnerConditionalLoop", int32_t(200), int32_t(2), int32_t(200));

	// Short-circuit tail conditions: i * 100 + the evaluations of the rhs.
	VALIDATE_FUNCTION_CALL(int32_t, "AndTail", int32_t(503), int32_t(3), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "AndTail", int32_t(501), int32_t(5), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "OrTail", int32_t(303), int32_t(5), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "OrTail", int32_t(201), int32_t(2), int32_t(9));

	VALIDATE_FUNCTION_CALL(int32_t, "LongTail", int32_t(3), int64_t(0x300000000));
	VALIDATE_FUNCTION_CALL(int32_t, "LongTail", int32_t(1), int64_t(0x100000000));
	VALIDATE_FUNCTION_CALL(int32_t, "PointerTail", int32_t(111));

	VALIDATE_FUNCTION_CALL(int32_t, "CountingTail", int32_t(10), int32_t(4));
	VALIDATE_FUNCTION_CALL(int32_t, "CountingTail", int32_t(0), int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "ContinueAtTail", int32_t(5), int32_t(5));
	VALIDATE_FUNCTION_CALL(int32_t, "ElseTail", int32_t(304), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "ElseTail", int32_t(100), int32_t(1));
}


static void ValidateFarBranches(Bond::VM &vm)
{
	// Each function branches over padding code that sums FAR_BRANCH_PAD_TERMS copies of c, so every
	// branch is an ext instruction. See GenerateFarBranchSource for the expected results.
	const int32_t sum = TestFramework::FAR_BRANCH_PAD_TERMS * 3;

	VALIDATE_FUNCTION_CALL(int32_t, "FarIfzi", sum, int32_t(5), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfzi", int32_t(1), int32_t(0), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfnzi", int32_t(1), int32_t(5), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfnzi", sum, int32_t(0), int32_t(3));

	// The high half of a long must be tested too.
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfzl", sum, int64_t(0x100000000ll), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfzl", int32_t(1), int64_t(0), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfnzl", int32_t(1), int64_t(0x100000000ll), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarIfnzl", sum, int64_t(0), int32_t(3));

	struct FusedCase
	{
		const char *mName;
		bool (*mPadded)(int32_t a, int32_t b);
	};
	const FusedCase fusedCases[] =
	{
		{"FarIfeqi", [](int32_t a, int32_t b) { return a != b; }},
		{"FarIfnei", [](int32_t a, int32_t b) { return a == b; }},
		{"FarIflti", [](int32_t a, int32_t b) { return a >= b; }},
		{"FarIfgei", [](int32_t a, int32_t b) { return a < b; }},
		{"FarIfgti", [](int32_t a, int32_t b) { return a <= b; }},
		{"FarIflei", [](int32_t a, int32_t b) { return a > b; }},
	};
	const int32_t operands[][2] = {{-1, 1}, {1, 1}, {1, -1}, {Bond::BOND_INT_MIN, Bond::BOND_INT_MAX}};
	for (const FusedCase &fusedCase: fusedCases)
	{
		for (const auto &pair: operands)
		{
			const int32_t expected = fusedCase.mPadded(pair[0], pair[1]) ? sum : 1;
			VALIDATE_FUNCTION_CALL(int32_t, fusedCase.mName, expected, pair[0], pair[1], int32_t(3));
		}
	}

	// c == 0 makes the padding sum zero, which shows that the right operand was evaluated. Bool
	// results are returned widened to 32 bits.
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrz", int32_t(1), true, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrz", int32_t(0), true, int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrz", int32_t(0), false, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrnz", int32_t(1), true, int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrnz", int32_t(1), false, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBrnz", int32_t(0), false, int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrz", int32_t(1), false, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrz", int32_t(0), false, int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrz", int32_t(0), true, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrnz", int32_t(1), false, int32_t(0));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrnz", int32_t(1), true, int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarNbrnz", int32_t(0), true, int32_t(0));

	VALIDATE_FUNCTION_CALL(int32_t, "FarGoto", int32_t(2), int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarGoto", sum, int32_t(0), int32_t(3));

	// Loops with far forward and backward branches, run 0, 1 and several times.
	VALIDATE_FUNCTION_CALL(int32_t, "FarWhile", int32_t(0), int32_t(4), int32_t(4), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarWhile", sum, int32_t(3), int32_t(4), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarWhile", sum * 3, int32_t(1), int32_t(4), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBreak", int32_t(0), int32_t(0), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBreak", sum, int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarBreak", sum * 3, int32_t(3), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarDo", sum, int32_t(1), int32_t(3));
	VALIDATE_FUNCTION_CALL(int32_t, "FarDo", sum * 3, int32_t(3), int32_t(3));
}


DEFINE_TEST(FarBranches)
{
	Bond::DefaultAllocator allocator;
	{
		TestFramework::SourceBuffer source((TestFramework::SourceBuffer::allocator_type(&allocator)));
		TestFramework::GenerateFarBranchSource(source);
		TestFramework::RunVMTestOnSource(
			__FILE__, __LINE__, "FarBranches", source.data(), source.size() - 1, &ValidateFarBranches);
	}
}


// Replacing branches with ext instructions doesn't move any code, so the lines remain right.
static void ValidateFarBranchLines(Bond::VM &vm)
{
	ValidateFarBranches(vm);

	// Each function is on a line of its own, in this order.
	const char *const functionNames[] =
	{
		"FarIfzi", "FarIfnzi", "FarIfzl", "FarIfnzl", "FarIfeqi", "FarIfnei", "FarIflti", "FarIfgei", "FarIfgti", "FarIflei",
		"FarBrz", "FarBrnz", "FarNbrz", "FarNbrnz", "FarGoto", "FarWhile", "FarBreak", "FarDo",
	};
	uint32_t expectedLine = 1;
	for (const char *functionName: functionNames)
	{
		const Bond::Function *function = vm.GetCodeSegment().FindFunction(functionName);
		ASSERT_FORMAT(function != nullptr, "Function '%s' is missing.", functionName);
		const size_t positions[] = {0, function->mCodeSize / 2, function->mCodeSize - 1};
		for (const size_t pc: positions)
		{
			const Bond::SourceLocation location = function->FindSourceLocation(pc);
			ASSERT_FORMAT(location.IsValid() && (strcmp(location.mFileName, "FarBranches") == 0) && (location.mLine == expectedLine),
				"Expected pc %d of '%s' to be on line %d, but was %d.", int(pc), functionName, int(expectedLine), int(location.mLine));
		}
		++expectedLine;
	}
}


DEFINE_TEST(FarBranchLines)
{
	Bond::DefaultAllocator allocator;
	{
		TestFramework::SourceBuffer source((TestFramework::SourceBuffer::allocator_type(&allocator)));
		TestFramework::GenerateFarBranchSource(source);
		TestFramework::RunVMTestOnSource(
			__FILE__, __LINE__, "FarBranches", source.data(), source.size() - 1, &ValidateFarBranchLines, nullptr, true);
	}
}


#define TEST_ITEMS                              \
  TEST_ITEM(Constants)                          \
  TEST_ITEM(StackOperations)                    \
  TEST_ITEM(MemoryOperations)                   \
  TEST_ITEM(TypeConversions)                    \
  TEST_ITEM(BinaryOperators)                    \
  TEST_ITEM(UnaryOperators)                     \
  TEST_ITEM(ComparisonOperators)                \
  TEST_ITEM(PropertyofOperators)                \
  TEST_ITEM(Branches)                           \
  TEST_ITEM(Pointers)                           \
  TEST_ITEM(CompoundAssignmentOperators)        \
  TEST_ITEM(FunctionCalls)                      \
  TEST_ITEM(Structs)                            \
  TEST_ITEM(BlockCopies)                        \
  TEST_ITEM(Initializers)                       \
  TEST_ITEM(GlobalData)                         \
  TEST_ITEM(Enums)                              \
  TEST_ITEM(ArithmeticConversions)              \
  TEST_ITEM(RuntimeErrors)                      \
  TEST_ITEM(UndefinedDivision)                  \
  TEST_ITEM(StackBoundary)                      \
  TEST_ITEM(MultiFileOneCbo)                    \
  TEST_ITEM(MultiFileTwoCbos)                   \
  TEST_ITEM(IncludeOnlyDoesNotLink)             \
  TEST_ITEM(InitOrderInFile)                    \
  TEST_ITEM(InitOrderOneCbo)                    \
  TEST_ITEM(InitOrderOneCboReversed)            \
  TEST_ITEM(InitOrderTwoCbos)                   \
  TEST_ITEM(DebugCallStack)                     \
  TEST_ITEM(DeepCallStack)                      \
  TEST_ITEM(DebugInfoCallStack)                 \
  TEST_ITEM(DebugInfoErrorMessage)              \
  TEST_ITEM(LineNumbers)                        \
  TEST_ITEM(NoLineNumbers)                      \
  TEST_ITEM(LineNumbersInit)                    \
  TEST_ITEM(CodeGenOptimizations)               \
  TEST_ITEM(FarFrameOffsets)                    \
  TEST_ITEM(OffsetLoads)                        \
  TEST_ITEM(FusedLoads)                         \
  TEST_ITEM(IncrementThroughPointer)            \
  TEST_ITEM(OffsetStores)                       \
  TEST_ITEM(ValueFirstStores)                   \
  TEST_ITEM(BaseOnTopIndexing)                  \
  TEST_ITEM(FusedBranches)                      \
  TEST_ITEM(WideTruthTests)                     \
  TEST_ITEM(TailBreakLoops)                     \
  TEST_ITEM(FarBranches)                        \
  TEST_ITEM(FarBranchLines)                     \

RUN_TESTS(VM, TEST_ITEMS)
