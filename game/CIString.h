#pragma once

#include <rkit/Core/String.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	class CIStringView;

	class CIString
	{
	public:
		friend class CIStringView;

		CIString() = default;
		CIString(const CIString &other) = default;
		CIString(CIString &&other) = default;
		CIString(const rkit::ByteString &other);
		CIString(rkit::ByteString &&other);
		CIString(rkit::ByteStringView other);
		CIString(CIStringView other);

		CIString &operator=(const CIString &other) = default;
		CIString &operator=(CIString &&other) = default;
		CIString &operator=(const CIStringView &other);
		CIString &operator=(const rkit::ByteStringView &other);

		bool operator==(const CIString &other) const;
		bool operator==(const CIStringView &other) const;
		std::strong_ordering operator<=>(const CIString &other) const;
		std::strong_ordering operator<=>(const CIStringView &other) const;

		CIString operator+(const CIStringView &other);
		CIString operator+(const rkit::ByteStringView &other);
		CIString operator+(const CIString &other);

		CIString &operator+=(const CIStringView &other);
		CIString &operator+=(const rkit::ByteStringView &other);
		CIString &operator+=(const CIString &other);

		operator CIStringView() const;
		operator rkit::ByteStringView() const;

		size_t Length() const;
		uint8_t operator[](size_t index) const;

		CIStringView SubString(size_t start) const;
		CIStringView SubString(size_t start, size_t length) const;

		rkit::HashValue_t ComputeHash(rkit::HashValue_t baseHash) const;

		template<class TChar>
		void FormatValue(rkit::IFormatStringWriter<TChar> &writer) const;

	private:
		void SetFromStringView(rkit::ByteStringView bstr);
		void SetFromUnnormalizedStringView(rkit::ByteStringView bstr);
		void SetFromString(rkit::ByteString bstr);

		static bool IsStringNormalized(rkit::ByteStringView bstr);

		rkit::ByteString m_str;
	};

	class CIStringView
	{
	public:
		friend class CIString;

		CIStringView();
		CIStringView(const CIStringView &other) = default;
		CIStringView(rkit::ByteStringView view);
		CIStringView(rkit::ByteStringView view, bool isAlreadyNormalized);

		CIStringView &operator=(const CIStringView &other) = default;
		CIStringView &operator=(CIStringView &&other) = default;

		bool operator==(const CIStringView &other) const;
		std::strong_ordering operator<=>(const CIStringView &other) const;

		uint8_t operator[](size_t index) const;
		size_t Length() const;

		CIStringView SubString(size_t start) const;
		CIStringView SubString(size_t start, size_t length) const;

		rkit::HashValue_t ComputeHash(rkit::HashValue_t baseHash) const;

		template<class TChar>
		void FormatValue(rkit::IFormatStringWriter<TChar> &writer) const;

		const uint8_t *begin() const;
		const uint8_t *end() const;

	private:
		rkit::ByteStringView m_str;
		bool m_isNormalized = false;
	};
}

namespace rkit
{
	template<>
	struct Hasher<rgame::CIString>
	{
		static HashValue_t ComputeHash(HashValue_t hashValue, const rgame::CIString &str);
		static HashValue_t ComputeHash(HashValue_t hashValue, rkit::Span<const rgame::CIString> span);
	};

	template<>
	struct Hasher<rgame::CIStringView>
	{
		static HashValue_t ComputeHash(HashValue_t hashValue, const rgame::CIStringView &str);
		static HashValue_t ComputeHash(HashValue_t hashValue, rkit::Span<const rgame::CIStringView> span);
	};
}

#include "AutoLowerString.h"

namespace rgame
{
	inline CIString::CIString(const rkit::ByteString &other)
	{
		SetFromStringView(other);
	}

	inline CIString::CIString(rkit::ByteString &&other)
	{
		SetFromString(std::move(other));
	}

	inline CIString::CIString(rkit::ByteStringView other)
	{
		SetFromStringView(other);
	}

	inline CIString::CIString(CIStringView other)
	{
		(*this) = other;
	}

	inline CIString &CIString::operator=(const CIStringView &other)
	{
		if (other.m_isNormalized)
			m_str.Set(other.m_str);
		else
			SetFromUnnormalizedStringView(other.m_str);
		return *this;
	}

	inline CIString &CIString::operator=(const rkit::ByteStringView &other)
	{
		SetFromString(other);
		return *this;
	}

	inline bool CIString::operator==(const CIString &other) const
	{
		return m_str == other.m_str;
	}

	inline bool CIString::operator==(const CIStringView &other) const
	{
		if (other.m_isNormalized)
			return m_str == other.m_str;
		return AutoLowerStringView(other.m_str) == rkit::ByteStringView(m_str);
	}

	inline std::strong_ordering CIString::operator<=>(const CIString &other) const
	{
		return m_str <=> other.m_str;
	}

	inline std::strong_ordering CIString::operator<=>(const CIStringView &other) const
	{
		return m_str <=> other.m_str;
	}

	inline CIString CIString::operator+(const CIStringView &other)
	{
		CIString result = (*this);
		result += other;
		return result;
	}

	inline CIString CIString::operator+(const rkit::ByteStringView &other)
	{
		CIString result = (*this);
		result += other;
		return result;
	}

	inline CIString CIString::operator+(const CIString &other)
	{
		CIString result = (*this);
		result += other;
		return result;
	}

	inline CIString &CIString::operator+=(const CIStringView &other)
	{
		if (other.m_isNormalized)
			m_str += other.m_str;
		else
		{
			CIString tempOther;
			tempOther.SetFromUnnormalizedStringView(other.m_str);
			m_str.Append(tempOther.m_str);
		}

		return *this;
	}

	inline CIString &CIString::operator+=(const rkit::ByteStringView &other)
	{
		return ((*this) += CIStringView(other));
	}

	inline CIString &CIString::operator+=(const CIString &other)
	{
		return ((*this) += CIStringView(other));
	}

	inline CIString::operator CIStringView() const
	{
		return CIStringView(m_str, true);
	}

	inline CIString::operator rkit::ByteStringView() const
	{
		return m_str;
	}

	inline size_t CIString::Length() const
	{
		return m_str.Length();
	}

	inline uint8_t CIString::operator[](size_t index) const
	{
		return m_str[index];
	}

	inline CIStringView CIString::SubString(size_t start) const
	{
		return CIStringView(m_str.SubString(start), true);
	}

	inline CIStringView CIString::SubString(size_t start, size_t length) const
	{
		return CIStringView(m_str.SubString(start, length), true);
	}

	inline rkit::HashValue_t CIString::ComputeHash(rkit::HashValue_t baseHash) const
	{
		return rkit::Hasher<rkit::ByteString>::ComputeHash(baseHash, m_str);
	}

	template<class TChar>
	void CIString::FormatValue(rkit::IFormatStringWriter<TChar> &writer) const
	{
		const CIStringView strView = (*this);
		return strView.FormatValue<TChar>(writer);
	}

	inline void CIString::SetFromStringView(rkit::ByteStringView bstr)
	{
		if (IsStringNormalized(bstr))
			m_str.Set(bstr);
		else
			SetFromUnnormalizedStringView(bstr);
	}

	inline void CIString::SetFromUnnormalizedStringView(rkit::ByteStringView bstr)
	{
		rkit::ByteStringConstructionBuffer cbuf;
		cbuf.Allocate(bstr.Length());

		rkit::ProcessParallelSpans(cbuf.GetSpan(), bstr.ToSpan(), [](uint8_t &outCh, uint8_t inCh)
			{
				if (inCh >= 'A' && inCh <= 'Z')
					outCh = inCh - 'A' + 'a';
				else
					outCh = inCh;
			});

		m_str = rkit::ByteString(std::move(cbuf));
	}

	inline void CIString::SetFromString(rkit::ByteString bstr)
	{
		if (IsStringNormalized(bstr))
			m_str = std::move(bstr);
		else
			SetFromUnnormalizedStringView(bstr);
	}

	inline bool CIString::IsStringNormalized(rkit::ByteStringView bstr)
	{
		for (uint8_t ch : bstr)
		{
			if (ch >= 'A' && ch <= 'Z')
				return false;
		}

		return true;
	}

	inline CIStringView::CIStringView()
		: m_isNormalized(true)
	{
	}

	inline CIStringView::CIStringView(rkit::ByteStringView view)
		: m_str(view)
		, m_isNormalized(CIString::IsStringNormalized(view))
	{
	}

	inline CIStringView::CIStringView(rkit::ByteStringView view, bool isAlreadyNormalized)
		: m_str(view)
		, m_isNormalized(isAlreadyNormalized)
	{
	}

	inline bool CIStringView::operator==(const CIStringView &other) const
	{
		if (m_isNormalized)
		{
			if (other.m_isNormalized)
				return m_str == other.m_str;
			else
				return AutoLowerStringView(other.m_str) == m_str;
		}
		else
		{
			if (other.m_isNormalized)
				return AutoLowerStringView(m_str) == other.m_str;
			else
				return AutoLowerStringView(other.m_str) == AutoLowerStringView(m_str);
		}
	}

	inline std::strong_ordering CIStringView::operator<=>(const CIStringView &other) const
	{
		if (m_isNormalized)
		{
			if (other.m_isNormalized)
				return m_str <=> other.m_str;
			else
				return AutoLowerStringView(other.m_str) <=> m_str;
		}
		else
		{
			if (other.m_isNormalized)
				return AutoLowerStringView(m_str) <=> other.m_str;
			else
				return AutoLowerStringView(other.m_str) <=> AutoLowerStringView(m_str);
		}
	}

	inline uint8_t CIStringView::operator[](size_t index) const
	{
		if (m_isNormalized)
			return m_str[index];
		else
			return AutoLowerStringView(m_str)[index];
	}

	inline size_t CIStringView::Length() const
	{
		return m_str.Length();
	}

	inline CIStringView CIStringView::SubString(size_t start) const
	{
		return SubString(start, Length() - start);
	}

	inline CIStringView CIStringView::SubString(size_t start, size_t length) const
	{
		rkit::ByteStringView subString = m_str.SubString(start, length);

		return CIStringView(subString, m_isNormalized || CIString::IsStringNormalized(subString));
	}

	inline rkit::HashValue_t CIStringView::ComputeHash(rkit::HashValue_t hash) const
	{
		if (m_isNormalized)
			return rkit::Hasher<rkit::ByteStringView>::ComputeHash(hash, m_str);
		else
		{
			for (uint8_t ch : AutoLowerStringView(m_str))
				hash = rkit::Hasher<rkit::ByteStringView>::ComputeHash(hash, rkit::ByteStringView(&ch, 1));

			return hash;
		}
	}

	template<class TChar>
	void CIStringView::FormatValue(rkit::IFormatStringWriter<TChar> &writer) const
	{
		m_str.FormatValue(writer);
	}
}

namespace rkit
{
	inline HashValue_t Hasher<rgame::CIString>::ComputeHash(HashValue_t hashValue, const rgame::CIString &str)
	{
		return str.ComputeHash(hashValue);
	}

	inline HashValue_t Hasher<rgame::CIString>::ComputeHash(HashValue_t hashValue, rkit::Span<const rgame::CIString> span)
	{
		return DefaultSpanHasher<rgame::CIString>::ComputeHash(hashValue, span);
	}

	inline HashValue_t Hasher<rgame::CIStringView>::ComputeHash(HashValue_t hashValue, const rgame::CIStringView &str)
	{
		return str.ComputeHash(hashValue);
	}

	inline HashValue_t Hasher<rgame::CIStringView>::ComputeHash(HashValue_t hashValue, rkit::Span<const rgame::CIStringView> span)
	{
		return DefaultSpanHasher<rgame::CIStringView>::ComputeHash(hashValue, span);
	}
}
