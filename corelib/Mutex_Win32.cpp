#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Mutex.h>
#include <rkit/Core/NewDelete.h>

#include <rkit/Win32/IncludeWindows.h>

namespace rkit::core
{
	class Mutex_Win32 final : public IMutex
	{
	public:
		Mutex_Win32();
		~Mutex_Win32();

		void Lock() override;
		bool TryLock(uint32_t maxMSec) override;
		void Unlock() override;

	private:
		CRITICAL_SECTION m_cs = {};
	};

	Mutex_Win32::Mutex_Win32()
	{
		::InitializeCriticalSection(&m_cs);
	}

	Mutex_Win32::~Mutex_Win32()
	{
	}

	void Mutex_Win32::Lock()
	{
		::EnterCriticalSection(&m_cs);
	}

	bool Mutex_Win32::TryLock(uint32_t maxMSec)
	{
		if (TryEnterCriticalSection(&m_cs))
			return true;

		if (maxMSec > 0)
		{
			ULONGLONG baseTime = GetTickCount64();

			do
			{
				Sleep(1);
				if (TryEnterCriticalSection(&m_cs))
					return true;
			} while ((GetTickCount64() - baseTime) < maxMSec);
		}

		return false;
	}

	void Mutex_Win32::Unlock()
	{
		::LeaveCriticalSection(&m_cs);
	}
}

namespace rkit
{
	CBUniquePtr<IMutex> RKIT_CORELIB_API CreateMutex(ICallbackMemAllocator &alloc)
	{
		return NewWithAlloc<core::Mutex_Win32, CallbackDeleter, ICallbackMemAllocator>(alloc);
	}
}
