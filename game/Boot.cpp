#include "Main.h"

#include <rkit/Core/Span.h>

#include "FileSystem.h"

namespace rgame
{
	ProgramState BootProgram(rkit::Span<const rkit::StringView> args)
	{
		IFileSystem::RegisterWithFactory(IFileSystem::Create);

		return ProgramState::Continue;
	}
}
