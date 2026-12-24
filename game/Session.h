#pragma once

#include "SingletonManager.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class SessionManagerImpl;
	class SessionImpl;

	class Session final : public rkit::Opaque<SessionImpl>
	{
	};

	class SessionManager final : public rkit::Opaque<SessionManagerImpl>, public RegisteredSingleton<SessionManager>
	{
	public:
		void RegisterDependencies() override;
		void Initialize() override;

		static rkit::UniquePtr<SessionManager> Create();
	};
}
