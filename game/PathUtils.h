#pragma once

#include <rkit/Core/CoreProtos.h>

namespace rgame
{
	class PathUtils
	{
	public:
		static rkit::Optional<rkit::ByteStringView> NormalizePath(rkit::ByteStringView inStr, rkit::ByteString &normalizedStringStorage);
	};
}
