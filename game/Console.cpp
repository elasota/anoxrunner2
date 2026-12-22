#include "Console.h"

#include "AsyncFileLoader.h"
#include "CIString.h"
#include "FileBlob.h"
#include "Keybind.h"
#include "Log.h"

#include <rkit/Core/Coroutine.h>
#include <rkit/Core/CoroThread.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/HashTable.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class ConsoleImpl final : public rkit::OpaqueImplementation<Console>
	{
	public:
		friend class Console;

		enum class ConsoleFuncType
		{
			kAsync,
			kSync,
			kStaticAsync,
			kStaticSync,
		};

		union FuncRef
		{
			Console::AsyncConsoleFunc_t m_async;
			Console::ConsoleFunc_t m_sync;
			Console::StaticAsyncConsoleFunc_t m_staticAsync;
			Console::StaticConsoleFunc_t m_staticSync;
		};

		struct RegisteredFunc
		{
			ConsoleFuncType m_type = ConsoleFuncType::kAsync;
			FuncRef m_funcRef;
			void *m_userdata;
		};

		ConsoleImpl();

		void RegisterFunction(CIString name, RegisteredFunc func);
		void AddCommandBatch(bool atStart, const rkit::ISpan<Console::CommandBatchItem> &args);
		rkit::VoidCoroutine RunPendingCommands(rkit::ICoroThread &thread);

	private:
		struct PendingAction
		{
			CIString m_name;
			size_t m_numArgs = 0;
		};

		struct ExecPlanBatchAction
		{
			rkit::ByteString m_cmd;
			size_t m_firstArg = 0;
			size_t m_numArgs = 0;
		};

		struct ExecPlan
		{
			rkit::Vector<ExecPlanBatchAction> m_actions;
			rkit::Vector<rkit::ByteString> m_args;
		};

		struct KeyBind
		{
			ExecPlan m_downExecPlan;
			ExecPlan m_upExecPlan;
		};

		static rkit::ByteStringView StaticStringViewFromStringListCB(const rkit::ByteString *userdata, size_t index);

		static ExecPlan CommandStringToPlan(rkit::Span<const uint8_t> text);
		static void AddCommandToExecPlan(ExecPlan &plan, rkit::Span<const uint8_t> line);
		void QueuePlan(bool atStart, const ExecPlan &plan);
		static rkit::Span<const uint8_t> ParseToken(rkit::Span<const uint8_t> &lineRef);

		rkit::VoidCoroutine ExecCommand(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args);
		void BindCommand(const rkit::ISpan<rkit::ByteStringView> &args);
		void UnbindCommand(const rkit::ISpan<rkit::ByteStringView> &args);
		void AliasCommand(const rkit::ISpan<rkit::ByteStringView> &args);

		static rkit::Optional<KeyCode> BindNameToKeyCode(rkit::ByteStringView name);

		rkit::Vector<PendingAction> m_pendingActions;
		rkit::Vector<rkit::ByteString> m_pendingArgs;

		rkit::HashMap<CIString, RegisteredFunc> m_funcs;
		rkit::HashMap<CIString, ExecPlan> m_aliases;
		rkit::StaticArray<KeyBind, static_cast<size_t>(KeyCode::kCount)> m_bindings;

		rkit::Vector<rkit::ByteString> m_currentDispatchArgs;
	};

	ConsoleImpl::ConsoleImpl()
	{
		Base().RegisterMemberFunction<ConsoleImpl, &ConsoleImpl::ExecCommand>(rkit::ByteStringView("exec"), *this);
		Base().RegisterMemberFunction<ConsoleImpl, &ConsoleImpl::BindCommand>(rkit::ByteStringView("bind"), *this);
		Base().RegisterMemberFunction<ConsoleImpl, &ConsoleImpl::UnbindCommand>(rkit::ByteStringView("unbind"), *this);
		Base().RegisterMemberFunction<ConsoleImpl, &ConsoleImpl::AliasCommand>(rkit::ByteStringView("alias"), *this);
	}

	void ConsoleImpl::RegisterFunction(CIString name, RegisteredFunc func)
	{
		m_funcs.Set(std::move(name), std::move(func));
	}

	void ConsoleImpl::AddCommandBatch(bool atStart, const rkit::ISpan<Console::CommandBatchItem> &args)
	{
		size_t numActionsToAdd = args.Count();
		size_t numArgsToAdd = 0;

		for (const Console::CommandBatchItem &item : args)
			numArgsToAdd += item.m_args.Count();

		size_t argInsertOffset = atStart ? m_pendingArgs.Count() : 0;
		size_t actionInsertOffset = atStart ? m_pendingActions.Count() : 0;

		m_pendingActions.Resize(m_pendingActions.Count() + numActionsToAdd);
		m_pendingArgs.Resize(m_pendingArgs.Count() + numArgsToAdd);

		if (!atStart)
		{
			if (numActionsToAdd > 0)
			{
				for (size_t i = numActionsToAdd; i < m_pendingActions.Count(); i++)
				{
					const size_t newLocation = m_pendingActions.Count() - (i - numActionsToAdd) - 1;
					m_pendingActions[newLocation] = std::move(m_pendingActions[newLocation - numActionsToAdd]);
				}
			}

			if (numArgsToAdd > 0)
			{
				for (size_t i = numArgsToAdd; i < m_pendingArgs.Count(); i++)
				{
					const size_t newLocation = m_pendingArgs.Count() - (i - numArgsToAdd) - 1;
					m_pendingArgs[newLocation] = std::move(m_pendingArgs[newLocation - numArgsToAdd]);
				}
			}
		}

		for (size_t i = 0; i < numActionsToAdd; i++)
		{
			Console::CommandBatchItem item = args[numActionsToAdd - 1 - i];

			PendingAction action;
			action.m_name = CIString(item.m_command);
			action.m_numArgs = item.m_args.Count();

			if (action.m_numArgs > 0)
			{
				for (rkit::ByteStringView arg : item.m_args)
					m_pendingArgs[argInsertOffset++] = arg;
			}

			m_pendingActions[actionInsertOffset++] = std::move(action);
		}
	}

	rkit::VoidCoroutine ConsoleImpl::RunPendingCommands(rkit::ICoroThread &thread)
	{
		while (m_pendingActions.Count() > 0)
		{
			PendingAction action = std::move(m_pendingActions.Last());

			m_currentDispatchArgs.Resize(action.m_numArgs);

			rkit::ProcessParallelSpans(
				m_currentDispatchArgs.ToSpan(),
				m_pendingArgs.ToSpan().SubSpan(m_pendingArgs.Count() - action.m_numArgs, action.m_numArgs),
				[](rkit::ByteString &stringDest, rkit::ByteString &stringSrc)
				{
					stringDest = std::move(stringSrc);
				});

			m_pendingArgs.ShrinkToSize(m_pendingArgs.Count() - action.m_numArgs);
			m_pendingActions.ShrinkToSize(m_pendingActions.Count() - 1);

			rkit::HashValue_t hash = rkit::Hasher<CIString>::ComputeHash(0, action.m_name);

			const rkit::HashMap<CIString, RegisteredFunc>::ConstIterator_t funcIt = m_funcs.FindPrehashed(hash, action.m_name);
			if (funcIt != m_funcs.end())
			{
				const RegisteredFunc &func = funcIt.Value();

				rkit::CallbackSpan<rkit::ByteStringView, const rkit::ByteString *>
					argsCBSpan(StaticStringViewFromStringListCB, m_currentDispatchArgs.GetBuffer(), m_currentDispatchArgs.Count());

				switch (func.m_type)
				{
				case ConsoleFuncType::kAsync:
					co_await func.m_funcRef.m_async(thread, func.m_userdata, argsCBSpan);
					break;
				case ConsoleFuncType::kSync:
					func.m_funcRef.m_sync(func.m_userdata, argsCBSpan);
					break;
				case ConsoleFuncType::kStaticAsync:
					co_await func.m_funcRef.m_staticAsync(thread, argsCBSpan);
					break;
				case ConsoleFuncType::kStaticSync:
					func.m_funcRef.m_staticSync(argsCBSpan);
					break;
				default:
					RKIT_ASSERT(false);
				}
			}
			else
			{
				const rkit::HashMap<CIString, ExecPlan>::ConstIterator_t aliasIt = m_aliases.FindPrehashed(hash, action.m_name);
				if (aliasIt != m_aliases.end())
					QueuePlan(true, aliasIt.Value());
				else
					LogErrorFmt(u8"Unknown command {}", action.m_name);
			}

			m_currentDispatchArgs.ShrinkToSize(0);
		}

		co_return;
	}

	ConsoleImpl::ExecPlan ConsoleImpl::CommandStringToPlan(rkit::Span<const uint8_t> text)
	{
		ConsoleImpl::ExecPlan plan;

		size_t cmdStart = 0;

		while (cmdStart < text.Count())
		{
			size_t cmdEnd = cmdStart;

			bool isInQuote = false;
			while (cmdEnd < text.Count())
			{
				uint8_t ch = text[cmdEnd];

				if (ch == '\n' || ch == '\r' || (ch == ';' && !isInQuote))
					break;

				if (ch == '\"')
					isInQuote = !isInQuote;

				cmdEnd++;
			}

			const rkit::Span<const uint8_t> singleCommandText = text.SubSpan(cmdStart, cmdEnd - cmdStart);
			AddCommandToExecPlan(plan, singleCommandText);

			// Start the next one
			cmdStart = cmdEnd;
			if (cmdStart < text.Count())
				cmdStart++;
		}

		return plan;
	}

	void ConsoleImpl::QueuePlan(bool atStart, const ExecPlan &plan)
	{
		rkit::CallbackSpan<Console::CommandBatchItem> batchSpan(
			[](void *userdata, size_t index) -> Console::CommandBatchItem
			{
				const ExecPlan *plan = static_cast<const ExecPlan *>(userdata);
				const ExecPlanBatchAction &action = plan->m_actions[index];

				Console::CommandBatchItem item;
				item.m_command = action.m_cmd;
				item.m_args = rkit::CallbackSpan<rkit::ByteStringView>(
					[](void *userdata, size_t index) -> rkit::ByteStringView
					{
						return static_cast<const rkit::ByteString *>(userdata)[index];
					},
					const_cast<rkit::ByteString *>(static_cast<const rkit::ByteString *>(plan->m_args.GetBuffer() + action.m_firstArg)),
					action.m_numArgs
				);

				return item;
			},
			const_cast<ExecPlan *>(&plan),
			plan.m_actions.Count()
			);

		AddCommandBatch(atStart, batchSpan);
	}

	rkit::ByteStringView ConsoleImpl::StaticStringViewFromStringListCB(const rkit::ByteString *userdata, size_t index)
	{
		return userdata[index];
	}

	rkit::VoidCoroutine ConsoleImpl::ExecCommand(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args)
	{
		if (args.Count() < 1)
		{
			LogError(u8"No parameters for 'exec'");
			co_return;
		}

		CIString completePath = rkit::ByteString("configs/") + args[0];

		AsyncFileLoader::FileBlobFuture_t fileFuture = AsyncFileLoader::GetInstance().LoadEntireFile(completePath);
		co_await thread.AwaitFuture(fileFuture);

		if (!fileFuture.HasResult())
		{
			LogErrorFmt(u8"Failed to load exec file {}", args[0]);
			co_return;
		}

		rkit::Span<const uint8_t> execContents = fileFuture.GetResult()->GetContents();

		const ExecPlan execPlan = CommandStringToPlan(execContents);
		QueuePlan(true, execPlan);
	}

	rkit::Optional<KeyCode> ConsoleImpl::BindNameToKeyCode(rkit::ByteStringView name)
	{
		AutoLowerStringView bindingName = AutoLowerStringView(name);
		if (bindingName.Length() == 0)
		{
			return rkit::Optional<KeyCode>();
		}

		rkit::Optional<KeyCode> keyCode;
		if (bindingName.Length() == 1)
			return static_cast<KeyCode>(bindingName[0]);
		else
		{
			for (const KeyCodeNameInfo &nameInfo : GetKeycodeNames())
			{
				if (bindingName == nameInfo.m_name)
					return nameInfo.m_keyCode;
			}
		}

		return rkit::Optional<KeyCode>();
	}

	void ConsoleImpl::BindCommand(const rkit::ISpan<rkit::ByteStringView> &args)
	{
		if (args.Count() < 2)
		{
			LogError(u8"'bind' requires 2 arguments");
			return;
		}

		rkit::Optional<KeyCode> keyCode = BindNameToKeyCode(args[0]);

		if (!keyCode.IsSet())
		{
			LogErrorFmt(u8"Unknown binding '{}'", args[0]);
			return;
		}

		KeyBind &bind = m_bindings[static_cast<size_t>(keyCode.Get())];

		rkit::ByteStringView bindText = args[1];
		if (bindText.Length() == 0)
		{
			bind.m_downExecPlan = ExecPlan();
			bind.m_upExecPlan = ExecPlan();
		}
		else if (bindText[0] == '+')
		{
			rkit::ByteString upText = rkit::ByteString("-") + bindText.SubString(1);
			bind.m_upExecPlan = CommandStringToPlan(upText.ToSpan());
			bind.m_downExecPlan = CommandStringToPlan(bindText.ToSpan());
		}
		else
		{
			bind.m_upExecPlan = ExecPlan();
			bind.m_downExecPlan = CommandStringToPlan(bindText.ToSpan());
		}
	}

	void ConsoleImpl::UnbindCommand(const rkit::ISpan<rkit::ByteStringView> &args)
	{
		if (args.Count() < 1)
		{
			LogError(u8"'unbind' requires 1 argument");
			return;
		}

		rkit::Optional<KeyCode> keyCode = BindNameToKeyCode(args[0]);

		if (!keyCode.IsSet())
		{
			LogErrorFmt(u8"Unknown binding '{}'", args[0]);
			return;
		}

		m_bindings[static_cast<size_t>(keyCode.Get())] = KeyBind();
	}

	void ConsoleImpl::AliasCommand(const rkit::ISpan<rkit::ByteStringView> &args)
	{
		if (args.Count() < 2)
		{
			LogError(u8"'bind' requires 2 arguments");
			return;
		}

		m_aliases.Set(CIString(args[0]), CommandStringToPlan(args[1].ToSpan()));
	}

	void ConsoleImpl::AddCommandToExecPlan(ExecPlan &plan, rkit::Span<const uint8_t> line)
	{
		ExecPlanBatchAction action;

		action.m_firstArg = plan.m_args.Count();
		for (;;)
		{
			rkit::Span<const uint8_t> token = ParseToken(line);

			if (!token.Count())
				break;

			rkit::ByteString tokenStr = rkit::ByteString(rkit::ByteStringView(token));

			if (action.m_cmd.Length() == 0)
				action.m_cmd = std::move(tokenStr);
			else
			{
				plan.m_args.Append(std::move(tokenStr));
				action.m_numArgs++;
			}
		}

		if (action.m_cmd.Length() > 0)
			plan.m_actions.Append(std::move(action));
	}

	rkit::Span<const uint8_t> ConsoleImpl::ParseToken(rkit::Span<const uint8_t> &lineRef)
	{
		rkit::Span<const uint8_t> line = lineRef;

		size_t whitespaceEnd = 0;

		while (whitespaceEnd < line.Count())
		{
			uint8_t ch = line[whitespaceEnd];
			if (ch == '/' && (line.Count() - whitespaceEnd >= 2) && line[whitespaceEnd + 1] == '/')
			{
				// Skip comment
				whitespaceEnd += 2;

				while (whitespaceEnd < line.Count())
				{
					ch = line[whitespaceEnd++];
					if (ch == '\n' || ch == '\r')
						break;
				}
			}
			else if (ch <= ' ')
				whitespaceEnd++;
			else
				break;
		}

		line = line.SubSpan(whitespaceEnd);

		if (line.Count() == 0)
		{
			lineRef = rkit::Span<const uint8_t>();
			return rkit::Span<const uint8_t>();
		}

		if (line[0] == '\"')
		{
			// Quoted string
			size_t strStart = 1;
			size_t strEnd = strStart;
			size_t afterStr = line.Count();

			for (;;)
			{
				if (strEnd == line.Count())
					break;

				if (line[strEnd] == '\"')
				{
					afterStr = strEnd + 1;
					break;
				}

				strEnd++;
			}

			rkit::Span<const uint8_t> result = line.SubSpan(strStart, strEnd - strStart);
			lineRef = line.SubSpan(afterStr);
			return result;
		}

		size_t tokenEnd = 0;
		while (tokenEnd < line.Count())
		{
			if (line[tokenEnd] <= ' ')
				break;

			tokenEnd++;
		}

		rkit::Span<const uint8_t> result = line.SubSpan(0, tokenEnd);
		lineRef = line.SubSpan(tokenEnd);
		return result;
	}

	void Console::RegisterFunction(CIString name, ConsoleFunc_t func, void *userdata)
	{
		ConsoleImpl::RegisteredFunc registeredFunc = {};
		registeredFunc.m_funcRef.m_sync = func;
		registeredFunc.m_userdata = userdata;
		registeredFunc.m_type = ConsoleImpl::ConsoleFuncType::kSync;

		Impl().RegisterFunction(std::move(name), registeredFunc);
	}

	void Console::RegisterFunction(CIString name, StaticConsoleFunc_t func)
	{
		ConsoleImpl::RegisteredFunc registeredFunc = {};
		registeredFunc.m_funcRef.m_staticSync = func;
		registeredFunc.m_type = ConsoleImpl::ConsoleFuncType::kStaticSync;

		Impl().RegisterFunction(std::move(name), registeredFunc);
	}

	void Console::RegisterFunction(CIString name, AsyncConsoleFunc_t func, void *userdata)
	{
		ConsoleImpl::RegisteredFunc registeredFunc = {};
		registeredFunc.m_funcRef.m_async = func;
		registeredFunc.m_userdata = userdata;
		registeredFunc.m_type = ConsoleImpl::ConsoleFuncType::kAsync;

		Impl().RegisterFunction(std::move(name), registeredFunc);
	}

	void Console::RegisterFunction(CIString name, StaticAsyncConsoleFunc_t func)
	{
		ConsoleImpl::RegisteredFunc registeredFunc = {};
		registeredFunc.m_funcRef.m_staticAsync = func;
		registeredFunc.m_type = ConsoleImpl::ConsoleFuncType::kStaticAsync;

		Impl().RegisterFunction(std::move(name), registeredFunc);
	}

	void Console::AddCommandBatch(bool atStart, const rkit::ISpan<CommandBatchItem> &items)
	{
		Impl().AddCommandBatch(atStart, items);
	}

	void Console::AddCommandBatch(bool atStart, const rkit::Span<const CommandBatchItem> &items)
	{
		AddCommandBatch(atStart, items.ToValueISpan());
	}

	void Console::AddCommand(bool atStart, rkit::ByteStringView command)
	{
		AddCommand(atStart, command, rkit::Span<const rkit::ByteStringView>());
	}

	void Console::AddCommand(bool atStart, rkit::ByteStringView command, rkit::Span<const rkit::ByteStringView> args)
	{
		CommandBatchItem batchItem;
		batchItem.m_command = command;
		batchItem.m_args = rkit::CallbackSpan<rkit::ByteStringView>(
			[](void *userdata, size_t index)
			{
				return (*static_cast<rkit::Span<const rkit::ByteStringView> *>(userdata))[index];
			},
			const_cast<void *>(static_cast<const void *>(&args)),
			args.Count()
		);

		AddCommandBatch(atStart, rkit::Span<const CommandBatchItem>(&batchItem, 1));
	}

	void Console::AddCommand(bool atStart, rkit::ByteStringView command, const rkit::ISpan<rkit::ByteStringView> &args)
	{
		CommandBatchItem batchItem;
		batchItem.m_command = command;
		batchItem.m_args = rkit::CallbackSpan<rkit::ByteStringView>(
			[](void *userdata, size_t index)
			{
				return (*static_cast<const rkit::ISpan<rkit::ByteStringView> *>(userdata))[index];
			},
			const_cast<void *>(static_cast<const void *>(&args)),
			args.Count()
		);

		AddCommandBatch(atStart, rkit::Span<const CommandBatchItem>(&batchItem, 1).ToValueISpan());
	}

	rkit::VoidCoroutine Console::RunPendingCommands(rkit::ICoroThread &thread)
	{
		return Impl().RunPendingCommands(thread);
	}

	rkit::UniquePtr<Console> Console::Create()
	{
		rkit::UniquePtr<Console> console = rkit::New<Console>();
		return console;
	}

	void RunPendingCommands();
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::ConsoleImpl)
