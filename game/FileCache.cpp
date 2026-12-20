#include "FileCache.h"

#include "CIString.h"
#include "Log.h"
#include "FileBlob.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/RefCounted.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	struct FileCacheFile
	{
		CIString m_name;
		rkit::RCPtr<FileBlob> m_contents;
	};

	struct FileCacheDirectory
	{
		struct ItemLookup
		{
			size_t m_index = 0;
			bool m_isDirectory = false;
		};

		CIString m_name;

		rkit::HashMap<CIString, ItemLookup> m_lookup;
		rkit::Vector<rkit::UniquePtr<FileCacheDirectory>> m_directories;
		rkit::Vector<FileCacheFile> m_files;
	};

	class FileCacheImpl final : public rkit::OpaqueImplementation<FileCache>
	{
	public:
		rkit::RCPtr<FileBlob> FindCachedFile(rkit::ByteStringView path) const;
		void CacheFile(CIString path, rkit::RCPtr<FileBlob> fileContents);

	private:
		FileCacheDirectory m_cacheRootDir;
	};

	rkit::RCPtr<FileBlob> FileCacheImpl::FindCachedFile(rkit::ByteStringView unnormalizedPath) const
	{
		CIStringView path(unnormalizedPath);

		const FileCacheDirectory *dir = &m_cacheRootDir;

		size_t pathStart = 0;
		for (;;)
		{
			size_t slashPos = pathStart;
			while (slashPos < path.Length())
			{
				uint8_t ch = path[slashPos];
				if (ch == '/' || ch == '\\')
					break;

				slashPos++;
			}

			if (slashPos != path.Length())
			{
				CIStringView subDirName = path.SubString(pathStart, slashPos - pathStart);
				pathStart = slashPos + 1;

				rkit::HashValue_t hash = rkit::Hasher<CIStringView>::ComputeHash(0, subDirName);

				const rkit::HashMap<CIString, FileCacheDirectory::ItemLookup>::ConstIterator_t lookupIt =
					dir->m_lookup.FindPrehashed(hash, subDirName);

				if (lookupIt == dir->m_lookup.end())
					return nullptr;
				else
				{
					if (!lookupIt.Value().m_isDirectory)
						return nullptr;

					dir = dir->m_directories[lookupIt.Value().m_index].Get();
				}
			}
			else
			{
				CIStringView fileName = path.SubString(pathStart);

				const rkit::HashMap<CIString, FileCacheDirectory::ItemLookup>::ConstIterator_t lookupIt =
					dir->m_lookup.Find(fileName);

				if (lookupIt == dir->m_lookup.end())
					return nullptr;

				if (lookupIt.Value().m_isDirectory)
					return nullptr;

				return dir->m_files[lookupIt.Value().m_index].m_contents;
			}
		}
	}

	void FileCacheImpl::CacheFile(CIString path, rkit::RCPtr<FileBlob> contents)
	{
		FileCacheDirectory *dir = &m_cacheRootDir;

		size_t pathStart = 0;
		for (;;)
		{
			size_t slashPos = pathStart;
			while (slashPos < path.Length())
			{
				uint8_t ch = path[slashPos];
				if (ch == '/' || ch == '\\')
					break;

				slashPos++;
			}

			if (slashPos != path.Length())
			{
				CIStringView subDirName = path.SubString(pathStart, slashPos - pathStart);
				pathStart = slashPos + 1;

				rkit::HashValue_t hash = rkit::Hasher<CIStringView>::ComputeHash(0, subDirName);

				const rkit::HashMap<CIString, FileCacheDirectory::ItemLookup>::ConstIterator_t lookupIt =
					dir->m_lookup.FindPrehashed(hash, subDirName);

				if (lookupIt == dir->m_lookup.end())
				{
					FileCacheDirectory::ItemLookup lookup;
					lookup.m_index = dir->m_directories.Count();
					lookup.m_isDirectory = true;

					dir->m_lookup.SetPrehashed(hash, subDirName, lookup);

					rkit::UniquePtr<FileCacheDirectory> newDirectoryUPtr = rkit::New<FileCacheDirectory>();
					FileCacheDirectory *newDir = newDirectoryUPtr.Get();

					dir->m_directories.Append(std::move(newDirectoryUPtr));

					dir = newDir;
				}
				else
				{
					if (!lookupIt.Value().m_isDirectory)
					{
						LogError(u8"Cached file was added under an entry that is already a directory");
						return;
					}

					dir = dir->m_directories[lookupIt.Value().m_index].Get();
				}
			}
			else
			{
				CIStringView fileName = path.SubString(pathStart);

				FileCacheDirectory::ItemLookup lookup;
				lookup.m_index = dir->m_files.Count();
				lookup.m_isDirectory = false;

				FileCacheFile f;
				f.m_name = fileName;
				f.m_contents = std::move(contents);

				dir->m_lookup.Set(fileName, lookup);
				dir->m_files.Append(std::move(f));

				return;
			}
		}
	}

	void FileCache::CacheFile(rkit::ByteStringView path, rkit::RCPtr<FileBlob> fileContents)
	{
		Impl().CacheFile(CIString(path), std::move(fileContents));
	}

	rkit::RCPtr<FileBlob> FileCache::FindCachedFile(rkit::ByteStringView path) const
	{
		return Impl().FindCachedFile(path);
	}

	rkit::UniquePtr<FileCache> FileCache::Create()
	{
		return rkit::New<FileCache>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::FileCacheImpl)
