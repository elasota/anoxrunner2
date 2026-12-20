#pragma once

#include <rkit/Win32/IncludeWindows.h>
#include <stdint.h>

namespace rkit
{
	typedef HRESULT(WINAPI *SetThreadDescriptionProc_Win32_t)(HANDLE hThread, PCWSTR lpThreadDescription);

	struct SystemGlobals_Win32
	{
		HMODULE m_kernelBaseModule = nullptr;
		SetThreadDescriptionProc_Win32_t m_setThreadDescriptionProc = nullptr;

		LARGE_INTEGER m_qpfFrequency = {};
		uint64_t m_qpfUSecMultiply = 0;
		uint64_t m_qpfUSecDivide = 0;
		LARGE_INTEGER m_qpfBase = {};
	};

	extern SystemGlobals_Win32 g_systemGlobals_win32;
}
