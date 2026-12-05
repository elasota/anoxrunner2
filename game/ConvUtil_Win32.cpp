#include "ConvUtil_Win32.h"

#include <rkit/Core/Vector.h>

namespace rkit
{
	bool ConvUtil_Win32::UTF8ToUTF16(const Utf8Char_t *str8, Vector<wchar_t> &outStr16)
	{
		int charsRequired = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ReinterpretUtf8CharToAnsiChar(str8), -1, nullptr, 0);
		if (charsRequired == 0)
			return false;

		outStr16.Resize(charsRequired);

		int convResult = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ReinterpretUtf8CharToAnsiChar(str8), -1, outStr16.GetBuffer(), static_cast<int>(outStr16.Count()));
		if (convResult == 0)
			return false;

		return true;
	}

	bool ConvUtil_Win32::UTF16ToUTF8(const wchar_t *str16, Vector<Utf8Char_t> &outStr8)
	{
		int bytesRequired = WideCharToMultiByte(CP_UTF8, 0, str16, -1, nullptr, 0, nullptr, nullptr);
		if (bytesRequired == 0)
			return false;

		outStr8.Resize(bytesRequired);

		int convResult = WideCharToMultiByte(CP_UTF8, 0, str16, -1, ReinterpretUtf8CharToAnsiChar(outStr8.GetBuffer()), static_cast<int>(outStr8.Count()), nullptr, nullptr);
		if (convResult == 0)
			return false;

		return true;
	}


	UTCMSecTimestamp_t ConvUtil_Win32::FileTimeToUTCMSec(const FILETIME &ftime)
	{
		ULARGE_INTEGER ftu64;
		ftu64.HighPart = ftime.dwHighDateTime;
		ftu64.LowPart = ftime.dwLowDateTime;

		uint64_t adjustedFT = ftu64.QuadPart - kUnixEpochStartFT;

		return adjustedFT / 10000u;
	}

	FILETIME ConvUtil_Win32::UTCMSecToFileTime(UTCMSecTimestamp_t timestamp)
	{
		uint64_t adjustedFT = timestamp * 10000u;

		ULARGE_INTEGER ftu64;
		ftu64.QuadPart = adjustedFT + kUnixEpochStartFT;

		FILETIME result;
		result.dwHighDateTime = ftu64.HighPart;
		result.dwLowDateTime = ftu64.LowPart;

		return result;
	}
}
