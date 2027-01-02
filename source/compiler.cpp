#include "bond/api/libinclude.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/compiler.h"
#include "bond/io/memoryinputstream.h"
#include "bond/io/path.h"
#include "bond/stl/utility.h"
#include "bond/systems/assert.h"
#include "bond/systems/error.h"
#include "bond/systems/math.h"
#include <cstring>

namespace Bond
{

namespace
{

// Writes to a Vector, which grows as needed. Like a MemoryOutputStream, moving past the end extends the
// contents.
class VectorOutputStream: public OutputStream
{
public:
	explicit VectorOutputStream(Vector<uint8_t> &bytes): mBytes(bytes), mPosition(0) {}

	virtual void VPrint(const char *, va_list) override
	{
		// The CodeGenerator only writes bytes.
		BOND_ASSERT_FAIL();
	}

	virtual void Write(const uint8_t *bytes, size_t numBytes) override
	{
		const size_t numOverwritten = min(numBytes, mBytes.size() - mPosition);
		if (numOverwritten > 0)
		{
			memcpy(mBytes.data() + mPosition, bytes, numOverwritten);
		}
		mBytes.insert(mBytes.end(), bytes + numOverwritten, bytes + numBytes);
		mPosition += numBytes;
	}

	virtual void Write(uint8_t byte) override
	{
		if (mPosition < mBytes.size())
		{
			mBytes[mPosition] = byte;
		}
		else
		{
			mBytes.push_back(byte);
		}
		++mPosition;
	}

	virtual pos_t GetPosition() const override { return pos_t(mPosition); }
	virtual pos_t GetEndPosition() const override { return pos_t(mBytes.size()); }

	virtual void SetPosition(pos_t position) override
	{
		const size_t newPosition = size_t(max(position, pos_t(0)));
		if (newPosition > mBytes.size())
		{
			mBytes.resize(newPosition);
		}
		mPosition = newPosition;
	}

	virtual void SetPositionFromEnd(off_t offset) override { SetPosition(GetEndPosition() + offset); }
	virtual void AddOffset(off_t offset) override { SetPosition(GetPosition() + offset); }
	virtual bool IsEof() const override { return mPosition >= mBytes.size(); }
	virtual bool HasError() const override { return false; }
	virtual void ClearError() override {}

private:
	Vector<uint8_t> &mBytes;
	size_t mPosition;
};

}


Compiler::Source::Source(PathBuffer &&normalizedName, const StringView &text):
	mNormalizedName(Bond::move(normalizedName)),
	mText(text)
{}


InputStreamHandle Compiler::SourceStreamFactory::CreateInputStream(const char *fileName)
{
	// The FrontEnd normalizes the names of the files that it opens.
	const Source *source = FindSource(mSourceList, fileName);
	if (source != nullptr)
	{
		return mAllocator.AllocOwnedObject<MemoryInputStream>(source->mText.data(), Stream::pos_t(source->mText.size()));
	}
	return mDelegateFactory.CreateInputStream(fileName);
}


OutputStreamHandle Compiler::SourceStreamFactory::CreateOutputStream(const char *fileName, bool append)
{
	return mDelegateFactory.CreateOutputStream(fileName, append);
}


Compiler::Compiler(Allocator &allocator):
	mAllocator(allocator),
	mSourceList(SourceList::allocator_type(&allocator)),
	mStdioStreamFactoryList(StdioStreamFactoryList::allocator_type(&allocator)),
	mStdIncludeStreamFactory(allocator, INCLUDE_FILE_INDEX, nullptr, false),
	mSourceStreamFactory(allocator, mSourceList, mStdIncludeStreamFactory),
	mTokenCollectionStore(TokenCollectionStore::allocator_type(&allocator)),
	mParseNodeStore(ParseNodeStore::allocator_type(&allocator)),
	mLexer(allocator, mErrorBuffer),
	mParser(allocator, mErrorBuffer, mParseNodeStore),
	mSemanticAnalyzer(mErrorBuffer),
	mFrontEnd(allocator, mTokenCollectionStore, mLexer, mParser, mSemanticAnalyzer, mSourceStreamFactory),
	mPointerSize(BOND_NATIVE_POINTER_SIZE),
	mEmitDebugInfo(false),
	mHasInput(false),
	mHasCompiled(false)
{
	// The factories return null for missing files, so that the FrontEnd reports them as compiler errors.
	mStdioStreamFactoryList.emplace_back(allocator, nullptr, nullptr, false);
	SetStreamFactory(nullptr);
}


Compiler::~Compiler()
{
}


void Compiler::AddSource(const char *name, const StringView &text)
{
	PathBuffer normalizedName((PathBuffer::allocator_type(&mAllocator)));
	JoinAndNormalizePath(StringView(), name, normalizedName);
	BOND_CHECK_FORMAT(FindSource(mSourceList, normalizedName.data()) == nullptr, Exception::API_MISUSE,
		"Source '%s' has already been added.", name);

	mSourceList.emplace_back(Bond::move(normalizedName), text);
	AddFile(name);
}


void Compiler::AddFile(const char *fileName)
{
	mFrontEnd.AddInputFile(fileName);
	mHasInput = true;
}


void Compiler::AddIncludePath(const char *path)
{
	StdioStreamFactory &previous = mStdioStreamFactoryList.back();
	mStdioStreamFactoryList.emplace_back(mAllocator, path, nullptr, false);
	previous.SetDelegateFactory(&mStdioStreamFactoryList.back());
}


void Compiler::SetStreamFactory(StreamFactory *streamFactory)
{
	mStdIncludeStreamFactory.SetDelegateFactory((streamFactory != nullptr) ? streamFactory : &mStdioStreamFactoryList.front());
}


void Compiler::SetPointerSize(PointerSize pointerSize)
{
	mPointerSize = pointerSize;
	mSemanticAnalyzer.SetPointerSize(pointerSize);
}


bool Compiler::Compile(OutputStream &cboStream)
{
	BOND_CHECK_MESSAGE(!mHasCompiled, Exception::API_MISUSE, "A Compiler can only compile once.");
	BOND_CHECK_MESSAGE(mHasInput, Exception::API_MISUSE, "There are no sources or files to compile.");
	mHasCompiled = true;

	const TranslationUnit *translationUnitList = mFrontEnd.Analyze();
	if (!mErrorBuffer.HasErrors())
	{
		CodeGenerator generator(mAllocator, mErrorBuffer, mPointerSize);
		generator.SetEmitDebugInfo(mEmitDebugInfo);
		generator.Generate(translationUnitList, cboStream);
	}
	return !mErrorBuffer.HasErrors();
}


bool Compiler::Compile(Vector<uint8_t> &cbo)
{
	cbo.clear();
	try
	{
		VectorOutputStream cboStream(cbo);
		if (Compile(cboStream))
		{
			return true;
		}
	}
	catch (...)
	{
		cbo.clear();
		throw;
	}
	cbo.clear();
	return false;
}


const Compiler::Source *Compiler::FindSource(const SourceList &sourceList, const StringView &normalizedName)
{
	for (const Source &source: sourceList)
	{
		// Without the terminating null.
		if (StringView(source.mNormalizedName.data(), source.mNormalizedName.size() - 1) == normalizedName)
		{
			return &source;
		}
	}
	return nullptr;
}

}
