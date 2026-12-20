#include "FileSystem.h"

#include "CommandLine.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/QuickSort.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/String.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Vector.h>

#include <rkit/Win32/IncludeWindows.h>

namespace rgame
{
	class NormalizedName
	{
	public:
		NormalizedName() = default;
		explicit NormalizedName(rkit::String unicodeName);

		const rkit::String &GetUnicodeName() const;
		const rkit::ByteString &GetNormalizedName() const;

		std::strong_ordering operator<=>(const NormalizedName &other) const;

	private:
		rkit::String m_unicodeName;
		rkit::ByteString m_normalizedName;
	};

	class File_Win32 final : public rkit::ISeekableReadWriteStream
	{
	public:
		~File_Win32();

		bool Open(const wchar_t *path, DWORD access, DWORD shareMode, DWORD creationDisposition);

		rkit::Optional<size_t> ReadPartial(void *data, size_t count) override;
		rkit::Optional<size_t> WritePartial(const void *data, size_t count) override;
		bool Flush() override;
		bool SeekStart(rkit::FilePos_t pos) override;
		bool SeekCurrent(rkit::FileOffset_t pos) override;
		bool SeekEnd(rkit::FileOffset_t pos) override;
		rkit::FilePos_t Tell() const override;
		rkit::FilePos_t GetSize() const override;
		bool Truncate(rkit::FilePos_t size) override;

	private:
		HANDLE m_handle = INVALID_HANDLE_VALUE;
	};

	class Directory_Win32
	{
	public:
		struct FileInfo
		{
			NormalizedName m_name;
		};

		struct DirectoryInfo
		{
			NormalizedName m_name;
			rkit::UniquePtr<Directory_Win32> m_directory;
		};

		using GetFileCBSpan_t = rkit::CallbackSpan<const FileInfo *, const Directory_Win32 *>;
		using GetDirCBSpan_t = rkit::CallbackSpan<const DirectoryInfo *, const Directory_Win32 *>;

		void AddFile(NormalizedName normalizedName);
		void AddDirectory(NormalizedName normalizedName, rkit::UniquePtr<Directory_Win32> directory);
		void BuildLookup();

		const DirectoryInfo *GetDirectory(rkit::ByteStringView name) const;
		const FileInfo *GetFile(rkit::ByteStringView name) const;

		GetFileCBSpan_t GetFiles() const;
		GetDirCBSpan_t GetDirectories() const;

	private:
		struct LookupInfo
		{
			size_t m_index = 0;
			bool m_isDirectory = false;
		};

		static const DirectoryInfo *GetDirectorySpanCB(Directory_Win32 const *const &self, size_t index);
		static const FileInfo *GetFileSpanCB(Directory_Win32 const *const &self, size_t index);

		rkit::Vector<FileInfo> m_files;
		rkit::Vector<DirectoryInfo> m_directories;
		rkit::HashMap<rkit::ByteStringView, LookupInfo> m_fileLookup;
	};

	class DirScan_Win32
	{
	public:
		struct ScanInfo
		{
			rkit::String m_fileName;
			bool m_isDirectory = false;
		};

		DirScan_Win32() = delete;
		explicit DirScan_Win32(rkit::String directory);
		~DirScan_Win32();

		rkit::Optional<ScanInfo> GetNext();

		void Close();

	private:
		HANDLE m_handle = INVALID_HANDLE_VALUE;
		WIN32_FIND_DATAW m_findData = {};
	};

	class FileSystem_Win32 final : public IBackendFileSystem
	{
	public:
		FileSystem_Win32();

		void Initialize() override;

		rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileRead(rkit::ByteStringView path) override;
		rkit::UniquePtr<rkit::ISeekableReadStream> OpenArchive(rkit::ByteStringView path) override;
		rkit::CallbackSpan<rkit::ByteStringView, const void *> GetArchives() const override;

		bool EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const override;

	private:
		static rkit::UniquePtr<rkit::ISeekableReadStream> OpenFileReadAbs(rkit::StringView fullPath);

		static rkit::ByteStringView GetRootArchiveCB(void const *const &key, size_t index);

		void RecursiveScanDirectory(rkit::String path, DirScan_Win32 &dirScan, Directory_Win32 &dir, bool isRoot);

		rkit::String m_baseDirectoryPath;

		rkit::UniquePtr<Directory_Win32> m_rootDirectory;

		rkit::HashMap<rkit::ByteStringView, size_t> m_rootArchiveLookup;
		rkit::Vector<NormalizedName> m_rootArchives;
	};
}

namespace rgame
{
	NormalizedName::NormalizedName(rkit::String unicodeName)
		: m_unicodeName(std::move(unicodeName))
	{
		rkit::ByteStringConstructionBuffer cbuf;
		cbuf.Allocate(m_unicodeName.Length());

		rkit::ProcessParallelSpans(cbuf.GetSpan(), m_unicodeName.ToSpan(), [](uint8_t &outCh, rkit::Utf8Char_t inCh)
			{
				uint8_t chByte = static_cast<uint8_t>(inCh);
				if (chByte >= 'A' && chByte <= 'Z')
					chByte = (chByte - 'A' + 'a');

				outCh = chByte;
			});

		m_normalizedName = rkit::ByteString(std::move(cbuf));
	}

	const rkit::String &NormalizedName::GetUnicodeName() const
	{
		return m_unicodeName;
	}

	const rkit::ByteString &NormalizedName::GetNormalizedName() const
	{
		return m_normalizedName;
	}

	std::strong_ordering NormalizedName::operator<=>(const NormalizedName &other) const
	{
		const std::strong_ordering normalizedOrdering = (m_normalizedName <=> other.m_normalizedName);

		if (normalizedOrdering != std::strong_ordering::equal)
			return normalizedOrdering;

		return m_unicodeName <=> other.m_unicodeName;
	}

	bool File_Win32::Open(const wchar_t *path, DWORD access, DWORD shareMode, DWORD creationDisposition)
	{
		m_handle = ::CreateFileW(path, access, shareMode, nullptr, creationDisposition, FILE_ATTRIBUTE_NORMAL, nullptr);
		return m_handle != INVALID_HANDLE_VALUE;
	}

	rkit::Optional<size_t> File_Win32::ReadPartial(void *data, size_t count)
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return rkit::Optional<size_t>();

		size_t amountRead = 0;
		while (count > 0)
		{
			DWORD amountToReadThisChunk = std::numeric_limits<DWORD>::max();
			if (amountToReadThisChunk > count)
				amountToReadThisChunk = static_cast<DWORD>(count);

			DWORD amountReadThisChunk = 0;
			if (!::ReadFile(m_handle, data, amountToReadThisChunk, &amountReadThisChunk, nullptr))
				return rkit::Optional<size_t>();

			amountRead += amountReadThisChunk;
			count -= amountReadThisChunk;
			data = static_cast<uint8_t *>(data) + amountReadThisChunk;

			if (amountReadThisChunk != amountToReadThisChunk)
				break;
		}

		return amountRead;
	}

	rkit::Optional<size_t> File_Win32::WritePartial(const void *data, size_t count)
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return rkit::Optional<size_t>();

		size_t amountWritten = 0;
		while (count > 0)
		{
			DWORD amountToWriteThisChunk = std::numeric_limits<DWORD>::max();
			if (amountToWriteThisChunk > count)
				amountToWriteThisChunk = static_cast<DWORD>(count);

			DWORD amountWrittenThisChunk = 0;
			if (!::WriteFile(m_handle, data, amountToWriteThisChunk, &amountWrittenThisChunk, nullptr))
				return rkit::Optional<size_t>();

			amountWritten += amountWrittenThisChunk;
			count -= amountWrittenThisChunk;
			data = static_cast<const uint8_t *>(data) + amountWrittenThisChunk;

			if (amountWrittenThisChunk != amountToWriteThisChunk)
				break;
		}

		return amountWritten;
	}

	bool File_Win32::Flush()
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return false;

		return !!::FlushFileBuffers(m_handle);
	}

	bool File_Win32::SeekStart(rkit::FilePos_t pos)
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return false;

		LARGE_INTEGER posLI = {};
		posLI.QuadPart = pos;

		return !!::SetFilePointerEx(m_handle, posLI, nullptr, FILE_BEGIN);
	}

	bool File_Win32::SeekCurrent(rkit::FileOffset_t pos)
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return false;

		LARGE_INTEGER posLI = {};
		posLI.QuadPart = pos;

		return !!::SetFilePointerEx(m_handle, posLI, nullptr, FILE_CURRENT);
	}

	bool File_Win32::SeekEnd(rkit::FileOffset_t pos)
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return false;

		LARGE_INTEGER posLI = {};
		posLI.QuadPart = pos;

		return !!::SetFilePointerEx(m_handle, posLI, nullptr, FILE_END);
	}

	rkit::FilePos_t File_Win32::Tell() const
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return 0;

		LARGE_INTEGER moveDistLI = {};
		LARGE_INTEGER newFilePointer = {};

		if (!::SetFilePointerEx(m_handle, moveDistLI, &newFilePointer, FILE_CURRENT))
			return 0;

		return static_cast<rkit::FilePos_t>(newFilePointer.QuadPart);
	}

	rkit::FilePos_t File_Win32::GetSize() const
	{
		if (m_handle == INVALID_HANDLE_VALUE)
			return 0;

		LARGE_INTEGER fileSizeLI = {};
		if (!::GetFileSizeEx(m_handle, &fileSizeLI))
			return 0;

		return static_cast<rkit::FilePos_t>(fileSizeLI.QuadPart);
	}

	bool File_Win32::Truncate(rkit::FilePos_t size)
	{
		LARGE_INTEGER sizeLI = {};

		if (!::GetFileSizeEx(m_handle, &sizeLI))
			return false;

		if (size == static_cast<uint64_t>(sizeLI.QuadPart))
			return true;

		if (size < static_cast<uint64_t>(sizeLI.QuadPart))
			return false;

		LARGE_INTEGER oldPointerLI = {};
		LARGE_INTEGER moveDistLI = {};
		if (!::SetFilePointerEx(m_handle, moveDistLI, &oldPointerLI, FILE_CURRENT))
			return false;

		if (static_cast<uint64_t>(oldPointerLI.QuadPart) != size)
		{
			moveDistLI.QuadPart = size;
			if (!::SetFilePointerEx(m_handle, moveDistLI, nullptr, FILE_BEGIN))
				return false;
		}

		if (!::SetEndOfFile(m_handle))
			return false;

		if (static_cast<uint64_t>(oldPointerLI.QuadPart) != size)
		{
			if (!::SetFilePointerEx(m_handle, oldPointerLI, nullptr, FILE_BEGIN))
				return false;
		}

		return true;
	}

	File_Win32::~File_Win32()
	{
		if (m_handle != INVALID_HANDLE_VALUE)
			::CloseHandle(m_handle);
	}

	void Directory_Win32::AddFile(NormalizedName normalizedName)
	{
		FileInfo fileInfo;
		fileInfo.m_name = std::move(normalizedName);

		m_files.Append(std::move(fileInfo));
	}

	void Directory_Win32::AddDirectory(NormalizedName normalizedName, rkit::UniquePtr<Directory_Win32> directory)
	{
		DirectoryInfo dirInfo;
		dirInfo.m_name = std::move(normalizedName);
		dirInfo.m_directory = std::move(directory);

		m_directories.Append(std::move(dirInfo));
	}

	void Directory_Win32::BuildLookup()
	{
		rkit::QuickSort(m_files.begin(), m_files.end(), [](const FileInfo &fileA, const FileInfo &fileB)
			{
				return fileA.m_name < fileB.m_name;
			});

		rkit::QuickSort(m_directories.begin(), m_directories.end(), [](const DirectoryInfo &dirA, const DirectoryInfo &dirB)
			{
				return dirA.m_name < dirB.m_name;
			});

		for (size_t i = 0; i < m_files.Count(); i++)
		{
			const FileInfo &fileInfo = m_files[i];

			LookupInfo lookupInfo;
			lookupInfo.m_index = i;
			lookupInfo.m_isDirectory = false;

			m_fileLookup.Set(fileInfo.m_name.GetNormalizedName(), lookupInfo);
		}

		for (size_t i = 0; i < m_directories.Count(); i++)
		{
			const DirectoryInfo &dirInfo = m_directories[i];

			LookupInfo lookupInfo;
			lookupInfo.m_index = i;
			lookupInfo.m_isDirectory = true;

			m_fileLookup.Set(dirInfo.m_name.GetNormalizedName(), lookupInfo);
		}
	}

	const Directory_Win32::DirectoryInfo *Directory_Win32::GetDirectory(rkit::ByteStringView name) const
	{
		const rkit::HashMap<rkit::ByteStringView, LookupInfo>::ConstIterator_t it = m_fileLookup.Find(name);

		if (it == m_fileLookup.end() || !it.Value().m_isDirectory)
			return nullptr;

		return &m_directories[it.Value().m_index];
	}

	const Directory_Win32::FileInfo *Directory_Win32::GetFile(rkit::ByteStringView name) const
	{
		const rkit::HashMap<rkit::ByteStringView, LookupInfo>::ConstIterator_t it = m_fileLookup.Find(name);

		if (it == m_fileLookup.end() || it.Value().m_isDirectory)
			return nullptr;

		return &m_files[it.Value().m_index];
	}

	Directory_Win32::GetFileCBSpan_t Directory_Win32::GetFiles() const
	{
		return GetFileCBSpan_t(GetFileSpanCB, this, m_files.Count());
	}

	Directory_Win32::GetDirCBSpan_t Directory_Win32::GetDirectories() const
	{
		return GetDirCBSpan_t(GetDirectorySpanCB, this, m_directories.Count());
	}

	const Directory_Win32::DirectoryInfo *Directory_Win32::GetDirectorySpanCB(Directory_Win32 const *const &self, size_t index)
	{
		return &self->m_directories[index];
	}

	const Directory_Win32::FileInfo *Directory_Win32::GetFileSpanCB(Directory_Win32 const *const &self, size_t index)
	{
		return &self->m_files[index];
	}

	DirScan_Win32::DirScan_Win32(rkit::String directory)
	{
		directory += u8"\\*";

		rkit::Utf16String string16;
		if (!string16.ConvertFrom(rkit::StringView(directory)))
			return;

		m_handle = ::FindFirstFileW(reinterpret_cast<const wchar_t *>(string16.CStr()), &m_findData);
	}

	DirScan_Win32::~DirScan_Win32()
	{
		Close();
	}

	rkit::Optional<DirScan_Win32::ScanInfo> DirScan_Win32::GetNext()
	{
		while (m_handle != INVALID_HANDLE_VALUE)
		{
			DirScan_Win32::ScanInfo scanInfo;

			rkit::Utf16StringView utf16Name(reinterpret_cast<const rkit::Utf16Char_t *>(m_findData.cFileName), wcslen(m_findData.cFileName));

			const bool convertedOK = scanInfo.m_fileName.ConvertFrom(utf16Name);
			const bool isDirectory = ((m_findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);

			if (!::FindNextFileW(m_handle, &m_findData))
				Close();

			if (convertedOK && scanInfo.m_fileName != u8"." && scanInfo.m_fileName != u8"..")
			{
				scanInfo.m_isDirectory = isDirectory;
				return scanInfo;
			}
		}

		return rkit::Optional<DirScan_Win32::ScanInfo>();
	}

	void DirScan_Win32::Close()
	{
		if (m_handle != INVALID_HANDLE_VALUE)
		{
			::FindClose(m_handle);
			m_handle = INVALID_HANDLE_VALUE;
		}
	}

	FileSystem_Win32::FileSystem_Win32()
	{
	}

	void FileSystem_Win32::Initialize()
	{
		rkit::Optional<rkit::StringView> gameDirOpt = CommandLine::GetInstance().GetKeyedArg(u8"gamedir");

		if (gameDirOpt.IsSet())
		{
			rkit::String gameDir;
			gameDir.Set(gameDirOpt.Get());

			while (gameDir.EndsWith(u8'/') || gameDir.EndsWith(u8'\\'))
				gameDir = gameDir.SubString(0, gameDir.Length() - 1);

			gameDir += u8"\\anoxdata";

			DirScan_Win32 rootScan(gameDir);
			m_rootDirectory = rkit::New<Directory_Win32>();

			m_baseDirectoryPath = gameDir;

			RecursiveScanDirectory(std::move(gameDir), rootScan, *m_rootDirectory, true);
		}

		for (size_t i = 0; i < m_rootArchives.Count(); i++)
			m_rootArchiveLookup.Set(m_rootArchives[i].GetNormalizedName(), i);
	}

	rkit::UniquePtr<rkit::ISeekableReadStream> FileSystem_Win32::OpenFileRead(rkit::ByteStringView path)
	{
		rkit::Vector<rkit::Utf8Char_t> constructedPath;

		constructedPath.Append(m_baseDirectoryPath.ToSpan());
		constructedPath.Append(u8'\\');

		Directory_Win32 *directory = m_rootDirectory.Get();
		for (;;)
		{
			size_t delimiterPos = 0;
			for (const uint8_t ch : path)
			{
				if (ch == '/')
					break;
				delimiterPos++;
			}

			if (delimiterPos == path.Length())
			{
				const Directory_Win32::FileInfo *fileInfo = directory->GetFile(path);
				if (!fileInfo)
					return rkit::UniquePtr<rkit::ISeekableReadStream>();

				constructedPath.Append(fileInfo->m_name.GetUnicodeName().ToSpan());
				return OpenFileReadAbs(rkit::StringView(constructedPath.ToSpan()));
			}
			else
			{
				const rkit::ByteStringView pathFilePart = path.SubString(delimiterPos + 1);

				const Directory_Win32::DirectoryInfo *dirInfo = directory->GetDirectory(path);
				if (!dirInfo)
					return rkit::UniquePtr<rkit::ISeekableReadStream>();

				directory = dirInfo->m_directory.Get();
				constructedPath.Append(dirInfo->m_name.GetUnicodeName().ToSpan());
				constructedPath.Append(u8'\\');

				path = pathFilePart;
			}
		}

		return rkit::UniquePtr<rkit::ISeekableReadStream>();
	}

	bool FileSystem_Win32::EnumerateDirectory(rkit::ByteStringView path, const DirectoryEnumerator &enumerator) const
	{
		Directory_Win32 *directory = m_rootDirectory.Get();
		for (;;)
		{
			size_t delimiterPos = 0;
			for (const uint8_t ch : path)
			{
				if (ch == '/')
					break;
				delimiterPos++;
			}

			if (delimiterPos == path.Length())
			{
				const Directory_Win32::DirectoryInfo *dirInfo = directory->GetDirectory(path);
				if (!dirInfo)
					return false;

				for (const Directory_Win32::FileInfo *subFile : dirInfo->m_directory->GetFiles())
					enumerator.m_enumerateItem(enumerator.m_userdata, subFile->m_name.GetNormalizedName(), false);

				for (const Directory_Win32::DirectoryInfo *subDir : dirInfo->m_directory->GetDirectories())
					enumerator.m_enumerateItem(enumerator.m_userdata, subDir->m_name.GetNormalizedName(), true);

				return true;
			}
			else
			{
				const rkit::ByteStringView pathFilePart = path.SubString(delimiterPos + 1);

				const Directory_Win32::DirectoryInfo *dirInfo = directory->GetDirectory(path);
				if (!dirInfo)
					return false;

				directory = dirInfo->m_directory.Get();

				path = pathFilePart;
			}
		}

		return false;
	}

	rkit::UniquePtr<rkit::ISeekableReadStream> FileSystem_Win32::OpenArchive(rkit::ByteStringView path)
	{
		const rkit::HashMap<rkit::ByteStringView, size_t>::ConstIterator_t it = this->m_rootArchiveLookup.Find(path);

		if (it == m_rootArchiveLookup.end())
			return nullptr;

		return OpenFileReadAbs(m_baseDirectoryPath + rkit::StringView(u8"\\") + m_rootArchives[it.Value()].GetUnicodeName());
	}

	rkit::UniquePtr<rkit::ISeekableReadStream> FileSystem_Win32::OpenFileReadAbs(rkit::StringView fullPath)
	{
		rkit::Utf16String name16;
		if (!name16.ConvertFrom(fullPath))
			return nullptr;

		rkit::UniquePtr<File_Win32> winFile = rkit::New<File_Win32>();

		if (!winFile->Open(reinterpret_cast<const wchar_t *>(name16.CStr()), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING))
			return nullptr;

		return winFile;
	}

	rkit::CallbackSpan<rkit::ByteStringView, const void *> FileSystem_Win32::GetArchives() const
	{
		return rkit::CallbackSpan<rkit::ByteStringView, const void *>(GetRootArchiveCB, this, m_rootArchives.Count());
	}

	rkit::ByteStringView FileSystem_Win32::GetRootArchiveCB(void const *const &key, size_t index)
	{
		return static_cast<const FileSystem_Win32 *>(key)->m_rootArchives[index].GetNormalizedName();
	}

	void FileSystem_Win32::RecursiveScanDirectory(rkit::String path, DirScan_Win32 &dirScan, Directory_Win32 &dir, bool isRoot)
	{
		rkit::Vector<rkit::String> subDirectoryNames;

		for (;;)
		{
			rkit::Optional<DirScan_Win32::ScanInfo> dirScanItemOpt = dirScan.GetNext();
			if (!dirScanItemOpt.IsSet())
				break;

			const DirScan_Win32::ScanInfo &dirScanItem = dirScanItemOpt.Get();

			if (dirScanItem.m_isDirectory)
				subDirectoryNames.Append(dirScanItem.m_fileName);
			else
			{
				NormalizedName normalizedName(dirScanItem.m_fileName);

				if (isRoot)
				{
					const rkit::ByteString nameBStr = normalizedName.GetNormalizedName();

					if (nameBStr.EndsWith(rkit::StringView(u8".zip").RemoveEncoding())
						|| nameBStr.EndsWith(rkit::StringView(u8".dat").RemoveEncoding()))
						this->m_rootArchives.Append(std::move(normalizedName));
					else
						dir.AddFile(std::move(normalizedName));
				}
				else
					dir.AddFile(std::move(normalizedName));
			}
		}

		for (const rkit::String &subDirName : subDirectoryNames)
		{
			rkit::String subDirFullPath;
			subDirFullPath.Format(u8"{}\\{}", path, subDirName);

			DirScan_Win32 subDirScan(subDirFullPath);
			rkit::UniquePtr<Directory_Win32> subDir = rkit::New<Directory_Win32>();

			RecursiveScanDirectory(std::move(subDirFullPath), subDirScan, *subDir, false);

			dir.AddDirectory(NormalizedName(subDirName), std::move(subDir));
		}

		dir.BuildLookup();
	}

	rkit::UniquePtr<IBackendFileSystem> IBackendFileSystem::Create()
	{
		return rkit::New<FileSystem_Win32>();
	}
}
