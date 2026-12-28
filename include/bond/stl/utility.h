#ifndef BOND_STL_UTILITY_H
#define BOND_STL_UTILITY_H

/// \file
/// \brief Utility functions used by Bond.
///
/// By default, forward, move, index_sequence and index_sequence_for are brought into the Bond
/// namespace from the C++ standard library. They can be replaced by defining
/// BOND_USER_UTILITY_HEADER. A replacement must declare all of them in the Bond namespace with the
/// standard semantics.
///
/// \ingroup stl

#include "bond/conf.h"

#ifdef BOND_USER_UTILITY_HEADER

#include BOND_USER_UTILITY_HEADER

#else

#include "bond/private/utility.h"

#endif

#endif
