#include <rkit/Core/RKitAssert.h>
#include <rkit/Core/Vector.h>

#include <cassert>

#include "ConvUtil_Win32.h"

namespace rkit
{
	void AssertionFailureFunc(const char *exprStr, const char *file, unsigned int line)
	{
		Vector<wchar_t> exprWChar;
		Vector<wchar_t> fileWChar;

		if (!ConvUtil_Win32::UTF8ToUTF16(ReinterpretAnsiCharToUtf8Char(exprStr), exprWChar)
			|| !ConvUtil_Win32::UTF8ToUTF16(ReinterpretAnsiCharToUtf8Char(file), fileWChar))
		{
			_wassert(L"Error converting assert message", L"", line);
		}
		else
		{
			_wassert(exprWChar.GetBuffer(), fileWChar.GetBuffer(), line);
		}
	}
}
