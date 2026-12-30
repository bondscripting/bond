#include "framework/farbranchsource.h"
#include "framework/testframework.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/parsenodes.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memoryoutputstream.h"
#include "bond/systems/defaultallocator.h"
#include "bond/tools/disassembler.h"
#include <cstdio>
#include <cstring>

#define ASSERT_DISASSEMBLY_CONTAINS(source, expected) \
  AssertDisassembly(__FILE__, __LINE__, (source), (expected), true, Bond::BOND_NATIVE_POINTER_SIZE)

#define ASSERT_DISASSEMBLY_NOT_CONTAINS(source, unexpected) \
  AssertDisassembly(__FILE__, __LINE__, (source), (unexpected), false, Bond::BOND_NATIVE_POINTER_SIZE)

#define ASSERT_DISASSEMBLY_CONTAINS_P(source, expected, pointerSize) \
  AssertDisassembly(__FILE__, __LINE__, (source), (expected), true, (pointerSize))

#define ASSERT_DISASSEMBLY_NOT_CONTAINS_P(source, unexpected, pointerSize) \
  AssertDisassembly(__FILE__, __LINE__, (source), (unexpected), false, (pointerSize))


/// \brief Compiles the given Bond source for the given pointer size and asserts that its disassembly
/// contains, or doesn't contain, each of the given texts. The non-ASCII bytes in these tests are
/// written as escapes, so that editors and git can't alter them.
static void AssertDisassemblyTexts(
	const char *assertFile,
	int assertLine,
	const char *source,
	const char *const *texts,
	size_t numTexts,
	bool shouldContain,
	Bond::PointerSize pointerSize,
	bool emitDebugInfo = false)
{
	Bond::DefaultAllocator allocator;
	{
		// The code generator uses the symbol tables owned by the semantic analyzer, so it must outlive
		// code generation.
		Bond::CompilerErrorBuffer errorBuffer;
		Bond::Lexer lexer(allocator, errorBuffer);
		Bond::ParseNodeStore parseNodeStore((Bond::ParseNodeStore::allocator_type(&allocator)));
		Bond::Parser parser(allocator, errorBuffer, parseNodeStore);
		Bond::SemanticAnalyzer analyzer(errorBuffer, pointerSize);
		const size_t sourceLength = strlen(source);
		Bond::TokenCollectionHandle tokenCollectionHandle = lexer.Lex("Disassembler", source, sourceLength);
		Bond::TranslationUnit *translationUnit = nullptr;

		if (!errorBuffer.HasErrors())
		{
			Bond::TokenStream stream = tokenCollectionHandle->GetTokenStream();
			translationUnit = parser.Parse(stream);
		}

		if (!errorBuffer.HasErrors())
		{
			translationUnit->SetRequiresCodeGeneration(true);
			analyzer.Analyze(translationUnit);
		}

		// Every function needs fewer CBO bytes than its source, plus a header and constant tables.
		const size_t cboBufferSize = sourceLength + 4096;
		auto cbo = allocator.AllocOwned<char>(cboBufferSize);
		Bond::MemoryOutputStream cboStream(cbo.get(), Bond::Stream::pos_t(cboBufferSize));
		if (!errorBuffer.HasErrors())
		{
			Bond::CodeGenerator generator(allocator, errorBuffer, pointerSize);
			generator.SetEmitDebugInfo(emitDebugInfo);
			generator.Generate(translationUnit, cboStream);
		}
		TestFramework::Assert(!errorBuffer.HasErrors(), assertFile, assertLine, "Failed to compile the test source.");
		const size_t cboSize = size_t(cboStream.GetPosition());
		TestFramework::Assert(cboSize < cboBufferSize, assertFile, assertLine, "The CBO doesn't fit in its buffer.");

		// Each byte of code takes at most one line of output. Leave room for a terminator, since the
		// buffer is zero-initialized and searched as a C string.
		const size_t outputSize = 16384 + (64 * cboSize);
		auto output = allocator.AllocOwned<char>(outputSize);
		memset(output.get(), 0, outputSize);
		Bond::MemoryOutputStream outputStream(output.get(), Bond::Stream::pos_t(outputSize - 1));
		Bond::Disassembler disassembler(allocator);
		disassembler.Disassemble(cbo.get(), cboSize, outputStream);
		TestFramework::Assert(size_t(outputStream.GetPosition()) < (outputSize - 1), assertFile, assertLine,
			"The disassembly doesn't fit in its buffer.");

		for (size_t i = 0; i < numTexts; ++i)
		{
			const char *text = texts[i];
			if (shouldContain)
			{
				TestFramework::Assert(strstr(output.get(), text) != nullptr, assertFile, assertLine,
					"Expected the disassembly to contain '%s'.", text);
			}
			else
			{
				TestFramework::Assert(strstr(output.get(), text) == nullptr, assertFile, assertLine,
					"Expected the disassembly not to contain '%s'.", text);
			}
		}
	}
	TestFramework::Assert(allocator.GetNumOutstandingAllocations() == 0, assertFile, assertLine, "Memory leak.");
}


static void AssertDisassembly(
	const char *assertFile,
	int assertLine,
	const char *source,
	const char *text,
	bool shouldContain,
	Bond::PointerSize pointerSize)
{
	AssertDisassemblyTexts(assertFile, assertLine, source, &text, 1, shouldContain, pointerSize);
}


DEFINE_TEST(ShortUtf8String)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"const char *F() { return \"caf\xC3\xA9 \xF0\x9F\x98\x80\"; }",
		"\"caf\xC3\xA9 \xF0\x9F\x98\x80\"");
}


// A long string is abbreviated to its first and last 12 bytes, but a UTF-8 sequence that straddles
// either boundary is left out rather than split.
DEFINE_TEST(AbbreviatedUtf8String)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"const char *F() { return \"aaaaaaaaaaa\xC3\xA9" "cccccccccc\xE2\x82\xAC" "bbbbbbbbbb\"; }",
		"\"aaaaaaaaaaa...bbbbbbbbbb\"");

	// Sequences that end or start exactly at a boundary are kept.
	ASSERT_DISASSEMBLY_CONTAINS(
		"const char *F() { return \"aaaaaaaaaa\xC3\xA9" "cccccccccc\xE2\x82\xAC" "bbbbbbbbb\"; }",
		"\"aaaaaaaaaa\xC3\xA9...\xE2\x82\xAC" "bbbbbbbbb\"");
}


// Control characters, quotes, backslashes and bytes that aren't valid UTF-8 are escaped.
DEFINE_TEST(EscapedString)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"const char *F() { return \"x\\ny\\x01z\\\"\\\\\\xFF!\"; }",
		"\"x\\ny\\x01z\\\"\\\\\\xFF!\"");
}


// A struct passed by value through a pointer is copied with its exact size, so that the VM doesn't
// read past the end of the pointed-to object.
DEFINE_TEST(LoadMemExactSize)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Int3 { int x; int y; int z; };"
		"int G(Int3 v) { return v.x; }"
		"int F(Int3 *p) { return G(*p); }",
		"loadmem     12\n");
}


// The operand stack size of a function includes every slot occupied by a struct pushed by value.
DEFINE_TEST(LoadMemStackSize)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Big { int[6] x; };"
		"int G(Big b) { return b.x[0]; }"
		"int F(Big *p) { return G(*p); }",
		"int F(*)\n\targ size: 8\n\tpacked arg size: 8\n\tlocal size: 0\n\tstack size: 24\n");
}


// A while or for loop is entered through its condition, which follows the body, so that each
// iteration executes a single branch.
DEFINE_TEST(LoopInversion)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (i < n) { ++i; } return i; }",
		"     2: goto        4 (9)\n"
		"     5: inci        0, 1\n"
		"     9: push32_l0   \n"
		"    10: push32_p0   \n"
		"    11: iflti       -9 (5)\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; for (int j = 0; j < n; ++j) { ++i; } return i; }",
		"     4: goto        8 (15)\n"
		"     7: inci        0, 1\n"
		"    11: inci        8, 1\n"
		"    15: push32_l1   \n"
		"    16: push32_p0   \n"
		"    17: iflti       -13 (7)\n");
}


// Constant loop conditions are not tested at runtime.
DEFINE_TEST(ConstantLoopConditions)
{
	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int n) { int i = 0; while (true) { if (i >= n) break; ++i; } return i; }",
		"consti_1");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int n) { int i = 0; for (;true;) { if (i >= n) break; ++i; } return i; }",
		"consti_1");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int n) { int i = n; while (false) { ++i; } return i; }",
		"inci");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = n; for (i += 5; false; ++i) { i += 2; } return i; }",
		"     2: inci        0, 5\n"
		"     6: push32_l0   \n"
		"     7: return32    \n");

	// A constant false do loop runs its body once, without a branch.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; do { ++i; } while (false); return i; }",
		"     2: inci        0, 1\n"
		"     6: push32_l0   \n"
		"     7: return32    \n");
}


// 'if (c) break;' and 'if (c) continue;' compile to a single conditional branch.
DEFINE_TEST(ConditionalBreakAndContinue)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (true) { if (i >= n) break; ++i; } return i; }",
		"     4: ifgei       7 (14)\n"
		"     7: inci        0, 1\n"
		"    11: goto        -12 (2)\n"
		"    14: push32_l0   \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (true) { if (!(i < n)) { break; } ++i; } return i; }",
		"     4: ifgei       7 (14)\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int s = 0; for (int i = 0; i < n; ++i) { if (i == 2) continue; s += i; } return s; }",
		"     9: ifeqi       4 (16)\n"
		"    12: push32_l0   \n"
		"    13: push32_l1   \n"
		"    14: addi        \n"
		"    15: pop32_l0    \n"
		"    16: inci        8, 1\n");
}


// A constant true loop whose body ends in 'if (c) break;' branches back to its start when c is false,
// instead of branching to its end when c is true and then executing a goto back to the start.
DEFINE_TEST(TailBreakLoops)
{
	const char *const expected =
		"     2: inci        0, 1\n"
		"     6: push32_l0   \n"
		"     7: push32_p0   \n"
		"     8: iflti       -9 (2)\n"
		"    11: push32_l0   \n"
		"    12: return32    \n";

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (true) { ++i; if (i >= n) break; } return i; }",
		expected);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; do { ++i; if (i >= n) { break; } } while (true); return i; }",
		expected);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; for (;;) { ++i; if (!(i < n)) break; } return i; }",
		expected);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; for (;true;) { ++i; { if (i >= n) break; } } return i; }",
		expected);

	// Continue jumps to the start, and each operand of '&&' branches to the start when false.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n, int m) { int i = 0; while (true) { ++i; if (i % 2 == 0) continue; if ((i >= n) && (i >= m)) break; } return i; }",
		"     9: ifzi        -10 (2)\n"
		"    12: push32_l0   \n"
		"    13: push32_p0   \n"
		"    14: iflti       -15 (2)\n"
		"    17: push32_l0   \n"
		"    18: push32_p1   \n"
		"    19: iflti       -20 (2)\n"
		"    22: push32_l0   \n");

	// A 64-bit tail condition tests all 64 bits.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(long v) { int i = 0; while (true) { ++i; v = v - 0x100000000l; if (v == 0l) break; } return i; }",
		"ifnzl       -",
		Bond::POINTER_64BIT);

	// Loops that keep their goto: an iteration expression, a tail continue, an if with an else, and
	// a break that is not last.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; for (;; ++i) { if (i >= n) break; } return i; }",
		"goto");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (true) { ++i; if (i >= n) break; if (i == 3) continue; } return i; }",
		"goto");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; int j = 0; while (true) { ++i; if (i >= n) { break; } else { ++j; } } return i + j; }",
		"goto");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (true) { if (i >= n) break; ++i; } return i; }",
		"goto");

	// A loop with a non-constant condition is already inverted, and its tail break stays a branch to
	// the end.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = 0; while (i < 100) { ++i; if (i >= n) break; } return i; }",
		"ifgei");
}


// 'x = x + c', 'x = c + x' and 'x = x - c' on a 32 or 64-bit frame location use an increment
// instruction when the constant fits in 8 bits. The location may be a local or parameter, a member
// of one, or an element of a frame array at a constant index.
DEFINE_TEST(AssignmentIncrement)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int n) { int i = n; i = i + 1; i = 2 + i; i = i - 3; return i; }",
		"     2: inci        0, 1\n"
		"     6: inci        0, 2\n"
		"    10: inci        0, -3\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"long F(long n) { n = n - 128; return n; }",
		"     0: incl        -8, -128\n");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int n) { n = n + 128; n = n - (-128); return n; }",
		"inci");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int n, int m) { n = m + 1; n = 1 - n; return n; }",
		"inci");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(char c) { c = cast<char>(c + 1); return c; }",
		"inci");

	const char *const localMember = "struct V { int mX; int mY; }; void F() { V v = {}; v.mY = v.mY + 1; v.mY = 2 + v.mY; }";
	ASSERT_DISASSEMBLY_CONTAINS(localMember, ": inci        4, 1\n");
	ASSERT_DISASSEMBLY_CONTAINS(localMember, ": inci        4, 2\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct V { int mX; int mY; }; int F(V a) { a.mY = a.mY - 3; return a.mY; }",
		"     0: inci        -4, -3\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"void F() { int[8] counts = {}; counts[3] = counts[3] - 1; }",
		": inci        12, -1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct V { int mX; int mY; }; struct O { int mA; V mIn; }; void F() { O o = {}; o.mIn.mY = o.mIn.mY + 1; }",
		": inci        8, 1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct H { int mA; int[4] mVals; }; void F() { H h = {}; h.mVals[2] = h.mVals[2] + 1; }",
		": inci        12, 1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"void F() { int[2][3] m = {}; m[1][2] = m[1][2] + 1; }",
		": inci        20, 1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct L { int mA; long mB; }; void F() { L l = {}; l.mB = l.mB - 5; }",
		": incl        8, -5\n");

	// Different locations, and locations that are reached through code or beyond the reach of an
	// increment instruction, don't use one.
	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct V { int mX; int mY; }; void F() { V v = {}; v.mY = v.mX + 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F() { int[8] counts = {}; counts[3] = counts[4] + 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct V { int mX; int mY; }; void F(V *p) { p->mY = p->mY + 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F(int *p) { p[2] = p[2] + 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F(int i) { int[8] counts = {}; counts[i] = counts[i] + 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct C { int mCount; void Bump() { mCount = mCount + 1; this->mCount = this->mCount + 1; } };",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F() { int[9000] big = {}; big[8999] = big[8999] + 1; }",
		": inc");
}


// Increment instructions address any 32 or 64-bit frame location by its byte offset: struct
// members and constant-index array elements, including those that don't start on a slot boundary.
DEFINE_TEST(IncrementFrameLocations)
{
	const char *const localMember = "struct V { int mX; int mY; }; void F() { V v = {}; ++v.mY; v.mY -= 2; }";
	ASSERT_DISASSEMBLY_CONTAINS(localMember, ": inci        4, 1\n");
	ASSERT_DISASSEMBLY_CONTAINS(localMember, ": inci        4, -2\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct V { int mX; int mY; }; int F(V a) { a.mY += 3; return a.mY; }",
		"     0: inci        -4, 3\n");

	const char *const localArray = "void F() { int[8] counts = {}; ++counts[3]; counts[5]--; }";
	ASSERT_DISASSEMBLY_CONTAINS(localArray, ": inci        12, 1\n");
	ASSERT_DISASSEMBLY_CONTAINS(localArray, ": inci        20, -1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct L { int mA; long mB; }; void F() { L l = {}; ++l.mB; }",
		": incl        8, 1\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"void F() { int[8000] big = {}; ++big[7999]; }",
		": inci        31996, 1\n");

	const char *const pointerMember = "struct Q { int mA; int *mP; }; void F() { Q q = {}; ++q.mP; q.mP += 2; }";
	ASSERT_DISASSEMBLY_CONTAINS_P(pointerMember, ": inci        4, 4\n", Bond::POINTER_32BIT);
	ASSERT_DISASSEMBLY_CONTAINS_P(pointerMember, ": inci        4, 8\n", Bond::POINTER_32BIT);
	ASSERT_DISASSEMBLY_CONTAINS_P(pointerMember, ": incl        8, 4\n", Bond::POINTER_64BIT);
	ASSERT_DISASSEMBLY_CONTAINS_P(pointerMember, ": incl        8, 8\n", Bond::POINTER_64BIT);

	// Narrow locations and locations beyond the reach of a 16-bit offset fall back.
	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F() { char[4] cs = {}; ++cs[2]; cs[1] += 1; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct S { short mA; short mB; int mC; }; void F() { S s = {}; ++s.mB; }",
		": inc");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"void F() { int[9000] big = {}; ++big[8999]; big[8998] += 1; }",
		": inc");
}


// A goto whose target is a return instruction is replaced with a copy of that instruction, padded
// with nops.
DEFINE_TEST(GotoToReturn)
{
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int *p, bool c) { if (c) { *p = 1; } else { *p = 2; } }",
		"    12: return      \n"
		"    13: nop         \n"
		"    14: nop         \n"
		"    15: consti_2    \n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(bool c, int a, int b) { return c ? a : b; }",
		"     6: push32_p1   \n"
		"     7: return32    \n"
		"     8: nop         \n"
		"     9: nop         \n"
		"    10: push32_p2   \n"
		"    11: return32    \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"long F(bool c, long a, long b) { return c ? a : b; }",
		"     7: return64    \n"
		"     8: nop         \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Pair { int a; int b; };"
		"Pair F(bool c, Pair a, Pair b) { return c ? a : b; }",
		"     6: lea_fp      -16\n"
		"     9: returnmem   8\n"
		"    12: lea_fp      -24\n"
		"    15: returnmem   8\n");
}


// When control can't reach the end of a then-branch, no goto jumps over the else-branch. When it
// can't reach the end of a void function body, no trailing return is emitted.
DEFINE_TEST(DeadJumpElimination)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(bool c) { if (c) return 1; else return 2; }",
		"\tcode size: 10\n"
		"     0: pushuc      -8\n"
		"     3: ifzi        2 (8)\n"
		"     6: consti_1    \n"
		"     7: return32    \n"
		"     8: consti_2    \n"
		"     9: return32    \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"void F(bool c) { if (c) { return; } else { return; } }",
		"\tcode size: 8\n"
		"     0: pushuc      -8\n"
		"     3: ifzi        1 (7)\n"
		"     6: return      \n"
		"     7: return      \n");

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int *p, int x) { if (x == 1) { *p = 1; return; } else if (x == 2) { *p = 2; return; } else { return; } }",
		"\tcode size: 25\n"
		"     0: push32_p1   \n"
		"     1: consti_1    \n"
		"     2: ifnei       7 (12)\n"
		"     5: consti_1    \n"
		"     6: store32_ind -8, 0\n"
		"    11: return      \n"
		"    12: push32_p1   \n",
		Bond::POINTER_64BIT);

	// A switch whose sections all return, with a default, ends the function.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int *p, int x) { switch (x) { case 1: *p = 1; return; default: return; } }",
		"\tcode size: 28\n",
		Bond::POINTER_64BIT);

	// A then-branch that doesn't end in a jump still jumps over the else-branch.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(bool c) { int x = 0; if (c) { x = 1; } else { return 2; } return x; }",
		"goto");

	// A break in a switch lets control reach the end of the function.
	ASSERT_DISASSEMBLY_CONTAINS(
		"void F(int x) { switch (x) { case 1: if (x == 1) break; return; default: return; } }",
		"    22: ifeqi       2 (27)\n"
		"    25: return      \n"
		"    26: return      \n"
		"    27: return      \n");

	// So do continue in a do loop and the end of a while loop.
	ASSERT_DISASSEMBLY_CONTAINS(
		"void F(bool c, bool d) { do { if (c) continue; return; } while (d); }",
		"    10: ifnzi       -13 (0)\n"
		"    13: return      \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"void F(bool c) { while (c) { } }",
		"     6: ifnzi       -6 (3)\n"
		"     9: return      \n");
}


// Where only the truth value matters, a comparison of a 32-bit value against zero tests the value
// directly.
DEFINE_TEST(TruthTestAgainstZero)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int x) { if (x != 0) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: ifzi        ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int x) { if (x == 0) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: ifnzi       ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int x, bool y) { return ((x != 0) && y) ? 1 : 2; }",
		"     0: push32_p0   \n"
		"     1: ifzi        ");

	ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
		"int F(int *p) { if (p != null) { return 1; } return 2; }",
		"cmpnei",
		Bond::POINTER_32BIT);

	// The comparison remains where the result is used as a value, for floating point operands, and
	// for comparisons against true. Longs and 64-bit pointers are covered by WideTruthTest.
	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(int x, bool y) { bool b = (x != 0) || y; return b; }",
		"cmpnei");

	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(int x) { return x != 0; }",
		"cmpnei");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(float f) { if (f != 0.0f) { return 1; } return 2; }",
		"cmpnef");

	// A comparison against true is kept, fused into its branch.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(bool b) { if (b == true) { return 1; } return 2; }",
		"     3: consti_1    \n"
		"     4: ifnei       ");
}


// A comparison of a long or 64-bit pointer against zero that is itself a condition branches on the
// value with ifzl or ifnzl. Elsewhere, 'x != 0' becomes tstl, and so does 'x == 0' where its
// negation can be folded into the consumer.
DEFINE_TEST(WideTruthTest)
{
	// Conditions.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(int *p) { if (p != null) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(int *p) { if (p != null) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: ifzi        ",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { if (l != 0l) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { if (l == 0l) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifnzl       ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { if (0l != l) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(ulong u) { if (u != 0ul) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { if (!(l == 0l)) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ");

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct N { N *next; }; int F(N *p) { int n = 0; while (p != null) { p = p->next; ++n; } return n; }",
		"ifnzl       ",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(int *p, int *q) { if ((p != null) && (q == null)) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        6 (10)\n"
		"     4: push64_p1   \n"
		"     5: ifnzl       2 (10)\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long a, long b) { if ((a == 0l) || (b != 0l)) { return 1; } return 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        4 (8)\n"
		"     4: push64_p1   \n"
		"     5: ifzl        ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { return (l != 0l) ? 1 : 2; }",
		"     0: push64_p0   \n"
		"     1: ifzl        ");

	// Value contexts use tstl, which yields an exact bool.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"bool F(int *p) { bool b = p != null; return b; }",
		"     0: push64_p0   \n"
		"     1: tstl        \n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(long l) { return l != 0l; }",
		"     0: push64_p0   \n"
		"     1: tstl        \n"
		"     2: return32    \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(long l) { return !(l == 0l); }",
		"     0: push64_p0   \n"
		"     1: tstl        \n"
		"     2: return32    \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(long l, bool y) { return (l == 0l) || y; }",
		"     0: push64_p0   \n"
		"     1: tstl        \n"
		"     2: nbrnz       ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(long l, bool y) { return (l != 0l) && y; }",
		"     0: push64_p0   \n"
		"     1: tstl        \n"
		"     2: brz         ");

	// 'x == 0' with nothing to fold the negation into keeps the comparison.
	ASSERT_DISASSEMBLY_CONTAINS(
		"bool F(long l) { return l == 0l; }",
		"cmpeql");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"bool F(long l) { return l == 0l; }",
		"tstl");

	// No other comparison is affected.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(long l) { if (l != 1l) { return 1; } return 2; }",
		"cmpnel");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(double d) { if (d != 0.0) { return 1; } return 2; }",
		"cmpned");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(float f) { return (f != 0.0f) ? 1 : 2; }",
		"cmpnef");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int x) { if (x != 0) { return 1; } return 2; }",
		"tstl");
}


// A condition that is a signed int comparison, alone or as an operand of !, && or ||, compiles to a
// single compare-and-branch instruction. 'if' branches when the relation is false, loops when it is
// true.
DEFINE_TEST(FusedCompareBranch)
{
	const char *const relations[][4] =
	{
		{"==", "ifnei", "ifeqi"},
		{"!=", "ifeqi", "ifnei"},
		{"<", "ifgei", "iflti"},
		{">=", "iflti", "ifgei"},
		{">", "iflei", "ifgti"},
		{"<=", "ifgti", "iflei"},
	};
	for (const auto &relation: relations)
	{
		char source[256];
		char expected[64];
		snprintf(source, sizeof(source), "int F(int a, int b) { if (a %s b) { return 1; } return 2; }", relation[0]);
		snprintf(expected, sizeof(expected), "     2: %-12s", relation[1]);
		ASSERT_DISASSEMBLY_CONTAINS(source, expected);

		snprintf(source, sizeof(source), "int F(int a, int b) { int n = 0; while (a %s b) { ++n; --a; } return n; }", relation[0]);
		snprintf(expected, sizeof(expected), "%-12s", relation[2]);
		ASSERT_DISASSEMBLY_CONTAINS(source, expected);

		snprintf(source, sizeof(source), "int F(int a, int b) { int n = 0; do { ++n; --a; } while (a %s b); return n; }", relation[0]);
		ASSERT_DISASSEMBLY_CONTAINS(source, expected);

		snprintf(source, sizeof(source), "int F(int a, int b) { return (a %s b) ? 1 : 2; }", relation[0]);
		snprintf(expected, sizeof(expected), "     2: %-12s", relation[1]);
		ASSERT_DISASSEMBLY_CONTAINS(source, expected);
	}

	// !, && and || are compiled into branches, so that each comparison fuses.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a, int b, int c) { if (!(a < b)) { return 1; } return 2; }",
		"     2: iflti       ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a, int b, int c) { if ((a < b) && (b < c)) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: push32_p1   \n"
		"     2: ifgei       7 (12)\n"
		"     5: push32_p1   \n"
		"     6: push32_p2   \n"
		"     7: ifgei       2 (12)\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a, int b, int c) { if ((a < b) || (b < c)) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: push32_p1   \n"
		"     2: iflti       5 (10)\n"
		"     5: push32_p1   \n"
		"     6: push32_p2   \n"
		"     7: ifgei       2 (12)\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a, int b, int c) { if (!((a < b) && !(b < c))) { return 1; } return 2; }",
		"     0: push32_p0   \n"
		"     1: push32_p1   \n"
		"     2: ifgei       5 (10)\n"
		"     5: push32_p1   \n"
		"     6: push32_p2   \n"
		"     7: ifgei       2 (12)\n");

	// Operands promoted to int fuse, and so does unsigned equality.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(char a, short b) { if (a < b) { return 1; } return 2; }",
		"ifgei");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(uint a, uint b) { if (a == b) { return 1; } return 2; }",
		"ifnei");

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(int *p, int *q) { if (p == q) { return 1; } return 2; }",
		"ifnei",
		Bond::POINTER_32BIT);

	// A brz or a conditional expression may leave its value for the fused branch.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(bool z, bool x, bool y) { if (z == (x && y)) { return 1; } return 2; }",
		"     6: brz         3 (12)\n"
		"     9: pushuc      -24\n"
		"    12: ifnei       ");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int z, bool p, int x, int y) { return (z < (p ? x : y)) ? 1 : 2; }",
		"     8: goto        1 (12)\n"
		"    11: push32_p3   \n"
		"    12: ifgei       ");

	// Unsigned relations, long, floating point and 64-bit pointer comparisons, tests against zero,
	// constant conditions and comparisons used as values don't fuse.
	const char *const unfused[] =
	{
		"int F(uint a, uint b) { if (a < b) { return 1; } return 2; }",
		"int F(long a, long b) { if (a < b) { return 1; } return 2; }",
		"int F(float a, float b) { if (a < b) { return 1; } return 2; }",
		"int F(double a, double b) { if (a == b) { return 1; } return 2; }",
		"int F(int a) { if (a != 0) { return 1; } return 2; }",
		"int F(int a) { const int k = 3; if (k < 4) { a += 1; } return a; }",
		"bool F(int a, int b) { bool v = a < b; return v; }",
	};
	for (const char *source: unfused)
	{
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "ifeqi");
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "ifnei");
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "iflti");
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "ifgei");
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "ifgti");
		ASSERT_DISASSEMBLY_NOT_CONTAINS(source, "iflei");
	}

	ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
		"int F(int *p, int *q) { if (p == q) { return 1; } return 2; }",
		"ifnei",
		Bond::POINTER_64BIT);
}


// A local struct initialized by a call is returned into directly, without a temporary or a copy.
DEFINE_TEST(ReturnValueElision)
{
	ASSERT_DISASSEMBLY_CONTAINS(
		"struct R { int a; int b; };"
		"R M(int x) { R r = { x, x }; return r; }"
		"int F() { R v = M(1); return v.a; }",
		"int F()\n"
		"\targ size: 0\n"
		"\tpacked arg size: 0\n"
		"\tlocal size: 8\n"
		"\tstack size: 16\n"
		"\tframe pointer alignment: 8\n"
		"\tcode size: 9\n"
		"     0: consti_1    \n"
		"     1: lea_fp      0\n"
		"     4: invoke      M\n"
		"     7: push32_l0   \n"
		"     8: return32    \n");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct R { int a; int b; };"
		"struct P { R x; R y; };"
		"R M(int x) { R r = { x, x }; return r; }"
		"int F() { P p = { M(1), M(2) }; return p.y.a; }",
		"memcopy");

	// Assignment still copies through a temporary.
	ASSERT_DISASSEMBLY_CONTAINS(
		"struct R { int a; int b; };"
		"R M(int x) { R r = { x, x }; return r; }"
		"int F() { R v = M(1); v = M(v.a); return v.a; }",
		"memcopy");
}


// A constant offset that fits in 16 bits is added to a pointer with a single ptradd. Larger offsets
// push a constant and add it.
DEFINE_TEST(PointerAddConstant)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Fields through a pointer, through 'this' and of a global. 32-bit and 64-bit loads use
		// load32_o and load64_o instead (see OffsetLoads), so these use small types.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; short b; };"
			"int F(S *p) { return p->b; }",
			"     1: ptradd      4\n"
			"     4: loads       \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; short b; int Get() const { return b; } };",
			"     1: ptradd      4\n"
			"     4: loads       \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; short b; };"
			"const S g = { 1, 2 };"
			"int F() { return g.b; }",
			"     0: lea_g       g\n"
			"     3: ptradd      4\n"
			"     6: loads       \n",
			pointerSize);

		// Constant subscripts, including negative ones.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(short *p) { return p[3] + p[-2]; }",
			"     1: ptradd      6\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(short *p) { return p[3] + p[-2]; }",
			"     6: ptradd      -4\n",
			pointerSize);

		// The 16-bit boundaries.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(char *p) { return p[32767]; }",
			"ptradd      32767\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(char *p) { return p[-32768]; }",
			"ptradd      -32768\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(char *p) { return p[32768] + p[-32769]; }",
			"ptradd",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct Big { char[32767] pad; char x; char y; };"
			"char F(Big *b) { return b->x; }",
			"ptradd      32767\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32767] pad; char x; char y; };"
			"char F(Big *b) { return b->y; }",
			"ptradd",
			pointerSize);

		// Pointer increments and compound assignments on a field.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int *ptr; S *n; };"
			"void F(S *s) { ++s->n->ptr; s->n->ptr -= 3; }",
			"addi",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int *ptr; S *n; };"
			"void F(S *s) { ++s->n->ptr; s->n->ptr -= 3; }",
			"addl",
			pointerSize);

		// A zero offset emits nothing.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"int F(S *p, int *q) { return p->a + q[0]; }",
			"ptradd",
			pointerSize);
	}

	// The fallback adds a constant of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(char *p) { return p[32768]; }",
		"     1: constus     32768\n"
		"     4: addi        \n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(char *p) { return p[32768]; }",
		"     1: const64     0x8000\n"
		"     4: addl        \n",
		Bond::POINTER_64BIT);

	// The base address is loaded, since through a pointer in the frame these compile to incl_ind (see
	// IncrementThroughPointer).
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *ptr; S *n; };"
		"void F(S *s) { ++s->n->ptr; s->n->ptr -= 3; }",
		"     0: load64_ind  -8, 16\n"
		"     5: dup         \n"
		"     6: load64_o    8\n"
		"     9: ptradd      4\n"
		"    12: swap        \n"
		"    13: store64_o   8\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *ptr; S *n; };"
		"void F(S *s) { ++s->n->ptr; s->n->ptr -= 3; }",
		"ptradd      -12\n",
		Bond::POINTER_64BIT);
}


// A 32-bit or 64-bit value at a nonzero constant offset that fits in 16 bits from an address on the
// stack is stored with a single store32_o or store64_o. Stores take the address on top of the value,
// so the value comes first. The bases here are loaded pointers, because a store through a pointer
// pushed from the frame becomes store32_ind or store64_ind instead (see ValueFirstStores).
// Compound assignment and increments duplicate the base address, use load32_o/load64_o and
// store32_o/store64_o, and swap the address back on top of the result before the store.
DEFINE_TEST(OffsetStores)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Every eligible type.
		const char *const ALL_TYPES =
			"struct M { int a; int i; uint u; float f; long l; ulong ul; double d; M *n; };"
			"void F(M *p) { p->n->i = 1; p->n->u = 2u; p->n->f = 3.0f; p->n->l = 4l; p->n->ul = 5ul; p->n->d = 6.0; }";
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store32_o   4\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store32_o   8\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store32_o   12\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store64_o   16\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store64_o   24\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(ALL_TYPES, "store64_o   32\n", pointerSize);
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(ALL_TYPES, "ptradd", pointerSize);

		// Constant subscripts, including negative ones, and the 16-bit boundaries.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int **pp, int v) { (*pp)[3] = v; (*pp)[-2] = v; }",
			"     0: push32_p1   \n"
			"     1: load32_ind  -8, 0\n"
			"     6: store32_o   12\n",
			Bond::POINTER_32BIT);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int **pp, int v) { (*pp)[3] = v; (*pp)[-2] = v; }",
			"store32_o   -8\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int **pp, int v) { (*pp)[8191] = v; (*pp)[-8192] = v; }",
			"store32_o   32764\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int **pp, int v) { (*pp)[8191] = v; (*pp)[-8192] = v; }",
			"store32_o   -32768\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(long **pp, long v) { (*pp)[4095] = v; (*pp)[-4096] = v; }",
			"store64_o   32760\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(long **pp, long v) { (*pp)[4095] = v; (*pp)[-4096] = v; }",
			"store64_o   -32768\n",
			pointerSize);

		// Cases that keep a plain store: offsets out of range, a zero offset and small types.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(int **pp, int v) { (*pp)[8192] = v; (*pp)[-8193] = v; }",
			"store32_o",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32768] pad; int x; };"
			"void F(Big *b) { b->x = 1; ++b->x; }",
			"store32_o",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; S *n; };"
			"void F(S *p, int **q, int v) { p->n->a = v; **q = v; (*q)[0] += v; }",
			"store32_o",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct C { int a; char c; uchar uc; short s; ushort us; bool b; C *n; };"
			"void F(C *p) { p->n->c = cast<char>(1); p->n->uc = cast<uchar>(2); p->n->s = cast<short>(3); p->n->us = cast<ushort>(4); p->n->b = true; ++p->n->s; }",
			"store32_o",
			pointerSize);
	}

	// Pointer-valued fields use the store of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; R *n; };"
		"void F(R *r, int *q) { r->n->ptr = q; }",
		"     0: push32_p1   \n"
		"     1: load32_ind  -8, 8\n"
		"     6: store32_o   4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; R *n; };"
		"void F(R *r, int *q) { r->n->ptr = q; }",
		"     0: push64_p1   \n"
		"     1: load64_ind  -8, 16\n"
		"     6: store64_o   8\n",
		Bond::POINTER_64BIT);

	// Value context: dup copies the value, which is below the address.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct T { int a; int b; long c; T *n; };"
		"int F(T *p, int v) { return p->n->b = v; }",
		"     0: push32_p1   \n"
		"     1: dup         \n"
		"     2: load64_ind  -8, 16\n"
		"     7: store32_o   4\n"
		"    10: return32    \n",
		Bond::POINTER_64BIT);

	// Compound assignment, prefix and postfix increments. The base address is loaded, since through a
	// pointer in the frame they compile to inci_ind or incl_ind (see IncrementThroughPointer).
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct T { int a; int b; long c; T *n; };"
		"void F(T *p) { p->n->b += 3; ++p->n->c; p->n->b = 7; }",
		"     0: load64_ind  -8, 16\n"
		"     5: dup         \n"
		"     6: load32_o    4\n"
		"     9: constc      3\n"
		"    11: addi        \n"
		"    12: swap        \n"
		"    13: store32_o   4\n"
		"    16: load64_ind  -8, 16\n"
		"    21: dup         \n"
		"    22: load64_o    8\n"
		"    25: constl_1    \n"
		"    26: addl        \n"
		"    27: swap        \n"
		"    28: store64_o   8\n"
		"    31: constc      7\n"
		"    33: load64_ind  -8, 16\n"
		"    38: store32_o   4\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct T { int a; int b; long c; T *n; };"
		"long F(T *p) { return p->n->c++; }",
		"     0: load64_ind  -8, 16\n"
		"     5: dup         \n"
		"     6: load64_o    8\n"
		"     9: dupins      \n"
		"    10: constl_1    \n"
		"    11: addl        \n"
		"    12: swap        \n"
		"    13: store64_o   8\n"
		"    16: return64    \n",
		Bond::POINTER_64BIT);
}


// Stores take their address on top of the value, and an assignment evaluates its value before its
// target (C++17), so a store follows the instructions that compute its address and fuses with them.
// A 32-bit or 64-bit value at a 16-bit offset from a pointer just pushed from the frame is stored
// with store32_ind or store64_ind. A 32-bit, 64-bit or byte value at an int index is stored with
// store32_x, store64_x or storec_x. A compound assignment evaluates its rhs first, with a swap before
// a non-commutative operator, unless neither operand has side effects.
DEFINE_TEST(ValueFirstStores)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Fields through a parameter and 'this', '*q' and a constant subscript through a pointer
		// local.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"void F(S *p, int v) { p->b = v; p->c = 7l; }",
			"     0: push32_p1   \n"
			"     1: store32_ind -8, 4\n"
			"     6: const64     0x7\n"
			"     9: store64_ind -8, 8\n"
			"    14: return      \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; void Set(int v) { b = v; } };",
			"     0: push32_p1   \n"
			"     1: store32_ind -8, 4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int *p, int v) { int *q = p; *q = v; q[2] = v; }",
			"     2: push32_p1   \n"
			"     3: store32_ind 0, 0\n"
			"     8: push32_p1   \n"
			"     9: store32_ind 0, 8\n",
			pointerSize);

		// Indexed stores of every width, through pointers and into a frame array. The index is pushed
		// below the base. Values through a pointer in the frame are stored with store32_indx,
		// store64_indx and, for bool, char and uchar, storec_indx.
		const char *const INDEXED =
			"void F(int *a, long *b, double *d, char *c, bool *e, int i) { a[i] = 1; b[i] = 2l; d[i] = 3.0; c[i] = cast<char>(4); e[i] = true; }";
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "     0: consti_1    \n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "     1: push32      -48\n     4: store32_indx -8, 4\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "    13: store64_indx -16, 8\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "    24: store64_indx -24, 8\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "    33: storec_indx -32, 1\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(INDEXED, "    42: storec_indx -40, 1\n", pointerSize);
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(INDEXED, "ptroffi", pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int i) { char[8] a = {}; a[i] = cast<char>(1); }",
			"     6: consti_1    \n"
			"     7: push32_p0   \n"
			"     8: lea_fp      0\n"
			"    11: storec_x    1\n",
			pointerSize);

		// Value context: dup copies the value before the target is computed.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"int F(S *p, int v) { return p->b = v; }",
			"     0: push32_p1   \n"
			"     1: dup         \n"
			"     2: store32_ind -8, 4\n"
			"     7: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *a, int i, int v) { return a[i] = v; }",
			"     0: push32_p2   \n"
			"     1: dup         \n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int *a, int i, int v) { return a[i] = v; }",
			"dupins",
			pointerSize);

		// A compound assignment whose rhs has side effects evaluates the rhs first. A non-commutative
		// operator needs a swap. Without side effects, the target is read first and needs none.
		const char *const COMPOUND =
			"struct S { int a; int b; long c; };"
			"int G(int *t) { return 1; }"
			"void F(S *p, int v) { p->b -= G(&p->b); p->b -= v; p->b += G(&p->b); }";
		ASSERT_DISASSEMBLY_CONTAINS_P(
			COMPOUND,
			"     4: invoke      G\n"
			"     7: load32_ind  -8, 4\n"
			"    12: swap        \n"
			"    13: subi        \n"
			"    14: store32_ind -8, 4\n"
			"    19: load32_ind  -8, 4\n"
			"    24: push32_p1   \n"
			"    25: subi        \n"
			"    26: store32_ind -8, 4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			COMPOUND,
			"    35: invoke      G\n"
			"    38: load32_ind  -8, 4\n"
			"    43: addi        \n"
			"    44: store32_ind -8, 4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int G(int *t) { return 1; }"
			"void F(int x) { x -= G(&x); x -= x; }",
			"     3: invoke      G\n"
			"     6: push32_p0   \n"
			"     7: swap        \n"
			"     8: subi        \n"
			"     9: pop32       -8\n"
			"    12: push32_p0   \n"
			"    13: push32_p0   \n"
			"    14: subi        \n",
			pointerSize);

		// Through an address on the stack, the rhs is evaluated first and dupins keeps a copy of the
		// address below it.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int G(int *t, int r) { return r; }"
			"void F(int *a, int k) { a[k] -= G(&a[k], 7); }",
			"    12: ptroffi     4\n"
			"    15: dupins      \n"
			"    16: load32      \n"
			"    17: swap        \n"
			"    18: subi        \n"
			"    19: swap        \n"
			"    20: store32     \n",
			pointerSize);

		// A pointer compound assignment evaluates its offset first, and ptroffi takes it below the
		// pointer, so no swap is needed.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int G(int **pp) { return 1; }"
			"void F(int *p) { p += G(&p); }",
			"     3: invoke      G\n"
			"     6: push32_p0   \n"
			"     7: ptroffi     4\n"
			"    10: pop32       -8\n",
			Bond::POINTER_32BIT);

		// Struct assignment copies after computing the source, then the destination.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct P { int a; int b; };"
			"P G() { P r = { 1, 2 }; return r; }"
			"void F(P *p) { *p = G(); }",
			"     3: invoke      G\n"
			"     6: lea_fp      0\n"
			"     9: push32_p0   \n"
			"    10: memcopy     8\n",
			Bond::POINTER_32BIT);

		// Shapes that don't fuse: a label between the address and the store, narrow and offset-out-of-
		// range fields, a far pointer local, and a long index.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"void F(bool c, S *p, S *q, int v) { (c ? p : q)->b = v; }",
			"store32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(bool c, int *p, int *q, int v) { *(c ? p : q) = v; }",
			"store32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(bool c, int *p, int *q, int i, int v) { *(c ? p + i : q + i) = v; }",
			"store32_x",
			pointerSize);

		// The index is evaluated before the arms, since neither has side effects. The arms meet at the
		// ptroffi, so it fuses with the store, but the pushes of the pointers don't.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(bool c, int *p, int *q, int i, int v) { (c ? p : q)[i] = v; }",
			"     0: push32      -40\n"
			"     3: push32_p3   \n"
			"     4: pushuc      -8\n",
			Bond::POINTER_32BIT);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(bool c, int *p, int *q, int i, int v) { (c ? p : q)[i] = v; }",
			"    14: push32_p2   \n"
			"    15: store32_x   4\n",
			Bond::POINTER_32BIT);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct C { int a; char c; short s; };"
			"void F(C *p) { p->c = cast<char>(1); p->s = cast<short>(2); }",
			"     1: push32_p0   \n"
			"     2: ptradd      4\n"
			"     5: storec      \n",
			Bond::POINTER_32BIT);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32768] pad; int x; };"
			"void F(Big *b) { b->x = 1; }",
			"store32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(int a, int *p) { char[40000] pad = {}; int *q = p; *q = a; }",
			"store32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(int *a, long i, int v) { a[i] = v; }",
			"store32_",
			pointerSize);
	}

	// Pointer-valued fields and elements use the store of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; };"
		"void F(R *r, int *q) { r->ptr = q; }",
		"     1: store32_ind -8, 4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; };"
		"void F(R *r, int *q) { r->ptr = q; }",
		"     1: store64_ind -8, 8\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int **f, int *a, int i) { f[i] = a; }",
		"store32_indx -8, 4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int **f, int *a, int i) { f[i] = a; }",
		"store64_indx -8, 8\n",
		Bond::POINTER_64BIT);

	// A uint index on 64-bit pointers is zero extended with ptroffl, so it isn't fused.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"void F(int *a, uint i, int v) { a[i] = v; }",
		"store32_indx -8, 4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
		"void F(int *a, uint i, int v) { a[i] = v; }",
		"store32_",
		Bond::POINTER_64BIT);
}


// A 32-bit or 64-bit value at a nonzero constant offset that fits in 16 bits is loaded with a
// single load32_o or load64_o. Other sizes, a zero offset and larger offsets keep ptradd and a
// plain load. The addresses here are computed by ptroffi, lea_g or a load, because a pointer
// pushed from the frame is loaded through with load32_ind or load64_ind instead (see
// FusedFrameLoads).
DEFINE_TEST(OffsetLoads)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Fields through a computed pointer, through a loaded pointer, of a global and of a nested
		// struct.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; };"
			"int F(S *p, int i) { return (p + i)->b; }",
			"     2: ptroffi     8\n"
			"     5: load32_o    4\n"
			"     8: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; float b; S *n; };"
			"float F(S *p) { return p->n->b; }",
			"     5: load32_o    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; long b; };"
			"const S g = { 1, 2l };"
			"long F() { return g.b; }",
			"     0: lea_g       g\n"
			"     3: load64_o    8\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct In { int x; double d; };"
			"struct Out { int a; In in; };"
			"double F(Out *p, int i) { return (p + i)->in.d; }",
			"     5: load64_o    16\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { uint a; ulong b; uint c; };"
			"ulong F(S *p, int i) { return (p + i)->b + (p + i)->c; }",
			"load32_o    16\n",
			pointerSize);

		// Constant subscripts, including negative ones.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p, int i) { return (p + i)[3] + (p + i)[-2]; }",
			"     5: load32_o    12\n"
			"     8: push",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p, int i) { return (p + i)[3] + (p + i)[-2]; }",
			"load32_o    -8\n",
			pointerSize);

		// The 16-bit boundaries.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p, int i) { return (p + i)[8191] + (p + i)[-8192]; }",
			"load32_o    32764\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p, int i) { return (p + i)[8191] + (p + i)[-8192]; }",
			"load32_o    -32768\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int *p, int i) { return (p + i)[8192] + (p + i)[-8193]; }",
			"load32_o",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32768] pad; int x; };"
			"int F(Big *b, int i) { return (b + i)->x; }",
			"load32_o",
			pointerSize);

		// A zero offset uses a plain load.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; S *n; };"
			"int F(S *p) { return p->n->a; }",
			"     5: load32      \n",
			pointerSize);

		// Small types keep ptradd.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; char b; uchar c; short d; ushort e; bool f; };"
			"int F(S *p) { return p->b + p->c + p->d + p->e + (p->f ? 1 : 0); }",
			"load32_o",
			pointerSize);

		// Compound assignment and increment duplicate the base address, then load and store at the
		// offset (see OffsetStores).
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"void F(S *p) { p->b += 3; ++p->c; p->b = 7; }",
			"ptradd",
			pointerSize);
	}

	// Pointer-valued fields use the load of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *p; };"
		"int *F(S *s, int i) { return (s + i)->p; }",
		"     5: load32_o    4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *p; };"
		"int *F(S *s, int i) { return (s + i)->p; }",
		"     5: load64_o    8\n",
		Bond::POINTER_64BIT);

	// Following a linked list through a pointer that is not in the frame.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct Node { int v; Node *next; };"
		"Node *F(Node *n) { return n->next->next; }",
		"     5: load64_o    8\n",
		Bond::POINTER_64BIT);
}


// A 32-bit or 64-bit value at a 16-bit constant offset, including 0, from a pointer that was just
// pushed from the frame is loaded with a single load32_ind or load64_ind, which reads the pointer
// and then the value. A label between the push and the load, an address that is reused, narrow and
// struct values, large offsets and far frame offsets keep the separate instructions.
DEFINE_TEST(FusedFrameLoads)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Fields through a parameter, '*p', and constant subscripts, including 0 and negative ones.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; };"
			"int F(S *p) { return p->b; }",
			"     0: load32_ind  -8, 4\n"
			"     5: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p) { return *p + p[0] + p[3] + p[-2]; }",
			"     0: load32_ind  -8, 0\n"
			"     5: load32_ind  -8, 0\n"
			"    10: addi        \n"
			"    11: load32_ind  -8, 12\n"
			"    16: addi        \n"
			"    17: load32_ind  -8, -8\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct T { int a; int b; long c; };"
			"long F(T *p) { return p->c; }",
			"     0: load64_ind  -8, 8\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"double F(int a, double *p) { return p[1]; }",
			"     0: load64_ind  -16, 8\n",
			pointerSize);

		// Implicit and explicit 'this'.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; float b; float Get() const { return b; } };",
			"     0: load32_ind  -8, 4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; float b; float Get() const { return this->b; } };",
			"     0: load32_ind  -8, 4\n",
			pointerSize);

		// A pointer local beyond the shortcut pushes.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int a, int b, int c, int d, int *p) { int x = 0; int y = 0; int z = 0; int w = 0; int *q = p; return x + y + z + w + q[1]; }",
			"    21: load32_ind  32, 4\n",
			pointerSize);

		// Only the first hop of a chain reads its pointer from the frame.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; float b; S *n; };"
			"float F(S *p) { return p->n->b; }",
			"     5: load32_o    4\n",
			pointerSize);

		// The 16-bit boundaries.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p) { return p[8191] + p[-8192]; }",
			"     0: load32_ind  -8, 32764\n"
			"     5: load32_ind  -8, -32768\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int *p) { return p[8192] + p[-8193]; }",
			"load32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32768] pad; int x; };"
			"int F(Big *b) { return b->x; }",
			"load32_ind",
			pointerSize);

		// A label between the push and the load: both arms of the conditional push their pointer, and
		// the load follows the label where they meet.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(bool c, int *p, int *q) { return (c ? p : q)[1]; }",
			"    11: load32_o    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(bool c, int *p, int *q) { return (c ? p : q)[1]; }",
			"load32_ind",
			pointerSize);

		// Increments and stores through the pointer read it themselves (inci_ind, incl_ind and
		// store32_ind), so nothing is loaded.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"void F(S *p) { p->b += 3; ++p->c; p->b = 7; }",
			"load32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"void F(S *p) { p->b += 3; ++p->c; p->b = 7; }",
			"load64_ind",
			pointerSize);

		// Narrow and struct values.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; char b; uchar c; short d; ushort e; bool f; };"
			"int F(S *p) { return p->b + p->c + p->d + p->e + (p->f ? 1 : 0); }",
			"load32_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"S F(S *p) { return *p; }",
			"load64_ind",
			pointerSize);

		// A pointer local beyond the 16-bit frame offset range is read with ext lea_fp.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int a, int *p) { char[40000] pad = {}; int *q = p; return q[1]; }",
			"    11: ext         lea_fp 40000\n"
			"    14: load",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int a, int *p) { char[40000] pad = {}; int *q = p; return q[1]; }",
			"load32_ind",
			pointerSize);
	}

	// Pointer-valued fields use the load of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *p; };"
		"int *F(S *s) { return s->p; }",
		"     0: load32_ind  -8, 4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct S { int a; int *p; };"
		"int *F(S *s) { return s->p; }",
		"     0: load64_ind  -8, 8\n",
		Bond::POINTER_64BIT);

	// Following a linked list.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct Node { int v; Node *next; };"
		"int F(Node *n) { int s = 0; while (n != null) { s += n->v; n = n->next; } return s; }",
		"     6: load32_ind  -8, 0\n"
		"    11: addi        \n"
		"    12: pop32_l0    \n"
		"    13: load64_ind  -8, 8\n"
		"    18: pop64       -8\n",
		Bond::POINTER_64BIT);
}


// '++', '--', '+= c' and '-= c' on a 32-bit or 64-bit integer or pointer at a 16-bit offset from a
// pointer in the frame compile to a single inci_ind or incl_ind, when c fits in a char (for a
// pointer, c times the element size). A value that is used is loaded with load32_ind or load64_ind,
// before the increment for a postfix operator and after it otherwise.
DEFINE_TEST(IncrementThroughPointer)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Every operator on int and long fields through a parameter.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"void F(S *p) { ++p->b; --p->c; p->b += 3; p->c -= 5; p->b++; p->c--; }",
			"     0: inci_ind    -8, 4, 1\n"
			"     6: incl_ind    -8, 8, -1\n"
			"    12: inci_ind    -8, 4, 3\n"
			"    18: incl_ind    -8, 8, -5\n"
			"    24: inci_ind    -8, 4, 1\n"
			"    30: incl_ind    -8, 8, -1\n"
			"    36: return      \n",
			pointerSize);

		// Unsigned fields.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct U { uint u; ulong ul; };"
			"void F(U *p) { p->u += 2u; p->ul -= 1ul; }",
			"     0: inci_ind    -8, 0, 2\n"
			"     6: incl_ind    -8, 8, -1\n",
			pointerSize);

		// Implicit and explicit 'this'.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int n; void Inc() { ++n; this->n += 2; } };",
			"     0: inci_ind    -8, 4, 1\n"
			"     6: inci_ind    -8, 4, 2\n",
			pointerSize);

		// A pointer local, dereferenced and with a constant subscript.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int *p) { int *q = p; ++*q; q[2] -= 7; }",
			"inci_ind    0, 0, 1\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(int *p) { int *q = p; ++*q; q[2] -= 7; }",
			"inci_ind    0, 8, -7\n",
			pointerSize);

		// The char boundaries of the delta.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; };"
			"void F(S *p) { p->b += 127; p->b -= 128; }",
			"     0: inci_ind    -8, 4, 127\n"
			"     6: inci_ind    -8, 4, -128\n",
			pointerSize);

		// Values that are used.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"int F(S *p) { return ++p->b; }",
			"     0: inci_ind    -8, 4, 1\n"
			"     6: load32_ind  -8, 4\n"
			"    11: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"long F(S *p) { return p->c--; }",
			"     0: load64_ind  -8, 8\n"
			"     5: incl_ind    -8, 8, -1\n"
			"    11: return64    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; long c; };"
			"int F(S *p) { return p->b += 3; }",
			"     0: inci_ind    -8, 4, 3\n"
			"     6: load32_ind  -8, 4\n"
			"    11: return32    \n",
			pointerSize);

		// Narrow, float and double fields keep the general code.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct N { char c; short s; float f; double d; };"
			"void F(N *p) { ++p->c; p->s += 1; ++p->f; p->d -= 1.0; }",
			"inci_ind",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct N { char c; short s; float f; double d; };"
			"void F(N *p) { ++p->c; p->s += 1; ++p->f; p->d -= 1.0; }",
			"incl_ind",
			pointerSize);

		// A delta out of char range, a variable delta and another operator.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"void F(S *p, int v) { p->b += 128; p->b -= 129; p->b += v; p->b *= 2; }",
			"inci_ind",
			pointerSize);

		// A field beyond the 16-bit offset range.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct Big { char[32768] pad; int x; };"
			"void F(Big *b) { ++b->x; }",
			"inci_ind",
			pointerSize);

		// A pointer local beyond the 16-bit frame offset range.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"void F(int a, int *p) { char[40000] pad = {}; int *q = p; ++*q; }",
			"inci_ind",
			pointerSize);

		// A label between the push and the increment: the arms of the conditional meet there.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"void F(bool c, S *p, S *q) { ++(c ? p : q)->b; }",
			"inci_ind",
			pointerSize);

		// A pointer that is loaded rather than pushed from the frame.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; S *n; };"
			"void F(S *p) { ++p->n->b; }",
			"inci_ind",
			pointerSize);
	}

	// Pointer fields advance by the element size, which must fit in a char.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; };"
		"void F(R *r) { ++r->ptr; r->ptr -= 3; }",
		"     0: inci_ind    -8, 4, 4\n"
		"     6: inci_ind    -8, 4, -12\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; };"
		"void F(R *r) { ++r->ptr; r->ptr -= 3; }",
		"     0: incl_ind    -8, 8, 4\n"
		"     6: incl_ind    -8, 8, -12\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; int *ptr; };"
		"int *F(R *r) { return r->ptr++; }",
		"     0: load64_ind  -8, 8\n"
		"     5: incl_ind    -8, 8, 4\n"
		"    11: return64    \n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct R { int a; long *ptr; };"
		"void F(R *r) { r->ptr += 15; }",
		"     0: incl_ind    -8, 8, 120\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
		"struct R { int a; long *ptr; };"
		"void F(R *r) { r->ptr += 16; }",
		"incl_ind",
		Bond::POINTER_64BIT);
}


// A 32-bit, 64-bit or char array element at an int index, at offset 0 from the address that ptroffi
// computes, is loaded with a single load32_x, load64_x or loadc_x, which computes the address and
// loads the value. The index is pushed below the base. A nonzero offset, a long index, a reused
// address, uchar, bool, short and struct values keep ptroffi. The bases here are loaded from a
// struct, because a pointer pushed from the frame is indexed with load32_indx, load64_indx or
// loadc_indx instead (see BaseOnTopIndexing).
DEFINE_TEST(IndexedLoads)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { int *a; };"
			"int F(H *h, int i) { return h->a[i]; }",
			"     0: push32_p1   \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { int *a; };"
			"int F(H *h, int i) { return h->a[i]; }",
			"     6: load32_x    4\n"
			"     9: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { float *a; };"
			"float F(H *h, int i) { return h->a[i]; }",
			"     6: load32_x    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { long *a; };"
			"long F(H *h, int i) { return h->a[i]; }",
			"     6: load64_x    8\n",
			pointerSize);

		// Negative and computed indices.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { double *a; };"
			"double F(H *h, int i) { return h->a[-i]; }",
			"     1: negi        \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { double *a; };"
			"double F(H *h, int i) { return h->a[-i]; }",
			"     7: load64_x    8\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { int *a; };"
			"int F(H *h, int j) { return h->a[j + 1]; }",
			"     2: addi        \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { int *a; };"
			"int F(H *h, int j) { return h->a[j + 1]; }",
			"     8: load32_x    4\n",
			pointerSize);

		// The scale is the element size: the first member of a struct element.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; }; struct H { S *s; };"
			"int F(H *h, int i) { return h->s[i].a; }",
			"     6: load32_x    8\n",
			pointerSize);

		// A member at a nonzero offset uses load32_o after ptroffi.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct S { int a; int b; }; struct H { S *s; };"
			"int F(H *h, int i) { return h->s[i].b; }",
			"     6: ptroffi     8\n"
			"     9: load32_o    4\n",
			pointerSize);

		// A long index uses ptroffl.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { int *a; };"
			"int F(H *h, long i) { return h->a[i]; }",
			"     6: ptroffl     4\n"
			"     9: load32      \n",
			pointerSize);

		// The rhs a[i + 1] is evaluated first, then the store computes the address of a[i] (see
		// ValueFirstStores). Compound assignment and increments reuse the address, so they keep
		// ptroffi.
		const char *const REUSED =
			"struct H { int *a; };"
			"void F(H *h, int i) { h->a[i] = h->a[i + 1]; h->a[i] += 2; ++h->a[i]; }";
		ASSERT_DISASSEMBLY_CONTAINS_P(REUSED, "     2: addi        \n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(REUSED, "     8: load32_x    4\n    11: push32_p1   \n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(REUSED, "    17: store32_x   4\n    20: push32_p1   \n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(REUSED, "    26: ptroffi     4\n    29: dup         \n    30: load32      \n", pointerSize);

		// Narrow and struct values. A char is loaded with loadc_x, while uchar and bool keep ptroffi
		// and loaduc.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { char *a; };"
			"char F(H *h, int i) { return h->a[i]; }",
			"     6: loadc_x     1\n"
			"     9: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"struct H { uchar *a; };"
			"uchar F(H *h, int i) { return h->a[i]; }",
			"     6: ptroffi     1\n"
			"     9: loaduc      \n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; }; struct H { S *s; };"
			"S F(H *h, int i) { return h->s[i]; }",
			"load32_x",
			pointerSize);
	}

	// Pointer elements use the load of the pointer's width.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct H { int **a; };"
		"int *F(H *h, int i) { return h->a[i]; }",
		"     6: load32_x    4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct H { int **a; };"
		"int *F(H *h, int i) { return h->a[i]; }",
		"     6: load64_x    8\n",
		Bond::POINTER_64BIT);

	// A uint index on 64-bit pointers must be zero extended, so it uses ptroffl.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct H { int *a; };"
		"int F(H *h, uint i) { return h->a[i]; }",
		"     6: load32_x    4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"struct H { int *a; };"
		"int F(H *h, uint i) { return h->a[i]; }",
		"     1: uitoul      \n"
		"     2: load64_ind  -8, 0\n"
		"     7: ptroffl     4\n"
		"    10: load32      \n",
		Bond::POINTER_64BIT);
}


// ptroffi takes its index below the base, so an indexed access evaluates the index first and the
// base last, right before the access. A 32-bit, 64-bit or char element at offset 0 through a pointer
// just pushed from the frame is loaded with load32_indx, load64_indx or loadc_indx, and a 32-bit,
// 64-bit or byte one is stored with store32_indx, store64_indx or storec_indx. A subscript evaluates
// its base first when evaluating the index first could be observed, and then swaps the base above
// the index.
DEFINE_TEST(BaseOnTopIndexing)
{
	const Bond::PointerSize POINTER_SIZES[] = { Bond::POINTER_32BIT, Bond::POINTER_64BIT };
	for (const Bond::PointerSize pointerSize: POINTER_SIZES)
	{
		// Through a parameter, a pointer local, and 'this'.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *a, int i) { return a[i]; }",
			"     0: push32_p1   \n"
			"     1: load32_indx -8, 4\n"
			"     6: return32    \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"long F(int x, long *a, int i) { long *b = a; return b[i]; }",
			"     2: push32_p2   \n"
			"     3: load64_indx 0, 8\n",
			pointerSize);

		const char *const THIS_ARRAYS =
			"struct M"
			"{"
			"  int Get(int i) { return mStack[i] + mVars[i]; }"
			"  void Set(int i, int v) { mVars[i] = v; this->mStack[i] = v; }"
			"  int[64] mStack; int[16] mVars;"
			"};";
		ASSERT_DISASSEMBLY_CONTAINS_P(THIS_ARRAYS, "     0: push32_p1   \n     1: load32_indx -8, 4\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(THIS_ARRAYS, "     8: ptradd      256\n    11: load32_x    4\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(THIS_ARRAYS, "    10: push32_p1   \n    11: store32_indx -8, 4\n", pointerSize);

		// Stores and loads of doubles, and computed indices.
		const char *const DOUBLES = "double F(double *a, int i, double v) { a[i] = v; return a[i + 1]; }";
		ASSERT_DISASSEMBLY_CONTAINS_P(
			DOUBLES,
			"     0: push64_p2   \n"
			"     1: push32_p1   \n"
			"     2: store64_indx -8, 8\n"
			"     7: push32_p1   \n"
			"     8: consti_1    \n"
			"     9: addi        \n"
			"    10: load64_indx -8, 8\n",
			pointerSize);

		// Bytes. Every byte type is stored with storec_indx, since truncation doesn't depend on the
		// sign, but char is the only narrow type with an indexed load, since loadc sign-extends.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"char F(char *a, int i) { return a[i]; }",
			"     1: loadc_indx  -8, 1\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(char *a, int i, char v) { a[i] = v; }",
			"     0: pushc       -24\n"
			"     3: push32_p1   \n"
			"     4: storec_indx -8, 1\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"void F(uchar *a, int i, uchar v) { a[i] = v; }",
			"     4: storec_indx -8, 1\n",
			pointerSize);

		// A char in a frame array or through the arms of a conditional is loaded with loadc_x.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"char F(int i) { char[8] a = {}; return a[i]; }",
			"     6: push32_p0   \n"
			"     7: lea_fp      0\n"
			"    10: loadc_x     1\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"char F(bool c, char *p, char *q, int i) { return (c ? p : q)[i]; }",
			"    12: loadc_x     1\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"uchar F(uchar *a, int i) { return a[i]; }",
			"     2: ptroffi     1\n"
			"     5: loaduc      \n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"bool F(bool *a, int i) { return a[i]; }",
			"     2: ptroffi     1\n"
			"     5: loaduc      \n",
			pointerSize);

		// Struct elements: the member at offset 0 fuses, others use ptroffi and an offset access.
		const char *const STRUCTS =
			"struct S { int a; int b; };"
			"int F(S *s, int i) { s[i].a = 1; return s[i].a + s[i].b; }";
		ASSERT_DISASSEMBLY_CONTAINS_P(STRUCTS, "     2: store32_indx -8, 8\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(STRUCTS, "     8: load32_indx -8, 8\n", pointerSize);
		ASSERT_DISASSEMBLY_CONTAINS_P(STRUCTS, "    15: ptroffi     8\n    18: load32_o    4\n", pointerSize);

		// Pointer arithmetic, whose operand order is unspecified, always evaluates the offset first.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *p, int i) { return *(p + i) + *(i + p) + *(p - i); }",
			"     1: load32_indx -8, 4\n"
			"     6: push32_p1   \n"
			"     7: load32_indx -8, 4\n"
			"    12: addi        \n"
			"    13: push32_p1   \n"
			"    14: load32_indx -8, -4\n",
			pointerSize);

		// Shapes that don't fuse with the push of the pointer: arms that meet before the access, a
		// far pointer local, a long index, a reused address, a struct value and a large element.
		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(bool c, int *p, int *q, int i) { return (c ? p : q)[i]; }",
			"_indx",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(bool c, int *p, int *q, int i) { return (c ? p : q)[i]; }",
			"    12: load32_x    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int a, int *p, int i) { char[40000] pad = {}; int *q = p; return q[i]; }",
			"    11: push32_p2   \n"
			"    12: ext         lea_fp 40000\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int a, int *p, int i) { char[40000] pad = {}; int *q = p; return q[i]; }",
			"    16: load32_x    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int *a, long i) { return a[i]; }",
			"_indx",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"int F(int *a, int i) { a[i] += 2; return ++a[i]; }",
			"_indx",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int *a, int i) { a[i] += 2; return ++a[i]; }",
			"     2: ptroffi     4\n"
			"     5: dup         \n",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct S { int a; int b; };"
			"S F(S *a, int i) { return a[i]; }",
			"_indx",
			pointerSize);

		ASSERT_DISASSEMBLY_NOT_CONTAINS_P(
			"struct B { int[40000] pad; };"
			"int F(B *b, int i) { return b[i].pad[0]; }",
			"ptroff",
			pointerSize);

		// Arrays at a fixed address are read after an index with side effects, without a swap.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int i) { int[4] a = {}; return a[i++]; }",
			"     6: push32_p0   \n"
			"     7: inci        -8, 1\n"
			"    11: lea_fp      0\n"
			"    14: load32_x    4\n",
			pointerSize);

		ASSERT_DISASSEMBLY_CONTAINS_P(
			"const int[4] g = { 1, 2, 3, 4 };"
			"int F(int i) { return g[i++]; }",
			"     0: push32_p0   \n"
			"     1: inci        -8, 1\n"
			"     5: lea_g       g\n"
			"     8: load32_x    4\n",
			pointerSize);

		// Nested arrays: the inner index is pushed first.
		ASSERT_DISASSEMBLY_CONTAINS_P(
			"int F(int i, int j) { int[3][4] m = {}; return m[i][j]; }",
			"     6: push32_p1   \n"
			"     7: push32_p0   \n"
			"     8: lea_fp      0\n"
			"    11: ptroffi     16\n"
			"    14: load32_x    4\n",
			pointerSize);
	}

	// A pointer in the frame is read before an index with side effects, which could change it, and
	// swapped above it. This includes a call that could write through the pointer's address.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int G(int *i) { ++*i; return 0; }"
		"int F(int *a, int i) { return a[i++] + a[G(&i)]; }",
		"     0: push32_p0   \n"
		"     1: push32_p1   \n"
		"     2: inci        -16, 1\n"
		"     6: swap        \n"
		"     7: load32_x    4\n"
		"    10: push32_p0   \n"
		"    11: lea_fp      -16\n"
		"    14: invoke      G\n"
		"    17: swap        \n"
		"    18: load32_x    4\n",
		Bond::POINTER_32BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int G(int **pp) { return 1; }"
		"int F(int *p) { return p[G(&p)]; }",
		"     0: push64_p0   \n"
		"     1: lea_fp      -8\n"
		"     4: invoke      G\n"
		"     7: swap        \n"
		"     8: load32_x    4\n",
		Bond::POINTER_64BIT);

	// A pointer compound assignment evaluates its offset first and needs no swap.
	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int *F(int *p, int i) { p += i; return p - i; }",
		"     0: push32_p1   \n"
		"     1: push64_p0   \n"
		"     2: ptroffi     4\n"
		"     5: pop64       -8\n"
		"     8: push32_p1   \n"
		"     9: push64_p0   \n"
		"    10: ptroffi     -4\n",
		Bond::POINTER_64BIT);

	ASSERT_DISASSEMBLY_CONTAINS_P(
		"int F(int *a, int i) { return a[i]; }",
		"     1: load32_indx -8, 4\n",
		Bond::POINTER_64BIT);
}


DEFINE_TEST(FarFrameOffsets)
{
	// A local beyond the int16 frame offset range is read with an ext lea_fp and a load. Stores take
	// their address on top of the value, so a write is the value, an ext lea_fp and a store, with no
	// swap.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a) { char[40000] pad = {}; int x = a; return x; }",
		"     6: push32_p0   \n"
		"     7: ext         lea_fp 40000\n"
		"    10: store32     \n"
		"    11: ext         lea_fp 40000\n"
		"    14: load32      \n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a) { char[40000] pad = {}; int x = 0; x = a; return x; }",
		"    11: push32_p0   \n"
		"    12: ext         lea_fp 40000\n"
		"    15: store32     \n");

	// Compound assignment computes the address again for the store instead of copying it.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a) { char[40000] pad = {}; int x = 0; x += a; return x; }",
		"    11: ext         lea_fp 40000\n"
		"    14: load32      \n"
		"    15: push32_p0   \n"
		"    16: addi        \n"
		"    17: ext         lea_fp 40000\n"
		"    20: store32     \n");

	// In value context, the value is copied with dup before the address is pushed.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F(int a) { char[40000] pad = {}; int x = 0; return x = a; }",
		"    11: push32_p0   \n"
		"    12: dup         \n"
		"    13: ext         lea_fp 40000\n"
		"    16: store32     \n");

	// Struct members, increments and pointers.
	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct S { int a; long b; };"
		"long F(int a) { char[40000] pad = {}; S s = { a, 2l }; s.a = s.a + 5; s.b += 7l; s.a++; --s.b; return s.b; }",
		"swap");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"int F(int *q) { char[40000] pad = {}; int *p = q; p++; --p; p += 3; p = p - 1; return *p; }",
		"swap");

	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"char F(char c, short s) { char[40000] pad = {}; char x = c; short y = s; x += c; y = cast<short>(y * s); ++x; y--; return cast<char>(x + y); }",
		"swap");

	// A parameter beyond the int16 range, after a large struct passed by value.
	ASSERT_DISASSEMBLY_NOT_CONTAINS(
		"struct Huge { char[40000] pad; };"
		"int F(Huge h, int x) { x = x + 1000; x += 2; ++x; return x; }",
		"swap");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Huge { char[40000] pad; };"
		"int F(Huge h, int x) { x = x + 1000; x += 2; ++x; return x; }",
		"ext         lea_fp");
}


DEFINE_TEST(FarBranches)
{
	// Every kind of branch whose offset doesn't fit in 16 bits is an ext instruction, whose table
	// entry holds the short branch and its 32-bit offset. The source is generated, since each of
	// its functions has more than 32 KB of code.
	Bond::DefaultAllocator allocator;
	{
		TestFramework::SourceBuffer source((TestFramework::SourceBuffer::allocator_type(&allocator)));
		TestFramework::GenerateFarBranchSource(source);

		const char *const farBranches[] =
		{
			"ext         ifzi ",
			"ext         ifnzi ",
			"ext         ifzl ",
			"ext         ifnzl ",
			"ext         ifeqi ",
			"ext         ifnei ",
			"ext         iflti ",
			"ext         ifgei ",
			"ext         ifgti ",
			"ext         iflei ",
			"ext         brz ",
			"ext         brnz ",
			"ext         nbrz ",
			"ext         nbrnz ",
			"ext         goto ",
			// Backward branches of FarWhile, FarBreak and FarDo.
			"ext         iflti -",
			"ext         goto -",
			"ext         ifnzi -",
		};
		const size_t numFarBranches = sizeof(farBranches) / sizeof(*farBranches);

		// The disassembler validates the CBO first, which rejects a short branch whose target is out
		// of range.
		AssertDisassemblyTexts(__FILE__, __LINE__, source.data(), farBranches, numFarBranches, true, Bond::POINTER_32BIT);
		AssertDisassemblyTexts(__FILE__, __LINE__, source.data(), farBranches, numFarBranches, true, Bond::POINTER_64BIT);
	}
}


DEFINE_TEST(FarMemSizes)
{
	// loadmem, memcopy, memzero and returnmem encode the size as a ushort. A larger size is an ext
	// instruction whose table entry holds the 32-bit size.
	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Big { char[65540] b; };"
		"void F(Big *a, Big *b) { *a = *b; }",
		"ext         memcopy 65540\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Big { char[65540] b; };"
		"int G(Big b) { return b.b[0]; }"
		"int F(Big *p) { return G(*p); }",
		"ext         loadmem 65540\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"struct Big { char[65540] b; };"
		"Big F(Big *p) { return *p; }",
		"ext         returnmem 65540\n");

	ASSERT_DISASSEMBLY_CONTAINS(
		"int F() { char[65536] a = {}; return a[0]; }",
		"ext         memzero 65536\n");

	// The largest size that fits in the short form.
	ASSERT_DISASSEMBLY_CONTAINS(
		"int F() { char[65535] a = {}; return a[0]; }",
		"memzero     65535\n");
}


// The source line of each entry in a line number table precedes the entry's first instruction.
DEFINE_TEST(LineNumbers)
{
	const char *const source =
		"native { int G(); }\n"
		"int F(int a)\n"
		"{\n"
		"	if (a > 1)\n"
		"		return G() +\n"
		"			G();\n"
		"	return 1;\n"
		"}\n"
		"void H(int *p)\n"
		"{\n"
		"	*p = 2;\n"
		"\n"
		"}\n";
	const char *const lines[] =
	{
		// The function entry follows the header directly.
		"	code size: 15\n"
		"        ; Disassembler(4)\n"
		"     0: push32_p0   \n"
		"     1: consti_1    \n"
		"     2: iflei       8 (13)\n"
		"        ; Disassembler(5)\n"
		"     5: invoke      G\n"
		"        ; Disassembler(6)\n"
		"     8: invoke      G\n"
		"        ; Disassembler(5)\n"
		"    11: addi        \n"
		"    12: return32    \n"
		"        ; Disassembler(7)\n"
		"    13: consti_1    \n"
		"    14: return32    \n",
		// The implicit return is on the line of the closing brace.
		"        ; Disassembler(13)\n",
	};
	const size_t numLines = sizeof(lines) / sizeof(*lines);
	AssertDisassemblyTexts(__FILE__, __LINE__, source, lines, numLines, true, Bond::POINTER_32BIT, true);
	AssertDisassemblyTexts(__FILE__, __LINE__, source, lines, numLines, true, Bond::POINTER_64BIT, true);

	const char *const marker = "Disassembler(";
	AssertDisassemblyTexts(__FILE__, __LINE__, source, &marker, 1, false, Bond::BOND_NATIVE_POINTER_SIZE);

	// A native function has no code, so it has no line numbers either.
	AssertDisassemblyTexts(__FILE__, __LINE__, "native { int G(); }", &marker, 1, false, Bond::BOND_NATIVE_POINTER_SIZE, true);
}


#define TEST_ITEMS                              \
  TEST_ITEM(ShortUtf8String)                    \
  TEST_ITEM(AbbreviatedUtf8String)              \
  TEST_ITEM(EscapedString)                      \
  TEST_ITEM(LoadMemExactSize)                   \
  TEST_ITEM(LoadMemStackSize)                   \
  TEST_ITEM(LoopInversion)                      \
  TEST_ITEM(ConstantLoopConditions)             \
  TEST_ITEM(ConditionalBreakAndContinue)        \
  TEST_ITEM(TailBreakLoops)                     \
  TEST_ITEM(AssignmentIncrement)                \
  TEST_ITEM(IncrementFrameLocations)            \
  TEST_ITEM(GotoToReturn)                       \
  TEST_ITEM(DeadJumpElimination)                \
  TEST_ITEM(TruthTestAgainstZero)               \
  TEST_ITEM(WideTruthTest)                      \
  TEST_ITEM(FusedCompareBranch)                 \
  TEST_ITEM(ReturnValueElision)                 \
  TEST_ITEM(PointerAddConstant)                 \
  TEST_ITEM(OffsetLoads)                        \
  TEST_ITEM(OffsetStores)                       \
  TEST_ITEM(ValueFirstStores)                   \
  TEST_ITEM(FusedFrameLoads)                    \
  TEST_ITEM(IncrementThroughPointer)            \
  TEST_ITEM(IndexedLoads)                       \
  TEST_ITEM(BaseOnTopIndexing)                  \
  TEST_ITEM(FarFrameOffsets)                    \
  TEST_ITEM(FarBranches)                        \
  TEST_ITEM(FarMemSizes)                        \
  TEST_ITEM(LineNumbers)                        \

RUN_TESTS(Disassembler, TEST_ITEMS)
