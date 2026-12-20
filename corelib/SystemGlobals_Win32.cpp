#include "SystemGlobals_Win32.h"

namespace rkit
{
	SystemGlobals_Win32 g_systemGlobals_win32;

	bool InitCoreLibPlatform()
	{
#if !!RKIT_IS_DEBUG
		g_systemGlobals_win32.m_kernelBaseModule = ::LoadLibraryW(L"KernelBase.dll");
		if (g_systemGlobals_win32.m_kernelBaseModule)
			g_systemGlobals_win32.m_setThreadDescriptionProc = reinterpret_cast<SetThreadDescriptionProc_Win32_t>(GetProcAddress(g_systemGlobals_win32.m_kernelBaseModule, "SetThreadDescription"));
		else
			g_systemGlobals_win32.m_setThreadDescriptionProc = nullptr;
#endif

		return true;
	}

	void ShutdownCoreLibPlatform()
	{
		if (g_systemGlobals_win32.m_kernelBaseModule)
		{
			FreeLibrary(g_systemGlobals_win32.m_kernelBaseModule);
			g_systemGlobals_win32.m_kernelBaseModule = nullptr;
		}
	}
}
