#include <rkit/Core/Memory.h>
#include <rkit/Core/Memory.inl>

#include <rkit/Win32/IncludeWindows.h>

#include <stdlib.h>
#include <exception>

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
		::MessageBoxW(nullptr, L"Fatal error: Out of memory", L"Out of memory", MB_OK);
		std::terminate();
	}
}
