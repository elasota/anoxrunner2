#pragma once

#include "CoreDefs.h"

#if !!RKIT_EXCEPTIONS
#include <exception>
#endif

namespace rkit
{
#if !RKIT_EXCEPTIONS
	class ExceptionHandle
	{
	public:
		void Rethrow();
		bool HasException() const;
	};
#else
	class ExceptionHandle
	{
	public:
		ExceptionHandle() = default;
		ExceptionHandle(const ExceptionHandle &other) = default;
		ExceptionHandle(ExceptionHandle &&other);
		~ExceptionHandle() = default;

		explicit ExceptionHandle(std::exception_ptr &&exception);

		ExceptionHandle &operator=(ExceptionHandle &&other);
		ExceptionHandle &operator=(const ExceptionHandle &other) = default;

		void Rethrow();
		bool HasException() const;

	public:
		std::exception_ptr m_exception;
	};
#endif
}

#include <utility>

namespace rkit
{
#if !RKIT_EXCEPTIONS
	inline void ExceptionHandle::Rethrow()
	{
	}

	inline bool ExceptionHandle::HasException() const
	{
		return false;
	}
#else
	inline ExceptionHandle::ExceptionHandle(std::exception_ptr &&exception)
		: m_exception(std::move(exception))
	{
	}

	inline void ExceptionHandle::Rethrow()
	{
		if (m_exception)
			std::rethrow_exception(m_exception);
	}

	inline bool ExceptionHandle::HasException() const
	{
		return static_cast<bool>(m_exception);
	}
#endif
}
