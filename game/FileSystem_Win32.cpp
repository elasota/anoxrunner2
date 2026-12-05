#include "FileSystem.h"

#include "CommandLine.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/QuickSort.h>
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

	class Directory_Win32
	{
	public:
		void AddFile(rkit::String unicodeName);
		void AddDirectory(rkit::String unicodeName, rkit::UniquePtr<Directory_Win32> directory);
		void BuildLookup();

	private:
		struct FileInfo
		{
			NormalizedName m_name;
		};

		struct DirectoryInfo
		{
			NormalizedName m_name;
			rkit::UniquePtr<Directory_Win32> m_directory;
		};

		struct LookupInfo
		{
			size_t m_index = 0;
			bool m_isDirectory = false;
		};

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

		rkit::UniquePtr<rkit::IReadStream> OpenFileRead(rkit::ByteStringView path) override;

	private:
		void RecursiveScanDirectory(rkit::String path, DirScan_Win32 &dirScan, Directory_Win32 &dir, bool isRoot);

		rkit::Utf16String m_baseDirectoryPath;

		rkit::UniquePtr<Directory_Win32> m_rootDirectory;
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

		rkit::ProcessParallelSpans(cbuf.GetSpan(), m_normalizedName.ToSpan(), [](uint8_t &outCh, rkit::Utf8Char_t inCh)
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

	void Directory_Win32::AddFile(rkit::String unicodeName)
	{
		FileInfo fileInfo;
		fileInfo.m_name = NormalizedName(std::move(unicodeName));

		m_files.Append(std::move(fileInfo));
	}

	void Directory_Win32::AddDirectory(rkit::String unicodeName, rkit::UniquePtr<Directory_Win32> directory)
	{
		DirectoryInfo dirInfo;
		dirInfo.m_name = NormalizedName(std::move(unicodeName));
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

			RecursiveScanDirectory(std::move(gameDir), rootScan, *m_rootDirectory, true);
		}
	}

	rkit::UniquePtr<rkit::IReadStream> FileSystem_Win32::OpenFileRead(rkit::ByteStringView path)
	{
		return rkit::UniquePtr<rkit::IReadStream>();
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
				if (isRoot)
				{
					const NormalizedName normalizedName(dirScanItem.m_fileName);

					const rkit::ByteString nameBStr = normalizedName.GetNormalizedName();

					if (nameBStr.EndsWith(rkit::StringView(u8".zip").RemoveEncoding())
						|| nameBStr.EndsWith(rkit::StringView(u8".dat").RemoveEncoding()))
						this->m_rootArchives.Append(std::move(normalizedName));
					else
						dir.AddFile(dirScanItem.m_fileName);
				}
				else
					dir.AddFile(dirScanItem.m_fileName);
			}
		}

		for (const rkit::String &subDirName : subDirectoryNames)
		{
			rkit::String subDirFullPath;
			subDirFullPath.Format(u8"{}\\{}", path, subDirName);

			DirScan_Win32 subDirScan(subDirFullPath);
			rkit::UniquePtr<Directory_Win32> subDir = rkit::New<Directory_Win32>();

			RecursiveScanDirectory(std::move(subDirFullPath), subDirScan, *subDir, false);

			dir.AddDirectory(subDirName, std::move(subDir));
		}

		dir.BuildLookup();
	}

	rkit::UniquePtr<IBackendFileSystem> IBackendFileSystem::Create()
	{
		return rkit::New<FileSystem_Win32>();
	}
}
