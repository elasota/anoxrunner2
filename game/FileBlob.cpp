#include "FileBlob.h"

#include <rkit/Core/Vector.h>

namespace rgame
{
	FileBlob::FileBlob(rkit::Vector<uint8_t> contents)
		: m_contents(std::move(contents))
	{
	}

	rkit::Span<const uint8_t> FileBlob::GetContents() const
	{
		return m_contents.ToSpan();
	}
}
