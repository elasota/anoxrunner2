#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Event.h>
#include <rkit/Core/NewDelete.h>

#include <rkit/Win32/IncludeWindows.h>

namespace rkit::core
{
	class Event_Win32 final : public IEvent
	{
	public:
		explicit Event_Win32();
		~Event_Win32();

		void Signal() override;
		void Reset() override;
		void Wait() override;
		bool TimedWait(uint32_t msec) override;

		void SetEvent(HANDLE event);

	private:
		HANDLE m_event = nullptr;
	};

	Event_Win32::Event_Win32()
		: m_event(nullptr)
	{
	}

	Event_Win32::~Event_Win32()
	{
		if (m_event != nullptr)
			::CloseHandle(m_event);
	}

	void Event_Win32::Signal()
	{
		::SetEvent(m_event);
	}

	void Event_Win32::Reset()
	{
		::ResetEvent(m_event);
	}

	void Event_Win32::Wait()
	{
		::WaitForSingleObject(m_event, INFINITE);
	}

	bool Event_Win32::TimedWait(uint32_t msec)
	{
		return (::WaitForSingleObject(m_event, msec) == WAIT_OBJECT_0);
	}

	void Event_Win32::SetEvent(HANDLE event)
	{
		m_event = event;
	}
}

namespace rkit
{
	RKIT_CORELIB_API CBUniquePtr<IEvent> CreateEvent(ICallbackMemAllocator &alloc, bool autoReset, bool startSignaled)
	{
		CBUniquePtr<core::Event_Win32> event = rkit::NewWithAlloc<core::Event_Win32, CallbackDeleter>(alloc);

		HANDLE hdl = ::CreateEventW(nullptr, autoReset ? FALSE : TRUE, startSignaled ? TRUE : FALSE, nullptr);
		if (!hdl)
			alloc.OutOfMemory();

		event->SetEvent(hdl);
		return event;
	}
}
