// Build note for GCC: compile this file with -falign-labels=32. The CMake and GCC Makefile builds do
// this already. Projects that build Bond's sources with their own build system should do the same.
//
// The flag was added when GCC compiled the opcode switch in VM::ExecuteScriptFunction into one shared
// dispatch block that every handler jumped back to. Its speed depended heavily on where that block
// and the hot case labels fell relative to cache line boundaries, which shifted with unrelated code
// changes. A dispatch block that straddled a 64-byte line slowed every script by 15-20% in
// measurements. Aligning the labels to 32 bytes kept the dispatch block and the handlers from
// straddling lines. Threaded dispatch (BOND_VM_THREADED_DISPATCH below) has since replaced the shared
// block on GCC, but the alignment still keeps each handler from straddling lines. MSVC has no
// equivalent option, and Clang only has internal LLVM ones. #pragma GCC optimize("align-labels=32")
// is not a substitute, because it also changes GCC's inlining decisions in this file, making script
// function calls slower.

#include "bond/io/memoryoutputstream.h"
#include "bond/stl/algorithm.h"
#include "bond/systems/assert.h"
#include "bond/systems/error.h"
#include "bond/systems/math.h"
#include "bond/types/opcodes.h"
#include "bond/vm/vm.h"
#include <cstring>

// When 1, the VM counts executed opcodes and prints the counts to stderr at exit. Used to measure
// the effect of code generator changes on the number of dispatched instructions. It also counts
// pairs of opcodes that are adjacent in the code, where the second one was reached by falling
// through from the first, since only those pairs are candidates for fused instructions.
#ifndef BOND_VM_OPCODE_HISTOGRAM
#define BOND_VM_OPCODE_HISTOGRAM 0
#endif

// 1 when GCC or Clang compile with AddressSanitizer. See GetNativeStackAddress.
#define BOND_VM_ADDRESS_SANITIZER 0
#if defined(__SANITIZE_ADDRESS__) && defined(__GNUC__)
#undef BOND_VM_ADDRESS_SANITIZER
#define BOND_VM_ADDRESS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#undef BOND_VM_ADDRESS_SANITIZER
#define BOND_VM_ADDRESS_SANITIZER 1
#endif
#endif

// When 1, ExecuteScriptFunction dispatches with computed goto (labels as values, a GCC and Clang
// extension): each opcode handler ends with its own fetch and indirect jump through a table of
// handler addresses. When 0, it uses a switch in a loop. Defaults to 1 on GCC and Clang (including
// clang-cl), and to 0 elsewhere. MSVC has no computed goto, but it copies the dispatch of the
// switch into each handler by itself, which has the same effect.
#ifndef BOND_VM_THREADED_DISPATCH
#if defined(__GNUC__) || defined(__clang__)
#define BOND_VM_THREADED_DISPATCH 1
#else
#define BOND_VM_THREADED_DISPATCH 0
#endif
#endif

#if BOND_VM_OPCODE_HISTOGRAM
#include <cstdio>
#endif

namespace Bond
{

#if BOND_VM_OPCODE_HISTOGRAM
// Returns the number of operand bytes that follow the opcode, or a huge value for the switch
// instructions, whose variable-length tables are never fallen through.
static size_t GetHistogramOperandSize(OpCode opCode)
{
	switch (GetOpCodeParamType(opCode))
	{
		case OC_PARAM_NONE:
			return 0;
		case OC_PARAM_CHAR:
		case OC_PARAM_UCHAR:
			return 1;
		case OC_PARAM_SHORT_CHAR:
			return sizeof(Value16) + 1;
		case OC_PARAM_SHORT_SHORT:
			return 2 * sizeof(Value16);
		case OC_PARAM_SHORT_SHORT_CHAR:
			return (2 * sizeof(Value16)) + 1;
		case OC_PARAM_SHORT:
		case OC_PARAM_USHORT:
		case OC_PARAM_VAL32:
		case OC_PARAM_VAL64:
		case OC_PARAM_OFF16:
		case OC_PARAM_STRING:
		case OC_PARAM_NAME:
		case OC_PARAM_EXT:
			return sizeof(Value16);
		case OC_PARAM_LOOKUPSWITCH:
		case OC_PARAM_TABLESWITCH:
			break;
	}
	return size_t(1) << 30;
}


struct OpCodePairCount
{
	uint64_t mCount;
	uint8_t mFirst;
	uint8_t mSecond;

	bool operator<(const OpCodePairCount &other) const
	{
		// Descending by count.
		return mCount > other.mCount;
	}
};


struct OpCodeHistogram
{
	uint64_t mCounts[256] = {};
	uint64_t mPairs[256][256] = {};
	uint64_t mFallThroughs = 0;
	uint64_t mEntries = 0;

	void Record(OpCode prevOpCode, OpCode opCode, bool fellThrough)
	{
		++mCounts[opCode];
		if (fellThrough)
		{
			++mPairs[prevOpCode][opCode];
			++mFallThroughs;
		}
		else
		{
			++mEntries;
		}
	}

	~OpCodeHistogram()
	{
		for (int i = 0; i < int(NUM_OPCODES); ++i)
		{
			fprintf(stderr, "HIST %s %llu\n", GetOpCodeMnemonic(OpCode(i)), static_cast<unsigned long long>(mCounts[i]));
		}

		// Dispatches reached by falling through vs. by a taken branch or a function entry.
		fprintf(stderr, "FALLTHROUGH %llu\n", static_cast<unsigned long long>(mFallThroughs));
		fprintf(stderr, "ENTRY %llu\n", static_cast<unsigned long long>(mEntries));

		static OpCodePairCount pairs[256 * 256];
		size_t numPairs = 0;
		for (int i = 0; i < 256; ++i)
		{
			for (int j = 0; j < 256; ++j)
			{
				if (mPairs[i][j] != 0)
				{
					pairs[numPairs++] = OpCodePairCount{mPairs[i][j], uint8_t(i), uint8_t(j)};
				}
			}
		}
		sort(pairs, pairs + numPairs);
		for (size_t i = 0; i < numPairs; ++i)
		{
			fprintf(stderr, "PAIR %s %s %llu\n",
				GetOpCodeMnemonic(OpCode(pairs[i].mFirst)),
				GetOpCodeMnemonic(OpCode(pairs[i].mSecond)),
				static_cast<unsigned long long>(pairs[i].mCount));
		}
	}
};
static OpCodeHistogram gOpCodeHistogram;
#endif


struct MatchOffsetPair
{
	MatchOffsetPair(): match(0), offset(0) {}
	explicit MatchOffsetPair(int32_t m): match(m), offset(0) {}
	int32_t match;
	int32_t offset;

	bool operator<(const MatchOffsetPair &other) const
	{
		return match < other.match;
	}
};


// Helpers that move values and blocks between the stack and memory. They take their arguments in the
// order of memcpy: destination, then source, then size.
//
// All of them access memory through LoadValue and StoreValue, which use a fixed-size memcpy. That
// compiles to a single move in optimized builds, needs no alignment and is well defined whatever
// the type of the object stored at the address.
template <typename T>
inline T LoadValue(const void *source)
{
	T value;
	memcpy(&value, source, sizeof(T));
	return value;
}


template <typename T>
inline void StoreValue(void *dest, T value)
{
	memcpy(dest, &value, sizeof(T));
}


// Loads a SourceType, converts it to DestType and stores it: sign or zero extension, or truncation,
// when the types differ.
template <typename DestType, typename SourceType = DestType>
inline void CopyValue(void *dest, const void *source)
{
	StoreValue<DestType>(dest, DestType(LoadValue<SourceType>(source)));
}


template <typename T>
inline void SwapValues(void *a, void *b)
{
	const T valueA = LoadValue<T>(a);
	const T valueB = LoadValue<T>(b);
	StoreValue<T>(a, valueB);
	StoreValue<T>(b, valueA);
}


// Copies the first and the last word of a block of between one and two words. The two words overlap
// when the size is less than two words. Both are loaded before either is stored, so the source and
// the destination may overlap.
template <typename Word>
inline void CopyWordPair(void *dest, const void *source, size_t size)
{
	uint8_t *d = static_cast<uint8_t *>(dest);
	const uint8_t *s = static_cast<const uint8_t *>(source);
	const Word head = LoadValue<Word>(s);
	const Word tail = LoadValue<Word>(s + size - sizeof(Word));
	StoreValue<Word>(d, head);
	StoreValue<Word>(d + size - sizeof(Word), tail);
}


// Zeroes the first and the last word of a block of between one and two words.
template <typename Word>
inline void ZeroWordPair(void *dest, size_t size)
{
	uint8_t *d = static_cast<uint8_t *>(dest);
	StoreValue<Word>(d, Word(0));
	StoreValue<Word>(d + size - sizeof(Word), Word(0));
}


// Copies, or zeroes, the blocks of the struct instructions: loadmem, memcopy, memzero, returnmem and
// the arguments of invokealign. Their sizes are known only at run time, but are mostly small, such
// as an 8-byte Vec2. Blocks of up to 16 bytes are copied with at most two moves, instead of a call
// to the CRT.
//
// The handlers of ExecuteScriptFunction write the tiers out with the macros below, which end each
// tier with the given statement: BOND_VM_NEXT() for the handlers that go back to the dispatch,
// return for returnmem.
// - In the handlers that go back to the dispatch, the tiers must not join again before it. MSVC
//   copies the dispatch into the end of every handler, which is worth about 25%, but stops doing so
//   for the whole function as soon as a single handler has paths that join before the dispatch. So
//   those handlers update pc and sp first, then end each tier in its own BOND_VM_NEXT().
// - A function would do for returnmem, which ends in a return, but MSVC doesn't inline one into the
//   very large ExecuteScriptFunction.
// CopyBlock is for InvokeFunction, where the copies may overlap.
#define BOND_VM_COPY_BLOCK_AND(exitStatement, dest, source, size)                       \
	if ((size) > 16) { memcpy(dest, source, size); exitStatement; }                     \
	if ((size) >= 8) { CopyWordPair<uint64_t>(dest, source, size); exitStatement; }     \
	if ((size) >= 4) { CopyWordPair<uint32_t>(dest, source, size); exitStatement; }     \
	if ((size) >= 2) { CopyWordPair<uint16_t>(dest, source, size); exitStatement; }     \
	if ((size) == 1) { CopyValue<uint8_t>(dest, source); }                              \
	exitStatement

#define BOND_VM_COPY_BLOCK_AND_NEXT(dest, source, size) BOND_VM_COPY_BLOCK_AND(BOND_VM_NEXT(), dest, source, size)

#define BOND_VM_ZERO_BLOCK_AND_NEXT(dest, size)                                        \
	if ((size) > 16) { memset(dest, 0, size); BOND_VM_NEXT(); }                         \
	if ((size) >= 8) { ZeroWordPair<uint64_t>(dest, size); BOND_VM_NEXT(); }           \
	if ((size) >= 4) { ZeroWordPair<uint32_t>(dest, size); BOND_VM_NEXT(); }           \
	if ((size) >= 2) { ZeroWordPair<uint16_t>(dest, size); BOND_VM_NEXT(); }           \
	if ((size) == 1) { StoreValue<uint8_t>(dest, 0); }                                  \
	BOND_VM_NEXT()


// The dispatch of ExecuteScriptFunction. Every opcode handler starts with BOND_VM_CASE(opCode) and
// ends with BOND_VM_NEXT(), a return or BOND_VM_FALL_THROUGH_TO. Both forms share the handlers'
// code:
// - Switch (BOND_VM_THREADED_DISPATCH 0): BOND_VM_CASE is a case label of the switch on the opcode,
//   and BOND_VM_NEXT is a break back to the loop that fetches the next opcode.
// - Threaded (BOND_VM_THREADED_DISPATCH 1): BOND_VM_CASE is a plain label, and BOND_VM_NEXT fetches
//   the next opcode and jumps to its handler through a table of label addresses. Each handler then
//   has its own indirect jump, which the branch predictor tracks separately.
// BOND_VM_FETCH declares opCode, the opcode at pc, and moves pc past it. CboValidator rejects
// opcodes >= NUM_OPCODES, so neither form checks the range in Release builds.
#if BOND_VM_OPCODE_HISTOGRAM
#define BOND_VM_FETCH()                                                                \
	const size_t histPc = pc;                                                          \
	const OpCode opCode = static_cast<OpCode>(code[pc++]);                             \
	gOpCodeHistogram.Record(histPrevOpCode, opCode, histPc == histNextPc);             \
	histPrevOpCode = opCode;                                                           \
	histNextPc = histPc + 1 + GetHistogramOperandSize(opCode)
#else
#define BOND_VM_FETCH()                                                                \
	const OpCode opCode = static_cast<OpCode>(code[pc++])
#endif

// BOND_VM_FALL_THROUGH_TO(opCode) ends a handler that continues in the handler of opCode, which
// must follow it.
#if BOND_VM_THREADED_DISPATCH
#define BOND_VM_CASE(opCode) L_ ## opCode:
#define BOND_VM_FALL_THROUGH_TO(opCode) goto L_ ## opCode
#define BOND_VM_NEXT()                                                                 \
	do                                                                                 \
	{                                                                                  \
		BOND_VM_FETCH();                                                               \
		BOND_ASSERT(opCode < NUM_OPCODES);                                             \
		goto *dispatchTable[opCode];                                                   \
	} while (false)
#else
#define BOND_VM_CASE(opCode) case OPCODE_ ## opCode:
#define BOND_VM_FALL_THROUGH_TO(opCode) [[fallthrough]]
#define BOND_VM_NEXT() break
#endif


// Raises an error if an interrupt is requested. Used in the handlers of the branches that
// can close a loop: goto, the if instructions and ext. The compiler only emits the brz family and the
// switches as forward branches. Calls are covered by their native stack check.
//
// The if instructions check after they load their operands and offset, and before they update pc and
// sp. The position matters:
// - GCC and Clang compile them to a conditional move of pc. GCC emits a real branch instead, which is
//   mispredicted when the condition depends on the data, if the check comes before the loads. So would
//   any compiler if only the taken path had a check.
// - MSVC adds an instruction to almost every handler if the check comes after the updates. A check
//   after the branch would also make its paths join before the dispatch (see BOND_VM_COPY_BLOCK_AND).
//
// Checking only when the offset is negative would cost as much as the check itself.
#if BOND_INTERRUPTS_ENABLED
#define BOND_VM_POLL_INTERRUPT() if (GetNativeStackGuard() == INTERRUPT_GUARD) { RaiseNativeStackOverflow(); }
#else
#define BOND_VM_POLL_INTERRUPT()
#endif


// Copies size bytes from source to dest, with the semantics of memmove: overlapping blocks of up to
// 16 bytes are handled by CopyWordPair, larger ones by memmove. Used by InvokeFunction<true>, which
// MSVC compiles out of line, with CopyBlock inlined.
inline void CopyBlock(void *dest, const void *source, size_t size)
{
	if (size > 16)
	{
		memmove(dest, source, size);
	}
	else if (size >= 8)
	{
		CopyWordPair<uint64_t>(dest, source, size);
	}
	else if (size >= 4)
	{
		CopyWordPair<uint32_t>(dest, source, size);
	}
	else if (size >= 2)
	{
		CopyWordPair<uint16_t>(dest, source, size);
	}
	else if (size == 1)
	{
		CopyValue<uint8_t>(dest, source);
	}
}


SourceLocation StackFrame::GetCallerLocation() const
{
	const StackFrames &stackFrames = mVm.mStackFrames;
	auto it = stackFrames.cbegin();
	const auto end = stackFrames.cend();
	while ((it != end) && (&*it != this))
	{
		++it;
	}
	if ((it == end) || (++it == end) || (it->mFunction == nullptr) || it->mFunction->IsNative())
	{
		return SourceLocation();
	}

	// The caller is a Bond function suspended in the call, so its call site is set.
	return it->mFunction->FindSourceLocation(it->mPc);
}


void Invocation::Initialize(VM &vm, const QualifiedName &functionName, void *returnPointer)
{
	const CodeSegment &codeSegment = vm.GetCodeSegment();
	const Function *function = codeSegment.FindFunction(functionName);

	if (function == nullptr)
	{
		char buffer[Exception::MESSAGE_BUFFER_LENGTH];
		MemoryOutputStream stream(buffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));
		functionName.PrintTo(stream);
		BOND_ERROR_FORMAT(Exception::UNRESOLVED_SYMBOL, "Failed to look up function '%s'.", buffer);
	}

	Initialize(vm, *function, returnPointer);
}


void Invocation::Initialize(VM &vm, const char *functionName, void *returnPointer)
{
	const CodeSegment &codeSegment = vm.GetCodeSegment();
	const Function *function = codeSegment.FindFunction(functionName);
	BOND_CHECK_FORMAT(function != nullptr, Exception::UNRESOLVED_SYMBOL, "Failed to look up function '%s'.", functionName);
	Initialize(vm, *function, returnPointer);
}


// Returns the address of the given local variable, as a measure of how much of the native stack is
// in use. AddressSanitizer may move local variables to the heap, so the address of the frame is used
// instead when it is enabled. The native stack grows down on every supported platform.
BOND_FORCEINLINE uintptr_t GetNativeStackAddress(const void *local)
{
#if BOND_VM_ADDRESS_SANITIZER
	(void)local;
	return reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
#else
	return reinterpret_cast<uintptr_t>(local);
#endif
}


// Sets the lowest address of the native stack that calls may reach, unless an interrupt is requested.
// The compare and exchange keeps it from overwriting a request made by another thread.
inline void VM::SetNativeStackEnd(uintptr_t nativeStackEnd)
{
	mNativeStackEnd = nativeStackEnd;
#if BOND_INTERRUPTS_ENABLED
	uintptr_t guard = mNativeStackGuard.load(memory_order_relaxed);
	while ((guard != INTERRUPT_GUARD) &&
	       !mNativeStackGuard.compare_exchange_weak(guard, nativeStackEnd, memory_order_relaxed)) {}
#endif
}


// Returns the address below which a call raises an error: the end of the native stack that the VM may
// use, or INTERRUPT_GUARD if an interrupt is requested.
BOND_FORCEINLINE uintptr_t VM::GetNativeStackGuard() const
{
#if BOND_INTERRUPTS_ENABLED
	return mNativeStackGuard.load(memory_order_relaxed);
#else
	return mNativeStackEnd;
#endif
}


void Invocation::Initialize(VM &vm, const Function &function, void *returnPointer)
{
	if (GetNext() == &vm.mDummyFrame)
	{
		// This is the outermost call, so the native stack that the VM may use starts here.
		const char local = 0;
		const uintptr_t address = GetNativeStackAddress(&local);
		vm.SetNativeStackEnd((address > vm.mNativeStackLimit) ? (address - vm.mNativeStackLimit) : 0);
	}

	// The arguments start at the top of the previous frame.
	uint8_t *argBase = GetNext()->GetValue().mStackPointer;
	uint8_t *framePointer = AlignPointerUp(argBase + function.mArgSize, function.mFramePointerAlignment);
	uint8_t *stackPointer = AlignPointerUp(framePointer + function.mLocalSize, BOND_SLOT_SIZE);
	mValue.mFunction = &function;
	mValue.mFramePointer = framePointer;
	mValue.mStackPointer = stackPointer;
	mValue.mReturnPointer = reinterpret_cast<uint8_t *>(returnPointer);
	vm.ValidateFrame(argBase, size_t(framePointer - argBase) - function.mArgSize, function);
}


void Invocation::Call()
{
	StackFrame &frame = GetValue();
	const Function *function = frame.mFunction;

	// Native functions that call back into Bond recurse through here.
	const char local = 0;
	if (GetNativeStackAddress(&local) < frame.mVm.GetNativeStackGuard())
	{
		frame.mVm.RaiseNativeStackOverflow();
	}

#if BOND_RUNTIME_CHECKS_ENABLED
	if (mNextArg < function->mParamListSignature.mParamCount)
	{
		frame.mVm.RaiseError(Exception::API_MISUSE, "Attempt to call function with too few arguments.");
	}
#endif

	if (function->IsNative())
	{
		function->mNativeFunction(frame);
	}
	else
	{
		frame.mVm.ExecuteScriptFunction(frame, *function, frame.mFramePointer);
	}
}


VM::VM(
		Allocator &allocator,
		const CodeSegment &codeSegment,
		size_t stackSize,
		InputStream *stdIn,
		OutputStream *stdOut,
		OutputStream *stdErr,
		StreamFactory *streamFactory,
		void *userData):
	mStackFrames(),
	mDummyFrame(mStackFrames, *this),
	mAllocator(allocator),
	mCodeSegment(codeSegment),
	mStdIn(stdIn),
	mStdOut(stdOut),
	mStdErr(stdErr),
	mStreamFactory(streamFactory),
	mUserData(userData),
	mStack(allocator.AllocOwned<uint8_t>(stackSize)),
	mStackEnd(mStack.get() + stackSize),
	mNativeStackEnd(0),
	mNativeStackLimit(DEFAULT_NATIVE_STACK_LIMIT),
	mFunctionTable(codeSegment.GetFunctionTable())
#if BOND_INTERRUPTS_ENABLED
	, mNativeStackGuard(0)
#endif
{
	StackFrame &top = mDummyFrame.GetValue();
	top.mFunction = nullptr;
	top.mStackPointer = mStack.get();
	top.mFramePointer = mStack.get();
	top.mReturnPointer = nullptr;
}


VM::~VM()
{
}


void VM::ExecuteScriptFunction(StackFrame &frame, const Function &scriptFunction, uint8_t *framePointer)
{
	BOND_ASSERT(frame.mFunction == &scriptFunction);
	BOND_ASSERT(frame.mFramePointer == framePointer);
	BOND_ASSERT(frame.mStackPointer == (framePointer + scriptFunction.mLocalSize));
	const ConstantTables *constantTables = scriptFunction.mConstantTables;
	const uint8_t *code = scriptFunction.mCode;
	uint8_t *const fp = framePointer;
	uint8_t *sp = framePointer + scriptFunction.mLocalSize;
	size_t pc = 0;
#if BOND_VM_OPCODE_HISTOGRAM
	// Per call, so that invoke and the instruction after it count as a pair when the callee
	// returns, but invoke and the callee's first instruction don't.
	OpCode histPrevOpCode = OPCODE_NOP;
	size_t histNextPc = ~size_t(0);
#endif

#if BOND_VM_THREADED_DISPATCH
	// Built from BOND_OPCODE_LIST, so an opcode without a handler doesn't compile.
	static const void *const dispatchTable[] =
	{
#define BOND_OPCODE_ITEM(opCode, mnemonic, param, stackDelta) &&L_ ## opCode,
		BOND_OPCODE_LIST
#undef BOND_OPCODE_ITEM
	};
	BOND_VM_NEXT();
#else
	for (;;)
	{
		BOND_VM_FETCH();
		switch (opCode)
		{
#endif
			BOND_VM_CASE(CONSTC)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(static_cast<int8_t>(code[pc++]));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTUC)
			{
				*reinterpret_cast<uint32_t *>(sp) = static_cast<uint32_t>(code[pc++]);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTS)
			{
				*reinterpret_cast<int32_t *>(sp) = LoadValue<int16_t>(code + pc);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTUS)
			{
				*reinterpret_cast<uint32_t *>(sp) = LoadValue<uint16_t>(code + pc);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONST32)
			{
				const uint16_t valueIndex = LoadValue<uint16_t>(code + pc);
				CopyValue<uint32_t>(sp, constantTables->mValue32Table + valueIndex);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONST64)
			{
				const uint16_t valueIndex = LoadValue<uint16_t>(code + pc);
				CopyValue<uint64_t>(sp, constantTables->mValue64Table + valueIndex);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_N1)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(-1);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_0)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(0);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_1)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(1);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_2)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(2);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_4)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(4);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTI_8)
			{
				*reinterpret_cast<int32_t *>(sp) = static_cast<int32_t>(8);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_N1)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(-1);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_0)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(0);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_1)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(1);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_2)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(2);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_4)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(4);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTL_8)
			{
				*reinterpret_cast<int64_t *>(sp) = static_cast<int64_t>(8);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTF_0)
			{
				*reinterpret_cast<float *>(sp) = static_cast<float>(0.0f);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTF_1)
			{
				*reinterpret_cast<float *>(sp) = static_cast<float>(1.0f);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTF_2)
			{
				*reinterpret_cast<float *>(sp) = static_cast<float>(2.0f);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTD_0)
			{
				*reinterpret_cast<double *>(sp) = static_cast<double>(0.0);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTD_1)
			{
				*reinterpret_cast<double *>(sp) = static_cast<double>(1.0);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CONSTD_2)
			{
				*reinterpret_cast<double *>(sp) = static_cast<double>(2.0);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LEA_FP)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				*reinterpret_cast<uint8_t **>(sp) = fp + offset;
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LEA_G)
			{
				const uint16_t dataIndex = LoadValue<uint16_t>(code + pc);
				const DataEntry &dataEntry = mCodeSegment.GetDataEntryAtIndex(dataIndex);
				*reinterpret_cast<void **>(sp) = dataEntry.mData;
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LEA_STR)
			{
				const uint16_t stringIndex = LoadValue<uint16_t>(code + pc);
				*reinterpret_cast<const char **>(sp) = constantTables->mStringTable[stringIndex].data();
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOADC)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<int32_t, int8_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOADUC)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint32_t, uint8_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOADS)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<int32_t, int16_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOADUS)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint32_t, uint16_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD32)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint32_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD64)
			{
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint64_t>(sp - BOND_SLOT_SIZE, address);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD32_O)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) + uintptr_t(intptr_t(offset));
				CopyValue<uint32_t>(sp - BOND_SLOT_SIZE, reinterpret_cast<const void *>(address));
				pc += sizeof(Value16);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD64_O)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) + uintptr_t(intptr_t(offset));
				CopyValue<uint64_t>(sp - BOND_SLOT_SIZE, reinterpret_cast<const void *>(address));
				pc += sizeof(Value16);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD32_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				CopyValue<uint32_t>(sp, reinterpret_cast<const void *>(address));
				pc += 2 * sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD64_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				CopyValue<uint64_t>(sp, reinterpret_cast<const void *>(address));
				pc += 2 * sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			// The indexed loads take the index below the base address.
			BOND_VM_CASE(LOADC_X)
			{
				const uintptr_t base = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE);
				const int32_t index = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int16_t elementSize = LoadValue<int16_t>(code + pc);
				const uintptr_t address = base + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<int32_t, int8_t>(sp - (2 * BOND_SLOT_SIZE), reinterpret_cast<const void *>(address));
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD32_X)
			{
				const uintptr_t base = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE);
				const int32_t index = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int16_t elementSize = LoadValue<int16_t>(code + pc);
				const uintptr_t address = base + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<uint32_t>(sp - (2 * BOND_SLOT_SIZE), reinterpret_cast<const void *>(address));
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD64_X)
			{
				const uintptr_t base = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE);
				const int32_t index = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int16_t elementSize = LoadValue<int16_t>(code + pc);
				const uintptr_t address = base + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<uint64_t>(sp - (2 * BOND_SLOT_SIZE), reinterpret_cast<const void *>(address));
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			// The loads indexed through an address in the frame replace the index on top of the stack
			// with the element. Like the indexed stores, they compute their address in one expression.
			BOND_VM_CASE(LOADC_INDX)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(fp + LoadValue<int16_t>(code + pc)) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE)) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc + sizeof(Value16))));
				CopyValue<int32_t, int8_t>(sp - BOND_SLOT_SIZE, reinterpret_cast<const void *>(address));
				pc += 2 * sizeof(Value16);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD32_INDX)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(fp + LoadValue<int16_t>(code + pc)) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE)) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc + sizeof(Value16))));
				CopyValue<uint32_t>(sp - BOND_SLOT_SIZE, reinterpret_cast<const void *>(address));
				pc += 2 * sizeof(Value16);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOAD64_INDX)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(fp + LoadValue<int16_t>(code + pc)) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE)) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc + sizeof(Value16))));
				CopyValue<uint64_t>(sp - BOND_SLOT_SIZE, reinterpret_cast<const void *>(address));
				pc += 2 * sizeof(Value16);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOADMEM)
			{
				const size_t memSize = size_t(LoadValue<uint16_t>(code + pc));
				uint8_t *destAddress = sp - BOND_SLOT_SIZE;
				const void *sourceAddress = *reinterpret_cast<void **>(destAddress);
				pc += sizeof(Value16);
				sp = AlignPointerUp(destAddress + memSize, BOND_SLOT_SIZE);
				BOND_VM_COPY_BLOCK_AND_NEXT(destAddress, sourceAddress, memSize);
			}

			BOND_VM_CASE(STOREC)
			{
				void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<int8_t, int32_t>(address, sp - (2 * BOND_SLOT_SIZE));
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORES)
			{
				void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<int16_t, int32_t>(address, sp - (2 * BOND_SLOT_SIZE));
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE32)
			{
				void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint32_t>(address, sp - (2 * BOND_SLOT_SIZE));
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE64)
			{
				void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				CopyValue<uint64_t>(address, sp - (2 * BOND_SLOT_SIZE));
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE32_O)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) + uintptr_t(intptr_t(offset));
				CopyValue<uint32_t>(reinterpret_cast<void *>(address), sp - (2 * BOND_SLOT_SIZE));
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE64_O)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) + uintptr_t(intptr_t(offset));
				CopyValue<uint64_t>(reinterpret_cast<void *>(address), sp - (2 * BOND_SLOT_SIZE));
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE32_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				CopyValue<uint32_t>(reinterpret_cast<void *>(address), sp - BOND_SLOT_SIZE);
				pc += 2 * sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE64_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				CopyValue<uint64_t>(reinterpret_cast<void *>(address), sp - BOND_SLOT_SIZE);
				pc += 2 * sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			// The indexed stores compute their address in a single expression. Written as separate
			// statements like load32_x's, the three handlers made MSVC fall back to one shared
			// dispatch (1 indirect jump instead of about 200). Check msvc-listing.ps1 after changing
			// them. They take the index below the base address.
			BOND_VM_CASE(STOREC_X)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE))) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc)));
				CopyValue<int8_t, int32_t>(reinterpret_cast<void *>(address), sp - (3 * BOND_SLOT_SIZE));
				pc += sizeof(Value16);
				sp -= 3 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE32_X)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE))) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc)));
				CopyValue<uint32_t>(reinterpret_cast<void *>(address), sp - (3 * BOND_SLOT_SIZE));
				pc += sizeof(Value16);
				sp -= 3 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE64_X)
			{
				const uintptr_t address =
					*reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE) +
					uintptr_t(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE))) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc)));
				CopyValue<uint64_t>(reinterpret_cast<void *>(address), sp - (3 * BOND_SLOT_SIZE));
				pc += sizeof(Value16);
				sp -= 3 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			// The stores indexed through an address in the frame pop the index and the value below it.
			// Written as single expressions like the loads above, these handlers, together with
			// ptroffi and ptroffl written with separate locals for the base and the offset, made MSVC
			// fall back to one shared dispatch. Check msvc-listing.ps1 after changing any of them.
			BOND_VM_CASE(STOREC_INDX)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t elementSize = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const int32_t index = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<int8_t, int32_t>(reinterpret_cast<void *>(address), sp - (2 * BOND_SLOT_SIZE));
				pc += 2 * sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE32_INDX)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t elementSize = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const int32_t index = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<uint32_t>(reinterpret_cast<void *>(address), sp - (2 * BOND_SLOT_SIZE));
				pc += 2 * sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(STORE64_INDX)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t elementSize = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const int32_t index = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(static_cast<intptr_t>(index) * static_cast<intptr_t>(elementSize));
				CopyValue<uint64_t>(reinterpret_cast<void *>(address), sp - (2 * BOND_SLOT_SIZE));
				pc += 2 * sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSHC)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<int32_t, int8_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSHUC)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint32_t, uint8_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSHS)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<int32_t, int16_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSHUS)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint32_t, uint16_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint32_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_P0)
			{
				CopyValue<uint32_t>(sp, fp - (1 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_P1)
			{
				CopyValue<uint32_t>(sp, fp - (2 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_P2)
			{
				CopyValue<uint32_t>(sp, fp - (3 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_P3)
			{
				CopyValue<uint32_t>(sp, fp - (4 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_L0)
			{
				CopyValue<uint32_t>(sp, fp + (0 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_L1)
			{
				CopyValue<uint32_t>(sp, fp + (1 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_L2)
			{
				CopyValue<uint32_t>(sp, fp + (2 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH32_L3)
			{
				CopyValue<uint32_t>(sp, fp + (3 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint64_t>(sp, fp + offset);
				pc += sizeof(Value16);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_P0)
			{
				CopyValue<uint64_t>(sp, fp - (1 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_P1)
			{
				CopyValue<uint64_t>(sp, fp - (2 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_P2)
			{
				CopyValue<uint64_t>(sp, fp - (3 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_P3)
			{
				CopyValue<uint64_t>(sp, fp - (4 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_L0)
			{
				CopyValue<uint64_t>(sp, fp + (0 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_L1)
			{
				CopyValue<uint64_t>(sp, fp + (1 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_L2)
			{
				CopyValue<uint64_t>(sp, fp + (2 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PUSH64_L3)
			{
				CopyValue<uint64_t>(sp, fp + (3 * BOND_SLOT_SIZE));
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP)
			{
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POPC)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<int8_t, int32_t>(fp + offset, sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POPS)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<int16_t, int32_t>(fp + offset, sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP32)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint32_t>(fp + offset, sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP32_L0)
			{
				CopyValue<uint32_t>(fp + (0 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP32_L1)
			{
				CopyValue<uint32_t>(fp + (1 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP32_L2)
			{
				CopyValue<uint32_t>(fp + (2 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP32_L3)
			{
				CopyValue<uint32_t>(fp + (3 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP64)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				CopyValue<uint64_t>(fp + offset, sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP64_L0)
			{
				CopyValue<uint64_t>(fp + (0 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP64_L1)
			{
				CopyValue<uint64_t>(fp + (1 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP64_L2)
			{
				CopyValue<uint64_t>(fp + (2 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(POP64_L3)
			{
				CopyValue<uint64_t>(fp + (3 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(MEMCOPY)
			{
				const size_t memSize = size_t(LoadValue<uint16_t>(code + pc));
				const void *sourceAddress = *reinterpret_cast<void **>(sp - (2 * BOND_SLOT_SIZE));
				void *destAddress = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				BOND_VM_COPY_BLOCK_AND_NEXT(destAddress, sourceAddress, memSize);
			}

			BOND_VM_CASE(MEMZERO)
			{
				const size_t memSize = size_t(LoadValue<uint16_t>(code + pc));
				void *destAddress = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
				BOND_VM_ZERO_BLOCK_AND_NEXT(destAddress, memSize);
			}

			BOND_VM_CASE(DUP)
			{
				CopyValue<uint64_t>(sp, sp - BOND_SLOT_SIZE);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DUPINS)
			{
				CopyValue<uint64_t>(sp, sp - BOND_SLOT_SIZE);
				CopyValue<uint64_t>(sp - BOND_SLOT_SIZE, sp - (2 * BOND_SLOT_SIZE));
				CopyValue<uint64_t>(sp - (2 * BOND_SLOT_SIZE), sp);
				sp += BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(SWAP)
			{
				SwapValues<uint64_t>(sp - (2 * BOND_SLOT_SIZE), sp - BOND_SLOT_SIZE);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ITOC)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int8_t>(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(UITOUC)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint8_t>(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ITOS)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int16_t>(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(UITOUS)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint16_t>(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ITOL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				const int32_t *b = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*a = *b;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(UITOUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - BOND_SLOT_SIZE);
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				*a = *b;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ITOF)
			{
				float *a = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				const int32_t *b = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<float>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(UITOF)
			{
				float *a = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<float>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ITOD)
			{
				double *a = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				const int32_t *b = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<double>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(UITOD)
			{
				double *a = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<double>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LTOI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int64_t *b = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int32_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LTOF)
			{
				float *a = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				const int64_t *b = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<float>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ULTOF)
			{
				float *a = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<float>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LTOD)
			{
				double *a = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				const int64_t *b = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<double>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ULTOD)
			{
				double *a = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<double>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(FTOI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const float *b = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int32_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(FTOUI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				const float *b = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint32_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(FTOL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				const float *b = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int64_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(FTOUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - BOND_SLOT_SIZE);
				const float *b = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint64_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(FTOD)
			{
				double *a = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				const float *b = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<double>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DTOI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const double *b = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int32_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DTOUI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - BOND_SLOT_SIZE);
				const double *b = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint32_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DTOL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				const double *b = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<int64_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DTOUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - BOND_SLOT_SIZE);
				const double *b = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<uint64_t>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DTOF)
			{
				float *a = reinterpret_cast<float *>(sp - BOND_SLOT_SIZE);
				const double *b = reinterpret_cast<double *>(sp - BOND_SLOT_SIZE);
				*a = static_cast<float>(*b);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PTRADD)
			{
				uintptr_t *ptr = reinterpret_cast<uintptr_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				*ptr += uintptr_t(intptr_t(offset));
				pc += sizeof(Value16);
			}
			BOND_VM_NEXT();

			// ptroffi and ptroffl take the index below the base address, and replace both with the
			// resulting address. See STORE32_INDX before changing their form.
			BOND_VM_CASE(PTROFFI)
			{
				intptr_t *ptr = reinterpret_cast<intptr_t *>(sp - (2 * BOND_SLOT_SIZE));
				*ptr = *reinterpret_cast<intptr_t *>(sp - BOND_SLOT_SIZE) +
					(static_cast<intptr_t>(*reinterpret_cast<int32_t *>(ptr)) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc)));
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PTROFFL)
			{
				intptr_t *ptr = reinterpret_cast<intptr_t *>(sp - (2 * BOND_SLOT_SIZE));
				*ptr = *reinterpret_cast<intptr_t *>(sp - BOND_SLOT_SIZE) +
					(static_cast<intptr_t>(*reinterpret_cast<int64_t *>(ptr)) * static_cast<intptr_t>(LoadValue<int16_t>(code + pc)));
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(PTRDIFF)
			{
				intptr_t *a = reinterpret_cast<intptr_t *>(sp - (2 * BOND_SLOT_SIZE));
				intptr_t *b = reinterpret_cast<intptr_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t elementSize = LoadValue<int16_t>(code + pc);
				*a = (*a - *b) / static_cast<intptr_t>(elementSize);
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INCI)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uint32_t value = static_cast<uint32_t>(static_cast<int8_t>(code[pc + 2]));
				pc += 3;
				*reinterpret_cast<uint32_t *>(fp + offset) += value;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INCL)
			{
				const int16_t offset = LoadValue<int16_t>(code + pc);
				const uint64_t value = static_cast<uint64_t>(static_cast<int8_t>(code[pc + 2]));
				pc += 3;
				*reinterpret_cast<uint64_t *>(fp + offset) += value;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INCI_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uint32_t value = static_cast<uint32_t>(static_cast<int8_t>(code[pc + (2 * sizeof(Value16))]));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				pc += (2 * sizeof(Value16)) + 1;
				*reinterpret_cast<uint32_t *>(address) += value;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INCL_IND)
			{
				const int16_t frameOffset = LoadValue<int16_t>(code + pc);
				const int16_t fieldOffset = LoadValue<int16_t>(code + pc + sizeof(Value16));
				const uint64_t value = static_cast<uint64_t>(static_cast<int8_t>(code[pc + (2 * sizeof(Value16))]));
				const uintptr_t address = *reinterpret_cast<uintptr_t *>(fp + frameOffset) + uintptr_t(intptr_t(fieldOffset));
				pc += (2 * sizeof(Value16)) + 1;
				*reinterpret_cast<uint64_t *>(address) += value;
			}
			BOND_VM_NEXT();

			// Integer addition, subtraction, multiplication, negation and left shifts are performed
			// on unsigned types so that overflow wraps instead of being undefined behaviour. The
			// resulting bits are the same for signed and unsigned operands.
			BOND_VM_CASE(ADDI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a += *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ADDL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a += *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ADDF)
			{
				float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				*a += *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ADDD)
			{
				double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				*a += *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(SUBI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a -= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(SUBL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a -= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(SUBF)
			{
				float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				*a -= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(SUBD)
			{
				double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				*a -= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(MULI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a *= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(MULL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a *= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(MULF)
			{
				float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				*a *= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(MULD)
			{
				double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				*a *= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVUI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVF)
			{
				float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(DIVD)
			{
				double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				*a /= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(REMI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a %= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(REMUI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a %= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(REML)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a %= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(REMUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a %= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LSHI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a <<= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LSHL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a <<= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(RSHI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a >>= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(RSHUI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a >>= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(RSHL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a >>= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(RSHUL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a >>= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ANDI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a &= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ANDL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a &= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ORI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a |= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(ORL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a |= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(XORI)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a ^= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(XORL)
			{
				int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a ^= *b;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NEGI)
			{
				uint32_t *a = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a = uint32_t(0) - *a;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NEGL)
			{
				uint64_t *a = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a = uint64_t(0) - *a;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NEGF)
			{
				float *a = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				*a = -(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NEGD)
			{
				double *a = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				*a = -(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NOT)
			{
				int32_t *a = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*a = !(*a);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(TSTL)
			{
				const int64_t a = *reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				*result = (a != 0) ? 1 : 0;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPEQI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a == *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPEQL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a == *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPEQF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a == *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPEQD)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a == *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPNEI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a != *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPNEL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a != *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPNEF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a != *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPNED)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a != *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTUI)
			{
				const uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTUL)
			{
				const uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLTD)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a < *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLEI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLEUI)
			{
				const uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLEL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLEUL)
			{
				const uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLEF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPLED)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a <= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTUI)
			{
				const uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTUL)
			{
				const uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGTD)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a > *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGEI)
			{
				const int32_t *a = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t *b = reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGEUI)
			{
				const uint32_t *a = reinterpret_cast<uint32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint32_t *b = reinterpret_cast<uint32_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGEL)
			{
				const int64_t *a = reinterpret_cast<int64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int64_t *b = reinterpret_cast<int64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGEUL)
			{
				const uint64_t *a = reinterpret_cast<uint64_t *>(sp - (2 * BOND_SLOT_SIZE));
				const uint64_t *b = reinterpret_cast<uint64_t *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGEF)
			{
				const float *a = reinterpret_cast<float *>(sp - (2 * BOND_SLOT_SIZE));
				const float *b = reinterpret_cast<float *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(CMPGED)
			{
				const double *a = reinterpret_cast<double *>(sp - (2 * BOND_SLOT_SIZE));
				const double *b = reinterpret_cast<double *>(sp - (1 * BOND_SLOT_SIZE));
				int32_t *result = reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				*result = (*a >= *b) ? 1 : 0;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NBRZ)
			{
				int32_t *condition = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*condition = (*condition == 0) ? 1 : 0;
			}
			BOND_VM_FALL_THROUGH_TO(BRZ);

			BOND_VM_CASE(BRZ)
			{
				const int32_t condition = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				pc += sizeof(Value16);
				if (condition == 0)
				{
					pc += offset;
				}
				else
				{
					sp -= BOND_SLOT_SIZE;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NBRNZ)
			{
				int32_t *condition = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				*condition = (*condition == 0) ? 1 : 0;
			}
			BOND_VM_FALL_THROUGH_TO(BRNZ);

			BOND_VM_CASE(BRNZ)
			{
				const int32_t condition = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				pc += sizeof(Value16);
				if (condition != 0)
				{
					pc += offset;
				}
				else
				{
					sp -= BOND_SLOT_SIZE;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFZI)
			{
				const int32_t condition = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
				if (condition == 0)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFNZI)
			{
				const int32_t condition = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
				if (condition != 0)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFZL)
			{
				const int64_t condition = *reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
				if (condition == 0)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFNZL)
			{
				const int64_t condition = *reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= BOND_SLOT_SIZE;
				if (condition != 0)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFEQI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a == b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFNEI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a != b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFLTI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a < b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFGEI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a >= b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFGTI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a > b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(IFLEI)
			{
				const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
				const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
				const int16_t offset = LoadValue<int16_t>(code + pc);
				BOND_VM_POLL_INTERRUPT();
				pc += sizeof(Value16);
				sp -= 2 * BOND_SLOT_SIZE;
				if (a <= b)
				{
					pc += offset;
				}
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(GOTO)
			{
				BOND_VM_POLL_INTERRUPT();
				const int16_t offset = LoadValue<int16_t>(code + pc);
				pc += sizeof(Value16) + offset;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(LOOKUPSWITCH)
			{
				pc = AlignUp(pc, sizeof(Value32));
				const int32_t defaultOffset = *reinterpret_cast<const int32_t *>(code + pc);
				const uint32_t numMatches = *reinterpret_cast<const uint32_t *>(code + pc + sizeof(Value32));
				const MatchOffsetPair *jumpTable =
					reinterpret_cast<const MatchOffsetPair *>(code + pc + (2 * sizeof(Value32)));
				const MatchOffsetPair *jumpTableEnd = jumpTable + numMatches;
				const MatchOffsetPair condition(*reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE));
				const MatchOffsetPair *pair = lower_bound(jumpTable, jumpTableEnd, condition);
				const int32_t offset =
					((pair < jumpTableEnd) && (pair->match == condition.match)) ? pair->offset : defaultOffset;
				pc += ((2 + (numMatches * 2)) * sizeof(Value32)) + offset;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(TABLESWITCH)
			{
				pc = AlignUp(pc, sizeof(Value32));
				const int32_t defaultOffset = *reinterpret_cast<const int32_t *>(code + pc);
				const int32_t minMatch = *reinterpret_cast<const uint32_t *>(code + pc + sizeof(Value32));
				const int32_t maxMatch = *reinterpret_cast<const uint32_t *>(code + pc + (2 * sizeof(Value32)));
				const int32_t *jumpTable = reinterpret_cast<const int32_t *>(code + pc + (3 * sizeof(Value32)));
				const int32_t index = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
				const int32_t offset =
					((index >= minMatch) && (index <= maxMatch)) ? jumpTable[index - minMatch] : defaultOffset;
				pc += ((4 + maxMatch - minMatch) * sizeof(Value32)) + offset;
				sp -= BOND_SLOT_SIZE;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INVOKE)
			{
				// Record the call site for debuggers and call stack dumps. It is not cleared after
				// the call, since a frame's call site is only read while the frame is not on top.
				frame.mPc = pc - 1;
				frame.mOperandStackPointer = sp;
				const uint16_t functionIndex = LoadValue<uint16_t>(code + pc);
				pc += sizeof(Value16);
				const Function &function = mFunctionTable[functionIndex];
				sp = InvokeFunction<false>(function, sp);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(INVOKEALIGN)
			{
				// Record the call site for debuggers and call stack dumps. It is not cleared after
				// the call, since a frame's call site is only read while the frame is not on top.
				frame.mPc = pc - 1;
				frame.mOperandStackPointer = sp;
				const uint16_t functionIndex = LoadValue<uint16_t>(code + pc);
				pc += sizeof(Value16);
				const Function &function = mFunctionTable[functionIndex];
				sp = InvokeAlignedFunction(function, sp);
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(RETURN)
				return;

			BOND_VM_CASE(RETURN32)
			{
				CopyValue<uint32_t>(frame.mReturnPointer, sp - BOND_SLOT_SIZE);
			}
			return;

			BOND_VM_CASE(RETURN64)
			{
				CopyValue<uint64_t>(frame.mReturnPointer, sp - BOND_SLOT_SIZE);
			}
			return;

			BOND_VM_CASE(RETURNMEM)
			{
				const size_t memSize = size_t(LoadValue<uint16_t>(code + pc));
				const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
				BOND_VM_COPY_BLOCK_AND(return, frame.mReturnPointer, address, memSize);
			}

			BOND_VM_CASE(EXT)
			{
				BOND_VM_POLL_INTERRUPT();
				const uint16_t extIndex = LoadValue<uint16_t>(code + pc);
				pc += sizeof(Value16);
				const Function &function = *frame.mFunction;
				BOND_ASSERT(extIndex < function.mExtCount);
				const ExtEntry &entry = function.mExtTable[extIndex];
				const ExtResult result = ExecuteExtInstruction(entry, pc, sp, fp, frame.mReturnPointer);
				if (entry.mOpCode == OPCODE_RETURNMEM)
				{
					return;
				}
				pc = result.mPc;
				sp = result.mSp;
			}
			BOND_VM_NEXT();

			BOND_VM_CASE(NOP) BOND_VM_NEXT();

#if !BOND_VM_THREADED_DISPATCH
			// CboValidator rejects opcodes >= NUM_OPCODES, so no dispatch gets here. Saying so
			// removes the range check that compilers emit before the jump table on every dispatch.
			// Unlike a throwing default, which adds code to the loop and was rejected for moving
			// timings, an unreachable one adds none.
			case NUM_OPCODES:
			default:
				BOND_ASSERT_FAIL();
				BOND_UNREACHABLE();
		}
	}
#endif
}


// Executes an entry of a function's extended instruction table: an instruction whose operand
// doesn't fit in its normal encoding. It is rarely executed, so it is kept out of the dispatch loop
// of ExecuteScriptFunction. The pc is just past the ext instruction, which is where a branch offset
// is relative to. The semantics match those of the short instructions in ExecuteScriptFunction. The
// caller returns from the function after a returnmem.
BOND_NOINLINE VM::ExtResult VM::ExecuteExtInstruction(const ExtEntry &entry, size_t pc, uint8_t *sp, uint8_t *fp, uint8_t *returnPointer)
{
	const int32_t operand = entry.mOperand;
	switch (entry.mOpCode)
	{
		case OPCODE_LEA_FP:
		{
			*reinterpret_cast<uint8_t **>(sp) = fp + operand;
			sp += BOND_SLOT_SIZE;
		}
		break;

		case OPCODE_LOADMEM:
		{
			const size_t memSize = size_t(uint32_t(operand));
			const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
			memcpy(sp - BOND_SLOT_SIZE, address, memSize);
			sp = AlignPointerUp(sp - BOND_SLOT_SIZE + memSize, BOND_SLOT_SIZE);
		}
		break;

		case OPCODE_MEMCOPY:
		{
			const size_t memSize = size_t(uint32_t(operand));
			const void *sourceAddress = *reinterpret_cast<void **>(sp - (2 * BOND_SLOT_SIZE));
			void *destAddress = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
			memcpy(destAddress, sourceAddress, memSize);
			sp -= 2 * BOND_SLOT_SIZE;
		}
		break;

		case OPCODE_MEMZERO:
		{
			const size_t memSize = size_t(uint32_t(operand));
			void *destAddress = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
			memset(destAddress, 0, memSize);
			sp -= BOND_SLOT_SIZE;
		}
		break;

		case OPCODE_RETURNMEM:
		{
			const size_t memSize = size_t(uint32_t(operand));
			const void *address = *reinterpret_cast<void **>(sp - BOND_SLOT_SIZE);
			memcpy(returnPointer, address, memSize);
		}
		break;

		case OPCODE_NBRZ:
		case OPCODE_BRZ:
		{
			int32_t *condition = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
			if (entry.mOpCode == OPCODE_NBRZ)
			{
				*condition = (*condition == 0) ? 1 : 0;
			}
			if (*condition == 0)
			{
				pc += operand;
			}
			else
			{
				sp -= BOND_SLOT_SIZE;
			}
		}
		break;

		case OPCODE_NBRNZ:
		case OPCODE_BRNZ:
		{
			int32_t *condition = reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
			if (entry.mOpCode == OPCODE_NBRNZ)
			{
				*condition = (*condition == 0) ? 1 : 0;
			}
			if (*condition != 0)
			{
				pc += operand;
			}
			else
			{
				sp -= BOND_SLOT_SIZE;
			}
		}
		break;

		case OPCODE_IFZI:
		case OPCODE_IFNZI:
		{
			const int32_t condition = *reinterpret_cast<int32_t *>(sp - BOND_SLOT_SIZE);
			sp -= BOND_SLOT_SIZE;
			if ((condition == 0) == (entry.mOpCode == OPCODE_IFZI))
			{
				pc += operand;
			}
		}
		break;

		case OPCODE_IFZL:
		case OPCODE_IFNZL:
		{
			const int64_t condition = *reinterpret_cast<int64_t *>(sp - BOND_SLOT_SIZE);
			sp -= BOND_SLOT_SIZE;
			if ((condition == 0) == (entry.mOpCode == OPCODE_IFZL))
			{
				pc += operand;
			}
		}
		break;

		case OPCODE_IFEQI:
		case OPCODE_IFNEI:
		case OPCODE_IFLTI:
		case OPCODE_IFGEI:
		case OPCODE_IFGTI:
		case OPCODE_IFLEI:
		{
			const int32_t a = *reinterpret_cast<int32_t *>(sp - (2 * BOND_SLOT_SIZE));
			const int32_t b = *reinterpret_cast<int32_t *>(sp - (1 * BOND_SLOT_SIZE));
			sp -= 2 * BOND_SLOT_SIZE;
			bool taken = false;
			switch (entry.mOpCode)
			{
				case OPCODE_IFEQI: taken = a == b; break;
				case OPCODE_IFNEI: taken = a != b; break;
				case OPCODE_IFLTI: taken = a < b; break;
				case OPCODE_IFGEI: taken = a >= b; break;
				case OPCODE_IFGTI: taken = a > b; break;
				case OPCODE_IFLEI: taken = a <= b; break;
				default: break;
			}
			if (taken)
			{
				pc += operand;
			}
		}
		break;

		case OPCODE_GOTO:
		{
			pc += operand;
		}
		break;

		default:
		{
			// The CboValidator only accepts the opcodes handled above (see IsExtOpCode).
			BOND_ASSERT_MESSAGE(false, "Invalid opcode in extended instruction table.");
		}
		break;
	}

	return ExtResult{pc, sp};
}


// Forced inline, so that a call through OPCODE_INVOKE costs one C++ call, into
// ExecuteScriptFunction, rather than two: g++ and clang++ otherwise call it out of line. The rarer
// OPCODE_INVOKEALIGN goes through InvokeAlignedFunction, which keeps its argument moves out of the
// dispatch loop.
template <bool ALIGN_FRAME>
BOND_FORCEINLINE uint8_t *VM::InvokeFunction(const Function &function, uint8_t *stackTop)
{
	// Functions return values on top of the stack with the exception of functions that return
	// structs. Those functions expect an additional argument on the operand stack to indicate
	// where the value should be returned. So for functions that return a struct, we have to
	// pay particular attention to locating the top of the arguments, the return address and
	// where we leave the stack pointer when the function returns, since the return value is
	// not left on top of the stack.
	//
	// argBase is the start of the packed arguments. The return value of a function that returns
	// neither void nor a struct overwrites the first of them.
	uint8_t *argBase;
	uint8_t *returnPointer;
	uint8_t *finalStackPointer;
	switch (function.mReturnSignature.mType)
	{
		case SIG_AGGREGATE:
			argBase = stackTop - BOND_SLOT_SIZE - function.mPackedArgSize;
			returnPointer = *reinterpret_cast<uint8_t **>(stackTop - BOND_SLOT_SIZE);
			finalStackPointer = argBase;
			break;
		case SIG_VOID:
			argBase = stackTop - function.mPackedArgSize;
			returnPointer = nullptr;
			finalStackPointer = argBase;
			break;
		default:
			argBase = stackTop - function.mPackedArgSize;
			returnPointer = argBase;
			finalStackPointer = argBase + BOND_SLOT_SIZE;
			break;
	}

	// The CboLoader selects OPCODE_INVOKEALIGN for functions whose frame pointer requires more than
	// slot alignment. Otherwise the packed arguments are already where the frame expects them. On a
	// little endian host, that includes small integers widened to 32 bits.
	uint8_t *framePointer = argBase + function.mArgSize;
	size_t padding = 0;
	if constexpr (ALIGN_FRAME)
	{
		// The aligned frame may start a few bytes above the packed arguments, so the source and the
		// destination of each move can overlap. Every argument moves up, never down.
		uint8_t *alignedFramePointer = AlignPointerUp(framePointer, function.mFramePointerAlignment);
		padding = size_t(alignedFramePointer - framePointer);
		framePointer = alignedFramePointer;
		if (function.mArgSize == function.mPackedArgSize)
		{
			// No padding between the parameters, so the frame keeps the packed layout and all the
			// arguments move up by the same amount, as one block.
			CopyBlock(framePointer - function.mArgSize, argBase, function.mPackedArgSize);
		}
		else
		{
			// Over-aligned parameters are padded in the frame, so each argument moves by its own
			// amount. Parameter 0 is the highest, so moving them in order never overwrites an argument
			// that has yet to be moved.
			const uint32_t numParams = function.mParamListSignature.mParamCount;
			const ParamSignature *signatures = function.mParamListSignature.mParamSignatures;
			uint8_t *source = argBase + function.mPackedArgSize;
			for (uint32_t i = 0; i < numParams; ++i)
			{
				const ParamSignature &signature = signatures[i];
				const size_t size = signature.mSize;
				source -= AlignUp(size, size_t(BOND_SLOT_SIZE));
				CopyBlock(framePointer + signature.mFramePointerOffset, source, size);
			}
		}
	}
	else
	{
		// The operand stack, and so argBase, is slot aligned. The CboValidator checks that argument
		// sizes are multiples of the slot size, so the frame pointer is slot aligned too, which is
		// all that functions invoked with OPCODE_INVOKE require. So padding stays 0, a constant.
		BOND_ASSERT(function.mFramePointerAlignment <= uint32_t(BOND_SLOT_SIZE));
		BOND_ASSERT(framePointer == AlignPointerUp(framePointer, function.mFramePointerAlignment));
	}

	// The frame pointer is at least slot aligned, and the CboValidator checks that the size of the
	// locals is a multiple of the slot size, so the stack pointer is slot aligned too.
	uint8_t *stackPointer = framePointer + function.mLocalSize;
	BOND_ASSERT(stackPointer == AlignPointerUp(stackPointer, BOND_SLOT_SIZE));

	// The frame is pushed before the check, so that the call stack dump of a stack overflow ends
	// with the callee.
	StackFrames::Element stackFrameElement(mStackFrames, *this, function, framePointer, stackPointer, returnPointer);
	ValidateFrame(argBase, padding, function);

	// Every call also recurses in C++, which can exhaust the native stack before the VM stack when
	// frames are small. The StackFrame is a local variable, so its address tells how far it got.
	if (GetNativeStackAddress(&stackFrameElement) < GetNativeStackGuard())
	{
		RaiseNativeStackOverflow();
	}

	if (function.IsNative())
	{
		function.mNativeFunction(stackFrameElement.GetValue());
	}
	else
	{
		ExecuteScriptFunction(stackFrameElement.GetValue(), function, framePointer);
	}

	return finalStackPointer;
}


uint8_t *VM::InvokeAlignedFunction(const Function &function, uint8_t *stackTop)
{
	return InvokeFunction<true>(function, stackTop);
}


// Raises a stack overflow unless the frame of a call to function fits on the stack: its arguments,
// which start at argBase, then padding bytes before its frame pointer, its locals and its operand
// stack. Function::mFrameExtent covers all but the padding.
//
// The frame can end past the stack, but argBase can't: it is in the caller's operand stack, which
// was checked when the caller's frame was set up, or at the top of the previous frame for a call
// from native code. So the space left from argBase is never negative. Sizes are compared, rather
// than pointers, so that no pointer past the end of the stack is computed. Without padding, the
// check is a single comparison.
void VM::ValidateFrame(const uint8_t *argBase, size_t padding, const Function &function) const
{
	BOND_ASSERT(argBase <= mStackEnd);
	const size_t available = size_t(mStackEnd - argBase);
	if ((padding > available) || ((available - padding) < function.mFrameExtent))
	{
		RaiseError(Exception::STACK_OVERFLOW, "Stack overflow");
	}
}


// Raises the error of a failed native stack check, which is also how calls detect interrupts.
void VM::RaiseNativeStackOverflow() const
{
#if BOND_INTERRUPTS_ENABLED
	if (IsInterruptRequested())
	{
		RaiseError(Exception::INTERRUPTED, "Interrupted");
	}
#endif
	RaiseError(Exception::STACK_OVERFLOW, "Native stack overflow");
}


StackFrame &VM::GetCallerStackFrame()
{
	auto it = mStackFrames.begin();
	auto end = mStackFrames.end();
	if ((it == end) || (++it == end))
	{
		RaiseError(Exception::API_MISUSE, "%s", "VM::GetCallerStackFrame(): No caller stack frame exists.");
	}
	return *it;
}


const StackFrame &VM::GetCallerStackFrame() const
{
	auto it = mStackFrames.cbegin();
	auto end = mStackFrames.cend();
	if ((it == end) || (++it == end))
	{
		RaiseError(Exception::API_MISUSE, "%s", "VM::GetCallerStackFrame(): No caller stack frame exists.");
	}
	return *it;
}


namespace
{

// The longest line, including its newline, that the size limited DumpCallStack writes for a frame.
// It keeps a function with many parameters from using up all of the space.
const size_t MAX_FRAME_LINE_LENGTH = 511;

// The length of "... N frames omitted ...\n" for the largest 64-bit N.
const size_t MAX_OMITTED_LINE_LENGTH = 44;


// Writes the null-terminated description of frame to line and returns its length. If the
// description is truncated, it still ends with a newline.
size_t FormatFrameLine(const VM &vm, const StackFrame &frame, char (&line)[MAX_FRAME_LINE_LENGTH + 1])
{
	MemoryOutputStream stream(line, Stream::pos_t(sizeof(line)));
	vm.DumpStackFrame(stream, frame);
	const size_t length = strlen(line);
	if (length == MAX_FRAME_LINE_LENGTH)
	{
		line[MAX_FRAME_LINE_LENGTH - 1] = '\n';
	}
	return length;
}

}


void VM::DumpCallStack(OutputStream &stream) const
{
	for (const StackFrame &frame: mStackFrames)
	{
		DumpStackFrame(stream, frame);
	}
}


void VM::DumpCallStack(OutputStream &stream, size_t maxLength) const
{
	// The frames can only be visited from the top down, so measure them all first.
	char line[MAX_FRAME_LINE_LENGTH + 1];
	size_t remainingLength = 0;
	for (const StackFrame &frame: mStackFrames)
	{
		if (frame.mFunction != nullptr)
		{
			remainingLength += FormatFrameLine(*this, frame, line);
		}
	}

	const bool elide = remainingLength > maxLength;
	if (elide && (maxLength < MAX_OMITTED_LINE_LENGTH))
	{
		return;
	}

	// When eliding, the frames at the top get up to half of the space, and the ones at the bottom
	// get whatever the top ones leave.
	size_t available = elide ? (maxLength - MAX_OMITTED_LINE_LENGTH) : maxLength;
	size_t topAvailable = elide ? (available / 2) : available;
	size_t numOmitted = 0;
	bool isTop = true;
	bool isBottom = false;
	for (const StackFrame &frame: mStackFrames)
	{
		if (frame.mFunction == nullptr)
		{
			continue;
		}

		const size_t length = FormatFrameLine(*this, frame, line);
		if (isTop && (length <= topAvailable))
		{
			stream.Print("%s", line);
			topAvailable -= length;
			available -= length;
		}
		else
		{
			isTop = false;
			if (!isBottom && (remainingLength <= available))
			{
				isBottom = true;
				stream.Print("... %" BOND_PRIu64 " frames omitted ...\n", uint64_t(numOmitted));
			}
			if (isBottom)
			{
				stream.Print("%s", line);
			}
			else
			{
				++numOmitted;
			}
		}
		remainingLength -= length;
	}

	// Not even the bottom frame fits.
	if (!isTop && !isBottom)
	{
		stream.Print("... %" BOND_PRIu64 " frames omitted ...\n", uint64_t(numOmitted));
	}
}


void VM::DumpStackFrame(OutputStream &stream, const StackFrame &frame) const
{
	const Function *function = frame.mFunction;
	if (function != nullptr)
	{
		const SignatureType returnType = static_cast<SignatureType>(function->mReturnSignature.mType);
		const uint32_t returnSize = function->mReturnSignature.mSize;
		stream.Print(GetBondTypeMnemonic(returnType), returnSize);
		stream.Print(" ");

		function->mName.PrintTo(stream);

		stream.Print("(");
		const ParamSignature *paramSignatures = function->mParamListSignature.mParamSignatures;
		const uint32_t numParams = function->mParamListSignature.mParamCount;
		const uint8_t *framePointer = frame.mFramePointer;
		for (uint32_t i = 0; i < numParams; ++i)
		{
			const ParamSignature &signature = paramSignatures[i];
			const uint8_t *argPointer = framePointer + signature.mFramePointerOffset;

			if (i > 0)
			{
				stream.Print(", ");
			}

			switch (signature.mType)
			{
				case SIG_BOOL:
					stream.Print("%s", (*argPointer != 0) ? "true" : "false");
					break;
				case SIG_CHAR:
					stream.Print("%" BOND_PRId32, *reinterpret_cast<const int8_t *>(argPointer));
					break;
				case SIG_UCHAR:
					stream.Print("%" BOND_PRIu32, *reinterpret_cast<const uint8_t *>(argPointer));
					break;
				case SIG_SHORT:
					stream.Print("%" BOND_PRId32, *reinterpret_cast<const int16_t *>(argPointer));
					break;
				case SIG_USHORT:
					stream.Print("%" BOND_PRIu32, *reinterpret_cast<const uint16_t *>(argPointer));
					break;
				case SIG_INT:
					stream.Print("%" BOND_PRId32, *reinterpret_cast<const int32_t *>(argPointer));
					break;
				case SIG_UINT:
					stream.Print("%" BOND_PRIu32, *reinterpret_cast<const uint32_t *>(argPointer));
					break;
				case SIG_LONG:
					stream.Print("%" BOND_PRId64, *reinterpret_cast<const int64_t *>(argPointer));
					break;
				case SIG_ULONG:
					stream.Print("%" BOND_PRIu64, *reinterpret_cast<const uint64_t *>(argPointer));
					break;
				case SIG_FLOAT:
					stream.Print("%f", *reinterpret_cast<const float *>(argPointer));
					break;
				case SIG_DOUBLE:
					stream.Print("%f", *reinterpret_cast<const double *>(argPointer));
					break;
				case SIG_POINTER:
					stream.Print("%p", *reinterpret_cast<void *const *>(argPointer));
					break;
				case SIG_AGGREGATE:
				case SIG_VOID:
					stream.Print(GetBondTypeMnemonic(SignatureType(signature.mType)), signature.mSize);
					break;
			}
		}
		stream.Print(")");

		// Only a Bond function below the top is suspended in a call. The call site of the top frame
		// is stale or unset, and a native function has none.
		const bool isTop = !mStackFrames.IsEmpty() && (&mStackFrames.GetTop() == &frame);
		if (!function->IsNative() && !isTop)
		{
			stream.Print(" @ pc %" BOND_PRIu32, uint32_t(frame.mPc));
			const SourceLocation location = function->FindSourceLocation(frame.mPc);
			if (location.IsValid())
			{
				stream.Print(", %s(%" BOND_PRIu32 ")", location.mFileName, location.mLine);
			}
		}

		stream.Print("\n");
	}
}


void VM::RaiseError(Exception::Code code, const char *format, ...) const
{
	char buffer[Exception::MESSAGE_BUFFER_LENGTH];
	MemoryOutputStream stream(buffer, Stream::pos_t(Exception::MESSAGE_BUFFER_LENGTH));

	va_list argList;
	va_start(argList, format);
	stream.VPrint(format, argList);
	va_end(argList);

	stream.Print("\n");

	// Leave room for the null terminator. There is no space left if the message fills the buffer.
	const size_t length = size_t(stream.GetPosition());
	const size_t maxLength = Exception::MESSAGE_BUFFER_LENGTH - 1;
	DumpCallStack(stream, (length < maxLength) ? (maxLength - length) : 0);

	BOND_ERROR_MESSAGE(code, buffer);
}

}


namespace
{

// Shared by the debugger helpers below. Big enough for deep call stacks, yet small enough not to
// burden embedded applications.
const size_t DEBUG_DUMP_BUFFER_LENGTH = 8192;
char gDebugDumpBuffer[DEBUG_DUMP_BUFFER_LENGTH];


const char *TerminateDebugDump(const Bond::MemoryOutputStream &stream)
{
	// Raw writes do not null-terminate, so terminate explicitly, truncating if the buffer is full.
	const size_t end = size_t(stream.GetEndPosition());
	gDebugDumpBuffer[(end < DEBUG_DUMP_BUFFER_LENGTH) ? end : (DEBUG_DUMP_BUFFER_LENGTH - 1)] = '\0';
	return gDebugDumpBuffer;
}

}


// The debugger helpers live in this translation unit so that they are linked into every program
// that uses the VM, where a debugger can find them.
extern "C" const char *BondDebugDumpCallStack(const Bond::VM *vm)
{
	Bond::MemoryOutputStream stream(gDebugDumpBuffer, Bond::Stream::pos_t(DEBUG_DUMP_BUFFER_LENGTH));
	if (vm != nullptr)
	{
		vm->DumpCallStack(stream, DEBUG_DUMP_BUFFER_LENGTH - 1);
	}
	return TerminateDebugDump(stream);
}


extern "C" const char *BondDebugDumpStackFrame(const Bond::StackFrame *frame)
{
	Bond::MemoryOutputStream stream(gDebugDumpBuffer, Bond::Stream::pos_t(DEBUG_DUMP_BUFFER_LENGTH));
	if (frame != nullptr)
	{
		frame->GetVM().DumpStackFrame(stream, *frame);
	}
	return TerminateDebugDump(stream);
}
