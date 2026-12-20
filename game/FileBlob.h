#pragma once

#include <rkit/Core/RefCounted.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class FileBlob final : public rkit::RefCounted
	{
	public:
		FileBlob() = delete;
		explicit FileBlob(rkit::Vector<uint8_t> contents);

		rkit::Span<const uint8_t> GetContents() const;

	private:
		rkit::Vector<uint8_t> m_contents;
	};
}
