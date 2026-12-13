#include "FileSystem.h"

#include "CommandLine.h"
#include "Log.h"
#include "PathUtils.h"
#include "ZipFileSystem.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/String.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class CompositeFileSystem : public IFileSystem
	{
	public:
		void Initialize() override;

		void RegisterDependencies() override;

	protected:
		rkit::CBUniquePtr<rkit::ISeekableReadStream> OpenFileReadInternal(rkit::ByteStringView path) override;

	private:
		static bool IsDelimiterChar(uint8_t ch);

		rkit::HashMap<rkit::ByteString, rkit::UniquePtr<IFileSystem>> m_datArchives;
		rkit::Vector<rkit::UniquePtr<IFileSystem>> m_zipArchives;
		rkit::UniquePtr<IBackendFileSystem> m_systemFS;
	};

	rkit::CBUniquePtr<rkit::ISeekableReadStream> CompositeFileSystem::OpenFileReadInternal(rkit::ByteStringView unnormalizedPath)
	{
		rkit::ByteString bstr;
		const rkit::Optional<rkit::ByteStringView> pathOpt = PathUtils::NormalizePath(unnormalizedPath, bstr);

		if (!pathOpt.IsSet())
			return rkit::CBUniquePtr<rkit::ISeekableReadStream>();

		const rkit::ByteStringView path = pathOpt.Get();

		for (size_t i = 0; i < m_zipArchives.Count(); i++)
		{
			rkit::CBUniquePtr<rkit::ISeekableReadStream> zipFSFile = m_zipArchives[m_zipArchives.Count() - 1 - i]->OpenFileRead(path);
			if (zipFSFile.IsValid())
				return zipFSFile;
		}

		{
			rkit::Optional<size_t> firstDelimiterPos;

			for (size_t i = 0; i < path.Length(); i++)
			{
				if (i == '/')
				{
					firstDelimiterPos = i;
					break;
				}
			}

			if (firstDelimiterPos.IsSet())
			{
				const rkit::HashMap<rkit::ByteString, rkit::UniquePtr<IFileSystem>>::ConstIterator_t it =
					m_datArchives.Find(path.SubString(0, firstDelimiterPos.IsSet()));

				if (it != m_datArchives.end())
				{
					IFileSystem &datFS = *it.Value();
					rkit::CBUniquePtr<rkit::ISeekableReadStream> datFSFile = datFS.OpenFileRead(path.SubString(firstDelimiterPos.Get() + 1));
					if (datFSFile.IsValid())
						return datFSFile;
				}
			}
		}

		{
			rkit::UniquePtr<rkit::ISeekableReadStream> sysFSFile = m_systemFS->OpenFileRead(path);
			if (sysFSFile.IsValid())
				return sysFSFile;
		}

		return rkit::UniquePtr<rkit::ISeekableReadStream>();
	}

	void CompositeFileSystem::RegisterDependencies()
	{
		LogManager::Register();
		CommandLine::Register();
	}

	void CompositeFileSystem::Initialize()
	{
		m_systemFS = IBackendFileSystem::Create();
		m_systemFS->Initialize();

		for (rkit::ByteStringView archiveName : m_systemFS->GetArchives())
		{
			if (archiveName.EndsWith(rkit::StringView(u8".zip").RemoveEncoding()))
			{
				rkit::UniquePtr<IFileSystem> zipArchive;
				rkit::UniquePtr<rkit::ISeekableReadStream> zipStream = m_systemFS->OpenArchive(archiveName);
				if (zipStream.IsValid())
					zipArchive = ZipFileSystem::Create(std::move(zipStream));
				if (zipArchive.IsValid())
				{
					m_zipArchives.Append(std::move(zipArchive));
					LogErrorFmt(u8"Mounted zip archive {}", archiveName);
				}
				else
					LogErrorFmt(u8"Failed to open zip archive {}", archiveName);
			}
			else if (archiveName.EndsWith(rkit::StringView(u8".dat").RemoveEncoding()))
			{
				rkit::UniquePtr<IFileSystem> datArchive;
				rkit::UniquePtr<rkit::ISeekableReadStream> datStream = m_systemFS->OpenArchive(archiveName);
				if (datStream.IsValid())
					datArchive = DatFileSystem::Create(std::move(datStream));
				if (datArchive.IsValid())
				{
					rkit::ByteString datArcNameStr;
					datArcNameStr.Set(archiveName.SubString(0, archiveName.Length() - 4));

					m_datArchives.Set(std::move(datArcNameStr), std::move(datArchive));

					LogErrorFmt(u8"Mounted afs archive {}", archiveName);
				}
				else
					LogErrorFmt(u8"Failed to open dat archive {}", archiveName);
			}
		}
	}

	rkit::UniquePtr<IFileSystem> IFileSystem::Create()
	{
		return rkit::New<CompositeFileSystem>();
	}
}
