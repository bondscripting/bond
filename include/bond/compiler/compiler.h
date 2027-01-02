#ifndef BOND_COMPILER_COMPILER_H
#define BOND_COMPILER_COMPILER_H

#include "bond/conf.h"
#include "bond/compiler/compilererror.h"
#include "bond/compiler/frontend.h"
#include "bond/compiler/lexer.h"
#include "bond/compiler/parser.h"
#include "bond/compiler/semanticanalyzer.h"
#include "bond/io/memorystreamfactory.h"
#include "bond/io/stdiostreamfactory.h"
#include "bond/io/streamfactory.h"
#include "bond/stl/list.h"
#include "bond/stl/stringview.h"
#include "bond/stl/vector.h"
#include "bond/types/types.h"

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

/// \brief Compiles Bond source code, from files or from memory, to a CBO.
///
/// A Compiler owns and connects all of the parts of the Bond compiler, from the Lexer to the
/// CodeGenerator. Tools that need the parse trees, e.g. to generate native bindings with a
/// NativeBindingGenerator, must use the parts directly instead.
///
/// \code
/// Bond::Compiler compiler(allocator);
/// compiler.AddFile("game.bond");
/// Bond::Vector<uint8_t> cbo((Bond::Vector<uint8_t>::allocator_type(&allocator)));
/// if (!compiler.Compile(cbo))
/// {
///     compiler.GetErrors().Print(errorStream);
/// }
/// \endcode
///
/// The code of all of the added sources and files is compiled into one CBO. Included files only
/// provide declarations. To open a file, whether it was added or included, the Compiler looks for its
/// name in the following places. Includes are first looked up relative to the directory of the
/// including file, as described in FrontEnd.
/// - The sources added with AddSource().
/// - The include files of the Bond Standard Library, such as "io.bond", which are built into the
///   Bond library.
/// - The StreamFactory set with SetStreamFactory(). If there is none, the working directory followed by
///   the directories added with AddIncludePath().
///
/// All of the memory used by the Compiler is allocated from the Allocator given to its constructor,
/// and is freed when the Compiler is destroyed. The exceptions are the generated CBO, which belongs to
/// the caller, the streams created by the application's StreamFactory, and the buffers that the C
/// library allocates for the files that it opens. The latter are avoided by only compiling sources from
/// memory or by setting a StreamFactory.
///
/// None of the strings passed to the Compiler are copied, so they must outlive it.
///
/// \sa CodeGenerator, CompilerErrorBuffer, CboLoader, FrontEnd
/// \ingroup compiler
class BOND_API Compiler
{
public:
	/// \brief Constructs a Compiler object.
	/// \param allocator The allocator from which all of the Compiler's memory is allocated. It must
	///        outlive the Compiler. The Compiler reports that the allocator is out of memory by letting
	///        the std::bad_alloc exception propagate to the caller.
	explicit Compiler(Allocator &allocator);

	/// \brief Destroys a Compiler object, along with the errors returned by GetErrors().
	~Compiler();

	Compiler(const Compiler &other) = delete;
	Compiler &operator=(const Compiler &other) = delete;

	/// \brief Adds source code in memory to the code to be compiled.
	///
	/// Throws a Bond::Exception if a source with the same normalized name was already added.
	/// \param name The name by which other sources and files can include the source. It also identifies
	///        the source in error messages and debug information. It doesn't have to be the name of an
	///        existing file.
	/// \param text The source code, encoded in UTF-8.
	void AddSource(const char *name, const StringView &text);

	/// \brief Adds a file to the code to be compiled. A file that is added more than once is compiled
	/// once.
	/// \param fileName The name of the file. A file that can't be opened is reported as a compiler error.
	void AddFile(const char *fileName);

	/// \brief Adds a directory to those in which files are looked up. Directories are searched in the
	/// order in which they are added. They are not used if a StreamFactory is set.
	/// \param path The path of the directory.
	void AddIncludePath(const char *path);

	/// \brief Sets the factory that opens the files that are neither added sources nor part of the Bond
	/// Standard Library, instead of opening them on disk.
	/// \param streamFactory The factory, which must outlive the Compiler, or null to open files on disk.
	///        It should return a null handle for a file that doesn't exist.
	void SetStreamFactory(StreamFactory *streamFactory);

	/// \brief Sets the pointer size of the virtual machine that will execute the CBO. It is the pointer
	/// size of the Compiler itself by default.
	/// \param pointerSize The pointer size.
	void SetPointerSize(PointerSize pointerSize);

	/// \brief Sets whether the CBO contains line number tables, which is off by default.
	/// \param emitDebugInfo Whether to emit debug information.
	/// \sa CodeGenerator::SetEmitDebugInfo
	void SetEmitDebugInfo(bool emitDebugInfo) { mEmitDebugInfo = emitDebugInfo; }

	/// \brief Sets whether warnings are turned into errors, which is off by default.
	/// \param warningsAsErrors Whether to turn warnings into errors.
	void SetWarningsAsErrors(bool warningsAsErrors) { mErrorBuffer.SetWarningsAsErrors(warningsAsErrors); }

	/// \brief Compiles the added sources and files, and writes the CBO to a stream.
	///
	/// Call one of the Compile() functions only once. Calling them again, or without having added any
	/// sources or files, throws a Bond::Exception. To compile the same code again, use a new Compiler.
	/// \param cboStream The stream to which the CBO is written. It must support changing its position.
	///        If compilation fails, its contents are incomplete.
	/// \returns Whether compilation succeeded. If not, GetErrors() contains at least one error.
	bool Compile(OutputStream &cboStream);

	/// \brief Compiles the added sources and files, and stores the CBO in a Vector.
	///
	/// Call one of the Compile() functions only once. Calling them again, or without having added any
	/// sources or files, throws a Bond::Exception. To compile the same code again, use a new Compiler.
	/// \param cbo The Vector that receives the CBO, which replaces its contents. Its memory comes from its
	///        own allocator, which can differ from the Compiler's. It is left empty if compilation fails.
	/// \returns Whether compilation succeeded. If not, GetErrors() contains at least one error.
	bool Compile(Vector<uint8_t> &cbo);

	/// \brief Returns the errors and warnings that were detected by Compile(). They refer to objects owned
	/// by the Compiler, so they can only be used while it exists.
	const CompilerErrorBuffer &GetErrors() const { return mErrorBuffer; }

private:
	typedef Vector<char> PathBuffer;
	typedef List<StdioStreamFactory> StdioStreamFactoryList;

	struct Source
	{
		Source(PathBuffer &&normalizedName, const StringView &text);

		PathBuffer mNormalizedName;
		StringView mText;
	};

	typedef List<Source> SourceList;

	// Opens the added sources.
	class SourceStreamFactory: public StreamFactory
	{
	public:
		SourceStreamFactory(Allocator &allocator, const SourceList &sourceList, StreamFactory &delegateFactory):
			mAllocator(allocator),
			mSourceList(sourceList),
			mDelegateFactory(delegateFactory)
		{}

		virtual InputStreamHandle CreateInputStream(const char *fileName) override;
		virtual OutputStreamHandle CreateOutputStream(const char *fileName, bool append) override;

	private:
		Allocator &mAllocator;
		const SourceList &mSourceList;
		StreamFactory &mDelegateFactory;
	};

	static const Source *FindSource(const SourceList &sourceList, const StringView &normalizedName);

	Allocator &mAllocator;
	CompilerErrorBuffer mErrorBuffer;
	SourceList mSourceList;

	// The factories for the working directory and then for each include path. Each one delegates to the
	// next.
	StdioStreamFactoryList mStdioStreamFactoryList;
	MemoryStreamFactory mStdIncludeStreamFactory;
	SourceStreamFactory mSourceStreamFactory;

	// The parse nodes refer to the tokens, so they must be destroyed first.
	TokenCollectionStore mTokenCollectionStore;
	ParseNodeStore mParseNodeStore;
	Lexer mLexer;
	Parser mParser;
	SemanticAnalyzer mSemanticAnalyzer;
	FrontEnd mFrontEnd;
	PointerSize mPointerSize;
	bool mEmitDebugInfo;
	bool mHasInput;
	bool mHasCompiled;
};

}

BOND_EXPORT_WARNINGS_POP()

#endif
