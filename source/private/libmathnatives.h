#ifndef BOND_PRIVATE_LIBMATHNATIVES_H
#define BOND_PRIVATE_LIBMATHNATIVES_H

// The implementations of the native functions declared in lib/include/math.bond, which the generated
// libmathbindings.cpp binds with BindNative. They are inline so that the compiler can inline them into
// the functions that BindNative generates.

#include "bond/stl/cmath.h"
#include "bond/types/types.h"
#include <limits>

namespace Bond
{

inline double SinD(double x) { return Bond::sin(x); }
inline float SinF(float x) { return Bond::sin(x); }
inline double CosD(double x) { return Bond::cos(x); }
inline float CosF(float x) { return Bond::cos(x); }
inline double TanD(double x) { return Bond::tan(x); }
inline float TanF(float x) { return Bond::tan(x); }
inline double AsinD(double x) { return Bond::asin(x); }
inline float AsinF(float x) { return Bond::asin(x); }
inline double AcosD(double x) { return Bond::acos(x); }
inline float AcosF(float x) { return Bond::acos(x); }
inline double AtanD(double x) { return Bond::atan(x); }
inline float AtanF(float x) { return Bond::atan(x); }
inline double Atan2D(double y, double x) { return Bond::atan2(y, x); }
inline float Atan2F(float y, float x) { return Bond::atan2(y, x); }

inline double SinhD(double x) { return Bond::sinh(x); }
inline float SinhF(float x) { return Bond::sinh(x); }
inline double CoshD(double x) { return Bond::cosh(x); }
inline float CoshF(float x) { return Bond::cosh(x); }
inline double TanhD(double x) { return Bond::tanh(x); }
inline float TanhF(float x) { return Bond::tanh(x); }
inline double AsinhD(double x) { return Bond::asinh(x); }
inline float AsinhF(float x) { return Bond::asinh(x); }
inline double AcoshD(double x) { return Bond::acosh(x); }
inline float AcoshF(float x) { return Bond::acosh(x); }
inline double AtanhD(double x) { return Bond::atanh(x); }
inline float AtanhF(float x) { return Bond::atanh(x); }

inline double ExpD(double x) { return Bond::exp(x); }
inline float ExpF(float x) { return Bond::exp(x); }
inline double Exp2D(double x) { return Bond::exp2(x); }
inline float Exp2F(float x) { return Bond::exp2(x); }
inline double LogD(double x) { return Bond::log(x); }
inline float LogF(float x) { return Bond::log(x); }
inline double Log2D(double x) { return Bond::log2(x); }
inline float Log2F(float x) { return Bond::log2(x); }
inline double Log10D(double x) { return Bond::log10(x); }
inline float Log10F(float x) { return Bond::log10(x); }
inline double PowD(double base, double exponent) { return Bond::pow(base, exponent); }
inline float PowF(float base, float exponent) { return Bond::pow(base, exponent); }
inline double SqrtD(double x) { return Bond::sqrt(x); }
inline float SqrtF(float x) { return Bond::sqrt(x); }
inline double CbrtD(double x) { return Bond::cbrt(x); }
inline float CbrtF(float x) { return Bond::cbrt(x); }
inline double HypotD(double x, double y) { return Bond::hypot(x, y); }
inline float HypotF(float x, float y) { return Bond::hypot(x, y); }

inline double CeilD(double x) { return Bond::ceil(x); }
inline float CeilF(float x) { return Bond::ceil(x); }
inline double FloorD(double x) { return Bond::floor(x); }
inline float FloorF(float x) { return Bond::floor(x); }
inline double TruncD(double x) { return Bond::trunc(x); }
inline float TruncF(float x) { return Bond::trunc(x); }

// The overloads of abs for types smaller than int return an int.
inline int8_t AbsC(int8_t x) { return int8_t(Bond::abs(x)); }
inline int16_t AbsS(int16_t x) { return int16_t(Bond::abs(x)); }
inline int32_t AbsI(int32_t x) { return Bond::abs(x); }
inline int64_t AbsL(int64_t x) { return Bond::abs(x); }
inline double AbsD(double x) { return Bond::abs(x); }
inline float AbsF(float x) { return Bond::abs(x); }

inline double LdexpD(double x, int32_t exp) { return Bond::ldexp(x, int(exp)); }
inline float LdexpF(float x, int32_t exp) { return Bond::ldexp(x, int(exp)); }


inline double FrexpD(double x, int32_t *exp)
{
	int e;
	const double result = Bond::frexp(x, &e);
	*exp = int32_t(e);
	return result;
}


inline float FrexpF(float x, int32_t *exp)
{
	int e;
	const float result = Bond::frexp(x, &e);
	*exp = int32_t(e);
	return result;
}


inline double ModfD(double x, double *ip) { return Bond::modf(x, ip); }
inline float ModfF(float x, float *ip) { return Bond::modf(x, ip); }
inline double FmodD(double x, double y) { return Bond::fmod(x, y); }
inline float FmodF(float x, float y) { return Bond::fmod(x, y); }
inline double CopySignD(double x, double y) { return Bond::copysign(x, y); }
inline float CopySignF(float x, float y) { return Bond::copysign(x, y); }

inline double NaND() { return Bond::nan(""); }
inline float NaNF() { return Bond::nanf(""); }
inline double InfD() { return std::numeric_limits<double>::infinity(); }
inline float InfF() { return std::numeric_limits<float>::infinity(); }
inline bool IsNaND(double x) { return Bond::isnan(x); }
inline bool IsNaNF(float x) { return Bond::isnan(x); }
inline bool IsInfD(double x) { return Bond::isinf(x); }
inline bool IsInfF(float x) { return Bond::isinf(x); }
inline bool IsFiniteD(double x) { return Bond::isfinite(x); }
inline bool IsFiniteF(float x) { return Bond::isfinite(x); }
inline bool SignBitD(double x) { return Bond::signbit(x); }
inline bool SignBitF(float x) { return Bond::signbit(x); }

inline double RoundD(double x) { return Bond::round(x); }
inline float RoundF(float x) { return Bond::round(x); }
inline double RintD(double x) { return Bond::rint(x); }
inline float RintF(float x) { return Bond::rint(x); }
inline double NearbyintD(double x) { return Bond::nearbyint(x); }
inline float NearbyintF(float x) { return Bond::nearbyint(x); }
inline double RemainderD(double x, double y) { return Bond::remainder(x, y); }
inline float RemainderF(float x, float y) { return Bond::remainder(x, y); }
inline int64_t LroundD(double x) { return int64_t(Bond::llround(x)); }
inline int64_t LroundF(float x) { return int64_t(Bond::llround(x)); }

inline double Log1pD(double x) { return Bond::log1p(x); }
inline float Log1pF(float x) { return Bond::log1p(x); }
inline double Expm1D(double x) { return Bond::expm1(x); }
inline float Expm1F(float x) { return Bond::expm1(x); }
inline double ErfD(double x) { return Bond::erf(x); }
inline float ErfF(float x) { return Bond::erf(x); }
inline double ErfcD(double x) { return Bond::erfc(x); }
inline float ErfcF(float x) { return Bond::erfc(x); }
inline double TgammaD(double x) { return Bond::tgamma(x); }
inline float TgammaF(float x) { return Bond::tgamma(x); }
inline double LgammaD(double x) { return Bond::lgamma(x); }
inline float LgammaF(float x) { return Bond::lgamma(x); }
inline double FmaD(double x, double y, double z) { return Bond::fma(x, y, z); }
inline float FmaF(float x, float y, float z) { return Bond::fma(x, y, z); }

inline double NextafterD(double x, double y) { return Bond::nextafter(x, y); }
inline float NextafterF(float x, float y) { return Bond::nextafter(x, y); }
inline double ScalbnD(double x, int32_t n) { return Bond::scalbn(x, int(n)); }
inline float ScalbnF(float x, int32_t n) { return Bond::scalbn(x, int(n)); }
inline int32_t IlogbD(double x) { return int32_t(Bond::ilogb(x)); }
inline int32_t IlogbF(float x) { return int32_t(Bond::ilogb(x)); }
inline double LogbD(double x) { return Bond::logb(x); }
inline float LogbF(float x) { return Bond::logb(x); }


inline double RemquoD(double x, double y, int32_t *quo)
{
	int q;
	const double result = Bond::remquo(x, y, &q);
	*quo = int32_t(q);
	return result;
}


inline float RemquoF(float x, float y, int32_t *quo)
{
	int q;
	const float result = Bond::remquo(x, y, &q);
	*quo = int32_t(q);
	return result;
}


inline int8_t MinC(int8_t x, int8_t y) { return Bond::min(x, y); }
inline uint8_t MinUC(uint8_t x, uint8_t y) { return Bond::min(x, y); }
inline int16_t MinS(int16_t x, int16_t y) { return Bond::min(x, y); }
inline uint16_t MinUS(uint16_t x, uint16_t y) { return Bond::min(x, y); }
inline int32_t MinI(int32_t x, int32_t y) { return Bond::min(x, y); }
inline uint32_t MinUI(uint32_t x, uint32_t y) { return Bond::min(x, y); }
inline int64_t MinL(int64_t x, int64_t y) { return Bond::min(x, y); }
inline uint64_t MinUL(uint64_t x, uint64_t y) { return Bond::min(x, y); }
inline double MinD(double x, double y) { return Bond::fmin(x, y); }
inline float MinF(float x, float y) { return Bond::fmin(x, y); }

inline int8_t MaxC(int8_t x, int8_t y) { return Bond::max(x, y); }
inline uint8_t MaxUC(uint8_t x, uint8_t y) { return Bond::max(x, y); }
inline int16_t MaxS(int16_t x, int16_t y) { return Bond::max(x, y); }
inline uint16_t MaxUS(uint16_t x, uint16_t y) { return Bond::max(x, y); }
inline int32_t MaxI(int32_t x, int32_t y) { return Bond::max(x, y); }
inline uint32_t MaxUI(uint32_t x, uint32_t y) { return Bond::max(x, y); }
inline int64_t MaxL(int64_t x, int64_t y) { return Bond::max(x, y); }
inline uint64_t MaxUL(uint64_t x, uint64_t y) { return Bond::max(x, y); }
inline double MaxD(double x, double y) { return Bond::fmax(x, y); }
inline float MaxF(float x, float y) { return Bond::fmax(x, y); }

inline int8_t ClampC(int8_t value, int8_t low, int8_t high) { return Bond::clamp(value, low, high); }
inline uint8_t ClampUC(uint8_t value, uint8_t low, uint8_t high) { return Bond::clamp(value, low, high); }
inline int16_t ClampS(int16_t value, int16_t low, int16_t high) { return Bond::clamp(value, low, high); }
inline uint16_t ClampUS(uint16_t value, uint16_t low, uint16_t high) { return Bond::clamp(value, low, high); }
inline int32_t ClampI(int32_t value, int32_t low, int32_t high) { return Bond::clamp(value, low, high); }
inline uint32_t ClampUI(uint32_t value, uint32_t low, uint32_t high) { return Bond::clamp(value, low, high); }
inline int64_t ClampL(int64_t value, int64_t low, int64_t high) { return Bond::clamp(value, low, high); }
inline uint64_t ClampUL(uint64_t value, uint64_t low, uint64_t high) { return Bond::clamp(value, low, high); }
inline double ClampD(double value, double low, double high) { return Bond::clamp(value, low, high); }
inline float ClampF(float value, float low, float high) { return Bond::clamp(value, low, high); }

}

#endif
