#include "Coro2Thread.h"

#include <rkit/Core/Algorithm.h>
#include <rkit/Core/RKitAssert.h>
#include <rkit/Core/CoroFinalizer.h>
#include <rkit/Core/Future.h>
#include <rkit/Core/NewDelete.h>

#include <rkit/Core/CoreLib.h>

namespace rkit::utils
{
	class FutureBlocker
	{
	public:
		static CoroThreadBlocker Create(const FutureBase &future);

	private:
		static bool CheckUnblock(void *context);
		static void Consume(void *context);
		static void Release(void *context);

		static bool EmptyCheckUnblock(void *context);
		static void EmptyConsume(void *context);
		static void EmptyRelease(void *context);
	};

	class NotActuallyBlockedBlocker
	{
	public:
		static CoroThreadBlocker Create();

	private:
		static bool CheckUnblock(void *context);
		static void Consume(void *context);
		static void Release(void *context);
	};

	struct Coro2StackFrame
	{
		size_t m_nextFrameOffset;

		// Low bit is 1 if the frame is free
		static const size_t kAlignment = (__STDCPP_DEFAULT_NEW_ALIGNMENT__ < 2) ? 2 : __STDCPP_DEFAULT_NEW_ALIGNMENT__;

		static size_t ComputeBaseSize();
	};

	class Coro2Thread final: public Coro2ThreadBase
	{
	public:
		explicit Coro2Thread(size_t stackSize, rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !!RKIT_ENABLE_ASSERTS
			, IAssertHandler *assertHandler
#endif
		);
		~Coro2Thread();

		CoroThreadState GetState() const override;
		CoroThreadBlockerAwaiter AwaitFuture(const FutureBase &future) override;
		CoroThreadBlockerAwaiter AwaitBlocker(const CoroThreadBlocker &blocker) override;

		void Resume() override;
		bool TryUnblock() override;
		void *TryAllocFrame(size_t size) override;
		void DeallocFrame(void *mem) override;

		void StackOverflow() override;

		static size_t ComputeBaseSize();

	protected:
		void EnterCoroutine(std::coroutine_handle<> coroHandle, const coro::CoroFinalizer &finalizer) override;

	private:
		CoroThreadBlocker m_blocker;
		CoroThreadResumer m_resumer;
		std::coroutine_handle<> m_rootFunction;
		coro::CoroFinalizer m_finalizer = {};

		uint8_t *GetStackStart();

		uint8_t *m_stackEnd;
		uint8_t *m_stackTopFrame;

		rkit::coro::CoroThreadStackOverflowCallback_t m_stackOverflowCB;

		RKIT_ASSERTS_ONLY(IAssertHandler *m_assertHandler;)
	};

	CoroThreadBlocker FutureBlocker::Create(const FutureBase &future)
	{
		FutureContainerBase *baseRC = future.GetFutureContainerRCPtr().Get();

		if (!baseRC)
			return CoroThreadBlocker::Create(baseRC, EmptyCheckUnblock, EmptyConsume, EmptyRelease, false);

		baseRC->RCIncRef();

		return CoroThreadBlocker::Create(baseRC, CheckUnblock, Consume, Release, false);
	}

	bool FutureBlocker::CheckUnblock(void *context)
	{
		FutureContainerBase *container = static_cast<FutureContainerBase *>(context);

		switch (container->GetState())
		{
		case FutureState::kFailed:
		case FutureState::kAborted:
		case FutureState::kCompleted:
			return true;
		default:
			return false;
		}
	}

	void FutureBlocker::Consume(void *context)
	{
		Release(context);
	}

	void FutureBlocker::Release(void *context)
	{
		static_cast<FutureContainerBase *>(context)->RCDecRef();
	}

	bool FutureBlocker::EmptyCheckUnblock(void *context)
	{
		return true;
	}

	void FutureBlocker::EmptyConsume(void *context)
	{
	}

	void FutureBlocker::EmptyRelease(void *context)
	{
	}

	CoroThreadBlocker NotActuallyBlockedBlocker::Create()
	{
		return CoroThreadBlocker::Create(nullptr, CheckUnblock, Consume, Release, true);
	}

	bool NotActuallyBlockedBlocker::CheckUnblock(void *context)
	{
		return true;
	}

	void NotActuallyBlockedBlocker::Consume(void *context)
	{
	}

	void NotActuallyBlockedBlocker::Release(void *context)
	{
	}

	size_t Coro2StackFrame::ComputeBaseSize()
	{
		return AlignUp<size_t>(sizeof(Coro2StackFrame), kAlignment);
	}

	Coro2Thread::Coro2Thread(size_t stackSize, rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !!RKIT_ENABLE_ASSERTS
		, IAssertHandler *assertHandler
#endif
	)
		: m_stackEnd(GetStackStart() + stackSize)
		, m_stackTopFrame(m_stackEnd)
		, m_stackOverflowCB(stackOverflowCB)
#if !!RKIT_ENABLE_ASSERTS
		, m_assertHandler(assertHandler)
#endif
	{
	}

	Coro2Thread::~Coro2Thread()
	{
		if (m_blocker.m_releaseFunc)
			m_blocker.m_releaseFunc(m_blocker.m_context);

		if (m_resumer.m_continuation)
			m_resumer.m_continuation.destroy();

		// The root function should be automatically destroyed by destroying the continuation
	}

	CoroThreadState Coro2Thread::GetState() const
	{
		if (!m_resumer.m_continuation)
			return CoroThreadState::kInactive;

		if (m_blocker.m_checkFunc(m_blocker.m_context))
			return CoroThreadState::kSuspended;

		return CoroThreadState::kBlocked;
	}

	CoroThreadBlockerAwaiter Coro2Thread::AwaitFuture(const FutureBase &future)
	{
		return AwaitBlocker(FutureBlocker::Create(future));
	}

	CoroThreadBlockerAwaiter Coro2Thread::AwaitBlocker(const CoroThreadBlocker &blocker)
	{
		RKIT_ASSERT_WITH_HANDLER(m_blocker.m_context == nullptr, m_assertHandler);
		m_blocker = blocker;
		return CoroThreadBlockerAwaiter(&m_blocker, &m_resumer);
	}

	void Coro2Thread::Resume()
	{
		RKIT_ASSERT_WITH_HANDLER(!!m_resumer.m_continuation, m_assertHandler);
		RKIT_ASSERT_WITH_HANDLER(GetState() == CoroThreadState::kSuspended, m_assertHandler);

		if (m_blocker.m_autoReleaseOnResume)
		{
			m_blocker.m_releaseFunc(m_blocker.m_context);
			m_blocker = CoroThreadBlocker();
		}

		std::coroutine_handle<> continuation = m_resumer.m_continuation;
		m_resumer.m_continuation = std::coroutine_handle<>();

		continuation.resume();

		if (m_rootFunction.done())
		{
			RKIT_ASSERT_WITH_HANDLER(!m_resumer.m_continuation, m_assertHandler);
			std::coroutine_handle<> coroHandle = m_rootFunction;
			m_rootFunction = std::coroutine_handle<>();

			m_finalizer.m_destroyAndRethrow(coroHandle, m_finalizer.m_context);
		}
	}

	bool Coro2Thread::TryUnblock()
	{
		return m_blocker.m_checkFunc(m_blocker.m_context);
	}

	void *Coro2Thread::TryAllocFrame(size_t size)
	{
		const size_t initialAvailable = m_stackTopFrame - GetStackStart();
		size_t available = initialAvailable;

		size_t headerSize = Coro2StackFrame::ComputeBaseSize();

		if (available < headerSize)
			return nullptr;

		available -= headerSize;

		if (available < size)
			return nullptr;

		available -= size;
		available -= available % Coro2StackFrame::kAlignment;

		uint8_t *frameStart = GetStackStart() + available;

		m_stackTopFrame = frameStart;

		Coro2StackFrame *topFrame = reinterpret_cast<Coro2StackFrame *>(frameStart);
		topFrame->m_nextFrameOffset = (initialAvailable - available);

		return frameStart + headerSize;
	}

	void Coro2Thread::DeallocFrame(void *mem)
	{
		uint8_t *headerPos = static_cast<uint8_t *>(mem) - Coro2StackFrame::ComputeBaseSize();

		if (headerPos != m_stackTopFrame)
		{
			// Create a hole in the stack
			Coro2StackFrame *frame = reinterpret_cast<Coro2StackFrame *>(headerPos);
			frame->m_nextFrameOffset |= 1;
		}
		else
		{
			// Unwind stack frames
			Coro2StackFrame *topFrame = reinterpret_cast<Coro2StackFrame *>(headerPos);
			headerPos += topFrame->m_nextFrameOffset;

			while (headerPos != m_stackEnd)
			{
				Coro2StackFrame *frame = reinterpret_cast<Coro2StackFrame *>(headerPos);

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

	void Coro2Thread::StackOverflow()
	{
		m_stackOverflowCB();
	}

	size_t Coro2Thread::ComputeBaseSize()
	{
		return rkit::AlignUp<size_t>(sizeof(Coro2Thread), Coro2StackFrame::kAlignment);
	}

	void Coro2Thread::EnterCoroutine(std::coroutine_handle<> coroHandle, const coro::CoroFinalizer &finalizer)
	{
		RKIT_ASSERT_WITH_HANDLER(!m_resumer.m_continuation, m_assertHandler);
		RKIT_ASSERT_WITH_HANDLER(m_blocker.m_checkFunc == nullptr, m_assertHandler);

		m_resumer.m_continuation = coroHandle;

		m_blocker = NotActuallyBlockedBlocker::Create();
		m_rootFunction = coroHandle;
		m_finalizer = finalizer;
	}


	uint8_t *Coro2Thread::GetStackStart()
	{
		return reinterpret_cast<uint8_t *>(this) + ComputeBaseSize();
	}

	CBUniquePtr<Coro2ThreadBase> Coro2ThreadBase::Create(ICallbackMemAllocator &alloc, size_t stackSize,
		rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !RKIT_ENABLE_ASSERTS
		, nullptr_t assertDriver
#else
		, IAssertHandler *assertHandler
#endif
		)
	{
		const size_t alignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;

		const size_t threadObjectSize = Coro2Thread::ComputeBaseSize();

		{
			const size_t available = std::numeric_limits<size_t>::max() - threadObjectSize;
			if (available < stackSize)
				alloc.OutOfMemory();
		}

		const size_t requiredSize = threadObjectSize + stackSize;

		CallbackDeleterMemPtr mem = alloc.AllocateMemory(requiredSize);
		if (!CallbackDeleter::IsPtrValid(mem))
			alloc.OutOfMemory();

		Coro2Thread *thread = new (CallbackDeleter::GetMem(mem)) Coro2Thread(stackSize, stackOverflowCB
#if !!RKIT_ENABLE_ASSERTS
			, assertHandler
#endif
		);

		return CBUniquePtr<Coro2ThreadBase>(thread, mem);
	}

	RKIT_CORELIB_API CBUniquePtr<ICoroThread> CreateCoroThread(ICallbackMemAllocator& alloc, size_t stackSize, rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !!RKIT_ENABLE_ASSERTS
		, nullptr_t assertHandler
#else
		, IAssertHandler *assertHandler
#endif
	)
	{
		return Coro2ThreadBase::Create(alloc, stackSize, stackOverflowCB, assertHandler);
	}

	RKIT_CORELIB_API CoroThreadBlocker CreateFutureBlocker(const FutureBase &future)
	{
		return FutureBlocker::Create(future);
	}

	RKIT_CORELIB_API CoroThreadBlocker CreateNotActuallyBlockedBlocker()
	{
		return NotActuallyBlockedBlocker::Create();
	}
}
