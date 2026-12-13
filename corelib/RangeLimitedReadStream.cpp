#include "RangeLimitedReadStream.h"

#include <rkit/Core/Algorithm.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/CoreLib.h>

#include <utility>

namespace rkit
{
	RangeLimitedReadStream::RangeLimitedReadStream(rkit::CBUniquePtr<ISeekableReadStream> stream, FilePos_t startPos, FilePos_t length)
		: m_stream(std::move(stream))
		, m_filePos(0)
		, m_fileSize(length)
		, m_baseStreamStart(startPos)
	{
	}

	RangeLimitedReadStream::~RangeLimitedReadStream()
	{
	}

	Optional<size_t> RangeLimitedReadStream::ReadPartial(void *data, size_t count)
	{
		SeekStart(m_filePos);
		Optional<size_t> partialReadResult = m_stream->ReadPartial(data, count);

		if (!partialReadResult.IsSet())
			return false;

		m_filePos += static_cast<FilePos_t>(partialReadResult.Get());

		return partialReadResult;
	}

	bool RangeLimitedReadStream::SeekStart(FilePos_t pos)
	{
		if (pos > m_fileSize)
			return false;

		if (!m_stream->SeekStart(pos + m_baseStreamStart))
			return false;

		m_filePos = pos;

		return true;
	}

	bool RangeLimitedReadStream::SeekCurrent(FileOffset_t offset)
	{
		if (offset < 0)
		{
			FilePos_t backwardDist = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(offset);
			if (backwardDist > m_filePos)
				return false;

			return SeekStart(m_filePos - backwardDist);
		}
		else
		{
			FilePos_t distRemaining = m_fileSize - m_filePos;

			if (static_cast<FilePos_t>(offset) > distRemaining)
				return false;

			return SeekStart(m_filePos - static_cast<FilePos_t>(offset));
		}
	}

	bool RangeLimitedReadStream::SeekEnd(FileOffset_t offset)
	{
		if (offset <= 0)
		{
			FilePos_t backwardDist = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(offset);
			if (backwardDist > m_fileSize)
				return false;

			return SeekStart(m_filePos - backwardDist);
		}
		else
			return false;
	}

	FilePos_t RangeLimitedReadStream::Tell() const
	{
		return m_filePos;
	}

	FilePos_t RangeLimitedReadStream::GetSize() const
	{
		return m_fileSize;
	}
}

namespace rkit::io
{
	CBUniquePtr<ISeekableReadStream> RKIT_CORELIB_API CreateRangeLimitedReadStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadStream> stream, FilePos_t startPos, FilePos_t endPos)
	{
		return NewWithAlloc<RangeLimitedReadStream, CallbackDeleter>(memAlloc, std::move(stream), startPos, endPos);
	}
}
