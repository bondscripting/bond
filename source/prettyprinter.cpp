#include "bond/compiler/parsenodes.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/io/outputstream.h"
#include "bond/stl/autostack.h"
#include "bond/stl/cmath.h"
#include "bond/stl/cstdio.h"
#include "bond/tools/prettyprinter.h"
#include "private/constparsenodevisitor.h"
#include <cstring>

namespace Bond
{

class PrettyPrinterCore: private ConstParseNodeVisitor
{
public:
	PrettyPrinterCore(OutputStream &stream, PrettyPrinter::Verbosity verbosity, PrettyPrinter::ConstantFolding folding):
		mStream(stream),
		mTabLevel(0),
		mVerbosity(verbosity),
		mConstantFolding(folding),
		mSpace((verbosity == PrettyPrinter::VERBOSITY_MINIMAL) ? "" : " "),
		mLastChar('\n')
	{}

	virtual ~PrettyPrinterCore() {}

	void Print(const ParseNode *parseNode);
	void PrintList(const ListParseNode *listNode);

	PrettyPrinterCore &operator=(const PrettyPrinterCore &other) = delete;

private:
	// The precedence levels of Bond's expressions, from lowest to highest, as given by its
	// grammar. Every expression has a level, and every place where an expression is printed
	// requires a minimum level. An expression whose level is below the required one is enclosed
	// in parentheses, since parentheses are not represented in the parse tree.
	enum Precedence
	{
		PRECEDENCE_COMMA,
		PRECEDENCE_ASSIGNMENT,
		PRECEDENCE_CONDITIONAL,
		PRECEDENCE_LOGICAL_OR,
		PRECEDENCE_LOGICAL_AND,
		PRECEDENCE_INCLUSIVE_OR,
		PRECEDENCE_EXCLUSIVE_OR,
		PRECEDENCE_AND,
		PRECEDENCE_EQUALITY,
		PRECEDENCE_RELATIONAL,
		PRECEDENCE_SHIFT,
		PRECEDENCE_ADDITIVE,
		PRECEDENCE_MULTIPLICATIVE,
		PRECEDENCE_CAST,
		PRECEDENCE_UNARY,
		PRECEDENCE_POSTFIX,
		PRECEDENCE_PRIMARY
	};

	// The operands of binary and conditional expressions require this level, so that nested
	// binary and conditional expressions are always enclosed in parentheses for readability.
	static constexpr Precedence OPERAND_PRECEDENCE = PRECEDENCE_CAST;

	using ConstParseNodeVisitor::Visit;

	virtual void Visit(const TranslationUnit *translationUnit) override;
	virtual void Visit(const IncludeDirective *includeDirective) override;
	virtual void Visit(const NamespaceDefinition *namespaceDefinition) override;
	virtual void Visit(const NativeBlock *nativeBlock) override;
	virtual void Visit(const EnumDeclaration *enumDeclaration) override;
	virtual void Visit(const Enumerator *enumerator) override;
	virtual void Visit(const StructDeclaration *structDeclaration) override;
	virtual void Visit(const FunctionDefinition *functionDefinition) override;
	virtual void Visit(const FunctionPrototype *functionPrototype) override;
	virtual void Visit(const Parameter *parameter) override;
	virtual void Visit(const TypeDescriptor *typeDescriptor) override;
	virtual void Visit(const TypeSpecifier *typeSpecifier) override;
	virtual void Visit(const NamedInitializer *namedInitializer) override;
	virtual void Visit(const Initializer *initializer) override;
	virtual void Visit(const QualifiedIdentifier *identifier) override;
	virtual void Visit(const CompoundStatement *compoundStatement) override;
	virtual void Visit(const IfStatement *ifStatement) override;
	virtual void Visit(const SwitchStatement *switchStatement) override;
	virtual void Visit(const SwitchSection *switchSection) override;
	virtual void Visit(const SwitchLabel *switchLabel) override;
	virtual void Visit(const WhileStatement *whileStatement) override;
	virtual void Visit(const ForStatement *forStatement) override;
	virtual void Visit(const JumpStatement *jumpStatement) override;
	virtual void Visit(const DeclarativeStatement *declarativeStatement) override;
	virtual void Visit(const UsingDeclaration *usingDeclaration) override;
	virtual void Visit(const UsingDirective *usingDirective) override;
	virtual void Visit(const ExpressionStatement *expressionStatement) override;
	virtual void Visit(const ConditionalExpression *conditionalExpression) override;
	virtual void Visit(const BinaryExpression *binaryExpression) override;
	virtual void Visit(const UnaryExpression *unaryExpression) override;
	virtual void Visit(const PostfixExpression *postfixExpression) override;
	virtual void Visit(const MemberExpression *memberExpression) override;
	virtual void Visit(const ArraySubscriptExpression *arraySubscriptExpression) override;
	virtual void Visit(const FunctionCallExpression *functionCallExpression) override;
	virtual void Visit(const CastExpression *castExpression) override;
	virtual void Visit(const PropertyofExpression *propertyofExpression) override;
	virtual void Visit(const ConstantLiteralExpression *constantExpression) override;
	virtual void Visit(const IdentifierExpression *identifierExpression) override;
	virtual void Visit(const ThisExpression *thisExpression) override;
	virtual void Visit(const EmptyExpression *emptyExpression) override;

	void PrintList(const ListParseNode *listNode, const char *separator);
	void PrintBlockOrStatement(const ParseNode *parseNode);
	void PrintExpression(const Expression *expression, Precedence requiredPrecedence);
	void PrintExpressionList(const Expression *listNode, const char *separator, Precedence requiredPrecedence);
	void PrintDeclarationShapedExpression(const Expression *expression);
	static bool IsDeclarationShaped(const Expression *expression);
	bool PrintFoldedConstant(const Expression *expression);
	void OpenParenthesis(bool parenthesize);
	void CloseParenthesis(bool parenthesize);
	bool ShouldParenthesize(Precedence precedence) const { return precedence < GetRequiredPrecedence(); }
	Precedence GetRequiredPrecedence() const;
	static Precedence GetBinaryPrecedence(const Token *op);

	void Print(const Token *token);
	void Print(const char *text);
	void Print(const char *text, size_t length);
	void PrintInt(int32_t value);
	void PrintStructSize(const Token *token);
	static bool NeedsSeparator(char last, char next);

	void IncrementTab() { ++mTabLevel; }
	void DecrementTab() { --mTabLevel; }
	void Tab();
	void Newline();
	bool IsTopLevelId() const { return mIsTopLevelId.IsEmpty() || mIsTopLevelId.GetTop(); }
	bool IsVerbosityMinimal() const { return mVerbosity == PrettyPrinter::VERBOSITY_MINIMAL; }
	bool ShouldFoldConstants() const { return mConstantFolding == PrettyPrinter::CONSTANT_FOLDING_ON; }
	bool ShouldPrintTabsAndNewlines() const { return mShouldPrintTabsAndNewlines.IsEmpty() || mShouldPrintTabsAndNewlines.GetTop(); }

	IntStack mRequiredPrecedence;
	BoolStack mIsTopLevelId;
	BoolStack mShouldPrintTabsAndNewlines;
	OutputStream &mStream;
	int mTabLevel;
	PrettyPrinter::Verbosity mVerbosity;
	PrettyPrinter::ConstantFolding mConstantFolding;
	const char *mSpace;
	char mLastChar;
};


void PrettyPrinter::Print(const ParseNode *parseNode, OutputStream &stream, Verbosity verbosity,
	ConstantFolding folding) const
{
	PrettyPrinterCore printer(stream, verbosity, folding);
	printer.Print(parseNode);
}


void PrettyPrinter::PrintList(const ListParseNode *listNode, OutputStream &stream, Verbosity verbosity,
	ConstantFolding folding) const
{
	PrettyPrinterCore printer(stream, verbosity, folding);
	printer.PrintList(listNode);
}


void PrettyPrinterCore::Print(const ParseNode *parseNode)
{
	if (parseNode != nullptr)
	{
		parseNode->Accept(*this);
	}
}


void PrettyPrinterCore::PrintList(const ListParseNode *listNode)
{
	const ListParseNode *current = listNode;
	while (current != nullptr)
	{
		Print(current);
		current = current->GetNextNode();
	}
}


void PrettyPrinterCore::Visit(const TranslationUnit *translationUnit)
{
	PrintList(translationUnit->GetIncludeDirectiveList());
	Print("\n");
	PrintList(translationUnit->GetExternalDeclarationList());
}


void PrettyPrinterCore::Visit(const IncludeDirective *includeDirective)
{
	Tab();
	Print("include ");
	Print(includeDirective->GetIncludePath());
	Print(";\n");
}


void PrettyPrinterCore::Visit(const NamespaceDefinition *namespaceDefinition)
{
	Tab();
	Print("namespace ");
	Print(namespaceDefinition->GetName());
	Print("\n");
	Tab();
	Print("{\n");
	IncrementTab();
	PrintList(namespaceDefinition->GetExternalDeclarationList());
	DecrementTab();
	Tab();
	Print("}\n");
}


void PrettyPrinterCore::Visit(const NativeBlock *nativeBlock)
{
	Tab();
	Print("native\n");
	Tab();
	Print("{\n");
	IncrementTab();
	PrintList(nativeBlock->GetNativeDeclarationList());
	DecrementTab();
	Tab();
	Print("}\n");
}


void PrettyPrinterCore::Visit(const EnumDeclaration *enumDeclaration)
{
	Tab();
	Print("enum ");
	Print(enumDeclaration->GetName());
	Print("\n");
	Tab();
	Print("{\n");
	IncrementTab();
	PrintList(enumDeclaration->GetEnumeratorList());
	DecrementTab();
	Tab();
	Print("};\n");
}


void PrettyPrinterCore::Visit(const Enumerator *enumerator)
{
	Tab();
	Print(enumerator->GetName());
	if (ShouldFoldConstants() && enumerator->GetTypeAndValue()->IsValueDefined())
	{
		Print(mSpace);
		Print("=");
		Print(mSpace);
		PrintInt(enumerator->GetTypeAndValue()->GetIntValue());
	}
	else if (enumerator->GetValueExpression() != nullptr)
	{
		Print(mSpace);
		Print("=");
		Print(mSpace);
		PrintExpression(enumerator->GetValueExpression(), PRECEDENCE_CONDITIONAL);
	}
	Print(",\n");
}


void PrettyPrinterCore::Visit(const StructDeclaration *structDeclaration)
{
	Tab();
	Print("struct ");
	Print(structDeclaration->GetName());

	const Token *sizeToken = structDeclaration->GetSizeToken();
	if (sizeToken != nullptr)
	{
		Print("<");
		PrintStructSize(sizeToken);

		const Token *alignmentToken = structDeclaration->GetAlignmentToken();
		if (alignmentToken != nullptr)
		{
			Print(", ");
			PrintStructSize(alignmentToken);
		}
		Print(">");
	}

	if (structDeclaration->GetVariant() != StructDeclaration::VARIANT_NATIVE_STUB)
	{
		Print("\n");
		Tab();
		Print("{\n");
		IncrementTab();
		PrintList(structDeclaration->GetMemberFunctionList());
		PrintList(structDeclaration->GetMemberVariableList());
		DecrementTab();
		Tab();
		Print("}");
	}
	Print(";\n");
}


void PrettyPrinterCore::Visit(const FunctionDefinition *functionDefinition)
{
	Tab();
	Print(functionDefinition->GetPrototype());
	if (functionDefinition->GetBody() != nullptr)
	{
		Print("\n");
		Print(functionDefinition->GetBody());
	}
	else
	{
		Print(";\n");
	}
}


void PrettyPrinterCore::Visit(const FunctionPrototype *functionPrototype)
{
	Print(functionPrototype->GetReturnType());
	Print(" ");
	Print(functionPrototype->GetName());
	Print("(");
	PrintList(functionPrototype->GetParameterList(), IsVerbosityMinimal() ? "," : ", ");
	Print(")");

	if (functionPrototype->IsConst())
	{
		Print(" const");
	}
}


void PrettyPrinterCore::Visit(const Parameter *parameter)
{
	const TypeDescriptor *typeDescriptor = parameter->GetTypeDescriptor();
	if (typeDescriptor->IsDecayedArrayType())
	{
		// Print the array type as it appears in the source, rather than the pointer type that the
		// parser converts it to.
		const TypeDescriptor arrayType = typeDescriptor->GetUndecayedArrayType();
		Visit(&arrayType);
	}
	else
	{
		Print(typeDescriptor);
	}
	Print(" ");
	Print(parameter->GetName());
}


void PrettyPrinterCore::Visit(const TypeDescriptor *typeDescriptor)
{
	if (typeDescriptor->IsPointerType())
	{
		const TypeDescriptor innerType = typeDescriptor->GetDereferencedType();
		Visit(&innerType);
		Print(" *");
		if (typeDescriptor->IsConst())
		{
			Print(" const");
		}
	}
	else if (typeDescriptor->IsArrayType())
	{
		const TypeDescriptor value = typeDescriptor->GetArrayElementType();
		Visit(&value);
		Print("[");
		PrintExpressionList(typeDescriptor->GetLengthExpressionList(), "][", PRECEDENCE_CONDITIONAL);
		Print("]");
	}
	else if (typeDescriptor->IsValueType())
	{
		if (typeDescriptor->IsConst())
		{
			Print("const ");
		}
		Print(typeDescriptor->GetTypeSpecifier());
	}
	else if (typeDescriptor->IsNullType())
	{
		Print("null");
	}
}


void PrettyPrinterCore::Visit(const TypeSpecifier *typeSpecifier)
{
	if (typeSpecifier->GetPrimitiveTypeToken() != nullptr)
	{
		Print(typeSpecifier->GetPrimitiveTypeToken());
	}
	else
	{
		Print(typeSpecifier->GetIdentifier());
	}
}


void PrettyPrinterCore::Visit(const NamedInitializer *namedInitializer)
{
	Print(namedInitializer->GetName());

	if (namedInitializer->GetInitializer() != nullptr)
	{
		Print(mSpace);
		Print("=");
		Print(mSpace);
		Print(namedInitializer->GetInitializer());
	}
}


void PrettyPrinterCore::Visit(const Initializer *initializer)
{
	if (initializer->GetExpression() != nullptr)
	{
		PrintExpression(initializer->GetExpression(), PRECEDENCE_ASSIGNMENT);
	}
	else
	{
		Print("{");
		Print(mSpace);
		PrintList(initializer->GetInitializerList(), IsVerbosityMinimal() ? "," : ", ");
		Print(mSpace);
		Print("}");
	}
}


void PrettyPrinterCore::Visit(const QualifiedIdentifier *identifier)
{
	if (IsTopLevelId())
	{
		auto topLevelIdElement = mIsTopLevelId.Push(false);
		PrintList(identifier, "::");
	}
	else
	{
		Print(identifier->GetName());
	}
}


void PrettyPrinterCore::Visit(const CompoundStatement *compoundStatement)
{
	Tab();
	Print("{\n");
	IncrementTab();
	PrintList(compoundStatement->GetStatementList());
	DecrementTab();
	Tab();
	Print("}\n");
}


void PrettyPrinterCore::Visit(const IfStatement *ifStatement)
{
	Tab();
	Print("if (");
	PrintExpression(ifStatement->GetCondition(), PRECEDENCE_COMMA);
	Print(")\n");

	PrintBlockOrStatement(ifStatement->GetThenStatement());

	if (ifStatement->GetElseStatement() != nullptr)
	{
		Tab();
		Print("else\n");
		PrintBlockOrStatement(ifStatement->GetElseStatement());
	}
}


void PrettyPrinterCore::Visit(const SwitchStatement *switchStatement)
{
	Tab();
	Print("switch (");
	PrintExpression(switchStatement->GetControl(), PRECEDENCE_COMMA);
	Print(")\n");

	Tab();
	Print("{\n");
	IncrementTab();
	PrintList(switchStatement->GetSectionList());
	DecrementTab();
	Tab();
	Print("}\n");
}


void PrettyPrinterCore::Visit(const SwitchSection *switchSection)
{
	PrintList(switchSection->GetLabelList());
	IncrementTab();
	PrintList(switchSection->GetStatementList());
	DecrementTab();
}


void PrettyPrinterCore::Visit(const SwitchLabel *switchLabel)
{
	Tab();
	Print(switchLabel->GetLabel());

	if (switchLabel->GetExpression() != nullptr)
	{
		Print(" ");
		PrintExpression(switchLabel->GetExpression(), PRECEDENCE_CONDITIONAL);
	}

	Print(":\n");
}


void PrettyPrinterCore::Visit(const WhileStatement *whileStatement)
{
	Tab();
	if (whileStatement->IsDoLoop())
	{
		Print("do\n");
		PrintBlockOrStatement(whileStatement->GetBody());
		Tab();
		Print("while (");
		PrintExpression(whileStatement->GetCondition(), PRECEDENCE_COMMA);
		Print(");\n");
	}
	else
	{
		Print("while (");
		PrintExpression(whileStatement->GetCondition(), PRECEDENCE_COMMA);
		Print(")\n");
		PrintBlockOrStatement(whileStatement->GetBody());
	}
}


void PrettyPrinterCore::Visit(const ForStatement *forStatement)
{
	Tab();
	Print("for (");
	{
		auto shouldPrintTabsAndNewlinesElement = mShouldPrintTabsAndNewlines.Push(false);
		Print(forStatement->GetInitializer());
	}
	Print(" ");
	PrintExpression(forStatement->GetCondition(), PRECEDENCE_COMMA);
	Print("; ");
	PrintExpression(forStatement->GetIterationExpression(), PRECEDENCE_COMMA);
	Print(")\n");
	PrintBlockOrStatement(forStatement->GetBody());
}


void PrettyPrinterCore::Visit(const JumpStatement *jumpStatement)
{
	Tab();
	Print(jumpStatement->GetKeyword());

	const Expression *rhs = jumpStatement->GetRhs();
	if (jumpStatement->IsReturn() && (rhs != nullptr))
	{
		Print(" ");
		PrintExpression(rhs, PRECEDENCE_COMMA);
	}

	Print(";");
	Newline();
}


void PrettyPrinterCore::Visit(const DeclarativeStatement *declarativeStatement)
{
	Tab();
	Print(declarativeStatement->GetTypeDescriptor());
	Print(" ");
	PrintList(declarativeStatement->GetNamedInitializerList(), ", ");
	Print(";");
	Newline();
}


void PrettyPrinterCore::Visit(const UsingDeclaration *usingDeclaration)
{
	Tab();
	Print("using ");
	Print(usingDeclaration->GetIdentifier());
	Print(";");
	Newline();
}


void PrettyPrinterCore::Visit(const UsingDirective *usingDirective)
{
	Tab();
	Print("using namespace ");
	Print(usingDirective->GetIdentifier());
	Print(";");
	Newline();
}


void PrettyPrinterCore::Visit(const ExpressionStatement *expressionStatement)
{
	Tab();
	const Expression *expression = expressionStatement->GetExpression();
	if (expression != nullptr)
	{
		if (expressionStatement->GetDeclaratorName() != nullptr)
		{
			// The statement was written so that it could also be read as a declaration, such as
			// 'a * b;' or 'a * b, c;'. Keep that shape, which the parser records.
			PrintDeclarationShapedExpression(expression);
		}
		else if (IsDeclarationShaped(expression))
		{
			// Without parentheses, the statement could also be read as a declaration, which it was
			// not written as, e.g. '(a * b);'.
			Print("(");
			PrintExpression(expression, PRECEDENCE_COMMA);
			Print(")");
		}
		else
		{
			PrintExpression(expression, PRECEDENCE_COMMA);
		}
	}
	Print(";");
	Newline();
}


void PrettyPrinterCore::Visit(const ConditionalExpression *conditionalExpression)
{
	if (!PrintFoldedConstant(conditionalExpression))
	{
		const bool parenthesize = ShouldParenthesize(PRECEDENCE_CONDITIONAL);
		OpenParenthesis(parenthesize);
		PrintExpression(conditionalExpression->GetCondition(), OPERAND_PRECEDENCE);
		Print(mSpace);
		Print("?");
		Print(mSpace);
		PrintExpression(conditionalExpression->GetTrueExpression(), OPERAND_PRECEDENCE);
		Print(mSpace);
		Print(":");
		Print(mSpace);
		PrintExpression(conditionalExpression->GetFalseExpression(), OPERAND_PRECEDENCE);
		CloseParenthesis(parenthesize);
	}
}


void PrettyPrinterCore::Visit(const BinaryExpression *binaryExpression)
{
	if (!PrintFoldedConstant(binaryExpression))
	{
		const Token *op = binaryExpression->GetOperator();
		const Precedence precedence = GetBinaryPrecedence(op);
		const bool parenthesize = ShouldParenthesize(precedence);
		OpenParenthesis(parenthesize);
		// The left operand of an assignment must be a unary expression, so a cast must be
		// parenthesized.
		PrintExpression(binaryExpression->GetLhs(),
			(precedence == PRECEDENCE_ASSIGNMENT) ? PRECEDENCE_UNARY : OPERAND_PRECEDENCE);
		if (op->GetTokenType() != Token::COMMA)
		{
			Print(mSpace);
		}
		Print(op);
		Print(mSpace);
		PrintExpression(binaryExpression->GetRhs(), OPERAND_PRECEDENCE);
		CloseParenthesis(parenthesize);
	}
}


void PrettyPrinterCore::Visit(const UnaryExpression *unaryExpression)
{
	if (!PrintFoldedConstant(unaryExpression))
	{
		const Token *op = unaryExpression->GetOperator();
		const Token::TokenType type = op->GetTokenType();
		const bool parenthesize = ShouldParenthesize(PRECEDENCE_UNARY);
		OpenParenthesis(parenthesize);
		Print(op);
		// The operand of '++' and '--' is a unary expression. The operand of any other unary
		// operator is a cast expression.
		const bool isIncrement = (type == Token::OP_INC) || (type == Token::OP_DEC);
		PrintExpression(unaryExpression->GetRhs(), isIncrement ? PRECEDENCE_UNARY : PRECEDENCE_CAST);
		CloseParenthesis(parenthesize);
	}
}


void PrettyPrinterCore::Visit(const PostfixExpression *postfixExpression)
{
	const bool parenthesize = ShouldParenthesize(PRECEDENCE_POSTFIX);
	OpenParenthesis(parenthesize);
	PrintExpression(postfixExpression->GetLhs(), PRECEDENCE_POSTFIX);
	Print(postfixExpression->GetOperator());
	CloseParenthesis(parenthesize);
}


void PrettyPrinterCore::Visit(const MemberExpression *memberExpression)
{
	const bool parenthesize = ShouldParenthesize(PRECEDENCE_POSTFIX);
	OpenParenthesis(parenthesize);
	PrintExpression(memberExpression->GetLhs(), PRECEDENCE_POSTFIX);
	Print(memberExpression->GetOperator());
	Print(memberExpression->GetMemberName());
	CloseParenthesis(parenthesize);
}


void PrettyPrinterCore::Visit(const ArraySubscriptExpression *arraySubscriptExpression)
{
	const bool parenthesize = ShouldParenthesize(PRECEDENCE_POSTFIX);
	OpenParenthesis(parenthesize);
	PrintExpression(arraySubscriptExpression->GetLhs(), PRECEDENCE_POSTFIX);
	Print("[");
	PrintExpression(arraySubscriptExpression->GetIndex(), PRECEDENCE_COMMA);
	Print("]");
	CloseParenthesis(parenthesize);
}


void PrettyPrinterCore::Visit(const FunctionCallExpression *functionCallExpression)
{
	const bool parenthesize = ShouldParenthesize(PRECEDENCE_POSTFIX);
	OpenParenthesis(parenthesize);
	PrintExpression(functionCallExpression->GetLhs(), PRECEDENCE_POSTFIX);
	Print("(");
	PrintExpressionList(functionCallExpression->GetArgumentList(), ", ", PRECEDENCE_ASSIGNMENT);
	Print(")");
	CloseParenthesis(parenthesize);
}


void PrettyPrinterCore::Visit(const CastExpression *castExpression)
{
	if (!PrintFoldedConstant(castExpression))
	{
		const bool parenthesize = ShouldParenthesize(PRECEDENCE_CAST);
		OpenParenthesis(parenthesize);
		Print("cast<");
		Print(castExpression->GetTargetTypeDescriptor());
		Print(">(");
		PrintExpression(castExpression->GetRhs(), PRECEDENCE_COMMA);
		Print(")");
		CloseParenthesis(parenthesize);
	}
}


void PrettyPrinterCore::Visit(const PropertyofExpression *propertyofExpression)
{
	if (!PrintFoldedConstant(propertyofExpression))
	{
		const bool parenthesize = ShouldParenthesize(PRECEDENCE_UNARY);
		OpenParenthesis(parenthesize);
		Print(propertyofExpression->GetOperator());
		if (propertyofExpression->GetTargetTypeDescriptor() != nullptr)
		{
			Print("<");
			Print(propertyofExpression->GetTargetTypeDescriptor());
			Print(">");
		}
		else
		{
			Print("(");
			PrintExpression(propertyofExpression->GetRhs(), PRECEDENCE_COMMA);
			Print(")");
		}
		CloseParenthesis(parenthesize);
	}
}


void PrettyPrinterCore::Visit(const ConstantLiteralExpression *constantExpression)
{
	Print(constantExpression->GetValueToken());
}


void PrettyPrinterCore::Visit(const ThisExpression *thisExpression)
{
	Print("this");
}


void PrettyPrinterCore::Visit(const IdentifierExpression *identifierExpression)
{
	if (!PrintFoldedConstant(identifierExpression))
	{
		Print(identifierExpression->GetIdentifier());
	}
}


void PrettyPrinterCore::Visit(const EmptyExpression *emptyExpression)
{
	// An empty expression, such as the length of an array whose length is omitted, prints nothing.
}


void PrettyPrinterCore::PrintList(const ListParseNode *listNode, const char *separator)
{
	const ListParseNode *current = listNode;

	if (current != nullptr)
	{
		Print(current);
		current = current->GetNextNode();
	}

	while (current != nullptr)
	{
		Print(separator);
		Print(current);
		current = current->GetNextNode();
	}
}


void PrettyPrinterCore::PrintBlockOrStatement(const ParseNode *parseNode)
{
	if (CastNode<CompoundStatement>(parseNode) != nullptr)
	{
		Print(parseNode);
	}
	else
	{
		IncrementTab();
		Print(parseNode);
		DecrementTab();
	}
}


void PrettyPrinterCore::PrintDeclarationShapedExpression(const Expression *expression)
{
	// The operands of a list of comma operators are printed without parentheses, so that the first
	// one keeps the shape of a type and a declarator, e.g. 'a * b, c'.
	const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(expression);
	if ((binaryExpression != nullptr) && (binaryExpression->GetOperator()->GetTokenType() == Token::COMMA))
	{
		PrintDeclarationShapedExpression(binaryExpression->GetLhs());
		Print(",");
		Print(mSpace);
		PrintExpression(binaryExpression->GetRhs(), PRECEDENCE_ASSIGNMENT);
	}
	else
	{
		PrintExpression(expression, PRECEDENCE_COMMA);
	}
}


bool PrettyPrinterCore::IsDeclarationShaped(const Expression *expression)
{
	// Matches the expressions that print as a type name with array suffixes, followed by '*', any
	// number of further '*' and a name, e.g. 'a * b', 'a[i] * b' and 'a * *b'. The parser could read
	// them as the start of a declaration.
	const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(expression);
	if ((binaryExpression == nullptr) || (binaryExpression->GetOperator()->GetTokenType() != Token::OP_STAR))
	{
		return false;
	}

	const Expression *typeName = binaryExpression->GetLhs();
	const ArraySubscriptExpression *subscript = CastNode<ArraySubscriptExpression>(typeName);
	while (subscript != nullptr)
	{
		typeName = subscript->GetLhs();
		subscript = CastNode<ArraySubscriptExpression>(typeName);
	}
	if (CastNode<IdentifierExpression>(typeName) == nullptr)
	{
		return false;
	}

	const Expression *declarator = binaryExpression->GetRhs();
	const UnaryExpression *dereference = CastNode<UnaryExpression>(declarator);
	while ((dereference != nullptr) && (dereference->GetOperator()->GetTokenType() == Token::OP_STAR))
	{
		declarator = dereference->GetRhs();
		dereference = CastNode<UnaryExpression>(declarator);
	}
	const IdentifierExpression *name = CastNode<IdentifierExpression>(declarator);
	return (name != nullptr) && name->GetIdentifier()->IsTerminal();
}


void PrettyPrinterCore::PrintExpression(const Expression *expression, Precedence requiredPrecedence)
{
	auto requiredPrecedenceElement = mRequiredPrecedence.Push(int32_t(requiredPrecedence));
	Print(expression);
}


void PrettyPrinterCore::PrintExpressionList(const Expression *listNode, const char *separator, Precedence requiredPrecedence)
{
	auto requiredPrecedenceElement = mRequiredPrecedence.Push(int32_t(requiredPrecedence));
	PrintList(listNode, separator);
}


bool PrettyPrinterCore::PrintFoldedConstant(const Expression *expression)
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (!ShouldFoldConstants() || !tav.IsValueDefined())
	{
		return false;
	}

	// Format the value as a literal of the same type, so that the output is valid Bond.
	char buffer[64];
	Precedence precedence = PRECEDENCE_PRIMARY;
	const TypeDescriptor &typeDescriptor = tav.GetTypeDescriptor();
	switch (typeDescriptor.GetPrimitiveType())
	{
		case Token::KEY_BOOL:
			Bond::snprintf(buffer, sizeof(buffer), "%s", tav.GetBoolValue() ? "true" : "false");
			break;

		case Token::KEY_CHAR:
		{
			const uint8_t c = uint8_t(tav.GetIntValue());
			if ((c == '\'') || (c == '\\'))
			{
				Bond::snprintf(buffer, sizeof(buffer), "'\\%c'", char(c));
			}
			else if ((c >= 0x20) && (c < 0x7f))
			{
				Bond::snprintf(buffer, sizeof(buffer), "'%c'", char(c));
			}
			else
			{
				Bond::snprintf(buffer, sizeof(buffer), "'\\x%02" BOND_PRIx32 "'", uint32_t(c));
			}
		}
		break;

		case Token::KEY_UCHAR:
			// There are no uchar literals.
			Bond::snprintf(buffer, sizeof(buffer), "cast<uchar>(%" BOND_PRIu32 ")", uint32_t(uint8_t(tav.GetUIntValue())));
			precedence = PRECEDENCE_CAST;
			break;

		case Token::KEY_INT:
		{
			const int32_t value = tav.GetIntValue();
			if (value == BOND_INT_MIN)
			{
				// Its magnitude is out of range as a decimal int literal, but not as a hex one.
				Bond::snprintf(buffer, sizeof(buffer), "0x80000000");
			}
			else
			{
				Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRId32, value);
			}
		}
		break;

		case Token::KEY_UINT:
			Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRIu32 "u", tav.GetUIntValue());
			break;

		case Token::KEY_LONG:
		{
			const int64_t value = tav.GetLongValue();
			if (value == BOND_LONG_MIN)
			{
				Bond::snprintf(buffer, sizeof(buffer), "0x8000000000000000L");
			}
			else
			{
				Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRId64 "L", value);
			}
		}
		break;

		case Token::KEY_ULONG:
			Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRIu64 "UL", tav.GetULongValue());
			break;

		case Token::KEY_FLOAT:
		case Token::KEY_DOUBLE:
		{
			const bool isFloat = typeDescriptor.GetPrimitiveType() == Token::KEY_FLOAT;
			const double value = isFloat ? double(tav.GetFloatValue()) : tav.GetDoubleValue();
			if (!Bond::isfinite(value))
			{
				// There are no literals for infinities and NaNs.
				return false;
			}

			// Enough digits to read back the same value. A number without a decimal point or an
			// exponent would be an integer literal.
			char number[48];
			Bond::snprintf(number, sizeof(number), isFloat ? "%.9g" : "%.17g", value);
			const char *point = (strpbrk(number, ".e") == nullptr) ? ".0" : "";
			Bond::snprintf(buffer, sizeof(buffer), "%s%s%s", number, point, isFloat ? "f" : "");
		}
		break;

		default:
			return false;
	}

	if (buffer[0] == '-')
	{
		precedence = PRECEDENCE_UNARY;
	}

	const bool parenthesize = ShouldParenthesize(precedence);
	OpenParenthesis(parenthesize);
	Print(buffer);
	CloseParenthesis(parenthesize);
	return true;
}


void PrettyPrinterCore::OpenParenthesis(bool parenthesize)
{
	if (parenthesize)
	{
		Print("(");
	}
}


void PrettyPrinterCore::CloseParenthesis(bool parenthesize)
{
	if (parenthesize)
	{
		Print(")");
	}
}


PrettyPrinterCore::Precedence PrettyPrinterCore::GetRequiredPrecedence() const
{
	return mRequiredPrecedence.IsEmpty() ? PRECEDENCE_COMMA : Precedence(mRequiredPrecedence.GetTop());
}


PrettyPrinterCore::Precedence PrettyPrinterCore::GetBinaryPrecedence(const Token *op)
{
	const Token::TokenType type = op->GetTokenType();
	if (type == Token::COMMA)
	{
		return PRECEDENCE_COMMA;
	}
	if (ASSIGNMENT_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_ASSIGNMENT;
	}
	if (EQUALITY_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_EQUALITY;
	}
	if (RELATIONAL_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_RELATIONAL;
	}
	if (SHIFT_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_SHIFT;
	}
	if (ADDITIVE_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_ADDITIVE;
	}
	if (MULTIPLICATIVE_OPERATORS_TYPESET.Contains(type))
	{
		return PRECEDENCE_MULTIPLICATIVE;
	}

	switch (type)
	{
		case Token::OP_LOGICAL_OR: return PRECEDENCE_LOGICAL_OR;
		case Token::OP_LOGICAL_AND: return PRECEDENCE_LOGICAL_AND;
		case Token::OP_BIT_OR: return PRECEDENCE_INCLUSIVE_OR;
		case Token::OP_BIT_XOR: return PRECEDENCE_EXCLUSIVE_OR;
		case Token::OP_AMP: return PRECEDENCE_AND;
		default: break;
	}

	// Not a binary operator. Parenthesize the expression wherever it appears.
	return PRECEDENCE_COMMA;
}


void PrettyPrinterCore::Print(const Token *token)
{
	if (token != nullptr)
	{
		const StringView &text = token->GetText();
		Print(text.data(), text.size());
	}
}


void PrettyPrinterCore::Print(const char *text)
{
	Print(text, strlen(text));
}


void PrettyPrinterCore::Print(const char *text, size_t length)
{
	if (length > 0)
	{
		// Neighbouring tokens whose characters would be lexed differently when joined, such as '-'
		// followed by '-', must be separated.
		if (NeedsSeparator(mLastChar, text[0]))
		{
			mStream.Print(" ");
		}
		PrintTo(StringView(text, length), mStream);
		mLastChar = text[length - 1];
	}
}


void PrettyPrinterCore::PrintInt(int32_t value)
{
	char buffer[32];
	if (value == BOND_INT_MIN)
	{
		Bond::snprintf(buffer, sizeof(buffer), "0x80000000");
	}
	else
	{
		Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRId32, value);
	}
	Print(buffer);
}


void PrettyPrinterCore::PrintStructSize(const Token *token)
{
	char buffer[32];
	Bond::snprintf(buffer, sizeof(buffer), "%" BOND_PRIu32, CastValue(*token, Token::KEY_UINT).mUInt);
	Print(buffer);
}


bool PrettyPrinterCore::NeedsSeparator(char last, char next)
{
	if ((last != '\0') && (last == next) && (strchr("+-&|<>:/", last) != nullptr))
	{
		// e.g. '++', '--', '&&', '||', '<<', '>>', '::' and '//'.
		return true;
	}
	if (next == '=')
	{
		// e.g. '+=', '<=', '==' and '!='.
		return strchr("+-*/%&|^<>=!", last) != nullptr;
	}
	// '/*' starts a comment and '->' is the arrow operator.
	return ((last == '/') && (next == '*')) || ((last == '-') && (next == '>'));
}


void PrettyPrinterCore::Tab()
{
	if (ShouldPrintTabsAndNewlines() && !IsVerbosityMinimal())
	{
		for (int i = 0; i < mTabLevel; ++i)
		{
			Print("\t");
		}
	}
}


void PrettyPrinterCore::Newline()
{
	if (ShouldPrintTabsAndNewlines())
	{
		Print("\n");
	}
}

}
