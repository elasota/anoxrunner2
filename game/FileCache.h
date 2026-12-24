#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>

#include "SingletonManager.h"

namespace rgame
{
	class CIStringView;
	class FileBlob;
	class FileCacheImpl;

	class FileCache final : public rkit::Opaque<FileCacheImpl>, public RegisteredSingleton<FileCache>
	{
	public:
		rkit::RCPtr<FileBlob> FindCachedFile(CIStringView path) const;
		void CacheFile(CIStringView path, rkit::RCPtr<FileBlob> fileContents);

		static rkit::UniquePtr<FileCache> Create();
	};
}
