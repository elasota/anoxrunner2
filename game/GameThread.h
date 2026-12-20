#pragma once

#include <rkit/Core/Opaque.h>

#include "SingletonManager.h"

namespace rgame
{
	class GameThreadImpl;

	class GameThread final : public RegisteredSingleton<GameThread>, public rkit::Opaque<GameThreadImpl>
	{
	public:
		void Prelaunch();
		void TickFrame();

		static rkit::UniquePtr<GameThread> Create();
	};
}
