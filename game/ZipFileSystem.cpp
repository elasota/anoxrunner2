#include "ZipFileSystem.h"

#include <rkit/Core/Stream.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	class ZipFileSystemImpl final : public rkit::OpaqueImplementation<ZipFileSystem>
	{
	public:
		friend class ZipFileSystem;

		rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);

		bool OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	private:
		rkit::UniquePtr<rkit::IMutexProtectedReadStream> m_mpStream;
	};

	rkit::UniquePtr<rkit::ISeekableReadStream> ZipFileSystemImpl::OpenFileRead(rkit::ByteStringView path)
	{
		return rkit::UniquePtr<rkit::ISeekableReadStream>();
	}

	bool ZipFileSystemImpl::OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		return false;
	}

	rkit::UniquePtr<rkit::ISeekableReadStream> ZipFileSystem::OpenFileRead(rkit::ByteStringView path)
	{
		return Impl().OpenFileRead(path);
	}

	rkit::UniquePtr<IFileSystem> ZipFileSystem::Create(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		rkit::UniquePtr<ZipFileSystem> zipFS = rkit::New<ZipFileSystem>();
		if (!zipFS->Impl().OpenArchive(std::move(archiveStream)))
			zipFS.Reset();

		return zipFS;
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::ZipFileSystemImpl)
