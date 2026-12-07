#pragma once

#include <rkit/Core/CoreProtos.h>

#include "SingletonManager.h"

namespace rgame
{
	struct IFileSystem : public RegisteredSingleton<IFileSystem>
	{
	public:
		virtual rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path) = 0;

		static rkit::UniquePtr<IFileSystem> Create();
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
