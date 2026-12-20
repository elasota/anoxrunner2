#define SDL_MAIN_USE_CALLBACKS	1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <rkit/Core/UniquePtr.h>
#include <rkit/Core/String.h>
#include <rkit/Core/Vector.h>

#include "Main.h"

static SDL_AppResult ProgramToAppResult(rgame::ProgramState programState)
{
	switch (programState)
	{
	case rgame::ProgramState::Continue:
		return SDL_APP_CONTINUE;
	case rgame::ProgramState::ExitSuccess:
		return SDL_APP_SUCCESS;
	case rgame::ProgramState::ExitFailure:
	default:
		return SDL_APP_FAILURE;
	}
}

SDL_AppResult SDL_AppInit(void **appState, int argc, char *argv[])
{
	rgame::PreBootProgram();

	rkit::Vector<rkit::String> args;

	for (int i = 1; i < argc; i++)
	{
		const char *arg = argv[i];

		size_t argLength = strlen(arg);

		rkit::Span<const rkit::Utf8Char_t> span(reinterpret_cast<const rkit::Utf8Char_t *>(arg), argLength);

		rkit::String str;
		str.Set(span);
		args.Append(str);
	}

	rkit::Vector<rkit::StringView> argViews;

	argViews.Resize(args.Count());

	rkit::ProcessParallelSpans(argViews.ToSpan(), args.ToSpan(), [](rkit::StringView &outView, const rkit::String &str)
		{
			outView = str;
		});

	return ProgramToAppResult(rgame::BootProgram(argViews.ToSpan()));
}

SDL_AppResult SDL_AppEvent(void *appState, SDL_Event *event)
{
	return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appState)
{
	return ProgramToAppResult(rgame::RunProgramFrame());
	return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appState, SDL_AppResult result)
{
	rgame::ShutdownProgram();
}
