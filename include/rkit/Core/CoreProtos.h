#pragma once

#include "CoreDefs.h"

#include <cstdint>

namespace rkit
{
	enum class CharacterEncoding : uint8_t;

	template<class T>
	class Optional;

	template<class T>
	class UniquePtr;

	template<class TChars, CharacterEncoding TEncoding>
	class BaseStringView;

	template<class TChars, CharacterEncoding TEncoding, size_t TStaticSize>
	class BaseString;

	template<class TChar>
	class BaseStringConstructionBuffer;

	template<class TChar>
	struct FormatParameter;

	template<class T>
	class Span;

	template<class T>
	class SpanIterator;

	struct IReadStream;
}

#include "CharacterEncoding.h"

namespace rkit
{
	static constexpr size_t kStringDefaultStaticSize = 16;

	typedef BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8> StringView;
	typedef BaseString<Utf8Char_t, CharacterEncoding::kUTF8, kStringDefaultStaticSize> String;
	typedef BaseStringConstructionBuffer<Utf8Char_t> StringConstructionBuffer;

	typedef BaseStringView<uint8_t, CharacterEncoding::kByte> ByteStringView;
	typedef BaseString<uint8_t, CharacterEncoding::kByte, kStringDefaultStaticSize> ByteString;
	typedef BaseStringConstructionBuffer<uint8_t> ByteStringConstructionBuffer;

	template<class TChar>
	using FormatParameterList = Span<const FormatParameter<TChar>>;
}
