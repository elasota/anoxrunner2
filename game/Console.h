#pragma once

#include <rkit/Core/Opaque.h>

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
		typedef rkit::VoidCoroutine (*AsyncConsoleFunc_t)(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*ConsoleFunc_t)(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
		typedef rkit::VoidCoroutine(*StaticAsyncConsoleFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*StaticConsoleFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);

		void RegisterFunction(CIString name, ConsoleFunc_t func, void *userdata);
		void RegisterFunction(CIString name, StaticConsoleFunc_t func);
		void RegisterFunction(CIString name, AsyncConsoleFunc_t func, void *userdata);
		void RegisterFunction(CIString name, StaticAsyncConsoleFunc_t func);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(CIString name, TClass& instance);

		template<class TClass, auto TMemberFunc>
		void RegisterMemberFunction(CIString name, const TClass &instance);

		void PushCommand(rkit::ByteStringView command);
		void PushCommand(rkit::ByteStringView command, rkit::Span<rkit::ByteStringView> args);
		void PushCommand(rkit::ByteStringView command, const rkit::ISpan<rkit::ByteStringView> &args);

		static rkit::UniquePtr<Console> Create();

	private:
		template<class TClass, auto TMemberFunc>
		static rkit::VoidCoroutine AsyncMemberFuncThunk(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);

		template<class TClass, auto TMemberFunc>
		static void AsyncMemberFuncThunk(void *userdata, const rkit::ISpan<rkit::ByteStringView> &args);
	};
}

#include "CIString.h"

namespace rgame
{
	template<class TClass, auto TMemberFunc>
	void Console::RegisterMemberFunction(CIString name, TClass& instance)
	{
		using MemberFuncType_t = decltype(TMemberFunc);

		typedef rkit::VoidCoroutine(TClass:: *AsyncMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef rkit::VoidCoroutine(TClass:: *const ConstAsyncMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*TClass:: *MemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);
		typedef void (*TClass:: *const ConstMemberFunc_t)(const rkit::ISpan<rkit::ByteStringView> &args);

		if constexpr (std::is_same_v<MemberFuncType_t, AsyncMemberFunc_t>
			|| std::is_same_v<MemberFuncType_t, ConstAsyncMemberFunc_t>)
		{
			RegisterFunction(std::move(name), AsyncMemberFuncThunk<TClass, TMemberFunc>, &instance);
		}
		else if constexpr (std::is_same_v<MemberFuncType_t, MemberFunc_t>
			|| std::is_same_v<MemberFuncType_t, ConstMemberFunc_t>)
		{
			RegisterFunction(std::move(name), AsyncMemberFuncThunk<TClass, TMemberFunc>, &instance);
		}
		else
		{
			static_assert(false, "Invalid member func parameter");
		}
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
}
