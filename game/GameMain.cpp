#include "GameMain.h"
#include "FileSystem.h"
#include "AsyncFileLoader.h"
#include "Console.h"
#include "CIString.h"
#include "Log.h"

#include <rkit/Core/Future.h>
#include <rkit/Core/Pair.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	rkit::VoidCoroutine GameBoot(rkit::ICoroThread &thread)
	{
		// Cache config files
		struct CfgWaiter
		{
			rkit::ByteString m_path;
			AsyncFileLoader::FileBlobFuture_t m_contentsBlob;
		};

		LogInfo(u8"Caching configs");

		rkit::ByteStringView configsPrefix = "configs";

		rkit::Vector<CfgWaiter> cfgFiles;

		IFileSystem::GetInstance().EnumerateDirectoryWithFunc(configsPrefix, [&cfgFiles, configsPrefix](rkit::ByteStringView name, bool isDirectory)
			{
				CfgWaiter cfgWaiter;
				cfgWaiter.m_path.Format("{}/{}", configsPrefix, name);
				cfgWaiter.m_contentsBlob = AsyncFileLoader::GetInstance().LoadEntireFile(CIStringView(cfgWaiter.m_path));

				cfgFiles.Append(std::move(cfgWaiter));
			});

		for (const CfgWaiter &waiter : cfgFiles)
		{
			co_await thread.AwaitFuture(waiter.m_contentsBlob);

			if (waiter.m_contentsBlob.HasResult())
				FileCache::GetInstance().CacheFile(CIStringView(waiter.m_path), std::move(waiter.m_contentsBlob.GetResult()));
		}

		Console::GetInstance().AddCommandAndArgs(false, "exec", "default.cfg");
		Console::GetInstance().AddCommand(false, "d1");

		co_return;
	}

	rkit::VoidCoroutine GameRunFrame(rkit::ICoroThread &thread)
	{
		co_await Console::GetInstance().RunPendingCommands(thread);
		co_return;
	}
}
