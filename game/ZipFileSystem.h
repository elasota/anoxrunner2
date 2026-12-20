#pragma once

#include "FileSystem.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class ZipFileSystemImpl;
	class DatFileSystemImpl;

	class ZipFileSystem final : public IFileSystem, public rkit::Opaque<ZipFileSystemImpl>
	{
	public:
		static rkit::UniquePtr<IFileSystem> Create(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	protected:
		bool EnumerateDirectoryInternal(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const override;
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileReadInternal(rkit::ByteStringView path) override;
	};

	class DatFileSystem final : public IFileSystem, public rkit::Opaque<DatFileSystemImpl>
	{
	public:
		static rkit::UniquePtr<IFileSystem> Create(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	protected:
		bool EnumerateDirectoryInternal(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const override;
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileReadInternal(rkit::ByteStringView path) override;
	};
}
