#ifndef BOND_PRIVATE_STDIOSEEK_H
#define BOND_PRIVATE_STDIOSEEK_H

// This must be the first header included by a source file, since the macros below have no effect once
// any header of the C library has been included.
#if !defined(_WIN32)

// Makes off_t 64-bit, and lets fopen open files over 2 GB, on 32-bit platforms.
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif

// Some C libraries, e.g. Cygwin's, don't declare fseeko and ftello in strict C++ modes without this.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#endif

#include "bond/types/types.h"
#include <cstdio>

#if !defined(_WIN32)
#include <sys/types.h>
#endif

namespace Bond
{
namespace Private
{

// Equivalent to fseek, but with a 64-bit offset even where long is 32-bit.
inline int SeekStdioFile(FILE *file, int64_t offset, int origin)
{
#if defined(_WIN32)
	return _fseeki64(file, offset, origin);
#else
	return fseeko(file, ::off_t(offset), origin);
#endif
}


// Equivalent to ftell, but with a 64-bit result even where long is 32-bit.
inline int64_t TellStdioFile(FILE *file)
{
#if defined(_WIN32)
	return int64_t(_ftelli64(file));
#else
	return int64_t(ftello(file));
#endif
}

}
}

#endif
