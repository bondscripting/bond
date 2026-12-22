#include "bond/api/libio.h"

namespace Bond
{

const Bond::NativeFunctionBinding IO_BINDING_COLLECTION_FUNCTIONS[] =
{
	{"Bond.InputStream.Close", Bond::InputStream__Close, nullptr},
	{"Bond.InputStream.ScanStr", Bond::InputStream__ScanStr, nullptr},
	{"Bond.InputStream.ScanB", Bond::InputStream__ScanB, nullptr},
	{"Bond.InputStream.ScanC", Bond::InputStream__ScanC, nullptr},
	{"Bond.InputStream.ScanI", Bond::InputStream__ScanI, nullptr},
	{"Bond.InputStream.ScanUI", Bond::InputStream__ScanUI, nullptr},
	{"Bond.InputStream.ScanL", Bond::InputStream__ScanL, nullptr},
	{"Bond.InputStream.ScanUL", Bond::InputStream__ScanUL, nullptr},
	{"Bond.InputStream.ScanF", Bond::InputStream__ScanF, nullptr},
	{"Bond.InputStream.ScanD", Bond::InputStream__ScanD, nullptr},
	{"Bond.InputStream.Get", Bond::InputStream__Get, nullptr},
	{"Bond.InputStream.Read", Bond::InputStream__Read, nullptr},
	{"Bond.InputStream.GetFlags", Bond::InputStream__GetFlags, nullptr},
	{"Bond.InputStream.SetFlags", Bond::InputStream__SetFlags, nullptr},
	{"Bond.InputStream.UnsetFlags", Bond::InputStream__UnsetFlags, nullptr},
	{"Bond.InputStream.ClearFlags", Bond::InputStream__ClearFlags, nullptr},
	{"Bond.InputStream.GetPosition", Bond::InputStream__GetPosition, nullptr},
	{"Bond.InputStream.GetEndPosition", Bond::InputStream__GetEndPosition, nullptr},
	{"Bond.InputStream.SetPosition", Bond::InputStream__SetPosition, nullptr},
	{"Bond.InputStream.SetPositionFromEnd", Bond::InputStream__SetPositionFromEnd, nullptr},
	{"Bond.InputStream.AddOffset", Bond::InputStream__AddOffset, nullptr},
	{"Bond.InputStream.IsEof", Bond::InputStream__IsEof, nullptr},
	{"Bond.InputStream.HasError", Bond::InputStream__HasError, nullptr},
	{"Bond.InputStream.ClearError", Bond::InputStream__ClearError, nullptr},
	{"Bond.OutputStream.Close", Bond::OutputStream__Close, nullptr},
	{"Bond.OutputStream.Flush", Bond::OutputStream__Flush, nullptr},
	{"Bond.OutputStream.PrintStr", Bond::OutputStream__PrintStr, nullptr},
	{"Bond.OutputStream.PrintB", Bond::OutputStream__PrintB, nullptr},
	{"Bond.OutputStream.PrintC", Bond::OutputStream__PrintC, nullptr},
	{"Bond.OutputStream.PrintI", Bond::OutputStream__PrintI, nullptr},
	{"Bond.OutputStream.PrintUI", Bond::OutputStream__PrintUI, nullptr},
	{"Bond.OutputStream.PrintL", Bond::OutputStream__PrintL, nullptr},
	{"Bond.OutputStream.PrintUL", Bond::OutputStream__PrintUL, nullptr},
	{"Bond.OutputStream.PrintF", Bond::OutputStream__PrintF, nullptr},
	{"Bond.OutputStream.PrintD", Bond::OutputStream__PrintD, nullptr},
	{"Bond.OutputStream.Put", Bond::OutputStream__Put, nullptr},
	{"Bond.OutputStream.Write", Bond::OutputStream__Write, nullptr},
	{"Bond.OutputStream.GetFlags", Bond::OutputStream__GetFlags, nullptr},
	{"Bond.OutputStream.SetFlags", Bond::OutputStream__SetFlags, nullptr},
	{"Bond.OutputStream.UnsetFlags", Bond::OutputStream__UnsetFlags, nullptr},
	{"Bond.OutputStream.ClearFlags", Bond::OutputStream__ClearFlags, nullptr},
	{"Bond.OutputStream.GetPrecision", Bond::OutputStream__GetPrecision, nullptr},
	{"Bond.OutputStream.SetPrecision", Bond::OutputStream__SetPrecision, nullptr},
	{"Bond.OutputStream.GetWidth", Bond::OutputStream__GetWidth, nullptr},
	{"Bond.OutputStream.SetWidth", Bond::OutputStream__SetWidth, nullptr},
	{"Bond.OutputStream.GetPosition", Bond::OutputStream__GetPosition, nullptr},
	{"Bond.OutputStream.GetEndPosition", Bond::OutputStream__GetEndPosition, nullptr},
	{"Bond.OutputStream.SetPosition", Bond::OutputStream__SetPosition, nullptr},
	{"Bond.OutputStream.SetPositionFromEnd", Bond::OutputStream__SetPositionFromEnd, nullptr},
	{"Bond.OutputStream.AddOffset", Bond::OutputStream__AddOffset, nullptr},
	{"Bond.OutputStream.IsEof", Bond::OutputStream__IsEof, nullptr},
	{"Bond.OutputStream.HasError", Bond::OutputStream__HasError, nullptr},
	{"Bond.OutputStream.ClearError", Bond::OutputStream__ClearError, nullptr},
	{"Bond.StdIn", Bond::StdIn, nullptr},
	{"Bond.StdOut", Bond::StdOut, nullptr},
	{"Bond.StdErr", Bond::StdErr, nullptr},
	{"Bond.CreateInputStream", Bond::CreateInputStream, nullptr},
	{"Bond.CreateInputStreamCollected", Bond::CreateInputStreamCollected, nullptr},
	{"Bond.CreateInputStreamWithCollector", Bond::CreateInputStreamWithCollector, nullptr},
	{"Bond.FreeInputStream", Bond::FreeInputStream, nullptr},
	{"Bond.CreateOutputStream", Bond::CreateOutputStream, nullptr},
	{"Bond.CreateOutputStreamCollected", Bond::CreateOutputStreamCollected, nullptr},
	{"Bond.CreateOutputStreamWithCollector", Bond::CreateOutputStreamWithCollector, nullptr},
	{"Bond.FreeOutputStream", Bond::FreeOutputStream, nullptr},
	{nullptr, nullptr, nullptr}
};

const Bond::NativeBindingCollection IO_BINDING_COLLECTION =
{
	IO_BINDING_COLLECTION_FUNCTIONS,
	64
};

}
