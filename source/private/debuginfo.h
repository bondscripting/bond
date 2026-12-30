#ifndef BOND_DEBUGINFO_H
#define BOND_DEBUGINFO_H

#include "bond/types/types.h"

namespace Bond
{

// The debug information of a CBO compiled with it. Applications only see a pointer to an incomplete
// type (ConstantTables::mDebugInfo), so these structs can change without breaking them. The
// visualizers in vs/bond.natvis and debugger/ depend on their layouts.

// An entry of a function's line number table. It describes the instructions from mCodeOffset to the
// next entry, or to the end of the code.
struct LineEntry
{
	// The null-terminated name of the source file, which belongs to the CBO's string table.
	const char *mFileName;

	// The offset in bytes of the first instruction from the start of the function's code.
	uint32_t mCodeOffset;

	// The line number, starting from 1.
	uint32_t mLine;
};


// The debug information of a function.
struct FunctionDebugInfo
{
	// The line number table, sorted by mCodeOffset.
	const LineEntry *mLineTable;

	// The number of entries in the line number table.
	uint32_t mLineCount;
};


// The debug information of the functions of a CBO.
struct DebugInfo
{
	// The functions that have debug information, indexed by Function::mDebugInfoIndex. The first entry
	// is empty. It is the entry of all functions without debug information.
	const FunctionDebugInfo *mFunctionTable;

	// The number of entries in the function table, including the empty one.
	uint32_t mFunctionCount;
};

}

#endif
