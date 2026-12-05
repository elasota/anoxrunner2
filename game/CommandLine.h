#pragma once

#include "SingletonManager.h"

#include <rkit/Core/Opaque.h>

namespace rgame
{
	class CommandLineImpl;

	class CommandLine final : public RegisteredSingleton<CommandLine>, public rkit::Opaque<CommandLineImpl>
	{
	public:
		void Parse(rkit::Span<const rkit::StringView> args);

		rkit::Optional<rkit::StringView> GetKeyedArg(rkit::StringView key);
		rkit::CallbackSpan<rkit::StringView, void *> GetUnkeyedArgs();

		static rkit::UniquePtr<CommandLine> Create();
	};
}
