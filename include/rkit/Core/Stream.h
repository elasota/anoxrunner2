#pragma once

#include "CoreDefs.h"
#include "CoreProtos.h"

namespace rkit
{
	struct IBaseStream
	{
		virtual ~IBaseStream() {}
	};

	struct IReadStream : public virtual IBaseStream
	{
		virtual ~IReadStream() {}

		RKIT_NODISCARD virtual Optional<size_t> ReadPartial(void *data, size_t count) = 0;
		RKIT_NODISCARD bool ReadAll(void *data, size_t count);

		template<class T>
		RKIT_NODISCARD bool ReadOneBinaryTo(T &value);

		template<class T>
		RKIT_NODISCARD Optional<T> ReadOneBinary();

		template<class T>
		RKIT_NODISCARD bool ReadAllSpan(Span<T> span);
	};

	struct IWriteStream : public virtual IBaseStream
	{
		virtual ~IWriteStream() {}

		RKIT_NODISCARD virtual Optional<size_t> WritePartial(const void *data, size_t count) = 0;
		RKIT_NODISCARD bool WriteAll(const void *data, size_t count);

		template<class T>
		RKIT_NODISCARD bool WriteOneBinary(const T &object);

		template<class T>
		RKIT_NODISCARD bool WriteAllSpan(const rkit::Span<T> &span);

		RKIT_NODISCARD virtual bool Flush() = 0;
	};

	struct ISeekableStream : public virtual IBaseStream
	{
		virtual ~ISeekableStream() {}

		RKIT_NODISCARD virtual bool SeekStart(FilePos_t pos) = 0;
		RKIT_NODISCARD virtual bool SeekCurrent(FileOffset_t pos) = 0;
		RKIT_NODISCARD virtual bool SeekEnd(FileOffset_t pos) = 0;

		RKIT_NODISCARD virtual FilePos_t Tell() const = 0;
		RKIT_NODISCARD virtual FilePos_t GetSize() const = 0;
	};

	struct IReadWriteStream : public virtual IReadStream, public virtual IWriteStream
	{
	};

	struct ISeekableReadStream : public virtual IReadStream, public virtual ISeekableStream
	{
	};

	struct ISeekableWriteStream : public virtual IWriteStream, public virtual ISeekableStream
	{
		RKIT_NODISCARD virtual bool Truncate(FilePos_t size) = 0;
	};

	struct ISeekableReadWriteStream : public virtual ISeekableReadStream, public virtual ISeekableWriteStream, public virtual IReadWriteStream
	{
	};

	struct IMutexProtectedStream
	{
		virtual ~IMutexProtectedStream() {}

		virtual FilePos_t GetSize() const = 0;
	};

	struct IMutexProtectedReadStream : public virtual IMutexProtectedStream
	{
		RKIT_NODISCARD virtual CBUniquePtr<ISeekableReadStream> CreateReadStream() = 0;
		RKIT_NODISCARD virtual Optional<size_t> ReadPartial(FilePos_t startPos, void *data, size_t count) = 0;
	};

	struct IMutexProtectedWriteStream : public virtual IMutexProtectedStream
	{
		RKIT_NODISCARD virtual CBUniquePtr<ISeekableWriteStream> CreateWriteStream() = 0;
		RKIT_NODISCARD virtual Optional<size_t> WritePartial(FilePos_t startPos, const void *data, size_t count) = 0;
		RKIT_NODISCARD virtual bool Flush() = 0;
		RKIT_NODISCARD virtual bool Truncate(FilePos_t newSize) = 0;
	};

	struct IMutexProtectedReadWriteStream : public virtual IMutexProtectedReadStream, public virtual IMutexProtectedWriteStream
	{
		RKIT_NODISCARD virtual CBUniquePtr<ISeekableReadWriteStream> CreateReadWriteStream() = 0;
	};
}

#include "Optional.h"
#include "Span.h"

inline bool rkit::IReadStream::ReadAll(void *data, size_t count)
{
	Optional<size_t> countRead = ReadPartial(data, count);

	return countRead.IsSet() && countRead.Get() == count;
}

inline bool rkit::IWriteStream::WriteAll(const void *data, size_t count)
{
	Optional<size_t> countWritten = this->WritePartial(data, count);

	return countWritten.IsSet() && countWritten.Get() == count;
}


template<class T>
inline bool rkit::IWriteStream::WriteOneBinary(const T &object)
{
	return WriteAll(&object, sizeof(T));
}

template<class T>
bool rkit::IWriteStream::WriteAllSpan(const rkit::Span<T> &span)
{
	if (span.Count() == 0)
		return true;

	return WriteAll(span.Ptr(), span.Count() * sizeof(T));
}

template<class T>
RKIT_NODISCARD bool rkit::IReadStream::ReadOneBinaryTo(T &value)
{
	return this->ReadAll(&value, sizeof(T));
}

template<class T>
inline rkit::Optional<T> rkit::IReadStream::ReadOneBinary()
{
	T object = {};
	if (!this->ReadAll(&object, sizeof(T)))
		return Optional<T>();

	return Optional<T>(std::move(object));
}


template<class T>
inline bool rkit::IReadStream::ReadAllSpan(rkit::Span<T> span)
{
	if (span.Count() == 0)
		return true;

	return this->ReadAll(span.Ptr(), span.Count() * sizeof(T));
}
