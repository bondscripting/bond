#include "bond/compiler/compilererror.h"
#include "bond/compiler/codegenerator.h"
#include "bond/compiler/parsenodetraverser.h"
#include "bond/compiler/parsenodeutil.h"
#include "bond/io/outputstream.h"
#include "bond/stl/algorithm.h"
#include "bond/stl/autostack.h"
#include "bond/stl/list.h"
#include "bond/stl/map.h"
#include "bond/stl/vector.h"
#include "bond/systems/assert.h"
#include "bond/systems/math.h"
#include "bond/tools/cboutil.h"
#include "bond/types/opcodes.h"
#include "bond/types/value.h"
#include "bond/version.h"

namespace Bond
{

class OpCodeSet
{
public:
	OpCodeSet(OpCode opCodeI, OpCode opCodeL):
		mOpCodeInt(opCodeI),
		mOpCodeUInt(opCodeI),
		mOpCodeLong(opCodeL),
		mOpCodeULong(opCodeL),
		mOpCodeFloat(OPCODE_NOP),
		mOpCodeDouble(OPCODE_NOP)
	{}

	OpCodeSet(OpCode opCodeI, OpCode opCodeL, OpCode opCodeF, OpCode opCodeD):
		mOpCodeInt(opCodeI),
		mOpCodeUInt(opCodeI),
		mOpCodeLong(opCodeL),
		mOpCodeULong(opCodeL),
		mOpCodeFloat(opCodeF),
		mOpCodeDouble(opCodeD)
	{}

	OpCodeSet(OpCode opCodeI, OpCode opCodeUI, OpCode opCodeL, OpCode opCodeUL, OpCode opCodeF, OpCode opCodeD):
		mOpCodeInt(opCodeI),
		mOpCodeUInt(opCodeUI),
		mOpCodeLong(opCodeL),
		mOpCodeULong(opCodeUL),
		mOpCodeFloat(opCodeF),
		mOpCodeDouble(opCodeD)
	{}

	OpCode GetPointerOpCode(PointerSize size) const
	{
		if (size == POINTER_64BIT)
		{
			return mOpCodeULong;
		}
		return mOpCodeUInt;
	}

	OpCode GetOpCode(const TypeDescriptor &typeDescriptor) const
	{
		return GetOpCode(typeDescriptor.GetPrimitiveType());
	}

	OpCode GetOpCode(Token::TokenType type) const
	{
		switch (type)
		{
			case Token::KEY_BOOL:
			case Token::KEY_CHAR:
			case Token::KEY_SHORT:
			case Token::KEY_INT:
				return mOpCodeInt;
			case Token::KEY_UCHAR:
			case Token::KEY_USHORT:
			case Token::KEY_UINT:
				return mOpCodeUInt;
			case Token::KEY_LONG:
				return mOpCodeLong;
			case Token::KEY_ULONG:
				return mOpCodeULong;
			case Token::KEY_FLOAT:
				return mOpCodeFloat;
			case Token::KEY_DOUBLE:
				return mOpCodeDouble;
			default:
				return OPCODE_NOP;
		}
	}

private:
	OpCode mOpCodeInt;
	OpCode mOpCodeUInt;
	OpCode mOpCodeLong;
	OpCode mOpCodeULong;
	OpCode mOpCodeFloat;
	OpCode mOpCodeDouble;
};


static const OpCodeSet INC_OPCODES(OPCODE_INCI, OPCODE_INCL);
static const OpCodeSet LOAD_OPCODES(OPCODE_LOAD32, OPCODE_LOAD64);
static const OpCodeSet STORE_OPCODES(OPCODE_STORE32, OPCODE_STORE64);
static const OpCodeSet ADD_OPCODES(OPCODE_ADDI, OPCODE_ADDL, OPCODE_ADDF, OPCODE_ADDD);
static const OpCodeSet SUB_OPCODES(OPCODE_SUBI, OPCODE_SUBL, OPCODE_SUBF, OPCODE_SUBD);
static const OpCodeSet MUL_OPCODES(OPCODE_MULI, OPCODE_MULL, OPCODE_MULF, OPCODE_MULD);
static const OpCodeSet DIV_OPCODES(OPCODE_DIVI, OPCODE_DIVUI, OPCODE_DIVL, OPCODE_DIVUL, OPCODE_DIVF, OPCODE_DIVD);
static const OpCodeSet REM_OPCODES(OPCODE_REMI, OPCODE_REMUI, OPCODE_REML, OPCODE_REMUL, OPCODE_NOP, OPCODE_NOP);
static const OpCodeSet LSH_OPCODES(OPCODE_LSHI, OPCODE_LSHL);
static const OpCodeSet RSH_OPCODES(OPCODE_RSHI, OPCODE_RSHUI, OPCODE_RSHL, OPCODE_RSHUL, OPCODE_NOP, OPCODE_NOP);
static const OpCodeSet AND_OPCODES(OPCODE_ANDI, OPCODE_ANDL);
static const OpCodeSet OR_OPCODES(OPCODE_ORI, OPCODE_ORL);
static const OpCodeSet XOR_OPCODES(OPCODE_XORI, OPCODE_XORL);
static const OpCodeSet NEG_OPCODES(OPCODE_NEGI, OPCODE_NEGL, OPCODE_NEGF, OPCODE_NEGD);
static const OpCodeSet CMPEQ_OPCODES(OPCODE_CMPEQI, OPCODE_CMPEQL, OPCODE_CMPEQF, OPCODE_CMPEQD);
static const OpCodeSet CMPNE_OPCODES(OPCODE_CMPNEI, OPCODE_CMPNEL, OPCODE_CMPNEF, OPCODE_CMPNED);
static const OpCodeSet CMPLT_OPCODES(OPCODE_CMPLTI, OPCODE_CMPLTUI, OPCODE_CMPLTL, OPCODE_CMPLTUL, OPCODE_CMPLTF, OPCODE_CMPLTD);
static const OpCodeSet CMPLE_OPCODES(OPCODE_CMPLEI, OPCODE_CMPLEUI, OPCODE_CMPLEL, OPCODE_CMPLEUL, OPCODE_CMPLEF, OPCODE_CMPLED);
static const OpCodeSet CMPGT_OPCODES(OPCODE_CMPGTI, OPCODE_CMPGTUI, OPCODE_CMPGTL, OPCODE_CMPGTUL, OPCODE_CMPGTF, OPCODE_CMPGTD);
static const OpCodeSet CMPGE_OPCODES(OPCODE_CMPGEI, OPCODE_CMPGEUI, OPCODE_CMPGEL, OPCODE_CMPGEUL, OPCODE_CMPGEF, OPCODE_CMPGED);
static const OpCodeSet RETURN_OPCODES(OPCODE_RETURN32, OPCODE_RETURN64, OPCODE_RETURN32, OPCODE_RETURN64);


// Shifts take the type of their promoted left operand, as in C. Other operators combine both operand types.
static TypeDescriptor GetBinaryOperationType(const TypeDescriptor &lhDescriptor, const TypeDescriptor &rhDescriptor, const OpCodeSet &opCodeSet)
{
	if ((&opCodeSet == &LSH_OPCODES) || (&opCodeSet == &RSH_OPCODES))
	{
		return PromoteType(lhDescriptor);
	}
	return CombineOperandTypes(lhDescriptor, rhDescriptor);
}


// Returns the conditional branch that performs the given int comparison and branches if its result
// is jumpIfTrue, or NUM_OPCODES if there is none. For ints, a relation is false exactly when its
// inverse is true, e.g. !(a < b) is a >= b.
static OpCode GetFusedBranchOpCode(OpCode compareOpCode, bool jumpIfTrue)
{
	switch (compareOpCode)
	{
		case OPCODE_CMPEQI: return jumpIfTrue ? OPCODE_IFEQI : OPCODE_IFNEI;
		case OPCODE_CMPNEI: return jumpIfTrue ? OPCODE_IFNEI : OPCODE_IFEQI;
		case OPCODE_CMPLTI: return jumpIfTrue ? OPCODE_IFLTI : OPCODE_IFGEI;
		case OPCODE_CMPLEI: return jumpIfTrue ? OPCODE_IFLEI : OPCODE_IFGTI;
		case OPCODE_CMPGTI: return jumpIfTrue ? OPCODE_IFGTI : OPCODE_IFLEI;
		case OPCODE_CMPGEI: return jumpIfTrue ? OPCODE_IFGEI : OPCODE_IFLTI;
		default: return NUM_OPCODES;
	}
}


// Returns whether the expression is an integer constant that an increment instruction can add,
// and sets delta to the value to add. The constant is negated for a subtraction.
static bool GetIncrementDelta(const Expression *expression, bool negate, int64_t &delta)
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (!tav.IsValueDefined() || !expression->GetTypeDescriptor().IsIntegerType())
	{
		return false;
	}

	// Limit the range before negating, which would overflow for the smallest long.
	const int64_t value = tav.AsLongValue();
	if ((value < -128) || (value > 128))
	{
		return false;
	}
	delta = negate ? -value : value;
	return IsExactlyRepresentable<int8_t>(delta);
}


// Returns whether the expression is a constant integer zero, false or null.
static bool IsZeroConstant(const Expression *expression)
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (!tav.IsValueDefined())
	{
		return false;
	}

	const TypeDescriptor &typeDescriptor = expression->GetTypeDescriptor();
	if (typeDescriptor.IsNullType())
	{
		return true;
	}
	if (typeDescriptor.IsBooleanType())
	{
		return !tav.GetBoolValue();
	}
	if (typeDescriptor.IsIntegerType())
	{
		return tav.AsLongValue() == 0;
	}
	return false;
}


// Returns whether two expressions accepted by GeneratorCore::IsFrameLocation name the same
// location: the same variable, the same member of the same location, or the same constant index
// into the same location.
static bool IsSameFrameLocation(const Expression *a, const Expression *b)
{
	const IdentifierExpression *identifierA = CastNode<IdentifierExpression>(a);
	const IdentifierExpression *identifierB = CastNode<IdentifierExpression>(b);
	if ((identifierA != nullptr) || (identifierB != nullptr))
	{
		return
			(identifierA != nullptr) &&
			(identifierB != nullptr) &&
			(identifierA->GetDefinition() == identifierB->GetDefinition());
	}

	const MemberExpression *memberA = CastNode<MemberExpression>(a);
	const MemberExpression *memberB = CastNode<MemberExpression>(b);
	if ((memberA != nullptr) || (memberB != nullptr))
	{
		return
			(memberA != nullptr) &&
			(memberB != nullptr) &&
			(memberA->GetDefinition() == memberB->GetDefinition()) &&
			IsSameFrameLocation(memberA->GetLhs(), memberB->GetLhs());
	}

	const ArraySubscriptExpression *subscriptA = CastNode<ArraySubscriptExpression>(a);
	const ArraySubscriptExpression *subscriptB = CastNode<ArraySubscriptExpression>(b);
	return
		(subscriptA != nullptr) &&
		(subscriptB != nullptr) &&
		subscriptA->GetIndex()->GetTypeAndValue().IsValueDefined() &&
		subscriptB->GetIndex()->GetTypeAndValue().IsValueDefined() &&
		(subscriptA->GetIndex()->GetTypeAndValue().AsLongValue() == subscriptB->GetIndex()->GetTypeAndValue().AsLongValue()) &&
		IsSameFrameLocation(subscriptA->GetLhs(), subscriptB->GetLhs());
}


// Returns the statement if it is a break or continue statement, alone or as the only statement of
// a block. Returns null otherwise.
static const JumpStatement *GetLoneBreakOrContinue(const ParseNode *statement)
{
	const CompoundStatement *compoundStatement = CastNode<CompoundStatement>(statement);
	if (compoundStatement != nullptr)
	{
		const ListParseNode *statementList = compoundStatement->GetStatementList();
		if ((statementList == nullptr) || (NextNode(statementList) != nullptr))
		{
			return nullptr;
		}
		statement = statementList;
	}

	const JumpStatement *jumpStatement = CastNode<JumpStatement>(statement);
	if ((jumpStatement != nullptr) && (jumpStatement->IsBreak() || jumpStatement->IsContinue()))
	{
		return jumpStatement;
	}
	return nullptr;
}


// Returns the last statement of a loop body, looking into nested blocks, if it is an if statement
// with no else-branch, a non-constant condition and a lone break statement. Returns null otherwise.
static const IfStatement *GetTailBreak(const ParseNode *body)
{
	const CompoundStatement *compoundStatement = CastNode<CompoundStatement>(body);
	while (compoundStatement != nullptr)
	{
		const ListParseNode *statement = compoundStatement->GetStatementList();
		if (statement == nullptr)
		{
			return nullptr;
		}
		while (NextNode(statement) != nullptr)
		{
			statement = NextNode(statement);
		}
		body = statement;
		compoundStatement = CastNode<CompoundStatement>(body);
	}

	const IfStatement *ifStatement = CastNode<IfStatement>(body);
	if ((ifStatement != nullptr) &&
	    (ifStatement->GetElseStatement() == nullptr) &&
	    !ifStatement->GetCondition()->GetTypeAndValue().IsValueDefined())
	{
		const JumpStatement *jumpStatement = GetLoneBreakOrContinue(ifStatement->GetThenStatement());
		if ((jumpStatement != nullptr) && jumpStatement->IsBreak())
		{
			return ifStatement;
		}
	}
	return nullptr;
}


class GeneratorCore: private ParseNodeTraverser
{
public:
	GeneratorCore(
			Allocator &allocator,
			OutputStream &stream,
			CompilerErrorBuffer &errorBuffer,
			const TranslationUnit *translationUnitList,
			PointerSize pointerSize,
			bool emitDebugInfo):
		mQualifiedNameIndexMap(QualifiedNameIndexMap::allocator_type(&allocator)),
		mQualifiedNameList(QualifiedNameList::allocator_type(&allocator)),
		mStringIndexMap(StringIndexMap::allocator_type(&allocator)),
		mStringList(StringList::allocator_type(&allocator)),
		mValue32IndexMap(Value32IndexMap::allocator_type(&allocator)),
		mValue32List(Value32List::allocator_type(&allocator)),
		mValue64IndexMap(Value64IndexMap::allocator_type(&allocator)),
		mValue64List(Value64List::allocator_type(&allocator)),
		mFunctionList(FunctionList::allocator_type(&allocator)),
		mNativeMemberList(NativeMemberList::allocator_type(&allocator)),
		mDataList(DataList::allocator_type(&allocator)),
		mAllocator(allocator),
		mStream(stream),
		mErrorBuffer(errorBuffer),
		mTranslationUnitList(translationUnitList),
		mLastComparison(nullptr),
		mLastComparisonPos(0),
		mBranchCondition(nullptr),
		mLastWideTruthTest(nullptr),
		mTailBreak(nullptr),
		mTailBreakLabel(0),
		mPointerSize(pointerSize),
		mEmitDebugInfo(emitDebugInfo)
	{}

	GeneratorCore(const GeneratorCore &other) = delete;
	GeneratorCore &operator=(const GeneratorCore &other) = delete;

	void Generate();

private:
	enum Fixedness
	{
		PREFIX,
		POSTFIX
	};

	struct ValueRef
	{
		enum Context
		{
			CONTEXT_NONE,
			CONTEXT_FP_INDIRECT,
			CONTEXT_FP_OFFSET,
			CONTEXT_STACK_VALUE,
			CONTEXT_ADDRESS_INDIRECT,
			CONTEXT_CONSTANT_VALUE,
			CONTEXT_MEMBER_FUNCTION,
			CONTEXT_NATIVE_MEMBER,

			// A 32-bit or 64-bit value at mOffset from the pointer stored at mFrameOffset in the
			// frame, both of which fit in 16 bits. It is read with load32_ind/load64_ind and written
			// with store32_ind/store64_ind. Only the read-modify-write emitters create it (see
			// EmitPrepareReadModifyWrite), and it never leaves them.
			CONTEXT_FP_POINTER_INDIRECT,
		};

		ValueRef():
			mContext(CONTEXT_NONE),
			mThisPointerContext(CONTEXT_NONE),
			mConstantValue(nullptr),
			mNativeMember(nullptr),
			mOffset(0),
			mFrameOffset(0)
		{}

		explicit ValueRef(Context context):
			mContext(context),
			mThisPointerContext(CONTEXT_NONE),
			mConstantValue(nullptr),
			mNativeMember(nullptr),
			mOffset(0),
			mFrameOffset(0)
		{}

		ValueRef(Context context, int32_t offset):
			mContext(context),
			mThisPointerContext(CONTEXT_NONE),
			mConstantValue(nullptr),
			mNativeMember(nullptr),
			mOffset(offset),
			mFrameOffset(0)
		{}

		ValueRef(Context context, const ValueRef &thisPointerRef, const NamedInitializer *nativeMember = nullptr):
			mContext(context),
			mThisPointerContext(thisPointerRef.mContext),
			mConstantValue(nullptr),
			mNativeMember(nativeMember),
			mOffset(thisPointerRef.mOffset),
			mFrameOffset(0)
		{}

		explicit ValueRef(const TypeAndValue *constantValue):
			mContext(CONTEXT_CONSTANT_VALUE),
			mThisPointerContext(CONTEXT_NONE),
			mConstantValue(constantValue),
			mNativeMember(nullptr),
			mOffset(0),
			mFrameOffset(0)
		{}

		ValueRef GetThisPointerValueRef() const { return ValueRef(mThisPointerContext, mOffset); }

		Context mContext;
		Context mThisPointerContext;
		const TypeAndValue *mConstantValue;
		const NamedInitializer *mNativeMember;
		int32_t mOffset;
		int32_t mFrameOffset;
	};

	struct JumpEntry
	{
		JumpEntry(size_t opCodePos, size_t toLabel):
			mOpCodePos(opCodePos),
			mToLabel(toLabel),
			mToPos(0)
		{}
		size_t mOpCodePos;
		size_t mToLabel;
		size_t mToPos;
		size_t GetFromPos() const { return mOpCodePos + 3; }
	};

	// An entry of a function's extended instruction table, executed by the ext instruction.
	struct ExtTableEntry
	{
		ExtTableEntry(OpCode opCode, int32_t operand):
			mOpCode(opCode),
			mOperand(operand)
		{}
		OpCode mOpCode;
		int32_t mOperand;
	};

	// An entry of a function's line number table. It describes the instructions from mCodeOffset to the
	// next entry. The file is recorded for each entry, because the static initializer contains code from
	// every input file.
	struct LineTableEntry
	{
		LineTableEntry(uint32_t codeOffset, uint32_t line, const char *fileName):
			mFileName(fileName),
			mCodeOffset(codeOffset),
			mLine(line)
		{}
		const char *mFileName;
		uint32_t mCodeOffset;
		uint32_t mLine;
	};

	typedef Vector<uint8_t> ByteCode;
	typedef Vector<size_t> LabelList;
	typedef Vector<JumpEntry> JumpList;
	typedef Vector<ExtTableEntry> ExtTable;
	typedef Map<uint64_t, uint16_t> ExtIndexMap;
	typedef Vector<LineTableEntry> LineTable;

	struct CompiledFunction
	{
		CompiledFunction(
				const FunctionDefinition *definition,
				Allocator &allocator,
				uint32_t argSize,
				uint32_t packedArgSize,
				uint32_t framePointerAlignment,
				uint16_t nameIndex):
			mDefinition(definition),
			mByteCode(ByteCode::allocator_type(&allocator)),
			mLabelList(LabelList::allocator_type(&allocator)),
			mJumpList(JumpList::allocator_type(&allocator)),
			mExtTable(ExtTable::allocator_type(&allocator)),
			mExtIndexMap(ExtIndexMap::allocator_type(&allocator)),
			mLineTable(LineTable::allocator_type(&allocator)),
			mArgSize(argSize),
			mPackedArgSize(packedArgSize),
			mLocalSize(0),
			mStackSize(0),
			mFramePointerAlignment(framePointerAlignment),
			mNameIndex(nameIndex)
		{}
		const FunctionDefinition *mDefinition;
		ByteCode mByteCode;
		LabelList mLabelList;
		JumpList mJumpList;
		ExtTable mExtTable;
		ExtIndexMap mExtIndexMap;
		LineTable mLineTable;

		uint32_t mArgSize;
		uint32_t mPackedArgSize;
		uint32_t mLocalSize;
		uint32_t mStackSize;
		uint32_t mFramePointerAlignment;
		uint16_t mNameIndex;
	};

	struct InitializerIndex
	{
		explicit InitializerIndex(bool isLocal): mCurrentOffset(0), mZeroSize(0), mIsLocal(isLocal) {}
		int32_t mCurrentOffset;
		int32_t mZeroSize;
		bool mIsLocal;
	};

	struct QualifiedNameEntry
	{
		QualifiedNameEntry(const Symbol *symbol, const StringView &suffix): mSymbol(symbol), mSuffix(suffix) {}

		bool operator<(const QualifiedNameEntry &other) const
		{
			return (mSymbol == other.mSymbol) ? (mSuffix < other.mSuffix) : (mSymbol < other.mSymbol);
		}

		const Symbol *mSymbol;
		StringView mSuffix;
	};

	struct NativeMemberEntry
	{
		NativeMemberEntry(const NamedInitializer *nativeMember, uint16_t getterIndex, uint16_t setterIndex):
			mNativeMember(nativeMember),
			mGetterNameIndex(getterIndex),
			mSetterNameIndex(setterIndex)
		{}

		NativeMemberEntry &operator=(const NativeMemberEntry &other) = delete;

		const NamedInitializer *mNativeMember;
		const uint16_t mGetterNameIndex;
		const uint16_t mSetterNameIndex;
	};

	struct DataEntry
	{
		DataEntry(const NamedInitializer *data, uint16_t nameIndex):
			mData(data),
			mNameIndex(nameIndex)
		{}

		const NamedInitializer *mData;
		uint16_t mNameIndex;
	};

	typedef Map<QualifiedNameEntry, uint16_t> QualifiedNameIndexMap;
	typedef Map<StringView, uint16_t> StringIndexMap;
	typedef Map<Value32, uint16_t> Value32IndexMap;
	typedef Map<Value64, uint16_t> Value64IndexMap;
	typedef Vector<QualifiedNameEntry> QualifiedNameList;
	typedef Vector<StringView> StringList;
	typedef Vector<Value32> Value32List;
	typedef Vector<Value64> Value64List;
	typedef List<CompiledFunction> FunctionList;
	typedef Vector<NativeMemberEntry> NativeMemberList;
	typedef Vector<DataEntry> DataList;
	typedef AutoStack<CompiledFunction *> FunctionStack;
	typedef AutoStack<ValueRef> ValueRefStack;
	typedef AutoStack<const Token *> TokenStack;
	typedef SizeStack LabelStack;

	virtual void Traverse(const ParseNode *parseNode) override;
	void TraverseOmitOptionalTemporaries(const Expression *expression);
	bool TraverseCollapseNotOperators(const Expression *expression, bool truthValueOnly);
	void TraverseOmitConstantFolding(const Expression *expression);

	virtual void Visit(const TranslationUnit *translationUnit) override;
	virtual void Visit(const EnumDeclaration *enumDeclaration) override {}
	virtual void Visit(const FunctionDefinition *functionDefinition) override;
	virtual void Visit(const TypeDescriptor *typeDescriptor) override {}
	virtual void Visit(const NamedInitializer *namedInitializer) override;
	virtual void Visit(const CompoundStatement *compoundStatement) override;
	virtual void Visit(const IfStatement *ifStatement) override;
	virtual void Visit(const SwitchStatement *switchStatement) override;
	virtual void Visit(const SwitchSection *switchSection) override;
	virtual void Visit(const WhileStatement *whileStatement) override;
	virtual void Visit(const ForStatement *forStatement) override;
	virtual void Visit(const JumpStatement *jumpStatement) override;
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

	bool ProcessConstantExpression(const Expression *expression);

	void EmitInitializer(const Initializer *initializer, InitializerIndex &index, int32_t offset, bool isLast);
	void EmitZero(InitializerIndex &index, int32_t offset, uint32_t size);
	void FlushZero(InitializerIndex &index, bool isLast);
	void AdvancePointer(InitializerIndex &index, int32_t offset);

	ValueRef EmitCallNativeGetter(const ValueRef &thisPointerRef, const NamedInitializer *member);

	void EmitPushValueRefAs(const ValueRef &valueRef, const TypeDescriptor &sourceType, const TypeDescriptor &destType);
	void EmitPushValueRef(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor);
	void EmitPushFramePointerIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset);
	void EmitPushFramePointerIndirectValue32(int32_t offset);
	void EmitPushFramePointerIndirectValue64(int32_t offset);
	void EmitPushFramePointerIndirectPointer(int32_t offset);
	void EmitPushAddressIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset);
	void EmitLoadThroughFramePointer(uint32_t wordSize, int32_t frameOffset, int32_t offset);
	void EmitPushStackValue(const TypeDescriptor &typeDescriptor, int32_t offset);

	void EmitPushConstantAs(const TypeAndValue &typeAndValue, const TypeDescriptor &destType);
	void EmitPushConstant(const TypeAndValue &typeAndValue);
	void EmitPushConstantInt(int32_t value);
	void EmitPushConstantUInt(uint32_t value);
	void EmitPushConstantLong(int64_t value);
	void EmitPushConstantULong(uint64_t value);
	void EmitPushConstantFloat(float value);
	void EmitPushConstantDouble(double value);
	void EmitPushConstantUnit(int sign, const TypeDescriptor &typeDescriptor);

	void EmitPopValueRef(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor);
	void EmitPopFramePointerIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset);
	void EmitPopFramePointerIndirectValue32(int32_t offset);
	void EmitPopFramePointerIndirectValue64(int32_t offset);
	void EmitPopAddressIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset);
	void EmitStoreThroughFramePointer(uint32_t wordSize, int32_t frameOffset, int32_t offset);
	ValueRef EmitPrepareReadModifyWrite(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor, bool isOperandBelow);
	void EmitKeepReadModifyWriteValue(const ValueRef &valueRef);
	void EmitStoreReadModifyWrite(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor);
	uint32_t GetWordAccessSize(const TypeDescriptor &typeDescriptor) const;
	OpCode GetOffsetAccessOpCode(const TypeDescriptor &typeDescriptor, int32_t offset, bool isStore) const;
	ValueRef EmitAccumulateAddressOffset(const ValueRef &valueRef);
	void EmitAccumulateAddressOffset(int32_t offset);
	void EmitPointerAddConstant(int64_t offset);

	void EmitCast(const TypeDescriptor &sourceType, const TypeDescriptor &destType);
	void EmitCastWithoutNarrowing32(const TypeDescriptor &sourceType, const TypeDescriptor &destType);

	ValueRef EmitCommaOperator(const BinaryExpression *binaryExpression);
	ValueRef EmitSimpleBinaryOperator(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet);
	bool TryEmitTruthTest(const BinaryExpression *binaryExpression);

	void EmitLogicalOperator(
		const BinaryExpression *binaryExpression,
		OpCode branchOpCode,
		OpCode negatedOpCode,
		OpCode altBranchOpCode,
		OpCode negatedAltOpCode);

	ValueRef EmitAssignmentOperator(const BinaryExpression *binaryExpression);
	ValueRef EmitCompoundAssignmentOperator(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet);
	bool HasSideEffects(const Expression *expression) const;
	bool IsUnobservableLhsFirst(const Expression *lhs, const Expression *rhs) const;
	bool IsFrameLocation(const Expression *expression) const;
	bool IsSelfIncrement(const Expression *lhs, const Expression *rhs, int64_t &delta) const;
	bool TryEmitIncrement(const ValueRef &lhRef, const TypeDescriptor &lhDescriptor, int64_t delta);
	bool TryEmitIndirectIncrement(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor, int64_t delta, Fixedness fixedness);
	static bool IsIncrementTarget(const ValueRef &valueRef);
	void EmitIncrementInstruction(OpCode opCode, int32_t frameOffset, int64_t delta);
	ValueRef EmitPointerCompoundAssignmentOperator(const Expression *pointerExpression, const Expression *offsetExpression, int sign);
	ValueRef EmitPointerArithmetic(const Expression *pointerExpression, const Expression *offsetExpression, int sign, bool isSubscript);
	bool IsUnobservableIndexFirst(const Expression *base, const Expression *index) const;
	bool IsFixedAddressBase(const Expression *base) const;
	bool IsFixedLocation(const Expression *expression) const;
	ValueRef EmitPointerComparison(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet);
	ValueRef EmitPointerDifference(const Expression *lhs, const Expression *rhs);
	void EmitPointerOffset(const Expression *offsetExpression, int32_t elementSize);
	OpCode EmitPushPointerOffsetIndex(const Expression *offsetExpression, int32_t elementSize);
	void EmitApplyPointerOffsetIndex(OpCode offsetOpCode, int32_t elementSize);

	ValueRef EmitPointerIncrementOperator(const Expression *expression, const Expression *operand, Fixedness fixedness, int sign);
	ValueRef EmitIncrementOperator(const Expression *expression, const Expression *operand, Fixedness fixedness, int sign);
	ValueRef EmitSignOperator(const UnaryExpression *unaryExpression);
	ValueRef EmitNotOperator(const UnaryExpression *unaryExpression);
	ValueRef EmitBitwiseNotOperator(const UnaryExpression *unaryExpression);
	ValueRef EmitAddressOfOperator(const UnaryExpression *unaryExpression);
	void EmitPushAddressOfValueRef(const ValueRef &valueRef);
	ValueRef EmitAddressOfValueRef(const ValueRef &valueRef);
	ValueRef EmitDereferenceOperator(const UnaryExpression *unaryExpression);
	ValueRef EmitDereferenceValueRef(const ValueRef &valueRef, const TypeDescriptor *typeDescriptor);
	void EmitLoadMem(const TypeDescriptor &typeDescriptor);

	void EmitArgumentList(const Expression *argList, const Parameter *paramList);
	ValueRef EmitFunctionCall(const FunctionCallExpression *functionCallExpression, bool hasReturnOffset, int32_t returnOffset);

	void EmitJump(OpCode opCode, size_t toLabel);
	void EmitConditionalJump(const Expression *condition, bool jumpIfTrue, size_t toLabel);
	void TraverseLoopBody(const ParseNode *body, const IfStatement *tailBreak, size_t loopStartLabel);
	void EmitBinaryOpCode(const Expression *expression, OpCode opCode);

	struct LoadFusionCandidate;
	void RecordLoadFusionCandidate(LoadFusionCandidate &candidate, size_t start, int32_t operand);
	bool IsLoadFusionCandidateLast(const LoadFusionCandidate &candidate);
	bool TakeLoadFusionCandidate(LoadFusionCandidate &candidate);
	bool TakeFramePointerIndex();
	bool TakePointerOffset();

	void EmitOpCodeWithOffset(OpCode opCode, int32_t offset);
	void EmitOpCodeWithSize(OpCode opCode, uint32_t size);
	void EmitExtInstruction(OpCode opCode, int32_t operand);
	void EmitOpCode(OpCode opCode);
	void RecordLine();
	void EmitQualifiedName(const Symbol *symbol, const char *suffix = "");
	void EmitValue16(Value16 value);
	void EmitValue32At(Value32 value, size_t pos);
	void EmitIndexedValue32(Value32 value);
	void EmitIndexedValue64(Value64 value);

	ValueRef::Context TransformContext(ValueRef::Context targetContext, const TypeDescriptor &typeDescriptor) const;

	void ResolveJumps();
	const JumpEntry *FindJumpEntry(const JumpList &jumpList, size_t opCodePos) const;

	void WriteCbo();
	void WriteConstantTable();
	uint32_t WriteFunctionList(uint16_t functionIndex, uint16_t lineIndex);
	void WriteLineTable(const CompiledFunction &compiledFunction, uint16_t lineIndex);
	uint32_t WriteNativeMemberList(uint16_t functionIndex);
	uint32_t WriteDataList(uint16_t dataIndex);
	void WriteQualifiedName(const QualifiedNameEntry &entry);
	void WriteQualifiedNameIndices(const Symbol *symbol);
	void WriteString(const StringView &stringView);
	void WriteSizeAndType(const TypeDescriptor &type);
	void WriteParamListSignature(const Parameter *parameterList, bool includeThis);
	void WriteValue16(Value16 value);
	void WriteValue32(Value32 value);
	void WriteValue64(Value64 value);

	bool Is64BitPointer() const { return mPointerSize == POINTER_64BIT; }
	CompiledFunction &GetFunction() { return *mFunction.GetTop(); }
	ByteCode &GetByteCode() { return GetFunction().mByteCode; }
	bool GetEmitOptionalTemporaries() const { return (mFlags.GetTop() & FLAG_OMIT_OPTIONAL_TEMPORARIES) == 0; }
	bool GetCollapseNotOperators() const { return (mFlags.GetTop() & FLAG_COLLAPSE_NOT_OPERATORS) != 0; }
	bool GetOmitConstantFolding() const { return (mFlags.GetTop() & FLAG_OMIT_CONSTANT_FOLDING) != 0; }
	bool GetTruthValueOnly() const { return (mFlags.GetTop() & FLAG_TRUTH_VALUE_ONLY) != 0; }
	const Token *GetSourceToken(const ParseNode *parseNode) const;
	void ApplyStackDelta(int32_t delta);
	int32_t AllocateLocal(const TypeDescriptor &typeDescriptor);
	size_t CreateLabel();
	void SetLabelValue(size_t label, size_t value);
	uint16_t MapQualifiedName(const Symbol *symbol, const char *suffix = "");
	uint16_t MapString(const StringView &str);
	uint16_t MapValue32(const Value32 &value32);
	uint16_t MapValue64(const Value64 &value32);
	uint16_t MapExtEntry(CompiledFunction &compiledFunction, OpCode opCode, int32_t operand);
	uint16_t MapLineTableStrings();

	void AssertStackEmpty();
	void PushError(CompilerError::Type type);

	static const uint32_t FLAG_OMIT_OPTIONAL_TEMPORARIES = 1 << 0;
	static const uint32_t FLAG_COLLAPSE_NOT_OPERATORS = 1 << 1;
	static const uint32_t FLAG_OMIT_CONSTANT_FOLDING = 1 << 2;

	// Only whether the value of the expression is zero matters, not the value itself. Set only
	// together with FLAG_COLLAPSE_NOT_OPERATORS, for the conditions of statements and of the
	// conditional operator, and for the operands of !, && and || within them.
	static const uint32_t FLAG_TRUTH_VALUE_ONLY = 1 << 3;

	QualifiedNameIndexMap mQualifiedNameIndexMap;
	QualifiedNameList mQualifiedNameList;
	StringIndexMap mStringIndexMap;
	StringList mStringList;
	Value32IndexMap mValue32IndexMap;
	Value32List mValue32List;
	Value64IndexMap mValue64IndexMap;
	Value64List mValue64List;
	FunctionList mFunctionList;
	NativeMemberList mNativeMemberList;
	DataList mDataList;
	ValueRefStack mValueRef;
	FunctionStack mFunction;
	LabelStack mContinueLabel;
	LabelStack mBreakLabel;
	UIntStack mLocalOffset;
	UIntStack mStackTop;
	UIntStack mFlags;
	BoolStack mExpressionIsNegated;

	// The tokens that locate the parse nodes being compiled. The one at the top gives the source line of
	// the instructions being emitted. It is null outside of any node that has a token.
	TokenStack mSourceToken;

	Allocator &mAllocator;
	OutputStream &mStream;
	CompilerErrorBuffer &mErrorBuffer;
	const TranslationUnit *mTranslationUnitList;

	// The last comparison compiled to an int compare instruction that a conditional branch can
	// absorb, and the position of that instruction.
	const Expression *mLastComparison;
	size_t mLastComparisonPos;

	// Instructions that a load or a store emitted directly after them can absorb:
	// - mLastFramePointerPush: the push of a pointer from the frame (load32_ind/load64_ind,
	//   store32_ind/store64_ind). mOperand is the frame offset.
	// - mLastPointerOffset: a ptroffi (loadc_x/load32_x/load64_x, storec_x/store32_x/store64_x).
	//   mOperand is the element size.
	// - mLastFramePointerIndex: the push of a pointer from the frame followed by a ptroffi that adds
	//   an index below it (loadc_indx/load32_indx/load64_indx, storec_indx/store32_indx/
	//   store64_indx). mOperand is the frame offset and mElementSize the element size. Its ptroffi is
	//   mLastPointerOffset too.
	// A candidate spans mStart to mEnd in the bytecode of mFunction, and changes the stack by
	// mStackDelta. It is only valid while it ends the bytecode, its first instruction is still
	// mOpCode and no label refers to a position after its start.
	struct LoadFusionCandidate
	{
		LoadFusionCandidate(): mFunction(nullptr), mStart(0), mEnd(0), mOperand(0), mElementSize(0), mStackDelta(0), mOpCode(OPCODE_NOP) {}
		const CompiledFunction *mFunction;
		size_t mStart;
		size_t mEnd;
		int32_t mOperand;
		int32_t mElementSize;
		int32_t mStackDelta;
		OpCode mOpCode;
	};
	LoadFusionCandidate mLastFramePointerPush;
	LoadFusionCandidate mLastPointerOffset;
	LoadFusionCandidate mLastFramePointerIndex;

	// The condition that EmitConditionalJump is compiling, and the last comparison against zero
	// within such a condition that pushed a 64-bit value for ifzl or ifnzl to test.
	const Expression *mBranchCondition;
	const Expression *mLastWideTruthTest;

	// The 'if (c) break;' that ends the body of the innermost constant true loop being compiled, if
	// any, and the loop's start label. It compiles to a branch back to the start when c is false,
	// which replaces the loop's back-edge.
	const IfStatement *mTailBreak;
	size_t mTailBreakLabel;

	PointerSize mPointerSize;
	bool mEmitDebugInfo;
};


void CodeGenerator::Generate(const TranslationUnit *translationUnitList, OutputStream &stream)
{
	GeneratorCore generator(mAllocator, stream, mErrorBuffer, translationUnitList, mPointerSize, mEmitDebugInfo);
	generator.Generate();
}


void GeneratorCore::Generate()
{
	const uint16_t nameIndex = MapQualifiedName(nullptr);
	mFunctionList.emplace_back(nullptr, mAllocator, 0, 0, uint32_t(BOND_SLOT_SIZE), nameIndex);
	CompiledFunction &function = mFunctionList.back();
	auto functionElement = mFunction.Push(&function);
	auto localOffsetElement = mLocalOffset.Push(0);
	auto stackTopElement = mStackTop.Push(0);
	auto flagsElement = mFlags.Push(0);
	auto sourceTokenElement = mSourceToken.Push(nullptr);
	TraverseList(mTranslationUnitList);

	if (!function.mByteCode.empty())
	{
		EmitOpCode(OPCODE_RETURN);
	}

	ResolveJumps();
	WriteCbo();
}


void GeneratorCore::Traverse(const ParseNode *parseNode)
{
	auto flagsElement = mFlags.Push(0);
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(parseNode));
	ParseNodeTraverser::Traverse(parseNode);
}


void GeneratorCore::TraverseOmitOptionalTemporaries(const Expression *expression)
{
	auto flagsElement = mFlags.Push(uint32_t(FLAG_OMIT_OPTIONAL_TEMPORARIES));
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(expression));
	ParseNodeTraverser::Traverse(expression);

	// Remove any temporaries that may have been left on the stack.
	const ValueRef::Context context = mValueRef.GetTop().mContext;
	if ((context == ValueRef::CONTEXT_ADDRESS_INDIRECT) ||
	    (context == ValueRef::CONTEXT_STACK_VALUE))
	{
		EmitOpCode(OPCODE_POP);
	}
}


bool GeneratorCore::TraverseCollapseNotOperators(const Expression *expression, bool truthValueOnly)
{
	auto expressionIsNegatedElement = mExpressionIsNegated.Push(false);
	auto flagsElement = mFlags.Push(FLAG_COLLAPSE_NOT_OPERATORS | (truthValueOnly ? FLAG_TRUTH_VALUE_ONLY : 0));
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(expression));
	ParseNodeTraverser::Traverse(expression);
	return expressionIsNegatedElement.GetValue();
}


void GeneratorCore::TraverseOmitConstantFolding(const Expression *expression)
{
	auto flagsElement = mFlags.Push(uint32_t(FLAG_OMIT_CONSTANT_FOLDING));
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(expression));
	ParseNodeTraverser::Traverse(expression);
}


void GeneratorCore::Visit(const TranslationUnit *translationUnit)
{
	if (translationUnit->RequiresCodeGeneration())
	{
		ParseNodeTraverser::Visit(translationUnit);
	}
}


void GeneratorCore::Visit(const FunctionDefinition *functionDefinition)
{
	const FunctionPrototype *prototype = functionDefinition->GetPrototype();
	uint32_t offset = (functionDefinition->GetScope() == SCOPE_STRUCT_MEMBER) ? uint32_t(BOND_SLOT_SIZE) : 0;
	uint32_t packedOffset = offset;
	uint32_t framePointerAlignment = uint32_t(BOND_SLOT_SIZE);
	const Parameter *parameterList = prototype->GetParameterList();
	while (parameterList != nullptr)
	{
		const TypeDescriptor *typeDescriptor = parameterList->GetTypeDescriptor();
		const uint32_t alignment = max(typeDescriptor->GetAlignment(mPointerSize), uint32_t(BOND_SLOT_SIZE));
		offset += typeDescriptor->GetSize(mPointerSize);
		offset = AlignUp(offset, alignment);
		packedOffset += typeDescriptor->GetStackSize(mPointerSize);
		framePointerAlignment = max(framePointerAlignment, alignment);
		parameterList->SetOffset(-int32_t(offset));
		parameterList = NextNode(parameterList);
	}

	const uint16_t nameIndex = MapQualifiedName(functionDefinition);
	mFunctionList.emplace_back(
		functionDefinition,
		mAllocator,
		offset,
		packedOffset,
		framePointerAlignment,
		nameIndex);
	CompiledFunction &function = mFunctionList.back();
	function.mLabelList.resize(functionDefinition->GetNumReservedJumpTargetIds());

	if (!functionDefinition->IsNative())
	{
		auto functionElement = mFunction.Push(&function);
		auto localOffsetElement = mLocalOffset.Push(0);
		auto stackTopElement = mStackTop.Push(0);
		Traverse(functionDefinition->GetBody());

		// The trailing return is omitted when control can't reach the end of the body.
		if (functionDefinition->GetPrototype()->GetReturnType()->IsVoidType() &&
		    !functionDefinition->BodyEndsWithJump())
		{
			// It belongs to the line of the brace that closes the body.
			auto sourceTokenElement = mSourceToken.Push(functionDefinition->GetBody()->GetCloseBrace());
			EmitOpCode(OPCODE_RETURN);
		}
	}
}


void GeneratorCore::Visit(const NamedInitializer *namedInitializer)
{
	switch (namedInitializer->GetScope())
	{
		case SCOPE_GLOBAL:
		{
			const TypeAndValue *typeAndValue = namedInitializer->GetTypeAndValue();
			const uint16_t nameIndex = MapQualifiedName(namedInitializer);
			if (typeAndValue->IsValueDefined())
			{
				switch (typeAndValue->GetTypeDescriptor().GetSignatureType())
				{
					case SIG_LONG:
					case SIG_ULONG:
					case SIG_DOUBLE:
						MapValue64(Value64(typeAndValue->GetULongValue()));
						break;
					default:
						break;
				}
			}
			else
			{
				const Initializer *initializer = namedInitializer->GetInitializer();
				if (initializer != nullptr)
				{
					InitializerIndex index(false);
					EmitOpCode(OPCODE_LEA_G);
					EmitValue16(Value16(nameIndex));
					EmitInitializer(initializer, index, 0, true);
					FlushZero(index, true);
				}
			}
			mDataList.emplace_back(namedInitializer, nameIndex);
		}
		break;

		case SCOPE_LOCAL:
		{
			if (!namedInitializer->IsStorageElidable())
			{
				const TypeDescriptor &lhDescriptor = namedInitializer->GetTypeAndValue()->GetTypeDescriptor();
				const int32_t offset = AllocateLocal(lhDescriptor);
				namedInitializer->SetOffset(offset);
				const Initializer *initializer = namedInitializer->GetInitializer();
				if (initializer != nullptr)
				{
					InitializerIndex index(true);
					EmitInitializer(initializer, index, offset, true);
					FlushZero(index, true);
				}
			}
		}
		break;

		case SCOPE_STRUCT_MEMBER:
			if (namedInitializer->IsNativeStructMember())
			{
				const uint16_t getterIndex = MapQualifiedName(namedInitializer, BOND_NATIVE_GETTER_SUFFIX);
				const uint16_t setterIndex = MapQualifiedName(namedInitializer, BOND_NATIVE_SETTER_SUFFIX);
				mNativeMemberList.emplace_back(namedInitializer, getterIndex, setterIndex);
			}
			break;
	}
}


void GeneratorCore::Visit(const CompoundStatement *compoundStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	ParseNodeTraverser::Visit(compoundStatement);
	AssertStackEmpty();
}


void GeneratorCore::Visit(const IfStatement *ifStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	const Expression *condition = ifStatement->GetCondition();
	const TypeAndValue &conditionTav = condition->GetTypeAndValue();
	const JumpStatement *loopJump = nullptr;

	if (conditionTav.IsValueDefined())
	{
		if (conditionTav.GetBoolValue())
		{
			Traverse(ifStatement->GetThenStatement());
		}
		else if (ifStatement->GetElseStatement() != nullptr)
		{
			Traverse(ifStatement->GetElseStatement());
		}
	}
	else if (ifStatement == mTailBreak)
	{
		// The tail 'if (c) break;' of a constant true loop branches back to the loop start when c
		// is false, and falls through to the loop end otherwise.
		EmitConditionalJump(condition, false, mTailBreakLabel);
	}
	else if ((ifStatement->GetElseStatement() == nullptr) &&
	         ((loopJump = GetLoneBreakOrContinue(ifStatement->GetThenStatement())) != nullptr))
	{
		// 'if (c) break;' and 'if (c) continue;' compile to a single conditional branch.
		const size_t toLabel = loopJump->IsBreak() ? mBreakLabel.GetTop() : mContinueLabel.GetTop();
		EmitConditionalJump(condition, true, toLabel);
	}
	else
	{
		const size_t thenEndLabel = CreateLabel();
		EmitConditionalJump(condition, false, thenEndLabel);

		Traverse(ifStatement->GetThenStatement());
		size_t thenEndPos = GetByteCode().size();

		if (ifStatement->GetElseStatement() != nullptr)
		{
			// No jump over the else-branch is needed when control can't reach the end of the
			// then-branch.
			const bool jumpOverElse = !ifStatement->ThenEndsWithJump();
			const size_t elseEndLabel = jumpOverElse ? CreateLabel() : 0;
			if (jumpOverElse)
			{
				EmitJump(OPCODE_GOTO, elseEndLabel);
			}
			thenEndPos = GetByteCode().size();

			Traverse(ifStatement->GetElseStatement());
			if (jumpOverElse)
			{
				SetLabelValue(elseEndLabel, GetByteCode().size());
			}
		}

		SetLabelValue(thenEndLabel, thenEndPos);
	}
	AssertStackEmpty();
}


void GeneratorCore::Visit(const SwitchStatement *switchStatement)
{
	const size_t endLabel = CreateLabel();
	auto breakElement = mBreakLabel.Push(endLabel);
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());

	const Expression *control = switchStatement->GetControl();
	const TypeDescriptor &controlDescriptor = control->GetTypeDescriptor();
	auto controlRef = mValueRef.Push();
	Traverse(control);
	EmitPushValueRef(controlRef, controlDescriptor);

	const uint32_t numMatches = switchStatement->GetNumMatches();
	const int32_t minMatch = switchStatement->GetMinMatch();
	const int32_t maxMatch = switchStatement->GetMaxMatch();
	const uint32_t range = maxMatch - minMatch;
	const bool doLookupSwitch = (numMatches <= 0) || (((numMatches * 2) - 2) < range);
	size_t jumpTableSize = 0;

	if (doLookupSwitch)
	{
		EmitOpCode(OPCODE_LOOKUPSWITCH);
		jumpTableSize = (2 + (numMatches * 2)) * sizeof(Value32);
	}
	else
	{
		EmitOpCode(OPCODE_TABLESWITCH);
		jumpTableSize = (4 + range) * sizeof(Value32);
	}

	ByteCode &byteCode = GetByteCode();
	const size_t jumpTableStart = AlignUp(byteCode.size(), sizeof(Value32));
	const size_t jumpTableEnd = jumpTableStart + jumpTableSize;

	// Add space for the jump table and emit the switch sections.
	byteCode.resize(jumpTableEnd, 0);
	TraverseList(switchStatement->GetSectionList());
	const size_t endPos = byteCode.size();
	SetLabelValue(endLabel, endPos);

	// Now that the switch sections have been generated, the jump table can be resolved.
	const LabelList &labelList = GetFunction().mLabelList;
	const ResolvedSwitchLabel *resolvedLabels = switchStatement->GetResolvedLabelList();

	int32_t defaultOffset = 0;
	if ((resolvedLabels != nullptr) && resolvedLabels->IsDefault())
	{
		defaultOffset = uint32_t(labelList[resolvedLabels->GetJumpTargetId()] - jumpTableEnd);
		resolvedLabels = NextNode(resolvedLabels);
	}
	else
	{
		defaultOffset = uint32_t(endPos - jumpTableEnd);
	}

	EmitValue32At(Value32(defaultOffset), jumpTableStart);

	if (doLookupSwitch)
	{
		EmitValue32At(Value32(numMatches), jumpTableStart + sizeof(Value32));
		size_t pos = jumpTableStart + (2 * sizeof(Value32));
		while (resolvedLabels != nullptr)
		{
			const int32_t offset = int32_t(labelList[resolvedLabels->GetJumpTargetId()] - jumpTableEnd);
			EmitValue32At(Value32(resolvedLabels->GetMatch()), pos);
			EmitValue32At(Value32(offset), pos + sizeof(Value32));
			pos += 2 * sizeof(Value32);
			resolvedLabels = NextNode(resolvedLabels);
		}
	}
	else
	{
		EmitValue32At(Value32(minMatch), jumpTableStart + sizeof(Value32));
		EmitValue32At(Value32(maxMatch), jumpTableStart + (2 * sizeof(Value32)));
		size_t pos = jumpTableStart + (3 * sizeof(Value32));
		for (uint32_t i = 0; i <= range; ++i)
		{
			const int32_t match = minMatch + i;
			int32_t offset = 0;
			if ((resolvedLabels != nullptr) && (match >= resolvedLabels->GetMatch()))
			{
				offset = int32_t(labelList[resolvedLabels->GetJumpTargetId()] - jumpTableEnd);
				EmitValue32At(Value32(offset), pos);
				resolvedLabels = NextNode(resolvedLabels);
			}
			else
			{
				offset = defaultOffset;
			}
			EmitValue32At(Value32(offset), pos);
			pos += sizeof(Value32);
		}
	}
	AssertStackEmpty();
}


void GeneratorCore::Visit(const SwitchSection *switchSection)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	const size_t sectionStartPos = GetByteCode().size();
	SetLabelValue(switchSection->GetJumpTargetId(), sectionStartPos);
	TraverseList(switchSection->GetStatementList());
	AssertStackEmpty();
}


void GeneratorCore::Visit(const WhileStatement *whileStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	const Expression *condition = whileStatement->GetCondition();
	const TypeAndValue &conditionTav = condition->GetTypeAndValue();
	const bool isConstant = conditionTav.IsValueDefined();
	const bool isDoLoop = whileStatement->IsDoLoop();

	// A while loop whose condition is constant false is never entered.
	if (isConstant && !conditionTav.GetBoolValue() && !isDoLoop)
	{
		return;
	}

	const size_t loopStartLabel = CreateLabel();
	const size_t conditionLabel = CreateLabel();
	const size_t loopEndLabel = CreateLabel();

	// A constant true loop whose body ends in 'if (c) break;' uses that test as its back-edge.
	const bool isConstantTrue = isConstant && conditionTav.GetBoolValue();
	const IfStatement *tailBreak = isConstantTrue ? GetTailBreak(whileStatement->GetBody()) : nullptr;

	// Continue jumps to the condition, which follows the body. With a tail break, the condition is
	// constant true and doesn't follow the body, so continue jumps to the start.
	auto continueElement = mContinueLabel.Push((tailBreak != nullptr) ? loopStartLabel : conditionLabel);
	auto breakElement = mBreakLabel.Push(loopEndLabel);

	if (isConstant)
	{
		// The condition is not tested. A constant false do loop runs its body once.
		SetLabelValue(loopStartLabel, GetByteCode().size());
		TraverseLoopBody(whileStatement->GetBody(), tailBreak, loopStartLabel);
		SetLabelValue(conditionLabel, GetByteCode().size());
		if (isConstantTrue && (tailBreak == nullptr))
		{
			EmitJump(OPCODE_GOTO, loopStartLabel);
		}
	}
	else
	{
		// A while loop is entered through its condition, so that only one branch executes per
		// iteration.
		if (!isDoLoop)
		{
			EmitJump(OPCODE_GOTO, conditionLabel);
		}

		SetLabelValue(loopStartLabel, GetByteCode().size());
		TraverseLoopBody(whileStatement->GetBody(), nullptr, loopStartLabel);
		SetLabelValue(conditionLabel, GetByteCode().size());
		EmitConditionalJump(condition, true, loopStartLabel);
	}

	SetLabelValue(loopEndLabel, GetByteCode().size());
	AssertStackEmpty();
}


void GeneratorCore::Visit(const ForStatement *forStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	Traverse(forStatement->GetInitializer());

	// A missing condition is the same as a constant true one.
	const Expression *condition = forStatement->GetCondition();
	const bool isConstant = (condition == nullptr) || condition->GetTypeAndValue().IsValueDefined();
	const bool isConstantTrue = isConstant && ((condition == nullptr) || condition->GetTypeAndValue().GetBoolValue());

	// A loop whose condition is constant false is never entered.
	if (isConstant && !isConstantTrue)
	{
		AssertStackEmpty();
		return;
	}

	const size_t loopStartLabel = CreateLabel();
	const size_t countingLabel = CreateLabel();
	const size_t conditionLabel = CreateLabel();
	const size_t loopEndLabel = CreateLabel();

	// A constant true loop with no iteration expression whose body ends in 'if (c) break;' uses that
	// test as its back-edge. Continue then jumps to the start, since nothing follows the body.
	const IfStatement *tailBreak =
		(isConstant && (forStatement->GetIterationExpression() == nullptr)) ?
		GetTailBreak(forStatement->GetBody()) : nullptr;

	auto continueElement = mContinueLabel.Push((tailBreak != nullptr) ? loopStartLabel : countingLabel);
	auto breakElement = mBreakLabel.Push(loopEndLabel);

	// A loop with a condition is entered through it, so that only one branch executes per iteration.
	if (!isConstant)
	{
		EmitJump(OPCODE_GOTO, conditionLabel);
	}

	SetLabelValue(loopStartLabel, GetByteCode().size());
	TraverseLoopBody(forStatement->GetBody(), tailBreak, loopStartLabel);
	SetLabelValue(countingLabel, GetByteCode().size());

	{
		auto countingRef = mValueRef.Push();
		TraverseOmitOptionalTemporaries(forStatement->GetIterationExpression());
	}

	SetLabelValue(conditionLabel, GetByteCode().size());
	if (isConstant)
	{
		if (tailBreak == nullptr)
		{
			EmitJump(OPCODE_GOTO, loopStartLabel);
		}
	}
	else
	{
		EmitConditionalJump(condition, true, loopStartLabel);
	}

	SetLabelValue(loopEndLabel, GetByteCode().size());
	AssertStackEmpty();
}


void GeneratorCore::Visit(const JumpStatement *jumpStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());

	if (jumpStatement->IsBreak())
	{
		EmitJump(OPCODE_GOTO, mBreakLabel.GetTop());
	}
	else if (jumpStatement->IsContinue())
	{
		EmitJump(OPCODE_GOTO, mContinueLabel.GetTop());
	}
	else if (jumpStatement->IsReturn())
	{
		const TypeDescriptor *returnDescriptor = GetFunction().mDefinition->GetPrototype()->GetReturnType();
		if (!returnDescriptor->IsVoidType())
		{
			const Expression *rhs = jumpStatement->GetRhs();
			const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
			auto rhRef = mValueRef.Push();
			Traverse(rhs);

			if (returnDescriptor->IsPointerLikeType())
			{
				EmitPushValueRefAs(rhRef, rhDescriptor, *returnDescriptor);
				EmitOpCode(RETURN_OPCODES.GetPointerOpCode(mPointerSize));
			}
			else
			{
				switch (returnDescriptor->GetPrimitiveType())
				{
					case Token::KEY_BOOL:
					case Token::KEY_CHAR:
					case Token::KEY_UCHAR:
					case Token::KEY_SHORT:
					case Token::KEY_USHORT:
					case Token::KEY_INT:
					case Token::KEY_UINT:
					case Token::KEY_FLOAT:
						EmitPushValueRefAs(rhRef, rhDescriptor, *returnDescriptor);
						EmitOpCode(OPCODE_RETURN32);
						break;

					case Token::KEY_LONG:
					case Token::KEY_ULONG:
					case Token::KEY_DOUBLE:
						EmitPushValueRefAs(rhRef, rhDescriptor, *returnDescriptor);
						EmitOpCode(OPCODE_RETURN64);
						break;

					default:
						EmitPushAddressOfValueRef(rhRef);
						EmitOpCodeWithSize(OPCODE_RETURNMEM, returnDescriptor->GetSize(mPointerSize));
						break;
				}
			}
		}
		else
		{
			EmitOpCode(OPCODE_RETURN);
		}
	}
	AssertStackEmpty();
}


void GeneratorCore::Visit(const ExpressionStatement *expressionStatement)
{
	auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());
	auto expressionRef = mValueRef.Push();
	TraverseOmitOptionalTemporaries(expressionStatement->GetExpression());
	AssertStackEmpty();
}


void GeneratorCore::Visit(const ConditionalExpression *conditionalExpression)
{
	const Expression *condition = conditionalExpression->GetCondition();
	const Expression *trueExpression = conditionalExpression->GetTrueExpression();
	const Expression *falseExpression = conditionalExpression->GetFalseExpression();
	const TypeDescriptor &trueDescriptor = trueExpression->GetTypeDescriptor();
	const TypeDescriptor &falseDescriptor = falseExpression->GetTypeDescriptor();
	const TypeDescriptor &resultDescriptor = conditionalExpression->GetTypeDescriptor();
	const bool isStruct = resultDescriptor.IsStructType();

	{
		const size_t trueEndLabel = CreateLabel();
		EmitConditionalJump(condition, false, trueEndLabel);

		{
			auto stackTopElement = mStackTop.Push(mStackTop.GetTop());
			auto trueRef = mValueRef.Push();
			Traverse(trueExpression);
			if (isStruct)
			{
				EmitPushAddressOfValueRef(trueRef);
			}
			else
			{
				EmitPushValueRefAs(trueRef, trueDescriptor, resultDescriptor);
			}
		}

		const size_t falseEndLabel = CreateLabel();
		EmitJump(OPCODE_GOTO, falseEndLabel);
		SetLabelValue(trueEndLabel, GetByteCode().size());

		auto falseRef = mValueRef.Push();
		Traverse(falseExpression);
		if (isStruct)
		{
			EmitPushAddressOfValueRef(falseRef);
		}
		else
		{
			EmitPushValueRefAs(falseRef, falseDescriptor, resultDescriptor);
		}

		SetLabelValue(falseEndLabel, GetByteCode().size());
	}

	mValueRef.SetTop(ValueRef(isStruct ?
		ValueRef::CONTEXT_ADDRESS_INDIRECT :
		ValueRef::CONTEXT_STACK_VALUE));
}


void GeneratorCore::Visit(const BinaryExpression *binaryExpression)
{
	if (!ProcessConstantExpression(binaryExpression) && !TryEmitTruthTest(binaryExpression))
	{
		const Expression *lhs = binaryExpression->GetLhs();
		const Expression *rhs = binaryExpression->GetRhs();
		const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
		const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
		const Token *op = binaryExpression->GetOperator();

		ValueRef valueRef = ValueRef(ValueRef::CONTEXT_STACK_VALUE);

		switch (op->GetTokenType())
		{
			case Token::COMMA:
				valueRef = EmitCommaOperator(binaryExpression);
				break;
			case Token::ASSIGN:
				valueRef = EmitAssignmentOperator(binaryExpression);
				break;
			case Token::ASSIGN_SHIFT_LEFT:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, LSH_OPCODES);
				break;
			case Token::ASSIGN_SHIFT_RIGHT:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, RSH_OPCODES);
				break;
			case Token::ASSIGN_MOD:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, REM_OPCODES);
				break;
			case Token::ASSIGN_BIT_AND:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, AND_OPCODES);
				break;
			case Token::ASSIGN_BIT_OR:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, OR_OPCODES);
				break;
			case Token::ASSIGN_BIT_XOR:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, XOR_OPCODES);
				break;

			case Token::ASSIGN_PLUS:
				if (lhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerCompoundAssignmentOperator(lhs, rhs, 1);
				}
				else
				{
					valueRef = EmitCompoundAssignmentOperator(binaryExpression, ADD_OPCODES);
				}
				break;

			case Token::ASSIGN_MINUS:
				if (lhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerCompoundAssignmentOperator(lhs, rhs, -1);
				}
				else
				{
					valueRef = EmitCompoundAssignmentOperator(binaryExpression, SUB_OPCODES);
				}
				break;

			case Token::ASSIGN_MULT:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, MUL_OPCODES);
				break;
			case Token::ASSIGN_DIV:
				valueRef = EmitCompoundAssignmentOperator(binaryExpression, DIV_OPCODES);
				break;
			case Token::OP_LOGICAL_AND:
				EmitLogicalOperator(binaryExpression, OPCODE_BRZ, OPCODE_NBRZ, OPCODE_BRNZ, OPCODE_NBRNZ);
				break;
			case Token::OP_LOGICAL_OR:
				EmitLogicalOperator(binaryExpression, OPCODE_BRNZ, OPCODE_NBRNZ, OPCODE_BRZ, OPCODE_NBRZ);
				break;
			case Token::OP_AMP:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, AND_OPCODES);
				break;
			case Token::OP_BIT_OR:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, OR_OPCODES);
				break;
			case Token::OP_BIT_XOR:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, XOR_OPCODES);
				break;
			case Token::OP_MOD:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, REM_OPCODES);
				break;
			case Token::OP_SHIFT_LEFT:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, LSH_OPCODES);
				break;
			case Token::OP_SHIFT_RIGHT:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, RSH_OPCODES);
				break;
			case Token::OP_LT:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPLT_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPLT_OPCODES);
				}
				break;
			case Token::OP_LTE:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPLE_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPLE_OPCODES);
				}
				break;
			case Token::OP_GT:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPGT_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPGT_OPCODES);
				}
				break;
			case Token::OP_GTE:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPGE_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPGE_OPCODES);
				}
				break;
			case Token::OP_EQUAL:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPEQ_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPEQ_OPCODES);
				}
				break;
			case Token::OP_NOT_EQUAL:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerComparison(binaryExpression,CMPNE_OPCODES);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, CMPNE_OPCODES);
				}
				break;

			case Token::OP_PLUS:
			{
				if (lhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerArithmetic(lhs, rhs, 1, false);
				}
				else if (rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerArithmetic(rhs, lhs, 1, false);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, ADD_OPCODES);
				}
			}
			break;

			case Token::OP_MINUS:
				if (lhDescriptor.IsPointerLikeType() && rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerDifference(lhs, rhs);
				}
				else if (lhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerArithmetic(lhs, rhs, -1, false);
				}
				else if (rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerArithmetic(rhs, lhs, -1, false);
				}
				else
				{
					valueRef = EmitSimpleBinaryOperator(binaryExpression, SUB_OPCODES);
				}
				break;

			case Token::OP_STAR:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, MUL_OPCODES);
				break;
			case Token::OP_DIV:
				valueRef = EmitSimpleBinaryOperator(binaryExpression, DIV_OPCODES);
				break;

			default:
				break;
		}

		mValueRef.SetTop(valueRef);
	}
}


void GeneratorCore::Visit(const UnaryExpression *unaryExpression)
{
	if (!ProcessConstantExpression(unaryExpression))
	{
		const Expression *rhs = unaryExpression->GetRhs();
		const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
		const Token *op = unaryExpression->GetOperator();
		ValueRef valueRef;

		switch (op->GetTokenType())
		{
			case Token::OP_PLUS:
			case Token::OP_MINUS:
				valueRef = EmitSignOperator(unaryExpression);
				break;

			case Token::OP_INC:
				if (rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerIncrementOperator(unaryExpression, unaryExpression->GetRhs(), PREFIX, 1);
				}
				else
				{
					valueRef = EmitIncrementOperator(unaryExpression, unaryExpression->GetRhs(), PREFIX, 1);
				}
				break;

			case Token::OP_DEC:
				if (rhDescriptor.IsPointerLikeType())
				{
					valueRef = EmitPointerIncrementOperator(unaryExpression, unaryExpression->GetRhs(), PREFIX, -1);
				}
				else
				{
					valueRef = EmitIncrementOperator(unaryExpression, unaryExpression->GetRhs(), PREFIX, -1);
				}
				break;

			case Token::OP_LOGICAL_NOT:
				valueRef = EmitNotOperator(unaryExpression);
				break;

			case Token::OP_AMP:
				valueRef = EmitAddressOfOperator(unaryExpression);
				break;

			case Token::OP_BIT_NOT:
				valueRef = EmitBitwiseNotOperator(unaryExpression);
				break;

			case Token::OP_STAR:
				valueRef = EmitDereferenceOperator(unaryExpression);
				break;

			default:
				break;
		}

		mValueRef.SetTop(valueRef);
	}
}


void GeneratorCore::Visit(const PostfixExpression *postfixExpression)
{
	const Expression *lhs = postfixExpression->GetLhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const Token *op = postfixExpression->GetOperator();
	ValueRef valueRef;

	switch (op->GetTokenType())
	{
		case Token::OP_INC:
			if (lhDescriptor.IsPointerLikeType())
			{
				valueRef = EmitPointerIncrementOperator(postfixExpression, postfixExpression->GetLhs(), POSTFIX, 1);
			}
			else
			{
				valueRef = EmitIncrementOperator(postfixExpression, postfixExpression->GetLhs(), POSTFIX, 1);
			}
			break;

		case Token::OP_DEC:
			if (lhDescriptor.IsPointerLikeType())
			{
				valueRef = EmitPointerIncrementOperator(postfixExpression, postfixExpression->GetLhs(), POSTFIX, -1);
			}
			else
			{
				valueRef = EmitIncrementOperator(postfixExpression, postfixExpression->GetLhs(), POSTFIX, -1);
			}
			break;

		default:
			break;
	}
	mValueRef.SetTop(valueRef);
}


void GeneratorCore::Visit(const MemberExpression *memberExpression)
{
	ValueRef valueRef;
	{
		const Expression *lhs = memberExpression->GetLhs();
		const Token *op = memberExpression->GetOperator();
		auto lhRef = mValueRef.Push();
		Traverse(lhs);
		valueRef = lhRef;

		const Symbol *member = memberExpression->GetDefinition();
		const NamedInitializer *namedInitializer = nullptr;
		if ((namedInitializer = CastNode<NamedInitializer>(member)) != nullptr)
		{
			if (namedInitializer->IsNativeStructMember())
			{
				if (op->GetTokenType() == Token::PERIOD)
				{
					valueRef = EmitAddressOfValueRef(lhRef);
				}
				valueRef = ValueRef(ValueRef::CONTEXT_NATIVE_MEMBER, valueRef, namedInitializer);
			}
			else
			{
				const TypeDescriptor &typeDescriptor = namedInitializer->GetTypeAndValue()->GetTypeDescriptor();
				if (op->GetTokenType() == Token::OP_ARROW)
				{
					valueRef = EmitDereferenceValueRef(lhRef, &lhs->GetTypeDescriptor());
				}

				valueRef.mContext = TransformContext(valueRef.mContext, typeDescriptor);
				valueRef.mOffset += namedInitializer->GetOffset();
			}
		}
		else if (CastNode<FunctionDefinition>(member) != nullptr)
		{
			if (op->GetTokenType() == Token::PERIOD)
			{
				valueRef = EmitAddressOfValueRef(lhRef);
			}
			valueRef = ValueRef(ValueRef::CONTEXT_MEMBER_FUNCTION, valueRef);
		}
	}

	mValueRef.SetTop(valueRef);
}


void GeneratorCore::Visit(const ArraySubscriptExpression *arraySubscriptExpression)
{
	if (!ProcessConstantExpression(arraySubscriptExpression))
	{
		const Expression *lhs = arraySubscriptExpression->GetLhs();
		const Expression *index = arraySubscriptExpression->GetIndex();
		ValueRef valueRef = EmitPointerArithmetic(lhs, index, 1, true);
		if (!arraySubscriptExpression->GetTypeDescriptor().IsArrayType())
		{
			valueRef = EmitDereferenceValueRef(valueRef, &lhs->GetTypeDescriptor());
		}
		mValueRef.SetTop(valueRef);
	}
}


void GeneratorCore::Visit(const FunctionCallExpression *functionCallExpression)
{
	mValueRef.SetTop(EmitFunctionCall(functionCallExpression, false, 0));
}


GeneratorCore::ValueRef GeneratorCore::EmitFunctionCall(
	const FunctionCallExpression *functionCallExpression,
	bool hasReturnOffset,
	int32_t returnOffset)
{
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(functionCallExpression));
	const Expression *lhs = functionCallExpression->GetLhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const TypeSpecifier *lhSpecifier = lhDescriptor.GetTypeSpecifier();
	const FunctionDefinition *function = CastNode<FunctionDefinition>(lhSpecifier->GetDefinition());
	const FunctionPrototype *prototype = function->GetPrototype();
	const TypeDescriptor *returnDescriptor = prototype->GetReturnType();
	const SignatureType returnType = returnDescriptor->GetSignatureType();

	// An aggregate is returned into a temporary, unless the caller provides its destination.
	if ((returnType == SIG_AGGREGATE) && !hasReturnOffset)
	{
		returnOffset = AllocateLocal(*returnDescriptor);
	}

	const Parameter *paramList = prototype->GetParameterList();
	const Expression *argList = functionCallExpression->GetArgumentList();

	{
		auto stackTopElement = mStackTop.Push(mStackTop.GetTop());
		EmitArgumentList(argList, paramList);

		auto lhRef = mValueRef.Push();
		Traverse(lhs);

		// Push the 'this' pointer, if needed.
		if (lhRef.GetValue().mContext == ValueRef::CONTEXT_MEMBER_FUNCTION)
		{
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(lhRef.GetValue().GetThisPointerValueRef(), voidStar);
		}

		if (returnType == SIG_AGGREGATE)
		{
			EmitOpCodeWithOffset(OPCODE_LEA_FP, returnOffset);
		}

		EmitOpCode(OPCODE_INVOKE);
		EmitQualifiedName(function);
	}

	if (returnType == SIG_AGGREGATE)
	{
		return ValueRef(ValueRef::CONTEXT_FP_INDIRECT, returnOffset);
	}
	if (returnType == SIG_VOID)
	{
		return ValueRef(ValueRef::CONTEXT_NONE);
	}

	ApplyStackDelta(BOND_SLOT_SIZE);
	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


void GeneratorCore::Visit(const CastExpression *castExpression)
{
	if (!ProcessConstantExpression(castExpression))
	{
		{
			const Expression *rhs = castExpression->GetRhs();
			const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
			const TypeDescriptor &resultDescriptor = castExpression->GetTypeDescriptor();
			auto rhRef = mValueRef.Push();
			Traverse(rhs);
			EmitPushValueRefAs(rhRef, rhDescriptor, resultDescriptor);
		}
		mValueRef.SetTop(ValueRef(ValueRef::CONTEXT_STACK_VALUE));
	}
}


void GeneratorCore::Visit(const PropertyofExpression *propertyofExpression)
{
	ProcessConstantExpression(propertyofExpression);
}


void GeneratorCore::Visit(const ConstantLiteralExpression *constantExpression)
{
	ProcessConstantExpression(constantExpression);
}


void GeneratorCore::Visit(const IdentifierExpression *identifierExpression)
{
	if (!ProcessConstantExpression(identifierExpression))
	{
		const Symbol *symbol = identifierExpression->GetDefinition();
		const NamedInitializer *namedInitializer = nullptr;
		const Parameter *parameter = nullptr;
		const FunctionDefinition *functionDefinition = nullptr;
		if ((namedInitializer = CastNode<NamedInitializer>(symbol)) != nullptr)
		{
			const TypeDescriptor &typeDescriptor = namedInitializer->GetTypeAndValue()->GetTypeDescriptor();
			ValueRef::Context context = ValueRef::CONTEXT_NONE;
			int32_t offset = namedInitializer->GetOffset();

			switch (namedInitializer->GetScope())
			{
				case SCOPE_GLOBAL:
				{
					EmitOpCode(OPCODE_LEA_G);
					EmitQualifiedName(namedInitializer);
					context = ValueRef::CONTEXT_ADDRESS_INDIRECT;
					offset = 0;
				}
				break;
				case SCOPE_LOCAL:
				{
					context = ValueRef::CONTEXT_FP_INDIRECT;
				}
				break;
				case SCOPE_STRUCT_MEMBER:
				{
					// Push the this pointer and add the offset.
					EmitPushFramePointerIndirectPointer(-BOND_SLOT_SIZE);
					context = ValueRef::CONTEXT_ADDRESS_INDIRECT;
				}
				break;
			}

			context = TransformContext(context, typeDescriptor);
			mValueRef.SetTop(ValueRef(context, offset));
		}
		else if ((parameter = CastNode<Parameter>(symbol)) != nullptr)
		{
			mValueRef.SetTop(ValueRef(ValueRef::CONTEXT_FP_INDIRECT, parameter->GetOffset()));
		}
		else if (((functionDefinition = CastNode<FunctionDefinition>(symbol)) != nullptr) &&
		         (functionDefinition->GetScope() == SCOPE_STRUCT_MEMBER))
		{
			ValueRef thisPointerRef(ValueRef::CONTEXT_FP_INDIRECT, -BOND_SLOT_SIZE);
			mValueRef.SetTop(ValueRef(ValueRef::CONTEXT_MEMBER_FUNCTION, thisPointerRef));
		}
	}
}


void GeneratorCore::Visit(const ThisExpression *thisExpression)
{
	mValueRef.SetTop(ValueRef(ValueRef::CONTEXT_FP_INDIRECT, -BOND_SLOT_SIZE));
}


bool GeneratorCore::ProcessConstantExpression(const Expression *expression)
{
	const TypeAndValue &tav = expression->GetTypeAndValue();
	if (tav.IsValueDefined() && !GetOmitConstantFolding())
	{
		mValueRef.SetTop(ValueRef(&tav));
		return true;
	}
	return false;
}


void GeneratorCore::EmitInitializer(const Initializer *initializer, InitializerIndex &index, int32_t offset, bool isLast)
{
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(initializer));
	const TypeDescriptor &typeDescriptor = initializer->GetTypeDescriptor();
	const Expression *expression = initializer->GetExpression();
	const Initializer *initializerList = initializer->GetInitializerList();

	if (typeDescriptor.IsArrayType())
	{
		uint32_t numElements = typeDescriptor.GetLengthExpressionList()->GetTypeAndValue().GetUIntValue();
		const TypeDescriptor elementDescriptor = typeDescriptor.GetDereferencedType();
		const uint32_t elementSize = elementDescriptor.GetSize(mPointerSize);

		if (initializerList != nullptr)
		{
			while ((numElements > 0) && (initializerList != nullptr))
			{
				--numElements;
				EmitInitializer(initializerList, index, offset, isLast && (numElements == 0));
				offset += elementSize;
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

			if (isStringInitializer)
			{
				// memcopy takes the destination on top of the source. A non-local destination is the
				// running address already on the stack, so it is swapped above the source.
				numElements = 0;
				if (!index.mIsLocal && !isLast)
				{
					EmitOpCode(OPCODE_DUP);
				}
				EmitPushConstant(constantExpression->GetTypeAndValue());
				if (index.mIsLocal)
				{
					EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
				}
				else
				{
					EmitOpCode(OPCODE_SWAP);
				}
				const uint32_t stringLength = uint32_t(constantExpression->GetValueToken()->GetStringLength() + 1);
				EmitOpCodeWithSize(OPCODE_MEMCOPY, stringLength);
			}
		}

		if (numElements > 0)
		{
			EmitZero(index, offset, numElements * elementSize);
		}
	}
	else if (expression != nullptr)
	{
		FlushZero(index, false);
		AdvancePointer(index, offset);
		auto localOffsetElement = mLocalOffset.Push(mLocalOffset.GetTop());

		if (!index.mIsLocal && !isLast)
		{
			EmitOpCode(OPCODE_DUP);
		}

		const FunctionCallExpression *functionCall = CastNode<FunctionCallExpression>(expression);
		if (typeDescriptor.IsStructType() &&
		    index.mIsLocal &&
		    (functionCall != nullptr) &&
		    (expression->GetTypeDescriptor().GetSignatureType() == SIG_AGGREGATE) &&
		    (expression->GetTypeDescriptor().GetSize(mPointerSize) == typeDescriptor.GetSize(mPointerSize)))
		{
			// A local struct initialized by a call is returned into directly, without a temporary or
			// a copy. The local is not in scope in its own initializer, so no argument can refer to
			// it, and nothing reads it until the call returns.
			EmitFunctionCall(functionCall, true, offset);
		}
		else if (typeDescriptor.IsStructType())
		{
			// memcopy and the stores take their destination on top of the value. A non-local
			// destination is the running address already on the stack, so it is swapped above the
			// value. That costs a swap per element, but only in a global's initializer, which runs
			// once.
			auto rhRef = mValueRef.Push();
			Traverse(initializer);
			EmitPushAddressOfValueRef(rhRef);
			if (index.mIsLocal)
			{
				EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
			}
			else
			{
				EmitOpCode(OPCODE_SWAP);
			}
			EmitOpCodeWithSize(OPCODE_MEMCOPY, typeDescriptor.GetSize(mPointerSize));
		}
		else
		{
			const TypeDescriptor &rhDescriptor = initializer->GetExpression()->GetTypeDescriptor();
			const ValueRef lhRef = index.mIsLocal ?
				ValueRef(ValueRef::CONTEXT_FP_INDIRECT, offset) :
				ValueRef(ValueRef::CONTEXT_ADDRESS_INDIRECT, 0);
			auto rhRef = mValueRef.Push();
			Traverse(initializer);
			EmitPushValueRef(rhRef, rhDescriptor);
			EmitCastWithoutNarrowing32(rhDescriptor, typeDescriptor);
			if (!index.mIsLocal)
			{
				EmitOpCode(OPCODE_SWAP);
			}
			EmitPopValueRef(lhRef, typeDescriptor);
		}
	}
	else if (typeDescriptor.IsStructType())
	{
		const TypeSpecifier *structSpecifier = typeDescriptor.GetTypeSpecifier();
		const StructDeclaration *structDeclaration = CastNode<StructDeclaration>(structSpecifier->GetDefinition());
		const DeclarativeStatement *memberDeclarationList = structDeclaration->GetMemberVariableList();

		if (!structDeclaration->IsNative())
		{
			while (memberDeclarationList != nullptr)
			{
				const DeclarativeStatement *nextMemberDeclaration = NextNode(memberDeclarationList);
				const TypeDescriptor *memberDescriptor = memberDeclarationList->GetTypeDescriptor();
				const NamedInitializer *nameList = memberDeclarationList->GetNamedInitializerList();
				const uint32_t memberSize = memberDescriptor->GetSize(mPointerSize);
				while (nameList != nullptr)
				{
					const NamedInitializer *nextName = NextNode(nameList);
					const uint32_t memberOffset = offset + uint32_t(nameList->GetOffset());

					if (initializerList != nullptr)
					{
						EmitInitializer(initializerList, index, memberOffset, isLast && (nextMemberDeclaration == nullptr) && (nextName == nullptr));
						initializerList = NextNode(initializerList);
					}
					else
					{
						EmitZero(index, memberOffset, memberSize);
					}
					nameList = nextName;
				}
				memberDeclarationList = nextMemberDeclaration;
			}
		}
		else
		{
			// A native struct can only be initialized with empty braces, which zero-initialize it.
			EmitZero(index, offset, typeDescriptor.GetSize(mPointerSize));
		}
	}
	else
	{
		PushError(CompilerError::INTERNAL_ERROR);
	}
}


void GeneratorCore::EmitZero(InitializerIndex &index, int32_t offset, uint32_t size)
{
	// Merge the requested run of zeros with an existing one.
	if (index.mZeroSize > 0)
	{
		index.mZeroSize = (offset + size) - index.mCurrentOffset;
	}
	// Otherwise start a new run.
	else
	{
		AdvancePointer(index, offset);
		index.mZeroSize = size;
	}
}


void GeneratorCore::FlushZero(InitializerIndex &index, bool isLast)
{
	if (index.mZeroSize > 0)
	{
		if (index.mIsLocal)
		{
			EmitOpCodeWithOffset(OPCODE_LEA_FP, index.mCurrentOffset);
		}
		else if (!isLast)
		{
			EmitOpCode(OPCODE_DUP);
		}
		EmitOpCodeWithSize(OPCODE_MEMZERO, uint32_t(index.mZeroSize));
		index.mZeroSize = 0;
	}
}


void GeneratorCore::AdvancePointer(InitializerIndex &index, int32_t offset)
{
	if (index.mCurrentOffset < offset)
	{
		if (!index.mIsLocal)
		{
			EmitAccumulateAddressOffset(offset - index.mCurrentOffset);
		}
		index.mCurrentOffset = offset;
	}
}


GeneratorCore::ValueRef GeneratorCore::EmitCallNativeGetter(const ValueRef &thisPointerRef, const NamedInitializer *member)
{
	const TypeDescriptor &returnDescriptor = member->GetTypeAndValue()->GetTypeDescriptor();
	const SignatureType returnType = returnDescriptor.GetSignatureType();
	const int32_t returnOffset = (returnType == SIG_AGGREGATE) ? AllocateLocal(returnDescriptor) : 0;

	{
		const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
		EmitPushValueRef(thisPointerRef, voidStar);
	}

	if (returnType == SIG_AGGREGATE)
	{
		EmitOpCodeWithOffset(OPCODE_LEA_FP, returnOffset);
	}

	EmitOpCode(OPCODE_INVOKE);
	EmitQualifiedName(member, BOND_NATIVE_GETTER_SUFFIX);

	int32_t stackDelta = -BOND_SLOT_SIZE;
	ValueRef valueRef;
	if (returnType == SIG_AGGREGATE)
	{
		valueRef = ValueRef(ValueRef::CONTEXT_FP_INDIRECT, returnOffset);
	}
	else
	{
		stackDelta += BOND_SLOT_SIZE;
		valueRef = ValueRef(ValueRef::CONTEXT_STACK_VALUE);
	}
	ApplyStackDelta(stackDelta);

	return valueRef;
}


void GeneratorCore::EmitPushValueRefAs(const ValueRef &valueRef, const TypeDescriptor &sourceType, const TypeDescriptor &destType)
{
	switch (valueRef.mContext)
	{
		case ValueRef::CONTEXT_FP_INDIRECT:
			EmitPushFramePointerIndirectValue(sourceType, valueRef.mOffset);
			EmitCast(sourceType, destType);
			break;

		case ValueRef::CONTEXT_FP_OFFSET:
			EmitOpCodeWithOffset(OPCODE_LEA_FP, valueRef.mOffset);
			EmitCast(sourceType, destType);
			break;

		case ValueRef::CONTEXT_ADDRESS_INDIRECT:
			EmitPushAddressIndirectValue(sourceType, valueRef.mOffset);
			EmitCast(sourceType, destType);
			break;

		case ValueRef::CONTEXT_FP_POINTER_INDIRECT:
			EmitLoadThroughFramePointer(GetWordAccessSize(sourceType), valueRef.mFrameOffset, valueRef.mOffset);
			EmitCast(sourceType, destType);
			break;

		case ValueRef::CONTEXT_CONSTANT_VALUE:
			EmitPushConstantAs(*valueRef.mConstantValue, destType);
			break;

		case ValueRef::CONTEXT_STACK_VALUE:
			EmitPushStackValue(sourceType, valueRef.mOffset);
			EmitCast(sourceType, destType);
			break;

		case ValueRef::CONTEXT_NATIVE_MEMBER:
		{
			const ValueRef memberRef = EmitCallNativeGetter(valueRef.GetThisPointerValueRef(), valueRef.mNativeMember);
			EmitPushValueRefAs(memberRef, sourceType, destType);
		}
		break;

		case ValueRef::CONTEXT_MEMBER_FUNCTION:
		case ValueRef::CONTEXT_NONE:
			PushError(CompilerError::INTERNAL_ERROR);
			break;
	}
}


void GeneratorCore::EmitPushValueRef(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor)
{
	switch (valueRef.mContext)
	{
		case ValueRef::CONTEXT_FP_INDIRECT:
			EmitPushFramePointerIndirectValue(typeDescriptor, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_FP_OFFSET:
			EmitOpCodeWithOffset(OPCODE_LEA_FP, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_ADDRESS_INDIRECT:
			EmitPushAddressIndirectValue(typeDescriptor, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_FP_POINTER_INDIRECT:
			EmitLoadThroughFramePointer(GetWordAccessSize(typeDescriptor), valueRef.mFrameOffset, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_CONSTANT_VALUE:
			EmitPushConstant(*valueRef.mConstantValue);
			break;

		case ValueRef::CONTEXT_STACK_VALUE:
			EmitPushStackValue(typeDescriptor, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_NATIVE_MEMBER:
		{
			const ValueRef memberRef = EmitCallNativeGetter(valueRef.GetThisPointerValueRef(), valueRef.mNativeMember);
			EmitPushValueRef(memberRef, typeDescriptor);
		}
		break;

		case ValueRef::CONTEXT_MEMBER_FUNCTION:
		case ValueRef::CONTEXT_NONE:
			PushError(CompilerError::INTERNAL_ERROR);
			break;
	}
}


void GeneratorCore::EmitPushFramePointerIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset)
{
	if (!IsExactlyRepresentable<int16_t>(offset))
	{
		// There are no push instructions with a wide frame offset. Load through the address instead.
		EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
		EmitPushAddressIndirectValue(typeDescriptor, 0);
	}
	else if (typeDescriptor.IsValueType())
	{
		switch (typeDescriptor.GetPrimitiveType())
		{
			case Token::KEY_BOOL:
			case Token::KEY_UCHAR:
				EmitOpCodeWithOffset(OPCODE_PUSHUC, offset);
				break;
			case Token::KEY_CHAR:
				EmitOpCodeWithOffset(OPCODE_PUSHC, offset);
				break;
			case Token::KEY_SHORT:
				EmitOpCodeWithOffset(OPCODE_PUSHS, offset);
				break;
			case Token::KEY_USHORT:
				EmitOpCodeWithOffset(OPCODE_PUSHUS, offset);
				break;
			case Token::KEY_INT:
			case Token::KEY_UINT:
			case Token::KEY_FLOAT:
				EmitPushFramePointerIndirectValue32(offset);
				break;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
			case Token::KEY_DOUBLE:
				EmitPushFramePointerIndirectValue64(offset);
				break;
			default:
				EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
				EmitLoadMem(typeDescriptor);
				break;
		}
	}
	else if (typeDescriptor.IsPointerLikeType())
	{
		EmitPushFramePointerIndirectPointer(offset);
	}
}


void GeneratorCore::EmitPushFramePointerIndirectPointer(int32_t offset)
{
	// Push the pointer at the given frame offset, whose range was already checked. A 32-bit or 64-bit
	// load through it that follows directly is fused with the push into load32_ind or load64_ind,
	// which also read the pointer at its native width.
	const size_t start = GetByteCode().size();
	if (Is64BitPointer())
	{
		EmitPushFramePointerIndirectValue64(offset);
	}
	else
	{
		EmitPushFramePointerIndirectValue32(offset);
	}
	RecordLoadFusionCandidate(mLastFramePointerPush, start, offset);
}


void GeneratorCore::EmitPushFramePointerIndirectValue32(int32_t offset)
{
	switch (offset)
	{
		case -4 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_P3);
			break;
		case -3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_P2);
			break;
		case -2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_P1);
			break;
		case -1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_P0);
			break;
		case 0 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_L0);
			break;
		case 1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_L1);
			break;
		case 2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_L2);
			break;
		case 3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH32_L3);
			break;
		default:
			if (IsExactlyRepresentable<int16_t>(offset))
			{
				EmitOpCodeWithOffset(OPCODE_PUSH32, offset);
			}
			else
			{
				EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
				EmitOpCode(OPCODE_LOAD32);
			}
			break;
	}
}


void GeneratorCore::EmitPushFramePointerIndirectValue64(int32_t offset)
{
	switch (offset)
	{
		case -4 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_P3);
			break;
		case -3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_P2);
			break;
		case -2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_P1);
			break;
		case -1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_P0);
			break;
		case 0 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_L0);
			break;
		case 1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_L1);
			break;
		case 2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_L2);
			break;
		case 3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_PUSH64_L3);
			break;
		default:
			if (IsExactlyRepresentable<int16_t>(offset))
			{
				EmitOpCodeWithOffset(OPCODE_PUSH64, offset);
			}
			else
			{
				EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
				EmitOpCode(OPCODE_LOAD64);
			}
			break;
	}
}


void GeneratorCore::EmitPushAddressIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset)
{
	// Add the accumulated offset to the address that is already on the stack. Then push the value
	// at the resulting address. A 32-bit or 64-bit value at a nonzero 16-bit offset is loaded with a
	// single load32_o or load64_o.
	//
	// When the address was just pushed from the frame, a 32-bit or 64-bit value at a 16-bit offset,
	// including 0, is loaded with load32_ind or load64_ind instead, which also reads the address.
	// When it was just computed by ptroffi from an index and a pointer pushed from the frame, a
	// 32-bit, 64-bit or char value at offset 0 is loaded with load32_indx, load64_indx or loadc_indx,
	// which also read the pointer and compute the address. When it was computed by ptroffi from
	// another address, a 32-bit, 64-bit or char value at offset 0 is loaded with load32_x, load64_x
	// or loadc_x, which also compute it. uchar and bool keep ptroffi and loaduc.
	const uint32_t wordSize = GetWordAccessSize(typeDescriptor);
	const bool isChar = typeDescriptor.IsValueType() && (typeDescriptor.GetPrimitiveType() == Token::KEY_CHAR);
	if ((wordSize != 0) && IsExactlyRepresentable<int16_t>(offset) && TakeLoadFusionCandidate(mLastFramePointerPush))
	{
		EmitLoadThroughFramePointer(wordSize, mLastFramePointerPush.mOperand, offset);
		return;
	}
	if (((wordSize != 0) || isChar) && (offset == 0) && TakeFramePointerIndex())
	{
		EmitOpCode((wordSize == 8) ? OPCODE_LOAD64_INDX : (wordSize == 4) ? OPCODE_LOAD32_INDX : OPCODE_LOADC_INDX);
		EmitValue16(Value16(int16_t(mLastFramePointerIndex.mOperand)));
		EmitValue16(Value16(int16_t(mLastFramePointerIndex.mElementSize)));
		return;
	}
	if (((wordSize != 0) || isChar) && (offset == 0) && TakePointerOffset())
	{
		EmitOpCode((wordSize == 8) ? OPCODE_LOAD64_X : (wordSize == 4) ? OPCODE_LOAD32_X : OPCODE_LOADC_X);
		EmitValue16(Value16(int16_t(mLastPointerOffset.mOperand)));
		return;
	}

	const OpCode offsetLoad = GetOffsetAccessOpCode(typeDescriptor, offset, false);
	if (offsetLoad != OPCODE_NOP)
	{
		EmitOpCode(offsetLoad);
		EmitValue16(Value16(int16_t(offset)));
		return;
	}

	EmitAccumulateAddressOffset(offset);

	if (typeDescriptor.IsValueType())
	{
		switch (typeDescriptor.GetPrimitiveType())
		{
			case Token::KEY_BOOL:
			case Token::KEY_UCHAR:
				EmitOpCode(OPCODE_LOADUC);
				break;
			case Token::KEY_CHAR:
				EmitOpCode(OPCODE_LOADC);
				break;
			case Token::KEY_SHORT:
				EmitOpCode(OPCODE_LOADS);
				break;
			case Token::KEY_USHORT:
				EmitOpCode(OPCODE_LOADUS);
				break;
			case Token::KEY_INT:
			case Token::KEY_UINT:
			case Token::KEY_FLOAT:
				EmitOpCode(OPCODE_LOAD32);
				break;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
			case Token::KEY_DOUBLE:
				EmitOpCode(OPCODE_LOAD64);
				break;
			default:
				EmitLoadMem(typeDescriptor);
			break;
		}
	}
	else if (typeDescriptor.IsPointerLikeType())
	{
		EmitOpCode(LOAD_OPCODES.GetPointerOpCode(mPointerSize));
	}
}


void GeneratorCore::EmitLoadThroughFramePointer(uint32_t wordSize, int32_t frameOffset, int32_t offset)
{
	// Push the 32-bit or 64-bit value at the given offset from the pointer at the given frame offset,
	// both of which fit in 16 bits.
	EmitOpCode((wordSize == 8) ? OPCODE_LOAD64_IND : OPCODE_LOAD32_IND);
	EmitValue16(Value16(int16_t(frameOffset)));
	EmitValue16(Value16(int16_t(offset)));
}


void GeneratorCore::EmitLoadMem(const TypeDescriptor &typeDescriptor)
{
	// loadmem replaces the address on top of the stack with the struct it points to, which occupies
	// as many slots as needed to hold it. Copy only the struct's own bytes, so that the VM never reads
	// past the end of the object.
	EmitOpCodeWithSize(OPCODE_LOADMEM, typeDescriptor.GetSize(mPointerSize));
	ApplyStackDelta(int32_t(typeDescriptor.GetStackSize(mPointerSize)) - BOND_SLOT_SIZE);
}


void GeneratorCore::EmitPushStackValue(const TypeDescriptor &typeDescriptor, int32_t offset)
{
	if (typeDescriptor.IsPointerLikeType())
	{
		EmitAccumulateAddressOffset(offset);
	}
}


void GeneratorCore::EmitPushConstantAs(const TypeAndValue &typeAndValue, const TypeDescriptor &destType)
{
	const TypeDescriptor &sourceType = typeAndValue.GetTypeDescriptor();
	if (sourceType.IsPrimitiveType())
	{
		const Value resultValue = CastValue(typeAndValue, destType);
		TypeDescriptor nonConstDestType = destType;
		const TypeAndValue resultTav(nonConstDestType, resultValue);
		EmitPushConstant(resultTav);
	}
	else
	{
		EmitPushConstant(typeAndValue);
		EmitCast(sourceType, destType);
	}
}


void GeneratorCore::EmitPushConstant(const TypeAndValue &typeAndValue)
{
	const TypeDescriptor &typeDescriptor = typeAndValue.GetTypeDescriptor();
	switch (typeDescriptor.GetPrimitiveType())
	{
		case Token::KEY_BOOL:
			EmitOpCode(typeAndValue.GetBoolValue() ? OPCODE_CONSTI_1 : OPCODE_CONSTI_0);
			break;
		case Token::KEY_CHAR:
		case Token::KEY_SHORT:
		case Token::KEY_INT:
			EmitPushConstantInt(typeAndValue.GetIntValue());
			break;
		case Token::KEY_UCHAR:
		case Token::KEY_USHORT:
		case Token::KEY_UINT:
			EmitPushConstantUInt(typeAndValue.GetUIntValue());
			break;
		case Token::KEY_LONG:
			EmitPushConstantLong(typeAndValue.GetLongValue());
			break;
		case Token::KEY_ULONG:
			EmitPushConstantULong(typeAndValue.GetULongValue());
			break;
		case Token::KEY_FLOAT:
			EmitPushConstantFloat(typeAndValue.GetFloatValue());
			break;
		case Token::KEY_DOUBLE:
			EmitPushConstantDouble(typeAndValue.GetDoubleValue());
			break;
		default:
			if (typeDescriptor.IsNullType())
			{
				EmitOpCode(Is64BitPointer() ? OPCODE_CONSTL_0 : OPCODE_CONSTI_0);
			}
			else if (typeDescriptor.IsStringType())
			{
				EmitOpCode(OPCODE_LEA_STR);
				const uint16_t stringIndex = MapString(typeAndValue.GetStringValue());
				EmitValue16(Value16(stringIndex));
			}
			break;
	}
}


void GeneratorCore::EmitPushConstantInt(int32_t value)
{
	switch (value)
	{
		case -1:
			EmitOpCode(OPCODE_CONSTI_N1);
			break;
		case 0:
			EmitOpCode(OPCODE_CONSTI_0);
			break;
		case 1:
			EmitOpCode(OPCODE_CONSTI_1);
			break;
		case 2:
			EmitOpCode(OPCODE_CONSTI_2);
			break;
		case 4:
			EmitOpCode(OPCODE_CONSTI_4);
			break;
		case 8:
			EmitOpCode(OPCODE_CONSTI_8);
			break;
		default:
			if (IsExactlyRepresentable<int8_t>(value))
			{
				EmitOpCode(OPCODE_CONSTC);
				GetByteCode().push_back(uint8_t(value));
			}
			else if (IsExactlyRepresentable<uint8_t>(value))
			{
				EmitOpCode(OPCODE_CONSTUC);
				GetByteCode().push_back(uint8_t(value));
			}
			else if (IsExactlyRepresentable<int16_t>(value))
			{
				EmitOpCode(OPCODE_CONSTS);
				EmitValue16(Value16(value));
			}
			else if (IsExactlyRepresentable<uint16_t>(value))
			{
				EmitOpCode(OPCODE_CONSTUS);
				EmitValue16(Value16(value));
			}
			else
			{
				EmitOpCode(OPCODE_CONST32);
				EmitIndexedValue32(Value32(value));
			}
			break;
	}
}


void GeneratorCore::EmitPushConstantUInt(uint32_t value)
{
	switch (value)
	{
		case 0:
			EmitOpCode(OPCODE_CONSTI_0);
			break;
		case 1:
			EmitOpCode(OPCODE_CONSTI_1);
			break;
		case 2:
			EmitOpCode(OPCODE_CONSTI_2);
			break;
		case 4:
			EmitOpCode(OPCODE_CONSTI_4);
			break;
		case 8:
			EmitOpCode(OPCODE_CONSTI_8);
			break;
		default:
			if (IsExactlyRepresentable<uint8_t>(value))
			{
				EmitOpCode(OPCODE_CONSTUC);
				GetByteCode().push_back(uint8_t(value));
			}
			else if (IsExactlyRepresentable<uint16_t>(value))
			{
				EmitOpCode(OPCODE_CONSTUS);
				EmitValue16(Value16(value));
			}
			else
			{
				EmitOpCode(OPCODE_CONST32);
				EmitIndexedValue32(Value32(value));
			}
			break;
	}
}


void GeneratorCore::EmitPushConstantLong(int64_t value)
{
	switch (value)
	{
		case -1:
			EmitOpCode(OPCODE_CONSTL_N1);
			break;
		case 0:
			EmitOpCode(OPCODE_CONSTL_0);
			break;
		case 1:
			EmitOpCode(OPCODE_CONSTL_1);
			break;
		case 2:
			EmitOpCode(OPCODE_CONSTL_2);
			break;
		case 4:
			EmitOpCode(OPCODE_CONSTL_4);
			break;
		case 8:
			EmitOpCode(OPCODE_CONSTL_8);
			break;
		default:
		{
			EmitOpCode(OPCODE_CONST64);
			EmitIndexedValue64(Value64(value));
		}
		break;
	}
}


void GeneratorCore::EmitPushConstantULong(uint64_t value)
{
	switch (value)
	{
		case 0:
			EmitOpCode(OPCODE_CONSTL_0);
			break;
		case 1:
			EmitOpCode(OPCODE_CONSTL_1);
			break;
		case 2:
			EmitOpCode(OPCODE_CONSTL_2);
			break;
		case 4:
			EmitOpCode(OPCODE_CONSTL_4);
			break;
		case 8:
			EmitOpCode(OPCODE_CONSTL_8);
			break;
		default:
		{
			EmitOpCode(OPCODE_CONST64);
			EmitIndexedValue64(Value64(value));
		}
		break;
	}
}


void GeneratorCore::EmitPushConstantFloat(float value)
{
	if ((value == 0.0f) && !Bond::signbit(value))
	{
		EmitOpCode(OPCODE_CONSTF_0);
	}
	else if (value == 1.0f)
	{
		EmitOpCode(OPCODE_CONSTF_1);
	}
	else if (value == 2.0f)
	{
		EmitOpCode(OPCODE_CONSTF_2);
	}
	else
	{
		EmitOpCode(OPCODE_CONST32);
		EmitIndexedValue32(Value32(value));
	}
}


void GeneratorCore::EmitPushConstantDouble(double value)
{
	if ((value == 0.0) && !Bond::signbit(value))
	{
		EmitOpCode(OPCODE_CONSTD_0);
	}
	else if (value == 1.0)
	{
		EmitOpCode(OPCODE_CONSTD_1);
	}
	else if (value == 2.0)
	{
		EmitOpCode(OPCODE_CONSTD_2);
	}
	else
	{
		EmitOpCode(OPCODE_CONST64);
		EmitIndexedValue64(Value64(value));
	}
}


void GeneratorCore::EmitPushConstantUnit(int sign, const TypeDescriptor &typeDescriptor)
{
	// Pushes +1 or -1 of the given promoted type, for ++, -- and ~.
	switch (typeDescriptor.GetPrimitiveType())
	{
		case Token::KEY_LONG:
		case Token::KEY_ULONG:
			EmitPushConstantLong(int64_t(sign));
			break;
		case Token::KEY_FLOAT:
			EmitPushConstantFloat(float(sign));
			break;
		case Token::KEY_DOUBLE:
			EmitPushConstantDouble(double(sign));
			break;
		default:
			EmitPushConstantInt(int32_t(sign));
			break;
	}
}


void GeneratorCore::EmitPopValueRef(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor)
{
	switch (valueRef.mContext)
	{
		case ValueRef::CONTEXT_FP_INDIRECT:
			EmitPopFramePointerIndirectValue(typeDescriptor, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_ADDRESS_INDIRECT:
			EmitPopAddressIndirectValue(typeDescriptor, valueRef.mOffset);
			break;

		case ValueRef::CONTEXT_FP_POINTER_INDIRECT:
			EmitStoreThroughFramePointer(GetWordAccessSize(typeDescriptor), valueRef.mFrameOffset, valueRef.mOffset);
			break;

		default:
			PushError(CompilerError::INTERNAL_ERROR);
			break;
	}
}


void GeneratorCore::EmitPopFramePointerIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset)
{
	if (!IsExactlyRepresentable<int16_t>(offset))
	{
		// There are no pop instructions with a wide frame offset. Stores take their address on top
		// of the value, so push the address and store through it.
		EmitOpCodeWithOffset(OPCODE_LEA_FP, offset);
		EmitPopAddressIndirectValue(typeDescriptor, 0);
	}
	else if (typeDescriptor.IsValueType())
	{
		switch (typeDescriptor.GetPrimitiveType())
		{
			case Token::KEY_BOOL:
			case Token::KEY_CHAR:
			case Token::KEY_UCHAR:
				EmitOpCodeWithOffset(OPCODE_POPC, offset);
				break;
			case Token::KEY_SHORT:
			case Token::KEY_USHORT:
				EmitOpCodeWithOffset(OPCODE_POPS, offset);
				break;
			case Token::KEY_INT:
			case Token::KEY_UINT:
			case Token::KEY_FLOAT:
				EmitPopFramePointerIndirectValue32(offset);
				break;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
			case Token::KEY_DOUBLE:
				EmitPopFramePointerIndirectValue64(offset);
				break;
			default:
				break;
		}
	}
	else if (typeDescriptor.IsPointerLikeType())
	{
		if (Is64BitPointer())
		{
			EmitPopFramePointerIndirectValue64(offset);
		}
		else
		{
			EmitPopFramePointerIndirectValue32(offset);
		}
	}
}


void GeneratorCore::EmitPopFramePointerIndirectValue32(int32_t offset)
{
	switch (offset)
	{
		case 0 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP32_L0);
			break;
		case 1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP32_L1);
			break;
		case 2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP32_L2);
			break;
		case 3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP32_L3);
			break;
		default:
			EmitOpCodeWithOffset(OPCODE_POP32, offset);
			break;
	}
}


void GeneratorCore::EmitPopFramePointerIndirectValue64(int32_t offset)
{
	switch (offset)
	{
		case 0 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP64_L0);
			break;
		case 1 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP64_L1);
			break;
		case 2 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP64_L2);
			break;
		case 3 * BOND_SLOT_SIZE:
			EmitOpCode(OPCODE_POP64_L3);
			break;
		default:
			EmitOpCodeWithOffset(OPCODE_POP64, offset);
			break;
	}
}


void GeneratorCore::EmitPopAddressIndirectValue(const TypeDescriptor &typeDescriptor, int32_t offset)
{
	// Store the value below the address on the stack at the address plus the accumulated offset. A
	// 32-bit or 64-bit value at a nonzero 16-bit offset is stored with a single store32_o or
	// store64_o.
	//
	// Every caller computes the address after the value, so the instruction that computed the
	// address can be the last one emitted. Sequences that keep an address below the value end with a
	// swap (see EmitStoreReadModifyWrite), so then no candidate is the last instruction. When the
	// address was just pushed from the frame, a 32-bit or 64-bit value at a 16-bit offset, including
	// 0, is stored with store32_ind or store64_ind instead, which also read the address. When it was
	// just computed by ptroffi from an index and a pointer pushed from the frame, a 32-bit, 64-bit or
	// byte value at offset 0 is stored with store32_indx, store64_indx or storec_indx, which also read
	// the pointer and compute the address. Otherwise, when it was just computed by ptroffi, a value at
	// offset 0 is stored with storec_x, store32_x or store64_x, which also compute it.
	const uint32_t wordSize = GetWordAccessSize(typeDescriptor);
	const bool isByte =
		typeDescriptor.IsValueType() &&
		((typeDescriptor.GetPrimitiveType() == Token::KEY_BOOL) ||
		 (typeDescriptor.GetPrimitiveType() == Token::KEY_CHAR) ||
		 (typeDescriptor.GetPrimitiveType() == Token::KEY_UCHAR));
	if ((wordSize != 0) && IsExactlyRepresentable<int16_t>(offset) && TakeLoadFusionCandidate(mLastFramePointerPush))
	{
		EmitStoreThroughFramePointer(wordSize, mLastFramePointerPush.mOperand, offset);
		return;
	}
	if (((wordSize != 0) || isByte) && (offset == 0) && TakeFramePointerIndex())
	{
		EmitOpCode((wordSize == 8) ? OPCODE_STORE64_INDX : (wordSize == 4) ? OPCODE_STORE32_INDX : OPCODE_STOREC_INDX);
		EmitValue16(Value16(int16_t(mLastFramePointerIndex.mOperand)));
		EmitValue16(Value16(int16_t(mLastFramePointerIndex.mElementSize)));
		return;
	}
	if (((wordSize != 0) || isByte) && (offset == 0) && TakePointerOffset())
	{
		EmitOpCode((wordSize == 8) ? OPCODE_STORE64_X : (wordSize == 4) ? OPCODE_STORE32_X : OPCODE_STOREC_X);
		EmitValue16(Value16(int16_t(mLastPointerOffset.mOperand)));
		return;
	}

	const OpCode offsetStore = GetOffsetAccessOpCode(typeDescriptor, offset, true);
	if (offsetStore != OPCODE_NOP)
	{
		EmitOpCode(offsetStore);
		EmitValue16(Value16(int16_t(offset)));
		return;
	}

	EmitAccumulateAddressOffset(offset);

	if (typeDescriptor.IsValueType())
	{
		switch (typeDescriptor.GetPrimitiveType())
		{
			case Token::KEY_BOOL:
			case Token::KEY_CHAR:
			case Token::KEY_UCHAR:
				EmitOpCode(OPCODE_STOREC);
				break;
			case Token::KEY_SHORT:
			case Token::KEY_USHORT:
				EmitOpCode(OPCODE_STORES);
				break;
			case Token::KEY_INT:
			case Token::KEY_UINT:
			case Token::KEY_FLOAT:
				EmitOpCode(OPCODE_STORE32);
				break;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
			case Token::KEY_DOUBLE:
				EmitOpCode(OPCODE_STORE64);
				break;
			default:
				break;
		}
	}
	else if (typeDescriptor.IsPointerLikeType())
	{
		EmitOpCode(STORE_OPCODES.GetPointerOpCode(mPointerSize));
	}
}


void GeneratorCore::EmitStoreThroughFramePointer(uint32_t wordSize, int32_t frameOffset, int32_t offset)
{
	// Pop a 32-bit or 64-bit value and store it at the given offset from the pointer at the given
	// frame offset, both of which fit in 16 bits.
	EmitOpCode((wordSize == 8) ? OPCODE_STORE64_IND : OPCODE_STORE32_IND);
	EmitValue16(Value16(int16_t(frameOffset)));
	EmitValue16(Value16(int16_t(offset)));
}


// Prepares the target of a read-modify-write (compound assignment, ++ and --) whose traversal was
// just emitted, so that its value can be pushed with EmitPushValueRef and written back with
// EmitStoreReadModifyWrite:
// - A frame location is read and written in place. A far one is read with lea_fp; load and
//   written with lea_fp; store, which needs no copy of its address.
// - A 32-bit or 64-bit value at a 16-bit offset from a pointer whose push from the frame is still
//   the last instruction becomes CONTEXT_FP_POINTER_INDIRECT. The push is removed, and the value is
//   read with load*_ind and written with store*_ind, which both read the pointer.
// - Otherwise the address is on the stack. It is duplicated, once for the read and once for the
//   write. A constant offset is kept on the ref if the value can be loaded and stored at that
//   offset with load*_o and store*_o, and added to the address before the dup otherwise. When an
//   operand evaluated before the target is already on the stack, below the address, dupins puts
//   the copy below that operand, so that the read leaves the target's value above it.
GeneratorCore::ValueRef GeneratorCore::EmitPrepareReadModifyWrite(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor, bool isOperandBelow)
{
	if (valueRef.mContext != ValueRef::CONTEXT_ADDRESS_INDIRECT)
	{
		return valueRef;
	}

	const uint32_t wordSize = GetWordAccessSize(typeDescriptor);
	if ((wordSize != 0) &&
	    IsExactlyRepresentable<int16_t>(valueRef.mOffset) &&
	    TakeLoadFusionCandidate(mLastFramePointerPush))
	{
		ValueRef outputRef(ValueRef::CONTEXT_FP_POINTER_INDIRECT, valueRef.mOffset);
		outputRef.mFrameOffset = mLastFramePointerPush.mOperand;
		return outputRef;
	}

	ValueRef outputRef = valueRef;
	if (GetOffsetAccessOpCode(typeDescriptor, valueRef.mOffset, true) == OPCODE_NOP)
	{
		outputRef = EmitAccumulateAddressOffset(valueRef);
	}
	EmitOpCode(isOperandBelow ? OPCODE_DUPINS : OPCODE_DUP);
	return outputRef;
}


// Copies the value on top of the stack so that it remains as the result once the read-modify-write
// target prepared by EmitPrepareReadModifyWrite has been written. When the target's address is on
// the stack, below the value, the copy goes below the address.
void GeneratorCore::EmitKeepReadModifyWriteValue(const ValueRef &valueRef)
{
	EmitOpCode((valueRef.mContext == ValueRef::CONTEXT_ADDRESS_INDIRECT) ? OPCODE_DUPINS : OPCODE_DUP);
}


// Writes the value on top of the stack to a read-modify-write target prepared by
// EmitPrepareReadModifyWrite. When the target's address is on the stack it is below the value, so a
// swap puts it on top, where the store expects it.
void GeneratorCore::EmitStoreReadModifyWrite(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor)
{
	if (valueRef.mContext == ValueRef::CONTEXT_ADDRESS_INDIRECT)
	{
		EmitOpCode(OPCODE_SWAP);
	}
	EmitPopValueRef(valueRef, typeDescriptor);
}


uint32_t GeneratorCore::GetWordAccessSize(const TypeDescriptor &typeDescriptor) const
{
	// Returns 4 or 8 if a value of the given type is loaded and stored with a 32-bit or 64-bit
	// instruction (load32, load32_o, ...), or 0 if it needs a narrow or a block access.
	if (typeDescriptor.IsValueType())
	{
		switch (typeDescriptor.GetPrimitiveType())
		{
			case Token::KEY_INT:
			case Token::KEY_UINT:
			case Token::KEY_FLOAT:
				return 4;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
			case Token::KEY_DOUBLE:
				return 8;
			default:
				return 0;
		}
	}
	else if (typeDescriptor.IsPointerLikeType())
	{
		return Is64BitPointer() ? 8 : 4;
	}
	return 0;
}


OpCode GeneratorCore::GetOffsetAccessOpCode(const TypeDescriptor &typeDescriptor, int32_t offset, bool isStore) const
{
	// Returns the instruction that loads or stores a value of the given type at a constant offset
	// from the address on the stack, or OPCODE_NOP if there is none. Only 32-bit and 64-bit values
	// at a nonzero offset that fits in 16 bits have one.
	const uint32_t wordSize = GetWordAccessSize(typeDescriptor);
	if ((offset == 0) || !IsExactlyRepresentable<int16_t>(offset) || (wordSize == 0))
	{
		return OPCODE_NOP;
	}

	const bool is64Bit = (wordSize == 8);
	if (isStore)
	{
		return is64Bit ? OPCODE_STORE64_O : OPCODE_STORE32_O;
	}
	return is64Bit ? OPCODE_LOAD64_O : OPCODE_LOAD32_O;
}


GeneratorCore::ValueRef GeneratorCore::EmitAccumulateAddressOffset(const ValueRef &valueRef)
{
	ValueRef output = valueRef;
	if (valueRef.mContext == ValueRef::CONTEXT_ADDRESS_INDIRECT)
	{
		EmitAccumulateAddressOffset(valueRef.mOffset);
		output.mOffset = 0;
	}
	return output;
}


void GeneratorCore::EmitAccumulateAddressOffset(int32_t offset)
{
	EmitPointerAddConstant(offset);
}


void GeneratorCore::EmitPointerAddConstant(int64_t offset)
{
	// Add a constant byte offset to the pointer on top of the stack. Offsets that fit in 16 bits use
	// a single ptradd.
	if (offset == 0)
	{
		return;
	}

	if (IsExactlyRepresentable<int16_t>(offset))
	{
		EmitOpCode(OPCODE_PTRADD);
		EmitValue16(Value16(int16_t(offset)));
	}
	else if (Is64BitPointer())
	{
		EmitPushConstantLong(offset);
		EmitOpCode(OPCODE_ADDL);
	}
	else
	{
		EmitPushConstantInt(int32_t(offset));
		EmitOpCode(OPCODE_ADDI);
	}
}


void GeneratorCore::EmitCast(const TypeDescriptor &sourceType, const TypeDescriptor &destType)
{
	switch (destType.GetPrimitiveType())
	{
		case Token::KEY_CHAR:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_UCHAR:
				case Token::KEY_SHORT:
				case Token::KEY_USHORT:
				case Token::KEY_INT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_ITOC);
					break;
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					EmitOpCode(OPCODE_ITOC);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOI);
					EmitOpCode(OPCODE_ITOC);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOI);
					EmitOpCode(OPCODE_ITOC);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_BOOL:
			// Only bool converts to bool.
			BOND_ASSERT(sourceType.GetPrimitiveType() == Token::KEY_BOOL);
			break;

		case Token::KEY_UCHAR:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_USHORT:
				case Token::KEY_INT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOUC);
					break;
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					EmitOpCode(OPCODE_UITOUC);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUI);
					EmitOpCode(OPCODE_UITOUC);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUI);
					EmitOpCode(OPCODE_UITOUC);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_SHORT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_USHORT:
				case Token::KEY_INT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_ITOS);
					break;
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					EmitOpCode(OPCODE_ITOS);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOI);
					EmitOpCode(OPCODE_ITOS);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOI);
					EmitOpCode(OPCODE_ITOS);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_USHORT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOUS);
					break;
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					EmitOpCode(OPCODE_UITOUS);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUI);
					EmitOpCode(OPCODE_UITOUS);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUI);
					EmitOpCode(OPCODE_UITOUS);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_INT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOI);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_UINT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUI);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_LONG:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					EmitOpCode(OPCODE_ITOL);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOUL);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOL);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOL);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_ULONG:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					EmitOpCode(OPCODE_ITOL);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOUL);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUL);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUL);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_FLOAT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					EmitOpCode(OPCODE_ITOF);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOF);
					break;
				case Token::KEY_LONG:
					EmitOpCode(OPCODE_LTOF);
					break;
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_ULTOF);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOF);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_DOUBLE:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_CHAR:
				case Token::KEY_SHORT:
				case Token::KEY_INT:
					EmitOpCode(OPCODE_ITOD);
					break;
				case Token::KEY_UCHAR:
				case Token::KEY_USHORT:
				case Token::KEY_UINT:
					EmitOpCode(OPCODE_UITOD);
					break;
				case Token::KEY_LONG:
					EmitOpCode(OPCODE_LTOD);
					break;
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_ULTOD);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOD);
					break;
				default:
					break;
			}
			break;

		default:
			break;
	}
}


void GeneratorCore::EmitCastWithoutNarrowing32(const TypeDescriptor &sourceType, const TypeDescriptor &destType)
{
	switch (destType.GetPrimitiveType())
	{
		case Token::KEY_CHAR:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOI);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_BOOL:
			// Only bool converts to bool.
			BOND_ASSERT(sourceType.GetPrimitiveType() == Token::KEY_BOOL);
			break;

		case Token::KEY_UCHAR:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUI);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_SHORT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOI);
					break;
				default:
					break;
			}
			break;

		case Token::KEY_USHORT:
			switch (sourceType.GetPrimitiveType())
			{
				case Token::KEY_LONG:
				case Token::KEY_ULONG:
					EmitOpCode(OPCODE_LTOI);
					break;
				case Token::KEY_FLOAT:
					EmitOpCode(OPCODE_FTOUI);
					break;
				case Token::KEY_DOUBLE:
					EmitOpCode(OPCODE_DTOUI);
					break;
				default:
					break;
			}
			break;

		default:
			// Remaining logic remains unchanged.
			EmitCast(sourceType, destType);
			break;
	}
}


GeneratorCore::ValueRef GeneratorCore::EmitSimpleBinaryOperator(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet)
{
	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	const TypeDescriptor resultDescriptor = GetBinaryOperationType(lhDescriptor, rhDescriptor, opCodeSet);

	auto lhRef = mValueRef.Push();
	Traverse(lhs);
	EmitPushValueRefAs(lhRef, lhDescriptor, resultDescriptor);

	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	EmitPushValueRefAs(rhRef, rhDescriptor, resultDescriptor);

	EmitBinaryOpCode(binaryExpression, opCodeSet.GetOpCode(resultDescriptor));

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


bool GeneratorCore::TryEmitTruthTest(const BinaryExpression *binaryExpression)
{
	// A comparison against zero can be compiled as a test of the operand itself. Floating point
	// types are never eligible, because the bits of -0.0 are not zero.
	//
	// A 32-bit operand (bool to uint, and 32-bit pointers): where only the truth value matters,
	// 'x != 0' is the same as 'x' and 'x == 0' is the same as '!x'.
	//
	// A 64-bit operand (long, ulong and 64-bit pointers): ifzi and ifnzi test only 32 bits, so the
	// raw value is pushed only when the comparison is itself the condition of EmitConditionalJump,
	// which then tests it with ifzl or ifnzl. Elsewhere, tstl turns the value into an exact bool:
	// 'x != 0' is 'tstl', and 'x == 0' is 'tstl' negated where the consumer applies the negation.
	const Token::TokenType op = binaryExpression->GetOperator()->GetTokenType();
	if ((op != Token::OP_EQUAL) && (op != Token::OP_NOT_EQUAL))
	{
		return false;
	}

	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const Expression *operand = IsZeroConstant(rhs) ? lhs : (IsZeroConstant(lhs) ? rhs : nullptr);
	if ((operand == nullptr) || operand->GetTypeAndValue().IsValueDefined())
	{
		return false;
	}

	const TypeDescriptor &operandDescriptor = operand->GetTypeDescriptor();
	bool isNarrow = false;
	bool isWide = false;
	if (operandDescriptor.IsPointerType())
	{
		isWide = Is64BitPointer();
		isNarrow = !isWide;
	}
	else
	{
		switch (operandDescriptor.GetPrimitiveType())
		{
			case Token::KEY_BOOL:
			case Token::KEY_CHAR:
			case Token::KEY_UCHAR:
			case Token::KEY_SHORT:
			case Token::KEY_USHORT:
			case Token::KEY_INT:
			case Token::KEY_UINT:
				isNarrow = true;
				break;
			case Token::KEY_LONG:
			case Token::KEY_ULONG:
				isWide = true;
				break;
			default:
				break;
		}
	}

	const bool isNegated = (op == Token::OP_EQUAL);
	const bool isBranchCondition = GetTruthValueOnly() && (binaryExpression == mBranchCondition);
	bool emitTest = false;
	if (isNarrow)
	{
		if (!GetTruthValueOnly())
		{
			return false;
		}
	}
	else if (isWide)
	{
		if (!isBranchCondition)
		{
			// 'x == 0' would need 'tstl; not', which is no shorter than the comparison.
			if (isNegated && !GetCollapseNotOperators())
			{
				return false;
			}
			emitTest = true;
		}
	}
	else
	{
		return false;
	}

	{
		auto operandRef = mValueRef.Push();
		Traverse(operand);
		EmitPushValueRef(operandRef, operandDescriptor);
	}

	if (emitTest)
	{
		EmitOpCode(OPCODE_TSTL);
	}
	else if (isWide)
	{
		mLastWideTruthTest = binaryExpression;
	}

	if (isNegated)
	{
		mExpressionIsNegated.SetTop(true);
	}

	mValueRef.SetTop(ValueRef(ValueRef::CONTEXT_STACK_VALUE));
	return true;
}


GeneratorCore::ValueRef GeneratorCore::EmitAssignmentOperator(const BinaryExpression *binaryExpression)
{
	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	ValueRef valueRef;

	// 'x = x + c', 'x = c + x' and 'x = x - c' compile to an increment instruction when possible.
	// Otherwise the code below traverses x again. That is correct because traversing a frame
	// location emits nothing.
	int64_t delta = 0;
	if (IsSelfIncrement(lhs, rhs, delta))
	{
		const size_t codeSize = GetByteCode().size();
		auto lhRef = mValueRef.Push();
		Traverse(lhs);
		if (TryEmitIncrement(lhRef, lhDescriptor, delta))
		{
			return ValueRef(GetEmitOptionalTemporaries() ?
				ValueRef::CONTEXT_STACK_VALUE :
				ValueRef::CONTEXT_NONE);
		}
		BOND_ASSERT(GetByteCode().size() == codeSize);
	}

	const MemberExpression *memberExpression = nullptr;
	const NamedInitializer *namedInitializer = nullptr;
	if (((memberExpression = CastNode<MemberExpression>(lhs)) != nullptr) &&
	    ((namedInitializer = CastNode<NamedInitializer>(memberExpression->GetDefinition())) != nullptr) &&
	    namedInitializer->IsNativeStructMember())
	{
		int32_t stackDelta = 0;
		{
			auto stackTopElement = mStackTop.Push(mStackTop.GetTop());
			auto rhRef = mValueRef.Push();
			Traverse(rhs);
			EmitPushValueRefAs(rhRef, rhDescriptor, lhDescriptor);

			if (GetEmitOptionalTemporaries() && !lhDescriptor.IsStructType())
			{
				EmitOpCode(OPCODE_DUP);
				stackDelta += GetOpCodeStackDelta(OPCODE_DUP);
				valueRef.mContext = ValueRef::CONTEXT_STACK_VALUE;
			}

			auto lhRef = mValueRef.Push();
			Traverse(lhs);
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(lhRef.GetValue().GetThisPointerValueRef(), voidStar);

			EmitOpCode(OPCODE_INVOKE);
			EmitQualifiedName(lhRef.GetValue().mNativeMember, BOND_NATIVE_SETTER_SUFFIX);
		}
		ApplyStackDelta(stackDelta);
	}
	else if (lhDescriptor.IsStructType())
	{
		// The rhs is evaluated before the lhs (C++17), and memcopy takes the destination on top of
		// the source. In value context, dupins keeps a copy of the destination below the source.
		auto rhRef = mValueRef.Push();
		Traverse(rhs);
		EmitPushAddressOfValueRef(rhRef);

		auto lhRef = mValueRef.Push();
		Traverse(lhs);
		EmitPushAddressOfValueRef(lhRef);

		if (GetEmitOptionalTemporaries())
		{
			if (lhRef.GetValue().mContext == ValueRef::CONTEXT_ADDRESS_INDIRECT)
			{
				EmitOpCode(OPCODE_DUPINS);
			}
			valueRef = lhRef;
		}

		EmitOpCodeWithSize(OPCODE_MEMCOPY, lhDescriptor.GetSize(mPointerSize));
	}
	else
	{
		// The rhs is evaluated and read before the lhs (C++17). Stores take their address on top of
		// the value, so the address computed by the lhs is the last instruction before the store,
		// which fuses with it where possible (see EmitPopAddressIndirectValue).
		auto rhRef = mValueRef.Push();
		Traverse(rhs);

		if (GetEmitOptionalTemporaries())
		{
			EmitPushValueRefAs(rhRef, rhDescriptor, lhDescriptor);
			EmitOpCode(OPCODE_DUP);
			auto lhRef = mValueRef.Push();
			Traverse(lhs);
			EmitPopValueRef(lhRef, lhDescriptor);
			valueRef.mContext = ValueRef::CONTEXT_STACK_VALUE;
		}
		else
		{
			const TypeDescriptor intermediateDescriptor = PromoteType(lhDescriptor);
			EmitPushValueRefAs(rhRef, rhDescriptor, intermediateDescriptor);
			EmitCastWithoutNarrowing32(intermediateDescriptor, lhDescriptor);
			auto lhRef = mValueRef.Push();
			Traverse(lhs);
			EmitPopValueRef(lhRef, lhDescriptor);
		}
	}
	return valueRef;
}


GeneratorCore::ValueRef GeneratorCore::EmitCommaOperator(const BinaryExpression *binaryExpression)
{
	TraverseOmitOptionalTemporaries(binaryExpression->GetLhs());
	Traverse(binaryExpression->GetRhs());
	return mValueRef.GetTop();
}


void GeneratorCore::EmitLogicalOperator(
	const BinaryExpression *binaryExpression,
	OpCode branchOpCode,
	OpCode negatedOpCode,
	OpCode altBranchOpCode,
	OpCode negatedAltOpCode)
{
	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	const bool collapseNotOperators = GetCollapseNotOperators();
	const bool truthValueOnly = GetTruthValueOnly();

	// The lhs is always collapsed. If the branch is taken, the lhs is left on the stack as the
	// result, so it must be an exact boolean unless only the truth value of the result matters.
	auto lhRef = mValueRef.Push();
	const bool lhsNegated = TraverseCollapseNotOperators(lhs, truthValueOnly);
	EmitPushValueRef(lhRef, lhDescriptor);
	const uint32_t stackTop = mStackTop.GetTop();

	const size_t endLabel = CreateLabel();
	const size_t opCodePos = GetByteCode().size();
	EmitJump(lhsNegated ? negatedOpCode : branchOpCode, endLabel);

	if (collapseNotOperators)
	{
		auto rhRef = mValueRef.Push();
		const bool rhsNegated = TraverseCollapseNotOperators(rhs, truthValueOnly);
		EmitPushValueRef(rhRef, rhDescriptor);

		// Apply De Morgan's laws if we can reduce the number of ! operators.
		if (rhsNegated)
		{
			// Patch up the opcode.
			GetByteCode()[opCodePos] = uint8_t(lhsNegated ? altBranchOpCode : negatedAltOpCode);
			mExpressionIsNegated.SetTop(true);
		}
	}
	else
	{
		auto rhRef = mValueRef.Push();
		Traverse(rhs);
		EmitPushValueRef(rhRef, rhDescriptor);
	}

	SetLabelValue(endLabel, GetByteCode().size());

	if (stackTop != mStackTop.GetTop())
	{
		PushError(CompilerError::INTERNAL_ERROR);
	}
}


GeneratorCore::ValueRef GeneratorCore::EmitCompoundAssignmentOperator(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet)
{
	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	const TypeDescriptor intermediateDescriptor = GetBinaryOperationType(lhDescriptor, rhDescriptor, opCodeSet);
	int64_t delta = 0;
	const bool isIncrement =
		((&opCodeSet == &ADD_OPCODES) || (&opCodeSet == &SUB_OPCODES)) &&
		GetIncrementDelta(rhs, &opCodeSet == &SUB_OPCODES, delta);
	const bool isCommutative =
		(&opCodeSet == &ADD_OPCODES) ||
		(&opCodeSet == &MUL_OPCODES) ||
		(&opCodeSet == &AND_OPCODES) ||
		(&opCodeSet == &OR_OPCODES) ||
		(&opCodeSet == &XOR_OPCODES);
	uint32_t stackTop = mStackTop.GetTop();

	// The rhs is evaluated before the lhs (C++17). When that can't be observed, the lhs is evaluated
	// and read first instead, which needs no swap before a non-commutative operator. An increment
	// has a constant rhs, so it is always in that case.
	const bool lhsFirst = IsUnobservableLhsFirst(lhs, rhs);
	if (!lhsFirst)
	{
		auto rhRef = mValueRef.Push();
		Traverse(rhs);
		EmitPushValueRefAs(rhRef, rhDescriptor, intermediateDescriptor);
	}

	auto lhRef = mValueRef.Push();
	Traverse(lhs);

	if (isIncrement &&
	    (TryEmitIncrement(lhRef, lhDescriptor, delta) ||
	     TryEmitIndirectIncrement(lhRef, lhDescriptor, delta, PREFIX)))
	{
		// The increment instruction performs the whole operation.
	}
	else if (lhRef.GetValue().mContext == ValueRef::CONTEXT_NATIVE_MEMBER)
	{
		// The this pointer is used by the getter and the setter. When the rhs is already on the
		// stack, dupins keeps a copy below it.
		{
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(lhRef.GetValue().GetThisPointerValueRef(), voidStar);
			EmitOpCode(lhsFirst ? OPCODE_DUP : OPCODE_DUPINS);
		}

		EmitCallNativeGetter(ValueRef(ValueRef::CONTEXT_STACK_VALUE), lhRef.GetValue().mNativeMember);
		EmitCast(lhDescriptor, intermediateDescriptor);

		if (lhsFirst)
		{
			auto rhRef = mValueRef.Push();
			Traverse(rhs);
			EmitPushValueRefAs(rhRef, rhDescriptor, intermediateDescriptor);
		}
		else if (!isCommutative)
		{
			EmitOpCode(OPCODE_SWAP);
		}

		EmitOpCode(opCodeSet.GetOpCode(intermediateDescriptor));
		EmitCast(intermediateDescriptor, lhDescriptor);

		if (GetEmitOptionalTemporaries())
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitOpCode(OPCODE_SWAP);
		EmitOpCode(OPCODE_INVOKE);
		EmitQualifiedName(lhRef.GetValue().mNativeMember, BOND_NATIVE_SETTER_SUFFIX);
		mStackTop.SetTop(stackTop);
	}
	else
	{
		lhRef = EmitPrepareReadModifyWrite(lhRef, lhDescriptor, !lhsFirst);
		EmitPushValueRefAs(lhRef, lhDescriptor, intermediateDescriptor);

		if (lhsFirst)
		{
			auto rhRef = mValueRef.Push();
			Traverse(rhs);
			EmitPushValueRefAs(rhRef, rhDescriptor, intermediateDescriptor);
		}
		else if (!isCommutative)
		{
			EmitOpCode(OPCODE_SWAP);
		}

		EmitOpCode(opCodeSet.GetOpCode(intermediateDescriptor));

		if (GetEmitOptionalTemporaries())
		{
			EmitCast(intermediateDescriptor, lhDescriptor);
			EmitKeepReadModifyWriteValue(lhRef);
		}
		else
		{
			EmitCastWithoutNarrowing32(intermediateDescriptor, lhDescriptor);
		}
		EmitStoreReadModifyWrite(lhRef, lhDescriptor);
	}

	return ValueRef(GetEmitOptionalTemporaries() ?
		ValueRef::CONTEXT_STACK_VALUE :
		ValueRef::CONTEXT_NONE);
}


// Returns whether evaluating the expression can change the state of the program: it contains an
// assignment, a compound assignment, a prefix or postfix ++ or --, a function call, or a read of a
// native struct member, which calls its getter. A call can write through any pointer. Evaluating an
// expression without side effects in a different order relative to other expressions can't be
// observed, apart from which of two faulting accesses faults first. Code generation uses this to
// pick the cheaper of two orders where the language defines one (see "Evaluation Order" in
// docs/bond-grammar.md).
bool GeneratorCore::HasSideEffects(const Expression *expression) const
{
	if ((expression == nullptr) || expression->GetTypeAndValue().IsValueDefined())
	{
		return false;
	}

	if (const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(expression))
	{
		return
			ASSIGNMENT_OPERATORS_TYPESET.Contains(binaryExpression->GetOperator()->GetTokenType()) ||
			HasSideEffects(binaryExpression->GetLhs()) ||
			HasSideEffects(binaryExpression->GetRhs());
	}

	if (const UnaryExpression *unaryExpression = CastNode<UnaryExpression>(expression))
	{
		const Token::TokenType op = unaryExpression->GetOperator()->GetTokenType();
		return (op == Token::OP_INC) || (op == Token::OP_DEC) || HasSideEffects(unaryExpression->GetRhs());
	}

	if (CastNode<PostfixExpression>(expression) != nullptr)
	{
		// Postfix ++ and -- are the only postfix operators that make a PostfixExpression.
		return true;
	}

	if (CastNode<FunctionCallExpression>(expression) != nullptr)
	{
		return true;
	}

	if (const ConditionalExpression *conditionalExpression = CastNode<ConditionalExpression>(expression))
	{
		return
			HasSideEffects(conditionalExpression->GetCondition()) ||
			HasSideEffects(conditionalExpression->GetTrueExpression()) ||
			HasSideEffects(conditionalExpression->GetFalseExpression());
	}

	if (const MemberExpression *memberExpression = CastNode<MemberExpression>(expression))
	{
		const NamedInitializer *member = CastNode<NamedInitializer>(memberExpression->GetDefinition());
		return
			((member != nullptr) && member->IsNativeStructMember()) ||
			HasSideEffects(memberExpression->GetLhs());
	}

	if (const ArraySubscriptExpression *subscriptExpression = CastNode<ArraySubscriptExpression>(expression))
	{
		return HasSideEffects(subscriptExpression->GetLhs()) || HasSideEffects(subscriptExpression->GetIndex());
	}

	if (const CastExpression *castExpression = CastNode<CastExpression>(expression))
	{
		return HasSideEffects(castExpression->GetRhs());
	}

	if (const IdentifierExpression *identifierExpression = CastNode<IdentifierExpression>(expression))
	{
		// An implicit 'this' member of a native struct would be read through its getter.
		const NamedInitializer *namedInitializer = CastNode<NamedInitializer>(identifierExpression->GetDefinition());
		return (namedInitializer != nullptr) && namedInitializer->IsNativeStructMember();
	}

	// Literals, 'this', sizeof and alignof (whose operand is not evaluated) and empty expressions.
	return false;
}


// Returns whether the target of a compound assignment can be evaluated and read before its rhs
// without the difference being observable. The language evaluates the rhs first (C++17), but
// evaluating the target first is often cheaper: it needs no swap before a non-commutative operator,
// and the value can't be disturbed by the rhs. That is the case when the rhs is a constant, which
// nothing can change, or when neither operand has side effects.
bool GeneratorCore::IsUnobservableLhsFirst(const Expression *lhs, const Expression *rhs) const
{
	return
		rhs->GetTypeAndValue().IsValueDefined() ||
		(!HasSideEffects(lhs) && !HasSideEffects(rhs));
}


// Returns whether the expression names a location in the frame that can be traversed without
// emitting code: a local variable or parameter, a member of such a location accessed with '.', or
// an element of such an array at a constant index. A '->', a pointer subscript, a variable index,
// a global, an implicit 'this' member and a native struct member all emit code, so they don't
// qualify.
bool GeneratorCore::IsFrameLocation(const Expression *expression) const
{
	if (expression->GetTypeAndValue().IsValueDefined())
	{
		return false;
	}

	const IdentifierExpression *identifier = CastNode<IdentifierExpression>(expression);
	if (identifier != nullptr)
	{
		const Symbol *symbol = identifier->GetDefinition();
		const NamedInitializer *namedInitializer = CastNode<NamedInitializer>(symbol);
		return
			((namedInitializer != nullptr) && (namedInitializer->GetScope() == SCOPE_LOCAL)) ||
			(CastNode<Parameter>(symbol) != nullptr);
	}

	const MemberExpression *memberExpression = CastNode<MemberExpression>(expression);
	if (memberExpression != nullptr)
	{
		const NamedInitializer *member = CastNode<NamedInitializer>(memberExpression->GetDefinition());
		return
			(memberExpression->GetOperator()->GetTokenType() == Token::PERIOD) &&
			(member != nullptr) &&
			!member->IsNativeStructMember() &&
			IsFrameLocation(memberExpression->GetLhs());
	}

	// The same condition under which EmitPointerArithmetic only adjusts the offset.
	const ArraySubscriptExpression *subscriptExpression = CastNode<ArraySubscriptExpression>(expression);
	if (subscriptExpression != nullptr)
	{
		const Expression *arrayExpression = subscriptExpression->GetLhs();
		const TypeDescriptor &arrayDescriptor = arrayExpression->GetTypeDescriptor();
		const TypeAndValue &indexTav = subscriptExpression->GetIndex()->GetTypeAndValue();
		if (!arrayDescriptor.IsArrayType() || !indexTav.IsValueDefined())
		{
			return false;
		}
		const int64_t index = indexTav.AsLongValue();
		const int64_t elementSize = int64_t(arrayDescriptor.GetDereferencedType().GetSize(mPointerSize));
		return
			IsExactlyRepresentable<int32_t>(index) &&
			IsExactlyRepresentable<int32_t>(index * elementSize) &&
			IsFrameLocation(arrayExpression);
	}

	return false;
}


// Returns whether an assignment has the form 'x = x + c', 'x = c + x' or 'x = x - c', where x is an
// integer frame location (see IsFrameLocation) and c is an integer constant that an increment
// instruction can add. Sets delta to the value to add.
bool GeneratorCore::IsSelfIncrement(const Expression *lhs, const Expression *rhs, int64_t &delta) const
{
	const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(rhs);
	if ((binaryExpression == nullptr) || !lhs->GetTypeDescriptor().IsIntegerType() || !IsFrameLocation(lhs))
	{
		return false;
	}

	const Expression *operandL = binaryExpression->GetLhs();
	const Expression *operandR = binaryExpression->GetRhs();
	switch (binaryExpression->GetOperator()->GetTokenType())
	{
		case Token::OP_PLUS:
			return
				(IsSameFrameLocation(operandL, lhs) && GetIncrementDelta(operandR, false, delta)) ||
				(IsSameFrameLocation(operandR, lhs) && GetIncrementDelta(operandL, false, delta));
		case Token::OP_MINUS:
			return IsSameFrameLocation(operandL, lhs) && GetIncrementDelta(operandR, true, delta);
		default:
			return false;
	}
}


bool GeneratorCore::TryEmitIncrement(const ValueRef &lhRef, const TypeDescriptor &lhDescriptor, int64_t delta)
{
	if (!IsIncrementTarget(lhRef) ||
	    !lhDescriptor.IsLeast32IntegerType() ||
	    !IsExactlyRepresentable<int8_t>(delta))
	{
		return false;
	}

	EmitIncrementInstruction(INC_OPCODES.GetOpCode(lhDescriptor), lhRef.mOffset, delta);

	if (GetEmitOptionalTemporaries())
	{
		EmitPushValueRef(lhRef, lhDescriptor);
	}
	return true;
}


// Adds a constant to a 32-bit or 64-bit integer or pointer at a constant offset from a pointer in the
// frame with a single inci_ind or incl_ind. This applies when the push of that pointer is still the
// last instruction emitted (see EmitPushFramePointerIndirectPointer), which the increment then
// replaces. When the value of the expression is used, it is loaded with load32_ind or load64_ind,
// before the increment for a postfix operator and after it otherwise. Returns false, having emitted
// nothing, if the increment doesn't apply. For a pointer, delta is in bytes.
bool GeneratorCore::TryEmitIndirectIncrement(const ValueRef &valueRef, const TypeDescriptor &typeDescriptor, int64_t delta, Fixedness fixedness)
{
	const uint32_t wordSize = GetWordAccessSize(typeDescriptor);
	const bool isEligibleType = typeDescriptor.IsLeast32IntegerType() || typeDescriptor.IsPointerLikeType();
	if ((valueRef.mContext != ValueRef::CONTEXT_ADDRESS_INDIRECT) ||
	    !IsExactlyRepresentable<int16_t>(valueRef.mOffset) ||
	    !isEligibleType ||
	    (wordSize == 0) ||
	    !IsExactlyRepresentable<int8_t>(delta) ||
	    !TakeLoadFusionCandidate(mLastFramePointerPush))
	{
		return false;
	}

	const int32_t frameOffset = mLastFramePointerPush.mOperand;
	const bool pushValue = GetEmitOptionalTemporaries();
	if (pushValue && (fixedness == POSTFIX))
	{
		EmitLoadThroughFramePointer(wordSize, frameOffset, valueRef.mOffset);
	}

	EmitOpCode((wordSize == 8) ? OPCODE_INCL_IND : OPCODE_INCI_IND);
	EmitValue16(Value16(int16_t(frameOffset)));
	EmitValue16(Value16(int16_t(valueRef.mOffset)));
	GetByteCode().push_back(uint8_t(delta));

	if (pushValue && (fixedness == PREFIX))
	{
		EmitLoadThroughFramePointer(wordSize, frameOffset, valueRef.mOffset);
	}
	return true;
}


// Returns whether an increment instruction can address the value directly. Its operand is a signed
// 16-bit byte offset from the frame pointer, like that of push32, so it reaches any frame location
// that a push reaches: a variable, a struct member, or an array element at a constant index.
bool GeneratorCore::IsIncrementTarget(const ValueRef &valueRef)
{
	return
		(valueRef.mContext == ValueRef::CONTEXT_FP_INDIRECT) &&
		IsExactlyRepresentable<int16_t>(valueRef.mOffset);
}


void GeneratorCore::EmitIncrementInstruction(OpCode opCode, int32_t frameOffset, int64_t delta)
{
	EmitOpCode(opCode);
	EmitValue16(Value16(frameOffset));
	GetByteCode().push_back(uint8_t(delta));
}


GeneratorCore::ValueRef GeneratorCore::EmitPointerCompoundAssignmentOperator(const Expression *pointerExpression, const Expression *offsetExpression, int sign)
{
	const TypeDescriptor &pointerDescriptor = pointerExpression->GetTypeDescriptor();
	const int32_t elementSize = int32_t(sign * pointerDescriptor.GetDereferencedType().GetSize(mPointerSize));
	const TypeAndValue &offsetTav = offsetExpression->GetTypeAndValue();
	const int64_t offset = offsetTav.AsLongValue() * elementSize;
	uint32_t stackTop = mStackTop.GetTop();

	// The offset is evaluated before the pointer (C++17), which suits ptroffi and ptroffl, since they
	// take the offset below the pointer. A constant offset is added after the pointer is read
	// instead, which can't be observed.
	const bool lhsFirst = offsetTav.IsValueDefined();
	OpCode offsetOpCode = OPCODE_NOP;
	if (!lhsFirst)
	{
		offsetOpCode = EmitPushPointerOffsetIndex(offsetExpression, elementSize);
	}

	auto pointerRef = mValueRef.Push();
	Traverse(pointerExpression);
	const int32_t frameOffset = pointerRef.GetValue().mOffset;

	if (IsIncrementTarget(pointerRef.GetValue()) &&
	    offsetTav.IsValueDefined() &&
	    IsExactlyRepresentable<int8_t>(offset))
	{
		EmitIncrementInstruction(INC_OPCODES.GetPointerOpCode(mPointerSize), frameOffset, offset);

		if (GetEmitOptionalTemporaries())
		{
			if (Is64BitPointer())
			{
				EmitPushFramePointerIndirectValue64(frameOffset);
			}
			else
			{
				EmitPushFramePointerIndirectValue32(frameOffset);
			}
		}
	}
	else if (offsetTav.IsValueDefined() &&
	         TryEmitIndirectIncrement(pointerRef, pointerDescriptor, offset, PREFIX))
	{
		// The increment instruction performs the whole operation.
	}
	else if (pointerRef.GetValue().mContext == ValueRef::CONTEXT_NATIVE_MEMBER)
	{
		// The this pointer is used by the getter and the setter. When the offset is already on the
		// stack, dupins keeps a copy below it.
		{
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(pointerRef.GetValue().GetThisPointerValueRef(), voidStar);
			EmitOpCode(lhsFirst ? OPCODE_DUP : OPCODE_DUPINS);
		}

		EmitCallNativeGetter(ValueRef(ValueRef::CONTEXT_STACK_VALUE), pointerRef.GetValue().mNativeMember);

		if (lhsFirst)
		{
			EmitPointerOffset(offsetExpression, elementSize);
		}
		else
		{
			EmitApplyPointerOffsetIndex(offsetOpCode, elementSize);
		}

		if (GetEmitOptionalTemporaries())
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitOpCode(OPCODE_SWAP);
		EmitOpCode(OPCODE_INVOKE);
		EmitQualifiedName(pointerRef.GetValue().mNativeMember, BOND_NATIVE_SETTER_SUFFIX);
		mStackTop.SetTop(stackTop);
	}
	else
	{
		pointerRef = EmitPrepareReadModifyWrite(pointerRef, pointerDescriptor, !lhsFirst);
		EmitPushValueRef(pointerRef, pointerDescriptor);

		if (lhsFirst)
		{
			EmitPointerOffset(offsetExpression, elementSize);
		}
		else
		{
			EmitApplyPointerOffsetIndex(offsetOpCode, elementSize);
		}

		if (GetEmitOptionalTemporaries())
		{
			EmitKeepReadModifyWriteValue(pointerRef);
		}
		EmitStoreReadModifyWrite(pointerRef, pointerDescriptor);
	}

	return ValueRef(GetEmitOptionalTemporaries() ?
		ValueRef::CONTEXT_STACK_VALUE :
		ValueRef::CONTEXT_NONE);
}


// Computes a pointer plus or minus an offset, for pointer arithmetic and for subscripts (which
// dereference the result). A constant offset is folded into the returned ref, or added to the
// pointer. Otherwise ptroffi and ptroffl take the offset below the pointer, so the offset is
// evaluated first and the pointer is pushed last, where a load or a store can absorb its push (see
// EmitApplyPointerOffsetIndex). The language leaves the order of the operands of + and -
// unspecified, but a subscript E1[E2] evaluates E1 first. So a subscript evaluates the offset first
// only when that can't be observed (IsUnobservableIndexFirst), and otherwise evaluates the pointer
// first and swaps it above the offset.
GeneratorCore::ValueRef GeneratorCore::EmitPointerArithmetic(const Expression *pointerExpression, const Expression *offsetExpression, int sign, bool isSubscript)
{
	const TypeDescriptor &pointerDescriptor = pointerExpression->GetTypeDescriptor();
	const int32_t elementSize = int32_t(sign * pointerDescriptor.GetDereferencedType().GetSize(mPointerSize));
	const TypeAndValue &offsetTav = offsetExpression->GetTypeAndValue();
	const int64_t offset = offsetTav.AsLongValue() * elementSize;

	ValueRef valueRef(ValueRef::CONTEXT_STACK_VALUE);

	if (offsetTav.IsValueDefined())
	{
		auto pointerRef = mValueRef.Push();
		Traverse(pointerExpression);

		if (IsExactlyRepresentable<int32_t>(offset))
		{
			switch (pointerRef.GetValue().mContext)
			{
				case ValueRef::CONTEXT_ADDRESS_INDIRECT:
				case ValueRef::CONTEXT_FP_INDIRECT:
				case ValueRef::CONTEXT_CONSTANT_VALUE:
				case ValueRef::CONTEXT_NATIVE_MEMBER:
					EmitPushValueRef(pointerRef, pointerDescriptor);
					break;
				default:
					valueRef = pointerRef;
			}
			valueRef.mOffset += int32_t(offset);
		}
		else
		{
			EmitPushValueRef(pointerRef, pointerDescriptor);
			EmitPointerOffset(offsetExpression, elementSize);
		}
		return valueRef;
	}

	const bool indexFirst = !isSubscript || IsUnobservableIndexFirst(pointerExpression, offsetExpression);
	OpCode offsetOpCode = OPCODE_NOP;
	if (indexFirst)
	{
		offsetOpCode = EmitPushPointerOffsetIndex(offsetExpression, elementSize);
	}

	{
		auto pointerRef = mValueRef.Push();
		Traverse(pointerExpression);
		EmitPushValueRef(pointerRef, pointerDescriptor);
	}

	if (!indexFirst)
	{
		offsetOpCode = EmitPushPointerOffsetIndex(offsetExpression, elementSize);
		if ((offsetOpCode == OPCODE_PTROFFI) || (offsetOpCode == OPCODE_PTROFFL))
		{
			EmitOpCode(OPCODE_SWAP);
		}
	}

	EmitApplyPointerOffsetIndex(offsetOpCode, elementSize);
	return valueRef;
}


// Returns whether a subscript can evaluate its index before its base without the difference being
// observable. The language evaluates the base first. Evaluating the index first is cheaper, because
// ptroffi takes the base on top. That is the case when neither has side effects, or when only the
// index does but nothing can change the base's value.
bool GeneratorCore::IsUnobservableIndexFirst(const Expression *base, const Expression *index) const
{
	return
		!HasSideEffects(base) &&
		(!HasSideEffects(index) || IsFixedAddressBase(base));
}


// Returns whether the expression's value is an address that no evaluation can change: 'this', which
// can't be assigned, or an array at a fixed location (see IsFixedLocation).
bool GeneratorCore::IsFixedAddressBase(const Expression *base) const
{
	return
		(CastNode<ThisExpression>(base) != nullptr) ||
		(base->GetTypeDescriptor().IsArrayType() && IsFixedLocation(base));
}


// Returns whether the expression names a location whose address no evaluation can change: a frame
// location (see IsFrameLocation), a global, a member of 'this', or a '.' member of one of these.
// Native struct members are not locations.
bool GeneratorCore::IsFixedLocation(const Expression *expression) const
{
	if (expression->GetTypeAndValue().IsValueDefined())
	{
		return false;
	}

	if (IsFrameLocation(expression))
	{
		return true;
	}

	if (const IdentifierExpression *identifier = CastNode<IdentifierExpression>(expression))
	{
		const NamedInitializer *namedInitializer = CastNode<NamedInitializer>(identifier->GetDefinition());
		return
			(namedInitializer != nullptr) &&
			!namedInitializer->IsNativeStructMember() &&
			((namedInitializer->GetScope() == SCOPE_GLOBAL) || (namedInitializer->GetScope() == SCOPE_STRUCT_MEMBER));
	}

	if (const MemberExpression *memberExpression = CastNode<MemberExpression>(expression))
	{
		const NamedInitializer *member = CastNode<NamedInitializer>(memberExpression->GetDefinition());
		if ((member == nullptr) || member->IsNativeStructMember())
		{
			return false;
		}
		const Expression *lhs = memberExpression->GetLhs();
		if (memberExpression->GetOperator()->GetTokenType() == Token::OP_ARROW)
		{
			return CastNode<ThisExpression>(lhs) != nullptr;
		}
		return IsFixedLocation(lhs);
	}

	return false;
}


GeneratorCore::ValueRef GeneratorCore::EmitPointerComparison(const BinaryExpression *binaryExpression, const OpCodeSet &opCodeSet)
{
	const Expression *lhs = binaryExpression->GetLhs();
	const Expression *rhs = binaryExpression->GetRhs();
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	auto lhRef = mValueRef.Push();
	Traverse(lhs);
	EmitPushValueRef(lhRef, lhDescriptor);

	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	EmitPushValueRef(rhRef, rhDescriptor);

	EmitBinaryOpCode(binaryExpression, opCodeSet.GetPointerOpCode(mPointerSize));

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


GeneratorCore::ValueRef GeneratorCore::EmitPointerDifference(const Expression *lhs, const Expression *rhs)
{
	const TypeDescriptor &lhDescriptor = lhs->GetTypeDescriptor();
	auto lhRef = mValueRef.Push();
	Traverse(lhs);
	EmitPushValueRef(lhRef, lhDescriptor);

	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	EmitPushValueRef(rhRef, rhDescriptor);

	const uint32_t elementSize = lhDescriptor.GetDereferencedType().GetSize(mPointerSize);
	if (IsExactlyRepresentable<int16_t>(elementSize))
	{
		EmitOpCode(OPCODE_PTRDIFF);
		EmitValue16(Value16(elementSize));
	}
	else if (Is64BitPointer())
	{
		EmitOpCode(OPCODE_SUBL);
		EmitPushConstantLong(elementSize);
		EmitOpCode(OPCODE_DIVL);
	}
	else
	{
		EmitOpCode(OPCODE_SUBI);
		EmitPushConstantInt(elementSize);
		EmitOpCode(OPCODE_DIVI);
	}

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


void GeneratorCore::EmitPointerOffset(const Expression *offsetExpression, int32_t elementSize)
{
	const TypeAndValue &offsetTav = offsetExpression->GetTypeAndValue();
	if (offsetTav.IsValueDefined() &&
	    IsExactlyRepresentable<int16_t>(int64_t(offsetTav.AsLongValue()) * elementSize))
	{
		EmitPointerAddConstant(int64_t(offsetTav.AsLongValue()) * elementSize);
	}
	else if (offsetTav.IsValueDefined())
	{
		if (Is64BitPointer())
		{
			const int64_t offset = offsetTav.AsLongValue() * elementSize;
			EmitPushConstantLong(offset);
			EmitOpCode(OPCODE_ADDL);
		}
		else
		{
			const int32_t offset = offsetTav.GetIntValue() * elementSize;
			EmitPushConstantInt(offset);
			EmitOpCode(OPCODE_ADDI);
		}
	}
	else
	{
		// ptroffi and ptroffl take the offset below the pointer. Callers avoid this case by
		// evaluating the offset first (see EmitPointerArithmetic).
		const OpCode offsetOpCode = EmitPushPointerOffsetIndex(offsetExpression, elementSize);
		if ((offsetOpCode == OPCODE_PTROFFI) || (offsetOpCode == OPCODE_PTROFFL))
		{
			EmitOpCode(OPCODE_SWAP);
		}
		EmitApplyPointerOffsetIndex(offsetOpCode, elementSize);
	}
}


// Evaluates a non-constant pointer offset and pushes it in the form that the returned instruction
// adds to a pointer: an int index for ptroffi, a long index for ptroffl, or, when the element size
// doesn't fit in 16 bits, the index already multiplied by it for addi or addl.
OpCode GeneratorCore::EmitPushPointerOffsetIndex(const Expression *offsetExpression, int32_t elementSize)
{
	auto offsetRef = mValueRef.Push();
	Traverse(offsetExpression);

	const TypeDescriptor &offsetDescriptor = offsetExpression->GetTypeAndValue().GetTypeDescriptor();
	if (IsExactlyRepresentable<int16_t>(elementSize))
	{
		// ptroffi sign extends its offset, so a uint offset must be widened to long
		// when pointers are 64 bits.
		if (offsetDescriptor.IsMost32IntegerType() &&
		    !(Is64BitPointer() && (offsetDescriptor.GetPrimitiveType() == Token::KEY_UINT)))
		{
			const TypeDescriptor intTypeDescriptor = TypeDescriptor::GetIntType();
			EmitPushValueRefAs(offsetRef, offsetDescriptor, intTypeDescriptor);
			return OPCODE_PTROFFI;
		}

		const TypeDescriptor longTypeDescriptor = TypeDescriptor::GetLongType();
		EmitPushValueRefAs(offsetRef, offsetDescriptor, longTypeDescriptor);
		return OPCODE_PTROFFL;
	}

	if (Is64BitPointer())
	{
		const TypeDescriptor longTypeDescriptor = TypeDescriptor::GetLongType();
		EmitPushValueRefAs(offsetRef, offsetDescriptor, longTypeDescriptor);
		EmitPushConstantLong(uint64_t(elementSize));
		EmitOpCode(OPCODE_MULL);
		return OPCODE_ADDL;
	}

	const TypeDescriptor intTypeDescriptor = TypeDescriptor::GetIntType();
	EmitPushValueRefAs(offsetRef, offsetDescriptor, intTypeDescriptor);
	EmitPushConstantInt(elementSize);
	EmitOpCode(OPCODE_MULI);
	return OPCODE_ADDI;
}


// Adds an offset pushed by EmitPushPointerOffsetIndex, below it on the stack, to the pointer on
// top. A 32-bit or 64-bit load or a store at the resulting address that follows a ptroffi directly
// is fused with it into load*_x or store*_x. When the pointer was just pushed from the frame, a
// 32-bit or 64-bit load or store, or a char load, is fused with both into load*_indx or
// store*_indx instead.
void GeneratorCore::EmitApplyPointerOffsetIndex(OpCode offsetOpCode, int32_t elementSize)
{
	if ((offsetOpCode == OPCODE_PTROFFI) || (offsetOpCode == OPCODE_PTROFFL))
	{
		const bool isFramePointerBase =
			(offsetOpCode == OPCODE_PTROFFI) &&
			IsExactlyRepresentable<int16_t>(mLastFramePointerPush.mOperand) &&
			IsLoadFusionCandidateLast(mLastFramePointerPush);
		const LoadFusionCandidate framePointerPush = mLastFramePointerPush;

		const size_t start = GetByteCode().size();
		EmitOpCode(offsetOpCode);
		EmitValue16(Value16(elementSize));
		if (offsetOpCode == OPCODE_PTROFFI)
		{
			RecordLoadFusionCandidate(mLastPointerOffset, start, elementSize);
		}

		if (isFramePointerBase)
		{
			mLastFramePointerIndex = framePointerPush;
			mLastFramePointerIndex.mEnd = GetByteCode().size();
			mLastFramePointerIndex.mElementSize = elementSize;
			mLastFramePointerIndex.mStackDelta = framePointerPush.mStackDelta + GetOpCodeStackDelta(offsetOpCode);
		}
	}
	else
	{
		EmitOpCode(offsetOpCode);
	}
}


GeneratorCore::ValueRef GeneratorCore::EmitPointerIncrementOperator(const Expression *expression, const Expression *operand, Fixedness fixedness, int sign)
{
	const TypeDescriptor &operandDescriptor = operand->GetTypeDescriptor();
	const int32_t pointerOffset = sign * int32_t(operandDescriptor.GetDereferencedType().GetSize(mPointerSize));
	uint32_t stackTop = mStackTop.GetTop();

	auto operandRef = mValueRef.Push();
	Traverse(operand);
	const int32_t frameOffset = operandRef.GetValue().mOffset;

	if (IsIncrementTarget(operandRef.GetValue()) &&
	    IsExactlyRepresentable<int8_t>(pointerOffset))
	{
		if (Is64BitPointer())
		{
			if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
			{
				EmitPushFramePointerIndirectValue64(frameOffset);
			}

			EmitIncrementInstruction(OPCODE_INCL, frameOffset, pointerOffset);

			if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
			{
				EmitPushFramePointerIndirectValue64(frameOffset);
			}
		}
		else
		{
			if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
			{
				EmitPushFramePointerIndirectValue32(frameOffset);
			}

			EmitIncrementInstruction(OPCODE_INCI, frameOffset, pointerOffset);

			if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
			{
				EmitPushFramePointerIndirectValue32(frameOffset);
			}
		}
	}
	else if (TryEmitIndirectIncrement(operandRef, operandDescriptor, pointerOffset, fixedness))
	{
		// The increment instruction performs the whole operation.
	}
	else if (operandRef.GetValue().mContext == ValueRef::CONTEXT_NATIVE_MEMBER)
	{
		{
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(operandRef.GetValue().GetThisPointerValueRef(), voidStar);
			EmitOpCode(OPCODE_DUP);
		}

		EmitCallNativeGetter(ValueRef(ValueRef::CONTEXT_STACK_VALUE), operandRef.GetValue().mNativeMember);

		if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitPointerAddConstant(int64_t(pointerOffset));

		if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitOpCode(OPCODE_SWAP);
		EmitOpCode(OPCODE_INVOKE);
		EmitQualifiedName(operandRef.GetValue().mNativeMember, BOND_NATIVE_SETTER_SUFFIX);
		mStackTop.SetTop(stackTop);
	}
	else
	{
		operandRef = EmitPrepareReadModifyWrite(operandRef, operandDescriptor, false);
		EmitPushValueRef(operandRef, operandDescriptor);

		if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
		{
			EmitKeepReadModifyWriteValue(operandRef);
		}

		EmitPointerAddConstant(int64_t(pointerOffset));

		if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
		{
			EmitKeepReadModifyWriteValue(operandRef);
		}

		EmitStoreReadModifyWrite(operandRef, operandDescriptor);
	}

	return ValueRef(GetEmitOptionalTemporaries() ?
		ValueRef::CONTEXT_STACK_VALUE :
		ValueRef::CONTEXT_NONE);
}


GeneratorCore::ValueRef GeneratorCore::EmitIncrementOperator(const Expression *expression, const Expression *operand, Fixedness fixedness, int sign)
{
	const TypeDescriptor &operandDescriptor = operand->GetTypeDescriptor();
	const TypeDescriptor intermediateDescriptor = PromoteType(operandDescriptor);
	uint32_t stackTop = mStackTop.GetTop();

	auto operandRef = mValueRef.Push();
	Traverse(operand);
	if (IsIncrementTarget(operandRef.GetValue()) &&
	    operandDescriptor.IsLeast32IntegerType())
	{
		if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
		{
			EmitPushValueRef(operandRef, operandDescriptor);
		}

		EmitIncrementInstruction(INC_OPCODES.GetOpCode(intermediateDescriptor), operandRef.GetValue().mOffset, sign);

		if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
		{
			EmitPushValueRef(operandRef, operandDescriptor);
		}
	}
	else if (TryEmitIndirectIncrement(operandRef, operandDescriptor, sign, fixedness))
	{
		// The increment instruction performs the whole operation.
	}
	else if (operandRef.GetValue().mContext == ValueRef::CONTEXT_NATIVE_MEMBER)
	{
		{
			const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
			EmitPushValueRef(operandRef.GetValue().GetThisPointerValueRef(), voidStar);
			EmitOpCode(OPCODE_DUP);
		}

		EmitCallNativeGetter(ValueRef(ValueRef::CONTEXT_STACK_VALUE), operandRef.GetValue().mNativeMember);

		if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitPushConstantUnit(sign, intermediateDescriptor);
		EmitOpCode(ADD_OPCODES.GetOpCode(intermediateDescriptor));
		EmitCast(intermediateDescriptor, operandDescriptor);

		if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
		{
			stackTop += GetOpCodeStackDelta(OPCODE_DUPINS);
			EmitOpCode(OPCODE_DUPINS);
		}

		EmitOpCode(OPCODE_SWAP);
		EmitOpCode(OPCODE_INVOKE);
		EmitQualifiedName(operandRef.GetValue().mNativeMember, BOND_NATIVE_SETTER_SUFFIX);
		mStackTop.SetTop(stackTop);
	}
	else
	{
		operandRef = EmitPrepareReadModifyWrite(operandRef, operandDescriptor, false);
		EmitPushValueRefAs(operandRef, operandDescriptor, intermediateDescriptor);

		if (GetEmitOptionalTemporaries() && (fixedness == POSTFIX))
		{
			EmitKeepReadModifyWriteValue(operandRef);
		}

		EmitPushConstantUnit(sign, intermediateDescriptor);
		EmitOpCode(ADD_OPCODES.GetOpCode(intermediateDescriptor));

		if (GetEmitOptionalTemporaries() && (fixedness == PREFIX))
		{
			EmitCast(intermediateDescriptor, operandDescriptor);
			EmitKeepReadModifyWriteValue(operandRef);
		}
		else
		{
			EmitCastWithoutNarrowing32(intermediateDescriptor, operandDescriptor);
		}
		EmitStoreReadModifyWrite(operandRef, operandDescriptor);
	}

	return ValueRef(GetEmitOptionalTemporaries() ?
		ValueRef::CONTEXT_STACK_VALUE :
		ValueRef::CONTEXT_NONE);
}


GeneratorCore::ValueRef GeneratorCore::EmitSignOperator(const UnaryExpression *unaryExpression)
{
	const UnaryExpression *unary = unaryExpression;
	const Expression *rhs = unaryExpression;
	const TypeDescriptor &resultDescriptor = unaryExpression->GetTypeDescriptor();
	bool negated = false;
	while (unary != nullptr)
	{
		const Token::TokenType op = unary->GetOperator()->GetTokenType();
		if (op == Token::OP_MINUS)
		{
			negated = !negated;
		}
		else if (op != Token::OP_PLUS)
		{
			break;
		}
		rhs = unary->GetRhs();
		unary = CastNode<UnaryExpression>(rhs);
	}

	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	EmitPushValueRefAs(rhRef, rhDescriptor, resultDescriptor);

	if (negated)
	{
		EmitOpCode(NEG_OPCODES.GetOpCode(resultDescriptor));
	}

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


GeneratorCore::ValueRef GeneratorCore::EmitNotOperator(const UnaryExpression *unaryExpression)
{
	const Expression *rhs = unaryExpression->GetRhs();
	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	auto rhRef = mValueRef.Push();
	const bool negated = TraverseCollapseNotOperators(rhs, GetTruthValueOnly());
	EmitPushValueRef(rhRef, rhDescriptor);

	if (GetCollapseNotOperators())
	{
		mExpressionIsNegated.SetTop(!negated);
	}
	else if (!negated)
	{
		EmitOpCode(OPCODE_NOT);
	}

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


GeneratorCore::ValueRef GeneratorCore::EmitBitwiseNotOperator(const UnaryExpression *unaryExpression)
{
	const UnaryExpression *unary = unaryExpression;
	const Expression *rhs = unaryExpression;
	const TypeDescriptor &resultDescriptor = unaryExpression->GetTypeDescriptor();
	bool negated = false;
	while (unary != nullptr)
	{
		const Token::TokenType op = unary->GetOperator()->GetTokenType();
		if (op == Token::OP_BIT_NOT)
		{
			negated = !negated;
		}
		else
		{
			break;
		}
		rhs = unary->GetRhs();
		unary = CastNode<UnaryExpression>(rhs);
	}

	const TypeDescriptor &rhDescriptor = rhs->GetTypeDescriptor();
	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	EmitPushValueRefAs(rhRef, rhDescriptor, resultDescriptor);

	if (negated)
	{
		EmitPushConstantUnit(-1, resultDescriptor);
		EmitOpCode(XOR_OPCODES.GetOpCode(resultDescriptor));
	}

	return ValueRef(ValueRef::CONTEXT_STACK_VALUE);
}


GeneratorCore::ValueRef GeneratorCore::EmitAddressOfOperator(const UnaryExpression *unaryExpression)
{
	const Expression *rhs = unaryExpression->GetRhs();
	auto rhRef = mValueRef.Push();
	TraverseOmitConstantFolding(rhs);
	// An array already evaluates to its address, which is also the value of a pointer to it.
	if (rhs->GetTypeDescriptor().IsArrayType())
	{
		return rhRef;
	}
	ValueRef valueRef = EmitAddressOfValueRef(rhRef);
	return valueRef;
}


void GeneratorCore::EmitPushAddressOfValueRef(const ValueRef &valueRef)
{
	const ValueRef destinationRef = EmitAddressOfValueRef(valueRef);
	const TypeDescriptor voidStar = TypeDescriptor::GetVoidPointerType();
	EmitPushValueRef(destinationRef, voidStar);
}


GeneratorCore::ValueRef GeneratorCore::EmitAddressOfValueRef(const ValueRef &valueRef)
{
	ValueRef outputRef = valueRef;
	switch (valueRef.mContext)
	{
		case ValueRef::CONTEXT_FP_INDIRECT:
			outputRef.mContext = ValueRef::CONTEXT_FP_OFFSET;
			break;

		case ValueRef::CONTEXT_ADDRESS_INDIRECT:
			outputRef.mContext = ValueRef::CONTEXT_STACK_VALUE;
			break;

		default:
			PushError(CompilerError::INTERNAL_ERROR);
			break;
	}
	return outputRef;
}


GeneratorCore::ValueRef GeneratorCore::EmitDereferenceOperator(const UnaryExpression *unaryExpression)
{
	const Expression *rhs = unaryExpression->GetRhs();
	auto rhRef = mValueRef.Push();
	Traverse(rhs);
	ValueRef valueRef = rhRef;
	if (!unaryExpression->GetTypeDescriptor().IsArrayType())
	{
		valueRef = EmitDereferenceValueRef(rhRef, &rhs->GetTypeDescriptor());
	}
	return valueRef;
}


GeneratorCore::ValueRef GeneratorCore::EmitDereferenceValueRef(const ValueRef &valueRef, const TypeDescriptor *typeDescriptor)
{
	ValueRef outputRef = valueRef;
	switch (valueRef.mContext)
	{
		case ValueRef::CONTEXT_FP_OFFSET:
			outputRef.mContext = ValueRef::CONTEXT_FP_INDIRECT;
			break;

		case ValueRef::CONTEXT_STACK_VALUE:
			outputRef.mContext = ValueRef::CONTEXT_ADDRESS_INDIRECT;
			break;

		case ValueRef::CONTEXT_FP_INDIRECT:
		case ValueRef::CONTEXT_ADDRESS_INDIRECT:
			EmitPushValueRef(valueRef, *typeDescriptor);
			outputRef = ValueRef(ValueRef::CONTEXT_ADDRESS_INDIRECT);
			break;

		default:
			PushError(CompilerError::INTERNAL_ERROR);
			break;
	}
	return outputRef;
}


void GeneratorCore::EmitArgumentList(const Expression *argList, const Parameter *paramList)
{
	if (argList != nullptr)
	{
		EmitArgumentList(NextNode(argList), NextNode(paramList));

		const TypeDescriptor &argDescriptor = argList->GetTypeDescriptor();
		const TypeDescriptor *paramDescriptor = paramList->GetTypeDescriptor();
		auto argRef = mValueRef.Push();
		Traverse(argList);
		EmitPushValueRefAs(argRef, argDescriptor, *paramDescriptor);
	}
}


void GeneratorCore::EmitJump(OpCode opCode, size_t toLabel)
{
	ByteCode &byteCode = GetByteCode();
	const size_t opCodePos = byteCode.size();
	EmitOpCode(opCode);
	byteCode.push_back(0);
	byteCode.push_back(0);
	GetFunction().mJumpList.push_back(JumpEntry(opCodePos, toLabel));
}


void GeneratorCore::TraverseLoopBody(const ParseNode *body, const IfStatement *tailBreak, size_t loopStartLabel)
{
	const IfStatement *outerTailBreak = mTailBreak;
	const size_t outerTailBreakLabel = mTailBreakLabel;
	mTailBreak = tailBreak;
	mTailBreakLabel = loopStartLabel;
	Traverse(body);
	mTailBreak = outerTailBreak;
	mTailBreakLabel = outerTailBreakLabel;
}


void GeneratorCore::EmitConditionalJump(const Expression *condition, bool jumpIfTrue, size_t toLabel)
{
	auto sourceTokenElement = mSourceToken.Push(GetSourceToken(condition));

	// '!', '&&' and '||' are compiled into branches, so that each operand is tested by its own
	// conditional branch. A constant operand is left to the generic path below.
	if (!condition->GetTypeAndValue().IsValueDefined())
	{
		const UnaryExpression *unaryExpression = CastNode<UnaryExpression>(condition);
		if ((unaryExpression != nullptr) && (unaryExpression->GetOperator()->GetTokenType() == Token::OP_LOGICAL_NOT))
		{
			EmitConditionalJump(unaryExpression->GetRhs(), !jumpIfTrue, toLabel);
			return;
		}

		const BinaryExpression *binaryExpression = CastNode<BinaryExpression>(condition);
		const Token::TokenType op = (binaryExpression != nullptr) ?
			binaryExpression->GetOperator()->GetTokenType() : Token::INVALID;
		if ((op == Token::OP_LOGICAL_AND) || (op == Token::OP_LOGICAL_OR))
		{
			// The lhs alone decides the result when it is false for '&&' or true for '||'.
			const bool lhsDecidingValue = (op == Token::OP_LOGICAL_OR);
			if (jumpIfTrue == lhsDecidingValue)
			{
				EmitConditionalJump(binaryExpression->GetLhs(), jumpIfTrue, toLabel);
				EmitConditionalJump(binaryExpression->GetRhs(), jumpIfTrue, toLabel);
			}
			else
			{
				const size_t skipLabel = CreateLabel();
				EmitConditionalJump(binaryExpression->GetLhs(), lhsDecidingValue, skipLabel);
				EmitConditionalJump(binaryExpression->GetRhs(), jumpIfTrue, toLabel);
				SetLabelValue(skipLabel, GetByteCode().size());
			}
			return;
		}
	}

	const TypeDescriptor &conditionDescriptor = condition->GetTypeDescriptor();
	auto conditionRef = mValueRef.Push();
	const Expression *outerBranchCondition = mBranchCondition;
	mBranchCondition = condition;
	const bool negated = TraverseCollapseNotOperators(condition, true);
	mBranchCondition = outerBranchCondition;
	EmitPushValueRef(conditionRef, conditionDescriptor);
	const bool branchIfNonZero = (jumpIfTrue != negated);

	// A comparison of a 64-bit value against zero left the value itself to test.
	if (condition == mLastWideTruthTest)
	{
		mLastWideTruthTest = nullptr;
		EmitJump(branchIfNonZero ? OPCODE_IFNZL : OPCODE_IFZL, toLabel);
		return;
	}

	// When the condition itself is an int comparison, its compare instruction was emitted last and
	// is replaced by a branch that compares and branches. Labels defined within the condition refer
	// to that instruction or to earlier ones, never to the position after it, and the operand stack
	// at the compare is the same as at the fused branch.
	ByteCode &byteCode = GetByteCode();
	const bool isFusable = (condition == mLastComparison) && (mLastComparisonPos + 1 == byteCode.size());
	const OpCode compareOpCode = isFusable ? OpCode(byteCode.back()) : OPCODE_NOP;
	const OpCode fusedOpCode = GetFusedBranchOpCode(compareOpCode, branchIfNonZero);
	if (fusedOpCode != NUM_OPCODES)
	{
		byteCode.pop_back();
		ApplyStackDelta(-GetOpCodeStackDelta(compareOpCode));
		mLastComparison = nullptr;
		EmitJump(fusedOpCode, toLabel);
	}
	else
	{
		EmitJump(branchIfNonZero ? OPCODE_IFNZI : OPCODE_IFZI, toLabel);
	}
}


void GeneratorCore::EmitBinaryOpCode(const Expression *expression, OpCode opCode)
{
	// Remember an int comparison, which a conditional branch that tests its result can absorb.
	if (GetFusedBranchOpCode(opCode, true) != NUM_OPCODES)
	{
		mLastComparison = expression;
		mLastComparisonPos = GetByteCode().size();
	}
	EmitOpCode(opCode);
}


void GeneratorCore::RecordLoadFusionCandidate(LoadFusionCandidate &candidate, size_t start, int32_t operand)
{
	// Remember the instruction emitted from start to the end of the bytecode.
	const ByteCode &byteCode = GetByteCode();
	candidate.mFunction = &GetFunction();
	candidate.mStart = start;
	candidate.mEnd = byteCode.size();
	candidate.mOperand = operand;
	candidate.mElementSize = 0;
	candidate.mOpCode = OpCode(byteCode[start]);
	candidate.mStackDelta = GetOpCodeStackDelta(candidate.mOpCode);
}


bool GeneratorCore::IsLoadFusionCandidateLast(const LoadFusionCandidate &candidate)
{
	// Labels never refer to a position after the candidate's start (see SetLabelValue).
	const ByteCode &byteCode = GetByteCode();
	return
		(candidate.mFunction == &GetFunction()) &&
		(candidate.mEnd == byteCode.size()) &&
		(candidate.mStart < candidate.mEnd) &&
		(OpCode(byteCode[candidate.mStart]) == candidate.mOpCode);
}


bool GeneratorCore::TakeLoadFusionCandidate(LoadFusionCandidate &candidate)
{
	// If the candidate instructions are the last ones emitted, remove them so that the caller can
	// emit a load or a store that does their work too. The operand stack at the removed instructions
	// is the same as at the fused instruction.
	const bool isFusable = IsLoadFusionCandidateLast(candidate);
	if (isFusable)
	{
		GetByteCode().resize(candidate.mStart);
		ApplyStackDelta(-candidate.mStackDelta);
	}
	candidate.mFunction = nullptr;
	return isFusable;
}


// Takes mLastFramePointerIndex (see TakeLoadFusionCandidate). Its ptroffi is mLastPointerOffset
// too, which can't be taken afterwards.
bool GeneratorCore::TakeFramePointerIndex()
{
	const bool isFusable = TakeLoadFusionCandidate(mLastFramePointerIndex);
	if (isFusable)
	{
		mLastPointerOffset.mFunction = nullptr;
	}
	return isFusable;
}


// Takes mLastPointerOffset (see TakeLoadFusionCandidate). An instruction that replaces its ptroffi
// has the same size, so mLastFramePointerIndex, which spans it, could otherwise still look valid.
bool GeneratorCore::TakePointerOffset()
{
	const bool isFusable = TakeLoadFusionCandidate(mLastPointerOffset);
	if (isFusable)
	{
		mLastFramePointerIndex.mFunction = nullptr;
	}
	return isFusable;
}


void GeneratorCore::EmitOpCodeWithOffset(OpCode opCode, int32_t offset)
{
	if (IsExactlyRepresentable<int16_t>(offset))
	{
		EmitOpCode(opCode);
		EmitValue16(Value16(offset));
	}
	else
	{
		// lea_fp is the only frame-offset instruction that can take a far offset. It is emitted as
		// an ext instruction whose table entry holds the 32-bit offset.
		BOND_ASSERT(opCode == OPCODE_LEA_FP);
		EmitExtInstruction(opCode, offset);
	}
}


void GeneratorCore::EmitOpCodeWithSize(OpCode opCode, uint32_t size)
{
	if (IsExactlyRepresentable<uint16_t>(size))
	{
		EmitOpCode(opCode);
		EmitValue16(Value16(uint16_t(size)));
	}
	else
	{
		// A size that doesn't fit in 16 bits is emitted as an ext instruction whose table entry holds
		// the 32-bit size.
		EmitExtInstruction(opCode, int32_t(size));
	}
}


void GeneratorCore::EmitExtInstruction(OpCode opCode, int32_t operand)
{
	RecordLine();
	GetByteCode().push_back(uint8_t(OPCODE_EXT));
	ApplyStackDelta(GetOpCodeStackDelta(opCode));
	EmitValue16(Value16(MapExtEntry(GetFunction(), opCode, operand)));
}


void GeneratorCore::EmitOpCode(OpCode opCode)
{
	RecordLine();
	GetByteCode().push_back(uint8_t(opCode));
	ApplyStackDelta(GetOpCodeStackDelta(opCode));
}


// Records the source line of the instruction about to be emitted, if it differs from that of the
// previous instruction.
void GeneratorCore::RecordLine()
{
	const Token *token = mSourceToken.GetTop();
	if (!mEmitDebugInfo || (token == nullptr) || (token->GetFileName() == nullptr))
	{
		return;
	}

	// Entries at or after this position describe instructions that have since been removed, to be fused
	// into this one (see TakeLoadFusionCandidate and EmitConditionalJump).
	LineTable &lineTable = GetFunction().mLineTable;
	const uint32_t codeOffset = uint32_t(GetByteCode().size());
	while (!lineTable.empty() && (lineTable.back().mCodeOffset >= codeOffset))
	{
		lineTable.pop_back();
	}

	const uint32_t line = uint32_t(token->GetStartPos().line);
	const char *fileName = token->GetFileName();
	if (lineTable.empty() || (lineTable.back().mLine != line) || (lineTable.back().mFileName != fileName))
	{
		lineTable.push_back(LineTableEntry(codeOffset, line, fileName));
	}
}


void GeneratorCore::EmitQualifiedName(const Symbol *symbol, const char *suffix)
{
	const uint16_t nameIndex = MapQualifiedName(symbol, suffix);
	EmitValue16(Value16(nameIndex));
}


void GeneratorCore::EmitValue16(Value16 value)
{
	ByteCode &byteCode = GetByteCode();
	byteCode.push_back(value.mBytes[0]);
	byteCode.push_back(value.mBytes[1]);
}


void GeneratorCore::EmitValue32At(Value32 value, size_t pos)
{
	ByteCode &byteCode = GetByteCode();
	byteCode[pos + 0] = value.mBytes[0];
	byteCode[pos + 1] = value.mBytes[1];
	byteCode[pos + 2] = value.mBytes[2];
	byteCode[pos + 3] = value.mBytes[3];
}

void GeneratorCore::EmitIndexedValue32(Value32 value)
{
	const uint16_t index = MapValue32(value);
	EmitValue16(Value16(index));
}


void GeneratorCore::EmitIndexedValue64(Value64 value)
{
	const uint16_t index = MapValue64(value);
	EmitValue16(Value16(index));
}


GeneratorCore::ValueRef::Context GeneratorCore::TransformContext(ValueRef::Context targetContext, const TypeDescriptor &typeDescriptor) const
{
	// Handles special cases for the outcome of the evaluation of an expression.
	// Normally an identifier in code refers to the value stored at the location represented
	// by the identifier, with the exception of arrays that evaluate to an address.
	ValueRef::Context context = targetContext;
	if (typeDescriptor.IsArrayType())
	{
		if (targetContext == ValueRef::CONTEXT_FP_INDIRECT)
		{
			context = ValueRef::CONTEXT_FP_OFFSET;
		}
		else if (targetContext == ValueRef::CONTEXT_ADDRESS_INDIRECT)
		{
			context = ValueRef::CONTEXT_STACK_VALUE;
		}
	}
	return context;
}


void GeneratorCore::ResolveJumps()
{
	for (CompiledFunction &compiledFunction: mFunctionList)
	{
		ByteCode &byteCode = compiledFunction.mByteCode;
		JumpList &jumpList = compiledFunction.mJumpList;
		const LabelList &labelList = compiledFunction.mLabelList;

		// Resolve jump targets.
		for (JumpEntry &jumpEntry: jumpList)
		{
			jumpEntry.mToPos = labelList[jumpEntry.mToLabel];
		}

		// Optimize jumps if the target is another jump instruction. Another pass is needed only if a
		// jump changed. Jumps can form cycles (e.g. 'for (;;);' compiles to a jump to itself), so a
		// jump that targets itself is left alone. Every rewrite preserves the program's behaviour on
		// its own, so the pass limit merely guarantees termination; stopping early is safe.
		bool requiresAnotherPass = true;
		for (size_t pass = 0; requiresAnotherPass && (pass <= jumpList.size()); ++pass)
		{
			requiresAnotherPass = false;
			for (JumpEntry &jumpEntry: jumpList)
			{
				const JumpEntry *targetEntry = FindJumpEntry(jumpList, jumpEntry.mToPos);
				if ((targetEntry != nullptr) && (targetEntry != &jumpEntry))
				{
					const size_t oldToPos = jumpEntry.mToPos;
					const uint8_t opCode = byteCode[jumpEntry.mOpCodePos];
					const uint8_t targetOpCode = byteCode[targetEntry->mOpCodePos];
					if (targetOpCode == OPCODE_GOTO)
					{
						jumpEntry.mToPos = targetEntry->mToPos;
					}
					else
					{
						// The fused compare-and-branch instructions (ifeqi, ...) pop both operands, so
						// they are threaded only through a goto, like ifzi and ifnzi. A brz that targets
						// one, as in 'if (z == (x && y))', must jump to it unchanged, since the fused
						// branch consumes the value that the brz leaves on the stack. The same holds for
						// ifzl and ifnzl, which test a 64-bit value; a brz never targets them anyway,
						// since the value that a brz leaves is a bool.
						switch (opCode)
						{
							case OPCODE_BRZ:
								switch (targetOpCode)
								{
									case OPCODE_BRZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										break;
									case OPCODE_NBRNZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_NBRNZ;
										break;
									case OPCODE_IFZI:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFZI;
										break;
									case OPCODE_BRNZ:
									case OPCODE_NBRZ:
									case OPCODE_IFNZI:
										jumpEntry.mToPos = targetEntry->mOpCodePos + 3;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFZI;
										break;
								}
								break;

							case OPCODE_BRNZ:
								switch (targetOpCode)
								{
									case OPCODE_BRNZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										break;
									case OPCODE_NBRZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_NBRZ;
										break;
									case OPCODE_IFNZI:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFNZI;
										break;
									case OPCODE_BRZ:
									case OPCODE_NBRNZ:
									case OPCODE_IFZI:
										jumpEntry.mToPos = targetEntry->mOpCodePos + 3;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFNZI;
										break;
								}
								break;

							case OPCODE_NBRZ:
								switch (targetOpCode)
								{
									case OPCODE_BRZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										break;
									case OPCODE_NBRNZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_BRNZ;
										break;
									case OPCODE_IFZI:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFNZI;
										break;
									case OPCODE_BRNZ:
									case OPCODE_NBRZ:
									case OPCODE_IFNZI:
										jumpEntry.mToPos = targetEntry->mOpCodePos + 3;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFNZI;
										break;
								}
								break;

							case OPCODE_NBRNZ:
								switch (targetOpCode)
								{
									case OPCODE_BRNZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										break;
									case OPCODE_NBRZ:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_BRZ;
										break;
									case OPCODE_IFNZI:
										jumpEntry.mToPos = targetEntry->mToPos;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFZI;
										break;
									case OPCODE_BRZ:
									case OPCODE_NBRNZ:
									case OPCODE_IFZI:
										jumpEntry.mToPos = targetEntry->mOpCodePos + 3;
										byteCode[jumpEntry.mOpCodePos] = OPCODE_IFZI;
										break;
								}
								break;
						}
					}

					if ((jumpEntry.mToPos != oldToPos) || (byteCode[jumpEntry.mOpCodePos] != opCode))
					{
						requiresAnotherPass = true;
					}
				}
			}
		}

		// Replace each goto whose target is a return instruction with a copy of that instruction. A
		// return doesn't depend on its position, and the operand stack at the goto is the same as at
		// its target. The unused bytes are filled with nops, which are never executed. The replaced
		// gotos are removed from the jump list, which stays sorted.
		size_t numJumps = 0;
		for (const JumpEntry &jumpEntry: jumpList)
		{
			const size_t opCodePos = jumpEntry.mOpCodePos;
			const size_t toPos = jumpEntry.mToPos;
			const uint8_t targetOpCode = (toPos < byteCode.size()) ? byteCode[toPos] : uint8_t(OPCODE_NOP);
			if ((byteCode[opCodePos] == OPCODE_GOTO) &&
			    ((targetOpCode == OPCODE_RETURN) ||
			     (targetOpCode == OPCODE_RETURN32) ||
			     (targetOpCode == OPCODE_RETURN64) ||
			     (targetOpCode == OPCODE_RETURNMEM)))
			{
				// RETURNMEM has a 2-byte operand, so it is the same size as the goto.
				const size_t returnSize = (targetOpCode == OPCODE_RETURNMEM) ? 3 : 1;
				for (size_t i = 0; i < 3; ++i)
				{
					byteCode[opCodePos + i] = (i < returnSize) ? byteCode[toPos + i] : uint8_t(OPCODE_NOP);
				}
			}
			else
			{
				jumpList[numJumps++] = jumpEntry;
			}
		}
		jumpList.resize(numJumps, JumpEntry(0, 0));
	}
}


const GeneratorCore::JumpEntry *GeneratorCore::FindJumpEntry(const JumpList &jumpList, size_t opCodePos) const
{
	auto opCodePosComparator = [](const GeneratorCore::JumpEntry &entry, size_t pos)
		{
			return entry.mOpCodePos < pos;
		};

	auto it = lower_bound(jumpList.begin(), jumpList.end(), opCodePos, opCodePosComparator);
	return ((it < jumpList.end()) && (it->mOpCodePos == opCodePos)) ? &(*it) : nullptr;
}


void GeneratorCore::WriteCbo()
{
	WriteValue32(Value32(CBO_MAGIC_NUMBER));
	WriteValue16(Value16(CBO_MAJOR_VERSION));
	WriteValue16(Value16(CBO_MINOR_VERSION));
	WriteValue16(Value16(EncodePointerSize(0, mPointerSize)));

	const uint16_t listIndex = MapString(BOND_LIST_BLOB_ID);
	const uint16_t functionIndex = (mFunctionList.empty() && mNativeMemberList.empty()) ?
		0 : MapString(BOND_FUNCTION_BLOB_ID);
	const uint16_t dataIndex = mDataList.empty() ? 0 : MapString(BOND_DATA_BLOB_ID);

	// The strings of the debug information come last, so that they don't change the string indices in
	// the bytecode.
	const uint16_t lineIndex = MapLineTableStrings();

	WriteConstantTable();

	// Write the list blob header, but skip the blob size and number of elements.
	const Stream::pos_t startPos = mStream.GetPosition();
	mStream.AddOffset(sizeof(Value32));
	WriteValue16(Value16(listIndex));
	const Stream::pos_t numListElementsPos = mStream.GetPosition();
	mStream.AddOffset(sizeof(Value32));

	uint32_t numListElements = WriteFunctionList(functionIndex, lineIndex);
	numListElements += WriteNativeMemberList(functionIndex);
	numListElements += WriteDataList(dataIndex);

	// Patch up the blob size and number of list elements.
	const Stream::pos_t endPos = mStream.GetPosition();
	mStream.SetPosition(startPos);
	WriteValue32(Value32(uint32_t(endPos - startPos)));
	mStream.SetPosition(numListElementsPos);
	WriteValue32(Value32(numListElements));
	mStream.SetPosition(endPos);
}


void GeneratorCore::WriteConstantTable()
{
	const Stream::pos_t startPos = mStream.GetPosition();

	// Skip the 4 bytes for the table size.
	mStream.AddOffset(sizeof(Value32));

	WriteValue16(Value16(uint16_t(mValue32List.size())));
	WriteValue16(Value16(uint16_t(mValue64List.size())));
	WriteValue16(Value16(uint16_t(mStringList.size())));
	WriteValue16(Value16(uint16_t(mQualifiedNameList.size())));

	for (const Value32 &value: mValue32List)
	{
		WriteValue32(value);
	}

	for (const Value64 &value: mValue64List)
	{
		WriteValue64(value);
	}

	for (const StringView &stringView: mStringList)
	{
		WriteString(stringView);
	}

	for (const QualifiedNameEntry &qualifiedName: mQualifiedNameList)
	{
		WriteQualifiedName(qualifiedName);
	}

	// Patch up the table size.
	const Stream::pos_t endPos = mStream.GetPosition();
	mStream.SetPosition(startPos);
	WriteValue32(Value32(uint32_t(endPos - startPos)));
	mStream.SetPosition(endPos);
}


uint32_t GeneratorCore::WriteFunctionList(uint16_t functionIndex, uint16_t lineIndex)
{
	uint32_t numFunctions = 0;

	for (CompiledFunction &compiledFunction: mFunctionList)
	{
		const FunctionDefinition *function = compiledFunction.mDefinition;
		const ByteCode &byteCode = compiledFunction.mByteCode;
		const bool isStaticInitializer = function == nullptr;

		// Skip empty static initializers.
		if (isStaticInitializer && byteCode.empty())
		{
			continue;
		}

		// Cache the blob start position and skip 4 bytes for the blob size.
		const Stream::pos_t blobStartPos = mStream.GetPosition();
		mStream.AddOffset(sizeof(Value32));

		WriteValue16(Value16(functionIndex));
		const Value16 nameIndex(compiledFunction.mNameIndex);
		WriteValue16(nameIndex);

		if (isStaticInitializer)
		{
			const TypeDescriptor voidTypeDescriptor = TypeDescriptor::GetVoidType();
			WriteSizeAndType(voidTypeDescriptor);
			WriteParamListSignature(nullptr, false);
		}
		else
		{
			WriteSizeAndType(*function->GetPrototype()->GetReturnType());
			WriteParamListSignature(function->GetPrototype()->GetParameterList(), function->GetScope() == SCOPE_STRUCT_MEMBER);
		}

		WriteValue32(Value32(compiledFunction.mArgSize));
		WriteValue32(Value32(compiledFunction.mPackedArgSize));
		WriteValue32(Value32(compiledFunction.mLocalSize));
		WriteValue32(Value32(compiledFunction.mStackSize));
		WriteValue32(Value32(compiledFunction.mFramePointerAlignment));

		// Cache the code start position and skip 4 bytes for the code size.
		const Stream::pos_t codeSizePos = mStream.GetPosition();
		mStream.AddOffset(sizeof(Value32));
		const Stream::pos_t codeStartPos = mStream.GetPosition();

		const JumpList &jumpList = compiledFunction.mJumpList;

		size_t byteCodeIndex = 0;
		for (const JumpEntry &jumpEntry: jumpList)
		{
			while (byteCodeIndex < jumpEntry.mOpCodePos)
			{
				mStream.Write(byteCode[byteCodeIndex++]);
			}

			uint8_t opCode = byteCode[byteCodeIndex++];
			const int32_t offset = int32_t(jumpEntry.mToPos) - int32_t(jumpEntry.GetFromPos());
			Value16 arg(offset);

			// A far branch becomes an ext instruction of the same size, whose table entry holds the
			// branch and its 32-bit offset, relative to the end of the ext instruction.
			if (!IsExactlyRepresentable<int16_t>(offset))
			{
				arg.mUShort = MapExtEntry(compiledFunction, OpCode(opCode), offset);
				opCode = uint8_t(OPCODE_EXT);
			}

			mStream.Write(opCode);
			WriteValue16(arg);
			byteCodeIndex += 2;
		}

		while (byteCodeIndex < byteCode.size())
		{
			mStream.Write(byteCode[byteCodeIndex++]);
		}

		// Patch up the code size.
		const Stream::pos_t codeEndPos = mStream.GetPosition();
		mStream.SetPosition(codeSizePos);
		WriteValue32(Value32(uint32_t(codeEndPos - codeStartPos)));
		mStream.SetPosition(codeEndPos);

		// The extended instruction table follows the code.
		const ExtTable &extTable = compiledFunction.mExtTable;
		WriteValue16(Value16(uint16_t(extTable.size())));
		for (const ExtTableEntry &entry: extTable)
		{
			WriteValue16(Value16(uint16_t(entry.mOpCode)));
			WriteValue32(Value32(entry.mOperand));
		}

		if (!compiledFunction.mLineTable.empty())
		{
			WriteLineTable(compiledFunction, lineIndex);
		}
		const Stream::pos_t endPos = mStream.GetPosition();

		// Patch up the blob size.
		mStream.SetPosition(blobStartPos);
		WriteValue32(Value32(uint32_t(endPos - blobStartPos)));
		mStream.SetPosition(endPos);

		++numFunctions;
	}

	return numFunctions;
}


void GeneratorCore::WriteLineTable(const CompiledFunction &compiledFunction, uint16_t lineIndex)
{
	const LineTable &lineTable = compiledFunction.mLineTable;
	BOND_ASSERT(lineTable.back().mCodeOffset < compiledFunction.mByteCode.size());

	const size_t blobSize = (2 * sizeof(Value32)) + sizeof(Value16) + (lineTable.size() * BOND_LINE_ENTRY_SIZE);
	WriteValue32(Value32(uint32_t(blobSize)));
	WriteValue16(Value16(lineIndex));
	WriteValue32(Value32(uint32_t(lineTable.size())));
	for (const LineTableEntry &entry: lineTable)
	{
		WriteValue32(Value32(entry.mCodeOffset));
		WriteValue32(Value32(entry.mLine));
		WriteValue16(Value16(uint16_t(0))); // Reserved for the column.
		WriteValue16(Value16(MapString(entry.mFileName)));
	}
}


uint32_t GeneratorCore::WriteNativeMemberList(uint16_t functionIndex)
{
	for (const NativeMemberEntry &entry: mNativeMemberList)
	{
		const TypeDescriptor &typeDescriptor = entry.mNativeMember->GetTypeAndValue()->GetTypeDescriptor();

		// Write the getter function.
		{
			// Cache the blob start position and skip 4 bytes for the blob size.
			const Stream::pos_t blobStartPos = mStream.GetPosition();
			mStream.AddOffset(sizeof(Value32));
			WriteValue16(Value16(functionIndex));
			WriteValue16(Value16(entry.mGetterNameIndex));
			WriteSizeAndType(typeDescriptor);
			WriteParamListSignature(nullptr, true);
			WriteValue32(Value32(BOND_SLOT_SIZE)); // Frame size
			WriteValue32(Value32(BOND_SLOT_SIZE)); // Packed frame size
			WriteValue32(Value32(0));              // Local size
			WriteValue32(Value32(0));              // Stack size
			WriteValue32(Value32(BOND_SLOT_SIZE)); // Frame pointer alignment
			WriteValue32(Value32(0));              // Code size
			WriteValue16(Value16(uint16_t(0)));    // Extended instruction count

			// Patch up the blob size.
			const Stream::pos_t endPos = mStream.GetPosition();
			mStream.SetPosition(blobStartPos);
			WriteValue32(Value32(uint32_t(endPos - blobStartPos)));
			mStream.SetPosition(endPos);
		}

		// Write the setter function.
		{
			const uint32_t alignment = max(typeDescriptor.GetAlignment(mPointerSize), uint32_t(BOND_SLOT_SIZE));
			const uint32_t offset = AlignUp(uint32_t(BOND_SLOT_SIZE) + typeDescriptor.GetSize(mPointerSize), alignment);
			const uint32_t packedOffset = uint32_t(BOND_SLOT_SIZE) + typeDescriptor.GetStackSize(mPointerSize);
			const TypeDescriptor voidDescriptor = TypeDescriptor::GetVoidType();
			const Parameter parameter(&typeDescriptor, -int32_t(offset));

			// Cache the blob start position and skip 4 bytes for the blob size.
			const Stream::pos_t blobStartPos = mStream.GetPosition();
			mStream.AddOffset(sizeof(Value32));
			WriteValue16(Value16(functionIndex));
			WriteValue16(Value16(entry.mSetterNameIndex));
			WriteSizeAndType(voidDescriptor);
			WriteParamListSignature(&parameter, true);
			WriteValue32(Value32(offset));         // Frame size
			WriteValue32(Value32(packedOffset));   // Packed frame size
			WriteValue32(Value32(0));              // Local size
			WriteValue32(Value32(0));              // Stack size
			WriteValue32(Value32(alignment));      // Frame pointer alignment
			WriteValue32(Value32(0));              // Code size
			WriteValue16(Value16(uint16_t(0)));    // Extended instruction count

			// Patch up the blob size.
			const Stream::pos_t endPos = mStream.GetPosition();
			mStream.SetPosition(blobStartPos);
			WriteValue32(Value32(uint32_t(endPos - blobStartPos)));
			mStream.SetPosition(endPos);
		}
	}

	return uint32_t(2 * mNativeMemberList.size());
}


uint32_t GeneratorCore::WriteDataList(uint16_t dataIndex)
{
	for (const DataEntry &entry: mDataList)
	{
		const TypeAndValue *typeAndValue = entry.mData->GetTypeAndValue();
		const TypeDescriptor &typeDescriptor = typeAndValue->GetTypeDescriptor();

		// Cache the blob start position and skip 4 bytes for the blob size.
		const Stream::pos_t blobStartPos = mStream.GetPosition();
		mStream.AddOffset(sizeof(Value32));

		WriteValue16(Value16(dataIndex));
		WriteValue16(Value16(entry.mNameIndex));
		WriteSizeAndType(typeDescriptor);

		Value32 payload(uint32_t(0));
		if (typeAndValue->IsValueDefined())
		{
			switch (typeDescriptor.GetSignatureType())
			{
				case SIG_BOOL:
					payload.mUInt = typeAndValue->GetBoolValue() ? uint32_t(1) : uint32_t(0);
					break;
				case SIG_CHAR:
				case SIG_SHORT:
				case SIG_INT:
					payload.mInt = typeAndValue->GetIntValue();
					break;
				case SIG_UCHAR:
				case SIG_USHORT:
				case SIG_UINT:
					payload.mUInt = typeAndValue->GetUIntValue();
					break;
				case SIG_FLOAT:
					payload.mFloat = typeAndValue->GetFloatValue();
					break;
				case SIG_LONG:
				case SIG_ULONG:
				case SIG_DOUBLE:
				{
					const Value64IndexMap::const_iterator index = mValue64IndexMap.find(Value64(typeAndValue->GetULongValue()));
					if (index != mValue64IndexMap.end())
					{
						payload.mUInt = uint32_t(index->second);
					}
					else
					{
						payload.mUInt = BOND_UINT_MAX;
					}
				}
				break;
				default:
					break;
			}
		}
		else
		{
			switch (typeDescriptor.GetSignatureType())
			{
				case SIG_LONG:
				case SIG_ULONG:
				case SIG_DOUBLE:
					payload.mUInt = BOND_UINT_MAX;
				break;
				case SIG_POINTER:
				case SIG_AGGREGATE:
					payload.mUInt = typeDescriptor.GetAlignment(mPointerSize);
					break;
				default:
					break;
			}
		}

		WriteValue32(payload);

		// Patch up the blob size.
		const Stream::pos_t endPos = mStream.GetPosition();
		mStream.SetPosition(blobStartPos);
		WriteValue32(Value32(uint32_t(endPos - blobStartPos)));
		mStream.SetPosition(endPos);
	}

	return uint32_t(mDataList.size());
}


void GeneratorCore::WriteQualifiedName(const QualifiedNameEntry &entry)
{
	// Cache the position for the number of elements and skip 2 bytes.
	const Stream::pos_t startPos = mStream.GetPosition();
	mStream.AddOffset(sizeof(Value16));

	WriteQualifiedNameIndices(entry.mSymbol);

	if (!entry.mSuffix.empty())
	{
			const uint16_t suffixIndex = MapString(entry.mSuffix);
			WriteValue16(Value16(suffixIndex));
	}

	// Patch up the number of elements.
	const Stream::pos_t endPos = mStream.GetPosition();
	mStream.SetPosition(startPos);
	WriteValue16(Value16(uint16_t((endPos - startPos - sizeof(Value16)) / sizeof(Value16))));
	mStream.SetPosition(endPos);
}


void GeneratorCore::WriteQualifiedNameIndices(const Symbol *symbol)
{
	if (symbol != nullptr)
	{
		WriteQualifiedNameIndices(symbol->GetParentSymbol());
		const Token *name = symbol->GetName();
		if (name != nullptr)
		{
			const uint16_t nameIndex = MapString(name->GetText());
			WriteValue16(Value16(nameIndex));
		}
	}
}


void GeneratorCore::WriteString(const StringView &stringView)
{
	const size_t length = stringView.length();
	const char *str = stringView.data();
	WriteValue16(Value16(uint16_t(length)));
	for (size_t i = 0; i < length; ++i)
	{
		mStream.Write(str[i]);
	}
}


void GeneratorCore::WriteSizeAndType(const TypeDescriptor &type)
{
	const uint32_t sizeAndType = EncodeSizeAndType(type.GetSize(mPointerSize), type.GetSignatureType());
	WriteValue32(Value32(sizeAndType));
}


void GeneratorCore::WriteParamListSignature(const Parameter *parameterList, bool includeThis)
{
	// Cache the position for the number of parameters and skip 2 bytes.
	const Stream::pos_t startPos = mStream.GetPosition();
	mStream.AddOffset(sizeof(Value16));

	if (includeThis)
	{
		const uint32_t sizeAndType = EncodeSizeAndType(GetPointerSizeInBytes(mPointerSize), SIG_POINTER);
		WriteValue32(Value32(-BOND_SLOT_SIZE));
		WriteValue32(Value32(sizeAndType));
	}

	while (parameterList != nullptr)
	{
		const TypeDescriptor *type = parameterList->GetTypeDescriptor();
		const int32_t offset = parameterList->GetOffset();
		const uint32_t sizeAndType = EncodeSizeAndType(type->GetSize(mPointerSize), type->GetSignatureType());
		WriteValue32(Value32(offset));
		WriteValue32(Value32(sizeAndType));
		parameterList = NextNode(parameterList);
	}

	// Patch up the number of parameters.
	const Stream::pos_t endPos = mStream.GetPosition();
	mStream.SetPosition(startPos);
	WriteValue16(Value16(uint16_t((endPos - startPos - sizeof(Value16)) / (2 * sizeof(Value32)))));
	mStream.SetPosition(endPos);
}


void GeneratorCore::WriteValue16(Value16 value)
{
	mStream.Write(value.mBytes[0]);
	mStream.Write(value.mBytes[1]);
}


void GeneratorCore::WriteValue32(Value32 value)
{
	mStream.Write(value.mBytes[0]);
	mStream.Write(value.mBytes[1]);
	mStream.Write(value.mBytes[2]);
	mStream.Write(value.mBytes[3]);
}


void GeneratorCore::WriteValue64(Value64 value)
{
	mStream.Write(value.mBytes[0]);
	mStream.Write(value.mBytes[1]);
	mStream.Write(value.mBytes[2]);
	mStream.Write(value.mBytes[3]);
	mStream.Write(value.mBytes[4]);
	mStream.Write(value.mBytes[5]);
	mStream.Write(value.mBytes[6]);
	mStream.Write(value.mBytes[7]);
}


void GeneratorCore::ApplyStackDelta(int32_t delta)
{
	CompiledFunction &function = GetFunction();
	uint32_t top = mStackTop.GetTop();

	// Check for stack underflow.
	if ((delta < 0) && (uint32_t(-delta) > top))
	{
		PushError(CompilerError::INTERNAL_ERROR);
	}

	const uint32_t stackTop = mStackTop.GetTop() + delta;
	mStackTop.SetTop(stackTop);
	function.mStackSize = max(function.mStackSize, stackTop);
}


int32_t GeneratorCore::AllocateLocal(const TypeDescriptor &typeDescriptor)
{
	CompiledFunction &function = GetFunction();
	const uint32_t alignment = max(typeDescriptor.GetAlignment(mPointerSize), uint32_t(BOND_SLOT_SIZE));
	const uint32_t size = typeDescriptor.GetSize(mPointerSize);
	const uint32_t offset = AlignUp(mLocalOffset.GetTop(), alignment);
	const uint32_t nextOffset = AlignUp(offset + size, uint32_t(BOND_SLOT_SIZE));
	mLocalOffset.SetTop(nextOffset);
	function.mLocalSize = max(function.mLocalSize, nextOffset);
	function.mFramePointerAlignment = max(function.mFramePointerAlignment, alignment);
	return int32_t(offset);
}


size_t GeneratorCore::CreateLabel()
{
	LabelList &labelList = GetFunction().mLabelList;
	size_t label = labelList.size();
	labelList.push_back(0);
	return label;
}


void GeneratorCore::SetLabelValue(size_t label, size_t value)
{
	GetFunction().mLabelList[label] = value;

	// A load can't absorb an instruction when a label refers to the load or to a position between
	// them.
	if (value > mLastFramePointerPush.mStart)
	{
		mLastFramePointerPush.mFunction = nullptr;
	}
	if (value > mLastPointerOffset.mStart)
	{
		mLastPointerOffset.mFunction = nullptr;
	}
	if (value > mLastFramePointerIndex.mStart)
	{
		mLastFramePointerIndex.mFunction = nullptr;
	}
}


uint16_t GeneratorCore::MapQualifiedName(const Symbol *symbol, const char *suffix)
{
	if (!IsExactlyRepresentable<uint16_t>(mQualifiedNameList.size()))
	{
		PushError(CompilerError::STRING_TABLE_OVERFLOW);
	}

	const uint16_t index = uint16_t(mQualifiedNameList.size());
	const StringView simpleSuffix(suffix);
	QualifiedNameEntry entry(symbol, simpleSuffix);
	auto insertResult = mQualifiedNameIndexMap.emplace(entry, index);
	if (insertResult.second)
	{
		mQualifiedNameList.push_back(entry);

		const Symbol *sym = symbol;
		while (sym != nullptr)
		{
			const Token *name = sym->GetName();
			if (name != nullptr)
			{
				MapString(name->GetText());
			}
			sym = sym->GetParentSymbol();
		}

		if (!simpleSuffix.empty())
		{
			MapString(simpleSuffix);
		}
	}

	return insertResult.first->second;
}


uint16_t GeneratorCore::MapString(const StringView &str)
{
	if (!IsExactlyRepresentable<uint16_t>(mStringList.size()))
	{
		PushError(CompilerError::STRING_TABLE_OVERFLOW);
	}
	if (!IsExactlyRepresentable<uint16_t>(str.length()))
	{
		PushError(CompilerError::STRING_OVERFLOW);
	}
	const uint16_t index = uint16_t(mStringList.size());
	auto insertResult = mStringIndexMap.emplace(str, index);
	if (insertResult.second)
	{
		mStringList.push_back(str);
	}
	return insertResult.first->second;
}


uint16_t GeneratorCore::MapValue32(const Value32 &value)
{
	if (!IsExactlyRepresentable<uint16_t>(mValue32List.size()))
	{
		PushError(CompilerError::VALUE32_TABLE_OVERFLOW);
	}
	const uint16_t index = uint16_t(mValue32List.size());
	auto insertResult = mValue32IndexMap.emplace(value, index);
	if (insertResult.second)
	{
		mValue32List.push_back(value);
	}
	return insertResult.first->second;
}


uint16_t GeneratorCore::MapValue64(const Value64 &value)
{
	if (!IsExactlyRepresentable<uint16_t>(mValue64List.size()))
	{
		PushError(CompilerError::VALUE64_TABLE_OVERFLOW);
	}
	const uint16_t index = uint16_t(mValue64List.size());
	auto insertResult = mValue64IndexMap.emplace(value, index);
	if (insertResult.second)
	{
		mValue64List.push_back(value);
	}
	return insertResult.first->second;
}


uint16_t GeneratorCore::MapExtEntry(CompiledFunction &compiledFunction, OpCode opCode, int32_t operand)
{
	BOND_ASSERT(IsExtOpCode(uint32_t(opCode)));
	ExtTable &extTable = compiledFunction.mExtTable;
	if (!IsExactlyRepresentable<uint16_t>(extTable.size()))
	{
		PushError(CompilerError::EXT_TABLE_OVERFLOW);
	}
	const uint64_t key = (uint64_t(opCode) << 32) | uint64_t(uint32_t(operand));
	const uint16_t index = uint16_t(extTable.size());
	auto insertResult = compiledFunction.mExtIndexMap.emplace(key, index);
	if (insertResult.second)
	{
		extTable.push_back(ExtTableEntry(opCode, operand));
	}
	return insertResult.first->second;
}


// Maps the strings needed to write the line number tables. Returns the index of the blob ID, or 0 if
// all of the tables are empty.
uint16_t GeneratorCore::MapLineTableStrings()
{
	uint16_t lineIndex = 0;
	for (const CompiledFunction &compiledFunction: mFunctionList)
	{
		const char *lastFileName = nullptr;
		for (const LineTableEntry &entry: compiledFunction.mLineTable)
		{
			if (entry.mFileName != lastFileName)
			{
				lineIndex = MapString(BOND_LINE_BLOB_ID);
				MapString(entry.mFileName);
				lastFileName = entry.mFileName;
			}
		}
	}
	return lineIndex;
}


// Returns the token that locates the given node, or the enclosing one if the node has none.
const Token *GeneratorCore::GetSourceToken(const ParseNode *parseNode) const
{
	const Token *token = (parseNode != nullptr) ? parseNode->GetContextToken() : nullptr;
	return (token != nullptr) ? token : mSourceToken.GetTop();
}


void GeneratorCore::AssertStackEmpty()
{
	if (mStackTop.GetTop() != 0)
	{
		PushError(CompilerError::INTERNAL_ERROR);
	}
}


void GeneratorCore::PushError(CompilerError::Type type)
{
	if (!mErrorBuffer.HasErrors())
	{
		mErrorBuffer.PushError(type);
	}
}

}
