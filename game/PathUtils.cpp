#include "PathUtils.h"

#include <rkit/Core/Optional.h>
#include <rkit/Core/String.h>

namespace rgame
{
	rkit::Optional<rkit::ByteStringView> PathUtils::NormalizePath(rkit::ByteStringView inStr, rkit::ByteString &normalizedStringStorage)
	{
		if (inStr.Length() == 0)
			return rkit::Optional<rkit::ByteStringView>();

		bool needsNormalization = false;
		size_t numDuplicatedDelimiters = 0;

		auto isDelimiter = [](uint8_t ch)
			{
				return ch == '/' || ch == '\\';
			};

		for (size_t i = 0; i < inStr.Length(); i++)
		{
			const uint8_t ch = inStr[i];
			if (ch == '\\' || (ch >= 'A' && ch <= 'Z'))
				needsNormalization = true;

			if (isDelimiter(ch))
			{
				if (i == 0 || isDelimiter(inStr[i - 1]))
					numDuplicatedDelimiters++;

				// Can't end with a delimiter
				if (i == inStr.Length() - 1u)
					return rkit::Optional<rkit::ByteStringView>();
			}
		}

		if (numDuplicatedDelimiters > 0)
			needsNormalization = true;

		if (!needsNormalization)
			return inStr;

		rkit::ByteStringConstructionBuffer cbuf;
		cbuf.Allocate(inStr.Length());
		rkit::Span<uint8_t> fixedSpan = cbuf.GetSpan();

		rkit::Optional<size_t> firstDelimiter;
		for (size_t i = 0; i < inStr.Length(); i++)
		{
			uint8_t ch = inStr[i];

			if (ch >= 'A' && ch <= 'Z')
				ch = (ch - 'A' + 'a');
			else if (isDelimiter(ch))
			{
				if (i == 0 || isDelimiter(inStr[i - 1]))
					continue;
				ch = '/';
			}

			fixedSpan[0] = ch;
			fixedSpan = fixedSpan.SubSpan(1);
		}

		normalizedStringStorage = rkit::ByteString(std::move(cbuf));

		return rkit::ByteStringView(normalizedStringStorage);
	}
}
