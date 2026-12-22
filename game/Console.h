#pragma once

#include <rkit/Core/Opaque.h>
#include <rkit/Core/StringView.h>

#include "SingletonManager.h"

namespace rgame
{
}

namespace rgame
{
	class CIString;
	class ConsoleImpl;

	class Console final : public rkit::Opaque<ConsoleImpl>, public RegisteredSingleton<Console>
	{
	public:
		typedef rkit::VoidCoroutine (*AsyncConsoleFunc_t)(rkit::ICoroThread &thread, void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*ConsoleFunc_t)(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef rkit::VoidCoroutine(*StaticAsyncConsoleFunc_t)(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*StaticConsoleFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);

		struct CommandBatchItem
		{
			rkit::ByteStringView m_command;
			rkit::CallbackSpan<rkit::ByteStringView> m_args;
		};

		void RegisterFunction(CIString name, ConsoleFunc_t func, void *userdata);
		void RegisterFunction(CIString name, StaticConsoleFunc_t func);
		void RegisterFunction(CIString name, AsyncConsoleFunc_t func, void *userdata);
		void RegisterFunction(CIString name, StaticAsyncConsoleFunc_t func);

		void RegisterFunction(rkit::ByteStringView name, ConsoleFunc_t func, void *userdata);
		void RegisterFunction(rkit::ByteStringView name, StaticConsoleFunc_t func);
		void RegisterFunction(rkit::ByteStringView name, AsyncConsoleFunc_t func, void *userdata);
		void RegisterFunction(rkit::ByteStringView name, StaticAsyncConsoleFunc_t func);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(CIString name, TClass& instance);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(rkit::ByteStringView, TClass &instance);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(CIString name, const TClass &instance);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(rkit::ByteStringView, const TClass &instance);

		void AddCommandBatch(bool atStart, const rkit::ISpan<CommandBatchItem> &items);
		void AddCommandBatch(bool atStart, const rkit::Span<const CommandBatchItem> &items);

		void AddCommand(bool atStart, rkit::ByteStringView command);
		void AddCommand(bool atStart, rkit::ByteStringView command, rkit::Span<const rkit::ByteStringView> args);
		void AddCommand(bool atStart, rkit::ByteStringView command, const rkit::ISpan<rkit::ByteStringView> &args);

		template<class... TArgs>
		void AddCommandAndArgs(bool atStart, rkit::ByteStringView command, const TArgs &... args);

		rkit::VoidCoroutine RunPendingCommands(rkit::ICoroThread &thread);

		static rkit::UniquePtr<Console> Create();

	private:
		template<class TClass, auto TMemberFunc>
		static rkit::VoidCoroutine AsyncMemberFuncThunk(rkit::ICoroThread &thread, void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);

		template<class TClass, auto TMemberFunc>
		static void MemberFuncThunk(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
	};
}

#include <rkit/Core/Coroutine.h>
#include "CIString.h"

namespace rgame
{
	inline void Console::RegisterFunction(rkit::ByteStringView name, ConsoleFunc_t func, void *userdata)
	{
		RegisterFunction(CIString(name), func, userdata);
	}

	inline void Console::RegisterFunction(rkit::ByteStringView name, StaticConsoleFunc_t func)
	{
		RegisterFunction(CIString(name), func);
	}

	inline void Console::RegisterFunction(rkit::ByteStringView name, AsyncConsoleFunc_t func, void *userdata)
	{
		RegisterFunction(CIString(name), func, userdata);
	}

	inline void Console::RegisterFunction(rkit::ByteStringView name, StaticAsyncConsoleFunc_t func)
	{
		RegisterFunction(CIString(name), func);
	}

	template<class TClass, auto TMemberFunc>
	void Console::RegisterMemberFunction(rkit::ByteStringView name, TClass &instance)
	{
		RegisterMemberFunction<TClass, TMemberFunc>(CIString(name), instance);
	}

	template<class TClass, auto TMemberFunc>
	void Console::RegisterMemberFunction(CIString name, TClass& instance)
	{
		using MemberFuncType_t = decltype(TMemberFunc);

		typedef rkit::VoidCoroutine(TClass:: *AsyncMemberFunc_t)(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef rkit::VoidCoroutine(TClass:: *const ConstAsyncMemberFunc_t)(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (TClass:: *MemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (TClass:: *const ConstMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);

		if constexpr (std::is_same_v<MemberFuncType_t, AsyncMemberFunc_t>
			|| std::is_same_v<MemberFuncType_t, ConstAsyncMemberFunc_t>)
		{
			AsyncConsoleFunc_t consoleFunc = AsyncMemberFuncThunk<TClass, TMemberFunc>;
			RegisterFunction(std::move(name), consoleFunc, static_cast<void *>(&instance));
		}
		else if constexpr (std::is_same_v<MemberFuncType_t, MemberFunc_t>
			|| std::is_same_v<MemberFuncType_t, ConstMemberFunc_t>)
		{
			ConsoleFunc_t consoleFunc = MemberFuncThunk<TClass, TMemberFunc>;
			RegisterFunction(std::move(name), consoleFunc, static_cast<void *>(&instance));
		}
		else
		{
			static_assert(false, "Invalid member func parameter");
		}
	}

	template<class TClass, auto TMemberFunc>
	void Console::RegisterMemberFunction(rkit::ByteStringView name, const TClass &instance)
	{
		RegisterMemberFunction<TClass, TMemberFunc>(CIString(name), instance);
	}

	template<class TClass, auto TMemberFunc>
	void Console::RegisterMemberFunction(CIString name, const TClass &instance)
	{
		using MemberFuncType_t = decltype(TMemberFunc);

		typedef rkit::VoidCoroutine(TClass:: *const ConstAsyncMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*TClass:: *const ConstMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);

		if constexpr (std::is_same_v<MemberFuncType_t, ConstAsyncMemberFunc_t>)
			RegisterFunction(std::move(name), AsyncMemberFuncThunk<TClass, TMemberFunc>, const_cast<TClass *>(&instance));
		else if constexpr (std::is_same_v<MemberFuncType_t, ConstMemberFunc_t>)
			RegisterFunction(std::move(name), AsyncMemberFuncThunk<TClass, TMemberFunc>, const_cast<TClass *>(&instance));
		else
			static_assert(false, "Invalid member func parameter");
	}

	template<class... TArgs>
	void Console::AddCommandAndArgs(bool atStart, rkit::ByteStringView command, const TArgs &... args)
	{
		const rkit::ByteStringView argsArray[] =
		{
			args...
		};

		AddCommand(atStart, command, rkit::Span<const rkit::ByteStringView>(argsArray));
	}

	template<class TClass, auto TMemberFunc>
	rkit::VoidCoroutine Console::AsyncMemberFuncThunk(rkit::ICoroThread &thread, void *userdata, const rkit::ISpan<rkit::ByteStringView> &args)
	{
		TClass *instance = static_cast<TClass *>(userdata);
		return (instance->*TMemberFunc)(thread, args);
	}

	template<class TClass, auto TMemberFunc>
	void Console::MemberFuncThunk(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args)
	{
		TClass *instance = static_cast<TClass *>(userdata);
		(instance->*TMemberFunc)(args);
	}
}
