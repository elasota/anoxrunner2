#pragma once

#include "CoreDefs.h"
#include "CoreProtos.h"

#include <type_traits>
#include <exception>

namespace rkit
{
	class CallbackDeleter;
	class DefaultDeleter;

	template<class TSrc, class TDest>
	struct DeleterConverter
	{
		using SrcPtr_t = typename TSrc::MemPtr_t;
		using DestPtr_t = typename TDest::MemPtr_t;

		static constexpr bool kEnabled = std::is_same_v<TSrc, TDest>;

		static DestPtr_t ConvertPtr(const SrcPtr_t &srcPtr);
	};

	class CallbackDeleter
	{
	public:
		struct MemAndCB
		{
			typedef void (*DeleteMemCallback_t)(void *mem);

			void *m_mem = nullptr;
			DeleteMemCallback_t m_cb = nullptr;
		};

		typedef MemAndCB MemPtr_t;

		static MemAndCB DefaultPtr();
		static bool IsPtrValid(const MemAndCB &memAndCB);
		static void DisposePtr(const MemAndCB &memAndCB);
		static void *GetMem(const MemAndCB &memAndCB);
	};

	class DefaultDeleter
	{
	public:
		typedef void *MemPtr_t;

		static void *DefaultPtr();
		static bool IsPtrValid(MemPtr_t ptr);
		static void DisposePtr(MemPtr_t ptr);
		static void *GetMem(MemPtr_t ptr);
	};

	template<>
	struct DeleterConverter<DefaultDeleter, CallbackDeleter>
	{
		using SrcPtr_t = DefaultDeleter::MemPtr_t;
		using DestPtr_t = CallbackDeleter::MemPtr_t;

		static constexpr bool kEnabled = true;

		template<class TDefer = void>
		static DestPtr_t ConvertPtr(const SrcPtr_t &srcPtr);
	};

	class DefaultMemAllocator
	{
	public:
		static ICallbackMemAllocator &GetCBInstance();

		static void *AllocateMemory(size_t size);
		static void OutOfMemory();
	};

	struct ICallbackMemAllocator
	{
		virtual CallbackDeleter::MemPtr_t AllocateMemory(size_t size) = 0;
		virtual void OutOfMemory() = 0;
	};

	template<class T, class TDeleter>
	class UniquePtr
	{
	public:
		using MemPtr_t = typename TDeleter::MemPtr_t;

		template<class TOther, class TOtherDeleter>
		friend class UniquePtr;

		UniquePtr() = default;
		UniquePtr(const UniquePtr &) = delete;
		UniquePtr(UniquePtr &&other) noexcept;
		UniquePtr(std::nullptr_t);
		explicit UniquePtr(T *obj, const MemPtr_t &mem);
		~UniquePtr();

		UniquePtr &operator=(const UniquePtr &) = delete;
		UniquePtr &operator=(UniquePtr<T, TDeleter> &&other) noexcept;

		template<class TOther, class TOtherDeleter, typename = std::enable_if_t<
			std::is_convertible_v<TOther *, T *>
			&& DeleterConverter<TOtherDeleter, TDeleter>::kEnabled
			>>
		UniquePtr &operator=(UniquePtr<TOther, TOtherDeleter> &&other) noexcept;

		template<class TOther, class TOtherDeleter, typename = std::enable_if_t<std::is_convertible_v<T *, TOther *>
		&&DeleterConverter<TDeleter, TOtherDeleter>::kEnabled
		>>
		operator UniquePtr<TOther, TOtherDeleter>();

		RKIT_NODISCARD T *Get() const;
		RKIT_NODISCARD const MemPtr_t &GetMem() const;
		RKIT_NODISCARD T *operator->() const;
		RKIT_NODISCARD T &operator*() const;

		RKIT_NODISCARD bool IsValid() const;

		void Reset();
		void Detach();

	private:
		void Dispose();

		T *m_obj = nullptr;
		MemPtr_t m_mem = TDeleter::DefaultPtr();
	};
}

#include "RKitAssert.h"

namespace rkit
{
	template<class TSrc, class TDest>
	typename DeleterConverter<TSrc, TDest>::DestPtr_t DeleterConverter<TSrc, TDest>::ConvertPtr(const SrcPtr_t &srcPtr)
	{
		return srcPtr;
	}

	inline bool CallbackDeleter::IsPtrValid(const MemAndCB &memAndCB)
	{
		return memAndCB.m_mem != nullptr;
	}

	inline CallbackDeleter::MemAndCB CallbackDeleter::DefaultPtr()
	{
		return CallbackDeleter::MemAndCB();
	}

	inline void CallbackDeleter::DisposePtr(const MemAndCB &memAndCB)
	{
		if (memAndCB.m_mem)
			memAndCB.m_cb(memAndCB.m_mem);
	}

	inline void *CallbackDeleter::GetMem(const MemAndCB &memAndCB)
	{
		return memAndCB.m_mem;
	}

	inline bool DefaultDeleter::IsPtrValid(MemPtr_t ptr)
	{
		return ptr != nullptr;
	}

	inline void *DefaultDeleter::GetMem(MemPtr_t ptr)
	{
		return ptr;
	}

	inline void *DefaultDeleter::DefaultPtr()
	{
		return nullptr;
	}

	template<class T, class TDeleter>
	UniquePtr<T, TDeleter>::UniquePtr(UniquePtr &&other) noexcept
		: m_obj(other.m_obj)
		, m_mem(other.m_mem)
	{
		other.Detach();
	}

	template<class T, class TDeleter>
	UniquePtr<T, TDeleter>::UniquePtr(std::nullptr_t)
		: m_obj(nullptr)
		, m_mem(TDeleter::DefaultPtr())
	{
	}

	template<class T, class TDeleter>
	UniquePtr<T, TDeleter>::UniquePtr(T *obj, const MemPtr_t &mem)
		: m_obj(obj)
		, m_mem(mem)
	{
	}

	template<class T, class TDeleter>
	UniquePtr<T, TDeleter>::~UniquePtr()
	{
		Dispose();
	}

	template<class T, class TDeleter>
	UniquePtr<T, TDeleter> &UniquePtr<T, TDeleter>::operator=(UniquePtr &&other) noexcept
	{
		T *obj = m_obj;
		MemPtr_t mem = m_mem;

		m_obj = other.m_obj;
		m_mem = other.m_mem;

		other.Detach();

		if (obj)
		{
			obj->~T();
			TDeleter::DisposePtr(mem);
		}

		return *this;
	}

	template<class T, class TDeleter>
	template<class TOther, class TOtherDeleter, typename>
	UniquePtr<T, TDeleter> &UniquePtr<T, TDeleter>::operator=(UniquePtr<TOther, TOtherDeleter> &&other) noexcept
	{
		T *obj = m_obj;
		MemPtr_t mem = m_mem;

		m_obj = other.m_obj;
		m_mem = DeleterConverter<TOtherDeleter, TDeleter>::ConvertPtr(other.m_mem);

		other.Detach();

		if (obj)
		{
			obj->~T();
			TDeleter::DisposePtr(mem);
		}

		return *this;
	}

	template<class T, class TDeleter>
	template<class TOther, class TOtherDeleter, typename>
	UniquePtr<T, TDeleter>::operator UniquePtr<TOther, TOtherDeleter>()
	{
		T *obj = m_obj;
		MemPtr_t mem = m_mem;

		Detach();

		return UniquePtr<TOther, TOtherDeleter>(obj, DeleterConverter<TDeleter, TOtherDeleter>::ConvertPtr(mem));
	}

	template<class T, class TDeleter>
	T *UniquePtr<T, TDeleter>::Get() const
	{
		return m_obj;
	}

	template<class T, class TDeleter>
	const typename UniquePtr<T, TDeleter>::MemPtr_t &UniquePtr<T, TDeleter>::GetMem() const
	{
		return m_mem;
	}

	template<class T, class TDeleter>
	T *UniquePtr<T, TDeleter>::operator->() const
	{
		RKIT_ASSERT(m_obj != nullptr);
		return m_obj;
	}

	template<class T, class TDeleter>
	RKIT_NODISCARD T &UniquePtr<T, TDeleter>::operator*() const
	{
		RKIT_ASSERT(m_obj != nullptr);
		return *m_obj;
	}

	template<class T, class TDeleter>
	bool UniquePtr<T, TDeleter>::IsValid() const
	{
		return m_obj != nullptr;
	}

	template<class T, class TDeleter>
	void UniquePtr<T, TDeleter>::Reset()
	{
		Dispose();
		Detach();
	}

	template<class T, class TDeleter>
	void UniquePtr<T, TDeleter>::Detach()
	{
		m_obj = nullptr;
		m_mem = TDeleter::DefaultPtr();
	}

	template<class T, class TDeleter>
	void UniquePtr<T, TDeleter>::Dispose()
	{
		T *obj = m_obj;
		MemPtr_t mem = m_mem;

		if (obj)
		{
			obj->~T();
			TDeleter::DisposePtr(mem);
		}
	}

	template<class TDefer>
	DeleterConverter<DefaultDeleter, CallbackDeleter>::DestPtr_t DeleterConverter<DefaultDeleter, CallbackDeleter>::ConvertPtr(const SrcPtr_t &srcPtr)
	{
		CallbackDeleter::MemPtr_t result;
		result.m_cb = DefaultDeleter::DisposePtr;
		result.m_mem = srcPtr;

		return result;
	}
}
