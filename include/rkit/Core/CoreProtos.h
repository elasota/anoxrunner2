#pragma once

#include "CoreDefs.h"

#include <cstdint>

namespace rkit
{
	enum class CharacterEncoding : uint8_t;
	typedef uint64_t FilePos_t;
	typedef int64_t FileOffset_t;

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
	struct ISpan;

	template<class T, class TUserdata>
	class CallbackSpan;

	template<class T>
	class SpanIterator;

	struct IReadStream;

	template<class TChar>
	struct IFormatStringWriter;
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

	typedef BaseStringView<Utf16Char_t, CharacterEncoding::kUTF16> Utf16StringView;
	typedef BaseString<Utf16Char_t, CharacterEncoding::kUTF16, kStringDefaultStaticSize> Utf16String;
	typedef BaseStringConstructionBuffer<Utf16Char_t> Utf16StringConstructionBuffer;

	template<class TChar>
	using FormatParameterList = Span<const FormatParameter<TChar>>;

	template<class T>
	using ConstSpan = Span<const T>;
}
