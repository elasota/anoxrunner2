#include "FileSystem.h"

#include "CommandLine.h"
#include "Log.h"
#include "PathUtils.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/NewDelete.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/String.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class CompositeFileSystem : public IFileSystem
	{
	public:
		rkit::UniquePtr<rkit::IReadStream> OpenFileRead(rkit::ByteStringView path) override;

		void Initialize() override;

		void RegisterDependencies() override;

	private:
		static bool IsDelimiterChar(uint8_t ch);

		rkit::HashMap<rkit::ByteString, rkit::UniquePtr<IFileSystem>> m_datArchives;
		rkit::Vector<rkit::UniquePtr<IFileSystem>> m_zipArchives;
		rkit::UniquePtr<IBackendFileSystem> m_systemFS;
	};

	rkit::UniquePtr<rkit::IReadStream> CompositeFileSystem::OpenFileRead(rkit::ByteStringView unnormalizedPath)
	{
		rkit::ByteString bstr;
		const rkit::Optional<rkit::ByteStringView> pathOpt = PathUtils::NormalizePath(unnormalizedPath, bstr);

		if (!pathOpt.IsSet())
			return rkit::UniquePtr<rkit::IReadStream>();

		const rkit::ByteStringView path = pathOpt.Get();

		for (size_t i = 0; i < m_zipArchives.Count(); i++)
		{
			rkit::UniquePtr<rkit::IReadStream> zipFSFile = m_zipArchives[m_zipArchives.Count() - 1 - i]->OpenFileRead(path);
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
					IFileSystem &fs = *it.Value();
					rkit::UniquePtr<rkit::IReadStream> datFSFile = m_systemFS->OpenFileRead(path.SubString(firstDelimiterPos.Get() + 1));
					if (datFSFile.IsValid())
						return datFSFile;
				}
			}
		}


		{
			rkit::UniquePtr<rkit::IReadStream> sysFSFile = m_systemFS->OpenFileRead(path);
			if (sysFSFile.IsValid())
				return sysFSFile;
		}

		return rkit::UniquePtr<rkit::IReadStream>();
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
	}

	rkit::UniquePtr<IFileSystem> IFileSystem::Create()
	{
		return rkit::New<CompositeFileSystem>();
	}
}
