#include "DatFileSystem.h"

#include <rkit/Core/Stream.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	class DatFileSystemImpl final : public rkit::OpaqueImplementation<DatFileSystem>
	{
	public:
		friend class DatFileSystem;

		rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);

		bool OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	private:
		rkit::UniquePtr<rkit::IMutexProtectedReadStream> m_mpStream;
	};

	rkit::UniquePtr<rkit::ISeekableReadStream> DatFileSystemImpl::OpenFileRead(rkit::ByteStringView path)
	{
		return rkit::UniquePtr<rkit::ISeekableReadStream>();
	}

	bool DatFileSystemImpl::OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		return false;
	}

	rkit::UniquePtr<rkit::ISeekableReadStream> DatFileSystem::OpenFileRead(rkit::ByteStringView path)
	{
		return Impl().OpenFileRead(path);
	}

	rkit::UniquePtr<IFileSystem> DatFileSystem::Create(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		rkit::UniquePtr<DatFileSystem> datFS = rkit::New<DatFileSystem>();
		if (!datFS->Impl().OpenArchive(std::move(archiveStream)))
			datFS.Reset();

		return datFS;
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::DatFileSystemImpl)
