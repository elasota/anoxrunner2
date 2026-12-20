#pragma once

#include <rkit/Core/CoroThread.h>
#include <rkit/Core/Opaque.h>

namespace rgame
{
	class FakeCoroThreadImpl;

	class FakeCoroThread final : public rkit::ICoroThread, public rkit::Opaque<FakeCoroThreadImpl>
	{
	public:
		friend class rkit::OpaqueConstructor;

		typedef void (*StackOverflowCB_t)();

		rkit::CoroThreadState GetState() const override;
		rkit::CoroThreadBlockerAwaiter AwaitFuture(const rkit::FutureBase &future) override;
		rkit::CoroThreadBlockerAwaiter AwaitBlocker(const rkit::CoroThreadBlocker &blocker) override;

		void Resume() override;
		bool TryUnblock() override;
		void *TryAllocFrame(size_t size) override;
		void DeallocFrame(void *mem) override;

		void StackOverflow() override;

		void EnterCoroutine(std::coroutine_handle<> coroHandle, const rkit::coro::CoroFinalizer &finalizer) override;

		static rkit::UniquePtr<FakeCoroThread> Create(StackOverflowCB_t stackOverflowCB, size_t stackSize);

	private:
		explicit FakeCoroThread(StackOverflowCB_t stackOverflowCB, size_t stackSize);
	};
}
