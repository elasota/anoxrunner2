#pragma once

#include <rkit/Core/Stream.h>
#include <rkit/Core/UniquePtr.h>

#include <atomic>

namespace rkit
{
	struct ISeekableStream;
	struct IReadStream;
	struct IWriteStream;
	struct IBaseStream;
	struct IMutex;

	class MutexProtectedStreamShared
	{
	public:
		MutexProtectedStreamShared(ICallbackMemAllocator &memAlloc, CBUniquePtr<IBaseStream> &&baseStream, CBUniquePtr<IMutex> &&mutex, ISeekableStream *seek, IReadStream *read, IWriteStream *write, ISeekableWriteStream *seekableWrite);

		Optional<size_t> ReadPartial(FilePos_t startPos, void *data, size_t count);
		Optional<size_t> WritePartial(FilePos_t startPos, const void *data, size_t count);
		bool Flush();

		Optional<FilePos_t> GetSize() const;

		CBUniquePtr<ISeekableReadStream> CreateReadStream();
		CBUniquePtr<ISeekableWriteStream> CreateWriteStream();
		CBUniquePtr<ISeekableReadWriteStream> CreateReadWriteStream();

		bool Truncate(FilePos_t newSize);

		void SetSelfPtr(CallbackDeleter::MemPtr_t memPtr);

		void AddRef();
		void ReleaseRef();

	private:
		ICallbackMemAllocator &m_memAlloc;
		CBUniquePtr<IMutex> m_mutex;
		CBUniquePtr<IBaseStream> m_baseStream;
		ISeekableWriteStream *m_seekableWrite;
		ISeekableStream *m_seek;
		IReadStream *m_read;
		IWriteStream *m_write;

		std::atomic<size_t> m_refCount;
		CallbackDeleter::MemPtr_t m_selfPtr;
	};

	class MutexProtectedStreamWrapper : public IMutexProtectedReadWriteStream
	{
	public:
		explicit MutexProtectedStreamWrapper(MutexProtectedStreamShared *shared);
		~MutexProtectedStreamWrapper();

		Optional<size_t> ReadPartial(FilePos_t startPos, void *data, size_t count) override;
		Optional<size_t> WritePartial(FilePos_t startPos, const void *data, size_t count) override;
		bool Flush() override;

		Optional<FilePos_t> GetSize() const override;

		CBUniquePtr<ISeekableReadStream> CreateReadStream() override;
		CBUniquePtr<ISeekableWriteStream> CreateWriteStream() override;
		CBUniquePtr<ISeekableReadWriteStream> CreateReadWriteStream() override;

		bool Truncate(FilePos_t newSize) override;

	private:
		MutexProtectedStreamShared *m_shared;
	};

	class MutexProtectedStream : public ISeekableReadWriteStream
	{
	public:
		explicit MutexProtectedStream(MutexProtectedStreamShared *streamWrapper);
		~MutexProtectedStream();

		Optional<size_t> ReadPartial(void *data, size_t count) override;
		Optional<size_t> WritePartial(const void *data, size_t count) override;
		bool Flush() override;

		bool SeekStart(FilePos_t pos) override;
		bool SeekCurrent(FileOffset_t pos) override;
		bool SeekEnd(FileOffset_t pos) override;

		Optional<FilePos_t> Tell() const override;
		Optional<FilePos_t> GetSize() const override;

		bool Truncate(FilePos_t newSize) override;

	private:
		MutexProtectedStreamShared *m_baseStream;
		FilePos_t m_filePos;
	};
}
