#pragma once

#include <rkit/Core/CoreProtos.h>

namespace rgame
{
	enum class ProgramState
	{
		ExitSuccess,
		ExitFailure,
		Continue,
	};

	void PreBootProgram();
	ProgramState BootProgram(rkit::Span<const rkit::StringView> args);
	ProgramState RunProgramFrame();
	void ShutdownProgram();
}
