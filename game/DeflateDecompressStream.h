#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>
#include <rkit/Core/Stream.h>

#include <stdint.h>
#include <stddef.h>

namespace rgame
{
	class DeflateDecompressStreamImpl;

	class DeflateDecompressStream final : public rkit::Opaque<DeflateDecompressStreamImpl>, public rkit::ISeekableReadStream
	{
	public:
		friend class rkit::OpaqueConstructor;

		rkit::Optional<size_t> ReadPartial(void *data, size_t count) override;

		bool SeekStart(rkit::FilePos_t pos) override;
		bool SeekCurrent(rkit::FileOffset_t pos) override;
		bool SeekEnd(rkit::FileOffset_t pos) override;

		rkit::FilePos_t Tell() const override;
		rkit::FilePos_t GetSize() const override;

		static rkit::UniquePtr<DeflateDecompressStream> CreateLinear(rkit::CBUniquePtr<IReadStream> &&stream, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader);
		static rkit::UniquePtr<DeflateDecompressStream> CreateSeekable(rkit::CBUniquePtr<ISeekableReadStream> &&stream, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader);

	private:
		explicit DeflateDecompressStream(rkit::CBUniquePtr<IReadStream> &&stream, ISeekableStream *seekable, rkit::Optional<rkit::FilePos_t> decompressedSize, bool haveZlibHeader);
	};
}
