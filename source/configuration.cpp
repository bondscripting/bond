#include "bond/systems/configuration.h"
#include "bond/systems/error.h"

namespace Bond
{

uint32_t GetLibraryConfigurationFingerprint()
{
	return BOND_CONFIGURATION_FINGERPRINT;
}


void CheckLibraryConfiguration(uint32_t fingerprint)
{
	const uint32_t libraryFingerprint = GetLibraryConfigurationFingerprint();
	BOND_CHECK_FORMAT(
		fingerprint == libraryFingerprint,
		Exception::API_MISUSE,
		"The configuration of the code that uses Bond (fingerprint 0x%08" BOND_PRIx32 ") differs from that of "
		"the Bond library (fingerprint 0x%08" BOND_PRIx32 "). Compile both with the same version of the Bond "
		"headers, the same BOND_RUNTIME_CHECKS_ENABLED and BOND_INTERRUPTS_ENABLED, and the same "
		"BOND_USER_*_HEADER replacements.",
		fingerprint,
		libraryFingerprint);
}

}
