#ifndef TYPEDNATIVES_H
#define TYPEDNATIVES_H

// The hand-written declarations of the native functions of scripts/vm_TypedNatives.bond, which the
// generated typednativesbinding.inl binds.

#include "typednativesbinding.h"
#include "bond/types/types.h"

namespace Typed
{

struct Pair
{
	int32_t a;
	double b;
};

struct Counter
{
	int32_t mValue;
};

bool Not(bool b);
int8_t NextChar(int8_t c);
uint8_t NextUChar(uint8_t c);
int16_t NextShort(int16_t s);
uint16_t NextUShort(uint16_t s);
int32_t NextInt(int32_t i);
uint32_t NextUInt(uint32_t i);
int64_t NextLong(int64_t l);
uint64_t NextULong(uint64_t l);
float HalfF(float f);
double HalfD(double d) noexcept;
Color NextColor(Color color);
const char *Skip(const char *str, int32_t count);
Pair ScalePair(Pair pair, int32_t scale);
double Sum(int8_t a, double b, int16_t c, Pair d, bool e, int64_t f);
void Store(int32_t *dest, int32_t value);
int32_t GetHostValue(Bond::StackFrame &frame, int32_t offset);
int32_t Counter__Value__get(const Counter *counter);
void Counter__Value__set(Counter *counter, int32_t value);
int32_t Counter__Add(Counter *counter, int32_t amount);

// Typed and hand-written native functions can be mixed.
void RawTwice(Bond::StackFrame &frame);

}

#endif
