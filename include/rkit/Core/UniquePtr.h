#pragma once

#include "CoreDefs.h"

#include <type_traits>
#include <exception>

namespace rkit
{
	template<class T>
	class UniquePtr
	{
	public:
		template<class TOther>
		friend class UniquePtr;

		UniquePtr() = default;
		UniquePtr(const UniquePtr &) = delete;
		UniquePtr(UniquePtr &&other) noexcept;
		UniquePtr(std::nullptr_t);
		explicit UniquePtr(T *obj, void *mem);

		UniquePtr &operator=(const UniquePtr &) = delete;
		UniquePtr &operator=(UniquePtr<T> &&other) noexcept;

		template<class TOther, typename = std::enable_if_t<std::is_convertible_v<TOther *, T *>>>
		UniquePtr &operator=(UniquePtr<TOther> &&other) noexcept;

		template<class TOther, typename = std::enable_if_t<std::is_convertible_v<T *, TOther *>>>
		operator UniquePtr<TOther>();

		RKIT_NODISCARD T *Get() const;
		RKIT_NODISCARD T *operator->() const;
		RKIT_NODISCARD T &operator*() const;

		RKIT_NODISCARD bool IsValid() const;

	private:
		T *m_obj = nullptr;
		void *m_mem = nullptr;
	};
}

#include "Memory.h"
#include "RKitAssert.h"

namespace rkit
{
	template<class T>
	UniquePtr<T>::UniquePtr(UniquePtr &&other) noexcept
		: m_obj(other.m_obj)
		, m_mem(other.m_mem)
	{
		other.m_obj = nullptr;
		other.m_mem = nullptr;
	}

	template<class T>
	UniquePtr<T>::UniquePtr(std::nullptr_t)
		: m_obj(nullptr)
		, m_mem(nullptr)
	{
	}

	template<class T>
	UniquePtr<T>::UniquePtr(T *obj, void *mem)
		: m_obj(obj)
		, m_mem(mem)
	{
	}


	template<class T>
	UniquePtr<T> &UniquePtr<T>::operator=(UniquePtr &&other) noexcept
	{
		T *obj = m_obj;
		void *mem = m_mem;

		m_obj = other.m_obj;
		m_mem = other.m_mem;

		other.m_obj = nullptr;
		other.m_mem = nullptr;

		if (obj)
		{
			obj->~T();
			ReleaseMemory(mem);
		}

		return *this;
	}

	template<class T>
	template<class TOther, typename>
	UniquePtr<T> &UniquePtr<T>::operator=(UniquePtr<TOther> &&other) noexcept
	{
		T *obj = m_obj;
		void *mem = m_mem;

		m_obj = other.m_obj;
		m_mem = other.m_mem;

		other.m_obj = nullptr;
		other.m_mem = nullptr;

		if (obj)
		{
			obj->~T();
			ReleaseMemory(mem);
		}

		return *this;
	}

	template<class T>
	template<class TOther, typename>
	UniquePtr<T>::operator UniquePtr<TOther>()
	{
		T *obj = m_obj;
		void *mem = m_mem;

		m_obj = nullptr;
		m_mem = nullptr;
		return UniquePtr<TOther>(obj, mem);
	}

	template<class T>
	T *UniquePtr<T>::Get() const
	{
		return m_obj;
	}

	template<class T>
	T *UniquePtr<T>::operator->() const
	{
		RKIT_ASSERT(m_obj != nullptr);
		return m_obj;
	}

	template<class T>
	RKIT_NODISCARD T &UniquePtr<T>::operator*() const
	{
		RKIT_ASSERT(m_obj != nullptr);
		return *m_obj;
	}

	template<class T>
	bool UniquePtr<T>::IsValid() const
	{
		return m_obj != nullptr;
	}
}
