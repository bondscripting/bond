#ifndef BOND_SYSTEMS_CONFIGURATION_H
#define BOND_SYSTEMS_CONFIGURATION_H

/// \file
/// \brief Detection of mismatches between the configuration of the Bond library and that of the
/// code that uses it.
///
/// The version of Bond, BOND_RUNTIME_CHECKS_ENABLED, BOND_INTERRUPTS_ENABLED and the
/// BOND_USER_*_HEADER macros that replace the containers and the atomic type used by Bond must be
/// the same in the Bond library and in all of the code that uses it, since they change the code and
/// the layout of Bond's classes. A mismatch is undefined behaviour that typically corrupts memory.
/// An application can detect most mismatches at run time by invoking
/// BOND_CHECK_LIBRARY_CONFIGURATION() from its own code, e.g. at startup:
///
/// <code>BOND_CHECK_LIBRARY_CONFIGURATION();</code>
///
/// It compares a fingerprint of the version, of BOND_RUNTIME_CHECKS_ENABLED, of
/// BOND_INTERRUPTS_ENABLED and of the sizes of these types as seen by the calling code with the one
/// computed when the library was compiled. Replacement types that have the same size as the ones they
/// replace are not detected. BOND_ASSERTS_ENABLED is not part of the fingerprint, since a mismatch
/// only changes which asserts run.
///
/// \ingroup systems

#include "bond/conf.h"
#include "bond/stl/list.h"
#include "bond/stl/map.h"
#include "bond/stl/stlallocator.h"
#include "bond/stl/stringview.h"
#include "bond/stl/vector.h"
#include "bond/systems/allocator.h"
#include "bond/types/types.h"
#include "bond/version.h"

/// \brief Implementation detail of BOND_CONFIGURATION_FINGERPRINT. The size of the atomic type that
/// a VM contains, or 0 if it does not contain any.
#if BOND_INTERRUPTS_ENABLED
#include "bond/stl/atomic.h"
#define BOND_CONFIGURATION_ATOMIC_SIZE sizeof(Bond::Atomic<uintptr_t>)
#else
#define BOND_CONFIGURATION_ATOMIC_SIZE size_t(0)
#endif

/// \brief Evaluates to the configuration fingerprint as seen by the code in which it is expanded.
///
/// It is a macro rather than an inline function because the linker keeps a single copy of an
/// inline function, which would hide the mismatch that the fingerprint is meant to detect.
/// \sa BOND_CHECK_LIBRARY_CONFIGURATION, Bond::GetLibraryConfigurationFingerprint
#define BOND_CONFIGURATION_FINGERPRINT                 \
  Bond::Private::ComputeConfigurationFingerprint(      \
    size_t(Bond::MAJOR_VERSION),                       \
    size_t(Bond::MINOR_VERSION),                       \
    size_t(BOND_RUNTIME_CHECKS_ENABLED),               \
    size_t(BOND_INTERRUPTS_ENABLED),                   \
    BOND_CONFIGURATION_ATOMIC_SIZE,                    \
    sizeof(void *),                                    \
    sizeof(Bond::Vector<int32_t>),                     \
    sizeof(Bond::List<int32_t>),                       \
    sizeof(Bond::Map<int32_t, int32_t>),               \
    sizeof(Bond::StringView),                          \
    sizeof(Bond::StlAllocator<int32_t>),               \
    sizeof(Bond::Allocator::Handle<int32_t>))

/// \brief Throws a Bond::Exception if the configuration of the code in which it is expanded
/// differs from that of the Bond library.
/// \sa Bond::CheckLibraryConfiguration
#define BOND_CHECK_LIBRARY_CONFIGURATION() Bond::CheckLibraryConfiguration(BOND_CONFIGURATION_FINGERPRINT)

BOND_EXPORT_WARNINGS_PUSH()

namespace Bond
{

namespace Private
{

/// \brief Combines the given values into a 32-bit FNV-1a hash. Its definition does not depend on
/// the configuration, so it is safe for the linker to keep a single copy of it.
template <typename... Values>
constexpr uint32_t ComputeConfigurationFingerprint(Values... values)
{
	uint32_t hash = uint32_t(2166136261u);
	((hash = (hash ^ uint32_t(values)) * uint32_t(16777619u)), ...);
	return hash;
}

}

/// \addtogroup systems
/// @{

/// \brief Returns the value of BOND_CONFIGURATION_FINGERPRINT when the Bond library was compiled.
BOND_API uint32_t GetLibraryConfigurationFingerprint();

/// \brief Throws a Bond::Exception if the given fingerprint differs from that of the Bond library.
///
/// It is typically invoked as BOND_CHECK_LIBRARY_CONFIGURATION(), which passes the fingerprint of
/// the calling code.
/// \param fingerprint The value of BOND_CONFIGURATION_FINGERPRINT in the calling code.
BOND_API void CheckLibraryConfiguration(uint32_t fingerprint);

/// @}

}

BOND_EXPORT_WARNINGS_POP()

#endif
