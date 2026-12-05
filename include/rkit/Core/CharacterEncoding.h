#pragma once

#include <cstdint>

namespace rkit
{
	enum class CharacterEncoding : uint8_t
	{
		kASCII,
		kUTF8,
		kUTF16,
		kUTF32,
		kByte,
	};

	inline constexpr uint8_t CharSizeForEncoding(CharacterEncoding encoding)
	{
		switch (encoding)
		{
		case CharacterEncoding::kASCII:
		case CharacterEncoding::kUTF8:
		case CharacterEncoding::kByte:
			return 1;
		case CharacterEncoding::kUTF16:
			return 2;
		case CharacterEncoding::kUTF32:
			return 4;
		default:
			return 0;
		}
	}

	inline constexpr bool IsCharacterEncodingCompatible(CharacterEncoding sourceEncoding, CharacterEncoding destEncoding)
	{
		if (sourceEncoding == destEncoding)
			return true;

		if (destEncoding == CharacterEncoding::kByte)
			return CharSizeForEncoding(sourceEncoding) == 1;

		if (sourceEncoding == CharacterEncoding::kASCII && destEncoding == CharacterEncoding::kUTF8)
			return true;

		return false;
	}
}
