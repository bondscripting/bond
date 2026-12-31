#include "framework/asserts.h"
#include "framework/testsemanticanalyzerframework.h"
#include "framework/testparserframework.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/io/memoryoutputstream.h"
#include <cstring>

DEFINE_SEMANTICANALYZER_TEST(Namespaces, "scripts/parser_Namespaces.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::SymbolTable &table = analyzer.GetSymbolTable();
	const Bond::Symbol *globalScope = table.GetGlobalScope();

	const Bond::Symbol *outerSpace = globalScope->FindSymbol("OuterSpace");
	ASSERT_MESSAGE(outerSpace != nullptr, "Failed to find symbol 'OuterSpace'.");
	ASSERT_MESSAGE(outerSpace->GetSymbolType() == Bond::Symbol::TYPE_NAMESPACE, "Expected 'OuterSpace' to be a namespace.");

	const Bond::Symbol *firstInnerSpace = outerSpace->FindSymbol("FirstInnerSpace");
	ASSERT_MESSAGE(firstInnerSpace != nullptr, "Failed to find symbol 'FirstInnerSpace'.");

	const Bond::Symbol *secondInnerSpace = outerSpace->FindSymbol("SecondInnerSpace");
	ASSERT_MESSAGE(secondInnerSpace != nullptr, "Failed to find symbol 'SecondInnerSpace'.");
}


DEFINE_SEMANTICANALYZER_TEST(Enums, "scripts/parser_Enums.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::SymbolTable &table = analyzer.GetSymbolTable();
	const Bond::Symbol *globalScope = table.GetGlobalScope();

	const Bond::Symbol *empty = globalScope->FindSymbol("Empty");
	ASSERT_MESSAGE(empty != nullptr, "Failed to find symbol 'Empty'.");
	ASSERT_MESSAGE(empty->GetSymbolType() == Bond::Symbol::TYPE_ENUM, "Expected 'Empty' to be an enum.");

	const Bond::Symbol *eighth = globalScope->FindSymbol("EIGHTH");
	ASSERT_MESSAGE(eighth != nullptr, "Failed to find symbol 'EIGHTH'.");
	ASSERT_MESSAGE(eighth->GetSymbolType() == Bond::Symbol::TYPE_VALUE, "Expected 'EIGHTH' to be a value.");

	const Bond::Enumerator *enumerator = Bond::CastNode<Bond::Enumerator>(eighth);
	ASSERT_MESSAGE(enumerator != nullptr, "Expected 'EIGHTH' to be an enumerator.");

	const Bond::TypeAndValue *tav = enumerator->GetTypeAndValue();
	ASSERT_MESSAGE(tav != nullptr, "Expected 'EIGHTH' to have a type and value.");
	ASSERT_MESSAGE(tav->GetTypeDescriptor().GetPrimitiveType() == Bond::Token::KEY_INT,
		"Expected 'EIGHTH' to have an integer value.");
	ASSERT_MESSAGE(tav->GetIntValue() == 5, "Expected 'EIGHTH' to have the value 5");

	struct EnumeratorCase { const char *name; int32_t value; };
	const EnumeratorCase CASES[] =
	{
		{"SEVENTH", 2},
		// sizeof<int const *const[234]> is 234 pointers.
		{"NINTH", int32_t(234 * Bond::GetPointerSizeInBytes(Bond::BOND_NATIVE_POINTER_SIZE))},
	};

	for (const EnumeratorCase &c : CASES)
	{
		const Bond::Enumerator *e = Bond::CastNode<Bond::Enumerator>(globalScope->FindSymbol(c.name));
		ASSERT_FORMAT(e != nullptr, "Expected '%s' to be an enumerator.", c.name);
		const Bond::TypeAndValue *eTav = e->GetTypeAndValue();
		ASSERT_FORMAT((eTav != nullptr) && eTav->IsValueDefined(), "Expected '%s' to have a value.", c.name);
		ASSERT_FORMAT(eTav->GetIntValue() == c.value, "Expected '%s' to be %" BOND_PRId32 ", but was %" BOND_PRId32 ".",
			c.name, c.value, eTav->GetIntValue());
	}
}


DEFINE_SEMANTICANALYZER_TEST(FunctionDefinitions, "scripts/parser_FunctionDefinitions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::SymbolTable &table = analyzer.GetSymbolTable();
	const Bond::Symbol *globalScope = table.GetGlobalScope();

	const Bond::Symbol *symbol = globalScope->FindSymbol("VoidOneParameter");
	ASSERT_MESSAGE(symbol != nullptr, "Failed to find symbol 'VoidOneParameter'.");
	ASSERT_MESSAGE(symbol->GetSymbolType() == Bond::Symbol::TYPE_FUNCTION, "Expected 'VoidOneParameter' to be a function.");
	const Bond::FunctionDefinition *function = Bond::CastNode<Bond::FunctionDefinition>(symbol);
	ASSERT_MESSAGE(function != nullptr, "Expected 'VoidOneParameter' to be a function definition.");
	ASSERT_MESSAGE(function->GetBody() == nullptr, "Expected 'VoidOneParameter' to have no body.");

	symbol = globalScope->FindSymbol("ComplexFunctionPrototype2");
	ASSERT_MESSAGE(symbol != nullptr, "Failed to find symbol 'ComplexFunctionPrototype2'.");
	ASSERT_MESSAGE(symbol->GetSymbolType() == Bond::Symbol::TYPE_FUNCTION, "Expected 'ComplexFunctionPrototype2' to be a function.");
	function = Bond::CastNode<Bond::FunctionDefinition>(symbol);
	ASSERT_MESSAGE(function != nullptr, "Expected 'ComplexFunctionPrototype2' to be a function definition.");
	ASSERT_MESSAGE(function->GetBody() != nullptr, "Expected 'ComplexFunctionPrototype2' to have a body.");
}


DEFINE_SEMANTICANALYZER_TEST(Initializers, "scripts/parser_Initializers.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(Structs, "scripts/parser_Structs.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::SymbolTable &table = analyzer.GetSymbolTable();
	const Bond::Symbol *globalScope = table.GetGlobalScope();

	const Bond::Symbol *structSymbol = globalScope->FindSymbol("DataAndFunctions");
	ASSERT_MESSAGE(structSymbol != nullptr, "Failed to find symbol 'DataAndFunctions'.");
	ASSERT_MESSAGE(structSymbol->GetSymbolType() == Bond::Symbol::TYPE_STRUCT, "Expected 'DataAndFunctions' to be a struct.");

	const Bond::Symbol *memberSymbol = structSymbol->FindSymbol("x");
	ASSERT_MESSAGE(memberSymbol != nullptr, "Failed to find symbol 'x'.");
	ASSERT_MESSAGE(memberSymbol->GetSymbolType() == Bond::Symbol::TYPE_VALUE, "Expected 'x' to be a value.");

	memberSymbol = structSymbol->FindSymbol("DoStuff");
	ASSERT_MESSAGE(memberSymbol != nullptr, "Failed to find symbol 'DoStuff'.");
	ASSERT_MESSAGE(memberSymbol->GetSymbolType() == Bond::Symbol::TYPE_FUNCTION, "Expected 'DoStuff to be a function.");
}


DEFINE_SEMANTICANALYZER_TEST(IfStatements, "scripts/parser_IfStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(WhileStatements, "scripts/parser_WhileStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(ForStatements, "scripts/parser_ForStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(SwitchStatements, "scripts/parser_SwitchStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(JumpStatements, "scripts/parser_JumpStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(FunctionDeclarations, "scripts/parser_FunctionDeclarations.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::SymbolTable &table = analyzer.GetSymbolTable();
	const Bond::Symbol *globalScope = table.GetGlobalScope();

	const Bond::Symbol *symbol = globalScope->FindSymbol("ComplexFunctionPrototype");
	ASSERT_MESSAGE(symbol != nullptr, "Failed to find symbol 'ComplexFunctionPrototype'.");
	ASSERT_MESSAGE(symbol->GetSymbolType() == Bond::Symbol::TYPE_FUNCTION, "Expected 'ComplexFunctionPrototype' to be a function.");
	const Bond::FunctionDefinition *function = Bond::CastNode<Bond::FunctionDefinition>(symbol);
	ASSERT_MESSAGE(function != nullptr, "Expected 'ComplexFunctionPrototype' to be a function definition.");
	ASSERT_MESSAGE(function->GetBody() == nullptr, "Expected 'ComplexFunctionPrototype' to have no body.");
	ASSERT_MESSAGE(function->IsNative(), "Expected 'ComplexFunctionPrototype' to be native.");

	auto getFunction = [globalScope](const char *name) -> const Bond::FunctionDefinition *
	{
		return Bond::CastNode<Bond::FunctionDefinition>(globalScope->FindSymbol(name));
	};

	// VoidNoParameters: native, returns void, no parameters.
	const Bond::FunctionDefinition *voidNoParameters = getFunction("VoidNoParameters");
	ASSERT_MESSAGE(voidNoParameters != nullptr, "Failed to find function 'VoidNoParameters'.");
	ASSERT_MESSAGE(voidNoParameters->IsNative(), "Expected 'VoidNoParameters' to be native.");
	ASSERT_MESSAGE(voidNoParameters->GetPrototype()->GetReturnType()->IsVoidType(),
		"Expected 'VoidNoParameters' to return void.");
	ASSERT_MESSAGE(voidNoParameters->GetPrototype()->GetParameterList() == nullptr,
		"Expected 'VoidNoParameters' to have no parameters.");

	// VoidOneParameter: one int parameter named 'arg'.
	const Bond::FunctionDefinition *voidOneParameter = getFunction("VoidOneParameter");
	ASSERT_MESSAGE(voidOneParameter != nullptr, "Failed to find function 'VoidOneParameter'.");
	ASSERT_MESSAGE(voidOneParameter->IsNative(), "Expected 'VoidOneParameter' to be native.");
	const Bond::Parameter *param = voidOneParameter->GetPrototype()->GetParameterList();
	ASSERT_MESSAGE(param != nullptr, "Expected 'VoidOneParameter' to have a parameter.");
	ASSERT_MESSAGE(param->GetName()->GetText() == "arg", "Expected the parameter to be named 'arg'.");
	ASSERT_MESSAGE(param->GetTypeDescriptor()->IsValueType() &&
		(param->GetTypeDescriptor()->GetPrimitiveType() == Bond::Token::KEY_INT),
		"Expected 'arg' to be an int.");
	ASSERT_MESSAGE(Bond::NextNode(param) == nullptr, "Expected 'VoidOneParameter' to have exactly one parameter.");

	// VoidTwoParameters: 'arg1' then 'arg2'.
	const Bond::FunctionDefinition *voidTwoParameters = getFunction("VoidTwoParameters");
	ASSERT_MESSAGE(voidTwoParameters != nullptr, "Failed to find function 'VoidTwoParameters'.");
	param = voidTwoParameters->GetPrototype()->GetParameterList();
	ASSERT_MESSAGE((param != nullptr) && (param->GetName()->GetText() == "arg1"), "Expected the first parameter to be 'arg1'.");
	param = Bond::NextNode(param);
	ASSERT_MESSAGE((param != nullptr) && (param->GetName()->GetText() == "arg2"), "Expected the second parameter to be 'arg2'.");
	ASSERT_MESSAGE(Bond::NextNode(param) == nullptr, "Expected 'VoidTwoParameters' to have exactly two parameters.");

	// const char *ComplexFunctionPrototype(const float [2] *arg1, Identifier * const * arg2)
	const Bond::FunctionPrototype *prototype = function->GetPrototype();
	const Bond::TypeDescriptor *returnType = prototype->GetReturnType();
	ASSERT_MESSAGE(returnType->IsPointerLikeType(), "Expected the return type to be a pointer.");
	const Bond::TypeDescriptor returnPointee = returnType->GetDereferencedType();
	ASSERT_MESSAGE(returnPointee.IsConst() && (returnPointee.GetPrimitiveType() == Bond::Token::KEY_CHAR),
		"Expected the return type to point to a const char.");

	param = prototype->GetParameterList();
	ASSERT_MESSAGE((param != nullptr) && (param->GetName()->GetText() == "arg1"), "Expected the first parameter to be 'arg1'.");
	const Bond::TypeDescriptor *arg1Type = param->GetTypeDescriptor();
	ASSERT_MESSAGE(arg1Type->IsPointerLikeType() && !arg1Type->IsArrayType(), "Expected 'arg1' to be a pointer.");
	const Bond::TypeDescriptor arg1Pointee = arg1Type->GetDereferencedType();
	ASSERT_MESSAGE(arg1Pointee.IsArrayType(), "Expected 'arg1' to point to an array.");
	ASSERT_MESSAGE(arg1Pointee.GetLengthExpressionList()->GetTypeAndValue().GetUIntValue() == 2,
		"Expected 'arg1' to point to an array of length 2.");
	const Bond::TypeDescriptor arg1Element = arg1Pointee.GetDereferencedType();
	ASSERT_MESSAGE(arg1Element.IsConst() && (arg1Element.GetPrimitiveType() == Bond::Token::KEY_FLOAT),
		"Expected 'arg1' to point to an array of const float.");

	param = Bond::NextNode(param);
	ASSERT_MESSAGE((param != nullptr) && (param->GetName()->GetText() == "arg2"), "Expected the second parameter to be 'arg2'.");
	const Bond::TypeDescriptor *arg2Type = param->GetTypeDescriptor();
	ASSERT_MESSAGE(arg2Type->IsPointerLikeType() && !arg2Type->IsConst(), "Expected 'arg2' to be a non-const pointer.");
	const Bond::TypeDescriptor arg2Pointee = arg2Type->GetDereferencedType();
	ASSERT_MESSAGE(arg2Pointee.IsPointerLikeType() && arg2Pointee.IsConst(), "Expected 'arg2' to point to a const pointer.");
	const Bond::TypeDescriptor arg2Target = arg2Pointee.GetDereferencedType();
	const Bond::Symbol *identifier = globalScope->FindSymbol("Identifier");
	ASSERT_MESSAGE((identifier != nullptr) && (identifier->GetSymbolType() == Bond::Symbol::TYPE_ENUM),
		"Expected 'Identifier' to be an enum.");
	ASSERT_MESSAGE(arg2Target.IsValueType() && (arg2Target.GetTypeSpecifier()->GetDefinition() == identifier),
		"Expected 'arg2' to point to a const pointer to 'Identifier'.");
	ASSERT_MESSAGE(Bond::NextNode(param) == nullptr, "Expected 'ComplexFunctionPrototype' to have exactly two parameters.");
}


DEFINE_SEMANTICANALYZER_TEST(DeclarativeAndExpressionStatements, "scripts/parser_DeclarativeAndExpressionStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(UsingStatements, "scripts/parser_UsingStatements.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(Expressions, "scripts/parser_Expressions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(PrintEdgeCases, "scripts/parser_PrintEdgeCases.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(OperatorPrecedence, "scripts/parser_OperatorPrecedence.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::Symbol *globalScope = analyzer.GetSymbolTable().GetGlobalScope();

	auto getValue = [globalScope](const char *name) -> const Bond::TypeAndValue *
	{
		const Bond::Symbol *symbol = globalScope->FindSymbol(name);
		const Bond::TypeAndValue *tav = (symbol != nullptr) ? symbol->GetTypeAndValue() : nullptr;
		return ((tav != nullptr) && tav->IsValueDefined()) ? tav : nullptr;
	};

	struct IntCase { const char *name; int32_t value; };
	const IntCase INT_CASES[] =
	{
		{"P1", 7},
		{"P2", -4},
		{"P3", 32},
		{"P4", 3},
		{"P7", 2},
		{"P8", -6},
	};

	for (const IntCase &c : INT_CASES)
	{
		const Bond::TypeAndValue *tav = getValue(c.name);
		ASSERT_FORMAT(tav != nullptr, "Expected '%s' to have a constant value.", c.name);
		ASSERT_FORMAT(tav->GetIntValue() == c.value, "Expected '%s' to be %" BOND_PRId32 ", but was %" BOND_PRId32 ".",
			c.name, c.value, tav->GetIntValue());
	}

	const Bond::TypeAndValue *p5 = getValue("P5");
	ASSERT_MESSAGE((p5 != nullptr) && p5->GetBoolValue(), "Expected 'P5' to be true.");

	// (true || false) && false would be false.
	const Bond::TypeAndValue *p6 = getValue("P6");
	ASSERT_MESSAGE((p6 != nullptr) && p6->GetBoolValue(), "Expected 'P6' to be true.");
}


DEFINE_SEMANTICANALYZER_TEST(IncludeDirectives, "scripts/parser_IncludeDirectives.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(UsingErrors, "scripts/sanalyzer_UsingErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::USING_NAMESPACE_REQUIRES_NAMESPACE_KEYWORD, Bond::Token::IDENTIFIER, 38},
		{Bond::CompilerError::EXPECTED_NAMESPACE, Bond::Token::IDENTIFIER, 42},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 47},
		{Bond::CompilerError::AMBIGUOUS_SYMBOL_REFERENCE, Bond::Token::IDENTIFIER, 53},
		{Bond::CompilerError::AMBIGUOUS_SYMBOL_REFERENCE, Bond::Token::IDENTIFIER, 73},
	};
	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(UsingLookup, "scripts/sanalyzer_UsingLookup.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(TypeSpecifierErrors, "scripts/sanalyzer_TypeSpecifierErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::SYMBOL_IS_NOT_A_TYPE, Bond::Token::IDENTIFIER, 5},
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 6},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(NativeStubErrors, "scripts/sanalyzer_NativeStubErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_NATIVE_STRUCT_STUB, Bond::Token::IDENTIFIER, 6},
		{Bond::CompilerError::NATIVE_STRUCT_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 7},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(ScopeOrderErrors, "scripts/sanalyzer_ScopeOrderErrors.bond")
{
	// Local scopes are built in source order: names are only visible after their declaration.
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 18},
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 24},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 31},
		{Bond::CompilerError::SYMBOL_IS_NOT_A_TYPE, Bond::Token::IDENTIFIER, 37},
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 42},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(TypeEvaluationErrors, "scripts/sanalyzer_TypeEvaluationErrors.bond")
{
	// Focus on expression type evaluation erros.
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 16},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 17},
		{Bond::CompilerError::NON_CONST_MEMBER_FUNCTION_REQUEST, Bond::Token::IDENTIFIER, 18},
		{Bond::CompilerError::NON_CONST_MEMBER_FUNCTION_REQUEST, Bond::Token::IDENTIFIER, 19},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 38},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 39},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::ASSIGN, 40},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::ASSIGN_SHIFT_LEFT, 41},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::ASSIGN_MOD, 42},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_PLUS, 43},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_PLUS, 44},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::ASSIGN_DIV, 45},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_LOGICAL_OR, 46},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_AMP, 47},
		{Bond::CompilerError::INVALID_COMPARISON, Bond::Token::OP_LT, 48},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_MINUS, 49},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_LOGICAL_NOT, 50},
		{Bond::CompilerError::INVALID_TYPE_FOR_POINTER_OPERATOR, Bond::Token::OP_STAR, 51},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_BIT_NOT, 52},
		{Bond::CompilerError::INVALID_TYPE_FOR_OPERATOR, Bond::Token::OP_INC, 53},
		{Bond::CompilerError::INVALID_TYPE_FOR_POINTER_OPERATOR, Bond::Token::OP_ARROW, 54},
		{Bond::CompilerError::NON_STRUCT_MEMBER_REQUEST, Bond::Token::IDENTIFIER, 55},
		{Bond::CompilerError::INVALID_MEMBER_REQUEST, Bond::Token::IDENTIFIER, 56},
		{Bond::CompilerError::INVALID_TYPE_FOR_INDEX_OPERATOR, Bond::Token::OBRACKET, 57},
		{Bond::CompilerError::INVALID_TYPE_FOR_POINTER_OPERATOR, Bond::Token::OBRACKET, 58},
		{Bond::CompilerError::EXPRESSION_IS_NOT_CALLABLE, Bond::Token::OPAREN, 59},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::KEY_INT, 60},
		{Bond::CompilerError::INVALID_SYMBOL_IN_EXPRESSION, Bond::Token::IDENTIFIER, 61},
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 62},
		{Bond::CompilerError::TERNARY_OPERAND_TYPE_MISMATCH, Bond::Token::OP_TERNARY, 63},
		{Bond::CompilerError::NON_LVALUE_TYPE, Bond::Token::OP_AMP, 64},
		{Bond::CompilerError::NON_LVALUE_ASSIGNMENT, Bond::Token::ASSIGN, 64},
		{Bond::CompilerError::VOID_POINTER_DEREFERENCE, Bond::Token::OP_STAR, 65},
		{Bond::CompilerError::UNINITIALIZED_CONST, Bond::Token::IDENTIFIER, 67},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 68},
		{Bond::CompilerError::SYMBOL_IS_NOT_DEFINED, Bond::Token::IDENTIFIER, 77},
		{Bond::CompilerError::INCORRECT_NUMBER_OF_ARGS, Bond::Token::OPAREN, 78},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::IDENTIFIER, 79},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 80},
		{Bond::CompilerError::NON_CONST_MEMBER_FUNCTION_REQUEST, Bond::Token::IDENTIFIER, 81},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::IDENTIFIER, 84},
		{Bond::CompilerError::NON_LVALUE_TYPE, Bond::Token::OP_AMP, 86},
		{Bond::CompilerError::UNASSIGNABLE_TYPE, Bond::Token::ASSIGN, 88},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 93},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 94},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 95},
		{Bond::CompilerError::INVALID_COMPARISON, Bond::Token::OP_EQUAL, 96},
		{Bond::CompilerError::INVALID_COMPARISON, Bond::Token::OP_LT, 97},
		{Bond::CompilerError::TERNARY_OPERAND_TYPE_MISMATCH, Bond::Token::OP_TERNARY, 98},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 104},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 105},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 106},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 107},
		{Bond::CompilerError::INVALID_POINTER_SUBTRACTION, Bond::Token::OP_MINUS, 108},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(TypeEvaluationErrors2, "scripts/sanalyzer_TypeEvaluationErrors2.bond")
{
	// Focus on remaining type evaluation erros.
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::ENUMERATOR_VALUE_IS_NOT_CONST_INTEGER, Bond::Token::CONST_FLOAT, 3},
		{Bond::CompilerError::ENUMERATOR_VALUE_IS_NOT_CONST_INTEGER, Bond::Token::CONST_BOOL, 4},
		{Bond::CompilerError::NON_CONST_DECLARATION, Bond::Token::IDENTIFIER, 16},
		{Bond::CompilerError::RECURSIVE_STRUCT, Bond::Token::IDENTIFIER, 18},
		{Bond::CompilerError::RECURSIVE_STRUCT, Bond::Token::IDENTIFIER, 19},
		{Bond::CompilerError::RECURSIVE_STRUCT, Bond::Token::IDENTIFIER, 20},
		{Bond::CompilerError::RECURSIVE_STRUCT, Bond::Token::IDENTIFIER, 22},
		{Bond::CompilerError::SWITCH_LABEL_IS_NOT_CONST_INTEGER, Bond::Token::CONST_FLOAT, 42},
		{Bond::CompilerError::SWITCH_LABEL_IS_NOT_CONST_INTEGER, Bond::Token::CONST_BOOL, 44},
		{Bond::CompilerError::SWITCH_CONTROL_IS_NOT_INTEGER, Bond::Token::OP_LT, 40},
		{Bond::CompilerError::IF_CONDITION_IS_NOT_BOOLEAN, Bond::Token::OP_PLUS, 48},
		{Bond::CompilerError::WHILE_CONDITION_IS_NOT_BOOLEAN, Bond::Token::ASSIGN_MINUS, 49},
		{Bond::CompilerError::FOR_CONDITION_IS_NOT_BOOLEAN, Bond::Token::OP_PLUS, 50},
		{Bond::CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, Bond::Token::OP_INC, 52},
		{Bond::CompilerError::FUNCTION_CALL_IN_CONST_EXPRESSION, Bond::Token::OPAREN, 52},
		{Bond::CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, Bond::Token::COMMA, 52},
		{Bond::CompilerError::MISSING_BRACES_IN_INITIALIZER, Bond::Token::CONST_INT, 53},
		{Bond::CompilerError::MISSING_BRACES_IN_INITIALIZER, Bond::Token::CONST_INT, 53},
		{Bond::CompilerError::BRACES_AROUND_SCALAR_INITIALIZER, Bond::Token::OBRACE, 54},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::CONST_BOOL, 55},
		{Bond::CompilerError::BRACES_AROUND_SCALAR_INITIALIZER, Bond::Token::OBRACE, 56},
		{Bond::CompilerError::THIS_IN_NON_MEMBER_FUNCTION, Bond::Token::KEY_THIS, 57},
		{Bond::CompilerError::CANNOT_INITIALIZE_NATIVE_TYPE_WITH_INITIALIZER_LIST, Bond::Token::OBRACE, 58},
		{Bond::CompilerError::TOO_MANY_INITIALIZERS, Bond::Token::CONST_INT, 60},
		{Bond::CompilerError::TERNARY_CONDITION_IS_NOT_BOOLEAN, Bond::Token::OP_PLUS, 61},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(TypeEvaluation, "scripts/sanalyzer_TypeEvaluation.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(ValueEvaluationErrors,"scripts/sanalyzer_ValueEvaluationErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_STRUCT_SIZE, Bond::Token::CONST_INT, 3},
		{Bond::CompilerError::INVALID_STRUCT_ALIGNMENT, Bond::Token::CONST_INT, 4},
		{Bond::CompilerError::STRUCT_SIZE_ALIGNMENT_MISMATCH, Bond::Token::CONST_INT, 5},
		{Bond::CompilerError::ARRAY_SIZE_IS_ZERO, Bond::Token::IDENTIFIER, 12},
		{Bond::CompilerError::ARRAY_SIZE_IS_NOT_CONST_INTEGER, Bond::Token::IDENTIFIER, 13},
		{Bond::CompilerError::ARRAY_SIZE_IS_UNSPECIFIED, Bond::Token::KEY_INT, 14},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::OP_MINUS, 21},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::OP_MINUS, 24},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::OP_MINUS, 27},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::IDENTIFIER, 28},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::IDENTIFIER, 29},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::OP_MINUS, 30},
		{Bond::CompilerError::ARRAY_SIZE_IS_NEGATIVE, Bond::Token::OP_MINUS, 31},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(ValueEvaluationErrors2, "scripts/sanalyzer_ValueEvaluationErrors2.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::CANNOT_RESOLVE_SYMBOL_VALUE, Bond::Token::IDENTIFIER, 5},
		{Bond::CompilerError::CANNOT_RESOLVE_SYMBOL_VALUE, Bond::Token::IDENTIFIER, 10},
		{Bond::CompilerError::CANNOT_RESOLVE_SYMBOL_VALUE, Bond::Token::IDENTIFIER, 14},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(UndefinedDivisionErrors, "scripts/sanalyzer_UndefinedDivisionErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::ENUMERATOR_VALUE_IS_NOT_CONST_INTEGER, Bond::Token::OP_DIV, 3},
		{Bond::CompilerError::ARRAY_SIZE_IS_NOT_CONST_INTEGER, Bond::Token::OP_MOD, 8},
		{Bond::CompilerError::SWITCH_LABEL_IS_NOT_CONST_INTEGER, Bond::Token::OP_DIV, 14},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(UndefinedDivision, "scripts/sanalyzer_UndefinedDivision.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(LossyConversions1, "scripts/sanalyzer_LossyConversions1.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 4},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 5},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 7},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 8},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 9},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 11},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 12},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 13},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 15},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 16},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 17},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 19},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 20},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 22},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 23},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 24},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 26},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 27},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 28},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 30},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 31},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 32},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 34},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 35},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 37},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 38},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 39},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 41},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 42},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 44},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 45},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 47},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 48},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 50},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 51},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 52},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 54},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 55},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 57},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 58},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_UINT, 60},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 62},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 63},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 64},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 66},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 67},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 68},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 70},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 71},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 72},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 74},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 76},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 77},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 78},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 80},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 81},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 83},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 84},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(LossyConversions2, "scripts/sanalyzer_LossyConversions2.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_ULONG, 4},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 6},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 7},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 8},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 10},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 11},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 12},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::OP_MINUS, 14},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 16},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 17},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 19},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 20},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_UINT, 22},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 23},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 24},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 25},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 27},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 28},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_LONG, 30},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 31},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 32},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(LossyConversions3, "scripts/sanalyzer_LossyConversions3.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_INT, 3},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 4},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 5},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 6},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 7},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_LONG, 8},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::ASSIGN, 9},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(LosslessConversions, "scripts/sanalyzer_LosslessConversions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(SignednessErrors,"scripts/sanalyzer_SignednessErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_PLUS, 5},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_MINUS, 6},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_STAR, 7},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_DIV, 8},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_MOD, 9},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_AMP, 10},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_BIT_OR, 11},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_BIT_XOR, 12},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_LT, 13},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_LTE, 14},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_GT, 15},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_GTE, 16},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_EQUAL, 17},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_NOT_EQUAL, 18},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_LT, 19},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_EQUAL, 20},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_PLUS, 21},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_PLUS, 22},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_LT, 23},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_PLUS, 24},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_MINUS, 25},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_MULT, 26},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_DIV, 27},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_MOD, 28},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_BIT_AND, 29},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_BIT_OR, 30},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_BIT_XOR, 31},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_PLUS, 32},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::ASSIGN_PLUS, 33},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_TERNARY, 34},
		{Bond::CompilerError::SIGNED_UNSIGNED_MISMATCH, Bond::Token::OP_TERNARY, 35},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(Signedness, "scripts/sanalyzer_Signedness.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(ValidationErrors, "scripts/sanalyzer_ValidationErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNTERMINATED_SWITCH_SECTION, Bond::Token::KEY_CASE, 5},
		{Bond::CompilerError::INVALID_BREAK, Bond::Token::KEY_BREAK, 17},
		{Bond::CompilerError::INVALID_CONTINUE, Bond::Token::KEY_CONTINUE, 21},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 25},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 37},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 46},
		{Bond::CompilerError::UNREACHABLE_CODE, Bond::Token::ASSIGN, 68},
		{Bond::CompilerError::UNREACHABLE_CODE, Bond::Token::ASSIGN, 81},
		{Bond::CompilerError::UNREACHABLE_CODE, Bond::Token::ASSIGN, 94},
		{Bond::CompilerError::UNREACHABLE_CODE, Bond::Token::ASSIGN, 109},
		{Bond::CompilerError::INVALID_RETURN_TYPE_CONVERSION, Bond::Token::KEY_RETURN, 115},
		{Bond::CompilerError::DECLARATION_OF_UNDEFINED_SIZE, Bond::Token::IDENTIFIER, 120},
		{Bond::CompilerError::RETURN_OF_UNDEFINED_SIZE, Bond::Token::IDENTIFIER, 122},
		{Bond::CompilerError::DECLARATION_OF_UNDEFINED_SIZE, Bond::Token::IDENTIFIER, 122},
		{Bond::CompilerError::DECLARATION_OF_UNDEFINED_SIZE, Bond::Token::IDENTIFIER, 124},
		{Bond::CompilerError::ASSIGNMENT_OF_UNDEFINED_SIZE, Bond::Token::ASSIGN, 125},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OBRACKET, 125},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_PLUS, 126},
		{Bond::CompilerError::DUPLICATE_DEFAULT_IN_SWITCH, Bond::Token::KEY_SWITCH, 131},
		{Bond::CompilerError::DUPLICATE_CASE_IN_SWITCH, Bond::Token::KEY_SWITCH, 142},
		{Bond::CompilerError::TOO_MANY_INITIALIZERS, Bond::Token::CONST_INT, 153},
		{Bond::CompilerError::TOO_MANY_INITIALIZERS, Bond::Token::CONST_STRING, 158},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::ASSIGN, 164},
		{Bond::CompilerError::MISSING_RETURN_VALUE, Bond::Token::KEY_RETURN, 169},
		{Bond::CompilerError::INVALID_RETURN_TYPE_CONVERSION, Bond::Token::KEY_RETURN, 174},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 177},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 186},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::OP_TERNARY, 197},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::OP_TERNARY, 198},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 201},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 217},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 235},
		{Bond::CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, Bond::Token::IDENTIFIER, 249},
		{Bond::CompilerError::UNREACHABLE_CODE, Bond::Token::ASSIGN, 270},
	};
	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(Validation, "scripts/sanalyzer_Validation.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(IncludeLibraries, "scripts/sanalyzer_IncludeLibraries.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(IncludeUserFile, "scripts/sanalyzer_IncludeUser.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(IncludeCycle, "scripts/sanalyzer_IncludeCycleA.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(IncludeMissing, "scripts/sanalyzer_IncludeMissing.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INCLUDE_FILE_NOT_FOUND, Bond::Token::CONST_STRING, 1},
	};
	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_MESSAGE(
		strcmp(errorBuffer.GetEntry(0).GetContext()->GetFileName(), "scripts/sanalyzer_IncludeMissing.bond") == 0,
		"Expected the error to be reported in the including file.");
}


DEFINE_SEMANTICANALYZER_TEST(InputFileMissing, "scripts/./does_not_exist.bond")
{
	ASSERT_FORMAT(errorBuffer.GetNumErrors() == 1, "Expected 1 error, but got %d.", int(errorBuffer.GetNumErrors()));
	const Bond::CompilerError &error = errorBuffer.GetEntry(0);
	ASSERT_MESSAGE(error.GetType() == Bond::CompilerError::INPUT_FILE_NOT_FOUND, "Expected INPUT_FILE_NOT_FOUND.");
	ASSERT_MESSAGE(error.GetContext() == nullptr, "Expected no context for a missing input file.");

	char buffer[256];
	Bond::MemoryOutputStream stream(buffer, Bond::Stream::pos_t(sizeof(buffer)));
	error.Print(stream);
	const Bond::StringView actual(buffer, size_t(stream.GetPosition()));
	const Bond::StringView expected("error : Failed to open input file 'scripts/does_not_exist.bond'. [INPUT_FILE_NOT_FOUND]");
	ASSERT_FORMAT(actual == expected, "Expected message \"%.*s\", but was \"%.*s\".",
		int(expected.size()), expected.data(), int(actual.size()), actual.data());
}


DEFINE_SEMANTICANALYZER_TEST(IncludeRelative, "scripts/sanalyzer_IncludeRelative.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(IncludeSpellings, "scripts/sanalyzer_IncludeSpellings.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_MULTI_TEST(InputFileSpellings, "scripts/sanalyzer_IncludeUser.bond", "./scripts/sanalyzer_IncludeUserHelper.bond")
{
	// The explicit input file is also included by the first file, with a different spelling.
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_MULTI_TEST(MultiFileSymbols, "scripts/sanalyzer_MultiFileA.bond", "scripts/sanalyzer_MultiFileB.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_MULTI_TEST(MultiFileDuplicateErrors, "scripts/sanalyzer_DuplicateErrorsA.bond", "scripts/sanalyzer_DuplicateErrorsB.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 1},
	};
	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_MESSAGE(
		strcmp(errorBuffer.GetEntry(0).GetContext()->GetFileName(), "scripts/sanalyzer_DuplicateErrorsB.bond") == 0,
		"Expected the error to be reported in the later file.");
}


DEFINE_SEMANTICANALYZER_TEST(IncludeDuplicateErrors, "scripts/sanalyzer_IncludeDuplicateErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 1},
	};
	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
	ASSERT_MESSAGE(
		strcmp(errorBuffer.GetEntry(0).GetContext()->GetFileName(), "scripts/sanalyzer_DuplicateErrorsB.bond") == 0,
		"Expected the error to be reported in the included file.");
}


DEFINE_SEMANTICANALYZER_TEST(LossyConversions4, "scripts/sanalyzer_LossyConversions4.bond")
{
	// Lossy conversions at call arguments, in return statements and in initializer lists.
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 9},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 10},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 11},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_INT, 12},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::KEY_RETURN, 15},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::KEY_RETURN, 16},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::KEY_RETURN, 17},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::KEY_RETURN, 18},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 22},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::CONST_INT, 22},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 23},
		{Bond::CompilerError::LOSSY_CONVERSION, Bond::Token::IDENTIFIER, 24},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(DuplicateSymbolErrors, "scripts/sanalyzer_DuplicateSymbolErrors.bond")
{
	// Struct member functions are visited before member variables, so line 12 precedes line 10.
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 2},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 5},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 12},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 10},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 14},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 18},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 22},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(DuplicateLocalErrors, "scripts/sanalyzer_DuplicateLocalErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 1},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 5},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 11},
		{Bond::CompilerError::DUPLICATE_SYMBOL, Bond::Token::IDENTIFIER, 18},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(Shadowing, "scripts/sanalyzer_Shadowing.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(InitializationErrors, "scripts/sanalyzer_InitializationErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 9},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 10},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 11},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 12},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 13},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 14},
		{Bond::CompilerError::UNINITIALIZED_VARIABLE, Bond::Token::IDENTIFIER, 15},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(NullConversionErrors, "scripts/sanalyzer_NullConversionErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::CONST_NULL, 5},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::ASSIGN, 6},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::CONST_NULL, 7},
		{Bond::CompilerError::INVALID_TYPE_CONVERSION, Bond::Token::CONST_NULL, 8},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(PointerErrors, "scripts/sanalyzer_PointerErrors.bond")
{
	const TestFramework::ExpectedCompilerError EXPECTED_ERRORS[] =
	{
		{Bond::CompilerError::INVALID_RETURN_TYPE_CONVERSION, Bond::Token::KEY_RETURN, 5},
		{Bond::CompilerError::INVALID_RETURN_TYPE_CONVERSION, Bond::Token::KEY_RETURN, 10},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::CONST_STRING, 15},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::ASSIGN, 16},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::CONST_STRING, 17},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_PLUS, 22},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_PLUS, 23},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_MINUS, 24},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_MINUS, 25},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::ASSIGN_PLUS, 26},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::ASSIGN_MINUS, 27},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OBRACKET, 28},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_INC, 29},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_INC, 30},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_DEC, 31},
		{Bond::CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, Bond::Token::OP_DEC, 32},
		{Bond::CompilerError::INVALID_RETURN_TYPE_CONVERSION, Bond::Token::KEY_RETURN, 39},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::IDENTIFIER, 44},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::IDENTIFIER, 45},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::ASSIGN, 46},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::IDENTIFIER, 47},
		{Bond::CompilerError::INVALID_TYPE_ASSIGNMENT, Bond::Token::OP_TERNARY, 48},
	};

	const int NUM_ERRORS = sizeof(EXPECTED_ERRORS) / sizeof(*EXPECTED_ERRORS);

	ASSERT_COMPILER_ERRORS(errorBuffer, EXPECTED_ERRORS, NUM_ERRORS);
}


DEFINE_SEMANTICANALYZER_TEST(PointerConversions, "scripts/sanalyzer_PointerConversions.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);
}


DEFINE_SEMANTICANALYZER_TEST(StructLayout, "scripts/sanalyzer_StructLayout.bond")
{
	ASSERT_NO_COMPILER_ERRORS(errorBuffer);

	const Bond::Symbol *globalScope = analyzer.GetSymbolTable().GetGlobalScope();
	const uint32_t P = Bond::GetPointerSizeInBytes(Bond::BOND_NATIVE_POINTER_SIZE);

	struct MemberCase { const char *name; uint32_t offset; };
	struct StructCase { const char *name; uint32_t size; uint32_t alignment; MemberCase members[3]; size_t numMembers; };
	const StructCase CASES[] =
	{
		// Structs are at least BOND_MIN_STRUCT_SIZE bytes and BOND_MIN_STRUCT_ALIGN aligned.
		{"TwoChars", 4, 4, {{"a", 0}, {"b", 1}}, 2},
		{"CharLongChar", 24, 8, {{"c", 0}, {"l", 8}, {"d", 16}}, 3},
		{"CharPointerChar", 3 * P, P, {{"c", 0}, {"p", P}, {"d", 2 * P}}, 3},
		{"CharIntShort", 12, 4, {{"c", 0}, {"i", 4}, {"s", 8}}, 3},
		{"CharArrayInt", 12, 4, {{"c", 0}, {"s", 1}, {"i", 8}}, 3},
		{"Nested", 40, 8, {{"c", 0}, {"n", 8}, {"d", 32}}, 3},
	};

	for (const StructCase &s : CASES)
	{
		const Bond::StructDeclaration *decl = Bond::CastNode<Bond::StructDeclaration>(globalScope->FindSymbol(s.name));
		ASSERT_FORMAT(decl != nullptr, "Expected '%s' to be a struct.", s.name);
		ASSERT_FORMAT(decl->GetSize() == s.size, "Expected '%s' to have size %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".",
			s.name, s.size, decl->GetSize());
		ASSERT_FORMAT(decl->GetAlignment() == s.alignment, "Expected '%s' to have alignment %" BOND_PRIu32 ", but was %" BOND_PRIu32 ".",
			s.name, s.alignment, decl->GetAlignment());

		for (size_t i = 0; i < s.numMembers; ++i)
		{
			const MemberCase &m = s.members[i];
			const Bond::NamedInitializer *member = Bond::CastNode<Bond::NamedInitializer>(decl->FindSymbol(m.name));
			ASSERT_FORMAT(member != nullptr, "Expected '%s.%s' to be a member variable.", s.name, m.name);
			ASSERT_FORMAT(member->GetOffset() == int32_t(m.offset),
				"Expected '%s.%s' to have offset %" BOND_PRIu32 ", but was %" BOND_PRId32 ".",
				s.name, m.name, m.offset, member->GetOffset());
		}
	}
}


#define TEST_ITEMS                              \
  TEST_ITEM(Namespaces)                         \
  TEST_ITEM(Enums)                              \
  TEST_ITEM(FunctionDefinitions)                \
  TEST_ITEM(Initializers)                       \
  TEST_ITEM(Structs)                            \
  TEST_ITEM(IfStatements)                       \
  TEST_ITEM(WhileStatements)                    \
  TEST_ITEM(ForStatements)                      \
  TEST_ITEM(SwitchStatements)                   \
  TEST_ITEM(JumpStatements)                     \
  TEST_ITEM(FunctionDeclarations)               \
  TEST_ITEM(DeclarativeAndExpressionStatements) \
  TEST_ITEM(UsingStatements)                    \
  TEST_ITEM(Expressions)                        \
  TEST_ITEM(PrintEdgeCases)                     \
  TEST_ITEM(OperatorPrecedence)                 \
  TEST_ITEM(IncludeDirectives)                  \
  TEST_ITEM(UsingErrors)                        \
  TEST_ITEM(UsingLookup)                        \
  TEST_ITEM(TypeSpecifierErrors)                \
  TEST_ITEM(NativeStubErrors)                   \
  TEST_ITEM(ScopeOrderErrors)                   \
  TEST_ITEM(TypeEvaluationErrors)               \
  TEST_ITEM(TypeEvaluationErrors2)              \
  TEST_ITEM(TypeEvaluation)                     \
  TEST_ITEM(ValueEvaluationErrors)              \
  TEST_ITEM(ValueEvaluationErrors2)             \
  TEST_ITEM(UndefinedDivisionErrors)            \
  TEST_ITEM(UndefinedDivision)                  \
  TEST_ITEM(LossyConversions1)                  \
  TEST_ITEM(LossyConversions2)                  \
  TEST_ITEM(LossyConversions3)                  \
  TEST_ITEM(LossyConversions4)                  \
  TEST_ITEM(LosslessConversions)                \
  TEST_ITEM(SignednessErrors)                   \
  TEST_ITEM(Signedness)                         \
  TEST_ITEM(ValidationErrors)                   \
  TEST_ITEM(Validation)                         \
  TEST_ITEM(IncludeLibraries)                   \
  TEST_ITEM(IncludeUserFile)                    \
  TEST_ITEM(IncludeCycle)                       \
  TEST_ITEM(IncludeMissing)                     \
  TEST_ITEM(InputFileMissing)                   \
  TEST_ITEM(IncludeRelative)                    \
  TEST_ITEM(IncludeSpellings)                   \
  TEST_ITEM(InputFileSpellings)                 \
  TEST_ITEM(MultiFileSymbols)                   \
  TEST_ITEM(MultiFileDuplicateErrors)           \
  TEST_ITEM(IncludeDuplicateErrors)             \
  TEST_ITEM(DuplicateSymbolErrors)              \
  TEST_ITEM(DuplicateLocalErrors)               \
  TEST_ITEM(Shadowing)                          \
  TEST_ITEM(InitializationErrors)               \
  TEST_ITEM(NullConversionErrors)               \
  TEST_ITEM(PointerErrors)                      \
  TEST_ITEM(PointerConversions)                 \
  TEST_ITEM(StructLayout)                       \

RUN_TESTS(SemanticAnalyzer, TEST_ITEMS)
