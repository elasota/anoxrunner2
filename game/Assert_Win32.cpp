#include <rkit/Core/RKitAssert.h>
#include <rkit/Core/Vector.h>

#include <cassert>

#include "ConvUtil_Win32.h"

namespace rgame
{
	class DefaultAssertHandler_Win32 final : public rkit::IAssertHandler
	{
	public:
		void AssertionFailure(const char *exprStr, const char *file, unsigned int line) override;

		static DefaultAssertHandler_Win32 *GetInstance();

	private:
		static DefaultAssertHandler_Win32 ms_instance;
	};

	DefaultAssertHandler_Win32 DefaultAssertHandler_Win32::ms_instance;

	rkit::IAssertHandler *GetPlatformDefaultAssertHandler()
	{
		return DefaultAssertHandler_Win32::GetInstance();
	}

	void DefaultAssertHandler_Win32::AssertionFailure(const char *exprStr, const char *file, unsigned int line)
	{
#if !!RKIT_ENABLE_ASSERTS
		rkit::Vector<wchar_t> exprWChar;
		rkit::Vector<wchar_t> fileWChar;

		if (!rkit::ConvUtil_Win32::UTF8ToUTF16(rkit::ReinterpretAnsiCharToUtf8Char(exprStr), exprWChar)
			|| !rkit::ConvUtil_Win32::UTF8ToUTF16(rkit::ReinterpretAnsiCharToUtf8Char(file), fileWChar))
		{
			_wassert(L"Error converting assert message", L"", line);
		}
		else
		{
			_wassert(exprWChar.GetBuffer(), fileWChar.GetBuffer(), line);
		}
#endif
	}

	DefaultAssertHandler_Win32 *DefaultAssertHandler_Win32::GetInstance()
	{
		return &ms_instance;
	}
}
