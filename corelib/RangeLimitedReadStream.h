#pragma once

#include <rkit/Core/Stream.h>
#include <rkit/Core/UniquePtr.h>

namespace rkit
{
	struct ISeekableStream;
	struct IReadStream;

	class RangeLimitedReadStream : public ISeekableReadStream
	{
	public:
		RangeLimitedReadStream(rkit::CBUniquePtr<ISeekableReadStream> stream, FilePos_t startPos, FilePos_t size);
		~RangeLimitedReadStream();

		rkit::Optional<size_t> ReadPartial(void *data, size_t count) override;
		bool SeekStart(FilePos_t pos) override;
		bool SeekCurrent(FileOffset_t pos) override;
		bool SeekEnd(FileOffset_t pos) override;
		FilePos_t Tell() const override;
		FilePos_t GetSize() const override;

	private:
		rkit::CBUniquePtr<ISeekableReadStream> m_stream;
		FilePos_t m_filePos;
		FilePos_t m_fileSize;

		FilePos_t m_baseStreamStart;
	};
}
