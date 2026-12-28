#ifndef BOND_API_BINDNATIVE_H
#define BOND_API_BINDNATIVE_H

#include "bond/api/nativebinding.h"
#include "bond/vm/vm.h"

namespace Bond
{

/// \addtogroup api
/// @{

/// \brief Returns a NativeFunctionBinding that binds a native Bond function to a plain C++ function
/// or member function, whose parameters and return value are converted automatically.
///
/// \code
/// int32_t Damage(Entity *target, float amount);
/// int32_t Spawn(Bond::StackFrame &frame, const char *name);
///
/// const Bond::NativeFunctionBinding GAME_FUNCTIONS[] =
/// {
///     Bond::BindNative<&Damage>("Game.Damage"),
///     Bond::BindNative<&Spawn>("Game.Spawn"),
///     Bond::BindNative<&Vector3::Dot>("Vector3.Dot"),
///     Bond::BindNative<&Vector3::GetX>("Vector3.X.@get"),
/// };
/// \endcode
///
/// The C++ signature must match the declaration of the Bond function:
/// - Integers match any Bond integer type of the same size, regardless of signedness, and enums match
///   as their underlying type.
/// - Pointers match any pointer, since the types that they point to are not known at run time.
/// - Structs that are passed or returned by value must be trivially copyable, and match any struct of
///   the same size.
/// - A pointer to the object that a member function is called on is the first argument of the Bond
///   function, as it is for the methods, getters and setters of a native struct. Its type is that of
///   the class that declares the member function, which may be a base of the class it is named
///   through. If the two have different addresses within an object, use a plain function instead.
/// - The first parameter may be a `StackFrame &`, which receives the stack frame of the invocation
///   and does not correspond to a parameter of the Bond function. It gives access to the VM, the user
///   data and the Collectors. Other references are not supported.
///
/// The signature is checked by CboLoader::Load(), which throws a Bond::Exception if it does not match.
/// It is not checked again by the calls, so always use the returned binding as a whole. In
/// particular, do not copy its mFunction to another binding.
///
/// A function that is already a NativeFunction, i.e. `void (StackFrame &)`, is bound as it is. Such a
/// function validates its own arguments, so its signature is not checked.
///
/// The binding is a constant expression, so tables of bindings can be initialized statically.
/// \tparam FUNCTION Pointer to the function or member function. Use a static_cast to select one of
///         several overloads. Visual C++ does not accept a function imported from a DLL.
/// \param name The fully qualified name of the Bond function with its elements separated by the '.'
///        character, e.g. "Namespace.Function".
/// \param userData The value of NativeFunctionBinding::mUserData.
/// \sa FunctionRef, NativeFunctionBinding
template <auto FUNCTION>
constexpr NativeFunctionBinding BindNative(const char *name, void *userData = nullptr);

/// @}

}

#include "bond/private/bindnative.h"

#endif
