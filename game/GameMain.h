#pragma once

#include <rkit/Core/Coroutine.h>

namespace rgame
{
	rkit::VoidCoroutine GameBoot(rkit::ICoroThread &thread);
	rkit::VoidCoroutine GameRunFrame(rkit::ICoroThread &thread);
}
