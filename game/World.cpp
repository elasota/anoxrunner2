#include "World.h"

#include "AsyncFileLoader.h"
#include "BSPModel.h"
#include "BSPParser.h"
#include "Console.h"
#include "FileBlob.h"
#include "GraphicsSubsystem.h"
#include "Log.h"

#include <rkit/Core/NewDelete.h>

namespace rgame
{
	class WorldImpl final : public rkit::OpaqueImplementation<World>
	{
	public:
		friend class WorldManager;
		friend class WorldManagerImpl;
		friend class World;
	};

	class WorldManagerImpl final : public rkit::OpaqueImplementation<WorldManager>
	{
	public:
		friend class WorldManager;

		rkit::VoidCoroutine LoadMap(rkit::ICoroThread &thread, CIString mapName, bool loadEntities);

	private:
		rkit::UniquePtr<World> m_world;
	};

	void WorldManager::RegisterDependencies()
	{
		AsyncFileLoader::Register();
		Console::Register();
		IGraphicsSubsystem::Register();
	}

	void WorldManager::Initialize()
	{
	}

	void WorldManager::UnloadMap()
	{
		Impl().m_world.Reset();
	}

	rkit::VoidCoroutine WorldManager::LoadMap(rkit::ICoroThread &thread, CIString mapName, bool loadEntities)
	{
		mapName = "basement";

		rkit::Future<rkit::RCPtr<FileBlob>> fileBlobFuture = AsyncFileLoader::GetInstance().LoadEntireFile(CIString("maps/") + mapName + ".bsp");

		co_await thread.AwaitFuture(fileBlobFuture);

		if (!fileBlobFuture.HasResult())
		{
			co_return;
		}

		const FileBlob &blob = *fileBlobFuture.GetResult();
		rkit::Optional<BSPParseResult> parseResult = BSPParser::ParseModel(blob.GetContents());

		if (!parseResult.IsSet())
		{
			LogErrorFmt(u8"Failed to load map '{}'", mapName);
			co_return;
		}

		LogError(u8"Map load not yet implemented");
		co_return;
	}

	rkit::UniquePtr<WorldManager> WorldManager::Create()
	{
		return rkit::New<WorldManager>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::WorldManagerImpl)
RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::WorldImpl)
