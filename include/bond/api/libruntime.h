#ifndef BOND_API_LIBRUNTIME_H
#define BOND_API_LIBRUNTIME_H

#include "bond/conf.h"

namespace Bond
{

class CboLoader;

/// \addtogroup api
/// @{

/// \brief Adds all libraries of the Bond Standard Library to the given CboLoader.
///
/// Equivalent to calling AddLibDebug(), AddLibIo(), AddLibMath(), AddLibMemory(),
/// AddLibString() and AddLibType().
/// \param cboLoader The CboLoader to which the libraries are added.
BOND_API void AddAllLibs(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the debug library to the given CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibDebug(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the io library to the given CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibIo(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the math library to the given CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibMath(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the memory library to the given
/// CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibMemory(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the string library to the given
/// CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibString(CboLoader &cboLoader);

/// \brief Adds the compiled code and native bindings of the type library to the given CboLoader.
/// \param cboLoader The CboLoader to which the library is added.
BOND_API void AddLibType(CboLoader &cboLoader);

/// @}

}

#endif
