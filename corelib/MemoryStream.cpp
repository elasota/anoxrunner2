#include <rkit/Core/CoreLib.h>

#include <rkit/Core/Algorithm.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/Span.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/UniquePtr.h>

namespace rkit::io
{
	class MemStream final : public ISeekableReadWriteStream
	{
	public:
		MemStream() = delete;
		explicit MemStream(rkit::Span<uint8_t> span);

		Optional<size_t> ReadPartial(void *data, size_t count) override;
		Optional<size_t> WritePartial(const void *data, size_t count) override;
		bool Flush() override;

		bool SeekStart(FilePos_t pos) override;
		bool SeekCurrent(FileOffset_t pos) override;
		bool SeekEnd(FileOffset_t pos) override;

		FilePos_t Tell() const override;
		FilePos_t GetSize() const override;

		bool Truncate(FilePos_t size) override;

	private:
		rkit::Span<uint8_t> m_span;
		size_t m_pos = 0;
	};

	MemStream::MemStream(rkit::Span<uint8_t> span)
		: m_span(span)
	{
	}


	Optional<size_t> MemStream::ReadPartial(void *data, size_t count)
	{
		count = rkit::Min(count, m_span.Count() - m_pos);
		rkit::CopySpanNonOverlapping(rkit::Span<uint8_t>(static_cast<uint8_t *>(data), count), m_span.SubSpan(m_pos, count));
		m_pos += count;

		return count;
	}

	Optional<size_t> MemStream::WritePartial(const void *data, size_t count)
	{
		count = rkit::Min(count, m_span.Count() - m_pos);
		rkit::CopySpanNonOverlapping(m_span.SubSpan(m_pos, count), rkit::Span<const uint8_t>(static_cast<const uint8_t *>(data), count));
		m_pos += count;

		return count;
	}

	bool MemStream::Flush()
	{
		return true;
	}

	bool MemStream::SeekStart(FilePos_t pos)
	{
		if (pos > m_span.Count())
			return false;

		m_pos = static_cast<size_t>(pos);

		return true;
	}

	bool MemStream::SeekCurrent(FileOffset_t pos)
	{
		if (pos >= 0)
		{
			const FilePos_t absPos = pos;

			if (absPos > m_span.Count() - m_pos)
				return false;

			m_pos += absPos;
		}
		else
		{
			const FilePos_t absPos = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(pos);
			if (absPos > m_pos)
				return false;

			m_pos -= absPos;
		}

		return true;
	}

	bool MemStream::SeekEnd(FileOffset_t pos)
	{
		if (pos > 0)
			return false;

		const FilePos_t absPos = rkit::ToUnsignedAbs<FileOffset_t, FilePos_t>(pos);
		if (absPos > m_span.Count())
			return false;

		m_pos = m_span.Count() - absPos;

		return true;
	}

	FilePos_t MemStream::Tell() const
	{
		return m_pos;
	}

	FilePos_t MemStream::GetSize() const
	{
		return m_span.Count();
	}

	bool MemStream::Truncate(FilePos_t size)
	{
		if (size > m_span.Count())
			return false;

		m_span = m_span.SubSpan(0, size);

		if (m_pos > size)
			m_pos = size;

		return true;
	}

	RKIT_CORELIB_API CBUniquePtr<ISeekableReadStream> CreateMemoryReadStream(ICallbackMemAllocator &memAlloc, rkit::Span<const uint8_t> contents)
	{
		return CreateMemoryReadWriteStream(memAlloc, contents.ConstCast<uint8_t>());
	}

	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<ISeekableReadWriteStream> CreateMemoryReadWriteStream(ICallbackMemAllocator &memAlloc, rkit::Span<uint8_t> contents)
	{
		return rkit::NewWithAlloc<MemStream, CallbackDeleter>(memAlloc, contents);
	}
}

