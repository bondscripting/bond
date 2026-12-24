#ifndef BOND_STL_ATOMIC_H
#define BOND_STL_ATOMIC_H

/// \file
/// \brief The atomic type used by Bond.
///
/// Bond only uses it when BOND_INTERRUPTS_ENABLED is non-zero, to let other threads interrupt a VM.
/// By default, Bond::Atomic<ValueType> is an alias of std::atomic, and the memory orders are brought
/// into the Bond namespace from the C++ standard library. They can be replaced by defining
/// BOND_USER_ATOMIC_HEADER. A replacement must provide the following in the Bond namespace, with the
/// semantics of their standard counterparts:
/// - the constants memory_order_relaxed, memory_order_acquire and memory_order_release;
/// - a Bond::Atomic class template that is constructible from a value and has the functions
///   load(order) const, store(value, order) and compare_exchange_weak(expected, desired, order).
///   Bond only instantiates it with uintptr_t.
///
/// The VM performs a relaxed load in the instructions that loops are made of, so load should be
/// inlined and as cheap as reading an ordinary variable.
///
/// \ingroup stl

#include "bond/conf.h"

#ifdef BOND_USER_ATOMIC_HEADER

#include BOND_USER_ATOMIC_HEADER

#else

#include "bond/private/atomic.h"

#endif

#endif
