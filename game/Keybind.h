#pragma once

#include "SingletonManager.h"

#include <rkit/Core/StringView.h>

namespace rgame
{
	enum class KeyCode : uint16_t
	{
		kUpArrow = 256,
		kLeftArrow,
		kDownArrow,
		kRightArrow,

		kShift,
		kAlt,
		kCtrl,

		kF1,
		kF2,
		kF3,
		kF4,
		kF5,
		kF6,
		kF7,
		kF8,
		kF9,
		kF10,
		kF11,
		kF12,

		kCount,
	};

	struct KeyCodeNameInfo
	{
		rkit::ByteStringView m_name;
		KeyCode m_keyCode;
	};

	rkit::Span<const KeyCodeNameInfo> GetKeycodeNames();
}
