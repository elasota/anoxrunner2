#pragma once

#include <cstdint>

namespace rkit
{
	enum class CharacterEncoding : uint8_t
	{
		kASCII,
		kUTF8,
		kUTF16,
		kByte,
	};
}
