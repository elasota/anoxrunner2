#pragma once

#include "CoreProtos.h"
#include "OpaquePairing.h"

#include <limits>
#include <utility>
#include <new>
#include <type_traits>

namespace rkit
{
	template<class TImpl>
	class Opaque;

	template<class TImpl>
	class OpaqueImplementation;

	namespace priv
	{
		template<class T>
		struct NonOpaqueSizeAlignResolver
		{
			static constexpr size_t GetSize()
			{
				return sizeof(T);
			}

			static constexpr size_t GetAlign()
			{
				return alignof(T);
			}
		};

		template<class TBase, class TImpl>
		struct OpaqueSizeAlignResolver
		{
		public:
			inline static void CheckOpaque()
			{
				OpaqueImplementation<TBase> *opaqueImpl = static_cast<TImpl *>(nullptr);
				Opaque<TImpl> *opaque = static_cast<TBase *>(nullptr);

				(void)opaqueImpl;
				(void)opaque;
			}

		public:
			static constexpr size_t GetSize()
			{
				CheckOpaque();
				return sizeof(OpaquePairing<TBase, TImpl>);
			}

			static constexpr size_t GetAlign()
			{
				CheckOpaque();
				return alignof(OpaquePairing<TBase, TImpl>);
			}
		};

		template<class TType>
		constexpr NonOpaqueSizeAlignResolver<TType> IsOpaqueChecker(TType *, void *)
		{
			return NonOpaqueSizeAlignResolver<TType>();
		}

		template<class TType, class TImpl>
		constexpr OpaqueSizeAlignResolver<TType, TImpl> IsOpaqueChecker(TType *type, Opaque<TImpl> *)
		{
			return OpaqueSizeAlignResolver<TType, TImpl>();
		}

		template<class TType>
		struct NewSizeAlignResolver
		{
			static constexpr size_t GetSize()
			{
				return IsOpaqueChecker(static_cast<TType *>(nullptr), static_cast<TType *>(nullptr)).GetSize();
			}

			static constexpr size_t GetAlign()
			{
				return IsOpaqueChecker(static_cast<TType *>(nullptr), static_cast<TType *>(nullptr)).GetAlign();
			}
		};
	}

	class OpaqueConstructor
	{
	public:
		template<class T, class... TArgs>
		static T *Construct(void *mem, TArgs&& ...args);
	};
}

namespace rkit
{
	template<class TType, class... TArgs>
	RKIT_NODISCARD UniquePtr<TType> New(TArgs&& ...args);

	template<class TType, class TDeleter, class TAlloc, class... TArgs>
	RKIT_NODISCARD UniquePtr<TType, TDeleter> NewWithAlloc(TAlloc &alloc, TArgs&& ...args);
}

#include "UniquePtr.h"
#include "Memory.h"

template<class T, class... TArgs>
T *rkit::OpaqueConstructor::Construct(void *mem, TArgs&& ...args)
{
	return new (mem) T(std::forward<TArgs>(args)...);
}

template<class TType, class TDeleter, class TAlloc, class... TArgs>
inline rkit::UniquePtr<TType, TDeleter> rkit::NewWithAlloc(TAlloc &alloc, TArgs&& ...args)
{
	using MemPtr_t = typename TDeleter::MemPtr_t;

	MemPtr_t mem = alloc.AllocateMemory(priv::NewSizeAlignResolver<TType>::GetSize());
	if (!TDeleter::IsPtrValid(mem))
		alloc.OutOfMemory();

	typedef TType *(*CtorFunction_t)(void *mem, TArgs&& ...args);

	const CtorFunction_t ctor = OpaqueConstructor::template Construct<TType, TArgs...>;

	TType *obj = nullptr;
#if !!RKIT_EXCEPTIONS
	try
	{
#endif
		obj = ctor(TDeleter::GetMem(mem), std::forward<TArgs>(args)...);
#if !!RKIT_EXCEPTIONS
	}
	catch (...)
	{
		TDeleter::DisposePtr(mem);
		throw;
	}
#endif

	return UniquePtr<TType, TDeleter>(obj, std::move(mem));
}

template<class TType, class... TArgs>
inline rkit::UniquePtr<TType> rkit::New(TArgs&& ...args)
{
	DefaultMemAllocator alloc;
	return NewWithAlloc<TType, DefaultDeleter, DefaultMemAllocator, TArgs...>(alloc, std::forward<TArgs>(args)...);
}
