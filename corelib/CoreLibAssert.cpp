#include <rkit/Core/CoreLib.h>
#include <rkit/Core/RKitAssert.h>

#if !!RKIT_ENABLE_ASSERTS

namespace rkit
{
	IAssertHandler *g_defaultAssertHandler = nullptr;

	void SetDefaultAssertHandler(IAssertHandler *assertHandler)
	{
		g_defaultAssertHandler = assertHandler;
	}

	RKIT_CORELIB_API IAssertHandler* GetDefaultAssertHandler()
	{
		return g_defaultAssertHandler;
	}
}

RKIT_CORELIB_API void rkit::priv::DefaultAssertHandler::StaticAssertionFailure(const char *exprStr, const char *file, unsigned int line, const DefaultAssertHandler *handler)
{
	if (g_defaultAssertHandler)
		g_defaultAssertHandler->AssertionFailure(exprStr, file, line);
}

#endif
