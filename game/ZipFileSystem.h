#pragma once

#include "FileSystem.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class ZipFileSystemImpl;

	class ZipFileSystem final : public IFileSystem, public rkit::Opaque<ZipFileSystemImpl>
	{
	public:
		rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path) override;

		static rkit::UniquePtr<IFileSystem> Create(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);
	};
}
