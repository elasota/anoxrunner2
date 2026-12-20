#include "FakeCoroThread.h"

#include <rkit/Core/Algorithm.h>
#include <rkit/Core/CoreLib.h>
#include <rkit/Core/CoroThread.h>
#include <rkit/Core/Event.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Thread.h>
#include <rkit/Core/ThreadPriority.h>
#include <rkit/Core/Vector.h>

namespace rgame
{

	struct FakeCoroStackFrame
	{
		size_t m_nextFrameOffset;

		// Low bit is 1 if the frame is free
		static const size_t kAlignment = (__STDCPP_DEFAULT_NEW_ALIGNMENT__ < 2) ? 2 : __STDCPP_DEFAULT_NEW_ALIGNMENT__;

		static size_t ComputeBaseSize();
	};

	class FakeCoroThreadContext final : public rkit::IThreadContext
	{
	public:
		FakeCoroThreadContext(std::coroutine_handle<> &coroHandle, rkit::IEvent &threadResume, rkit::IEvent &externResume);
		void SetTerminating(bool terminating);

		void Run() override;

	private:
		std::coroutine_handle<>& m_coroHandle;
		rkit::IEvent &m_threadResume;
		rkit::IEvent &m_externResume;
		bool m_terminating = false;
	};

	class FakeCoroThreadImpl final : public rkit::OpaqueImplementation<FakeCoroThread>
	{
	public:
		friend class FakeCoroThread;

		FakeCoroThreadImpl(FakeCoroThread::StackOverflowCB_t stackOverflowCB, size_t stackSize);
		~FakeCoroThreadImpl();

		void *TryAllocFrame(size_t size);
		void DeallocFrame(void *mem);

		void EnterCoroutine(std::coroutine_handle<> coroHandle, const rkit::coro::CoroFinalizer &finalizer);

	private:
		struct StackHeader
		{
			size_t m_sizeAndUsage;
		};

		static bool StaticCheckUnblock(void *context);
		static void StaticConsume(void *context);
		static void StaticRelease(void *context);

		static size_t GetAlignedStackHeaderSize();
		size_t GetStackAvailable() const;

		FakeCoroThread::StackOverflowCB_t m_stackOverflowCB;
		uint8_t *m_stackEnd = nullptr;
		uint8_t *m_stackTopFrame = nullptr;
		uint8_t *m_stackBase = nullptr;
		size_t m_stackSize = 0;

		rkit::CBUniquePtr<rkit::IEvent> m_threadResume;
		rkit::CBUniquePtr<rkit::IEvent> m_externResume;
		FakeCoroThreadContext *m_threadContext = nullptr;
		rkit::UniqueThreadRef m_thread;

		// The real blocker, i.e. the one that is blocking resumption
		rkit::CoroThreadBlocker m_realBlocker;

		// The fake blocker returned to the coroutine
		rkit::CoroThreadBlocker m_fakeBlocker;

		std::coroutine_handle<> m_rootFunction;
		rkit::coro::CoroFinalizer m_finalizer = {};
	};

	size_t FakeCoroStackFrame::ComputeBaseSize()
	{
		return rkit::AlignUp<size_t>(sizeof(FakeCoroStackFrame), kAlignment);
	}

	FakeCoroThreadContext::FakeCoroThreadContext(std::coroutine_handle<> &coroHandleRef, rkit::IEvent &threadResume, rkit::IEvent &externResume)
		: m_coroHandle(coroHandleRef)
		, m_threadResume(threadResume)
		, m_externResume(externResume)
	{
	}

	void FakeCoroThreadContext::SetTerminating(bool terminating)
	{
		m_terminating = true;
	}

	void FakeCoroThreadContext::Run()
	{
		for (;;)
		{
			m_threadResume.Wait();

			if (m_terminating)
				return;

			m_coroHandle.resume();
			m_externResume.Signal();
		}
	}

	FakeCoroThreadImpl::FakeCoroThreadImpl(FakeCoroThread::StackOverflowCB_t stackOverflowCB, size_t stackSize)
		: m_stackOverflowCB(stackOverflowCB)
		, m_stackSize(stackSize)
	{
		m_stackBase = static_cast<uint8_t *>(rkit::AllocateMemory(stackSize));
		m_stackEnd = m_stackBase + m_stackSize;
		m_stackTopFrame = m_stackEnd;

		m_threadResume = rkit::CreateEvent(rkit::DefaultMemAllocator::GetCBInstance(), true, false);
		m_externResume = rkit::CreateEvent(rkit::DefaultMemAllocator::GetCBInstance(), true, false);

		rkit::CBUniquePtr<FakeCoroThreadContext> threadContext = rkit::New<FakeCoroThreadContext>(m_rootFunction, *m_threadResume, *m_externResume);
		m_threadContext = threadContext.Get();

		m_thread = rkit::CreateThreadWithPriority(rkit::DefaultMemAllocator::GetCBInstance(), std::move(threadContext), rkit::ThreadPriority::kNormal, u8"Game");
	}

	FakeCoroThreadImpl::~FakeCoroThreadImpl()
	{
		m_threadContext->SetTerminating(true);
		m_threadResume->Signal();

		rkit::ExceptionHandle hdl = m_thread.Finalize();
		RKIT_ASSERT(!hdl.HasException());

		if (m_fakeBlocker.m_releaseFunc)
			m_fakeBlocker.m_releaseFunc(m_fakeBlocker.m_context);

		if (m_realBlocker.m_releaseFunc)
			m_realBlocker.m_releaseFunc(m_realBlocker.m_context);

		if (m_rootFunction)
			m_rootFunction.destroy();

		if (m_stackBase != nullptr)
			rkit::ReleaseMemory(m_stackBase);
	}

	void *FakeCoroThreadImpl::TryAllocFrame(size_t size)
	{
		const size_t initialAvailable = m_stackTopFrame - m_stackBase;
		size_t available = initialAvailable;

		size_t headerSize = FakeCoroStackFrame::ComputeBaseSize();

		if (available < headerSize)
			return nullptr;

		available -= headerSize;

		if (available < size)
			return nullptr;

		available -= size;
		available -= available % FakeCoroStackFrame::kAlignment;

		uint8_t *frameStart = m_stackBase + available;

		m_stackTopFrame = frameStart;

		FakeCoroStackFrame *topFrame = reinterpret_cast<FakeCoroStackFrame *>(frameStart);
		topFrame->m_nextFrameOffset = (initialAvailable - available);

		return frameStart + headerSize;
	}

	void FakeCoroThreadImpl::DeallocFrame(void *mem)
	{
		uint8_t *headerPos = static_cast<uint8_t *>(mem) - FakeCoroStackFrame::ComputeBaseSize();

		if (headerPos != m_stackTopFrame)
		{
			// Create a hole in the stack
			FakeCoroStackFrame *frame = reinterpret_cast<FakeCoroStackFrame *>(headerPos);
			frame->m_nextFrameOffset |= 1;
		}
		else
		{
			// Unwind stack frames
			FakeCoroStackFrame *topFrame = reinterpret_cast<FakeCoroStackFrame *>(headerPos);
			headerPos += topFrame->m_nextFrameOffset;

			while (headerPos != m_stackEnd)
			{
				FakeCoroStackFrame *frame = reinterpret_cast<FakeCoroStackFrame *>(headerPos);

				size_t nextOffset = frame->m_nextFrameOffset;

				// Is this a hole?
				if ((nextOffset & 1) == 0)
				{
					// No (it's in use)
					break;
				}

				// Yes, pop it off
				nextOffset -= (nextOffset & 1);
				headerPos += nextOffset;
			}

			m_stackTopFrame = headerPos;
		}
	}

	void FakeCoroThreadImpl::EnterCoroutine(std::coroutine_handle<> coroHandle, const rkit::coro::CoroFinalizer &finalizer)
	{
		RKIT_ASSERT(m_realBlocker.m_checkFunc == nullptr);

		m_realBlocker = rkit::utils::CreateNotActuallyBlockedBlocker();
		m_rootFunction = coroHandle;
		m_finalizer = finalizer;
	}

	rkit::CoroThreadState FakeCoroThread::GetState() const
	{
		const FakeCoroThreadImpl &impl = Impl();

		if (!impl.m_rootFunction)
			return rkit::CoroThreadState::kInactive;

		if (impl.m_realBlocker.m_checkFunc(impl.m_realBlocker.m_context))
			return rkit::CoroThreadState::kSuspended;

		return rkit::CoroThreadState::kBlocked;
	}

	rkit::CoroThreadBlockerAwaiter FakeCoroThread::AwaitFuture(const rkit::FutureBase &future)
	{
		return AwaitBlocker(rkit::utils::CreateFutureBlocker(future));
	}

	rkit::CoroThreadBlockerAwaiter FakeCoroThread::AwaitBlocker(const rkit::CoroThreadBlocker &blocker)
	{
		FakeCoroThreadImpl *impl = &Impl();

		RKIT_ASSERT(impl->m_realBlocker.m_context == nullptr);
		impl->m_realBlocker = blocker;

		RKIT_ASSERT(impl->m_fakeBlocker.m_context == nullptr);
		impl->m_fakeBlocker = rkit::CoroThreadBlocker::Create(impl, FakeCoroThreadImpl::StaticCheckUnblock, FakeCoroThreadImpl::StaticConsume, FakeCoroThreadImpl::StaticRelease, true);

		return rkit::CoroThreadBlockerAwaiter(&impl->m_fakeBlocker, nullptr);
	}

	void FakeCoroThread::Resume()
	{
		RKIT_ASSERT(GetState() == rkit::CoroThreadState::kSuspended);

		FakeCoroThreadImpl &impl = Impl();
		if (impl.m_realBlocker.m_autoReleaseOnResume)
		{
			impl.m_realBlocker.m_releaseFunc(impl.m_realBlocker.m_context);
			impl.m_realBlocker = rkit::CoroThreadBlocker();
		}

		impl.m_threadResume->Signal();
		impl.m_externResume->Wait();

		if (impl.m_rootFunction.done())
		{
			std::coroutine_handle<> coroHandle = impl.m_rootFunction;
			impl.m_rootFunction = std::coroutine_handle<>();

			impl.m_finalizer.m_destroyAndRethrow(coroHandle, impl.m_finalizer.m_context);
		}
	}

	bool FakeCoroThread::TryUnblock()
	{
		FakeCoroThreadImpl &impl = Impl();
		return impl.m_realBlocker.m_checkFunc(impl.m_realBlocker.m_context);
	}

	void *FakeCoroThread::TryAllocFrame(size_t size)
	{
		return Impl().TryAllocFrame(size);
	}

	void FakeCoroThread::DeallocFrame(void *mem)
	{
		Impl().DeallocFrame(mem);
	}

	void FakeCoroThread::StackOverflow()
	{
		Impl().m_stackOverflowCB();
	}

	bool FakeCoroThreadImpl::StaticCheckUnblock(void *context)
	{
		return true;
	}

	void FakeCoroThreadImpl::StaticConsume(void *context)
	{
		FakeCoroThreadImpl *self = static_cast<FakeCoroThreadImpl *>(context);
		if (!self->m_realBlocker.m_checkFunc(self->m_realBlocker.m_context))
		{
			self->m_externResume->Signal();
			self->m_threadResume->Wait();

			RKIT_ASSERT(self->m_realBlocker.m_checkFunc(self->m_realBlocker.m_context));
		}

		self->m_realBlocker.m_consumeFunc(self->m_realBlocker.m_context);
		self->m_realBlocker = {};
	}

	void FakeCoroThreadImpl::StaticRelease(void *context)
	{
	}

	rkit::UniquePtr<FakeCoroThread> FakeCoroThread::Create(StackOverflowCB_t stackOverflowCB, size_t stackSize)
	{
		rkit::UniquePtr<FakeCoroThread> fakeCoroThread = rkit::New<FakeCoroThread>(stackOverflowCB, stackSize);

		return fakeCoroThread;
	}

	void FakeCoroThread::EnterCoroutine(std::coroutine_handle<> coroHandle, const rkit::coro::CoroFinalizer &finalizer)
	{
		Impl().EnterCoroutine(coroHandle, finalizer);
	}

	FakeCoroThread::FakeCoroThread(StackOverflowCB_t stackOverflowCB, size_t stackSize)
		: rkit::Opaque<FakeCoroThreadImpl>(stackOverflowCB, stackSize)
	{
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::FakeCoroThreadImpl)
