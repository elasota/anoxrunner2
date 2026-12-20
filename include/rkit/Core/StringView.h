#pragma once

#include "CoreProtos.h"

#include "Algorithm.h"
#include "CharacterEncoding.h"
#include "Span.h"

#include <cstddef>
#include <type_traits>
#include <compare>

namespace rkit
{
	namespace BaseStringPrivate
	{
		template<class TChar>
		struct NullTerminatedStringHelper
		{
			static const TChar kDefaultNullTerminator;
		};
	}

	template<class TChar, CharacterEncoding TEncoding>
	struct BaseStringViewComparer
	{
		static bool CompareEqual(const BaseStringView<TChar, TEncoding> &a, const BaseStringView<TChar, TEncoding> &b);
		static std::strong_ordering CompareOrdered(const BaseStringView<TChar, TEncoding> &a, const BaseStringView<TChar, TEncoding> &b);
	};

	template<class T>
	struct IFormatStringWriter;

	template<class TChar, CharacterEncoding TEncoding>
	class BaseStringView
	{
	public:
		BaseStringView();
		BaseStringView(const TChar *chars, size_t length);
		explicit BaseStringView(const Span<const TChar> &span);

		template<class TCharsParam, size_t TLength, typename =
			std::enable_if_t<
				std::is_same_v<TCharsParam, TChar>
				|| (
					std::is_same_v<TCharsParam, char>
					&& std::is_same_v<TChar, uint8_t>
					&& TEncoding == CharacterEncoding::kByte
					)
			>
		>
		BaseStringView(const TCharsParam(&charsArray)[TLength]);

		static BaseStringView FromCString(const TChar *chars);

		BaseStringView<uint8_t, CharacterEncoding::kByte> RemoveEncoding() const;
		BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8> ToUTF8() const;
		BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8> ToUTF8Unsafe() const;

		const TChar &operator[](size_t index) const;
		BaseStringView<TChar, TEncoding> SubString(size_t start) const;
		BaseStringView<TChar, TEncoding> SubString(size_t start, size_t length) const;

		Span<const TChar> ToSpan() const;

		SpanIterator<const TChar> begin() const;
		SpanIterator<const TChar> end() const;
		const TChar *GetChars() const;
		size_t Length() const;

		template<class TComparer>
		bool StartsWith(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const;
		bool StartsWith(const BaseStringView<TChar, TEncoding> &other) const;
		bool StartsWith(const TChar &other) const;
		bool StartsWithNoCase(const BaseStringView<TChar, TEncoding> &other) const;

		template<class TComparer>
		bool EndsWith(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const;
		bool EndsWith(const BaseStringView<TChar, TEncoding> &other) const;
		bool EndsWith(const TChar &ch) const;

		bool EndsWithNoCase(const BaseStringView<TChar, TEncoding> &other) const;

		template<class TComparer>
		bool Equals(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const;

		bool Equals(const BaseStringView<TChar, TEncoding> &other) const;
		bool EqualsNoCase(const BaseStringView<TChar, TEncoding> &other) const;

		std::strong_ordering CompareOrdered(const BaseStringView<TChar, TEncoding> &other) const;
		bool CompareEqual(const BaseStringView<TChar, TEncoding> &other) const;

		std::strong_ordering operator<=>(const BaseStringView<TChar, TEncoding> &other) const;
		bool operator==(const BaseStringView<TChar, TEncoding> &other) const;

		template<class TOtherChar>
		void FormatValue(IFormatStringWriter<TOtherChar> &writer) const;
		void FormatValue(IFormatStringWriter<TChar> &writer) const;

		template<class TOtherChar>
		void FormatValueConvert(IFormatStringWriter<TOtherChar> &writer, CharacterEncoding encoding) const;

	private:
		Span<const TChar> m_span;
	};
}

#include "CharCompare.h"
#include "CharacterEncodingValidator.h"
#include "Hasher.h"
#include "Format.h"
#include "StringUtil.h"

template<class TChar, rkit::CharacterEncoding TEncoding>
std::strong_ordering rkit::BaseStringViewComparer<TChar, TEncoding>::CompareOrdered(const BaseStringView<TChar, TEncoding> &a, const BaseStringView<TChar, TEncoding> &b)
{
	return CharCompare<TChar, TEncoding>::CompareOrdered(a.ToSpan(), b.ToSpan());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding>::BaseStringView()
	: m_span(nullptr, 0)
{
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding>::BaseStringView(const TChar *chars, size_t length)
	: m_span(chars, length)
{
}

template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TCharsParam, size_t TLength, typename>
rkit::BaseStringView<TChar, TEncoding>::BaseStringView(const TCharsParam(&charsArray)[TLength])
	: m_span(reinterpret_cast<const TChar *>(charsArray), TLength - 1)
{
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding>::BaseStringView(const Span<const TChar> &span)
	: m_span(span)
{
}

template<class TChar, rkit::CharacterEncoding TEncoding>
const TChar &rkit::BaseStringView<TChar, TEncoding>::operator[](size_t index) const
{
	return m_span[index];
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding> rkit::BaseStringView<TChar, TEncoding>::SubString(size_t start) const
{
	if (start > m_span.Count())
		start = m_span.Count();

	return BaseStringView<TChar, TEncoding>(m_span.Ptr() + start, m_span.Count() - start);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding> rkit::BaseStringView<TChar, TEncoding>::SubString(size_t start, size_t length) const
{
	if (length == 0)
		return BaseStringView<TChar, TEncoding>(nullptr, 0);

	if (start > m_span.Count())
		start = m_span.Count();

	const size_t maxLength = m_span.Count() - start;
	if (length > maxLength)
		length = maxLength;

	return BaseStringView<TChar, TEncoding>(m_span.Ptr() + start, length);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::Span<const TChar> rkit::BaseStringView<TChar, TEncoding>::ToSpan() const
{
	// If length 0, return the local default char to minimize potential leakage from
	// other DLL
	if (m_span.Count() == 0)
		return Span<const TChar>(&BaseStringPrivate::NullTerminatedStringHelper<TChar>::kDefaultNullTerminator, 0);

	return m_span;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::SpanIterator<const TChar> rkit::BaseStringView<TChar, TEncoding>::begin() const
{
	return ToSpan().begin();
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::SpanIterator<const TChar> rkit::BaseStringView<TChar, TEncoding>::end() const
{
	return ToSpan().end();
}

template<class TChar, rkit::CharacterEncoding TEncoding>
const TChar *rkit::BaseStringView<TChar, TEncoding>::GetChars() const
{
	return ToSpan().Ptr();
}

template<class TChar, rkit::CharacterEncoding TEncoding>
size_t rkit::BaseStringView<TChar, TEncoding>::Length() const
{
	return m_span.Count();
}


template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TComparer>
bool rkit::BaseStringView<TChar, TEncoding>::StartsWith(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const
{
	const size_t cmpLength = other.m_span.Count();
	if (m_span.Count() < cmpLength)
		return false;

	const TChar *thisChars = m_span.Ptr();
	const TChar *otherChars = other.m_span.Ptr();

	for (size_t i = 0; i < cmpLength; i++)
	{
		if (!TComparer::CompareEqual(thisChars[i], otherChars[i]))
			return false;
	}

	return true;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::StartsWith(const BaseStringView<TChar, TEncoding> &other) const
{
	return StartsWith(other, CharStrictComparer<TChar>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::StartsWith(const TChar &ch) const
{
	return m_span.Count() > 0 && m_span[0] == ch;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::StartsWithNoCase(const BaseStringView<TChar, TEncoding> &other) const
{
	return StartsWith(other, CharCaseInsensitiveComparer<TChar, InvariantCharCaseAdjuster<TChar>>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TComparer>
bool rkit::BaseStringView<TChar, TEncoding>::EndsWith(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const
{
	const size_t cmpLength = other.m_span.Count();
	if (m_span.Count() < cmpLength)
		return false;

	const TChar *thisChars = m_span.Ptr() + m_span.Count() - cmpLength;
	const TChar *otherChars = other.m_span.Ptr();

	for (size_t i = 0; i < cmpLength; i++)
	{
		if (!TComparer::CompareEqual(thisChars[i], otherChars[i]))
			return false;
	}

	return true;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::EndsWith(const BaseStringView<TChar, TEncoding> &other) const
{
	return EndsWith(other, CharStrictComparer<TChar>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::EndsWith(const TChar &ch) const
{
	return m_span.Count() > 0 && m_span[m_span.Count() - 1] == ch;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::EndsWithNoCase(const BaseStringView<TChar, TEncoding> &other) const
{
	return EndsWith(other, CharCaseInsensitiveComparer<TChar, InvariantCharCaseAdjuster<TChar>>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TComparer>
bool rkit::BaseStringView<TChar, TEncoding>::Equals(const BaseStringView<TChar, TEncoding> &other, const TComparer &comparer) const
{
	const size_t cmpLength = other.m_span.Count();
	if (m_span.Count() != cmpLength)
		return false;

	const TChar *thisChars = m_span.Ptr();
	const TChar *otherChars = other.m_span.Ptr();

	for (size_t i = 0; i < cmpLength; i++)
	{
		if (!TComparer::CompareEqual(thisChars[i], otherChars[i]))
			return false;
	}

	return true;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::Equals(const BaseStringView<TChar, TEncoding> &other) const
{
	return Equals(other, CharStrictComparer<TChar>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::EqualsNoCase(const BaseStringView<TChar, TEncoding> &other) const
{
	return Equals(other, CharCaseInsensitiveComparer<TChar, InvariantCharCaseAdjuster<TChar>>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
std::strong_ordering rkit::BaseStringView<TChar, TEncoding>::CompareOrdered(const BaseStringView<TChar, TEncoding> &other) const
{
	return CharCompare<TChar, TEncoding>::CompareOrdered(m_span, other.m_span);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::CompareEqual(const BaseStringView<TChar, TEncoding> &other) const
{
	return CharCompare<TChar, TEncoding>::CompareEqual(m_span, other.m_span);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
std::strong_ordering rkit::BaseStringView<TChar, TEncoding>::operator<=>(const BaseStringView<TChar, TEncoding> &other) const
{
	return this->CompareOrdered(other);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
bool rkit::BaseStringView<TChar, TEncoding>::operator==(const BaseStringView<TChar, TEncoding> &other) const
{
	return this->CompareEqual(other);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
void rkit::BaseStringView<TChar, TEncoding>::FormatValue(IFormatStringWriter<TChar> &writer) const
{
	const CharacterEncoding outEncoding = writer.GetEncoding();
	if (IsCharacterEncodingCompatible(TEncoding, outEncoding))
		writer.WriteChars(m_span);
	else
		this->template FormatValueConvert<TChar>(writer, outEncoding);
}

template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TOtherChar>
void rkit::BaseStringView<TChar, TEncoding>::FormatValue(IFormatStringWriter<TOtherChar> &writer) const
{
	this->template FormatValueConvert<TOtherChar>(writer, writer.GetEncoding());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
template<class TOtherChar>
void rkit::BaseStringView<TChar, TEncoding>::FormatValueConvert(IFormatStringWriter<TOtherChar> &writer, CharacterEncoding encoding) const
{
	const size_t kBufferSize = 512;

	TOtherChar outputBuf[kBufferSize];
	uint32_t defaultChar = text::GetDefaultUnknownCharForEncoding(encoding);

	rkit::CharacterEncoding normalizedEncoding = TEncoding;
	bool mayBeInvalid = false;
	if (normalizedEncoding == CharacterEncoding::kByte)
	{
		normalizedEncoding = CharacterEncoding::kASCII;
		mayBeInvalid = true;
	}

	Span<const TChar> inSpan = m_span;
	while (inSpan.Count() > 0)
	{
		size_t charsEmitted = 0;
		size_t charsConsumed = text::ConvertText(outputBuf, encoding, kBufferSize, charsEmitted, inSpan.Ptr(), normalizedEncoding, inSpan.Count(), text::UnknownCharBehavior::kReplaceInvalid, defaultChar, mayBeInvalid);

		RKIT_ASSERT(charsConsumed != 0);
		writer.WriteChars(Span<const TOtherChar>(outputBuf, charsEmitted));

		if (charsConsumed == 0)
			break;

		inSpan = inSpan.SubSpan(charsConsumed);
	}
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<uint8_t, rkit::CharacterEncoding::kByte> rkit::BaseStringView<TChar, TEncoding>::RemoveEncoding() const
{
	static_assert(sizeof(TChar) == 1, "RemoveEncoding is only valid on byte encodings");
	return BaseStringView<uint8_t, CharacterEncoding::kByte>(m_span.ReinterpretCast<const uint8_t>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<rkit::Utf8Char_t, rkit::CharacterEncoding::kUTF8> rkit::BaseStringView<TChar, TEncoding>::ToUTF8() const
{
	static_assert(sizeof(TChar) == 1, "ToUTF8 is only valid on byte encodings");
	static_assert(TEncoding == CharacterEncoding::kASCII || TEncoding == CharacterEncoding::kUTF8, "ToUTF8 is only valid on ASCII and UTF-8 encodings");
	return BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8>(m_span.ReinterpretCast<const Utf8Char_t>());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<rkit::Utf8Char_t, rkit::CharacterEncoding::kUTF8> rkit::BaseStringView<TChar, TEncoding>::ToUTF8Unsafe() const
{
	static_assert(sizeof(TChar) == 1, "ToUTF8Unsafe is only valid on byte encodings");
	return BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8>(m_span.ReinterpretCast<const Utf8Char_t>());
}

template<class TChar>
const TChar rkit::BaseStringPrivate::NullTerminatedStringHelper<TChar>::kDefaultNullTerminator = static_cast<TChar>(0);

template<class TChar, rkit::CharacterEncoding TEncoding>
struct rkit::Hasher<rkit::BaseStringView<TChar, TEncoding>>
{
	static HashValue_t ComputeHash(HashValue_t baseHash, const BaseStringView<TChar, TEncoding> &stringView);
	static HashValue_t ComputeHash(HashValue_t baseHash, const Span<const BaseStringView<TChar, TEncoding>> &span);
};

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::HashValue_t rkit::Hasher<rkit::BaseStringView<TChar, TEncoding>>::ComputeHash(HashValue_t baseHash, const BaseStringView<TChar, TEncoding> &stringView)
{
	return BinaryHasher<TChar>::ComputeHash(baseHash, stringView.ToSpan());
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::HashValue_t rkit::Hasher<rkit::BaseStringView<TChar, TEncoding>>::ComputeHash(HashValue_t baseHash, const Span<const BaseStringView<TChar, TEncoding>> &span)
{
	HashValue_t hash = baseHash;

	for (const BaseStringView<TChar, TEncoding> &strView : span)
		hash = ComputeHash(baseHash, strView);

	return hash;
}

template<class TChar, rkit::CharacterEncoding TEncoding>
rkit::BaseStringView<TChar, TEncoding> rkit::BaseStringView<TChar, TEncoding>::FromCString(const TChar *chars)
{
	if (chars == nullptr)
		return BaseStringView<TChar, TEncoding>();

	size_t length = 0;
	while (chars[length] != static_cast<TChar>(0))
		length++;

	return BaseStringView<TChar, TEncoding>(chars, length);
}
