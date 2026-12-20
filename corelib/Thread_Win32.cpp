#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Exception.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Thread.h>
#include <rkit/Core/ThreadPriority.h>
#include <rkit/Core/UniquePtr.h>

#include "SystemGlobals_Win32.h"

namespace rkit
{
	struct ThreadKickoffInfo_Win32
	{
		HANDLE m_hKickoffEvent;
		ExceptionHandle *m_outResult;
		CBUniquePtr<IThreadContext> m_threadContext;
#if !!RKIT_IS_DEBUG
		const wchar_t *m_threadName;
		SetThreadDescriptionProc_Win32_t m_setThreadDescriptionProc;
#endif
	};

	class Thread_Win32 final : public IThread
	{
	public:
		Thread_Win32();
		~Thread_Win32();

		void SetHandle(HANDLE hThread);
		ExceptionHandle *GetResultPtr();

		ExceptionHandle Finalize() override;

	private:
		HANDLE m_hThread;
		ExceptionHandle m_result;
	};

	Thread_Win32::Thread_Win32()
		: m_hThread(nullptr)
	{
	}

	void Thread_Win32::SetHandle(HANDLE hThread)
	{
		m_hThread = hThread;
	}

	Thread_Win32::~Thread_Win32()
	{
		if (m_hThread)
		{
			WaitForSingleObject(m_hThread, INFINITE);
			::CloseHandle(m_hThread);
			m_hThread = nullptr;
		}
	}

	ExceptionHandle *Thread_Win32::GetResultPtr()
	{
		return &m_result;
	}

	ExceptionHandle Thread_Win32::Finalize()
	{
		if (m_hThread)
		{
			WaitForSingleObject(m_hThread, INFINITE);
			::CloseHandle(m_hThread);
			m_hThread = nullptr;
		}

		return m_result;
	}

	static DWORD WINAPI ThreadStartRoutine(LPVOID lpThreadParameter)
	{
		ThreadKickoffInfo_Win32 *kickoff = static_cast<ThreadKickoffInfo_Win32 *>(lpThreadParameter);

		HANDLE hKickoffEvent = kickoff->m_hKickoffEvent;
		ExceptionHandle *outResult = kickoff->m_outResult;
		CBUniquePtr<IThreadContext> context = std::move(kickoff->m_threadContext);

#if !!RKIT_IS_DEBUG
		if (kickoff->m_threadName && kickoff->m_threadName[0] && kickoff->m_setThreadDescriptionProc)
			kickoff->m_setThreadDescriptionProc(GetCurrentThread(), kickoff->m_threadName);
#endif

		::SetEvent(hKickoffEvent);

#if !!RKIT_EXCEPTIONS
		try
		{
#endif
			context->Run();
#if !!RKIT_EXCEPTIONS
		}
		catch (...)
		{
			*outResult = ExceptionHandle(std::current_exception());
		}
#endif

		return 0;
	}

	RKIT_CORELIB_API UniqueThreadRef CreateThreadWithPriority(ICallbackMemAllocator &alloc, CBUniquePtr<IThreadContext> &&threadContextRef, ThreadPriority priority, const StringView &threadName)
	{
		CBUniquePtr<IThreadContext> threadContext(std::move(threadContextRef));

		CallbackDeleterMemPtr threadDescChars;

#if RKIT_IS_DEBUG
		if (threadName.Length() > 0)
		{
			size_t nameLength = 0;
			size_t convertedLength = rkit::text::ConvertText(
				nullptr,
				rkit::CharacterEncoding::kUTF16,
				std::numeric_limits<size_t>::max() / 2 - 1,
				nameLength,
				threadName.GetChars(),
				CharacterEncoding::kUTF8,
				threadName.Length(),
				rkit::text::UnknownCharBehavior::kReplaceInvalid,
				'?',
				true);

			if (convertedLength > 0)
			{
				threadDescChars = alloc.AllocateMemory(sizeof(wchar_t) * (convertedLength + 1));
				if (CallbackDeleter::IsPtrValid(threadDescChars))
				{
					wchar_t *charsMem = static_cast<wchar_t *>(CallbackDeleter::GetMem(threadDescChars));
					size_t convertedLength2 = rkit::text::ConvertText(
						charsMem,
						rkit::CharacterEncoding::kUTF16,
						std::numeric_limits<size_t>::max() / 2 - 1,
						nameLength,
						threadName.GetChars(),
						CharacterEncoding::kUTF8,
						threadName.Length(),
						rkit::text::UnknownCharBehavior::kReplaceInvalid,
						'?',
						true);

					charsMem[convertedLength2] = 0;
				}
			}
		}
#endif

		HANDLE hKickoffEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);

		if (!hKickoffEvent)
		{
			CallbackDeleter::DisposePtr(threadDescChars);
			alloc.OutOfMemory();
			return UniqueThreadRef();
		}

		CBUniquePtr<Thread_Win32> thread;
#if !!RKIT_EXCEPTIONS
		try
		{
#endif
			thread = NewWithAlloc<Thread_Win32, CallbackDeleter>(alloc);
#if !!RKIT_EXCEPTIONS
		}
		catch (...)
		{
			CallbackDeleter::DisposePtr(threadDescChars);
			::CloseHandle(hKickoffEvent);
			throw;
		}
#endif

		ThreadKickoffInfo_Win32 kickoffInfo;
		kickoffInfo.m_hKickoffEvent = hKickoffEvent;
		kickoffInfo.m_outResult = thread->GetResultPtr();
		kickoffInfo.m_threadContext = std::move(threadContext);

#if RKIT_IS_DEBUG
		if (CallbackDeleter::IsPtrValid(threadDescChars))
		{
			kickoffInfo.m_threadName = static_cast<const wchar_t *>(CallbackDeleter::GetMem(threadDescChars));
			kickoffInfo.m_setThreadDescriptionProc = g_systemGlobals_win32.m_setThreadDescriptionProc;
		}
#endif

		DWORD threadID = 0;
		HANDLE hThread = ::CreateThread(nullptr, 0, ThreadStartRoutine, &kickoffInfo, 0, &threadID);

		if (!hThread)
		{
			CallbackDeleter::DisposePtr(threadDescChars);
			::CloseHandle(hKickoffEvent);
			alloc.OutOfMemory();
			return UniqueThreadRef();
		}

		switch (priority)
		{
		case ThreadPriority::kLowest:
			::SetThreadPriority(hThread, THREAD_PRIORITY_LOWEST);
			break;
		case ThreadPriority::kLow:
			::SetThreadPriority(hThread, THREAD_PRIORITY_BELOW_NORMAL);
			break;
		case ThreadPriority::kNormal:
			// Already set to normal
			break;
		case ThreadPriority::kHigh:
			::SetThreadPriority(hThread, THREAD_PRIORITY_ABOVE_NORMAL);
			break;
		case ThreadPriority::kHighest:
			::SetThreadPriority(hThread, THREAD_PRIORITY_HIGHEST);
			break;
		case ThreadPriority::kCritical:
			::SetThreadPriority(hThread, THREAD_PRIORITY_TIME_CRITICAL);
			break;
		default:
			break;
		}

		::WaitForSingleObject(hKickoffEvent, INFINITE);
		::CloseHandle(hKickoffEvent);

		thread->SetHandle(hThread);

		return UniqueThreadRef(CBUniquePtr<IThread>(std::move(thread)));
	}
}
