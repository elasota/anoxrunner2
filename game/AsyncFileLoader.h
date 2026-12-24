#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>

#include "SingletonManager.h"

namespace rgame
{
	class AsyncFileLoaderImpl;
	class FileBlob;
	class CIStringView;

	class AsyncFileLoader final : public rkit::Opaque<AsyncFileLoaderImpl>, public RegisteredSingleton<AsyncFileLoader>
	{
	public:
		using FileBlobFuture_t = rkit::Future<rkit::RCPtr<FileBlob>>;

		void RegisterDependencies() final override;
		FileBlobFuture_t LoadEntireFile(CIStringView path) const;

		static rkit::UniquePtr<AsyncFileLoader> Create();

	private:
		virtual void InternalRegisterDependencies() {}
		FileBlobFuture_t LoadEntireFileInternal(CIStringView path) const;
	};
}

#include <rkit/Core/Future.h>
#include <rkit/Core/StringView.h>

#include "CIString.h"
#include "FileCache.h"

namespace rgame
{
	inline AsyncFileLoader::FileBlobFuture_t AsyncFileLoader::LoadEntireFile(CIStringView path) const
	{
		rkit::RCPtr<FileBlob> cachedFile = FileCache::GetInstance().FindCachedFile(path);
		if (cachedFile.IsValid())
		{
			rkit::RCPtr<rkit::FutureContainer<rkit::RCPtr<FileBlob>>> futureContainer =
				rkit::NewRC<rkit::FutureContainer<rkit::RCPtr<FileBlob>>>();

			futureContainer->Complete(std::move(cachedFile));
			return FileBlobFuture_t(std::move(futureContainer));
		}

		return LoadEntireFileInternal(path);
	}

	inline void AsyncFileLoader::RegisterDependencies()
	{
		FileCache::Register();
		InternalRegisterDependencies();
	}
}
