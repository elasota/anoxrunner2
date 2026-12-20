#pragma once

#include <rkit/Core/Opaque.h>

#include "SingletonManager.h"

namespace rgame
{
	class GraphicsSubsystemImpl;

	struct IGraphicsSubsystem : public RegisteredSingleton<IGraphicsSubsystem>
	{
	public:
		virtual ~IGraphicsSubsystem() {}

		virtual void CreateWindow() = 0;

		static rkit::UniquePtr<IGraphicsSubsystem> Create();

	private:
	};
}
