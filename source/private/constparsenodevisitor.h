#ifndef PRIVATE_BOND_CONSTPARSENODEVISITOR_H
#define PRIVATE_BOND_CONSTPARSENODEVISITOR_H

#include "bond/compiler/parsenodevisitor.h"

namespace Bond
{

/// \brief A ParseNodeVisitor for visitors that only read parse trees.
///
/// Each non-const Visit method forwards to its const counterpart, and the const Visit methods
/// remain pure virtual. A visitor that derives from ConstParseNodeVisitor must therefore handle
/// every type of ParseNode, so adding a new type of ParseNode fails to compile until the visitor
/// handles it too.
class ConstParseNodeVisitor: public ParseNodeVisitor
{
public:
	virtual ~ConstParseNodeVisitor() {}

	virtual void Visit(TranslationUnit *translationUnit) override { Visit(static_cast<const TranslationUnit *>(translationUnit)); }
	virtual void Visit(IncludeDirective *includeDirective) override { Visit(static_cast<const IncludeDirective *>(includeDirective)); }
	virtual void Visit(NamespaceDefinition *namespaceDefinition) override { Visit(static_cast<const NamespaceDefinition *>(namespaceDefinition)); }
	virtual void Visit(NativeBlock *nativeBlock) override { Visit(static_cast<const NativeBlock *>(nativeBlock)); }
	virtual void Visit(EnumDeclaration *enumDeclaration) override { Visit(static_cast<const EnumDeclaration *>(enumDeclaration)); }
	virtual void Visit(Enumerator *enumerator) override { Visit(static_cast<const Enumerator *>(enumerator)); }
	virtual void Visit(StructDeclaration *structDeclaration) override { Visit(static_cast<const StructDeclaration *>(structDeclaration)); }
	virtual void Visit(FunctionDefinition *functionDefinition) override { Visit(static_cast<const FunctionDefinition *>(functionDefinition)); }
	virtual void Visit(FunctionPrototype *functionPrototype) override { Visit(static_cast<const FunctionPrototype *>(functionPrototype)); }
	virtual void Visit(Parameter *parameter) override { Visit(static_cast<const Parameter *>(parameter)); }
	virtual void Visit(TypeDescriptor *typeDescriptor) override { Visit(static_cast<const TypeDescriptor *>(typeDescriptor)); }
	virtual void Visit(TypeSpecifier *typeSpecifier) override { Visit(static_cast<const TypeSpecifier *>(typeSpecifier)); }
	virtual void Visit(NamedInitializer *namedInitializer) override { Visit(static_cast<const NamedInitializer *>(namedInitializer)); }
	virtual void Visit(Initializer *initializer) override { Visit(static_cast<const Initializer *>(initializer)); }
	virtual void Visit(QualifiedIdentifier *identifier) override { Visit(static_cast<const QualifiedIdentifier *>(identifier)); }
	virtual void Visit(CompoundStatement *compoundStatement) override { Visit(static_cast<const CompoundStatement *>(compoundStatement)); }
	virtual void Visit(IfStatement *ifStatement) override { Visit(static_cast<const IfStatement *>(ifStatement)); }
	virtual void Visit(SwitchStatement *switchStatement) override { Visit(static_cast<const SwitchStatement *>(switchStatement)); }
	virtual void Visit(SwitchSection *switchSection) override { Visit(static_cast<const SwitchSection *>(switchSection)); }
	virtual void Visit(SwitchLabel *switchLabel) override { Visit(static_cast<const SwitchLabel *>(switchLabel)); }
	virtual void Visit(WhileStatement *whileStatement) override { Visit(static_cast<const WhileStatement *>(whileStatement)); }
	virtual void Visit(ForStatement *forStatement) override { Visit(static_cast<const ForStatement *>(forStatement)); }
	virtual void Visit(JumpStatement *jumpStatement) override { Visit(static_cast<const JumpStatement *>(jumpStatement)); }
	virtual void Visit(DeclarativeStatement *declarativeStatement) override { Visit(static_cast<const DeclarativeStatement *>(declarativeStatement)); }
	virtual void Visit(UsingDeclaration *usingDeclaration) override { Visit(static_cast<const UsingDeclaration *>(usingDeclaration)); }
	virtual void Visit(UsingDirective *usingDirective) override { Visit(static_cast<const UsingDirective *>(usingDirective)); }
	virtual void Visit(ExpressionStatement *expressionStatement) override { Visit(static_cast<const ExpressionStatement *>(expressionStatement)); }
	virtual void Visit(ConditionalExpression *conditionalExpression) override { Visit(static_cast<const ConditionalExpression *>(conditionalExpression)); }
	virtual void Visit(BinaryExpression *binaryExpression) override { Visit(static_cast<const BinaryExpression *>(binaryExpression)); }
	virtual void Visit(UnaryExpression *unaryExpression) override { Visit(static_cast<const UnaryExpression *>(unaryExpression)); }
	virtual void Visit(PostfixExpression *postfixExpression) override { Visit(static_cast<const PostfixExpression *>(postfixExpression)); }
	virtual void Visit(MemberExpression *memberExpression) override { Visit(static_cast<const MemberExpression *>(memberExpression)); }
	virtual void Visit(ArraySubscriptExpression *arraySubscriptExpression) override { Visit(static_cast<const ArraySubscriptExpression *>(arraySubscriptExpression)); }
	virtual void Visit(FunctionCallExpression *functionCallExpression) override { Visit(static_cast<const FunctionCallExpression *>(functionCallExpression)); }
	virtual void Visit(CastExpression *castExpression) override { Visit(static_cast<const CastExpression *>(castExpression)); }
	virtual void Visit(PropertyofExpression *propertyofExpression) override { Visit(static_cast<const PropertyofExpression *>(propertyofExpression)); }
	virtual void Visit(ConstantLiteralExpression *constantExpression) override { Visit(static_cast<const ConstantLiteralExpression *>(constantExpression)); }
	virtual void Visit(IdentifierExpression *identifierExpression) override { Visit(static_cast<const IdentifierExpression *>(identifierExpression)); }
	virtual void Visit(ThisExpression *thisExpression) override { Visit(static_cast<const ThisExpression *>(thisExpression)); }
	virtual void Visit(EmptyExpression *emptyExpression) override { Visit(static_cast<const EmptyExpression *>(emptyExpression)); }

	// The const Visit methods are inherited from ParseNodeVisitor as pure virtual methods.
	using ParseNodeVisitor::Visit;
};

}

#endif
