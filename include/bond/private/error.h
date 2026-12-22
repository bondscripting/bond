#ifndef BOND_PRIVATE_ERROR_H
#define BOND_PRIVATE_ERROR_H

#include "bond/systems/exception.h"

#define BOND_CHECK(condition, code)  \
  do                                 \
  {                                  \
    if (!(condition))                \
    {                                \
      throw Bond::Exception(code);   \
    }                                \
  } while (false)


#define BOND_CHECK_MESSAGE(condition, code, message)  \
  do                                                  \
  {                                                   \
    if (!(condition))                                 \
    {                                                 \
      throw Bond::Exception((code), "%s", (message)); \
    }                                                 \
  } while (false)


#define BOND_CHECK_FORMAT(condition, code, ...)       \
  do                                                  \
  {                                                   \
    if (!(condition))                                 \
    {                                                 \
      throw Bond::Exception((code), __VA_ARGS__);     \
    }                                                 \
  } while (false)


#define BOND_ERROR(code) throw Bond::Exception(code)
#define BOND_ERROR_MESSAGE(code, message) throw Bond::Exception((code), "%s", (message))
#define BOND_ERROR_FORMAT(code, ...) throw Bond::Exception((code), __VA_ARGS__)

#endif
