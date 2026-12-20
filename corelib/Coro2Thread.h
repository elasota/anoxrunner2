#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/RKitAssert.h>
#include <rkit/Core/Coroutine.h>

namespace rkit::utils
{
	class Coro2ThreadBase : public ICoroThread
	{
	public:
		static CBUniquePtr<Coro2ThreadBase> Create(ICallbackMemAllocator& alloc, size_t stackSize, rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !RKIT_ENABLE_ASSERTS
			, nullptr_t assertDriver
#else
			, IAssertHandler *assertHandler
#endif
		);
	};
} // rkit::utils
