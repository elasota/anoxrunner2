#pragma once

#include <rkit/Core/CoreProtos.h>

#include "SingletonManager.h"

namespace rgame
{
	struct IFileSystem : public RegisteredSingleton<IFileSystem>
	{
	public:
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::AsciiStringView path);
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::StringView path);

		static rkit::UniquePtr<IFileSystem> Create();

	protected:
		virtual rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileReadInternal(rkit::ByteStringView path) = 0;
	};

	struct IBackendFileSystem
	{
		virtual ~IBackendFileSystem() {}

		virtual void Initialize() = 0;
		virtual rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path) = 0;
		virtual rkit::UniquePtr<rkit::ISeekableReadStream> OpenArchive(rkit::ByteStringView path) = 0;
		virtual rkit::CallbackSpan<rkit::ByteStringView, const void *> GetArchives() const = 0;

		static rkit::UniquePtr<IBackendFileSystem> Create();
	};
}

#include <rkit/Core/Stream.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	inline rkit::CBUniquePtr<rkit::ISeekableReadStream> IFileSystem::OpenFileRead(rkit::AsciiStringView path)
	{
		return OpenFileReadInternal(path.RemoveEncoding());
	}

	inline rkit::CBUniquePtr<rkit::ISeekableReadStream> IFileSystem::OpenFileRead(rkit::ByteStringView path)
	{
		return OpenFileReadInternal(path.RemoveEncoding());
	}

	inline rkit::CBUniquePtr<rkit::ISeekableReadStream> IFileSystem::OpenFileRead(rkit::StringView path)
	{
		return OpenFileReadInternal(path.RemoveEncoding());
	}
}
