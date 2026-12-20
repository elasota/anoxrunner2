#include <rkit/Core/Memory.h>
#include <rkit/Core/Memory.inl>

#include <rkit/Win32/IncludeWindows.h>

#include <stdlib.h>
#include <exception>

#include "Error.h"
#include "Error_Win32.h"

namespace rkit
{
	void *AllocateMemory(size_t size)
	{
		return malloc(size);
	}

	void ReleaseMemory(void *ptr)
	{
		free(ptr);
	}

	void OutOfMemory()
	{
		rgame::FatalError_Win32(L"Fatal error", L"Out of memory");
	}
}
