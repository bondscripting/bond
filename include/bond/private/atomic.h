#ifndef BOND_PRIVATE_ATOMIC_H
#define BOND_PRIVATE_ATOMIC_H

#include <atomic>

namespace Bond
{

template <typename ValueType>
using Atomic = std::atomic<ValueType>;

using std::memory_order_acquire;
using std::memory_order_relaxed;
using std::memory_order_release;

}

#endif
