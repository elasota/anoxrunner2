#pragma once

#include <coroutine>

namespace rkit::coro
{
	struct CoroFinalizer
	{
		void (*m_destroyAndRethrow)(std::coroutine_handle<> coroHandle, void *context);
		void *m_context;
	};
}
