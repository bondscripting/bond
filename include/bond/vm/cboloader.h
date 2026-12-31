#ifndef BOND_VM_CBOLOADER_H
#define BOND_VM_CBOLOADER_H

#include "bond/conf.h"
#include "bond/api/nativebinding.h"
#include "bond/io/memoryinputstream.h"
#include "bond/stl/list.h"
#include "bond/stl/vector.h"
#include "bond/types/types.h"

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

class QualifiedName;
class CodeSegment;
struct CboLoaderResources;
struct Function;

/// \addtogroup vm
/// @{

/// \brief An owning pointer to a dynamically allocated CodeSegment.
typedef Allocator::AlignedHandle<const CodeSegment> CodeSegmentHandle;

/// \brief Loads CBO modules and resolves their native function bindings.
///
/// A CboLoader aggregates one or more CBO inputs, combines their contents into a single
/// CodeSegment, and binds native functions from supplied NativeBindingCollections.
class BOND_API CboLoader
{
public:
	/// \brief Constructs a CboLoader using the same allocator for temporary and persistent data.
	/// \param allocator The allocator used while loading and for the resulting CodeSegment.
	explicit CboLoader(Allocator &allocator):
		mNativeBindingList(NativeBindingList::allocator_type(&allocator)),
		mOwnedInputStreamList(OwnedInputStreamList::allocator_type(&allocator)),
		mInputStreamList(InputStreamList::allocator_type(&allocator)),
		mTempAllocator(allocator),
		mPermAllocator(allocator)
	{}

	/// \brief Constructs a CboLoader with separate allocators for temporary and persistent data.
	/// \param tempAllocator Allocator used for temporary state during loading.
	/// \param permAllocator Allocator used for data that survives in the resulting CodeSegment.
	CboLoader(Allocator &tempAllocator, Allocator &permAllocator):
		mNativeBindingList(NativeBindingList::allocator_type(&tempAllocator)),
		mOwnedInputStreamList(OwnedInputStreamList::allocator_type(&tempAllocator)),
		mInputStreamList(InputStreamList::allocator_type(&tempAllocator)),
		mTempAllocator(tempAllocator),
		mPermAllocator(permAllocator)
	{}

	CboLoader(const CboLoader &other) = delete;
	CboLoader &operator=(const CboLoader &other) = delete;

	/// \brief Adds a collection of native function bindings used to resolve native declarations.
	/// \param collection Native binding collection to search when binding native functions.
	///        The collection is not copied and must remain valid until Load() returns.
	void AddNativeBindingCollection(const NativeBindingCollection &collection) { mNativeBindingList.push_back(&collection); }

	/// \brief Adds an in-memory CBO file.
	/// \param byteCode Pointer to the CBO byte stream. The bytes are not copied and must remain
	///        valid until Load() returns.
	/// \param length Number of bytes in the CBO stream.
	void AddCboFile(const void *byteCode, size_t length)
	{
		mOwnedInputStreamList.emplace_back(byteCode, Stream::pos_t(length));
		AddCboFile(mOwnedInputStreamList.back());
	}

	/// \brief Adds a CBO file stream.
	/// \param cboStream Input stream containing CBO data. The stream is not copied and must
	///        remain valid until Load() returns.
	void AddCboFile(InputStream &cboStream) { mInputStreamList.push_back(&cboStream); }

	/// \brief Loads all added CBO files and returns the merged code segment.
	///
	/// Each CBO is validated with a CboValidator, after which its contents are copied into a single
	/// block of memory allocated from the persistent allocator, so the CBO streams are no longer
	/// needed once this function returns. Native functions are bound to the functions in the
	/// added NativeBindingCollections and references to functions and data are resolved by name.
	///
	/// A Bond::Exception is thrown if a CBO is invalid or was compiled for a different pointer
	/// size, if a function or global variable is defined more than once, if a native binding names
	/// a function that does not exist or is not native, if a native function has no binding, or if
	/// a referenced function or global variable is not defined.
	///
	/// Call it only once. It leaves the CBO streams at their ends, so calling it again throws a
	/// Bond::Exception. To load the same CBOs again, use a new CboLoader.
	/// \returns A CodeSegmentHandle owning the loaded CodeSegment.
	CodeSegmentHandle Load();

private:
	typedef Vector<const NativeBindingCollection *> NativeBindingList;
	typedef List<MemoryInputStream> OwnedInputStreamList;
	typedef Vector<InputStream *> InputStreamList;

	void BindNativeFunction(const NativeFunctionBinding &binding, const CodeSegment &codeSegment);
	void ProcessFunction(Function &function, const CodeSegment &codeSegment);

	void ThrowFunctionNotNative(const Function &function) const;
	void ThrowNativeSignatureMismatch(const Function &function) const;
	void ThrowFunctionNotBound(const Function &function) const;
	void ThrowFunctionDefinedMultipleTimes(const QualifiedName &name) const;
	void ThrowDataDefinedMultipleTimes(const QualifiedName &name) const;
	void ThrowUnresolvedQualifiedName(const QualifiedName &name) const;
	void ThrowUnresolvedQualifiedName(const char *name) const;

	NativeBindingList mNativeBindingList;
	OwnedInputStreamList mOwnedInputStreamList;
	InputStreamList mInputStreamList;
	Allocator &mTempAllocator;
	Allocator &mPermAllocator;
};

/// @}

}

BOND_EXPORT_WARNINGS_POP()

#endif
