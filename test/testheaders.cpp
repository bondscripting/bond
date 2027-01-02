// Checks that every public header compiles in a translation unit that includes windows.h first,
// without NOMINMAX or WIN32_LEAN_AND_MEAN, as many applications do. windows.h defines macros with
// common names, such as the function-like min and max and the object-like GetMessage and NO_ERROR,
// that must not break the Bond headers, nor rename the functions that a shared Bond library
// exports. The shared build links this test with the DLL, which catches the latter. On other
// platforms, equivalent macros are defined, after the standard headers that the Bond headers
// include, since the standard headers of some libraries do not tolerate them.

#if defined(_WIN32)

#include <windows.h>

#else

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cinttypes>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))
#define GetMessage GetMessageA
#define NO_ERROR 0L
#define ERROR 0
#define DELETE (0x00010000L)
#define VOID void
#define CONST const
#define IN
#define OUT
#define OPTIONAL
#define near
#define far
#define interface struct
#define small char

#endif

#include "framework/testframework.h"
#include "bond/api/bindnative.h"
#include "bond/api/libdebug.h"
#include "bond/api/libinclude.h"
#include "bond/api/libio.h"
#include "bond/api/libmath.h"
#include "bond/api/libmemory.h"
#include "bond/api/libruntime.h"
#include "bond/api/libstring.h"
#include "bond/api/libtype.h"
#include "bond/api/nativebinding.h"
#include "bond/compiler/charstream.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/compiler.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/frontend.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parsenodesfwd.h"
#include "bond/compiler/parsenodetraverser.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/compiler/parsenodevisitor.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/compiler/streampos.h"
#include "bond/compiler/symboltable.h"
#include "bond/compiler/token.h"
#include "bond/compiler/tokenstream.h"
#include "bond/compiler/typeandvalue.h"
#include "bond/conf.h"
#include "bond/io/inputstream.h"
#include "bond/io/inputstreamadaptor.h"
#include "bond/io/memoryinputstream.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/io/memorystreamfactory.h"
#include "bond/io/outputstream.h"
#include "bond/io/outputstreamadaptor.h"
#include "bond/io/path.h"
#include "bond/io/stdiofilehandle.h"
#include "bond/io/stdioinputstream.h"
#include "bond/io/stdiooutputstream.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/io/stream.h"
#include "bond/io/streamfactory.h"
#include "bond/stl/algorithm.h"
#include "bond/stl/atomic.h"
#include "bond/stl/autostack.h"
#include "bond/stl/cmath.h"
#include "bond/stl/cstdio.h"
#include "bond/stl/cstdlib.h"
#include "bond/stl/list.h"
#include "bond/stl/map.h"
#include "bond/stl/memory.h"
#include "bond/stl/stlallocator.h"
#include "bond/stl/stringview.h"
#include "bond/stl/typetraits.h"
#include "bond/stl/utility.h"
#include "bond/stl/vector.h"
#include "bond/systems/allocator.h"
#include "bond/systems/assert.h"
#include "bond/systems/configuration.h"
#include "bond/systems/defaultallocator.h"
#include "bond/systems/error.h"
#include "bond/systems/exception.h"
#include "bond/systems/math.h"
#include "bond/tools/cboutil.h"
#include "bond/tools/cbovalidator.h"
#include "bond/tools/commandline.h"
#include "bond/tools/disassembler.h"
#include "bond/tools/nativebindinggenerator.h"
#include "bond/tools/parsenodecounter.h"
#include "bond/tools/parsetreeprinter.h"
#include "bond/tools/prettyprinter.h"
#include "bond/types/dataview.h"
#include "bond/types/opcodes.h"
#include "bond/types/qualifiedname.h"
#include "bond/types/types.h"
#include "bond/types/value.h"
#include "bond/version.h"
#include "bond/vm/cboloader.h"
#include "bond/vm/codesegment.h"
#include "bond/vm/collector.h"
#include "bond/vm/functionref.h"
#include "bond/vm/vm.h"
#include <cstring>


DEFINE_TEST(ConstantsAndTemplates)
{
	// The limits and IsExactlyRepresentable are computed with numeric_limits<T>::min and max, which
	// the min and max macros must not replace.
	ASSERT_FORMAT(Bond::BOND_INT_MAX == 2147483647, "Expected INT_MAX, but was %d.", int(Bond::BOND_INT_MAX));
	ASSERT_FORMAT(Bond::BOND_CHAR_MIN == -128, "Expected -128, but was %d.", int(Bond::BOND_CHAR_MIN));
	ASSERT_MESSAGE(Bond::IsExactlyRepresentable<int8_t>(int32_t(127)), "127 is not in the range of int8_t.");
	ASSERT_MESSAGE(!Bond::IsExactlyRepresentable<int8_t>(int32_t(300)), "300 is in the range of int8_t.");
	ASSERT_MESSAGE(!Bond::IsExactlyRepresentable<int32_t>(1.0e10), "1e10 is in the range of int32_t.");
}


DEFINE_TEST(CompilerErrorType)
{
	// The enumerator is named NONE rather than NO_ERROR, which is a macro here.
	const Bond::CompilerError error;
	ASSERT_MESSAGE(error.GetType() == Bond::CompilerError::NONE, "A default CompilerError has an error.");
	ASSERT_MESSAGE(strcmp(error.GetErrorName(), "NONE") == 0, "The first error type is not NONE.");
}


DEFINE_TEST(ExceptionMessage)
{
	const Bond::Exception exception(Bond::Exception::IO_ERROR, "value %d", 42);
	ASSERT_MESSAGE(strcmp(exception.GetMessageText(), "value 42") == 0, "GetMessageText returned the wrong message.");
	ASSERT_MESSAGE(strcmp(exception.what(), "value 42") == 0, "what returned the wrong message.");
	ASSERT_MESSAGE(exception.GetCode() == Bond::Exception::IO_ERROR, "GetCode returned the wrong code.");
	ASSERT_MESSAGE(strcmp(exception.GetCodeName(), "IO_ERROR") == 0, "GetCodeName returned the wrong name.");

	const Bond::Exception emptyException(Bond::Exception::STACK_OVERFLOW);
	ASSERT_MESSAGE(*emptyException.GetMessageText() == '\0', "Expected an empty message.");
	ASSERT_MESSAGE(emptyException.GetCode() == Bond::Exception::STACK_OVERFLOW, "GetCode returned the wrong code.");

	const Bond::Exception::Code unknownCode = Bond::Exception::Code(-1);
	ASSERT_MESSAGE(strcmp(Bond::Exception::GetCodeName(unknownCode), "UNKNOWN") == 0, "Expected UNKNOWN for an invalid code.");
}


#define TEST_ITEMS                              \
  TEST_ITEM(ConstantsAndTemplates)              \
  TEST_ITEM(CompilerErrorType)                  \
  TEST_ITEM(ExceptionMessage)                   \

RUN_TESTS(Headers, TEST_ITEMS)
