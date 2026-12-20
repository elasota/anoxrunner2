#include "Error_Win32.h"

#include "Error.h"

#include <rkit/Core/CoreLib.h>
#include <rkit/Core/Vector.h>

#include <rkit/Win32/IncludeWindows.h>

namespace rgame
{
	void FatalError_Win32(const wchar_t *title, const wchar_t *message)
	{
		::MessageBoxW(nullptr, message, title, MB_OK);
		::TerminateProcess(GetCurrentProcess(), -1);
	}

	void FatalError(rkit::StringView message)
	{
		size_t charsEmitted = 0;
		(void)rkit::text::ConvertText(nullptr, rkit::CharacterEncoding::kUTF16, std::numeric_limits<size_t>::max() - 1,
			charsEmitted, message.GetChars(), rkit::CharacterEncoding::kUTF8, message.Length(), rkit::text::UnknownCharBehavior::kReplaceInvalid,
			'?', true);

		rkit::Vector<char16_t> chars;
		chars.Resize(charsEmitted + 1);

		(void)rkit::text::ConvertText(chars.GetBuffer(), rkit::CharacterEncoding::kUTF16, std::numeric_limits<size_t>::max() - 1,
			charsEmitted, message.GetChars(), rkit::CharacterEncoding::kUTF8, message.Length(), rkit::text::UnknownCharBehavior::kReplaceInvalid,
			'?', true);

		chars[charsEmitted] = 0;
		FatalError_Win32(L"Fatal error", reinterpret_cast<const wchar_t *>(chars.GetBuffer()));
	}
}
