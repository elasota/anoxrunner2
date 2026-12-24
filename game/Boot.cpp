#include "Main.h"

#include <rkit/Core/Span.h>
#include <rkit/Core/String.h>
#include <rkit/Core/StringView.h>
#include <rkit/Core/Vector.h>

#include "AsyncFileLoader.h"
#include "Console.h"
#include "Error.h"
#include "GameThread.h"
#include "GraphicsSubsystem.h"
#include "Log.h"
#include "CommandLine.h"
#include "FileSystem.h"
#include "Session.h"
#include "Vars.h"
#include "World.h"

#include <rkit/Core/Future.h>

namespace rgame
{
	rkit::IAssertHandler *GetPlatformDefaultAssertHandler();

	void PreBootProgram()
	{
		rkit::InitCoreLib(GetPlatformDefaultAssertHandler());
	}

	ProgramState BootProgram(rkit::Span<const rkit::StringView> args)
	{
		CommandLine::Register();

		CommandLine::GetInstance().Parse(args);

		LogManager::Register();
		Console::Register();
		VarsManager::Register();

		LogInfo(u8"Starting up");

		LogInfo(u8"Starting file system");
		IFileSystem::Register();
		AsyncFileLoader::Register();

		LogInfo(u8"Starting graphics subsystem");

		IGraphicsSubsystem::Register();
		IGraphicsSubsystem::GetInstance().CreateWindow();

		LogInfo(u8"Starting game systems");
		SessionManager::Register();

		LogInfo(u8"Starting game thread");
		GameThread::Register();
		GameThread::GetInstance().Prelaunch();

		LogInfo(u8"Startup completed");

		return ProgramState::Continue;
	}

	ProgramState RunProgramFrame()
	{
		GameThread::GetInstance().TickFrame();

		return ProgramState::Continue;
	}

	void ShutdownProgram()
	{
		rkit::ShutdownCoreLib();
	}
}
