#include "typednativesbinding.h"
#include "bond/api/bindnative.h"
#include "typednatives.h"

namespace Typed
{

const Bond::NativeFunctionBinding TYPED_BINDING_COLLECTION_FUNCTIONS[] =
{
	Bond::BindNative<&Typed::Counter__Add>("Typed.Counter.Add"),
	Bond::BindNative<&Typed::Counter__Value__get>("Typed.Counter.Value.@get"),
	Bond::BindNative<&Typed::Counter__Value__set>("Typed.Counter.Value.@set"),
	Bond::BindNative<&Typed::Not>("Typed.Not"),
	Bond::BindNative<&Typed::NextChar>("Typed.NextChar"),
	Bond::BindNative<&Typed::NextUChar>("Typed.NextUChar"),
	Bond::BindNative<&Typed::NextShort>("Typed.NextShort"),
	Bond::BindNative<&Typed::NextUShort>("Typed.NextUShort"),
	Bond::BindNative<&Typed::NextInt>("Typed.NextInt"),
	Bond::BindNative<&Typed::NextUInt>("Typed.NextUInt"),
	Bond::BindNative<&Typed::NextLong>("Typed.NextLong"),
	Bond::BindNative<&Typed::NextULong>("Typed.NextULong"),
	Bond::BindNative<&Typed::HalfF>("Typed.HalfF"),
	Bond::BindNative<&Typed::HalfD>("Typed.HalfD"),
	Bond::BindNative<&Typed::NextColor>("Typed.NextColor"),
	Bond::BindNative<&Typed::Skip>("Typed.Skip"),
	Bond::BindNative<&Typed::ScalePair>("Typed.ScalePair"),
	Bond::BindNative<&Typed::Sum>("Typed.Sum"),
	Bond::BindNative<&Typed::Store>("Typed.Store"),
	Bond::BindNative<&Typed::GetHostValue>("Typed.GetHostValue"),
	Bond::BindNative<&Typed::RawTwice>("Typed.RawTwice"),
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection TYPED_BINDING_COLLECTION =
{
	TYPED_BINDING_COLLECTION_FUNCTIONS,
	21
};

}
