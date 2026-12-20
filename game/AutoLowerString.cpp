#include "AutoLowerString.h"

namespace rgame
{
	AutoLowerStringIterator::AutoLowerStringIterator(const uint8_t *ch)
		: m_ch(ch)
	{
	}

	template<class TInt, typename>
	AutoLowerStringIterator AutoLowerStringIterator::operator+(const TInt &offset) const
	{
		return AutoLowerStringIterator(m_ch + offset);
	}

	template<class TInt, typename>
	AutoLowerStringIterator AutoLowerStringIterator::operator-(const TInt &offset) const
	{
		return AutoLowerStringIterator(m_ch - offset);
	}

	template<class TInt, typename>
	AutoLowerStringIterator &AutoLowerStringIterator::operator+=(const TInt &offset)
	{
		m_ch += offset;
		return *this;
	}

	template<class TInt, typename>
	AutoLowerStringIterator &AutoLowerStringIterator::operator-=(const TInt &offset)
	{
		m_ch -= offset;
		return *this;
	}

	AutoLowerStringIterator &AutoLowerStringIterator::operator++()
	{
		++m_ch;
		return *this;
	}

	AutoLowerStringIterator AutoLowerStringIterator::operator++(int)
	{
		AutoLowerStringIterator copy = (*this);
		++m_ch;
		return copy;
	}

	AutoLowerStringIterator &AutoLowerStringIterator::operator--()
	{
		--m_ch;
		return *this;
	}

	AutoLowerStringIterator AutoLowerStringIterator::operator--(int)
	{
		AutoLowerStringIterator copy = (*this);
		--m_ch;
		return copy;
	}

	bool AutoLowerStringIterator::operator==(const AutoLowerStringIterator &other) const
	{
		return m_ch == other.m_ch;
	}

	uint8_t AutoLowerStringIterator::operator*() const
	{
		uint8_t ch = *m_ch;
		if (ch >= 'A' && ch <= 'Z')
			return ch - 'A' + 'a';

		return ch;
	}

	AutoLowerStringView::AutoLowerStringView(rkit::ByteStringView str)
		: m_str(str)
	{
	}

	rkit::HashValue_t AutoLowerStringView::ComputeHash(rkit::HashValue_t hash) const
	{
		for (uint8_t ch : m_str)
		{
			if (ch >= 'A' && ch <= 'Z')
				ch = ch - 'A' + 'a';

			hash = rkit::Hasher<uint8_t>::ComputeHash(hash, ch);
		}

		return hash;
	}

	uint8_t AutoLowerStringView::operator[](size_t index) const
	{
		RKIT_ASSERT(index < m_str.Length());
		return *(begin() + index);
	}

	AutoLowerStringIterator AutoLowerStringView::begin() const
	{
		return AutoLowerStringIterator(m_str.GetChars());
	}

	AutoLowerStringIterator AutoLowerStringView::end() const
	{
		return AutoLowerStringIterator(m_str.GetChars() + m_str.Length());
	}

	size_t AutoLowerStringView::Length() const
	{
		return m_str.Length();
	}

	bool AutoLowerStringView::operator==(rkit::ByteStringView other) const
	{
		const size_t length = m_str.Length();

		if (other.Length() != length)
			return false;

		AutoLowerStringIterator thisChIt = begin();
		const uint8_t *otherChIt = other.GetChars();

		for (size_t i = 0; i < length; i++)
		{
			uint8_t thisCh = *(thisChIt++);
			uint8_t otherCh = *(otherChIt++);

			if (thisCh != otherCh)
				return false;
		}

		return true;
	}

	bool AutoLowerStringView::operator==(const AutoLowerStringView &other) const
	{
		const size_t length = m_str.Length();

		if (other.Length() != length)
			return false;

		if (m_str == other.m_str)
			return false;

		AutoLowerStringIterator thisChIt = begin();
		AutoLowerStringIterator otherChIt = begin();

		for (size_t i = 0; i < length; i++)
		{
			uint8_t thisCh = *(thisChIt++);
			uint8_t otherCh = *(otherChIt++);

			if (thisCh != otherCh)
				return false;
		}

		return true;
	}
}
