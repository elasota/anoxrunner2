#pragma once

#include <stdint.h>
#include <type_traits>

#include <rkit/Core/Hasher.h>
#include <rkit/Core/StringView.h>

namespace rgame
{
	class AutoLowerStringIterator
	{
	public:
		AutoLowerStringIterator() = default;
		explicit AutoLowerStringIterator(const uint8_t *ch);

		template<class TInt, typename = std::enable_if_t<std::is_integral_v<TInt>>>
		AutoLowerStringIterator operator+(const TInt &offset) const;

		template<class TInt, typename = std::enable_if_t<std::is_integral_v<TInt>>>
		AutoLowerStringIterator operator-(const TInt &offset) const;

		template<class TInt, typename = std::enable_if_t<std::is_integral_v<TInt>>>
		AutoLowerStringIterator &operator+=(const TInt &offset);

		template<class TInt, typename = std::enable_if_t<std::is_integral_v<TInt>>>
		AutoLowerStringIterator &operator-=(const TInt &offset);

		AutoLowerStringIterator &operator++();
		AutoLowerStringIterator operator++(int);

		AutoLowerStringIterator &operator--();
		AutoLowerStringIterator operator--(int);

		bool operator==(const AutoLowerStringIterator &other) const;

		uint8_t operator*() const;

	private:
		const uint8_t *m_ch = nullptr;
	};

	class AutoLowerStringView
	{
	public:
		AutoLowerStringView() = delete;
		explicit AutoLowerStringView(rkit::ByteStringView str);

		rkit::HashValue_t ComputeHash(rkit::HashValue_t baseHash) const;

		bool operator==(rkit::ByteStringView other) const;
		bool operator==(const AutoLowerStringView &other) const;

		std::strong_ordering operator<=>(rkit::ByteStringView other) const;
		std::strong_ordering operator<=>(const AutoLowerStringView &other) const;

		uint8_t operator[](size_t index) const;

		AutoLowerStringIterator begin() const;
		AutoLowerStringIterator end() const;

		size_t Length() const;

	private:
		rkit::ByteStringView m_str;
	};
}

namespace rkit
{
	template<>
	class Hasher<rgame::AutoLowerStringView>
	{
	public:
		static HashValue_t ComputeHash(HashValue_t baseHash, const rgame::AutoLowerStringView &value);
		static HashValue_t ComputeHash(HashValue_t baseHash, const Span<const rgame::AutoLowerStringView> &values);
	};
}
