#pragma once

#include "Exception.h"
#include "UniquePtr.h"

namespace rkit
{
	struct IThreadContext
	{
		virtual ~IThreadContext() {}

		virtual void Run() = 0;
	};

	struct IThread
	{
		virtual ~IThread() {}

		RKIT_NODISCARD virtual ExceptionHandle Finalize() = 0;
	};

	class UniqueThreadRef
	{
	public:
		UniqueThreadRef();
		UniqueThreadRef(UniqueThreadRef &&other) noexcept;
		explicit UniqueThreadRef(CBUniquePtr<IThread> &&thread);
		~UniqueThreadRef();

		UniqueThreadRef &operator=(UniqueThreadRef &&other) noexcept;

		bool IsValid() const;

		ExceptionHandle Finalize();

	private:
		UniqueThreadRef(const UniqueThreadRef &) = delete;
		UniqueThreadRef &operator=(const UniqueThreadRef &) = delete;

		CBUniquePtr<IThread> m_thread;
		ExceptionHandle m_finalResult;
	};
}

namespace rkit
{
	inline UniqueThreadRef::UniqueThreadRef()
	{
	}

	inline UniqueThreadRef::UniqueThreadRef(UniqueThreadRef &&other) noexcept
		: m_thread(std::move(other.m_thread))
		, m_finalResult(other.m_finalResult)
	{
	}

	inline UniqueThreadRef::UniqueThreadRef(CBUniquePtr<IThread> &&thread)
		: m_thread(std::move(thread))
	{
	}

	inline UniqueThreadRef::~UniqueThreadRef()
	{
		if (m_thread.IsValid())
			m_finalResult = m_thread->Finalize();
	}

	inline UniqueThreadRef &UniqueThreadRef::operator=(UniqueThreadRef &&other) noexcept
	{
		if (m_thread.IsValid())
		{
			ExceptionHandle oldException = m_thread->Finalize();
			RKIT_ASSERT(!oldException.HasException());
		}

		m_thread = std::move(other.m_thread);
		m_finalResult = std::move(other.m_finalResult);

		return *this;
	}

	inline bool UniqueThreadRef::IsValid() const
	{
		return m_thread.IsValid();
	}

	inline ExceptionHandle UniqueThreadRef::Finalize()
	{
		if (m_thread.IsValid())
		{
			m_finalResult = m_thread->Finalize();
			m_thread.Reset();
		}

		return m_finalResult;
	}
}
