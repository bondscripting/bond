#include "bond/compiler/compilererror.h"
#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/systems/math.h"
#include "private/validationpass.h"

namespace Bond
{

void ValidationPass::Analyze(TranslationUnit *translationUnitList)
{
	auto hasDefaultLabelElement = mHasDefaultLabel.Push(false);
	auto endsWithJumpElement = mEndsWithJump.Push(false);
	auto hasReturnElement = mHasReturn.Push(false);
	auto hasBreakElement = mHasBreak.Push(false);
	auto hasContinueElement = mHasContinue.Push(false);
	auto isInLoopElement = mIsInLoop.Push(false);
	auto isInSwitchElement = mIsInSwitch.Push(false);
	auto nextJumpTargetIdElement = mNextJumpTargetId.Push(0);
	auto switchJumpTargetIdElement = mSwitchJumpTargetId.Push(0);
	auto returnTypeElement = mReturnType.Push(nullptr);
	auto functionElement = mFunction.Push(nullptr);
	auto switchLabelListElement = mSwitchLabelList.Push(nullptr);
	SemanticAnalysisPass::Analyze(translationUnitList);
}


void ValidationPass::Visit(FunctionDefinition *functionDefinition)
{
	const TypeDescriptor *returnType = functionDefinition->GetPrototype()->GetReturnType();
	auto endsWithJumpElement = mEndsWithJump.Push(false);
	auto hasReturnElement = mHasReturn.Push(false);
	auto nextJumpTargetIdElement = mNextJumpTargetId.Push(0);
	auto switchJumpTargetIdElement = mSwitchJumpTargetId.Push(0);
	auto returnTypeElement = mReturnType.Push(returnType);
	auto functionElement = mFunction.Push(functionDefinition);
	SemanticAnalysisPass::Visit(functionDefinition);

	functionDefinition->SetNumReservedJumpTargetIds(nextJumpTargetIdElement);
	functionDefinition->SetBodyEndsWithJump(endsWithJumpElement || hasReturnElement);

	if (!returnType->IsVoidType() && !hasReturnElement && !functionDefinition->IsNative())
	{
		mErrorBuffer.PushError(CompilerError::NOT_ALL_PATHS_RETURN_A_VALUE, functionDefinition->GetName());
	}
}


void ValidationPass::Visit(FunctionPrototype *functionPrototype)
{
	const TypeDescriptor *typeDescriptor = functionPrototype->GetReturnType();
	if (!typeDescriptor->IsInstantiable())
	{
		mErrorBuffer.PushError(CompilerError::RETURN_OF_UNDEFINED_SIZE, functionPrototype->GetName(), typeDescriptor);
	}
	ParseNodeTraverser::Visit(functionPrototype);
}


void ValidationPass::Visit(Parameter *parameter)
{
	const TypeDescriptor *typeDescriptor = parameter->GetTypeDescriptor();
	if (!typeDescriptor->IsInstantiable())
	{
		mErrorBuffer.PushError(CompilerError::DECLARATION_OF_UNDEFINED_SIZE, parameter->GetName(), typeDescriptor);
	}
}


void ValidationPass::Visit(NamedInitializer *namedInitializer)
{
	TypeAndValue &tav = *namedInitializer->GetTypeAndValue();
	if ((namedInitializer->GetScope() == SCOPE_LOCAL) && tav.IsValueDefined() &&
	    tav.GetTypeDescriptor().IsPrimitiveType())
	{
		namedInitializer->SetStorageElidable(true);
	}

	Initializer *initializer = namedInitializer->GetInitializer();

	if (initializer != nullptr)
	{
		const TypeDescriptor &typeDescriptor = tav.GetTypeDescriptor();
		ValidateInitializer(initializer, typeDescriptor);
	}

	ParseNodeTraverser::Visit(namedInitializer);
}


void ValidationPass::Visit(IfStatement *ifStatement)
{
	CheckReachableCode(ifStatement);
	mEndsWithJump.SetTop(false);
	Traverse(ifStatement->GetCondition());

	bool hasReturn = ifStatement->GetElseStatement() != nullptr;
	bool endsWithJump = hasReturn;
	{
		auto hasReturnElement = mHasReturn.Push(false);
		auto endsWithJumpElement = mEndsWithJump.Push(false);
		Traverse(ifStatement->GetThenStatement());
		ifStatement->SetThenEndsWithJump(endsWithJumpElement || hasReturnElement);
		hasReturn = hasReturn && hasReturnElement;
		endsWithJump = endsWithJump && endsWithJumpElement;
	}

	{
		auto hasReturnElement = mHasReturn.Push(false);
		auto endsWithJumpElement = mEndsWithJump.Push(false);
		Traverse(ifStatement->GetElseStatement());
		hasReturn = hasReturn && hasReturnElement;
		endsWithJump = endsWithJump && endsWithJumpElement;
	}
	mHasReturn.SetTop(mHasReturn.GetTop() || hasReturn);
	mEndsWithJump.SetTop(endsWithJump || hasReturn);
}


void ValidationPass::Visit(SwitchStatement *switchStatement)
{
	CheckReachableCode(switchStatement);
	auto isInSwitchElement = mIsInSwitch.Push(true);
	auto switchLabelListElement = mSwitchLabelList.Push(nullptr);
	mEndsWithJump.SetTop(false);
	Traverse(switchStatement->GetControl());

	bool hasReturn = true;
	SwitchSection *sectionList = switchStatement->GetSectionList();
	if (sectionList != nullptr)
	{
		auto hasDefaultLabelElement = mHasDefaultLabel.Push(false);
		auto hasBreakElement = mHasBreak.Push(false);
		while (sectionList != nullptr)
		{
			auto hasReturnElement = mHasReturn.Push(false);
			Traverse(sectionList);
			hasReturn = hasReturn && hasReturnElement;
			sectionList = NextNode(sectionList);
		}

		// A break that exits the switch lets it complete normally, even when every section
		// also contains a return.
		hasReturn = (hasReturn && hasDefaultLabelElement && !hasBreakElement);
		mHasReturn.SetTop(mHasReturn.GetTop() || hasReturn);
	}

	mEndsWithJump.SetTop(hasReturn);
	switchStatement->SetResolvedLabelList(switchLabelListElement.GetValue());

	const ResolvedSwitchLabel *currLabel = switchLabelListElement.GetValue();
	uint32_t numMatches = 0;
	int32_t minMatch = BOND_INT_MAX;
	int32_t maxMatch = BOND_INT_MIN;
	while (currLabel != nullptr)
	{
		if (!currLabel->IsDefault())
		{
			++numMatches;
			minMatch = min(minMatch, currLabel->GetMatch());
			maxMatch = max(maxMatch, currLabel->GetMatch());
		}

		const ResolvedSwitchLabel *prevLabel = currLabel;
		currLabel = NextNode(currLabel);

		if ((currLabel != nullptr) && (*prevLabel == *currLabel))
		{
			if (currLabel->IsDefault())
			{
				mErrorBuffer.PushError(CompilerError::DUPLICATE_DEFAULT_IN_SWITCH, switchStatement->GetContextToken());
			}
			else
			{
				mErrorBuffer.PushErrorInt(CompilerError::DUPLICATE_CASE_IN_SWITCH, switchStatement->GetContextToken(), currLabel->GetMatch());
			}

			while ((currLabel != nullptr) && (*prevLabel == *currLabel))
			{
				prevLabel = currLabel;
				currLabel = NextNode(currLabel);
			}
		}
	}

	switchStatement->SetNumMatches(numMatches);
	switchStatement->SetMinMatch(minMatch);
	switchStatement->SetMaxMatch(maxMatch);
}


void ValidationPass::Visit(SwitchSection *switchSection)
{
	auto endsWithJumpElement = mEndsWithJump.Push(false);

	const size_t jumpTargetId = GetJumpTargetId();
	switchSection->SetJumpTargetId(jumpTargetId);
	auto switchJumpTargetIdElement = mSwitchJumpTargetId.Push(jumpTargetId);

	SemanticAnalysisPass::Visit(switchSection);

	if (!endsWithJumpElement)
	{
		mErrorBuffer.PushError(CompilerError::UNTERMINATED_SWITCH_SECTION, switchSection->GetLabelList()->GetContextToken());
	}
}


void ValidationPass::Visit(SwitchLabel *switchLabel)
{
	ParseNodeTraverser::Visit(switchLabel);

	ResolvedSwitchLabel &resolvedLabel = switchLabel->GetResolvedLabel();
	resolvedLabel.SetJumpTargetId(mSwitchJumpTargetId.GetTop());

	if (switchLabel->IsDefaultLabel())
	{
		resolvedLabel.SetDefault(true);
		mHasDefaultLabel.SetTop(true);
	}
	else
	{
		resolvedLabel.SetMatch(switchLabel->GetExpression()->GetTypeAndValue().GetIntValue());
	}

	auto switchLabelComparator = [](const ResolvedSwitchLabel &a, const ResolvedSwitchLabel &b)
		{
			if (a.IsDefault())
			{
				return !b.IsDefault();
			}
			return a.GetMatch() < b.GetMatch();
		};

	mSwitchLabelList.SetTop(InsertNodeSorted(mSwitchLabelList.GetTop(), &resolvedLabel, switchLabelComparator));
}


void ValidationPass::Visit(WhileStatement *whileStatement)
{
	CheckReachableCode(whileStatement);
	auto isInLoopElement = mIsInLoop.Push(true);
	mEndsWithJump.SetTop(false);

	bool bodyHasReturn = false;
	bool bodyHasBreak = false;
	bool bodyHasContinue = false;
	{
		auto endsWithJumpElement = mEndsWithJump.Push(false);
		auto hasReturnElement = mHasReturn.Push(false);
		auto hasBreakElement = mHasBreak.Push(false);
		auto hasContinueElement = mHasContinue.Push(false);
		ParseNodeTraverser::Visit(whileStatement);
		bodyHasReturn = hasReturnElement;
		bodyHasBreak = hasBreakElement;
		bodyHasContinue = hasContinueElement;
	}

	// The body of a while loop may never run, so a return in it does not cover the enclosing
	// function. The body of a do-while loop always runs, but a break leaves the loop, and so
	// does a continue unless the condition is constant true.
	if (whileStatement->IsDoLoop() && bodyHasReturn && !bodyHasBreak)
	{
		const TypeAndValue &conditionTav = whileStatement->GetCondition()->GetTypeAndValue();
		const bool conditionIsConstantTrue = conditionTav.IsValueDefined() && conditionTav.GetBoolValue();
		if (!bodyHasContinue || conditionIsConstantTrue)
		{
			// Like an if or switch statement that always returns, the loop cannot complete
			// normally, so it terminates a switch section and makes what follows unreachable.
			mHasReturn.SetTop(true);
			mEndsWithJump.SetTop(true);
		}
	}
}


void ValidationPass::Visit(ForStatement *forStatement)
{
	CheckReachableCode(forStatement);
	auto isInLoopElement = mIsInLoop.Push(true);
	mEndsWithJump.SetTop(false);
	auto endsWithJumpElement = mEndsWithJump.Push(false);
	// The body may never run, so a return in it does not cover the enclosing function.
	auto hasReturnElement = mHasReturn.Push(false);
	// Jumps in the body target this loop, not an enclosing switch or loop.
	auto hasBreakElement = mHasBreak.Push(false);
	auto hasContinueElement = mHasContinue.Push(false);
	SemanticAnalysisPass::Visit(forStatement);
}


void ValidationPass::Visit(JumpStatement *jumpStatement)
{
	CheckReachableCode(jumpStatement);
	ParseNodeTraverser::Visit(jumpStatement);

	bool endsWithJump = true;
	if (jumpStatement->IsBreak())
	{
		if (!mIsInLoop.GetTop() && !mIsInSwitch.GetTop())
		{
			mErrorBuffer.PushError(CompilerError::INVALID_BREAK, jumpStatement->GetContextToken());
			endsWithJump = false;
		}
		else
		{
			mHasBreak.SetTop(true);
		}
	}
	else if (jumpStatement->IsContinue())
	{
		if (!mIsInLoop.GetTop())
		{
			mErrorBuffer.PushError(CompilerError::INVALID_CONTINUE, jumpStatement->GetContextToken());
			endsWithJump = false;
		}
		else
		{
			mHasContinue.SetTop(true);
		}
	}
	else if (jumpStatement->IsReturn())
	{
		mHasReturn.SetTop(true);
		const TypeDescriptor *returnType = mReturnType.GetTop();
		const Expression *rhs = jumpStatement->GetRhs();
		if (rhs == nullptr)
		{
			if (!returnType->IsVoidType())
			{
				mErrorBuffer.PushError(CompilerError::MISSING_RETURN_VALUE, jumpStatement->GetContextToken(), returnType);
			}
		}
		else
		{
			CheckAssignableTypes(
				rhs->GetTypeAndValue(),
				*returnType,
				jumpStatement->GetContextToken(),
				CompilerError::INVALID_RETURN_TYPE_CONVERSION,
				true);
		}
	}
	mEndsWithJump.SetTop(mEndsWithJump.GetTop() || endsWithJump);
}


void ValidationPass::Visit(DeclarativeStatement *declarativeStatement)
{
	const TypeDescriptor *typeDescriptor = declarativeStatement->GetTypeDescriptor();
	if (!typeDescriptor->IsInstantiable())
	{
		mErrorBuffer.PushError(
			CompilerError::DECLARATION_OF_UNDEFINED_SIZE,
			declarativeStatement->GetNamedInitializerList()->GetName(),
			typeDescriptor);
	}
	CheckReachableCode(declarativeStatement);
	mEndsWithJump.SetTop(false);
	ParseNodeTraverser::Visit(declarativeStatement);
}


void ValidationPass::Visit(ExpressionStatement *expressionStatement)
{
	if (expressionStatement->GetExpression() != nullptr)
	{
		CheckReachableCode(expressionStatement);
	}
	mEndsWithJump.SetTop(false);
	ParseNodeTraverser::Visit(expressionStatement);
}


void ValidationPass::Visit(BinaryExpression *binaryExpression)
{
	const Token *op = binaryExpression->GetOperator();
	const TypeDescriptor &lhDescriptor = binaryExpression->GetLhs()->GetTypeDescriptor();
	switch (op->GetTokenType())
	{
		case Token::ASSIGN:
		{
			const TypeDescriptor &typeDescriptor = binaryExpression->GetTypeDescriptor();
			if (!typeDescriptor.IsInstantiable())
			{
				mErrorBuffer.PushError(
					CompilerError::ASSIGNMENT_OF_UNDEFINED_SIZE,
					binaryExpression->GetContextToken(),
					&typeDescriptor);
			}
			const TypeAndValue &rhTav = binaryExpression->GetRhs()->GetTypeAndValue();
			CheckAssignableTypes(rhTav, lhDescriptor, op, CompilerError::INVALID_TYPE_ASSIGNMENT);
		}
		break;
		case Token::ASSIGN_PLUS:
		case Token::ASSIGN_MINUS:
		case Token::OP_PLUS:
		case Token::OP_MINUS:
		{
			CheckPointerArithmeticIsDefined(lhDescriptor, binaryExpression->GetContextToken());
			if ((op->GetTokenType() == Token::OP_PLUS) && !lhDescriptor.IsPointerLikeType())
			{
				// The pointer can also be on the right, as in 'n + p'.
				CheckPointerArithmeticIsDefined(binaryExpression->GetRhs()->GetTypeDescriptor(), binaryExpression->GetContextToken());
			}
		}
		break;
		default:
			break;
	}

	switch (op->GetTokenType())
	{
		case Token::ASSIGN_PLUS:
		case Token::ASSIGN_MINUS:
		case Token::ASSIGN_MULT:
		case Token::ASSIGN_DIV:
		case Token::ASSIGN_MOD:
		case Token::ASSIGN_BIT_AND:
		case Token::ASSIGN_BIT_OR:
		case Token::ASSIGN_BIT_XOR:
		case Token::OP_PLUS:
		case Token::OP_MINUS:
		case Token::OP_STAR:
		case Token::OP_DIV:
		case Token::OP_MOD:
		case Token::OP_AMP:
		case Token::OP_BIT_OR:
		case Token::OP_BIT_XOR:
		case Token::OP_LT:
		case Token::OP_LTE:
		case Token::OP_GT:
		case Token::OP_GTE:
		case Token::OP_EQUAL:
		case Token::OP_NOT_EQUAL:
			CheckNoNegativeToUnsignedConversion(binaryExpression->GetLhs(), binaryExpression->GetRhs(), op);
			break;
		default:
			break;
	}

	ParseNodeTraverser::Visit(binaryExpression);
}


void ValidationPass::Visit(ConditionalExpression *conditionalExpression)
{
	CheckNoNegativeToUnsignedConversion(
		conditionalExpression->GetTrueExpression(),
		conditionalExpression->GetFalseExpression(),
		conditionalExpression->GetContextToken());
	ParseNodeTraverser::Visit(conditionalExpression);
}


void ValidationPass::Visit(UnaryExpression *unaryExpression)
{
	const Token *op = unaryExpression->GetOperator();
	if ((op->GetTokenType() == Token::OP_INC) || (op->GetTokenType() == Token::OP_DEC))
	{
		CheckPointerArithmeticIsDefined(unaryExpression->GetRhs()->GetTypeDescriptor(), op);
	}
	else if (op->GetTokenType() == Token::OP_AMP)
	{
		IdentifierExpression *identifierExpression = CastNode<IdentifierExpression>(unaryExpression->GetRhs());
		if (identifierExpression != nullptr)
		{
			NamedInitializer *namedInitializer = CastNode<NamedInitializer>(identifierExpression->GetDefinition());
			if (namedInitializer != nullptr)
			{
				namedInitializer->SetStorageElidable(false);
			}
		}
	}
	ParseNodeTraverser::Visit(unaryExpression);
}


void ValidationPass::Visit(PostfixExpression *postfixExpression)
{
	// Postfix expressions are only '++' and '--'.
	CheckPointerArithmeticIsDefined(postfixExpression->GetLhs()->GetTypeDescriptor(), postfixExpression->GetOperator());
	ParseNodeTraverser::Visit(postfixExpression);
}


void ValidationPass::Visit(ArraySubscriptExpression *arraySubscriptExpression)
{
	const TypeDescriptor &typeDescriptor = arraySubscriptExpression->GetTypeDescriptor();
	if (!typeDescriptor.IsInstantiable() || typeDescriptor.IsVoidType())
	{
		mErrorBuffer.PushError(
			CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE,
			arraySubscriptExpression->GetContextToken(),
			&arraySubscriptExpression->GetLhs()->GetTypeDescriptor());
	}
	ParseNodeTraverser::Visit(arraySubscriptExpression);
}


void ValidationPass::Visit(FunctionCallExpression *functionCallExpression)
{
	ParseNodeTraverser::Visit(functionCallExpression);

	const TypeDescriptor &lhDescriptor = functionCallExpression->GetLhs()->GetTypeDescriptor();
	const TypeSpecifier *lhSpecifier = lhDescriptor.GetTypeSpecifier();
	const FunctionDefinition *function = CastNode<FunctionDefinition>(lhSpecifier->GetDefinition());
	const FunctionPrototype *prototype = function->GetPrototype();
	const Parameter *paramList = prototype->GetParameterList();
	const Expression *argList = functionCallExpression->GetArgumentList();

	while ((paramList != nullptr) && (argList != nullptr))
	{
		const TypeDescriptor &paramDescriptor = *paramList->GetTypeDescriptor();
		const TypeAndValue &argTav = argList->GetTypeAndValue();
		CheckAssignableTypes(
			argTav,
			paramDescriptor,
			argList->GetContextToken(),
			CompilerError::INVALID_TYPE_ASSIGNMENT,
			true);
		paramList = NextNode(paramList);
		argList = NextNode(argList);
	}
}


void ValidationPass::ValidateInitializer(Initializer *initializer, const TypeDescriptor &typeDescriptor)
{
	const TypeDescriptor &descriptor = initializer->GetTypeDescriptor();
	const Expression *expression = initializer->GetExpression();
	Initializer *initializerList = initializer->GetInitializerList();

	if (descriptor.IsArrayType())
	{
		uint32_t numElements = typeDescriptor.GetLengthExpressionList()->GetTypeAndValue().GetUIntValue();
		const TypeDescriptor elementDescriptor = descriptor.GetDereferencedType();
		if (initializerList != nullptr)
		{
			while ((numElements > 0) && (initializerList != nullptr))
			{
				--numElements;
				ValidateInitializer(initializerList, elementDescriptor);
				initializerList = NextNode(initializerList);
			}

			if (initializerList != nullptr)
			{
				mErrorBuffer.PushError(
					CompilerError::TOO_MANY_INITIALIZERS,
					initializerList->GetContextToken(),
					&descriptor);
			}
		}
		else if (expression != nullptr)
		{
			const ConstantLiteralExpression *constantExpression = CastNode<ConstantLiteralExpression>(expression);
			const bool isStringInitializer =
				elementDescriptor.IsCharType() &&
				(constantExpression != nullptr) &&
				constantExpression->GetTypeDescriptor().IsStringType();

			if (isStringInitializer)
			{
				const uint32_t stringLength = uint32_t(constantExpression->GetValueToken()->GetStringLength() + 1);
				if (stringLength > numElements)
				{
					mErrorBuffer.PushError(
						CompilerError::TOO_MANY_INITIALIZERS,
						expression->GetContextToken(),
						&descriptor);
				}
			}
		}
	}
	else if (expression != nullptr)
	{
		CheckAssignableTypes(
			expression->GetTypeAndValue(),
			descriptor,
			expression->GetContextToken(),
			CompilerError::INVALID_TYPE_ASSIGNMENT,
			true);
	}
	else if (descriptor.IsStructType())
	{
		const TypeSpecifier *structSpecifier = descriptor.GetTypeSpecifier();
		const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(structSpecifier->GetDefinition());
		const DeclarativeStatement *memberDeclarationList = structDeclaration->GetMemberVariableList();

		if (!structDeclaration->IsNative())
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
		}
	}
}


void ValidationPass::CheckReachableCode(const ParseNode *node)
{
	if (mEndsWithJump.GetTop())
	{
		mErrorBuffer.PushError(CompilerError::UNREACHABLE_CODE, node->GetContextToken());
	}
}


size_t ValidationPass::GetJumpTargetId()
{
	const size_t targetId = mNextJumpTargetId.GetTop();
	mNextJumpTargetId.SetTop(targetId + 1);
	return targetId;
}


bool ValidationPass::CheckAssignableTypes(
	const TypeAndValue &fromTav,
	const TypeDescriptor &toType,
	const Token *context,
	CompilerError::Type errorType,
	bool ignoreConst)
{
	const TypeDescriptor &fromType = fromTav.GetTypeDescriptor();
	if (ignoreConst)
	{
		TypeDescriptor nonConstType = toType;
		nonConstType.ClearConst();
		nonConstType.SetUnaddressableLValue();
		if (!AreAssignableTypes(fromType, nonConstType))
		{
			mErrorBuffer.PushError(errorType, context, &fromType, &toType);
			return false;
		}
	}
	else
	{
		if (!AreAssignableTypes(fromType, toType))
		{
			mErrorBuffer.PushError(errorType, context, &fromType, &toType);
			return false;
		}
	}
	if (IsLossyConversion(fromTav, toType))
	{
		mErrorBuffer.PushError(CompilerError::LOSSY_CONVERSION, context, &fromType, &toType);
		return false;
	}
	return true;
}


void ValidationPass::CheckPointerArithmeticIsDefined(const TypeDescriptor &typeDescriptor, const Token *context)
{
	if (typeDescriptor.IsPointerLikeType())
	{
		// void counts as instantiable so that functions may return it, but it has no size to step by.
		const TypeDescriptor pointeeType = typeDescriptor.GetDereferencedType();
		if (!pointeeType.IsInstantiable() || pointeeType.IsVoidType())
		{
			mErrorBuffer.PushError(CompilerError::POINTER_ARITHMETIC_OF_UNDEFINED_SIZE, context, &typeDescriptor);
		}
	}
}


void ValidationPass::CheckNoNegativeToUnsignedConversion(const Expression *lhs, const Expression *rhs, const Token *context)
{
	// Compiler errors hold pointers to their arguments, so the reported operation type needs static storage.
	static const TypeDescriptor UINT_TYPE = TypeDescriptor::GetUIntType();
	static const TypeDescriptor ULONG_TYPE = TypeDescriptor::GetULongType();

	const TypeAndValue &lhTav = lhs->GetTypeAndValue();
	const TypeAndValue &rhTav = rhs->GetTypeAndValue();
	if (lhTav.IsTypeDefined() && rhTav.IsTypeDefined())
	{
		const TypeDescriptor operationType = CombineOperandTypes(lhTav.GetTypeDescriptor(), rhTav.GetTypeDescriptor());
		const TypeDescriptor *reportedType = (operationType.GetPrimitiveType() == Token::KEY_ULONG) ? &ULONG_TYPE : &UINT_TYPE;
		if (MayConvertNegativeToUnsigned(lhTav, operationType))
		{
			mErrorBuffer.PushError(CompilerError::SIGNED_UNSIGNED_MISMATCH, context, &lhTav.GetTypeDescriptor(), reportedType);
		}
		else if (MayConvertNegativeToUnsigned(rhTav, operationType))
		{
			mErrorBuffer.PushError(CompilerError::SIGNED_UNSIGNED_MISMATCH, context, &rhTav.GetTypeDescriptor(), reportedType);
		}
	}
}

}
