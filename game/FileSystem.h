#pragma once

#include <rkit/Core/CoreProtos.h>

#include "SingletonManager.h"

namespace rgame
{
	struct DirectoryEnumerator
	{
		void *m_userdata;
		void (*m_enumerateItem)(void *userdata, rkit::ByteStringView name, bool isDirectory);
	};

	struct IFileSystem : public RegisteredSingleton<IFileSystem>
	{
	public:
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::AsciiStringView path);
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::StringView path);

		bool EnumerateDirectory(rkit::AsciiStringView path, const DirectoryEnumerator &enumerator) const;
		bool EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const;
		bool EnumerateDirectory(rkit::StringView path, const DirectoryEnumerator &enumerator) const;

		template<class TFunc>
		bool EnumerateDirectoryWithFunc(rkit::AsciiStringView path, const TFunc &func) const;

		template<class TFunc>
		bool EnumerateDirectoryWithFunc(rkit::ByteStringView path, const TFunc &func) const;

		template<class TFunc>
		bool EnumerateDirectoryWithFunc(rkit::StringView path, const TFunc &func) const;

		static rkit::UniquePtr<IFileSystem> Create();

	protected:
		virtual bool EnumerateDirectoryInternal(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const = 0;
		virtual rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileReadInternal(rkit::ByteStringView path) = 0;

	private:
		template<class TFunc>
		static void EnumerateDirectoryFunctionThunk(void *userdata, rkit::ByteStringView name, bool isDirectory);
	};

	struct IBackendFileSystem
	{
		virtual ~IBackendFileSystem() {}

		virtual void Initialize() = 0;
		virtual rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path) = 0;
		virtual rkit::UniquePtr<rkit::ISeekableReadStream> OpenArchive(rkit::ByteStringView path) = 0;
		virtual rkit::CallbackSpan<rkit::ByteStringView, const void *> GetArchives() const = 0;

		virtual bool EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const = 0;

		static rkit::UniquePtr<IBackendFileSystem> Create();
	};
}

#include <rkit/Core/Stream.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	inline bool IFileSystem::EnumerateDirectory(rkit::AsciiStringView path, const DirectoryEnumerator &enumerator) const
	{
		return EnumerateDirectoryInternal(path.RemoveEncoding(), enumerator);
	}

	inline bool IFileSystem::EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const
	{
		return EnumerateDirectoryInternal(path.RemoveEncoding(), enumerator);
	}

	inline bool IFileSystem::EnumerateDirectory(rkit::StringView path, const DirectoryEnumerator &enumerator) const
	{
		return EnumerateDirectoryInternal(path.RemoveEncoding(), enumerator);
	}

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

	template<class TFunc>
	bool IFileSystem::EnumerateDirectoryWithFunc(rkit::AsciiStringView path, const TFunc &func) const
	{
		return EnumerateDirectoryWithFunc(path.RemoveEncoding(), func);
	}

	template<class TFunc>
	bool IFileSystem::EnumerateDirectoryWithFunc(rkit::ByteStringView path, const TFunc &func) const
	{
		DirectoryEnumerator enumerator;
		enumerator.m_userdata = const_cast<void *>(static_cast<const void *>(&func));
		enumerator.m_enumerateItem = EnumerateDirectoryFunctionThunk<TFunc>;
		return EnumerateDirectoryInternal(path, enumerator);
	}

	template<class TFunc>
	bool IFileSystem::EnumerateDirectoryWithFunc(rkit::StringView path, const TFunc &func) const
	{
		return EnumerateDirectoryWithFunc(path.RemoveEncoding(), func);
	}

	template<class TFunc>
	void IFileSystem::EnumerateDirectoryFunctionThunk(void *userdata, rkit::ByteStringView name, bool isDirectory)
	{
		const TFunc &func = *static_cast<const TFunc *>(userdata);
		func(name, isDirectory);
	}
}
