#include "GameThread.h"

#include <rkit/Core/CoroThread.h>
#include <rkit/Core/NewDelete.h>

#include "GameMain.h"
#include "FakeCoroThread.h"

namespace rgame
{
	class GameThreadImpl;

	class GameThreadImpl final : public rkit::OpaqueImplementation<GameThread>
	{
	public:
		friend class GameThread;

		void Initialize();

	private:
		static void StackOverflow();

		rkit::CBUniquePtr<rkit::ICoroThread> m_coroThread;
	};

	void GameThreadImpl::Initialize()
	{
		m_coroThread = FakeCoroThread::Create(StackOverflow, 4 * 1024 * 1024);
	}

	void GameThreadImpl::StackOverflow()
	{
		rkit::OutOfMemory();
	}

	void GameThread::Prelaunch()
	{
		rkit::ICoroThread &thread = *Impl().m_coroThread;
		thread.EnterFunction(GameBoot(thread));
	}

	void GameThread::TickFrame()
	{
		rkit::ICoroThread &thread = *Impl().m_coroThread;

		rkit::CoroThreadState threadState = thread.GetState();

		if (threadState == rkit::CoroThreadState::kInactive)
		{
			thread.EnterFunction(GameRunFrame(thread));
			threadState = thread.GetState();
		}

		for (;;)
		{
			if (threadState == rkit::CoroThreadState::kSuspended)
			{
				thread.Resume();
				threadState = thread.GetState();
			}
			else
				break;
		}
	}

	rkit::UniquePtr<GameThread> GameThread::Create()
	{
		rkit::UniquePtr<GameThread> gameThread = rkit::New<GameThread>();
		gameThread->Impl().Initialize();
		return gameThread;
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::GameThreadImpl)
