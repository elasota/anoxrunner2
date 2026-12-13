#include "DeflateDecompressStream.h"

#include <rkit/Core/Memory.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/UniquePtr.h>

#include <limits>
#include <zlib.h>

namespace rgame
{
	class DeflateDecompressStreamImpl final : public rkit::OpaqueImplementation<DeflateDecompressStream>
	{
	public:
		friend class rkit::OpaqueConstructor;

		explicit DeflateDecompressStreamImpl(rkit::CBUniquePtr<rkit::IReadStream> &&stream, rkit::ISeekableStream *seekable, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader);
		~DeflateDecompressStreamImpl();

		rkit::Optional<size_t> ReadPartial(void *data, size_t count);

		bool SeekStart(rkit::FilePos_t pos);
		bool SeekCurrent(rkit::FileOffset_t pos);
		bool SeekEnd(rkit::FileOffset_t pos);

		rkit::FilePos_t Tell() const;
		rkit::FilePos_t GetSize() const;

	private:
		static voidpf AllocCallback(voidpf opaque, uInt items, uInt size);
		static void FreeCallback(voidpf opaque, voidpf address);

		bool SeekRelativeTo(rkit::FilePos_t pos, rkit::FileOffset_t offset);
		bool RestartDecompression();

		static const size_t kBufferSize = 4096;

		rkit::CBUniquePtr<rkit::IReadStream> m_stream;
		rkit::ISeekableStream *m_seekable;

		uint8_t m_buffer[kBufferSize];

		z_stream m_zstream;
		bool m_streamInitialized;
		bool m_haveZlibHeader;

		rkit::FilePos_t m_filePos;
		rkit::Optional<rkit::FilePos_t> m_decompressedSize;
	};

	DeflateDecompressStreamImpl::DeflateDecompressStreamImpl(rkit::CBUniquePtr<rkit::IReadStream> &&stream, rkit::ISeekableStream *seekable, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader)
		: m_stream(std::move(stream))
		, m_seekable(seekable)
		, m_buffer{}
		, m_zstream{}
		, m_streamInitialized(false)
		, m_haveZlibHeader(haveZlibHeader)
		, m_filePos(0)
		, m_decompressedSize(decompressedSize)
	{
	}

	DeflateDecompressStreamImpl::~DeflateDecompressStreamImpl()
	{
		if (m_streamInitialized)
			inflateEnd(&m_zstream);
	}

	rkit::Optional<size_t> DeflateDecompressStreamImpl::ReadPartial(void *data, size_t count)
	{
		if (m_decompressedSize.IsSet())
		{
			const rkit::FilePos_t maxRead = m_decompressedSize.Get() - m_filePos;
			if (count > maxRead)
				count = static_cast<size_t>(maxRead);
		}

		Bytef *initialOut = static_cast<Bytef *>(data);

		if (!m_streamInitialized)
		{
			m_zstream.zalloc = AllocCallback;
			m_zstream.zfree = FreeCallback;
			m_zstream.opaque = this;

			m_zstream.avail_in = 0;
			m_zstream.next_in = m_buffer;

			int windowBits = m_haveZlibHeader ? 15 : -MAX_WBITS;
			if (inflateInit2(&m_zstream, windowBits) != Z_OK)
				return false;

			m_streamInitialized = true;
		}

		m_zstream.next_out = initialOut;

		for (;;)
		{
			const uInt outSizeLimit = 64 * 1024;

			Bytef *lastOutPtr = m_zstream.next_out;
			ptrdiff_t amountWritten = lastOutPtr - static_cast<Bytef *>(data);
			size_t availOut = count - static_cast<size_t>(amountWritten);

			if (availOut == 0)
			{
				m_filePos += count;
				return count;
			}

			if (availOut > outSizeLimit)
				m_zstream.avail_out = outSizeLimit;
			else
				m_zstream.avail_out = static_cast<uInt>(availOut);

			int inflateResult = inflate(&m_zstream, Z_NO_FLUSH);
			if (inflateResult < 0 && inflateResult != Z_BUF_ERROR)
				return rkit::Optional<size_t>();

			size_t numDecompressedBytes = static_cast<size_t>(m_zstream.next_out - initialOut);
			if (numDecompressedBytes == count)
			{
				m_filePos += count;
				return count;
			}

			if (inflateResult == Z_OK)
				continue;

			if (inflateResult == Z_STREAM_END || inflateResult == Z_BUF_ERROR)
			{
				rkit::Optional<size_t> amountCompressedRead = m_stream->ReadPartial(m_buffer, kBufferSize);

				if (!amountCompressedRead.IsSet())
					return rkit::Optional<size_t>();

				if (amountCompressedRead.Get() == 0)
				{
					size_t countRead = static_cast<size_t>(m_zstream.next_out - initialOut);
					m_filePos += countRead;
					return countRead;
				}

				m_zstream.next_in = m_buffer;
				m_zstream.avail_in = static_cast<uInt>(amountCompressedRead.Get());
			}
		}
	}

	bool DeflateDecompressStreamImpl::SeekStart(rkit::FilePos_t pos)
	{
		if (pos < m_filePos)
		{
			if (!RestartDecompression())
				return false;
		}

		if (pos > m_filePos)
		{
			uint8_t scrap[2048];

			rkit::FilePos_t remaining = pos - m_filePos;
			while (remaining > 0)
			{
				rkit::FilePos_t thisChunkSize = remaining;
				if (thisChunkSize > sizeof(scrap))
					thisChunkSize = sizeof(scrap);

				rkit::Optional<size_t> partialReadResult = ReadPartial(scrap, static_cast<size_t>(thisChunkSize));
				if (!partialReadResult.IsSet() || partialReadResult.Get() != thisChunkSize)
					return false;

				remaining -= thisChunkSize;
			}

			RKIT_ASSERT(Tell() == pos);
		}

		return true;
	}

	bool DeflateDecompressStreamImpl::SeekCurrent(rkit::FileOffset_t offset)
	{
		return SeekRelativeTo(m_filePos, offset);
	}

	bool DeflateDecompressStreamImpl::SeekEnd(rkit::FileOffset_t offset)
	{
		return SeekRelativeTo(m_decompressedSize.Get(), offset);
	}

	bool DeflateDecompressStreamImpl::SeekRelativeTo(rkit::FilePos_t pos, rkit::FileOffset_t offset)
	{
		if (offset < 0)
		{
			const rkit::FilePos_t negativeOffset = static_cast<rkit::FilePos_t>(-(offset + 1)) + 1;
			if (negativeOffset > pos)
				return false;

			return SeekStart(pos - negativeOffset);
		}
		else if (offset > 0)
		{
			const rkit::FilePos_t unsignedOffset = static_cast<rkit::FilePos_t>(offset);
			const rkit::FilePos_t maxOffset = m_decompressedSize.Get() - pos;
			if (unsignedOffset > maxOffset)
				return false;

			return SeekStart(pos + unsignedOffset);
		}

		return true;
	}

	bool DeflateDecompressStreamImpl::RestartDecompression()
	{
		if (m_streamInitialized)
		{
			if (!m_seekable->SeekStart(0))
				return false;

			inflateEnd(&m_zstream);
			m_streamInitialized = false;

			m_filePos = 0;
		}

		return true;
	}

	rkit::FilePos_t DeflateDecompressStreamImpl::Tell() const
	{
		return m_filePos;
	}

	rkit::FilePos_t DeflateDecompressStreamImpl::GetSize() const
	{
		return m_decompressedSize.Get();
	}

	voidpf DeflateDecompressStreamImpl::AllocCallback(voidpf opaque, uInt items, uInt size)
	{
		if (size == 0 || items == 0)
			return Z_NULL;

		if (std::numeric_limits<size_t>::max() / size < items)
			return Z_NULL;

		return rkit::AllocateMemory(static_cast<size_t>(items) * static_cast<size_t>(size));
	}

	void DeflateDecompressStreamImpl::FreeCallback(voidpf opaque, voidpf address)
	{
		if (address)
			rkit::ReleaseMemory(address);
	}

	rkit::Optional<size_t> DeflateDecompressStream::ReadPartial(void *data, size_t count)
	{
		return Impl().ReadPartial(data, count);
	}

	bool DeflateDecompressStream::SeekStart(rkit::FilePos_t pos)
	{
		return Impl().SeekStart(pos);
	}

	bool DeflateDecompressStream::SeekCurrent(rkit::FileOffset_t pos)
	{
		return Impl().SeekCurrent(pos);
	}

	bool DeflateDecompressStream::SeekEnd(rkit::FileOffset_t pos)
	{
		return Impl().SeekEnd(pos);
	}

	rkit::FilePos_t DeflateDecompressStream::Tell() const
	{
		return Impl().Tell();
	}

	rkit::FilePos_t DeflateDecompressStream::GetSize() const
	{
		return Impl().GetSize();
	}

	rkit::UniquePtr<DeflateDecompressStream> DeflateDecompressStream::CreateLinear(rkit::CBUniquePtr<IReadStream> &&stream, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader)
	{
		return rkit::New<DeflateDecompressStream>(std::move(stream), nullptr, decompressedSize, haveZlibHeader);
	}

	rkit::UniquePtr<DeflateDecompressStream> DeflateDecompressStream::CreateSeekable(rkit::CBUniquePtr<ISeekableReadStream> &&stream, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader)
	{
		ISeekableStream *seekable = stream.Get();
		return rkit::New<DeflateDecompressStream>(std::move(stream), seekable, decompressedSize, haveZlibHeader);
	}

	DeflateDecompressStream::DeflateDecompressStream(rkit::CBUniquePtr<IReadStream> &&stream, ISeekableStream *seekable, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader)
		: Opaque(std::move(stream), seekable, decompressedSize, haveZlibHeader)
	{
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::DeflateDecompressStreamImpl)
