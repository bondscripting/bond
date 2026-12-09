#ifndef BOND_STL_UTILITY_H
#define BOND_STL_UTILITY_H

/// \file
/// \brief Utility functions used by Bond.
///
/// By default, forward and move are brought into the Bond namespace from the C++ standard
/// library. They can be replaced by defining BOND_USER_UTILITY_HEADER. A replacement must declare
/// these functions in the Bond namespace with the standard semantics.
///
/// \ingroup stl

#include "bond/conf.h"

#ifdef BOND_USER_UTILITY_HEADER

#include BOND_USER_UTILITY_HEADER

#else

#include "bond/private/utility.h"

#endif

#endif
