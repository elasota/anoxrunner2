#pragma once

#include "SingletonManager.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class CIString;
	class CVarImpl;
	class VarsManagerImpl;

	class CVar final : public rkit::Opaque<CVarImpl>
	{
	public:
		rkit::ByteStringView GetString() const;
		float GetFloat() const;
	};

	class VarsManager final : public rkit::Opaque<VarsManagerImpl>, public RegisteredSingleton<VarsManager>
	{
	public:
		void RegisterDependencies() override;

		void Initialize() override;

		void RegisterVar(rkit::ByteStringView name);
		CVar *FindVar(rkit::ByteStringView name);

		static rkit::UniquePtr<VarsManager> Create();
	};
}
