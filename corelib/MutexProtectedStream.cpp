#include "MutexProtectedStream.h"

#include <rkit/Core/Algorithm.h>
#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Mutex.h>
#include <rkit/Core/MutexLock.h>
#include <rkit/Core/NewDelete.h>

#include <utility>

namespace rkit
{
	MutexProtectedStreamShared::MutexProtectedStreamShared(ICallbackMemAllocator &memAlloc, CBUniquePtr<IBaseStream> &&baseStream, CBUniquePtr<IMutex> &&mutex, ISeekableStream *seek, IReadStream *read, IWriteStream *write, ISeekableWriteStream *seekableWrite)
		: m_memAlloc(memAlloc)
		, m_baseStream(std::move(baseStream))
		, m_seek(seek)
		, m_read(read)
		, m_write(write)
		, m_seekableWrite(seekableWrite)
		, m_refCount(1)
		, m_mutex(std::move(mutex))
	{
	}

	Optional<size_t> MutexProtectedStreamShared::ReadPartial(FilePos_t startPos, void *data, size_t count)
	{
		MutexLock lock(*m_mutex);

		if (!m_seek->SeekStart(startPos))
			return Optional<size_t>();
		return m_read->ReadPartial(data, count);
	}

	Optional<size_t> MutexProtectedStreamShared::WritePartial(FilePos_t startPos, const void *data, size_t count)
	{
		MutexLock lock(*m_mutex);

		if (!m_seek->SeekStart(startPos))
			return Optional<size_t>();

		return m_write->WritePartial(data, count);
	}

	bool MutexProtectedStreamShared::Flush()
	{
		MutexLock lock(*m_mutex);

		return m_write->Flush();
	}

	Optional<FilePos_t> MutexProtectedStreamShared::GetSize() const
	{
		MutexLock lock(*m_mutex);

		return m_seek->GetSize();
	}

	bool MutexProtectedStreamShared::Truncate(FilePos_t newSize)
	{
		MutexLock lock(*m_mutex);

		return m_seekableWrite->Truncate(newSize);
	}

	CBUniquePtr<ISeekableReadStream> MutexProtectedStreamShared::CreateReadStream()
	{
		return NewWithAlloc<MutexProtectedStream, CallbackDeleter, ICallbackMemAllocator>(m_memAlloc, this);
	}

	CBUniquePtr<ISeekableWriteStream> MutexProtectedStreamShared::CreateWriteStream()
	{
		return NewWithAlloc<MutexProtectedStream, CallbackDeleter, ICallbackMemAllocator>(m_memAlloc, this);
	}

	CBUniquePtr<ISeekableReadWriteStream> MutexProtectedStreamShared::CreateReadWriteStream()
	{
		return NewWithAlloc<MutexProtectedStream, CallbackDeleter, ICallbackMemAllocator>(m_memAlloc, this);
	}

	void MutexProtectedStreamShared::SetSelfPtr(CallbackDeleter::MemPtr_t memPtr)
	{
		m_selfPtr = memPtr;
	}

	void MutexProtectedStreamShared::AddRef()
	{
		m_refCount.fetch_add(1);
	}

	void MutexProtectedStreamShared::ReleaseRef()
	{
		if (m_refCount.fetch_sub(1) == 1)
		{
			CBUniquePtr<MutexProtectedStreamShared> selfWrapper(this, m_selfPtr);
			(void)selfWrapper;
		}
	}


	MutexProtectedStreamWrapper::MutexProtectedStreamWrapper(MutexProtectedStreamShared *shared)
		: m_shared(shared)
	{
	}

	MutexProtectedStreamWrapper::~MutexProtectedStreamWrapper()
	{
		m_shared->ReleaseRef();
	}

	Optional<size_t> MutexProtectedStreamWrapper::ReadPartial(FilePos_t startPos, void *data, size_t count)
	{
		return m_shared->ReadPartial(startPos, data, count);
	}

	Optional<size_t> MutexProtectedStreamWrapper::WritePartial(FilePos_t startPos, const void *data, size_t count)
	{
		return m_shared->WritePartial(startPos, data, count);
	}

	bool MutexProtectedStreamWrapper::Flush()
	{
		return m_shared->Flush();
	}

	Optional<FilePos_t> MutexProtectedStreamWrapper::GetSize() const
	{
		return m_shared->GetSize();
	}

	CBUniquePtr<ISeekableReadStream> MutexProtectedStreamWrapper::CreateReadStream()
	{
		return m_shared->CreateReadStream();
	}

	CBUniquePtr<ISeekableWriteStream> MutexProtectedStreamWrapper::CreateWriteStream()
	{
		return m_shared->CreateWriteStream();
	}

	CBUniquePtr<ISeekableReadWriteStream> MutexProtectedStreamWrapper::CreateReadWriteStream()
	{
		return m_shared->CreateReadWriteStream();
	}

	bool MutexProtectedStreamWrapper::Truncate(FilePos_t newSize)
	{
		return m_shared->Truncate(newSize);
	}

	MutexProtectedStream::MutexProtectedStream(MutexProtectedStreamShared *streamShared)
		: m_filePos(0)
		, m_baseStream(streamShared)
	{
		m_baseStream->AddRef();
	}

	MutexProtectedStream::~MutexProtectedStream()
	{
		m_baseStream->ReleaseRef();
	}

	Optional<size_t> MutexProtectedStream::ReadPartial(void *data, size_t count)
	{
		Optional<size_t> countRead = m_baseStream->ReadPartial(m_filePos, data, count);

		if (countRead.IsSet())
			m_filePos += static_cast<FilePos_t>(countRead.Get());

		return countRead;
	}

	Optional<size_t> MutexProtectedStream::WritePartial(const void *data, size_t count)
	{
		Optional<size_t> countWritten = m_baseStream->WritePartial(m_filePos, data, count);

		if (countWritten.IsSet())
			m_filePos += static_cast<FilePos_t>(countWritten.Get());

		return countWritten;
	}

	bool MutexProtectedStream::Flush()
	{
		return m_baseStream->Flush();
	}

	bool MutexProtectedStream::SeekStart(FilePos_t pos)
	{
		Optional<FilePos_t> fileSize = m_baseStream->GetSize();

		if (!fileSize.IsSet())
			return false;

		if (pos > fileSize.Get())
			return false;

		m_filePos = pos;
		return true;
	}

	bool MutexProtectedStream::SeekCurrent(FileOffset_t offset)
	{
		if (offset < 0)
		{
			FilePos_t backwardDist = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(offset);
			if (backwardDist > m_filePos)
				return false;

			m_filePos -= backwardDist;
		}
		else
		{
			Optional<FilePos_t> fileSize = m_baseStream->GetSize();
			if (!fileSize.IsSet())
				return false;

			FilePos_t distRemaining = fileSize.Get() - m_filePos;

			if (static_cast<FilePos_t>(offset) > distRemaining)
				return false;

			m_filePos += static_cast<FilePos_t>(offset);
		}

		return true;
	}

	bool MutexProtectedStream::SeekEnd(FileOffset_t offset)
	{
		if (offset <= 0)
		{
			Optional<FilePos_t> fileSize = m_baseStream->GetSize();

			if (!fileSize.IsSet())
				return false;

			FilePos_t backwardDist = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(offset);
			if (backwardDist > fileSize.Get())
				return false;

			m_filePos = fileSize.Get() - backwardDist;

			return true;
		}
		else
			return false;
	}

	Optional<FilePos_t> MutexProtectedStream::Tell() const
	{
		return m_filePos;
	}

	Optional<FilePos_t> MutexProtectedStream::GetSize() const
	{
		return m_baseStream->GetSize();
	}

	bool MutexProtectedStream::Truncate(FilePos_t newSize)
	{
		return m_baseStream->Truncate(newSize);
	}
}

namespace rkit::io
{
	static void DeleteMutexProtectedStreamWrapper(MutexProtectedStreamWrapper *obj, void *)
	{
	}

	static CBUniquePtr<MutexProtectedStreamWrapper> WrapMutexProtectedStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<IBaseStream> &&baseStream, ISeekableStream *seek, IReadStream *read, IWriteStream *write, ISeekableWriteStream *seekableWrite)
	{
		CBUniquePtr<IMutex> mutex = CreateMutex(memAlloc);

		CBUniquePtr<MutexProtectedStreamShared> sharedInitialPtr =
			NewWithAlloc<MutexProtectedStreamShared, CallbackDeleter, ICallbackMemAllocator>(
				memAlloc,
				memAlloc,
				std::move(baseStream),
				std::move(mutex),
				seek,
				read,
				write,
				seekableWrite);

		MutexProtectedStreamShared *shared = sharedInitialPtr.Get();
		CallbackDeleter::MemPtr_t memPtr = sharedInitialPtr.GetMem();

		// With exceptions enabled, if this faults, then sharedInitialPtr will be deleted
		// without the wrapper being constructed, so it will not decref and double-delete
		CBUniquePtr<MutexProtectedStreamWrapper> wrapper =
			NewWithAlloc<MutexProtectedStreamWrapper, CallbackDeleter, ICallbackMemAllocator>(
				memAlloc,
				shared);

		sharedInitialPtr.Detach();
		shared->SetSelfPtr(memPtr);

		return wrapper;
	}

	CBUniquePtr<IMutexProtectedReadStream> RKIT_CORELIB_API CreateMutexProtectedReadStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadStream> stream)
	{
		ISeekableStream *seek = stream.Get();
		IReadStream *read = stream.Get();
		IWriteStream *write = nullptr;
		ISeekableWriteStream *seekableWrite = nullptr;
		return WrapMutexProtectedStream(memAlloc, std::move(stream), seek, read, write, seekableWrite);
	}

	CBUniquePtr<IMutexProtectedWriteStream> RKIT_CORELIB_API CreateMutexProtectedWriteStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableWriteStream> stream)
	{
		ISeekableStream *seek = nullptr;
		IReadStream *read = nullptr;
		IWriteStream *write = stream.Get();
		ISeekableWriteStream *seekableWrite = stream.Get();
		return WrapMutexProtectedStream(memAlloc, std::move(stream), seek, read, write, seekableWrite);
	}

	CBUniquePtr<IMutexProtectedReadWriteStream> RKIT_CORELIB_API CreateMutexProtectedReadWriteStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadWriteStream> stream)
	{
		ISeekableStream *seek = stream.Get();
		IReadStream *read = stream.Get();
		IWriteStream *write = stream.Get();
		ISeekableWriteStream *seekableWrite = stream.Get();
		return WrapMutexProtectedStream(memAlloc, std::move(stream), seek, read, write, seekableWrite);
	}

}
