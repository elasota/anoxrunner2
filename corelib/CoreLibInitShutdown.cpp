#include <rkit/Core/CoreLib.h>

namespace rkit
{
	void SetDefaultAssertHandler(IAssertHandler *assertHandler);
	bool InitCoreLibPlatform();
	void ShutdownCoreLibPlatform();

	RKIT_CORELIB_API bool InitCoreLib(IAssertHandler *assertHandler)
	{
		SetDefaultAssertHandler(assertHandler);

		if (!InitCoreLibPlatform())
			return false;

		return true;
	}

	RKIT_CORELIB_API void ShutdownCoreLib()
	{
		ShutdownCoreLibPlatform();
	}
}
