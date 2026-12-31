#ifndef BOND_VM_VM_H
#define BOND_VM_VM_H

#include "bond/conf.h"
#include "bond/io/inputstreamadaptor.h"
#include "bond/io/outputstreamadaptor.h"
#include "bond/stl/autostack.h"
#include "bond/systems/allocator.h"
#include "bond/systems/error.h"
#include "bond/systems/exception.h"
#include "bond/vm/codesegment.h"
#include "bond/vm/collector.h"
#if BOND_INTERRUPTS_ENABLED
#include "bond/stl/atomic.h"
#endif

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

class StackFrame;
class StreamFactory;
class Invocation;
class VM;

template <typename Signature>
class FunctionRef;

namespace Private
{
struct NativeFrameAccess;
}

/// \addtogroup vm
/// @{

/// \brief The activation record of a function invoked by a VM.
///
/// A StackFrame gives access to the arguments and return value of a function call. Native
/// functions receive the StackFrame of their own invocation, through which they read their
/// arguments with GetArg() and set their return value with SetReturnValue(). StackFrames are
/// created and destroyed by the VM and by Invocation; they are not constructed directly
/// by applications.
///
/// \sa Invocation, NativeFunction, VM
class BOND_API StackFrame
{
public:
	/// \brief Constructs a StackFrame object that is not associated with any function.
	/// \param vm The VM that owns the stack frame.
	explicit StackFrame(VM &vm):
		mVm(vm),
		mFunction(nullptr),
		mFramePointer(nullptr),
		mStackPointer(nullptr),
		mReturnPointer(nullptr),
		mOperandStackPointer(nullptr),
		mPc(0)
	{}

	/// \brief Constructs a StackFrame object for an invocation of the given function.
	/// \param vm The VM that owns the stack frame.
	/// \param function The function being invoked.
	/// \param framePointer Pointer to the base of the function's frame on the VM stack, relative to
	///        which its arguments and local variables are addressed.
	/// \param stackPointer Pointer to the top of the function's frame on the VM stack.
	/// \param returnPointer Pointer to where the function's return value is written, or null if the
	///        function returns void.
	StackFrame(
			VM &vm,
			const Function &function,
			uint8_t *framePointer,
			uint8_t *stackPointer,
			uint8_t *returnPointer):
		mVm(vm),
		mFunction(&function),
		mFramePointer(framePointer),
		mStackPointer(stackPointer),
		mReturnPointer(returnPointer)
		// mOperandStackPointer and mPc are left unset: every call constructs a StackFrame, and they
		// are only read once an invoke instruction has set them (see their declaration).
	{}

	StackFrame(const StackFrame &other) = delete;
	StackFrame &operator=(const StackFrame &other) = delete;

	/// \brief Returns a reference to an argument of the invoked function.
	///
	/// When BOND_RUNTIME_CHECKS_ENABLED is non-zero, a Bond::Exception is thrown if the index is
	/// out of range or if ArgType does not match the type of the parameter. Integer types match any
	/// Bond integer type of the same size, regardless of signedness.
	/// \tparam ArgType The native type of the argument.
	/// \param index The zero-based index of the argument.
	template <typename ArgType>
	const ArgType &GetArg(size_t index) const;

	/// \brief Sets the return value of the invoked function.
	///
	/// Integers smaller than 32 bits are widened to 32 bits according to the Bond return type, and
	/// enums are stored as their underlying type. When BOND_RUNTIME_CHECKS_ENABLED is non-zero, a
	/// Bond::Exception is thrown if ReturnType does not match the return type of the function.
	/// \tparam ReturnType The native type of the return value.
	/// \param returnValue The value to be returned.
	template <typename ReturnType>
	void SetReturnValue(const ReturnType &returnValue);

	/// \brief Returns the VM that owns the stack frame.
	VM &GetVM() { return mVm; }

	/// \brief Returns the VM that owns the stack frame.
	const VM &GetVM() const { return mVm; }

	/// \brief Returns the Collector whose Collectable objects are destroyed when the stack frame
	/// is popped off of the VM's call stack.
	///
	/// A native function that allocates memory or objects on behalf of the calling Bond function
	/// typically registers them with the Collector of the caller's stack frame, obtained with
	/// VM::GetCallerStackFrame(), so that they live until the caller returns.
	Collector &GetCollector() { return mCollector; }

	/// \brief Returns the Collector whose Collectable objects are destroyed when the stack frame
	/// is popped off of the VM's call stack.
	const Collector &GetCollector() const { return mCollector; }

	/// \brief Returns the user data of the NativeFunctionBinding bound to the function of the
	/// stack frame, which lets one C++ function implement several native functions.
	///
	/// The user data belongs to the CodeSegment, so it is the same in every VM that executes it.
	/// \returns The NativeFunctionBinding::mUserData of the binding, or null if the function is not
	///          native or the stack frame is not associated with a function.
	/// \sa VM::GetUserData
	void *GetNativeUserData() const
	{
		return ((mFunction != nullptr) && mFunction->IsNative()) ? mFunction->mNativeUserData : nullptr;
	}

	/// \brief Returns the source line of the call that invoked the function of the stack frame, which
	/// lets a native function report where a script called it.
	///
	/// The line is that of the opening parenthesis of the call.
	/// \returns The source location. It is not valid if the function was called by the application or
	///          by a native function, or if the calling function's CBO was compiled without debug
	///          information (see CodeGenerator::SetEmitDebugInfo).
	/// \sa Function::FindSourceLocation, VM::DumpCallStack
	SourceLocation GetCallerLocation() const;

private:
	friend class VM;
	friend class Invocation;
	friend struct Private::NativeFrameAccess;

	template <typename ArgType>
	ArgType &GetArgRef(size_t index) const;

	// Equivalents of GetArgRef and SetReturnValue without any validation, for callers that have already
	// checked the signature of the function.
	template <typename ArgType>
	ArgType &GetArgStorage(size_t index) const;

	template <typename ReturnType>
	void StoreReturnValue(const ReturnType &returnValue);

	template <typename ReturnType>
	void ValidateReturnAssignmentType() const;

	Collector mCollector;
	VM &mVm;
	const Function *mFunction;
	uint8_t *mFramePointer;
	uint8_t *mStackPointer;
	uint8_t *mReturnPointer;

	// Execution state of a Bond function that is suspended while it calls another function. They
	// are not used by the VM itself, but let debuggers, natvis visualizers and DumpStackFrame()
	// locate the call site in every frame but the top one. The invoke instructions set them to the
	// top of the operand stack, whose base is mStackPointer, and to the bytecode offset of the
	// invoke instruction. A frame is suspended in a call, and so they describe its call site, when
	// its function is not native and the frame is not the top of the call stack: a Bond function
	// only gets a frame above its own through an invoke instruction. Otherwise they are stale, or
	// unset: neither the constructor that takes a function nor the end of a call sets them.
	uint8_t *mOperandStackPointer;
	size_t mPc;
};

/// \brief The call stack of a VM.
typedef AutoStack<StackFrame> StackFrames;


/// \brief Sets up and invokes a call to a Bond function from native code.
///
/// Constructing an Invocation pushes a new StackFrame onto the VM's call stack, and destroying it
/// pops the frame off. Arguments are pushed in order with PushArg() or PushArgs(), after which the
/// function is invoked with Call(). Since the frame is popped by the destructor, Invocations must
/// be destroyed in the reverse order of their construction, which is naturally the case when they
/// are local variables.
///
/// The constructors that look up a function by name throw a Bond::Exception if no such function
/// exists in the VM's CodeSegment, and all constructors throw a Bond::Exception if the frame does
/// not fit on the VM stack. When BOND_RUNTIME_CHECKS_ENABLED is non-zero, the constructors also
/// validate the return type, PushArg() validates the argument types and count, and Call()
/// validates that all arguments have been pushed. Violations throw a Bond::Exception.
///
/// VM::CallFunction and VM::CallVoidFunction are convenient alternatives for calls whose
/// arguments are all known up front. A FunctionRef is the best choice for a function whose signature
/// is known at compile time, in particular if it is called repeatedly: it looks up the function and
/// checks its signature only once.
///
/// \sa FunctionRef, StackFrame, VM
class BOND_API Invocation: private StackFrames::Element
{
public:
	/// \brief Constructs an Invocation object for a call to a function that returns void.
	/// \param vm The VM on which the function is invoked.
	/// \param functionName The fully qualified name of the function.
	Invocation(VM &vm, const QualifiedName &functionName);

	/// \brief Constructs an Invocation object for a call to a function that returns void.
	/// \param vm The VM on which the function is invoked.
	/// \param functionName The fully qualified name of the function with its elements separated by
	///        the '.' character, e.g. "Namespace.Function".
	Invocation(VM &vm, const char *functionName);

	/// \brief Constructs an Invocation object for a call to a function that returns void.
	/// \param vm The VM on which the function is invoked.
	/// \param function The function to be invoked. It must belong to the VM's CodeSegment.
	Invocation(VM &vm, const Function &function);

	/// \brief Constructs an Invocation object for a call to a function that returns a value.
	/// \tparam ReturnType The native type of the return value. Integers smaller than 32 bits are
	///         returned widened to 32 bits, so they must be received in an int32_t or uint32_t.
	/// \param vm The VM on which the function is invoked.
	/// \param functionName The fully qualified name of the function.
	/// \param returnPointer Pointer to where the return value is written. It must remain valid
	///        until Call() returns.
	template <typename ReturnType>
	Invocation(VM &vm, const QualifiedName &functionName, ReturnType *returnPointer);

	/// \brief Constructs an Invocation object for a call to a function that returns a value.
	/// \tparam ReturnType The native type of the return value. Integers smaller than 32 bits are
	///         returned widened to 32 bits, so they must be received in an int32_t or uint32_t.
	/// \param vm The VM on which the function is invoked.
	/// \param functionName The fully qualified name of the function with its elements separated by
	///        the '.' character, e.g. "Namespace.Function".
	/// \param returnPointer Pointer to where the return value is written. It must remain valid
	///        until Call() returns.
	template <typename ReturnType>
	Invocation(VM &vm, const char *functionName, ReturnType *returnPointer);

	/// \brief Constructs an Invocation object for a call to a function that returns a value.
	/// \tparam ReturnType The native type of the return value. Integers smaller than 32 bits are
	///         returned widened to 32 bits, so they must be received in an int32_t or uint32_t.
	/// \param vm The VM on which the function is invoked.
	/// \param function The function to be invoked. It must belong to the VM's CodeSegment.
	/// \param returnPointer Pointer to where the return value is written. It must remain valid
	///        until Call() returns.
	template <typename ReturnType>
	Invocation(VM &vm, const Function &function, ReturnType *returnPointer);

	/// \brief Pushes the next argument of the function call.
	///
	/// Enums are passed as their underlying type and nullptr is passed as a null void pointer.
	/// \tparam ArgType The native type of the argument.
	/// \param arg The value of the argument.
	template <typename ArgType>
	void PushArg(const ArgType &arg);

	/// \brief Pushes the next arguments of the function call, in order, as if by calling PushArg()
	/// for each of them.
	/// \param args The values of the arguments.
	template <typename... Args>
	void PushArgs(Args... args);

	/// \brief Invokes the function. Must be called after all of its arguments have been pushed.
	void Call();

	Invocation &operator=(const Invocation &other) = delete;

private:
	template <typename Signature>
	friend class FunctionRef;

	// Selects the constructor that doesn't validate the return type.
	struct SignatureChecked {};

	inline Invocation(VM &vm, const Function &function, void *returnPointer, SignatureChecked);

	// Equivalent to PushArg without any validation.
	template <typename ArgType>
	void StoreArg(const ArgType &arg);

	void Initialize(VM &vm, const QualifiedName &functionName, void *returnPointer);
	void Initialize(VM &vm, const char *functionName, void *returnPointer);
	void Initialize(VM &vm, const Function &function, void *returnPointer);

	uint32_t mNextArg;
};


/// \brief A virtual machine that executes the Bond bytecode in a CodeSegment.
///
/// A VM owns a stack of a fixed size on which the frames of invoked functions are allocated. It
/// executes Bond functions by interpreting their bytecode and invokes native functions through
/// their bound NativeFunction. Functions are invoked from native code with CallFunction(),
/// CallVoidFunction() or an Invocation. Errors detected while executing code, such as a
/// stack overflow, are reported by throwing a Bond::Exception whose code identifies the kind of
/// error and whose message includes a dump of the call stack. See Exception for the exceptions
/// that Bond throws and for the state of the VM after one propagates out of a call.
///
/// Native functions find the host objects that a VM runs on behalf of through GetUserData(), and
/// the objects that a particular binding stands for through StackFrame::GetNativeUserData().
///
/// Calls between Bond functions also use the native stack of the calling thread, so deep recursion
/// is bounded by both the size of the VM stack and SetNativeStackLimit().
///
/// When BOND_INTERRUPTS_ENABLED is non-zero, RequestInterrupt() stops the code that a VM is
/// executing, such as an infinite loop.
///
/// The VM does not call the static initializers of the CodeSegment; an application typically
/// calls CodeSegment::CallStaticInitializers() before invoking its entry point.
///
/// A VM is not synchronized, so only one thread at a time may use it, although it need not always be
/// the same one. The only exceptions are RequestInterrupt() and IsInterruptRequested(). Several VMs can
/// run on different threads, even if they share a CodeSegment, as long as anything else that they
/// share, such as an Allocator, a stream or a StreamFactory, is thread-safe.
///
/// \sa CboLoader, CodeSegment, Invocation, StackFrame
class BOND_API VM
{
public:
	/// \brief The initial value of GetNativeStackLimit(), in bytes.
	static const size_t DEFAULT_NATIVE_STACK_LIMIT = 512 * 1024;

	/// \brief Constructs a VM object.
	/// \param allocator The memory allocator from which the VM stack is allocated. It is also
	///        available to native functions via GetAllocator().
	/// \param codeSegment The CodeSegment containing the functions and data executed by the VM. It
	///        is not copied, so it must remain valid for the lifetime of the VM.
	/// \param stackSize The size of the VM stack in bytes.
	/// \param stdIn The stream wrapped by the adaptor returned by GetStdIn(), or null.
	/// \param stdOut The stream wrapped by the adaptor returned by GetStdOut(), or null.
	/// \param stdErr The stream wrapped by the adaptor returned by GetStdErr(), or null.
	/// \param streamFactory The factory used by the Bond Standard Library to open files, or null.
	///        None of the streams nor the factory are owned by the VM, so they must remain valid
	///        for as long as the VM uses them.
	/// \param userData The initial value returned by GetUserData(). It is neither owned nor
	///        dereferenced by the VM.
	VM(
			Allocator &allocator,
			const CodeSegment &codeSegment,
			size_t stackSize,
			InputStream *stdIn = nullptr,
			OutputStream *stdOut = nullptr,
			OutputStream *stdErr = nullptr,
			StreamFactory *streamFactory = nullptr,
			void *userData = nullptr);

	/// \brief Destroys the VM and frees its stack.
	~VM();

	/// \brief Returns the memory allocator used by the VM.
	Allocator &GetAllocator() const { return mAllocator; }

	/// \brief Returns the CodeSegment executed by the VM.
	const CodeSegment &GetCodeSegment() const { return mCodeSegment; }

	/// \brief Returns a pointer to the StackFrame at the top of the call stack, which is that of
	/// the function currently being executed.
	StackFrame *GetCurrentStackFrame() { return &mStackFrames.GetTop(); }

	/// \brief Returns the StackFrame at the top of the call stack, which is that of the function
	/// currently being executed.
	const StackFrame &GetCurrentStackFrame() const { return mStackFrames.GetTop(); }

	/// \brief Returns the StackFrame immediately below the top of the call stack, which is that of
	/// the caller of the function currently being executed.
	///
	/// Throws a Bond::Exception if there is no such frame.
	StackFrame &GetCallerStackFrame();

	/// \brief Returns the StackFrame immediately below the top of the call stack, which is that of
	/// the caller of the function currently being executed.
	///
	/// Throws a Bond::Exception if there is no such frame.
	const StackFrame &GetCallerStackFrame() const;

	/// \brief Returns the adaptor wrapping the standard input stream given to the constructor.
	InputStreamAdaptor &GetStdIn() { return mStdIn; }

	/// \brief Returns the adaptor wrapping the standard output stream given to the constructor.
	OutputStreamAdaptor &GetStdOut() { return mStdOut; }

	/// \brief Returns the adaptor wrapping the standard error stream given to the constructor.
	OutputStreamAdaptor &GetStdErr() { return mStdErr; }

	/// \brief Returns the StreamFactory given to the constructor, or null if there is none.
	StreamFactory *GetStreamFactory() { return mStreamFactory; }

	/// \brief Returns the application-defined pointer given to the constructor or to
	/// SetUserData(), or null if there is none.
	///
	/// Native functions reach it through `frame.GetVM().GetUserData()`, which lets them find the
	/// host objects that the VM runs on behalf of, without resorting to globals.
	void *GetUserData() const { return mUserData; }

	/// \brief Sets the application-defined pointer returned by GetUserData(). It is neither owned
	/// nor dereferenced by the VM.
	/// \param userData The new value.
	void SetUserData(void *userData) { mUserData = userData; }

	/// \brief Returns the number of bytes of the native stack that a call into the VM may use.
	size_t GetNativeStackLimit() const { return mNativeStackLimit; }

	/// \brief Sets the number of bytes of the native stack that a call into the VM may use before a
	/// stack overflow is raised.
	///
	/// The amount is measured from the outermost call made by the application, and includes what is
	/// used by native functions and by the Bond functions that they call. It must be less than what
	/// remains of the calling thread's stack, with room to spare for native functions, which are not
	/// interrupted, and for raising the error. Each call to a Bond function uses a few hundred bytes
	/// in an optimized build and several kilobytes in a debug build.
	///
	/// A new limit takes effect at the next outermost call.
	/// \param nativeStackLimit The new limit in bytes. Defaults to DEFAULT_NATIVE_STACK_LIMIT.
	void SetNativeStackLimit(size_t nativeStackLimit) { mNativeStackLimit = nativeStackLimit; }

#if BOND_INTERRUPTS_ENABLED
	/// \brief Requests that the code executed by the VM be interrupted, e.g. by a watchdog thread
	/// when a script runs for too long.
	///
	/// RequestInterrupt() and IsInterruptRequested() are the only functions that may be called while
	/// another thread is using the VM. They may also be called from a native function.
	/// The VM must outlive the call, so stop a watchdog thread before destroying the VM.
	///
	/// The running code notices the request at its next function call or loop iteration, and a
	/// Bond::Exception with the code Exception::INTERRUPTED then propagates out of the call into the
	/// VM. As with any other exception, the call stack is unwound. Native functions are not
	/// interrupted while they run or block, but they can poll IsInterruptRequested(). A loop made only
	/// of brz, brnz, nbrz, nbrnz or switch instructions, which the compiler never emits, is not
	/// interrupted either.
	///
	/// The request stays pending until ClearInterrupt() is called, and every call into the VM fails in
	/// the meantime. So a request made just before a call is not lost, nor can a native function that
	/// catches the exception defeat it. Destructors that run while the stack is unwound, such as those
	/// of Collectable objects, must not call into the VM while a request is pending.
	void RequestInterrupt() { mNativeStackGuard.store(INTERRUPT_GUARD, memory_order_release); }

	/// \brief Withdraws a request made with RequestInterrupt(), so that the VM can be used again.
	///
	/// It must be called from the thread that is using the VM. A watchdog thread may make its request
	/// just after the call that it watches has returned, so stop the watchdog before clearing it.
	void ClearInterrupt() { mNativeStackGuard.store(mNativeStackEnd, memory_order_relaxed); }

	/// \brief Returns whether a request made with RequestInterrupt() is pending. Native functions that
	/// run for a long time can poll it and return early.
	bool IsInterruptRequested() const { return mNativeStackGuard.load(memory_order_acquire) == INTERRUPT_GUARD; }
#endif

	/// \brief Writes a description of every StackFrame on the call stack, from the top down, to
	/// the given stream.
	/// \param stream The stream to which the call stack is written.
	void DumpCallStack(OutputStream &stream) const;

	/// \brief Writes a description of the StackFrames on the call stack, from the top down, to the
	/// given stream, limited to a maximum length.
	///
	/// If the description of every StackFrame does not fit, the ones in the middle are replaced
	/// with the line "... N frames omitted ...", so that both the function being executed and the
	/// one through which the application entered the VM are shown. Overly long lines are truncated.
	/// \param stream The stream to which the call stack is written.
	/// \param maxLength The maximum number of bytes to write. Nothing is written if it is too small
	///        for the line that replaces the omitted frames.
	void DumpCallStack(OutputStream &stream, size_t maxLength) const;

	/// \brief Writes a description of the given StackFrame, consisting of the signature of its
	/// function and the values of its arguments, to the given stream. If the frame is that of a
	/// Bond function suspended in a call to another function, the description is followed by
	/// "@ pc N", where N is the bytecode offset of the call instruction as listed by bondd.
	/// \param stream The stream to which the stack frame is written.
	/// \param frame The StackFrame to be written. Nothing is written if it is not associated with a
	///        function.
	void DumpStackFrame(OutputStream &stream, const StackFrame &frame) const;

	/// \brief Throws a Bond::Exception whose message is the formatted error message followed by a
	/// dump of the call stack. The frames in the middle of a deep call stack are omitted so that the
	/// dump fits in the message.
	/// \param code The kind of error. Native functions that reject invalid arguments should use
	///        Exception::SCRIPT_ERROR.
	/// \param format A printf-style format string for the error message.
	[[noreturn]] void RaiseError(Exception::Code code, const char *format, ...) const;

	/// \brief Invokes a function that returns a value with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param functionName The fully qualified name of the function.
	/// \param returnAddress Pointer to where the return value is written.
	/// \param args The arguments passed to the function.
	template <typename ReturnType, typename... Args>
	void CallFunction(const QualifiedName &functionName, ReturnType *returnAddress, Args... args);

	/// \brief Invokes a function that returns a value with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param functionName The fully qualified name of the function with its elements separated by
	///        the '.' character, e.g. "Namespace.Function".
	/// \param returnAddress Pointer to where the return value is written.
	/// \param args The arguments passed to the function.
	template <typename ReturnType, typename... Args>
	void CallFunction(const char *functionName, ReturnType *returnAddress, Args... args);

	/// \brief Invokes a function that returns a value with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param function The function to be invoked. It must belong to the VM's CodeSegment.
	/// \param returnAddress Pointer to where the return value is written.
	/// \param args The arguments passed to the function.
	template <typename ReturnType, typename... Args>
	void CallFunction(const Function &function, ReturnType *returnAddress, Args... args);

	/// \brief Invokes a function that returns void with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param functionName The fully qualified name of the function.
	/// \param args The arguments passed to the function.
	template <typename... Args>
	void CallVoidFunction(const QualifiedName &functionName, Args... args);

	/// \brief Invokes a function that returns void with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param functionName The fully qualified name of the function with its elements separated by
	///        the '.' character, e.g. "Namespace.Function".
	/// \param args The arguments passed to the function.
	template <typename... Args>
	void CallVoidFunction(const char *functionName, Args... args);

	/// \brief Invokes a function that returns void with the given arguments.
	///
	/// Equivalent to constructing an Invocation, pushing the arguments with
	/// Invocation::PushArgs() and calling Invocation::Call().
	/// \param function The function to be invoked. It must belong to the VM's CodeSegment.
	/// \param args The arguments passed to the function.
	template <typename... Args>
	void CallVoidFunction(const Function &function, Args... args);

	VM &operator=(const VM &other) = delete;

private:
	friend class Invocation;
	friend class StackFrame;

	/// \brief The program counter and stack pointer after an ext instruction. They are passed and
	/// returned by value, so that the dispatch loop never takes their addresses.
	struct ExtResult
	{
		size_t mPc;
		uint8_t *mSp;
	};

	// The function and frame pointer are those of frame, passed in registers so that the callee
	// doesn't reload them from the StackFrame that its caller has just stored.
	void ExecuteScriptFunction(StackFrame &frame, const Function &scriptFunction, uint8_t *framePointer);
	static ExtResult ExecuteExtInstruction(const ExtEntry &entry, size_t pc, uint8_t *sp, uint8_t *fp, uint8_t *returnPointer);
	template <bool ALIGN_FRAME>
	BOND_FORCEINLINE uint8_t *InvokeFunction(const Function &function, uint8_t *stackTop);
	BOND_NOINLINE uint8_t *InvokeAlignedFunction(const Function &function, uint8_t *stackTop);
	void ValidateFrame(const uint8_t *argBase, size_t padding, const Function &function) const;
	void SetNativeStackEnd(uintptr_t nativeStackEnd);
	uintptr_t GetNativeStackGuard() const;
	[[noreturn]] BOND_NOINLINE void RaiseNativeStackOverflow() const;

	StackFrames mStackFrames;
	StackFrames::Element mDummyFrame;
	Allocator &mAllocator;
	const CodeSegment &mCodeSegment;
	InputStreamAdaptor mStdIn;
	OutputStreamAdaptor mStdOut;
	OutputStreamAdaptor mStdErr;
	StreamFactory *mStreamFactory;
	void *mUserData;
	Allocator::Handle<uint8_t> mStack;

	// One past the end of mStack. Every call checks its frame against it, so it is computed once.
	uint8_t *mStackEnd;

	// The lowest address of the native stack that calls may reach. Set by the outermost Invocation,
	// since each may be made from a different thread.
	uintptr_t mNativeStackEnd;
	size_t mNativeStackLimit;

	// mCodeSegment's function table. invoke reads it directly, rather than through mCodeSegment,
	// which takes one load off the chain that every call waits on before it can read the callee.
	const Function *mFunctionTable;

#if BOND_INTERRUPTS_ENABLED
	// Calls check it instead of mNativeStackEnd, which it is equal to unless an interrupt is requested.
	// It is then INTERRUPT_GUARD, which no native stack address reaches, so the stack check of every
	// call also detects interrupts. Unlike mNativeStackEnd, it may be accessed by any thread.
	static constexpr uintptr_t INTERRUPT_GUARD = ~uintptr_t(0);
	Atomic<uintptr_t> mNativeStackGuard;
#endif
};

/// @}

}

/// \addtogroup vm
/// @{

/// \brief Returns a description of the call stack of a VM, as written by
/// Bond::VM::DumpCallStack().
///
/// This function is meant to be called from the expression evaluator of a native debugger while
/// the VM is suspended, e.g. `BondDebugDumpCallStack(&vm),s8` in the Immediate window of Visual
/// Studio or `call BondDebugDumpCallStack(&vm)` in gdb. It has C linkage so that it can be called
/// without qualification. The text is written to a static buffer that is overwritten by every call
/// to this function or to BondDebugDumpStackFrame(), so these functions are not thread safe and are
/// not intended for use by applications. If the call stack does not fit in the buffer, the frames
/// in the middle are omitted.
/// \param vm The VM whose call stack is described.
/// \returns A null-terminated string, which is empty if vm is null.
extern "C" BOND_API const char *BondDebugDumpCallStack(const Bond::VM *vm);

/// \brief Returns a description of a StackFrame, as written by Bond::VM::DumpStackFrame().
///
/// This function is meant to be called from the expression evaluator of a native debugger while
/// the VM is suspended, e.g. `BondDebugDumpStackFrame(&frame),s8` in the Immediate window of
/// Visual Studio. It shares the static buffer of BondDebugDumpCallStack() and has the same
/// limitations.
/// \param frame The StackFrame to be described.
/// \returns A null-terminated string, which is empty if frame is null.
extern "C" BOND_API const char *BondDebugDumpStackFrame(const Bond::StackFrame *frame);

/// @}

#include "bond/private/vm.h"

BOND_EXPORT_WARNINGS_POP()

#endif
