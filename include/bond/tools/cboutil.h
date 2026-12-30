#ifndef BOND_TOOLS_CBOUTIL_H
#define BOND_TOOLS_CBOUTIL_H

#include "bond/stl/stringview.h"
#include "bond/types/types.h"
#include "bond/version.h"

namespace Bond
{

/// \addtogroup tools
/// @{

/// \brief Four-character blob identifier used for list blobs in CBO data.
constexpr StringView BOND_LIST_BLOB_ID {"List"};

/// \brief Four-character blob identifier used for function blobs in CBO data.
constexpr StringView BOND_FUNCTION_BLOB_ID {"Func"};

/// \brief Four-character blob identifier used for data blobs in CBO data.
constexpr StringView BOND_DATA_BLOB_ID {"Data"};

/// \brief Four-character blob identifier used for the line number tables of functions in CBO data.
constexpr StringView BOND_LINE_BLOB_ID {"Line"};

/// \brief Number of bytes in a CBO blob identifier.
constexpr size_t BOND_BLOB_ID_LENGTH = 4;

/// \brief Number of bytes in an entry of a function's extended instruction table in CBO data: a
/// 16-bit opcode followed by a 32-bit operand.
constexpr size_t BOND_EXT_ENTRY_SIZE = 6;

/// \brief Number of bytes in an entry of a function's line number table in CBO data: a 32-bit code
/// offset and line number, followed by a reserved 16-bit field and a 16-bit string index.
constexpr size_t BOND_LINE_ENTRY_SIZE = 12;

/// \brief Maximum number of functions with a line number table in a CBO file, so that
/// Function::mDebugInfoIndex can refer to any of them. Function names have 16-bit indices and are
/// unique, so only a malformed file can have more.
constexpr size_t BOND_MAX_LINE_TABLE_COUNT = 0xffff;


/// \brief Packs a size and SignatureType into a single encoded integer, with the type in the low
/// 4 bits and the size in the remaining 28 bits.
/// \param size The size value to encode. It must fit in 28 bits.
/// \param type The signature type to encode.
/// \returns A packed integer containing both values.
inline uint32_t EncodeSizeAndType(uint32_t size, SignatureType type)
{
	return (size << 4) | (type & 0xf);
}


/// \brief Unpacks an encoded size-and-type value.
/// \param sizeAndType Packed value previously produced by EncodeSizeAndType().
/// \param size Output parameter receiving the decoded size.
/// \param type Output parameter receiving the decoded signature type.
inline void DecodeSizeAndType(uint32_t sizeAndType, uint32_t &size, SignatureType &type)
{
	size = sizeAndType >> 4;
	type = SignatureType(sizeAndType & 0xf);
}


/// \brief Decodes pointer size information from CBO flags.
/// \param flags CBO header flags containing encoded pointer size information.
/// \returns POINTER_64BIT if bit 0 of the flags is set, otherwise POINTER_32BIT.
inline PointerSize DecodePointerSize(uint16_t flags)
{
	return ((flags & 1) != 0) ? POINTER_64BIT : POINTER_32BIT;
}


/// \brief Encodes pointer size information into CBO flags.
/// \param flags Existing CBO header flags.
/// \param pointerSize Pointer size value to encode.
/// \returns The given flags with bit 0 set if the pointer size is POINTER_64BIT.
inline uint16_t EncodePointerSize(uint16_t flags, PointerSize pointerSize)
{
	return flags | ((pointerSize == POINTER_64BIT) ? 1 : 0);
}


/// \brief Determines whether a CBO format version can be loaded.
/// \param majorVersion Major version number of the CBO format.
/// \param minorVersion Minor version number of the CBO format. It is ignored, since any minor
///        version of a supported major version can be loaded.
/// \returns True if the major version is in the range [CBO_MIN_SUPPORTED_MAJOR_VERSION,
///        CBO_MAX_SUPPORTED_MAJOR_VERSION].
inline bool IsCboFormatLoadable(uint32_t majorVersion, uint32_t minorVersion)
{
	return
		(majorVersion >= CBO_MIN_SUPPORTED_MAJOR_VERSION) &&
		(majorVersion <= CBO_MAX_SUPPORTED_MAJOR_VERSION);
}


/// \brief Determines whether a CBO format version is fully supported.
/// \param majorVersion Major version number of the CBO format.
/// \param minorVersion Minor version number of the CBO format.
/// \returns True if the major/minor version pair is in the range from
///        CBO_MIN_SUPPORTED_MAJOR_VERSION.CBO_MIN_SUPPORTED_MINOR_VERSION to
///        CBO_MAX_SUPPORTED_MAJOR_VERSION.CBO_MAX_SUPPORTED_MINOR_VERSION inclusive.
inline bool IsCboFormatSupported(uint32_t majorVersion, uint32_t minorVersion)
{
	return
		((majorVersion > CBO_MIN_SUPPORTED_MAJOR_VERSION) ||
		 ((majorVersion == CBO_MIN_SUPPORTED_MAJOR_VERSION) &&
			(minorVersion >= CBO_MIN_SUPPORTED_MINOR_VERSION))) &&
		((majorVersion < CBO_MAX_SUPPORTED_MAJOR_VERSION) ||
		 ((majorVersion == CBO_MAX_SUPPORTED_MAJOR_VERSION) &&
			(minorVersion <= CBO_MAX_SUPPORTED_MINOR_VERSION)));
}

/// @}

}

#endif
