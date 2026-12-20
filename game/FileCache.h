#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>

#include "SingletonManager.h"

namespace rgame
{
	class FileBlob;
	class FileCacheImpl;

	class FileCache final : public rkit::Opaque<FileCacheImpl>, public RegisteredSingleton<FileCache>
	{
	public:
		rkit::RCPtr<FileBlob> FindCachedFile(rkit::ByteStringView path) const;
		void CacheFile(rkit::ByteStringView path, rkit::RCPtr<FileBlob> fileContents);

		static rkit::UniquePtr<FileCache> Create();
	};
}
