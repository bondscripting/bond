#include "private/typeevaluationpass.h"
#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parsenodeutil.h"

namespace Bond
{

void TypeEvaluationPass::Analyze(TranslationUnit *translationUnitList)
{
	auto constExpressionElement = mEnforceConstExpressions.Push(false);
	auto structElement = mStruct.Push(nullptr);
	auto functionElement = mFunction.Push(nullptr);
	SemanticAnalysisPass::Analyze(translationUnitList);
}


void TypeEvaluationPass::Visit(Enumerator *enumerator)
{
	auto constExpressionElement = mEnforceConstExpressions.Push(true);
	ParseNodeTraverser::Visit(enumerator);
	const Expression *value = enumerator->GetValueExpression();
	if (value != nullptr)
	{
		CheckMost32IntegerExpression(value, CompilerError::ENUMERATOR_VALUE_IS_NOT_CONST_INTEGER, enumerator->GetName());
	}
}


void TypeEvaluationPass::Visit(StructDeclaration *structDeclaration)
{
	auto structElement = mStruct.Push(structDeclaration);
	SemanticAnalysisPass::Visit(structDeclaration);
	RecursiveStructAnalyzer analyzer(mErrorBuffer);
	analyzer.Analyze(structDeclaration);
}


void TypeEvaluationPass::Visit(FunctionDefinition *functionDefinition)
{
	auto functionElement = mFunction.Push(functionDefinition);
	SemanticAnalysisPass::Visit(functionDefinition);
}


void TypeEvaluationPass::Visit(Parameter *parameter)
{
	ParseNodeTraverser::Visit(parameter);
	InsertSymbol(parameter);
}


void TypeEvaluationPass::Visit(TypeSpecifier *typeSpecifier)
{
	// Type names outside of function bodies were resolved by the TypeSpecifierResolutionPass. Those
	// within function bodies are resolved here, in source order, so that they see exactly the
	// locals and using statements declared before them.
	if ((typeSpecifier->GetIdentifier() != nullptr) && (typeSpecifier->GetDefinition() == nullptr))
	{
		ResolveTypeSpecifier(typeSpecifier);
	}
}


void TypeEvaluationPass::Visit(UsingDeclaration *usingDeclaration)
{
	ResolveUsingDeclaration(usingDeclaration);
}


void TypeEvaluationPass::Visit(UsingDirective *usingDirective)
{
	ResolveUsingDirective(usingDirective);
}


void TypeEvaluationPass::Visit(TypeDescriptor *typeDescriptor)
{
	auto constExpressionElement = mEnforceConstExpressions.Push(true);
	ParseNodeTraverser::Visit(typeDescriptor);
	Expression *expressionList = typeDescriptor->GetLengthExpressionList();
	while (expressionList != nullptr)
	{
		if (CastNode<EmptyExpression>(expressionList) != nullptr)
		{
			expressionList->SetTypeDescriptor(TypeDescriptor::GetUIntType());
		}
		else
		{
			CheckMost32IntegerExpression(expressionList, CompilerError::ARRAY_SIZE_IS_NOT_CONST_INTEGER);
		}
		expressionList = NextNode(expressionList);
	}
}


void TypeEvaluationPass::Visit(NamedInitializer *namedInitializer)
{
	ParseNodeTraverser::Visit(namedInitializer);

	// Top-level named initializers have already been added to the symbol table, but not ones in local scopes.
	// Top-level identifiers can be referenced out of order from their declarations, but local ones must be
	// declared before being referenced, so they must be added as the expressions are evaluated.
	if (namedInitializer->GetScope() == SCOPE_LOCAL)
	{
		// Parameters live in the function's scope, and the body is a nested scope. As in C, a
		// local at the top level of the body cannot redeclare a parameter, but nested blocks may
		// shadow one.
		const FunctionDefinition *function = mFunction.GetTop();
		if ((function != nullptr) && (GetCurrentScope() == function->GetBody()))
		{
			const Symbol *parameter = function->FindSymbol(namedInitializer->GetName());
			if (parameter != nullptr)
			{
				mErrorBuffer.PushError(CompilerError::DUPLICATE_SYMBOL, namedInitializer->GetName(), parameter->GetName());
			}
		}
		InsertSymbol(namedInitializer);
	}

	// A declaration whose type name failed to resolve is still inserted above, so that uses of it
	// don't report it as undefined. Skip the checks that depend on its type.
	TypeAndValue &tav = *namedInitializer->GetTypeAndValue();
	if (tav.IsTypeDefined() && !tav.GetTypeDescriptor().HasUndefinedTypeName())
	{
		const TypeDescriptor &typeDescriptor = tav.GetTypeDescriptor();
		Initializer *initializer = namedInitializer->GetInitializer();

		if (initializer != nullptr)
		{
			ValidateInitializer(initializer, typeDescriptor);
		}
		else if (typeDescriptor.IsConst())
		{
			mErrorBuffer.PushError(CompilerError::UNINITIALIZED_CONST, namedInitializer->GetName());
		}
		else if (namedInitializer->GetScope() == SCOPE_LOCAL)
		{
			mErrorBuffer.PushError(CompilerError::UNINITIALIZED_VARIABLE, namedInitializer->GetName());
		}

		if ((namedInitializer->GetScope() == SCOPE_GLOBAL) && !typeDescriptor.IsConst())
		{
			mErrorBuffer.PushError(CompilerError::NON_CONST_DECLARATION, namedInitializer->GetName());
		}
	}
}


void TypeEvaluationPass::Visit(IfStatement *ifStatement)
{
	ParseNodeTraverser::Visit(ifStatement);
	const Expression *condition = ifStatement->GetCondition();
	CheckBooleanExpression(condition, CompilerError::IF_CONDITION_IS_NOT_BOOLEAN);
}


void TypeEvaluationPass::Visit(SwitchStatement *switchStatement)
{
	ParseNodeTraverser::Visit(switchStatement);
	const Expression *control = switchStatement->GetControl();
	CheckMost32IntegerExpression(control, CompilerError::SWITCH_CONTROL_IS_NOT_INTEGER);
}


void TypeEvaluationPass::Visit(SwitchLabel *switchLabel)
{
	auto constExpressionElement = mEnforceConstExpressions.Push(true);
	ParseNodeTraverser::Visit(switchLabel);
	const Expression *expression = switchLabel->GetExpression();
	if (expression != nullptr)
	{
		CheckMost32IntegerExpression(expression, CompilerError::SWITCH_LABEL_IS_NOT_CONST_INTEGER);
	}
}


void TypeEvaluationPass::Visit(WhileStatement *whileStatement)
{
	ParseNodeTraverser::Visit(whileStatement);
	const Expression *condition = whileStatement->GetCondition();
	CheckBooleanExpression(condition, CompilerError::WHILE_CONDITION_IS_NOT_BOOLEAN);
}


void TypeEvaluationPass::Visit(ForStatement *forStatement)
{
	SemanticAnalysisPass::Visit(forStatement);
	const Expression *condition = forStatement->GetCondition();
	if (condition != nullptr)
	{
		CheckBooleanExpression(condition, CompilerError::FOR_CONDITION_IS_NOT_BOOLEAN);
	}
}


void TypeEvaluationPass::Visit(ExpressionStatement *expressionStatement)
{
	// The parser treats a statement like 'A * b;' as an expression, since local variables must be
	// initialized. If 'A' names a type, the programmer most likely intended a declaration.
	const Token *declaratorName = expressionStatement->GetDeclaratorName();
	if (declaratorName != nullptr)
	{
		const Expression *head = expressionStatement->GetExpression();
		while (head != nullptr)
		{
			const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(head);
			const ArraySubscriptExpression *subscriptExpression = CastNode<ArraySubscriptExpression>(head);
			if (binaryExpression != nullptr)
			{
				head = binaryExpression->GetLhs();
			}
			else if (subscriptExpression != nullptr)
			{
				head = subscriptExpression->GetLhs();
			}
			else
			{
				break;
			}
		}

		const IdentifierExpression *identifierExpression = CastNode<IdentifierExpression>(head);
		if (identifierExpression != nullptr)
		{
			bool isAmbiguous = false;
			const Symbol *symbol = GetCurrentScope()->FindSymbol(identifierExpression->GetIdentifier(), isAmbiguous);
			if (!isAmbiguous && (symbol != nullptr) && symbol->IsTypeDefinition())
			{
				mErrorBuffer.PushError(CompilerError::UNINITIALIZED_VARIABLE, declaratorName);
				return;
			}
		}
	}

	ParseNodeTraverser::Visit(expressionStatement);
}


// Returns the given pointer type as the type of an rvalue, converting an array to a pointer.
static TypeDescriptor GetPointerRValueType(const TypeDescriptor &typeDescriptor)
{
	TypeDescriptor result = typeDescriptor;
	result.DecayToPointer();
	result.ClearLValue();
	return result;
}


// Returns the type of a ternary expression whose operands are both pointers. If either operand
// is null, the result has the type of the other one. Otherwise the result points to const if
// either operand does, and it is a void pointer if either operand is one.
static TypeDescriptor CombinePointerOperandTypes(const TypeDescriptor &typeA, const TypeDescriptor &typeB)
{
	if (typeA.IsNullType())
	{
		return GetPointerRValueType(typeB);
	}
	if (typeB.IsNullType())
	{
		return GetPointerRValueType(typeA);
	}

	const bool aPointsToConst = typeA.GetDereferencedType().IsConst();
	const bool bPointsToConst = typeB.GetDereferencedType().IsConst();

	if (typeA.IsVoidPointerType() || typeB.IsVoidPointerType())
	{
		if (aPointsToConst || bPointsToConst)
		{
			// Despite its name, GetVoidPointerType returns a pointer to const void.
			return TypeDescriptor::GetVoidPointerType();
		}
		return GetPointerRValueType(typeA.IsVoidPointerType() ? typeA : typeB);
	}

	return GetPointerRValueType((!aPointsToConst && bPointsToConst) ? typeB : typeA);
}


void TypeEvaluationPass::Visit(ConditionalExpression *conditionalExpression)
{
	ParseNodeTraverser::Visit(conditionalExpression);

	const Expression *condition = conditionalExpression->GetCondition();
	CheckBooleanExpression(condition, CompilerError::TERNARY_CONDITION_IS_NOT_BOOLEAN);

	const TypeAndValue &trueTav = conditionalExpression->GetTrueExpression()->GetTypeAndValue();
	const TypeAndValue &falseTav = conditionalExpression->GetFalseExpression()->GetTypeAndValue();

	if (trueTav.IsTypeDefined() && falseTav.IsTypeDefined())
	{
		const TypeDescriptor &trueDescriptor = trueTav.GetTypeDescriptor();
		const TypeDescriptor &falseDescriptor = falseTav.GetTypeDescriptor();

		const bool arePointers = trueDescriptor.IsPointerLikeType() && falseDescriptor.IsPointerLikeType();
		const bool areCompatible = arePointers ?
			AreCompatiblePointerTypes(trueDescriptor, falseDescriptor) :
			AreConvertibleTypes(trueDescriptor, falseDescriptor);

		if (!areCompatible)
		{
			mErrorBuffer.PushError(
				CompilerError::TERNARY_OPERAND_TYPE_MISMATCH,
				conditionalExpression->GetContextToken(),
				&trueDescriptor,
				&falseDescriptor);
		}

		const TypeDescriptor resultType = arePointers ?
			CombinePointerOperandTypes(trueDescriptor, falseDescriptor) :
			CombineOperandTypes(trueDescriptor, falseDescriptor);

		conditionalExpression->SetTypeDescriptor(resultType);
	}
}


void TypeEvaluationPass::Visit(BinaryExpression *binaryExpression)
{
	ParseNodeTraverser::Visit(binaryExpression);

	const TypeAndValue &lhTav = binaryExpression->GetLhs()->GetTypeAndValue();
	const TypeAndValue &rhTav = binaryExpression->GetRhs()->GetTypeAndValue();

	if (lhTav.IsTypeDefined() && rhTav.IsTypeDefined())
	{
		const TypeDescriptor &lhDescriptor = lhTav.GetTypeDescriptor();
		const TypeDescriptor &rhDescriptor = rhTav.GetTypeDescriptor();
		TypeDescriptor resultType = lhDescriptor;
		const Token *op = binaryExpression->GetOperator();
		bool isResolvable = true;

		switch (op->GetTokenType())
		{
			case Token::COMMA:
				CheckNonConstExpression(op);
				resultType = rhDescriptor;
				break;

			case Token::ASSIGN:
				CheckAssignableType(lhDescriptor, op);
				CheckConvertibleTypes(rhDescriptor, lhDescriptor, op, CompilerError::INVALID_TYPE_ASSIGNMENT) &&
				CheckNonConstExpression(op);
				resultType = lhDescriptor;
				break;

			case Token::ASSIGN_SHIFT_LEFT:
			case Token::ASSIGN_SHIFT_RIGHT:
			case Token::ASSIGN_MOD:
			case Token::ASSIGN_BIT_AND:
			case Token::ASSIGN_BIT_OR:
			case Token::ASSIGN_BIT_XOR:
				isResolvable = CheckIntegerOperand(lhDescriptor, op) && CheckIntegerOperand(rhDescriptor, op);
				CheckAssignableType(lhDescriptor, op);
				CheckNonConstExpression(op);
				resultType = lhDescriptor;
				break;

			case Token::ASSIGN_PLUS:
			case Token::ASSIGN_MINUS:
				if (lhDescriptor.IsPointerLikeType())
				{
					isResolvable = CheckIntegerOperand(rhDescriptor, op);
				}
				else
				{
					isResolvable =
						CheckNumericOperand(lhDescriptor, op) &&
						CheckNumericOperand(rhDescriptor, op);
				}

				CheckAssignableType(lhDescriptor, op);
				CheckNonConstExpression(op);
				resultType = lhDescriptor;
				break;

			case Token::ASSIGN_MULT:
			case Token::ASSIGN_DIV:
				isResolvable = CheckNumericOperand(lhDescriptor, op) && CheckNumericOperand(rhDescriptor, op);
				CheckAssignableType(lhDescriptor, op);
				CheckNonConstExpression(op);
				resultType = lhDescriptor;
				break;

			case Token::OP_LOGICAL_AND:
			case Token::OP_LOGICAL_OR:
				isResolvable =
					CheckBooleanOperand(lhDescriptor, op) &&
					CheckBooleanOperand(rhDescriptor, op);
				resultType = lhDescriptor;
				break;

			case Token::OP_AMP:
			case Token::OP_BIT_OR:
			case Token::OP_BIT_XOR:
			case Token::OP_MOD:
				isResolvable =
					CheckIntegerOperand(lhDescriptor, op) &&
					CheckIntegerOperand(rhDescriptor, op);
				resultType = CombineOperandTypes(lhDescriptor, rhDescriptor);
				break;

			case Token::OP_SHIFT_LEFT:
			case Token::OP_SHIFT_RIGHT:
				isResolvable =
					CheckIntegerOperand(lhDescriptor, op) &&
					CheckIntegerOperand(rhDescriptor, op);
				resultType = PromoteType(lhDescriptor);
				break;

			case Token::OP_LT:
			case Token::OP_LTE:
			case Token::OP_GT:
			case Token::OP_GTE:
			case Token::OP_EQUAL:
			case Token::OP_NOT_EQUAL:
				CheckComparableTypes(lhDescriptor, rhDescriptor, op);
				resultType = TypeDescriptor::GetBoolType();
				break;

			case Token::OP_PLUS:
				if (lhDescriptor.IsPointerLikeType())
				{
					isResolvable = CheckIntegerOperand(rhDescriptor, op);
				}
				else if (rhDescriptor.IsPointerLikeType())
				{
					isResolvable = CheckIntegerOperand(lhDescriptor, op);
				}
				else
				{
					isResolvable =
						CheckNumericOperand(lhDescriptor, op) &&
						CheckNumericOperand(rhDescriptor, op);
				}
				resultType = CombineOperandTypes(lhDescriptor, rhDescriptor);
				break;

			case Token::OP_MINUS:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					// Both pointers must point to the same type, ignoring const. Two void pointers
					// are let through here, since the validation pass reports that void has no size.
					if (lhDescriptor.IsNullType() || rhDescriptor.IsNullType() ||
					    (lhDescriptor.IsVoidPointerType() != rhDescriptor.IsVoidPointerType()) ||
					    !AreCompatiblePointerTypes(lhDescriptor, rhDescriptor))
					{
						mErrorBuffer.PushError(CompilerError::INVALID_POINTER_SUBTRACTION, op, &lhDescriptor, &rhDescriptor);
					}
					if (mPointerSize == POINTER_64BIT)
					{
						resultType = TypeDescriptor::GetLongType();
					}
					else
					{
						resultType = TypeDescriptor::GetIntType();
					}
					isResolvable = true;
				}
				else if (rhDescriptor.IsPointerLikeType())
				{
					// Unlike addition, a pointer can only be the left operand of an offset.
					mErrorBuffer.PushError(CompilerError::INVALID_POINTER_SUBTRACTION, op, &lhDescriptor, &rhDescriptor);
					isResolvable = false;
				}
				else
				{
					if (lhDescriptor.IsPointerLikeType())
					{
						isResolvable = CheckIntegerOperand(rhDescriptor, op);
					}
					else
					{
						isResolvable =
							CheckNumericOperand(lhDescriptor, op) &&
							CheckNumericOperand(rhDescriptor, op);
					}
					resultType = CombineOperandTypes(lhDescriptor, rhDescriptor);
				}
				break;

			case Token::OP_STAR:
			case Token::OP_DIV:
				isResolvable = CheckNumericOperand(lhDescriptor, op) &&
					CheckNumericOperand(rhDescriptor, op);
				resultType = CombineOperandTypes(lhDescriptor, rhDescriptor);
				break;

			default:
				break;
		}

		if (isResolvable)
		{
			resultType.ClearLValue();
			binaryExpression->SetTypeDescriptor(resultType);
		}
	}
}


void TypeEvaluationPass::Visit(UnaryExpression *unaryExpression)
{
	ParseNodeTraverser::Visit(unaryExpression);

	TypeAndValue &rhTav = unaryExpression->GetRhs()->GetTypeAndValue();

	if (rhTav.IsTypeDefined())
	{
		TypeDescriptor &rhDescriptor = rhTav.GetTypeDescriptor();
		TypeDescriptor resultType = rhDescriptor;
		resultType.ClearLValue();
		const Token *op = unaryExpression->GetOperator();
		bool isResolvable = true;
		bool isRValue = true;

		switch (op->GetTokenType())
		{
			case Token::OP_PLUS:
			case Token::OP_MINUS:
				isResolvable = CheckNumericOperand(rhDescriptor, op);
				resultType = PromoteType(rhDescriptor);
				break;

			case Token::OP_INC:
			case Token::OP_DEC:
				isResolvable =
					(rhDescriptor.IsPointerLikeType() || CheckNumericOperand(rhDescriptor, op)) &&
					CheckAssignableType(rhDescriptor, op);
				CheckNonConstExpression(op);
				break;

			case Token::OP_LOGICAL_NOT:
				isResolvable = CheckBooleanOperand(rhDescriptor, op);
				resultType = PromoteType(rhDescriptor);
				break;

			case Token::OP_AMP:
				CheckAddressableType(rhDescriptor, op);
				resultType = TypeDescriptor(&rhDescriptor, false);
				break;

			case Token::OP_BIT_NOT:
				isResolvable = CheckIntegerOperand(rhDescriptor, op);
				resultType = PromoteType(rhDescriptor);
				break;

			case Token::OP_STAR:
				isResolvable = CheckPointerOperand(rhDescriptor, op);
				if (rhDescriptor.IsPointerLikeType())
				{
					resultType = rhDescriptor.GetDereferencedType();
					if (resultType.IsVoidType())
					{
						mErrorBuffer.PushError(CompilerError::VOID_POINTER_DEREFERENCE, op, &rhDescriptor);
					}
				}
				isRValue = false;
				break;

			default:
				break;
		}

		if (isResolvable)
		{
			if (isRValue)
			{
				resultType.ClearLValue();
			}

			unaryExpression->SetTypeDescriptor(resultType);
		}
	}
}


void TypeEvaluationPass::Visit(PostfixExpression *postfixExpression)
{
	ParseNodeTraverser::Visit(postfixExpression);

	const TypeAndValue &lhTav = postfixExpression->GetLhs()->GetTypeAndValue();

	if (lhTav.IsTypeDefined())
	{
		const TypeDescriptor &lhDescriptor = lhTav.GetTypeDescriptor();
		const Token *op = postfixExpression->GetOperator();
		if (lhDescriptor.IsPointerLikeType() || CheckNumericOperand(lhDescriptor, op))
		{
			CheckAssignableType(lhDescriptor, op);
			CheckNonConstExpression(op);
			TypeDescriptor resultType = lhDescriptor;
			resultType.ClearLValue();
			postfixExpression->SetTypeDescriptor(resultType);
		}
	}
}


void TypeEvaluationPass::Visit(MemberExpression *memberExpression)
{
	ParseNodeTraverser::Visit(memberExpression);

	const TypeAndValue &lhTav = memberExpression->GetLhs()->GetTypeAndValue();

	if (lhTav.IsTypeDefined())
	{
		const TypeDescriptor &lhDescriptor = lhTav.GetTypeDescriptor();
		TypeDescriptor structDescriptor = lhDescriptor;
		const Token *op = memberExpression->GetOperator();
		const Token *memberName = memberExpression->GetMemberName();

		if (op->GetTokenType() == Token::OP_ARROW)
		{
			CheckPointerOperand(lhDescriptor, op);
			if (lhDescriptor.IsPointerLikeType())
			{
				structDescriptor = lhDescriptor.GetDereferencedType();
			}
		}

		if (!structDescriptor.IsStructType())
		{
			mErrorBuffer.PushError(CompilerError::NON_STRUCT_MEMBER_REQUEST, memberName, &lhDescriptor);
		}
		else
		{
			const TypeSpecifier *structSpecifier = structDescriptor.GetTypeSpecifier();
			const Symbol *structDeclaration = CastNode<StructDeclaration>(structSpecifier->GetDefinition());
			const Symbol *member = structDeclaration->FindSymbol(memberName);
			if (member == nullptr)
			{
				mErrorBuffer.PushError(CompilerError::INVALID_MEMBER_REQUEST, memberName, &lhDescriptor);
			}
			else
			{
				memberExpression->SetDefinition(member);
				TypeDescriptor memberDescriptor = member->GetTypeAndValue()->GetTypeDescriptor();
				if (structDescriptor.IsConst())
				{
					const NamedInitializer *namedInitializer = CastNode<NamedInitializer>(member);
					if (namedInitializer != nullptr)
					{
						memberDescriptor.SetConst();
					}
					else
					{
						const FunctionDefinition *functionDefinition = CastNode<FunctionDefinition>(member);
						if ((functionDefinition != nullptr) && !functionDefinition->GetPrototype()->IsConst())
						{
							mErrorBuffer.PushError(
								CompilerError::NON_CONST_MEMBER_FUNCTION_REQUEST,
								memberName,
								functionDefinition->GetPrototype(),
								&lhDescriptor);
						}
					}
				}
				memberExpression->SetTypeDescriptor(memberDescriptor);
			}
		}
	}
}


void TypeEvaluationPass::Visit(ArraySubscriptExpression *arraySubscriptExpression)
{
	ParseNodeTraverser::Visit(arraySubscriptExpression);

	const Token *op = arraySubscriptExpression->GetOperator();
	const TypeAndValue &indexTav = arraySubscriptExpression->GetIndex()->GetTypeAndValue();

	if (indexTav.IsTypeDefined())
	{
		const TypeDescriptor &indexDescriptor = indexTav.GetTypeDescriptor();
		if (!indexDescriptor.IsIntegerType())
		{
			mErrorBuffer.PushError(CompilerError::INVALID_TYPE_FOR_INDEX_OPERATOR, op, &indexDescriptor);
		}
	}

	const TypeAndValue &lhTav = arraySubscriptExpression->GetLhs()->GetTypeAndValue();

	if (lhTav.IsTypeDefined())
	{
		const TypeDescriptor &lhDescriptor = lhTav.GetTypeDescriptor();

		CheckPointerOperand(lhDescriptor, op);
		if (lhDescriptor.IsPointerLikeType())
		{
			arraySubscriptExpression->SetTypeDescriptor(lhDescriptor.GetDereferencedType());
		}
	}
}


void TypeEvaluationPass::Visit(FunctionCallExpression *functionCallExpression)
{
	ParseNodeTraverser::Visit(functionCallExpression);

	const TypeAndValue &lhTav = functionCallExpression->GetLhs()->GetTypeAndValue();

	if (lhTav.IsTypeDefined())
	{
		const TypeDescriptor &lhDescriptor = lhTav.GetTypeDescriptor();
		const TypeSpecifier *lhSpecifier = lhDescriptor.GetTypeSpecifier();
		const Token *context = functionCallExpression->GetContextToken();

		if ((lhSpecifier == nullptr) ||
		    (lhSpecifier->GetDefinition() == nullptr) ||
		    (lhSpecifier->GetDefinition()->GetSymbolType() != Symbol::TYPE_FUNCTION))
		{
			mErrorBuffer.PushError(CompilerError::EXPRESSION_IS_NOT_CALLABLE, context);
		}
		else
		{
			if (mEnforceConstExpressions.GetTop())
			{
				mErrorBuffer.PushError(CompilerError::FUNCTION_CALL_IN_CONST_EXPRESSION, context);
			}

			const FunctionDefinition *function = CastNode<FunctionDefinition>(lhSpecifier->GetDefinition());
			const FunctionPrototype *prototype = function->GetPrototype();
			const Parameter *paramList = prototype->GetParameterList();
			const Expression *argList = functionCallExpression->GetArgumentList();
			const uint32_t numParams = GetListLength(paramList);
			const uint32_t numArgs = GetListLength(argList);

			if (numParams == numArgs)
			{
				while ((paramList != nullptr) && (argList != nullptr))
				{
					const TypeAndValue &argTav = argList->GetTypeAndValue();
					if (argTav.IsTypeDefined())
					{
						const TypeDescriptor *paramDescriptor = paramList->GetTypeDescriptor();
						const TypeDescriptor &argDescriptor = argTav.GetTypeDescriptor();
						CheckConvertibleTypes(
							argDescriptor,
							*paramDescriptor,
							argList->GetContextToken(),
							CompilerError::INVALID_TYPE_CONVERSION);
					}
					paramList = NextNode(paramList);
					argList = NextNode(argList);
				}
			}
			else
			{
				mErrorBuffer.PushError(CompilerError::INCORRECT_NUMBER_OF_ARGS, context, prototype);
			}

			const TypeDescriptor *returnType = prototype->GetReturnType();
			functionCallExpression->SetTypeDescriptor(*returnType);
		}
	}
}


void TypeEvaluationPass::Visit(CastExpression *castExpression)
{
	ParseNodeTraverser::Visit(castExpression);

	const TypeAndValue &rhTav = castExpression->GetRhs()->GetTypeAndValue();
	TypeDescriptor *lhDescriptor = castExpression->GetTargetTypeDescriptor();

	if (rhTav.IsTypeDefined() && !lhDescriptor->HasUndefinedTypeName())
	{
		const TypeDescriptor &rhDescriptor = rhTav.GetTypeDescriptor();

		CheckConvertibleTypes(
			rhDescriptor,
			*lhDescriptor,
			lhDescriptor->GetContextToken(),
			CompilerError::INVALID_TYPE_CONVERSION);

		castExpression->SetTypeDescriptor(*lhDescriptor);
	}
}


void TypeEvaluationPass::Visit(PropertyofExpression *propertyofExpression)
{
	ParseNodeTraverser::Visit(propertyofExpression);
	propertyofExpression->SetTypeDescriptor(TypeDescriptor::GetUIntType());
}


void TypeEvaluationPass::Visit(ConstantLiteralExpression *constantExpression)
{
	const Token *token = constantExpression->GetValueToken();
	TypeDescriptor typeDescriptor = TypeDescriptor::GetIntType();

	switch (token->GetTokenType())
	{
		case Token::CONST_BOOL:
			typeDescriptor = TypeDescriptor::GetBoolType();
			break;
		case Token::CONST_CHAR:
			typeDescriptor = TypeDescriptor::GetCharType();
			break;
		case Token::CONST_INT:
			typeDescriptor = TypeDescriptor::GetIntType();
			break;
		case Token::CONST_UINT:
			typeDescriptor = TypeDescriptor::GetUIntType();
			break;
		case Token::CONST_LONG:
			typeDescriptor = TypeDescriptor::GetLongType();
			break;
		case Token::CONST_ULONG:
			typeDescriptor = TypeDescriptor::GetULongType();
			break;
		case Token::CONST_FLOAT:
			typeDescriptor = TypeDescriptor::GetFloatType();
			break;
		case Token::CONST_DOUBLE:
			typeDescriptor = TypeDescriptor::GetDoubleType();
			break;
		case Token::CONST_STRING:
			typeDescriptor = TypeDescriptor::GetStringType();
			break;
		case Token::CONST_NULL:
			typeDescriptor = TypeDescriptor::GetNullType();
			break;
		default:
			// The parser is not supposed to allow this to happen.
			mErrorBuffer.PushError(CompilerError::INTERNAL_ERROR);
			break;
	}

	constantExpression->SetTypeDescriptor(typeDescriptor);
}


void TypeEvaluationPass::Visit(IdentifierExpression *identifierExpression)
{
	const QualifiedIdentifier *identifier = identifierExpression->GetIdentifier();
	Symbol *symbol = GetSymbol(identifier);

	if (symbol == nullptr)
	{
		mErrorBuffer.PushError(CompilerError::SYMBOL_IS_NOT_DEFINED, identifier->GetContextToken(), identifier);
	}
	else
	{
		identifierExpression->SetDefinition(symbol);
		const TypeAndValue *symbolTav = symbol->GetTypeAndValue();

		if (symbolTav == nullptr)
		{
			mErrorBuffer.PushError(CompilerError::INVALID_SYMBOL_IN_EXPRESSION, identifier->GetContextToken(), identifier);
		}
		else if (symbolTav->IsTypeDefined() && !symbolTav->GetTypeDescriptor().HasUndefinedTypeName())
		{
			TypeDescriptor typeDescriptor = symbolTav->GetTypeDescriptor();

			// Verify if the symbol was reached by implicitly dereferencing a const 'this' pointer.
			if ((symbol->GetParentSymbol() == mStruct.GetTop()) &&
			    (mFunction.GetTop() != nullptr) &&
			    (mFunction.GetTop()->GetPrototype()->IsConst()))
			{
				const NamedInitializer *namedInitializer = CastNode<NamedInitializer>(symbol);
				if (namedInitializer != nullptr)
				{
					typeDescriptor.SetConst();
				}
				else
				{
					const FunctionDefinition *functionDefinition = CastNode<FunctionDefinition>(symbol);
					if ((functionDefinition != nullptr) && !functionDefinition->GetPrototype()->IsConst())
					{
						mErrorBuffer.PushError(
							CompilerError::NON_CONST_MEMBER_FUNCTION_REQUEST,
							identifier->GetContextToken(),
							functionDefinition->GetPrototype(),
							&mStruct.GetTop()->GetConstThisTypeDescriptor());
					}
				}
			}
			identifierExpression->SetTypeDescriptor(typeDescriptor);
		}
	}
}


void TypeEvaluationPass::Visit(ThisExpression *thisExpression)
{
	const StructDeclaration *structDeclaration = mStruct.GetTop();
	if (structDeclaration != nullptr)
	{
		thisExpression->SetTypeDescriptor(*mFunction.GetTop()->GetThisTypeDescriptor());
	}
	else
	{
		mErrorBuffer.PushError(CompilerError::THIS_IN_NON_MEMBER_FUNCTION, thisExpression->GetContextToken());
	}
}


bool TypeEvaluationPass::CheckBooleanExpression(const Expression *expression, CompilerError::Type errorType) const
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (tav.IsTypeDefined())
	{
		const TypeDescriptor &typeDescriptor = tav.GetTypeDescriptor();
		if (!typeDescriptor.IsBooleanType())
		{
			mErrorBuffer.PushError(errorType, expression->GetContextToken());
			return false;
		}
	}
	return true;
}


bool TypeEvaluationPass::CheckMost32IntegerExpression(
	const Expression *expression,
	CompilerError::Type errorType,
	const void *arg) const
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (tav.IsTypeDefined())
	{
		const TypeDescriptor &typeDescriptor = tav.GetTypeDescriptor();
		if (!typeDescriptor.IsMost32IntegerType())
		{
			mErrorBuffer.PushError(errorType, expression->GetContextToken(), arg);
			return false;
		}
	}
	return true;
}


bool TypeEvaluationPass::CheckNonConstExpression(const Token *op)
{
	if (mEnforceConstExpressions.GetTop())
	{
		mErrorBuffer.PushError(CompilerError::INVALID_OPERATOR_IN_CONST_EXPRESSION, op);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckBooleanOperand(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsBooleanType())
	{
		mErrorBuffer.PushError(CompilerError::INVALID_TYPE_FOR_OPERATOR, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckIntegerOperand(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsIntegerType())
	{
		mErrorBuffer.PushError(CompilerError::INVALID_TYPE_FOR_OPERATOR, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckNumericOperand(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsNumericType())
	{
		mErrorBuffer.PushError(CompilerError::INVALID_TYPE_FOR_OPERATOR, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckPointerOperand(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsPointerLikeType())
	{
		mErrorBuffer.PushError(CompilerError::INVALID_TYPE_FOR_POINTER_OPERATOR, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckAddressableType(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsAddressable())
	{
		mErrorBuffer.PushError(CompilerError::NON_LVALUE_TYPE, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckAssignableType(const TypeDescriptor &typeDescriptor, const Token *op)
{
	if (!typeDescriptor.IsLValue())
	{
		mErrorBuffer.PushError(CompilerError::NON_LVALUE_ASSIGNMENT, op);
		return false;
	}
	else if (!typeDescriptor.IsAssignable())
	{
		mErrorBuffer.PushError(CompilerError::UNASSIGNABLE_TYPE, op, &typeDescriptor);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckConvertibleTypes(
	const TypeDescriptor &fromType,
	const TypeDescriptor &toType,
	const Token *context,
	CompilerError::Type errorType)
{
	if (!AreConvertibleTypes(fromType, toType))
	{
		mErrorBuffer.PushError(errorType, context, &fromType, &toType);
		return false;
	}
	return true;
}


bool TypeEvaluationPass::CheckComparableTypes(const TypeDescriptor &typeA, const TypeDescriptor &typeB, const Token *op)
{
	if (!AreComparableTypes(typeA, typeB))
	{
		mErrorBuffer.PushError(CompilerError::INVALID_COMPARISON, op, &typeA, &typeB);
		return false;
	}
	return true;
}


void TypeEvaluationPass::ValidateInitializer(Initializer *initializer, const TypeDescriptor &typeDescriptor)
{
	initializer->SetTypeDescriptor(typeDescriptor);
	const TypeDescriptor &descriptor = initializer->GetTypeDescriptor();
	const Expression *expression = initializer->GetExpression();
	Initializer *initializerList = initializer->GetInitializerList();

	if (descriptor.IsArrayType())
	{
		const TypeDescriptor elementDescriptor = descriptor.GetDereferencedType();
		if (initializerList != nullptr)
		{
			while (initializerList != nullptr)
			{
				ValidateInitializer(initializerList, elementDescriptor);
				initializerList = NextNode(initializerList);
			}
		}
		else if (expression != nullptr)
		{
			const ConstantLiteralExpression *constantExpression = CastNode<ConstantLiteralExpression>(expression);
			const bool isStringInitializer =
				elementDescriptor.IsCharType() &&
				(constantExpression != nullptr) &&
				constantExpression->GetTypeDescriptor().IsStringType();

			if (!isStringInitializer)
			{
				mErrorBuffer.PushError(
					CompilerError::MISSING_BRACES_IN_INITIALIZER,
					initializer->GetContextToken(),
					&descriptor);
			}
		}
	}
	else if (expression != nullptr)
	{
		const TypeAndValue &tav = expression->GetTypeAndValue();
		if (tav.IsTypeDefined())
		{
			CheckConvertibleTypes(
				expression->GetTypeAndValue().GetTypeDescriptor(),
				descriptor,
				expression->GetContextToken(),
				CompilerError::INVALID_TYPE_CONVERSION);
		}
	}
	else if (descriptor.IsStructType())
	{
		const TypeSpecifier *structSpecifier = descriptor.GetTypeSpecifier();
		const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(structSpecifier->GetDefinition());
		const DeclarativeStatement *memberDeclarationList = structDeclaration->GetMemberVariableList();

		if (structDeclaration->IsNative())
		{
			// Empty braces zero-initialize a native struct, since that's the only way to declare a
			// local variable of a native struct type without calling a function that returns one.
			if (initializerList != nullptr)
			{
				mErrorBuffer.PushError(
					CompilerError::CANNOT_INITIALIZE_NATIVE_TYPE_WITH_INITIALIZER_LIST,
					initializer->GetContextToken(),
					&descriptor);
			}
		}
		else
		{
			while ((memberDeclarationList != nullptr) && (initializerList != nullptr))
			{
				const TypeDescriptor *memberDescriptor = memberDeclarationList->GetTypeDescriptor();
				const NamedInitializer *nameList = memberDeclarationList->GetNamedInitializerList();
				while ((nameList != nullptr) && (initializerList != nullptr))
				{
					ValidateInitializer(initializerList, *memberDescriptor);
					nameList = NextNode(nameList);
					initializerList = NextNode(initializerList);
				}
				memberDeclarationList = NextNode(memberDeclarationList);
			}
			if (initializerList != nullptr)
			{
				mErrorBuffer.PushError(
					CompilerError::TOO_MANY_INITIALIZERS,
					initializerList->GetContextToken(),
					&descriptor);
			}
		}
	}
	else
	{
		mErrorBuffer.PushError(
			CompilerError::BRACES_AROUND_SCALAR_INITIALIZER,
			initializer->GetContextToken(),
			&descriptor);
	}
}


void TypeEvaluationPass::RecursiveStructAnalyzer::Analyze(const StructDeclaration *structDeclaration)
{
	mTopLevelStruct = structDeclaration;
	auto structElement = mStruct.Push(structDeclaration);
	ParseNodeTraverser::Visit(structDeclaration);
	mTopLevelStruct = nullptr;
}


void TypeEvaluationPass::RecursiveStructAnalyzer::Visit(const StructDeclaration *structDeclaration)
{
	if (structDeclaration == mTopLevelStruct)
	{
		mErrorBuffer.PushError(CompilerError::RECURSIVE_STRUCT, structDeclaration->GetName());
	}

	if (!mStruct.Contains(structDeclaration))
	{
		auto structElement = mStruct.Push(structDeclaration);
		ParseNodeTraverser::Visit(structDeclaration);
	}
}


void TypeEvaluationPass::RecursiveStructAnalyzer::Visit(const DeclarativeStatement *declarativeStatement)
{
	Traverse(declarativeStatement->GetTypeDescriptor());
}


void TypeEvaluationPass::RecursiveStructAnalyzer::Visit(const TypeDescriptor *typeDescriptor)
{
	// A pointer doesn't contain its pointee, so a struct may point to itself, directly or through
	// an array of pointers. Only the array lengths of such a type are checked, since they can
	// refer to a struct through sizeof.
	TypeDescriptor elementType = *typeDescriptor;
	while (elementType.IsArrayType())
	{
		elementType = elementType.GetArrayElementType();
	}

	if (elementType.IsPointerType())
	{
		elementType = *typeDescriptor;
		while (elementType.IsArrayType())
		{
			const TypeDescriptor &arrayType = elementType;
			TraverseList(arrayType.GetLengthExpressionList());
			elementType = elementType.GetArrayElementType();
		}
	}
	else
	{
		ParseNodeTraverser::Visit(typeDescriptor);
	}
}


void TypeEvaluationPass::RecursiveStructAnalyzer::Visit(const TypeSpecifier *typeSpecifier)
{
	if (typeSpecifier->GetDefinition() != nullptr)
	{
		Traverse(CastNode<StructDeclaration>(typeSpecifier->GetDefinition()));
	}
}

}
