#include "bond/compiler/compilererror.h"
#include "bond/compiler/token.h"
#include "bond/io/outputstream.h"
#include "bond/tools/prettyprinter.h"

namespace Bond
{

const char *CompilerError::GetFormat() const
{
	return GetFormat(mType);
}


const char *CompilerError::GetFormat(Type type)
{
	static const char *const ERROR_FORMATS[] =
	{
#define BOND_COMPILER_ERROR(type, format) format,
		BOND_COMPILER_ERROR_LIST
#undef BOND_COMPILER_ERROR
	};

	return ERROR_FORMATS[type];
}


const char *CompilerError::GetErrorName() const
{
	return GetErrorName(mType);
}


const char *CompilerError::GetErrorName(Type type)
{
	static const char *const ERROR_NAMES[] =
	{
#define BOND_COMPILER_ERROR(type, format) #type,
		BOND_COMPILER_ERROR_LIST
#undef BOND_COMPILER_ERROR
	};

	return ERROR_NAMES[type];
}


void CompilerError::Print(OutputStream &stream) const
{
	const char *format = GetFormat();

	if (mContext != nullptr)
	{
		const char *fileName = mContext->GetFileName();
		const Bond::StreamPos &pos = mContext->GetStartPos();
		stream.Print("%s(%" BOND_PRIu32 ",%" BOND_PRIu32 "): ", fileName, uint32_t(pos.line), uint32_t(pos.column));
	}

	// VS Code's $msCompile problem matcher requires the space before the colon. It only accepts a code
	// between them if the code ends in a digit, so the error's name follows the message instead.
	stream.Print("%s : ", (mSeverity == DIAGNOSTIC_WARNING) ? "warning" : "error");

	enum State
	{
		STATE_NORMAL,
		STATE_PERCENT,
	};
	State state = STATE_NORMAL;

	intptr_t arg = 0;

	while (*format != '\0')
	{
		if (state == STATE_NORMAL)
		{
			if (*format == '%')
			{
				state = STATE_PERCENT;
				arg = mArg0;
			}
			else
			{
				stream.Print("%c", *format);
			}
		}
		else
		{
			switch (*format)
			{
				case '0':
				{
					arg = mArg0;
				}
				break;

				case '1':
				{
					arg = mArg1;
				}
				break;

				case 'c':
				{
					PrintTo(mContext->GetText(), stream);
					state = STATE_NORMAL;
				}
				break;

				case 'd':
				{
					stream.Print("%" BOND_PRId32, int32_t(arg));
					state = STATE_NORMAL;
				}
				break;

				case 'f':
				{
					const Token *token = reinterpret_cast<const Token *>(arg);
					const char *fileName = token->GetFileName();
					stream.Print("%s", fileName);
					state = STATE_NORMAL;
				}
				break;

				case 'l':
				{
					const Token *token = reinterpret_cast<const Token *>(arg);
					const Bond::StreamPos &argPos = token->GetStartPos();
					stream.Print("%" BOND_PRIu32, uint32_t(argPos.line));
					state = STATE_NORMAL;
				}
				break;

				case 'n':
				{
					const ParseNode *node = reinterpret_cast<const ParseNode *>(arg);
					PrettyPrinter printer;
					printer.Print(node, stream, PrettyPrinter::VERBOSITY_NORMAL, PrettyPrinter::CONSTANT_FOLDING_ON);
					state = STATE_NORMAL;
				}
				break;

				case 's':
				{
					const char *str = reinterpret_cast<const char *>(arg);
					stream.Print("%s", str);
					state = STATE_NORMAL;
				}
				break;

				case 't':
				{
					const Token *token = reinterpret_cast<const Token *>(arg);
					PrintTo(token->GetText(), stream);
					state = STATE_NORMAL;
				}
				break;

				case 'u':
				{
					// A Unicode code point.
					stream.Print("U+%04" BOND_PRIX32, uint32_t(arg));
					state = STATE_NORMAL;
				}
				break;

				default:
				{
					stream.Print("%%%c", *format);
					state = STATE_NORMAL;
				}
				break;
			}
		}

		++format;
	}

	stream.Print(" [%s]", GetErrorName());
}


CompilerErrorBuffer::CompilerErrorBuffer():
	mWarningsAsErrors(false)
{
	Reset();
}


void CompilerErrorBuffer::Reset()
{
	mNumEntries = 0;
	mNumErrors = 0;
	mNumWarnings = 0;
	for (size_t i = 0; i < MAX_ENTRIES; ++i)
	{
		mEntries[i] = CompilerError();
	}
}


void CompilerErrorBuffer::PushError(CompilerError::Type type, const Token *context, const void *arg0, const void *arg1)
{
	Push(CompilerError(type, CompilerError::DIAGNOSTIC_ERROR, context, reinterpret_cast<intptr_t>(arg0), reinterpret_cast<intptr_t>(arg1)));
}


void CompilerErrorBuffer::PushErrorInt(CompilerError::Type type, const Token *context, intptr_t arg0, intptr_t arg1)
{
	Push(CompilerError(type, CompilerError::DIAGNOSTIC_ERROR, context, arg0, arg1));
}


void CompilerErrorBuffer::PushWarning(CompilerError::Type type, const Token *context, const void *arg0, const void *arg1)
{
	Push(CompilerError(type, CompilerError::DIAGNOSTIC_WARNING, context, reinterpret_cast<intptr_t>(arg0), reinterpret_cast<intptr_t>(arg1)));
}


CompilerErrorBuffer::Checkpoint CompilerErrorBuffer::SaveCheckpoint() const
{
	Checkpoint checkpoint;
	checkpoint.mNumEntries = mNumEntries;
	checkpoint.mNumErrors = mNumErrors;
	checkpoint.mNumWarnings = mNumWarnings;
	return checkpoint;
}


void CompilerErrorBuffer::RestoreCheckpoint(const Checkpoint &checkpoint)
{
	mNumEntries = checkpoint.mNumEntries;
	mNumErrors = checkpoint.mNumErrors;
	mNumWarnings = checkpoint.mNumWarnings;
}


void CompilerErrorBuffer::Append(const CompilerErrorBuffer &other)
{
	size_t numDroppedErrors = other.mNumErrors;
	size_t numDroppedWarnings = other.mNumWarnings;

	for (size_t i = 0; i < other.mNumEntries; ++i)
	{
		const CompilerError &entry = other.mEntries[i];
		if (entry.GetSeverity() == CompilerError::DIAGNOSTIC_WARNING)
		{
			--numDroppedWarnings;
		}
		else
		{
			--numDroppedErrors;
		}
		Push(entry);
	}

	mNumErrors += numDroppedErrors;
	if (mWarningsAsErrors)
	{
		mNumErrors += numDroppedWarnings;
	}
	else
	{
		mNumWarnings += numDroppedWarnings;
	}
}


void CompilerErrorBuffer::Print(OutputStream &stream) const
{
	for (size_t i = 0; i < mNumEntries; ++i)
	{
		mEntries[i].Print(stream);
		stream.Print("\n");
	}

	const size_t numDropped = GetNumDropped();
	if (numDropped > 0)
	{
		stream.Print("%" BOND_PRIu32 " more diagnostic%s not shown.\n", uint32_t(numDropped), (numDropped == 1) ? " was" : "s were");
	}
}


void CompilerErrorBuffer::Push(const CompilerError &entry)
{
	const bool isWarning = (entry.GetSeverity() == CompilerError::DIAGNOSTIC_WARNING) && !mWarningsAsErrors;

	if (mNumEntries < MAX_ENTRIES)
	{
		mEntries[mNumEntries] = entry;
		mEntries[mNumEntries].SetSeverity(isWarning ? CompilerError::DIAGNOSTIC_WARNING : CompilerError::DIAGNOSTIC_ERROR);
		++mNumEntries;
	}

	if (isWarning)
	{
		++mNumWarnings;
	}
	else
	{
		++mNumErrors;
	}
}

}
