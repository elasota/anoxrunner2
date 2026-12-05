#pragma once

#include "CoreProtos.h"
#include "RKitAssert.h"

#include <cstddef>
#include <limits>

namespace rkit::priv
{
	template<class T>
	struct VectorItemCopier
	{
		static void Construct(T *dest, const T &src);
		static void Assign(T *dest, const T &src);
	};

	template<class T>
	struct VectorItemMover
	{
		static void Construct(T *dest, T &src);
		static void Assign(T *dest, T &src);
	};
}

namespace rkit
{
	template<class T>
	class Vector
	{
	public:
		typedef SpanIterator<T> Iterator_t;
		typedef SpanIterator<const T> ConstIterator_t;

		Vector();
		Vector(Vector &&) noexcept;
		~Vector();

		void RemoveRange(size_t firstArg, size_t numArgs);
		void RemoveAtIndex(size_t index);
		void RemoveAt(Iterator_t it);
		void ResetAndResize(size_t size);
		void Resize(size_t size);
		void Reserve(size_t size);
		void ShrinkToSize(size_t size);

		void InsertAt(size_t index, const T &item);
		void InsertAt(size_t index, T &&item);
		void InsertAt(size_t index, const Span<const T> &items);
		void InsertAtMove(size_t index, const Span<T> &items);

		void Append(const T &item);
		void Append(T &&item);
		void Append(const Span<const T> &items);
		void AppendMove(const Span<T> &items);

		T &First();
		const T &First() const;

		T &Last();
		const T &Last() const;

		void Reset();

		T *GetBuffer();
		const T *GetBuffer() const;

		size_t Count() const;

		Span<T> ToSpan();
		Span<const T> ToSpan() const;

		T &operator[](size_t index);
		const T &operator[](size_t index) const;

		Vector &operator=(Vector &&other) noexcept;

		Iterator_t begin();
		ConstIterator_t begin() const;

		Iterator_t end();
		ConstIterator_t end() const;

	private:
		Vector(const Vector &) = delete;
		Vector &operator=(const Vector &) = delete;

		template<class TBehavior, class TSrcItem>
		void InsertWithBehavior(size_t index, const Span<TSrcItem> &items);

		void Reallocate(size_t newCapacity);
		void EnsureCapacityForOneMore();
		void EnsureCapacityForMore(size_t extra);

		T *m_arr;
		size_t m_count;
		size_t m_capacity;
	};
}

#include "Memory.h"
#include "Span.h"

#include <new>
#include <utility>

namespace rkit { namespace priv {

	template<class T>
	void VectorItemCopier<T>::Construct(T *dest, const T &src)
	{
		new (dest) T(src);
	}

	template<class T>
	void VectorItemCopier<T>::Assign(T *dest, const T &src)
	{
		(*dest) = src;
	}

	template<class T>
	void VectorItemMover<T>::Construct(T *dest, T &src)
	{
		new (dest) T(std::move(src));
	}

	template<class T>
	void VectorItemMover<T>::Assign(T *dest, T &src)
	{
		(*dest) = std::move(src);
	}
} }

namespace rkit
{
	template<class T>
	inline Vector<T>::Vector()
		: m_count(0)
		, m_capacity(0)
		, m_arr(nullptr)
	{
	}

	template<class T>
	inline Vector<T>::Vector(Vector<T> &&other) noexcept
		: m_count(other.m_count)
		, m_capacity(other.m_capacity)
		, m_arr(other.m_arr)
	{
		other.m_count = 0;
		other.m_capacity = 0;
		other.m_arr = nullptr;
	}

	template<class T>
	Vector<T>::~Vector()
	{
		Reset();
	}

	template<class T>
	void Vector<T>::RemoveRange(size_t firstIndex, size_t numElements)
	{
		if (numElements == 0)
			return;

		RKIT_ASSERT(firstIndex <= m_count);
		RKIT_ASSERT(numElements <= (m_count - firstIndex));

		size_t indexAfterLast = firstIndex + numElements;
		size_t numElementsToMove = m_count - indexAfterLast;

		size_t count = m_count;
		T *arr = m_arr;
		for (size_t i = 0; i < numElementsToMove; i++)
			arr[i + firstIndex] = std::move(arr[i + indexAfterLast]);

		for (size_t i = 0; i < numElements; i++)
			arr[count - 1 - i].~T();

		m_count -= numElements;
	}

	template<class T>
	void Vector<T>::RemoveAtIndex(size_t index)
	{
		RemoveRange(index, 1);
	}

	template<class T>
	void Vector<T>::RemoveAt(Iterator_t it)
	{
		RemoveAtIndex(it - begin());
	}

	template<class T>
	void Vector<T>::Resize(size_t size)
	{
		constexpr size_t kMaxSize = std::numeric_limits<size_t>::max() / sizeof(T);

		if (size > kMaxSize)
			OutOfMemory();

		if (m_capacity < size)
			Reallocate(size);

		size_t initialCount = m_count;

		T *arr = m_arr;
		size_t count = initialCount;
		while (size < count)
		{
			--count;
			arr[count].~T();
		}

#if !!RKIT_EXCEPTIONS
		try
		{
#endif
			while (size > count)
			{
				new (arr + count) T();
				++count;
			}
#if !!RKIT_EXCEPTIONS
		}
		catch (...)
		{
			while (count > initialCount)
				arr[count].~T();

			throw;
		}
#endif

		m_count = count;
	}

	template<class T>
	void Vector<T>::ResetAndResize(size_t size)
	{
		Reset();

		constexpr size_t kMaxCount = std::numeric_limits<size_t>::max() / sizeof(T);

		if (size > kMaxCount)
			OutOfMemory();

		void *newMem = AllocateMemory(size * sizeof(T));
		if (!newMem)
			OutOfMemory();

		T *newArr = static_cast<T *>(newMem);

		m_arr = newArr;
		m_capacity = size;
		m_count = 0;

		size_t count = 0;
#if !!RKIT_EXCEPTIONS
		try
		{
#endif
			while (count < size)
			{
				new (newArr + count) T();
				++count;
			}
#if !!RKIT_EXCEPTIONS
		}
		catch (...)
		{
			while (count > 0)
			{
				--count;
				newArr[count].~T();
			}
			throw;
		}
#endif

		m_count = count;
	}

	template<class T>
	void Vector<T>::Reserve(size_t size)
	{
		if (m_capacity < size)
			Reallocate(size);
	}

	template<class T>
	void Vector<T>::ShrinkToSize(size_t size)
	{
		RKIT_ASSERT(size <= m_count);

		if (size > m_count)
			size = m_count;

		while (size < m_count)
		{
			m_count--;
			m_arr[m_count].~T();
		}
	}

	template<class T>
	void Vector<T>::InsertAt(size_t index, const T &item)
	{
		return InsertAt(index, Span<const T>(&item, 1));
	}

	template<class T>
	void Vector<T>::InsertAt(size_t index, T &&item)
	{
		return InsertAtMove(index, Span<T>(&item, 1));
	}

	template<class T>
	void Vector<T>::InsertAt(size_t index, const Span<const T> &items)
	{
		return InsertWithBehavior<priv::VectorItemCopier<T>>(index, items);
	}

	template<class T>
	void Vector<T>::InsertAtMove(size_t index, const Span<T> &items)
	{
		return InsertWithBehavior<priv::VectorItemMover<T>>(index, items);
	}

	template<class T>
	void Vector<T>::Append(const T &item)
	{
		return InsertAt(m_count, item);
	}

	template<class T>
	void Vector<T>::Append(T &&item)
	{
		return InsertAt(m_count, std::move(item));
	}

	template<class T>
	void Vector<T>::Append(const Span<const T> &items)
	{
		return InsertAt(m_count, items);
	}

	template<class T>
	void Vector<T>::AppendMove(const Span<T> &items)
	{
		return InsertAtMove(m_count, items);
	}

	template<class T>
	T &Vector<T>::First()
	{
		RKIT_ASSERT(m_count > 0);
		return m_arr[0];
	}

	template<class T>
	const T &Vector<T>::First() const
	{
		RKIT_ASSERT(m_count > 0);
		return m_arr[0];
	}

	template<class T>
	T &Vector<T>::Last()
	{
		RKIT_ASSERT(m_count > 0);
		return m_arr[m_count - 1];
	}

	template<class T>
	const T &Vector<T>::Last() const
	{
		RKIT_ASSERT(m_count > 0);
		return m_arr[m_count - 1];
	}

	template<class T>
	template<class TBehavior, class TSrcItem>
	void Vector<T>::InsertWithBehavior(size_t index, const Span<TSrcItem> &items)
	{
		RKIT_ASSERT(index <= m_count);

		T *oldArr = m_arr;
		const size_t oldCount = m_count;

		TSrcItem *itemsPtr = items.Ptr();
		const size_t itemsCount = items.Count();

		if (oldCount > 0 && itemsPtr >= oldArr && itemsPtr < (oldArr + oldCount))
		{
			// Inserting existing items
			size_t srcIndex = itemsPtr - oldArr;
			EnsureCapacityForMore(itemsCount);

			itemsPtr = m_arr + srcIndex;

			if (srcIndex >= index)
				itemsPtr += itemsCount;
		}
		else
		{
			EnsureCapacityForMore(itemsCount);
		}

		T *newArr = m_arr;
		const size_t newCount = m_count + itemsCount;

		const size_t relocateCount = oldCount - index;
		const size_t relocateConstructCount = (itemsCount < relocateCount) ? itemsCount : relocateCount;
		const size_t relocateConstructStop = newCount - relocateConstructCount;
		const size_t relocateAssignStop = newCount - relocateCount;

		size_t relocatePos = newCount;
		while (relocatePos > relocateConstructStop)
		{
			relocatePos--;
			new (newArr + relocatePos) T(std::move(newArr[relocatePos - itemsCount]));
		}
		while (relocatePos > relocateAssignStop)
		{
			relocatePos--;
			newArr[relocatePos] = std::move(newArr[relocatePos - itemsCount]);
		}

		size_t assignCount = oldCount - index;
		size_t constructCount = 0;

		if (assignCount > itemsCount)
			assignCount = itemsCount;

		size_t i = 0;

#if !!RKIT_EXCEPTIONS
		try
		{
#endif
			while (i < assignCount)
			{
				TBehavior::Assign(&newArr[index + i], itemsPtr[i]);
				i++;
			}

			while (i < itemsCount)
			{
				TBehavior::Construct(&newArr[index + i], itemsPtr[i]);
				i++;
			}
#if !!RKIT_EXCEPTIONS
		}
		catch (...)
		{
			while (i >= assignCount)
			{
				--i;
				newArr[index + i].~T();
			}

			while (relocatePos <= relocateConstructStop)
			{
				newArr[relocatePos - itemsCount] = std::move(newArr[relocatePos]);
				++relocatePos;
			}
			while (relocatePos <= newCount)
			{
				newArr[relocatePos - itemsCount] = std::move(newArr[relocatePos]);
				newArr[relocatePos].~T();
				++relocatePos;
			}

			throw;
		}
#endif

		m_count = newCount;
	}

	template<class T>
	void Vector<T>::Reset()
	{
		if (m_arr)
		{
			T *arr = m_arr;
			size_t count = m_count;

			for (size_t i = 0; i < count; i++)
			{
				T *deletePtr = arr + (count - 1 - i);
				deletePtr->~T();
			}

			ReleaseMemory(m_arr);
		}

		m_arr = nullptr;
		m_count = 0;
		m_capacity = 0;
	}

	template<class T>
	T *Vector<T>::GetBuffer()
	{
		return m_arr;
	}

	template<class T>
	const T *Vector<T>::GetBuffer() const
	{
		return m_arr;
	}

	template<class T>
	size_t Vector<T>::Count() const
	{
		return m_count;
	}

	template<class T>
	void Vector<T>::Reallocate(size_t newCapacity)
	{
		constexpr size_t kMaxCount = std::numeric_limits<size_t>::max() / sizeof(T);

		if (newCapacity > kMaxCount)
			OutOfMemory();

		void *newMem = AllocateMemory(newCapacity * sizeof(T));
		if (!newMem)
			OutOfMemory();

		T *newArr = static_cast<T *>(newMem);
		size_t count = m_count;

		for (size_t i = 0; i < count; i++)
			new (newArr + i) T(static_cast<T &&>(m_arr[i]));

		for (size_t i = 0; i < count; i++)
			m_arr[count - 1 - i].~T();

		ReleaseMemory(m_arr);

		m_arr = newArr;

		m_capacity = newCapacity;
	}

	template<class T>
	void Vector<T>::EnsureCapacityForOneMore()
	{
		if (m_count < m_capacity)
			return;

		constexpr size_t kMaxCount = std::numeric_limits<size_t>::max() / sizeof(T);
		const size_t kInitialAllocSize = 8;

		if (m_capacity == kMaxCount)
			OutOfMemory();

		const size_t maxCountToAdd = kMaxCount - m_capacity;

		size_t countToAdd = m_capacity / 2u;
		if (countToAdd < kInitialAllocSize)
			countToAdd = kInitialAllocSize;

		if (countToAdd > maxCountToAdd)
			countToAdd = maxCountToAdd;

		if (countToAdd < kInitialAllocSize)
			OutOfMemory();

		return Reallocate(m_capacity + countToAdd);
	}

	template<class T>
	void Vector<T>::EnsureCapacityForMore(size_t extra)
	{
		if (m_capacity - m_count >= extra)
			return;

		if (extra == 1)
			return EnsureCapacityForOneMore();

		constexpr size_t kMaxCount = std::numeric_limits<size_t>::max() / sizeof(T);
		const size_t kInitialAllocSize = 8;

		const size_t maxCountToAdd = kMaxCount - m_capacity;

		if (maxCountToAdd < extra)
			OutOfMemory();

		size_t countToAdd = m_capacity / 2u;

		if (countToAdd < extra)
			countToAdd = extra;

		if (countToAdd < kInitialAllocSize)
			countToAdd = kInitialAllocSize;

		if (countToAdd > maxCountToAdd)
			countToAdd = maxCountToAdd;

		return Reallocate(m_capacity + countToAdd);
	}

	template<class T>
	Span<T> Vector<T>::ToSpan()
	{
		return Span<T>(m_arr, m_count);
	}

	template<class T>
	Span<const T> Vector<T>::ToSpan() const
	{
		return Span<const T>(m_arr, m_count);
	}

	template<class T>
	T &Vector<T>::operator[](size_t index)
	{
		RKIT_ASSERT(index < m_count);
		return m_arr[index];
	}

	template<class T>
	const T &Vector<T>::operator[](size_t index) const
	{
		RKIT_ASSERT(index < m_count);
		return m_arr[index];
	}

	template<class T>
	Vector<T> &Vector<T>::operator=(Vector &&other) noexcept
	{
		Reset();

		m_arr = other.m_arr;
		m_count = other.m_count;
		m_capacity = other.m_capacity;

		other.m_arr = nullptr;
		other.m_count = 0;
		other.m_capacity = 0;

		return *this;
	}


	template<class T>
	typename Vector<T>::Iterator_t Vector<T>::begin()
	{
		return ToSpan().begin();
	}

	template<class T>
	typename Vector<T>::ConstIterator_t Vector<T>::begin() const
	{
		return ToSpan().begin();
	}

	template<class T>
	typename Vector<T>::Iterator_t Vector<T>::end()
	{
		return ToSpan().end();
	}

	template<class T>
	typename Vector<T>::ConstIterator_t Vector<T>::end() const
	{
		return ToSpan().end();
	}
}
