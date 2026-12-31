#ifndef BOND_VM_CODESEGMENT_H
#define BOND_VM_CODESEGMENT_H

#include "bond/conf.h"
#include "bond/api/nativebinding.h"
#include "bond/stl/stringview.h"
#include "bond/types/qualifiedname.h"
#include "bond/types/value.h"

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

class VM;
struct DebugInfo;

/// \addtogroup vm
/// @{

/// \brief The constant tables of a single CBO, which are referenced by index from the bytecode of
/// its functions, and its debug information.
struct ConstantTables
{
	/// \brief The table of 32-bit constants.
	const Value32 *mValue32Table;

	/// \brief The table of 64-bit constants.
	const Value64 *mValue64Table;

	/// \brief The table of string constants.
	const StringView *mStringTable;

	/// \brief The table of qualified names of the symbols referenced by the CBO.
	const QualifiedName *mQualifiedNameTable;

	/// \brief The debug information of the functions of the CBO, or null if it was compiled without
	/// it. Its contents are private to the library and are read by Function::FindSourceLocation.
	const DebugInfo *mDebugInfo;
};


/// \brief A line of a source file from which bytecode was generated.
struct SourceLocation
{
	/// \brief Constructs a SourceLocation object that doesn't refer to any line.
	SourceLocation(): mFileName(nullptr), mLine(0) {}

	/// \brief Constructs a SourceLocation object.
	/// \param fileName The null-terminated name of the source file. It is not copied.
	/// \param line The line number, starting from 1.
	SourceLocation(const char *fileName, uint32_t line): mFileName(fileName), mLine(line) {}

	/// \brief Returns whether the location is known.
	bool IsValid() const { return mFileName != nullptr; }

	/// \brief The null-terminated name of the source file as it was given to the compiler, or null if
	/// the location is unknown. It belongs to the CodeSegment.
	const char *mFileName;

	/// \brief The line number, starting from 1, or 0 if the location is unknown.
	uint32_t mLine;
};


/// \brief Signature metadata for a single function parameter.
struct ParamSignature
{
	/// \brief Constructs a ParamSignature object.
	/// \param framePointerOffset Offset in bytes from the frame pointer to the parameter value.
	/// \param size Size of the parameter in bytes.
	/// \param type The SignatureType of the parameter.
	explicit ParamSignature(int32_t framePointerOffset = 0, uint32_t size = 0, uint32_t type = 0):
		mFramePointerOffset(framePointerOffset),
		mSize(size),
		mType(type)
	{}

	/// \brief Offset in bytes from the frame pointer to the parameter value.
	int32_t mFramePointerOffset;

	/// \brief Size of the parameter in bytes.
	uint32_t mSize:28;

	/// \brief The SignatureType of the parameter.
	uint32_t mType:4;
};


/// \brief Signature metadata for a function's parameter list.
struct ParamListSignature
{
	/// \brief Constructs a ParamListSignature object.
	/// \param paramSignatures Pointer to the parameter signature array. It is not copied.
	/// \param paramCount Number of entries in the parameter signature array.
	explicit ParamListSignature(const ParamSignature *paramSignatures = nullptr, uint32_t paramCount = 0):
		mParamSignatures(paramSignatures),
		mParamCount(paramCount)
	{}

	/// \brief Pointer to the parameter signature array, in declaration order.
	const ParamSignature *mParamSignatures;

	/// \brief Number of entries in the parameter signature array.
	uint32_t mParamCount;
};


/// \brief Signature metadata for a function return value.
struct ReturnSignature
{
	/// \brief Constructs a ReturnSignature object.
	/// \param size Size of the return value in bytes.
	/// \param type The SignatureType of the return value.
	explicit ReturnSignature(uint32_t size = 0, uint32_t type = 0):
		mSize(size),
		mType(type)
	{}

	/// \brief Size of the return value in bytes.
	uint32_t mSize:28;

	/// \brief The SignatureType of the return value.
	uint32_t mType:4;
};


/// \brief An entry of a function's extended instruction table, executed by the ext instruction.
///
/// It holds an instruction whose operand doesn't fit in its normal encoding: a branch whose offset
/// doesn't fit in 16 bits, a lea_fp whose frame offset doesn't, or a loadmem, memcopy, memzero or
/// returnmem whose size doesn't fit in an unsigned 16-bit value. See IsExtOpCode.
struct ExtEntry
{
	/// \brief The opcode of the instruction to execute.
	uint32_t mOpCode;

	/// \brief The operand of the instruction. For a branch, it is the offset relative to the end
	/// of the ext instruction. For loadmem, memcopy, memzero and returnmem, it is the size in
	/// bytes, read as an unsigned 32-bit value.
	int32_t mOperand;
};


/// \brief Metadata and executable code or native binding of a function loaded from a CBO.
///
/// The fields that the VM reads on every call come first, and the others are ordered so that the
/// struct has no padding, which keeps the function table compact.
struct Function
{
	/// \brief Returns whether this function is native, i.e. implemented in C++ rather than Bond
	/// bytecode.
	/// \returns \c true if the function is native, otherwise \c false.
	bool IsNative() const { return mCodeSize == 0; }

	/// \brief Finds the source line from which an instruction was generated.
	///
	/// It searches the function's line number table, so it is meant for reporting errors and for
	/// debugging.
	/// \param pc The offset in bytes of the instruction from the start of the function's code.
	/// \returns The source location. It is not valid if the function's CBO was compiled without debug
	///          information (see CodeGenerator::SetEmitDebugInfo), if the function is native or if
	///          \p pc is out of range.
	BOND_API SourceLocation FindSourceLocation(size_t pc) const;

	/// \brief The signature of the return value.
	ReturnSignature mReturnSignature;

	/// \brief The size of the bytecode in bytes, which is 0 for a native function.
	uint32_t mCodeSize;

	/// \brief The size in bytes of the arguments laid out in the function's frame.
	uint32_t mArgSize;

	/// \brief The size in bytes of the arguments packed into consecutive slots by the caller.
	uint32_t mPackedArgSize;

	/// \brief The size in bytes of the function's local variables.
	uint32_t mLocalSize;

	/// \brief The size in bytes of the stack that a call to the function needs, counted from the
	/// start of its arguments: mArgSize, mLocalSize and the maximum size of its operand stack, but
	/// at least 1 for the operand stack, so that a frame never ends exactly at the end of the
	/// stack. Padding before an over-aligned frame pointer is not included. CboLoader computes it
	/// from the sizes in the CBO and caps it at UINT32_MAX. The VM checks that it fits in the
	/// remaining stack space when it sets up the function's frame.
	uint32_t mFrameExtent;

	union
	{
		/// \brief The bytecode of a function that is not native.
		const uint8_t *mCode;

		/// \brief The C++ implementation of a native function.
		NativeFunction mNativeFunction;
	};

	/// \brief The constant tables of the CBO in which the function is defined.
	const ConstantTables *mConstantTables;

	/// \brief The fully qualified name of the function.
	QualifiedName mName;

	/// \brief The signature of the parameter list.
	ParamListSignature mParamListSignature;

	union
	{
		/// \brief The extended instruction table of a function that is not native, indexed by the
		/// operand of the ext instruction.
		const ExtEntry *mExtTable;

		/// \brief The user data of a native function, from the NativeFunctionBinding that binds it.
		void *mNativeUserData;
	};

	/// \brief The number of entries in the extended instruction table, which is 0 for a native
	/// function.
	uint16_t mExtCount;

	/// \brief The index of the function's debug information in ConstantTables::mDebugInfo, or 0 if it
	/// has none. It is read by Function::FindSourceLocation.
	uint16_t mDebugInfoIndex;

	/// \brief The alignment in bytes of the function's frame pointer.
	uint32_t mFramePointerAlignment;
};

// The VM indexes the function table on every call, so a field that brings padding back makes every
// call slower. Six 32-bit fields, four pointers, a ParamListSignature, two 16-bit fields and one more
// 32-bit field.
// Fields used only by native functions share storage with fields used only by Bond functions, so
// they don't make the struct larger: mNativeFunction with mCode and mNativeUserData with mExtTable.
// mConstantTables and mExtCount are unused by native functions, so they are where any further
// native-only fields would go.
static_assert(sizeof(Function) == ((sizeof(void *) == 8) ? 80 : 56), "Function has unexpected padding.");


/// \brief A named global variable loaded from a CBO.
struct DataEntry
{
	/// \brief The fully qualified name of the global variable.
	QualifiedName mName;

	/// \brief Pointer to the storage of the global variable. CodeSegment::GetData() reads it with a
	/// check of its type.
	void *mData;

	/// \brief Size of the global variable in bytes.
	uint32_t mSize:28;

	/// \brief The SignatureType of the global variable, which is SIG_AGGREGATE for structs and
	/// arrays.
	uint32_t mType:4;
};


/// \brief Collection of functions, static initializers and data loaded from CBO files.
///
/// A CodeSegment is produced by CboLoader and consumed by the VM. It supports looking up
/// functions and data entries by qualified name, and calling static initializers before
/// an application's entry point is invoked.
///
/// Bond does not write to a CodeSegment once CallStaticInitializers() has returned. From then on, any
/// number of VMs can share it, including VMs that run on different threads.
class BOND_API CodeSegment
{
public:
	/// \brief Constructs a CodeSegment object from prebuilt tables.
	///
	/// The tables are not copied, so they must remain valid for the lifetime of the CodeSegment.
	/// Lookups by name use a binary search, so the function and data tables must be sorted by
	/// name in the order defined by QualifiedName::Compare. The functions' code and frame sizes must
	/// be valid, as CboValidator checks them for code loaded by CboLoader: the VM does not check
	/// opcodes, nor that frame sizes are multiples of the slot size, and violating either is
	/// undefined behaviour.
	/// \param functionTable Array of callable functions, sorted by name.
	/// \param functionCount Number of entries in \p functionTable.
	/// \param staticInitializerTable Array of static initializer functions.
	/// \param staticInitializerCount Number of entries in \p staticInitializerTable.
	/// \param dataTable Array of named data entries, sorted by name.
	/// \param dataCount Number of entries in \p dataTable.
	CodeSegment(
			const Function *functionTable,
			size_t functionCount,
			const Function *staticInitializerTable,
			size_t staticInitializerCount,
			const DataEntry *dataTable,
			size_t dataCount):
		mFunctionTable(functionTable),
		mFunctionCount(functionCount),
		mStaticInitializerTable(staticInitializerTable),
		mStaticInitializerCount(staticInitializerCount),
		mDataTable(dataTable),
		mDataCount(dataCount)
	{}

	/// \brief Finds a function by qualified name.
	/// \param qualifiedName Fully qualified function name.
	/// \returns Pointer to the function, or \c nullptr if it is not found.
	const Function *FindFunction(const QualifiedName &qualifiedName) const;

	/// \brief Finds a function by qualified name string.
	/// \param qualifiedName Fully qualified function name with its elements separated by the '.'
	///        character, e.g. "Namespace.Function".
	/// \returns Pointer to the function, or \c nullptr if it is not found.
	const Function *FindFunction(const char *qualifiedName) const;

	/// \brief Gets the index of a function by qualified name.
	/// \param qualifiedName Fully qualified function name.
	/// \returns Function index, or -1 if it is not found.
	int32_t GetFunctionIndex(const QualifiedName &qualifiedName) const;

	/// \brief Gets the index of a function by qualified name string.
	/// \param qualifiedName Fully qualified function name with its elements separated by the '.'
	///        character.
	/// \returns Function index, or -1 if it is not found.
	int32_t GetFunctionIndex(const char *qualifiedName) const;

	/// \brief Returns the function at the specified index.
	/// \param functionIndex Index of the function in the function table.
	/// \returns Reference to the function at \p functionIndex.
	const Function &GetFunctionAtIndex(uint32_t functionIndex) const { return mFunctionTable[functionIndex]; }

	/// \brief Returns the function table, sorted by name.
	/// \returns Pointer to the first of GetFunctionCount() functions.
	const Function *GetFunctionTable() const { return mFunctionTable; }

	/// \brief Returns the number of functions in the function table.
	/// \returns Function table size.
	size_t GetFunctionCount() const { return mFunctionCount; }

	/// \brief Returns the static initializer at the specified index.
	/// \param initializerIndex Index of the static initializer.
	/// \returns Reference to the static initializer at \p initializerIndex.
	const Function &GetStaticInitializerAtIndex(uint32_t initializerIndex) const { return mStaticInitializerTable[initializerIndex]; }

	/// \brief Returns the number of static initializers.
	/// \returns Static initializer table size.
	size_t GetStaticInitializerCount() const { return mStaticInitializerCount; }

	/// \brief Finds a data entry by qualified name.
	/// \param qualifiedName Fully qualified data entry name.
	/// \returns Pointer to the data entry, or \c nullptr if it is not found.
	const DataEntry *FindDataEntry(const QualifiedName &qualifiedName) const;

	/// \brief Finds a data entry by qualified name string.
	/// \param qualifiedName Fully qualified data entry name with its elements separated by the '.'
	///        character.
	/// \returns Pointer to the data entry, or \c nullptr if it is not found.
	const DataEntry *FindDataEntry(const char *qualifiedName) const;

	/// \brief Gets the index of a data entry by qualified name.
	/// \param qualifiedName Fully qualified data entry name.
	/// \returns Data entry index, or -1 if it is not found.
	int32_t GetDataEntryIndex(const QualifiedName &qualifiedName) const;

	/// \brief Gets the index of a data entry by qualified name string.
	/// \param qualifiedName Fully qualified data entry name with its elements separated by the '.'
	///        character.
	/// \returns Data entry index, or -1 if it is not found.
	int32_t GetDataEntryIndex(const char *qualifiedName) const;

	/// \brief Returns the data entry at the specified index.
	/// \param dataIndex Index of the data entry in the data table.
	/// \returns Reference to the data entry at \p dataIndex.
	const DataEntry &GetDataEntryAtIndex(uint32_t dataIndex) const { return mDataTable[dataIndex]; }

	/// \brief Returns the number of data entries in the data table.
	/// \returns Data table size.
	size_t GetDataEntryCount() const { return mDataCount; }

	/// \brief Returns a reference to the value of a global variable.
	///
	/// A Bond::Exception is thrown if there is no such global. When BOND_RUNTIME_CHECKS_ENABLED is
	/// non-zero, one is also thrown if DataType does not match the type of the global. Integer
	/// types match any Bond integer type of the same size, regardless of signedness, and enums
	/// match as their underlying type. Pointers match any pointer. Structs and arrays, e.g.
	/// `GetData<int32_t[4]>("VALUES")`, match any struct or array of the same size, since the types
	/// of members and elements are not known.
	///
	/// The reference is valid for the lifetime of the CodeSegment. Only globals of a primitive type
	/// or enum with a constant initializer have their value as soon as the code segment is loaded.
	/// All others are zero until CallStaticInitializers() has been called.
	/// \tparam DataType The native type of the global.
	/// \param qualifiedName Fully qualified name of the global.
	template <typename DataType>
	const DataType &GetData(const QualifiedName &qualifiedName) const;

	/// \brief Returns a reference to the value of a global variable, with the same checks as the
	/// overload that takes a QualifiedName.
	/// \tparam DataType The native type of the global.
	/// \param qualifiedName Fully qualified name of the global with its elements separated by the
	///        '.' character.
	template <typename DataType>
	const DataType &GetData(const char *qualifiedName) const;

	/// \brief Returns a reference to the value of a global variable that has already been looked
	/// up, with the same check of its type as the overload that takes a QualifiedName.
	/// \tparam DataType The native type of the global.
	/// \param dataEntry The data entry of the global. It must belong to this CodeSegment.
	template <typename DataType>
	const DataType &GetData(const DataEntry &dataEntry) const;

	/// \brief Calls all static initializer functions in this code segment.
	///
	/// Each CBO contributes at most one static initializer. They are called in the order the CBOs
	/// were added to the CboLoader. Global data is zero-filled when the code segment is loaded, so
	/// a global read before its initializer has run is zero.
	///
	/// Call it only once, with any of the VMs that use the CodeSegment, and before any of them runs
	/// other code. It writes to global data that all of the VMs share, without synchronization.
	/// \param vm VM instance used to invoke initializer functions.
	void CallStaticInitializers(VM &vm) const;

private:
	const DataEntry &GetExistingDataEntry(const QualifiedName &qualifiedName) const;
	const DataEntry &GetExistingDataEntry(const char *qualifiedName) const;
	[[noreturn]] static void ThrowDataTypeMismatch(const DataEntry &dataEntry);

	const Function *mFunctionTable;
	size_t mFunctionCount;
	const Function *mStaticInitializerTable;
	size_t mStaticInitializerCount;
	const DataEntry *mDataTable;
	size_t mDataCount;
};

/// @}

}

#include "bond/private/codesegment.h"

BOND_EXPORT_WARNINGS_POP()

#endif
