#include "Console.h"
#include "Log.h"
#include "Session.h"
#include "World.h"

#include <rkit/Core/NewDelete.h>

namespace rgame
{
	class SessionImpl final : public rkit::OpaqueImplementation<Session>
	{
	};

	class SessionManagerImpl final : public rkit::OpaqueImplementation<SessionManager>
	{
	public:
		rkit::VoidCoroutine ChangeMapCommand(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args);

		rkit::UniquePtr<Session> BeginSession();

	private:
		rkit::UniquePtr<Session> m_session;
	};

	rkit::VoidCoroutine SessionManagerImpl::ChangeMapCommand(rkit::ICoroThread &thread, const rkit::ISpan<rkit::ByteStringView> &args)
	{
		if (args.Count() < 1)
		{
			LogError(u8"'map' requires 1 argument");
			co_return;
		}

		m_session.Reset();
		WorldManager::GetInstance().UnloadMap();

		m_session = BeginSession();

		co_return co_await WorldManager::GetInstance().LoadMap(thread, CIString(args[0]), true);
	}

	rkit::UniquePtr<Session> SessionManagerImpl::BeginSession()
	{
		rkit::UniquePtr<Session> session = rkit::New<Session>();

		return session;
	}

	void SessionManager::RegisterDependencies()
	{
		Console::Register();
		WorldManager::Register();
	}

	void SessionManager::Initialize()
	{
		Console::GetInstance().RegisterMemberFunction<&SessionManagerImpl::ChangeMapCommand>("map", Impl());
	}

	rkit::UniquePtr<SessionManager> SessionManager::Create()
	{
		return rkit::New<SessionManager>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::SessionManagerImpl)
RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::SessionImpl)
