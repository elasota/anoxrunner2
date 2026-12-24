#include "ZipFileSystem.h"

#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Endian.h>
#include <rkit/Core/HashTable.h>
#include <rkit/Core/QuickSort.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/String.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Vector.h>

#include "AutoLowerString.h"
#include "DeflateDecompressStream.h"

namespace rgame::afs
{
	struct HeaderData
	{
		static const uint32_t kAFSMagic = 0x54414441;
		static const uint32_t kAFSVersion = 9;

		rkit::endian::LittleUInt32_t m_magic;
		rkit::endian::LittleUInt32_t m_catalogLocation;
		rkit::endian::LittleUInt32_t m_catalogSize;
		rkit::endian::LittleUInt32_t m_version;
	};

	struct FileData
	{
		static const size_t kFileNameBufferSize = 128;

		uint8_t m_filePath[kFileNameBufferSize] = {};
		rkit::endian::LittleUInt32_t m_location;
		rkit::endian::LittleUInt32_t m_uncompressedSize;
		rkit::endian::LittleUInt32_t m_compressedSize;
		rkit::endian::LittleUInt32_t m_checksum;
	};
}

namespace rgame::zip
{
	struct EndOfCentralDirectory
	{
		static constexpr uint32_t kExpectedMagic = 0x06054b50;

		rkit::endian::LittleUInt32_t m_magic;
		rkit::endian::LittleUInt16_t m_thisDisk;
		rkit::endian::LittleUInt16_t m_centralDirDisk;
		rkit::endian::LittleUInt16_t m_centralDirEntriesThisDisk;
		rkit::endian::LittleUInt16_t m_centralDirTotalFiles;
		rkit::endian::LittleUInt32_t m_centralDirSize;
		rkit::endian::LittleUInt32_t m_centralDirOffset;
		rkit::endian::LittleUInt16_t m_commentLength;
	};

	struct CentralDirectoryHeader
	{
		static constexpr uint32_t kExpectedMagic = 0x02014b50;

		rkit::endian::LittleUInt32_t m_magic;
		rkit::endian::LittleUInt16_t m_versionMadeBy;
		rkit::endian::LittleUInt16_t m_versionNeededToExtract;
		rkit::endian::LittleUInt16_t m_gpFlags;
		rkit::endian::LittleUInt16_t m_method;
		rkit::endian::LittleUInt16_t m_modTime;
		rkit::endian::LittleUInt16_t m_modDate;
		rkit::endian::LittleUInt32_t m_crc32;
		rkit::endian::LittleUInt32_t m_compressedSize;
		rkit::endian::LittleUInt32_t m_uncompressedSize;
		rkit::endian::LittleUInt16_t m_nameLength;
		rkit::endian::LittleUInt16_t m_extraLength;
		rkit::endian::LittleUInt16_t m_commentLength;
		rkit::endian::LittleUInt16_t m_startDisk;
		rkit::endian::LittleUInt16_t m_internalAttribs;
		rkit::endian::LittleUInt32_t m_externalAttribs;
		rkit::endian::LittleUInt32_t m_localHeaderPos;
	};

	struct LocalHeader
	{
		static constexpr uint32_t kExpectedMagic = 0x04034b50;

		rkit::endian::LittleUInt32_t m_magic;
		rkit::endian::LittleUInt16_t m_versionNeededToExtract;
		rkit::endian::LittleUInt16_t m_gpFlags;
		rkit::endian::LittleUInt16_t m_method;
		rkit::endian::LittleUInt16_t m_modTime;
		rkit::endian::LittleUInt16_t m_modDate;
		rkit::endian::LittleUInt32_t m_crc32;
		rkit::endian::LittleUInt32_t m_compressedSize;
		rkit::endian::LittleUInt32_t m_uncompressedSize;
		rkit::endian::LittleUInt16_t m_nameLength;
		rkit::endian::LittleUInt16_t m_extraLength;
	};
}

namespace rgame
{
	class AnoxFSNormalizedName
	{
	public:
		AnoxFSNormalizedName() = default;
		AnoxFSNormalizedName(AnoxFSNormalizedName &&) noexcept = default;
		explicit AnoxFSNormalizedName(rkit::ByteString name, rkit::ByteString normalizedName);

		AnoxFSNormalizedName &operator=(AnoxFSNormalizedName &&) noexcept = default;

		rkit::ByteStringView GetNormalizedName() const;
		rkit::ByteStringView GetUnnormalizedName() const;

	private:
		rkit::ByteString m_unnormalizedName;
		rkit::ByteString m_normalizedName;
	};

	struct AnoxFSDirectory
	{
		struct DirectoryItem
		{
			AnoxFSNormalizedName m_name;
			rkit::UniquePtr<AnoxFSDirectory> m_directory;
		};

		struct FileItem
		{
			AnoxFSNormalizedName m_name;
			uint32_t m_localHeaderPos = 0;
			uint32_t m_compressedSize = 0;
			uint32_t m_uncompressedSize = 0;
			bool m_isCompressed = false;
		};

		struct LookupItem
		{
			size_t m_index = 0;
			bool m_isDirectory = false;
		};

		rkit::Vector<DirectoryItem> m_directories;
		rkit::Vector<FileItem> m_files;
		rkit::HashMap<rkit::ByteStringView, LookupItem> m_lookup;

		rkit::HashMap<rkit::ByteString, size_t> m_insertDirLookup;
	};

	class AnoxFileSystemBase
	{
	public:
		void InsertFile(rkit::Vector<uint8_t> fileName, uint32_t localHeaderPos, bool isCompressed, uint32_t compressedSize, uint32_t uncompressedSize);
		void InsertDirectory(rkit::Vector<uint8_t> fileName);
		RKIT_NODISCARD bool BuildLookup();

		const AnoxFSDirectory::FileItem *FindFile(rkit::ByteStringView path) const;

		bool EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const;

	private:
		struct FindInDirectoryResult
		{
			const AnoxFSDirectory *m_dir = nullptr;
			size_t m_index = 0;
			bool m_isDirectory = false;
		};

		static rkit::Optional<FindInDirectoryResult> FindItemInDirectory(const AnoxFSDirectory *dir, rkit::ByteStringView path);

		template<class TInserter>
		static void InsertItemRecursive(AnoxFSDirectory &dir, rkit::ByteStringView name, rkit::ByteStringView normalizedName, size_t depth, const TInserter &insert);

		static void NormalizeName(rkit::Vector<uint8_t> &fileName, rkit::Vector<uint8_t> &outNormalizedName);
		static AnoxFSDirectory *InsertDirectoryName(AnoxFSDirectory &dir, AnoxFSNormalizedName name);
		RKIT_NODISCARD static bool BuildDirLookup(AnoxFSDirectory &dir);

		AnoxFSDirectory m_rootDirectory;
	};

	class ZipFileSystemImpl final : public rkit::OpaqueImplementation<ZipFileSystem>, public AnoxFileSystemBase
	{
	public:
		friend class ZipFileSystem;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);

		bool OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	private:
		rkit::FilePos_t m_archiveSize = 0;
		rkit::CBUniquePtr<rkit::IMutexProtectedReadStream> m_mpStream;
	};

	class DatFileSystemImpl final : public rkit::OpaqueImplementation<DatFileSystem>, public AnoxFileSystemBase
	{
	public:
		friend class DatFileSystem;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path);

		bool OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream);

	private:
		rkit::FilePos_t m_archiveSize = 0;
		rkit::CBUniquePtr<rkit::IMutexProtectedReadStream> m_mpStream;
	};
}

namespace rgame
{
	AnoxFSNormalizedName::AnoxFSNormalizedName(rkit::ByteString name, rkit::ByteString normalizedName)
		: m_unnormalizedName(std::move(name))
		, m_normalizedName(normalizedName)
	{
	}

	rkit::ByteStringView AnoxFSNormalizedName::GetNormalizedName() const
	{
		return m_normalizedName;
	}

	rkit::ByteStringView AnoxFSNormalizedName::GetUnnormalizedName() const
	{
		return m_unnormalizedName;
	}

	template<class TInserter>
	void AnoxFileSystemBase::InsertItemRecursive(AnoxFSDirectory &dir, rkit::ByteStringView name, rkit::ByteStringView normalizedName, size_t depth, const TInserter &insert)
	{
		size_t partialLength = 0;
		while (partialLength < normalizedName.Length())
		{
			if (normalizedName[partialLength] == '/')
				break;

			partialLength++;
		}

		if (partialLength == normalizedName.Length())
		{
			AnoxFSNormalizedName nname((rkit::ByteString(name)), rkit::ByteString(normalizedName));

			insert(dir, AnoxFSNormalizedName((std::move(nname))));
		}
		else
		{
			if (depth == 64)
				return;

			AnoxFSNormalizedName dirName(name.SubString(0, partialLength), normalizedName.SubString(0, partialLength));
			AnoxFSDirectory *subDir = InsertDirectoryName(dir, std::move(dirName));

			InsertItemRecursive(*subDir, name.SubString(partialLength + 1), normalizedName.SubString(partialLength + 1), depth + 1, insert);
		}
	}

	void AnoxFileSystemBase::NormalizeName(rkit::Vector<uint8_t> &fileName, rkit::Vector<uint8_t> &outNormalizedName)
	{
		for (uint8_t &ch : fileName)
		{
			if (ch == '\\')
				ch = '/';
		}

		outNormalizedName.Resize(fileName.Count());

		rkit::ProcessParallelSpans(outNormalizedName.ToSpan(), fileName.ToSpan(), [](uint8_t &outCh, uint8_t inCh)
			{
				if (inCh >= 'A' && inCh <= 'Z')
					outCh = inCh - 'A' + 'a';
				else
					outCh = inCh;
			});
	}


	AnoxFSDirectory *AnoxFileSystemBase::InsertDirectoryName(AnoxFSDirectory &dir, AnoxFSNormalizedName name)
	{
		const rkit::ByteStringView normalizedName = name.GetNormalizedName();
		const rkit::HashValue_t hash = rkit::Hasher<rkit::ByteStringView>::ComputeHash(0, normalizedName);

		rkit::HashMap<rkit::ByteString, size_t>::ConstIterator_t it = dir.m_insertDirLookup.FindPrehashed(hash, normalizedName);
		if (it == dir.m_insertDirLookup.end())
		{
			rkit::ByteString normalizedNameCopy = normalizedName;

			AnoxFSDirectory::DirectoryItem dirItem;
			dirItem.m_directory = rkit::New<AnoxFSDirectory>();
			dirItem.m_name = std::move(name);

			const size_t newIndex = dir.m_directories.Count();
			dir.m_directories.Append(std::move(dirItem));
			dir.m_insertDirLookup.SetPrehashed(hash, std::move(normalizedNameCopy), newIndex);

			return dir.m_directories.Last().m_directory.Get();
		}
		else
			return dir.m_directories[it.Value()].m_directory.Get();
	}

	bool AnoxFileSystemBase::BuildDirLookup(AnoxFSDirectory &dir)
	{
		rkit::QuickSort(dir.m_files.begin(), dir.m_files.end(), [](const AnoxFSDirectory::FileItem &a, const AnoxFSDirectory::FileItem &b)
			{
				return a.m_name.GetNormalizedName() < b.m_name.GetNormalizedName();
			});
		rkit::QuickSort(dir.m_directories.begin(), dir.m_directories.end(), [](const AnoxFSDirectory::DirectoryItem &a, const AnoxFSDirectory::DirectoryItem &b)
			{
				return a.m_name.GetNormalizedName() < b.m_name.GetNormalizedName();
			});

		dir.m_insertDirLookup.Clear();

		{
			size_t index = 0;
			for (const AnoxFSDirectory::FileItem &fileItem : dir.m_files)
			{
				AnoxFSDirectory::LookupItem lookupItem;
				lookupItem.m_index = index++;
				lookupItem.m_isDirectory = false;

				if (!dir.m_lookup.Set(fileItem.m_name.GetNormalizedName(), std::move(lookupItem)))
					return false;
			}
		}

		{
			size_t index = 0;
			for (const AnoxFSDirectory::DirectoryItem &dirItem : dir.m_directories)
			{
				AnoxFSDirectory::LookupItem lookupItem;
				lookupItem.m_index = index++;
				lookupItem.m_isDirectory = true;

				if (!dir.m_lookup.Set(dirItem.m_name.GetNormalizedName(), std::move(lookupItem)))
					return false;
			}

			for (const AnoxFSDirectory::DirectoryItem &dirItem : dir.m_directories)
			{
				if (!BuildDirLookup(*dirItem.m_directory))
					return false;
			}
		}

		return true;
	}

	void AnoxFileSystemBase::InsertFile(rkit::Vector<uint8_t> fileName, uint32_t localHeaderPos, bool isCompressed, uint32_t compressedSize, uint32_t uncompressedSize)
	{
		rkit::Vector<uint8_t> normalizedName;

		NormalizeName(fileName, normalizedName);

		InsertItemRecursive(m_rootDirectory, rkit::ByteStringView(fileName.ToSpan()), rkit::ByteStringView(normalizedName.ToSpan()), 0,
			[localHeaderPos, isCompressed, compressedSize, uncompressedSize](AnoxFSDirectory &dir, AnoxFSNormalizedName name)
			{
				AnoxFSDirectory::FileItem item;
				item.m_localHeaderPos = localHeaderPos;
				item.m_name = std::move(name);
				item.m_isCompressed = isCompressed;
				item.m_compressedSize = compressedSize;
				item.m_uncompressedSize = uncompressedSize;

				dir.m_files.Append(std::move(item));
			});
	}

	void AnoxFileSystemBase::InsertDirectory(rkit::Vector<uint8_t> fileName)
	{
		rkit::Vector<uint8_t> normalizedName;

		NormalizeName(fileName, normalizedName);

		InsertItemRecursive(m_rootDirectory, rkit::ByteStringView(fileName.ToSpan()), rkit::ByteStringView(normalizedName.ToSpan()), 0,
			[](AnoxFSDirectory &dir, AnoxFSNormalizedName name)
			{
				InsertDirectoryName(dir, std::move(name));
			});
	}

	bool AnoxFileSystemBase::BuildLookup()
	{
		return BuildDirLookup(m_rootDirectory);
	}


	const AnoxFSDirectory::FileItem *AnoxFileSystemBase::FindFile(rkit::ByteStringView path) const
	{
		rkit::Optional<FindInDirectoryResult> findResultOpt = FindItemInDirectory(&m_rootDirectory, path);
		if (!findResultOpt.IsSet())
			return nullptr;

		const FindInDirectoryResult &findResult = findResultOpt.Get();
		if (findResult.m_isDirectory)
			return nullptr;

		return &findResult.m_dir->m_files[findResult.m_index];
	}

	bool AnoxFileSystemBase::EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const
	{
		rkit::Optional<FindInDirectoryResult> findResultOpt = FindItemInDirectory(&m_rootDirectory, path);
		if (!findResultOpt.IsSet())
			return false;

		const FindInDirectoryResult &findResult = findResultOpt.Get();
		if (!findResult.m_isDirectory)
			return false;

		const AnoxFSDirectory &dir = *findResult.m_dir->m_directories[findResult.m_index].m_directory;

		for (const AnoxFSDirectory::FileItem &item : dir.m_files)
			enumerator.m_enumerateItem(enumerator.m_userdata, item.m_name.GetNormalizedName(), false);

		for (const AnoxFSDirectory::DirectoryItem &item : dir.m_directories)
			enumerator.m_enumerateItem(enumerator.m_userdata, item.m_name.GetNormalizedName(), true);

		return true;
	}

	rkit::Optional<AnoxFileSystemBase::FindInDirectoryResult> AnoxFileSystemBase::FindItemInDirectory(const AnoxFSDirectory *dir, rkit::ByteStringView path)
	{
		using ResultType_t = rkit::Optional<AnoxFileSystemBase::FindInDirectoryResult>;

		for (;;)
		{
			size_t partLength = 0;

			bool isNormalized = true;
			for (uint8_t ch : path)
			{
				if (ch >= 'A' && ch <= 'Z')
					isNormalized = false;
				else if (ch == '/' || ch == '\\')
					break;

				partLength++;
			}

			const rkit::ByteStringView partialPath = path.SubString(0, partLength);
			const bool isLastItem = (partLength == path.Length());

			rkit::HashMap<rkit::ByteStringView, AnoxFSDirectory::LookupItem>::ConstIterator_t it;
			if (isNormalized)
				it = dir->m_lookup.Find(partialPath);
			else
				it = dir->m_lookup.Find(AutoLowerStringView(partialPath));

			if (it == dir->m_lookup.end())
				return ResultType_t();

			const AnoxFSDirectory::LookupItem &lookupItem = it.Value();

			if (!isLastItem)
			{
				if (!lookupItem.m_isDirectory)
					return ResultType_t();

				dir = dir->m_directories[lookupItem.m_index].m_directory.Get();
				path = path.SubString(partLength + 1);
			}
			else
			{
				AnoxFileSystemBase::FindInDirectoryResult result;
				result.m_dir = dir;
				result.m_index = lookupItem.m_index;
				result.m_isDirectory = lookupItem.m_isDirectory;

				return result;
			}
		}
	}

	rkit::CBUniquePtr<rkit::ISeekableReadStream> ZipFileSystemImpl::OpenFileRead(rkit::ByteStringView path)
	{
		const AnoxFSDirectory::FileItem *file = FindFile(path);
		if (!file)
			return nullptr;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> mainSubStream = m_mpStream->CreateReadStream();
		if (!mainSubStream->SeekStart(file->m_localHeaderPos))
			return nullptr;

		zip::LocalHeader localHeader;
		if (!mainSubStream->ReadOneBinaryTo(localHeader))
			return nullptr;

		if (localHeader.m_magic.Get() != zip::LocalHeader::kExpectedMagic)
			return nullptr;

		if (localHeader.m_method.Get() == 0)
		{
			if (file->m_isCompressed)
				return nullptr;
		}
		else if (localHeader.m_method.Get() == 8)
		{
			if (!file->m_isCompressed)
				return nullptr;
		}
		else
			return nullptr;

		rkit::Vector<uint8_t> name;
		rkit::Vector<uint8_t> extra;

		name.Resize(localHeader.m_nameLength.Get());
		extra.Resize(localHeader.m_extraLength.Get());

		if (!mainSubStream->ReadAllSpan(name.ToSpan())
			|| !mainSubStream->ReadAllSpan(extra.ToSpan()))
			return nullptr;

		const rkit::FilePos_t dataStartPos = mainSubStream->Tell();
		if (m_archiveSize - dataStartPos < file->m_compressedSize)
			return nullptr;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> compressedDataStream =
			rkit::io::CreateRangeLimitedReadStream(rkit::DefaultMemAllocator::GetCBInstance(), std::move(mainSubStream), dataStartPos, file->m_compressedSize);

		if (file->m_isCompressed)
		{
			rkit::CBUniquePtr<rkit::ISeekableReadStream> decompressStream =
				DeflateDecompressStream::CreateSeekable(std::move(compressedDataStream), static_cast<size_t>(file->m_uncompressedSize), false);

			return decompressStream;
		}
		else
			return compressedDataStream;
	}

	bool ZipFileSystemImpl::OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		const rkit::FilePos_t archiveSize = archiveStream->GetSize();

		zip::EndOfCentralDirectory eocd;

		if (archiveSize < sizeof(zip::EndOfCentralDirectory))
			return false;
		if (archiveSize < sizeof(zip::CentralDirectoryHeader))
			return false;
		if (archiveSize < sizeof(zip::LocalHeader))
			return false;

		// Find EOCD
		{

			rkit::Vector<uint8_t> endScan;
			endScan.Resize(sizeof(zip::EndOfCentralDirectory) + 0xffff);

			if (endScan.Count() > archiveSize)
				endScan.Resize(static_cast<size_t>(archiveSize));

			if (!archiveStream->SeekStart(archiveSize - endScan.Count())
				|| !archiveStream->ReadAllSpan(endScan.ToSpan()))
				return false;

			size_t endScanPos = endScan.Count() - sizeof(zip::EndOfCentralDirectory);
			for (;;)
			{
				rkit::endian::LittleUInt32_t scanSig;
				rkit::CopySpanNonOverlapping(rkit::Span<rkit::endian::LittleUInt32_t>(&scanSig, 1).ReinterpretCast<uint8_t>(),
					endScan.ToSpan().SubSpan(endScanPos, 4));

				if (scanSig.Get() == zip::EndOfCentralDirectory::kExpectedMagic)
					break;

				if (endScanPos == 0)
					return false;

				--endScanPos;
			}

			rkit::CopySpanNonOverlapping(rkit::Span<zip::EndOfCentralDirectory>(&eocd, 1).ReinterpretCast<uint8_t>(),
				endScan.ToSpan().SubSpan(endScanPos, sizeof(zip::EndOfCentralDirectory)));
		}

		const uint32_t numEntries = eocd.m_centralDirTotalFiles.Get();

		if (eocd.m_centralDirOffset.Get() >= archiveSize)
			return false;

		if (!archiveStream->SeekStart(eocd.m_centralDirOffset.Get()))
			return false;

		for (uint32_t i = 0; i < numEntries; i++)
		{
			zip::CentralDirectoryHeader cdHeader;
			if (!archiveStream->ReadOneBinaryTo(cdHeader))
				return false;

			if (cdHeader.m_magic.Get() != zip::CentralDirectoryHeader::kExpectedMagic)
				return false;

			rkit::Vector<uint8_t> fileName;
			rkit::Vector<uint8_t> extraField;
			rkit::Vector<uint8_t> comment;

			fileName.Resize(cdHeader.m_nameLength.Get());
			extraField.Resize(cdHeader.m_extraLength.Get());
			comment.Resize(cdHeader.m_commentLength.Get());

			if (!archiveStream->ReadAllSpan(fileName.ToSpan())
				|| !archiveStream->ReadAllSpan(extraField.ToSpan())
				|| !archiveStream->ReadAllSpan(comment.ToSpan()))
				return false;

			const uint32_t localHeaderPos = cdHeader.m_localHeaderPos.Get();

			if (localHeaderPos > archiveSize - sizeof(zip::LocalHeader))
				return false;

			rkit::ByteStringView fileNameStr(fileName.ToSpan());

			const bool isDirectory = fileNameStr.EndsWith('/') || fileNameStr.EndsWith('\\');

			bool isCompressed = false;
			if (cdHeader.m_method.Get() == 0)
				isCompressed = false;
			else if (cdHeader.m_method.Get() == 8)
				isCompressed = true;
			else
				return false;

			if (isDirectory)
			{
				fileName.Resize(fileName.Count() - 1);
				InsertDirectory(std::move(fileName));
			}
			else
				InsertFile(std::move(fileName), localHeaderPos, isCompressed, cdHeader.m_compressedSize.Get(), cdHeader.m_uncompressedSize.Get());
		}

		if (!BuildLookup())
			return false;

		m_mpStream = rkit::io::CreateMutexProtectedReadStream(rkit::DefaultMemAllocator::GetCBInstance(), std::move(archiveStream));
		m_archiveSize = archiveSize;

		return true;
	}

	bool ZipFileSystem::EnumerateDirectoryInternal(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const
	{
		return Impl().EnumerateDirectory(path, enumerator);
	}

	rkit::CBUniquePtr<rkit::ISeekableReadStream> ZipFileSystem::OpenFileReadInternal(rkit::ByteStringView path)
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

	rkit::CBUniquePtr<rkit::ISeekableReadStream> DatFileSystemImpl::OpenFileRead(rkit::ByteStringView path)
	{
		const AnoxFSDirectory::FileItem *file = FindFile(path);
		if (!file)
			return nullptr;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> mainSubStream = m_mpStream->CreateReadStream();

		const rkit::FilePos_t dataStartPos = file->m_localHeaderPos;

		rkit::CBUniquePtr<rkit::ISeekableReadStream> compressedDataStream =
			rkit::io::CreateRangeLimitedReadStream(rkit::DefaultMemAllocator::GetCBInstance(), std::move(mainSubStream), dataStartPos, file->m_compressedSize);

		if (file->m_isCompressed)
		{
			rkit::CBUniquePtr<rkit::ISeekableReadStream> decompressStream =
				DeflateDecompressStream::CreateSeekable(std::move(compressedDataStream), static_cast<size_t>(file->m_uncompressedSize), true);

			return decompressStream;
		}
		else
			return compressedDataStream;
	}

	bool DatFileSystemImpl::OpenArchive(rkit::UniquePtr<rkit::ISeekableReadStream> archiveStream)
	{
		const rkit::FilePos_t archiveSize = archiveStream->GetSize();

		if (archiveSize < sizeof(afs::HeaderData)
			|| archiveSize < sizeof(afs::FileData))
			return false;

		if (!archiveStream->SeekStart(0))
			return false;

		afs::HeaderData header;
		if (!archiveStream->ReadOneBinaryTo(header))
			return false;

		if (header.m_magic.Get() != afs::HeaderData::kAFSMagic
			|| header.m_version.Get() != afs::HeaderData::kAFSVersion)
			return false;

		const rkit::FilePos_t catalogLocation = header.m_catalogLocation.Get();
		if (catalogLocation > archiveSize || archiveSize - catalogLocation < sizeof(afs::FileData))
			return false;

		const uint32_t catalogSize = header.m_catalogSize.Get();
		if (catalogSize % sizeof(afs::FileData) != 0)
			return false;

		const uint32_t catalogItemCount = catalogSize / sizeof(afs::FileData);

		if (!archiveStream->SeekStart(catalogLocation))
			return false;

		rkit::Vector<afs::FileData> fileData;
		fileData.Resize(catalogItemCount);

		if (!archiveStream->ReadAllSpan(fileData.ToSpan()))
			return false;

		for (afs::FileData &fd : fileData)
		{
			size_t nameLength = 0;
			for (uint8_t &ch : fd.m_filePath)
			{
				if (ch == 0)
					break;
				else if (ch == '\\')
					ch = '/';

				nameLength++;
			}

			rkit::Vector<uint8_t> fileName;
			fileName.Resize(nameLength);

			rkit::CopySpanNonOverlapping(fileName.ToSpan(), rkit::ConstSpan<uint8_t>(fd.m_filePath, nameLength));

			const uint32_t filePos = fd.m_location.Get();
			const bool isCompressed = (fd.m_compressedSize.Get() > 0);
			const uint32_t compressedSize = isCompressed ? fd.m_compressedSize.Get() : fd.m_uncompressedSize.Get();

			if (filePos > archiveSize || (archiveSize - filePos) < compressedSize)
				return false;

			InsertFile(std::move(fileName), filePos, isCompressed, compressedSize, fd.m_uncompressedSize.Get());
		}

		if (!BuildLookup())
			return false;

		m_mpStream = rkit::io::CreateMutexProtectedReadStream(rkit::DefaultMemAllocator::GetCBInstance(), std::move(archiveStream));
		m_archiveSize = archiveSize;

		return true;
	}

	bool DatFileSystem::EnumerateDirectoryInternal(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const
	{
		return Impl().EnumerateDirectory(path, enumerator);
	}

	rkit::CBUniquePtr<rkit::ISeekableReadStream> DatFileSystem::OpenFileReadInternal(rkit::ByteStringView path)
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


namespace rkit
{
	HashValue_t Hasher<rgame::AutoLowerStringView>::ComputeHash(HashValue_t baseHash, const rgame::AutoLowerStringView &value)
	{
		return value.ComputeHash(baseHash);
	}

	HashValue_t Hasher<rgame::AutoLowerStringView>::ComputeHash(HashValue_t baseHash, const Span<const rgame::AutoLowerStringView> &values)
	{
		return DefaultSpanHasher<rgame::AutoLowerStringView>::ComputeHash(baseHash, values);
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::ZipFileSystemImpl)
RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::DatFileSystemImpl)
