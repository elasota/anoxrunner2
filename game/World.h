#pragma once

#include "SingletonManager.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class CIString;
	class WorldManagerImpl;
	class WorldImpl;

	class World final : public rkit::Opaque<WorldImpl>
	{
	};

	class WorldManager final : public rkit::Opaque<WorldManagerImpl>, public RegisteredSingleton<WorldManager>
	{
	public:
		void RegisterDependencies() override;
		void Initialize() override;

		void UnloadMap();
		rkit::VoidCoroutine LoadMap(rkit::ICoroThread &thread, CIString mapName, bool loadEntities);

		static rkit::UniquePtr<WorldManager> Create();
	};
}
