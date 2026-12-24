#include "framework/testvmframework.h"
#include "bond/api/libinclude.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/frontend.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/memorystreamfactory.h"
#include "bond/io/stdioinputstream.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/systems/defaultallocator.h"
#include "bond/tools/nativebindinggenerator.h"
#include "bond/vm/cboloader.h"
#include "nativestructs.inl"
#if BOND_INTERRUPTS_ENABLED
#include "bond/types/opcodes.h"
#include "framework/farbranchsource.h"
#include <chrono>
#include <thread>
#endif

class Vector3
{
public:
	Vector3(): mX(0), mY(0), mZ(0) {}
	Vector3(int x, int y, int z): mX(x), mY(y), mZ(z) {}

	int GetX() const { return mX; }
	void SetX(const int x) { mX = x; }

	int GetY() const { return mY; }
	void SetY(const int y) { mY = y; }

	int GetZ() const { return mZ; }
	void SetZ(const int z) { mZ = z; }

	int Dot(const Vector3 &other) const { return mX * other.mX + mY * other.mY + mZ * other.mZ; }

private:
	int mX;
	int mY;
	int mZ;
};


void Vector3__Dot(Bond::StackFrame &frame)
{
	const Vector3 &v1 = *frame.GetArg<const Vector3 *>(0);
	const Vector3 &v2 = *frame.GetArg<const Vector3 *>(1);
	const int dot = v1.Dot(v2);
	frame.SetReturnValue(int32_t(dot));
}


void Vector3__X__get(Bond::StackFrame &frame)
{
	const Vector3 &v = *frame.GetArg<const Vector3 *>(0);
	frame.SetReturnValue(int32_t(v.GetX()));
}


void Vector3__X__set(Bond::StackFrame &frame)
{
	Vector3 &v = *frame.GetArg<Vector3 *>(0);
	const int x = int(frame.GetArg<int32_t>(1));
	v.SetX(x);
}


void Vector3__Y__get(Bond::StackFrame &frame)
{
	const Vector3 &v = *frame.GetArg<const Vector3 *>(0);
	frame.SetReturnValue(int32_t(v.GetY()));
}


void Vector3__Y__set(Bond::StackFrame &frame)
{
	Vector3 &v = *frame.GetArg<Vector3 *>(0);
	const int y = int(frame.GetArg<int32_t>(1));
	v.SetY(y);
}


void Vector3__Z__get(Bond::StackFrame &frame)
{
	const Vector3 &v = *frame.GetArg<const Vector3 *>(0);
	frame.SetReturnValue(int32_t(v.GetZ()));
}


void Vector3__Z__set(Bond::StackFrame &frame)
{
	Vector3 &v = *frame.GetArg<Vector3 *>(0);
	const int z = int(frame.GetArg<int32_t>(1));
	v.SetZ(z);
}


DEFINE_VM_TEST_WITH_BINDING(NativeStructs, "scripts/vm_NativeStructs.bond", &NATIVE_STRUCTS_BINDING_COLLECTION)
{
	using namespace Bond;

	Vector3 v3a;
	Vector3 v3b;

	vm.CallVoidFunction("SetVector3", &v3a, int32_t(21), int32_t(-22), int32_t(23));
	ASSERT_FORMAT(v3a.GetX() == 21, "Expected 21, but was %" BOND_PRId32 ".", v3a.GetX());
	ASSERT_FORMAT(v3a.GetY() == -22, "Expected -22, but was %" BOND_PRId32 ".", v3a.GetY());
	ASSERT_FORMAT(v3a.GetZ() == 23, "Expected 23, but was %" BOND_PRId32 ".", v3a.GetZ());

	v3a = Vector3(44, 444, 4444);
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3X", int32_t(v3a.GetX()), &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.X." BOND_NATIVE_GETTER_SUFFIX, int32_t(v3a.GetX()), &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3Y", int32_t(v3a.GetY()), &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.Y." BOND_NATIVE_GETTER_SUFFIX, int32_t(v3a.GetY()), &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "GetVector3Z", int32_t(v3a.GetZ()), &v3a);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.Z." BOND_NATIVE_GETTER_SUFFIX, int32_t(v3a.GetZ()), &v3a);

	v3a = Vector3(1, 2, 3);
	vm.CallVoidFunction("Vector3.X." BOND_NATIVE_SETTER_SUFFIX, &v3a, int32_t(-31));
	ASSERT_MESSAGE((v3a.GetX() == -31) && (v3a.GetY() == 2) && (v3a.GetZ() == 3), "Vector3.X setter changed the wrong component.");
	vm.CallVoidFunction("Vector3.Y." BOND_NATIVE_SETTER_SUFFIX, &v3a, int32_t(-32));
	ASSERT_MESSAGE((v3a.GetX() == -31) && (v3a.GetY() == -32) && (v3a.GetZ() == 3), "Vector3.Y setter changed the wrong component.");
	vm.CallVoidFunction("Vector3.Z." BOND_NATIVE_SETTER_SUFFIX, &v3a, int32_t(-33));
	ASSERT_MESSAGE((v3a.GetX() == -31) && (v3a.GetY() == -32) && (v3a.GetZ() == -33), "Vector3.Z setter changed the wrong component.");

	v3a = Vector3(2, 3, 4);
	v3b = Vector3(5, -6, 7);
	VALIDATE_FUNCTION_CALL(int32_t, "DotVector3", int32_t(20), &v3a, &v3b);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3.Dot", int32_t(20), &v3a, &v3b);

	v3a = Vector3(17, 17, 17);
	int32_t oi = 91; int32_t ri = v3a.GetY() + oi;
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3AddY", ri, &v3a, oi);
	ASSERT_FORMAT(v3a.GetX() == 17, "Expected 17, but was %" BOND_PRId32 ".", v3a.GetX());
	ASSERT_FORMAT(v3a.GetY() == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, v3a.GetY());
	ASSERT_FORMAT(v3a.GetZ() == 17, "Expected 17, but was %" BOND_PRId32 ".", v3a.GetZ());

	v3a = Vector3(23, 23, 23);
	ri = v3a.GetY() + 1;
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3PreincrementY", ri, &v3a);
	ASSERT_FORMAT(v3a.GetY() == ri, "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri, v3a.GetY());

	v3a = Vector3(56, 56, 56);
	ri = v3a.GetY();
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3PostincrementY", ri, &v3a);
	ASSERT_FORMAT(v3a.GetY() == (ri + 1), "Expected %" BOND_PRId32 ", but was %" BOND_PRId32 ".", ri + 1, v3a.GetY());

	// The rhs sets Y to 100 before Y is read, so the result is 100 - 30.
	v3a = Vector3(8, 8, 8);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3SubYAfterCall", int32_t(70), &v3a, int32_t(100), int32_t(30));
	ASSERT_MESSAGE((v3a.GetX() == 8) && (v3a.GetY() == 70) && (v3a.GetZ() == 8), "Vector3SubYAfterCall changed the wrong components.");

	v3a = Vector3(8, 8, 8);
	VALIDATE_FUNCTION_CALL(int32_t, "Vector3SubY", int32_t(5), &v3a, int32_t(3));
	ASSERT_MESSAGE((v3a.GetX() == 8) && (v3a.GetY() == 5) && (v3a.GetZ() == 8), "Vector3SubY changed the wrong components.");
}


namespace
{
// Each returns a small integer whose C++ type differs in signedness from the declared Bond type.
void ReturnBoolFromChar(Bond::StackFrame &frame) { frame.SetReturnValue(int8_t(5)); }
void ReturnCharFromUChar(Bond::StackFrame &frame) { frame.SetReturnValue(uint8_t(200)); }
void ReturnUCharFromChar(Bond::StackFrame &frame) { frame.SetReturnValue(int8_t(-1)); }
void ReturnShortFromUShort(Bond::StackFrame &frame) { frame.SetReturnValue(uint16_t(0xffff)); }
void ReturnUShortFromShort(Bond::StackFrame &frame) { frame.SetReturnValue(int16_t(-1)); }


const Bond::NativeFunctionBinding NATIVE_TYPES_BINDING_FUNCTIONS[] =
{
	{"ReturnBoolFromChar", ReturnBoolFromChar, nullptr},
	{"ReturnCharFromUChar", ReturnCharFromUChar, nullptr},
	{"ReturnUCharFromChar", ReturnUCharFromChar, nullptr},
	{"ReturnShortFromUShort", ReturnShortFromUShort, nullptr},
	{"ReturnUShortFromShort", ReturnUShortFromShort, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection NATIVE_TYPES_BINDING_COLLECTION = {NATIVE_TYPES_BINDING_FUNCTIONS, 5};


enum NativeTypesEnum
{
	NATIVE_TYPES_ENUM_VALUE = 17
};


struct Pair
{
	int32_t a;
	int32_t b;
};
}


DEFINE_VM_TEST_WITH_BINDING(NativeTypes, "scripts/vm_NativeTypes.bond", &NATIVE_TYPES_BINDING_COLLECTION)
{
	using namespace Bond;

	// Small integer return values are widened according to the declared Bond type.
	VALIDATE_FUNCTION_CALL(uint32_t, "BoolReturnIsNormalized", uint32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "CharReturnIsSignExtended", uint32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "UCharReturnIsZeroExtended", uint32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "ShortReturnIsSignExtended", uint32_t(1));
	VALIDATE_FUNCTION_CALL(uint32_t, "UShortReturnIsZeroExtended", uint32_t(1));

	// Bool arguments are stored as 0 or 1 whatever type is used to pass them.
	VALIDATE_FUNCTION_CALL(uint32_t, "IsTrue", uint32_t(1), true);
	VALIDATE_FUNCTION_CALL(uint32_t, "IsTrue", uint32_t(1), uint8_t(23));
	VALIDATE_FUNCTION_CALL(uint32_t, "IsTrue", uint32_t(1), int8_t(-1));
	VALIDATE_FUNCTION_CALL(uint32_t, "IsTrue", uint32_t(0), int8_t(0));

	// Integers match by size, whichever fundamental type the fixed width typedefs alias.
	VALIDATE_FUNCTION_CALL(int32_t, "PassChar", int32_t(65), char(65));
	VALIDATE_FUNCTION_CALL(int32_t, "PassChar", int32_t(-3), static_cast<signed char>(-3));
	VALIDATE_FUNCTION_CALL(int64_t, "PassLong", int64_t(-5), static_cast<long long>(-5));
	VALIDATE_FUNCTION_CALL(int64_t, "PassLong", int64_t(6), static_cast<unsigned long long>(6));
	VALIDATE_FUNCTION_CALL(int32_t, "PassInt", int32_t(17), NATIVE_TYPES_ENUM_VALUE);
	VALIDATE_FUNCTION_CALL(uint32_t, "IsNull", uint32_t(1), nullptr);

	Pair pair = {3, 4};
	VALIDATE_FUNCTION_CALL(int32_t, "SumPair", int32_t(7), pair);
	VALIDATE_FUNCTION_CALL(int32_t, "SumPairPointer", int32_t(7), &pair);

#if BOND_RUNTIME_CHECKS_ENABLED
	int32_t intResult = 0;
	int64_t longResult = 0;
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("SumPair", &intResult, &pair));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("SumPairPointer", &intResult, pair));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("PassLong", &longResult, int32_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("PassChar", &intResult, int16_t(1)));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to access argument 0 using wrong type.", vm.CallFunction("PassInt", &intResult, 1.0f));
	ASSERT_BOND_EXCEPTION(Exception::API_MISUSE, "Attempt to call function with too many arguments.", vm.CallFunction("PassInt", &intResult, int32_t(1), int32_t(2)));
#endif
}


namespace
{
struct HostContext
{
	int32_t mValue;
};

int32_t gBoundValueA = 23;
int32_t gBoundValueB = 42;


void GetHostValue(Bond::StackFrame &frame)
{
	const HostContext *context = static_cast<const HostContext *>(frame.GetVM().GetUserData());
	frame.SetReturnValue(context->mValue);
}


// Bound to both GetBoundValueA and GetBoundValueB, with different user data.
void GetBoundValue(Bond::StackFrame &frame)
{
	frame.SetReturnValue(*static_cast<const int32_t *>(frame.GetNativeUserData()));
}


// Bound with null user data. The caller is a Bond function, whose frame has no native user data.
void HasNoBoundValue(Bond::StackFrame &frame)
{
	const bool callerHasNone = frame.GetVM().GetCallerStackFrame().GetNativeUserData() == nullptr;
	frame.SetReturnValue((frame.GetNativeUserData() == nullptr) && callerHasNone);
}


const Bond::NativeFunctionBinding USER_DATA_BINDING_FUNCTIONS[] =
{
	{"GetHostValue", GetHostValue, nullptr},
	{"GetBoundValueA", GetBoundValue, &gBoundValueA},
	{"GetBoundValueB", GetBoundValue, &gBoundValueB},
	{"HasNoBoundValue", HasNoBoundValue, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection USER_DATA_BINDING_COLLECTION = {USER_DATA_BINDING_FUNCTIONS, 4};
}


// Several VMs share one CodeSegment, each with its own host context, and one C++ function
// implements several native functions told apart by the user data of their bindings.
DEFINE_TEST(NativeUserData)
{
	using namespace Bond;
	using namespace TestFramework;

	uint8_t cboBuffer[MAX_CBO_SIZE];
	const size_t cboSize = CompileScriptToCbo(__FILE__, __LINE__, "scripts/vm_NativeUserData.bond", cboBuffer, MAX_CBO_SIZE);

	DefaultAllocator cboLoaderAllocator;
	DefaultAllocator vmAllocator;
	AllocationLeakGuard<DefaultAllocator> cboLoaderLeakGuard(cboLoaderAllocator, "CBO loader", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> vmLeakGuard(vmAllocator, "VM", __FILE__, __LINE__);

	try
	{
		CboLoader cboLoader(cboLoaderAllocator);
		cboLoader.AddNativeBindingCollection(USER_DATA_BINDING_COLLECTION);
		cboLoader.AddCboFile(cboBuffer, cboSize);
		CodeSegmentHandle codeSegmentHandle = cboLoader.Load();
		const CodeSegment &codeSegment = *codeSegmentHandle.get();

		HostContext contextA = {11};
		HostContext contextB = {13};
		HostContext contextC = {17};
		VM vmA(vmAllocator, codeSegment, 16 * 1024, nullptr, nullptr, nullptr, nullptr, &contextA);
		VM vmB(vmAllocator, codeSegment, 16 * 1024, nullptr, nullptr, nullptr, nullptr, &contextB);
		VM vmNone(vmAllocator, codeSegment, 16 * 1024);

		ASSERT_MESSAGE(vmA.GetUserData() == &contextA, "VM user data differs from the constructor argument.");
		ASSERT_MESSAGE(vmNone.GetUserData() == nullptr, "VM user data is not null by default.");

		// Through a Bond function, and directly from native code.
		ValidateFunctionCall<int32_t>(vmA, __FILE__, __LINE__, "CallGetHostValue", int32_t(11));
		ValidateFunctionCall<int32_t>(vmB, __FILE__, __LINE__, "CallGetHostValue", int32_t(13));
		ValidateFunctionCall<int32_t>(vmA, __FILE__, __LINE__, "GetHostValue", int32_t(11));

		vmA.SetUserData(&contextC);
		ValidateFunctionCall<int32_t>(vmA, __FILE__, __LINE__, "CallGetHostValue", int32_t(17));
		ValidateFunctionCall<int32_t>(vmB, __FILE__, __LINE__, "CallGetHostValue", int32_t(13));

		// The binding user data belongs to the CodeSegment, so every VM sees the same.
		ValidateFunctionCall<int32_t>(vmA, __FILE__, __LINE__, "CallGetBoundValueA", int32_t(23));
		ValidateFunctionCall<int32_t>(vmA, __FILE__, __LINE__, "CallGetBoundValueB", int32_t(42));
		ValidateFunctionCall<int32_t>(vmNone, __FILE__, __LINE__, "CallGetBoundValueA", int32_t(23));
		ValidateFunctionCall<int32_t>(vmNone, __FILE__, __LINE__, "GetBoundValueB", int32_t(42));
		ValidateFunctionCall<uint32_t>(vmNone, __FILE__, __LINE__, "CallHasNoBoundValue", uint32_t(1));

		const Function *getBoundValueA = codeSegment.FindFunction("GetBoundValueA");
		const Function *callGetBoundValueA = codeSegment.FindFunction("CallGetBoundValueA");
		ASSERT_MESSAGE((getBoundValueA != nullptr) && (getBoundValueA->mNativeUserData == &gBoundValueA),
			"Native function has the wrong user data.");
		ASSERT_MESSAGE((callGetBoundValueA != nullptr) && (callGetBoundValueA->mExtTable == nullptr),
			"Bond function without ext entries has an ext table.");
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(__FILE__, __LINE__, "%s", e.GetMessageText());
	}
}


namespace
{
void CallReenter(Bond::StackFrame &frame)
{
	int32_t result = 0;
	frame.GetVM().CallFunction("Reenter", &result, frame.GetArg<int32_t>(0));
	frame.SetReturnValue(result);
}


const Bond::NativeFunctionBinding NATIVE_RECURSION_BINDING_FUNCTIONS[] =
{
	{"CallReenter", CallReenter, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection NATIVE_RECURSION_BINDING_COLLECTION = {NATIVE_RECURSION_BINDING_FUNCTIONS, 1};
}


// Recursion that alternates between Bond and native functions is measured from the outermost call.
DEFINE_VM_TEST_WITH_BINDING(NativeRecursion, "scripts/vm_NativeRecursion.bond", &NATIVE_RECURSION_BINDING_COLLECTION)
{
	using namespace Bond;

	int32_t result = 0;
	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, "Native stack overflow", vm.CallFunction("Reenter", &result, int32_t(0)));
	VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(20), int32_t(20));
}


#if BOND_INTERRUPTS_ENABLED
namespace
{
void RequestInterrupt(Bond::StackFrame &frame)
{
	frame.GetVM().RequestInterrupt();
}


void SwallowInterrupt(Bond::StackFrame &frame)
{
	Bond::VM &vm = frame.GetVM();
	bool interrupted = false;
	vm.RequestInterrupt();
	try
	{
		int32_t result = 0;
		vm.CallFunction("Countdown", &result, int32_t(3));
	}
	catch (const Bond::Exception &e)
	{
		interrupted = e.GetCode() == Bond::Exception::INTERRUPTED;
	}
	frame.SetReturnValue(interrupted);
}


void DoNothing(Bond::StackFrame &) {}


const Bond::NativeFunctionBinding INTERRUPT_BINDING_FUNCTIONS[] =
{
	{"RequestInterrupt", RequestInterrupt, nullptr},
	{"SwallowInterrupt", SwallowInterrupt, nullptr},
	{"DoNothing", DoNothing, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection INTERRUPT_BINDING_COLLECTION = {INTERRUPT_BINDING_FUNCTIONS, 3};

// The first binding only, for sources that declare no other native function.
const Bond::NativeBindingCollection REQUEST_BINDING_COLLECTION = {INTERRUPT_BINDING_FUNCTIONS, 1};


// Returns the number of bytes of operands at pc, which follows the opcode.
size_t GetOperandSize(const uint8_t *code, size_t pc, Bond::OpCode opCode)
{
	using namespace Bond;
	switch (GetOpCodeParamType(opCode))
	{
		case OC_PARAM_NONE: return 0;
		case OC_PARAM_CHAR:
		case OC_PARAM_UCHAR: return 1;
		case OC_PARAM_SHORT_CHAR: return 3;
		case OC_PARAM_SHORT_SHORT: return 4;
		case OC_PARAM_SHORT_SHORT_CHAR: return 5;
		case OC_PARAM_LOOKUPSWITCH:
		{
			const size_t start = AlignUp(pc, sizeof(Value32));
			uint32_t numMatches = 0;
			memcpy(&numMatches, code + start + sizeof(Value32), sizeof(numMatches));
			return (start - pc) + ((2 + (2 * size_t(numMatches))) * sizeof(Value32));
		}
		case OC_PARAM_TABLESWITCH:
		{
			const size_t start = AlignUp(pc, sizeof(Value32));
			int32_t range[2] = {0, 0};
			memcpy(range, code + start + sizeof(Value32), sizeof(range));
			return (start - pc) + (size_t(4 + range[1] - range[0]) * sizeof(Value32));
		}
		default: return 2;
	}
}


// Asserts that every backward branch of the function, and at least one, has the given opcode. For ext, the
// branch is in the function's extended instruction table.
void AssertBackEdge(const Bond::VM &vm, const char *functionName, Bond::OpCode expectedOpCode)
{
	using namespace Bond;
	const Function *function = vm.GetCodeSegment().FindFunction(functionName);
	ASSERT_FORMAT(function != nullptr, "Failed to look up '%s'.", functionName);

	size_t numBackEdges = 0;
	size_t pc = 0;
	while (pc < function->mCodeSize)
	{
		const OpCode opCode = OpCode(function->mCode[pc++]);
		int32_t offset = 0;
		if (GetOpCodeParamType(opCode) == OC_PARAM_OFF16)
		{
			int16_t shortOffset = 0;
			memcpy(&shortOffset, function->mCode + pc, sizeof(shortOffset));
			offset = shortOffset;
		}
		else if (opCode == OPCODE_EXT)
		{
			uint16_t extIndex = 0;
			memcpy(&extIndex, function->mCode + pc, sizeof(extIndex));
			offset = function->mExtTable[extIndex].mOperand;
		}
		if (offset < 0)
		{
			++numBackEdges;
			ASSERT_FORMAT(opCode == expectedOpCode, "Expected '%s' to loop with %s, but it does with %s.",
				functionName, GetOpCodeMnemonic(expectedOpCode), GetOpCodeMnemonic(opCode));
		}
		pc += GetOperandSize(function->mCode, pc, opCode);
	}
	ASSERT_FORMAT(numBackEdges > 0, "Expected '%s' to have a backward branch.", functionName);
}


// Calls a function that requests an interrupt and then reaches the branch that closes its loop.
template <typename... Args>
void ValidateLoopInterrupt(Bond::VM &vm, const char *functionName, Bond::OpCode opCode, Args... args)
{
	using namespace Bond;
	AssertBackEdge(vm, functionName, opCode);

	int32_t result = 0;
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted\nint Loop", vm.CallFunction(functionName, &result, args...));
	ASSERT_FORMAT(vm.IsInterruptRequested(), "The interrupt of '%s' is no longer pending.", functionName);
	vm.ClearInterrupt();
}
}


DEFINE_VM_TEST_WITH_BINDING(Interrupts, "scripts/vm_Interrupts.bond", &INTERRUPT_BINDING_COLLECTION)
{
	using namespace Bond;

	int32_t result = 0;
	ASSERT_MESSAGE(!vm.IsInterruptRequested(), "An interrupt is pending in a new VM.");
	VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(5), int32_t(5));

	// Every branch that the compiler uses to close a loop.
	ValidateLoopInterrupt(vm, "LoopIfzi", OPCODE_IFZI, true);
	ValidateLoopInterrupt(vm, "LoopIfnzi", OPCODE_IFNZI, int32_t(3));
	ValidateLoopInterrupt(vm, "LoopIfzl", OPCODE_IFZL, int64_t(-1));
	ValidateLoopInterrupt(vm, "LoopIfnzl", OPCODE_IFNZL, int64_t(3));
	ValidateLoopInterrupt(vm, "LoopIfeqi", OPCODE_IFEQI, int32_t(0), int32_t(1));
	ValidateLoopInterrupt(vm, "LoopIfnei", OPCODE_IFNEI, int32_t(0), int32_t(3));
	ValidateLoopInterrupt(vm, "LoopIflti", OPCODE_IFLTI, int32_t(0), int32_t(3));
	ValidateLoopInterrupt(vm, "LoopIfgei", OPCODE_IFGEI, int32_t(3), int32_t(0));
	ValidateLoopInterrupt(vm, "LoopIfgti", OPCODE_IFGTI, int32_t(3), int32_t(0));
	ValidateLoopInterrupt(vm, "LoopIflei", OPCODE_IFLEI, int32_t(0), int32_t(3));
	ValidateLoopInterrupt(vm, "LoopGoto", OPCODE_GOTO, int32_t(3));

	// Calls to Bond and native functions, from Bond code.
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted\nint Countdown(", vm.CallFunction("CallAfterRequest", &result));
	vm.ClearInterrupt();
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted\nvoid DoNothing(", vm.CallFunction("CallNativeAfterRequest", &result));
	vm.ClearInterrupt();
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted\nint Countdown(", vm.CallFunction("SwallowInNative", &result));
	vm.ClearInterrupt();
	VALIDATE_FUNCTION_CALL(uint32_t, "SwallowInterrupt", uint32_t(1));
	vm.ClearInterrupt();

	// A request made before a call isn't lost, and stays pending until it is cleared.
	vm.RequestInterrupt();
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted", vm.CallFunction("Countdown", &result, int32_t(0)));
	ASSERT_BOND_EXCEPTION(Exception::INTERRUPTED, "Interrupted", vm.CallVoidFunction("DoNothing"));
	vm.ClearInterrupt();
	ASSERT_MESSAGE(!vm.IsInterruptRequested(), "ClearInterrupt() did not withdraw the request.");
	VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(5), int32_t(5));

	// The stack limit is restored.
	ASSERT_BOND_EXCEPTION(Exception::STACK_OVERFLOW, nullptr, vm.CallFunction("Recurse", &result, int32_t(0)));

	// A second thread interrupts an infinite loop. Without the delay, the request often coincides with
	// the start of the call, which must not overwrite it.
	for (int32_t i = 0; i < 200; ++i)
	{
		std::thread watchdog([&vm, i]()
			{
				if (i == 0)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
				}
				vm.RequestInterrupt();
			});
		bool interrupted = false;
		try
		{
			vm.CallVoidFunction("Forever");
		}
		catch (const Exception &e)
		{
			interrupted = e.GetCode() == Exception::INTERRUPTED;
		}
		watchdog.join();
		ASSERT_MESSAGE(interrupted, "The infinite loop was not interrupted.");
		vm.ClearInterrupt();
		VALIDATE_FUNCTION_CALL(int32_t, "Countdown", int32_t(5), int32_t(5));
	}
}


namespace
{
void ValidateInterruptFarBranch(Bond::VM &vm)
{
	ValidateLoopInterrupt(vm, "LoopFar", Bond::OPCODE_EXT, int32_t(3), int32_t(1));
}
}


// A loop whose body is too large for a 16-bit branch offset is closed by an ext instruction.
DEFINE_TEST(InterruptFarBranch)
{
	Bond::DefaultAllocator allocator;
	{
		TestFramework::SourceBuffer source((TestFramework::SourceBuffer::allocator_type(&allocator)));
		auto append = [&source](const char *text)
		{
			for (; *text != '\0'; ++text)
			{
				source.push_back(*text);
			}
		};
		append("native { void RequestInterrupt(); }\nint LoopFar(int n, int c) { int x = 0; RequestInterrupt(); do {\n");
		for (int32_t i = 0; i < (TestFramework::FAR_BRANCH_PAD_TERMS / 8); ++i)
		{
			append("x = x + ((c+c+c+c)+(c+c+c+c));\n");
		}
		append("n = n - 1; } while (n != 0); return x; }\n");
		TestFramework::RunVMTestOnSource(
			__FILE__, __LINE__, "InterruptFarBranch", source.data(), source.size(),
			&ValidateInterruptFarBranch, &REQUEST_BINDING_COLLECTION);
	}
}
#else
// Interrupts are opt-in: configure CMake with -DBOND_INTERRUPTS=ON to run these tests.
DEFINE_TEST(Interrupts) {}


DEFINE_TEST(InterruptFarBranch) {}
#endif


namespace
{
const size_t MAX_BINDING_FILE_SIZE = 4 * 1024;

// Reads a file and strips carriage returns, so that a CRLF checkout compares equal to LF output.
size_t ReadFileWithoutCarriageReturns(const char *assertFile, int assertLine, const char *fileName, char *buffer, size_t bufferSize)
{
	Bond::StdioInputStream stream(fileName);
	uint8_t rawBuffer[MAX_BINDING_FILE_SIZE];
	const size_t rawSize = stream.Read(rawBuffer, sizeof(rawBuffer));
	TestFramework::Assert(rawSize > 0, assertFile, assertLine, "Failed to read '%s'.", fileName);
	TestFramework::Assert(rawSize < sizeof(rawBuffer), assertFile, assertLine, "'%s' exceeds the %d byte test buffer.", fileName, int(sizeof(rawBuffer)));

	size_t size = 0;
	for (size_t i = 0; (i < rawSize) && (size < bufferSize); ++i)
	{
		if (rawBuffer[i] != '\r')
		{
			buffer[size++] = char(rawBuffer[i]);
		}
	}
	return size;
}


void AssertMatchesFile(const char *assertFile, int assertLine, const char *fileName, const char *actual, size_t actualSize)
{
	char expected[MAX_BINDING_FILE_SIZE];
	const size_t expectedSize = ReadFileWithoutCarriageReturns(assertFile, assertLine, fileName, expected, sizeof(expected));

	size_t i = 0;
	while ((i < expectedSize) && (i < actualSize) && (expected[i] == actual[i]))
	{
		++i;
	}

	const size_t EXCERPT_SIZE = 32;
	const size_t expectedExcerpt = ((expectedSize - i) < EXCERPT_SIZE) ? (expectedSize - i) : EXCERPT_SIZE;
	const size_t actualExcerpt = ((actualSize - i) < EXCERPT_SIZE) ? (actualSize - i) : EXCERPT_SIZE;
	TestFramework::Assert((i == expectedSize) && (i == actualSize), assertFile, assertLine,
		"Generated output differs from '%s' at offset %d. Expected \"%.*s\", but was \"%.*s\".",
		fileName, int(i), int(expectedExcerpt), expected + i, int(actualExcerpt), actual + i);
}
}


// The checked-in test/nativestructs.* files must match what the generator emits for the script.
DEFINE_TEST(NativeBindingGenerator)
{
	using namespace Bond;
	using namespace TestFramework;

	DefaultAllocator lexerAllocator;
	DefaultAllocator parserAllocator;
	DefaultAllocator streamFactoryAllocator;
	DefaultAllocator frontEndAllocator;
	AllocationLeakGuard<DefaultAllocator> lexerLeakGuard(lexerAllocator, "Lexer", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> parserLeakGuard(parserAllocator, "Parser", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> streamFactoryLeakGuard(streamFactoryAllocator, "Stream factory", __FILE__, __LINE__);
	AllocationLeakGuard<DefaultAllocator> frontEndLeakGuard(frontEndAllocator, "Front end", __FILE__, __LINE__);

	char cppBuffer[MAX_BINDING_FILE_SIZE];
	char hBuffer[MAX_BINDING_FILE_SIZE];
	size_t cppSize = 0;
	size_t hSize = 0;

	try
	{
		CompilerErrorBuffer errorBuffer;
		TokenCollectionStore tokenStore((TokenCollectionStore::allocator_type(&lexerAllocator)));
		ParseNodeStore parseNodeStore((ParseNodeStore::allocator_type(&parserAllocator)));
		Lexer lexer(lexerAllocator, errorBuffer);
		Parser parser(parserAllocator, errorBuffer, parseNodeStore);
		SemanticAnalyzer analyzer(errorBuffer);
		StdioStreamFactory streamFactory(streamFactoryAllocator, nullptr, nullptr, false);
		MemoryStreamFactory stdLibFactory(streamFactoryAllocator, INCLUDE_FILE_INDEX, &streamFactory, false);
		FrontEnd frontEnd(frontEndAllocator, tokenStore, lexer, parser, analyzer, stdLibFactory);
		frontEnd.AddInputFile("scripts/vm_NativeStructs.bond");
		const TranslationUnit *translationUnitList = frontEnd.Analyze();
		Assert(!errorBuffer.HasErrors(), __FILE__, __LINE__, "Failed to compile 'scripts/vm_NativeStructs.bond'.");

		MemoryOutputStream cppStream(cppBuffer, Stream::pos_t(sizeof(cppBuffer)));
		MemoryOutputStream hStream(hBuffer, Stream::pos_t(sizeof(hBuffer)));
		NativeBindingGenerator generator;
		generator.Generate(translationUnitList, cppStream, hStream, "NATIVE_STRUCTS_BINDING_COLLECTION", "nativestructs.h");
		cppSize = size_t(cppStream.GetPosition());
		hSize = size_t(hStream.GetPosition());
		Assert((cppSize < sizeof(cppBuffer)) && (hSize < sizeof(hBuffer)), __FILE__, __LINE__,
			"Generated bindings exceed the %d byte test buffer.", int(sizeof(cppBuffer)));
	}
	catch (const Exception &e)
	{
		throw AssertionFailure(__FILE__, __LINE__, "%s", e.GetMessageText());
	}

	AssertMatchesFile(__FILE__, __LINE__, "test/nativestructs.inl", cppBuffer, cppSize);
	AssertMatchesFile(__FILE__, __LINE__, "test/nativestructs.h", hBuffer, hSize);
}


#define TEST_ITEMS                              \
  TEST_ITEM(NativeStructs)                      \
  TEST_ITEM(NativeTypes)                        \
  TEST_ITEM(NativeUserData)                     \
  TEST_ITEM(NativeRecursion)                    \
  TEST_ITEM(NativeBindingGenerator)             \
  TEST_ITEM(Interrupts)                         \
  TEST_ITEM(InterruptFarBranch)                 \

RUN_TESTS(Native, TEST_ITEMS)
