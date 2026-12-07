#include "Memory.h"
#include "UniquePtr.h"

namespace rkit
{
	class DefaultMemCBAllocator final : public ICallbackMemAllocator
	{
	public:
		CallbackDeleter::MemPtr_t AllocateMemory(size_t size) override;
		void OutOfMemory() override;

		static DefaultMemCBAllocator &GetInstance();

	private:
		static DefaultMemCBAllocator ms_instance;
	};

	CallbackDeleter::MemPtr_t DefaultMemCBAllocator::AllocateMemory(size_t size)
	{
		CallbackDeleter::MemPtr_t memPtr = {};
		memPtr.m_mem = DefaultMemAllocator::AllocateMemory(size);

		if (memPtr.m_mem)
			memPtr.m_cb = DefaultDeleter::DisposePtr;

		return memPtr;
	}

	void DefaultMemCBAllocator::OutOfMemory()
	{
		rkit::OutOfMemory();
	}

	DefaultMemCBAllocator &DefaultMemCBAllocator::GetInstance()
	{
		return ms_instance;
	}

	DefaultMemCBAllocator DefaultMemCBAllocator::ms_instance;

	void DefaultDeleter::DisposePtr(MemPtr_t ptr)
	{
		rkit::ReleaseMemory(ptr);
	}

	void *DefaultMemAllocator::AllocateMemory(size_t size)
	{
		return rkit::AllocateMemory(size);
	}

	void DefaultMemAllocator::OutOfMemory()
	{
		rkit::OutOfMemory();
	}

	ICallbackMemAllocator &DefaultMemAllocator::GetCBInstance()
	{
		return DefaultMemCBAllocator::GetInstance();
	}
}
