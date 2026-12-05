#pragma once

#include "CoreProtos.h"

#include <cstddef>

namespace rkit
{
	void *AllocateMemory(size_t size);
	void ReleaseMemory(void *ptr);
	void OutOfMemory();
}
