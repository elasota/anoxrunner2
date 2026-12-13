#include "Main.h"

#include <rkit/Core/Span.h>
#include <rkit/Core/String.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Vector.h>

#include "Log.h"
#include "CommandLine.h"
#include "FileSystem.h"

namespace rgame
{
	ProgramState BootProgram(rkit::Span<const rkit::StringView> args)
	{
		CommandLine::Register();

		CommandLine::GetInstance().Parse(args);

		LogManager::Register();

		LogInfo(u8"Starting up");

		IFileSystem::Register();

		return ProgramState::Continue;
	}
}
