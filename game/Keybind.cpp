#include "Keybind.h"

namespace rgame
{
	static const KeyCodeNameInfo g_keyCodeNameInfos[] =
	{
		{ "tab", static_cast<KeyCode>('\t') },
		{ "escape", static_cast<KeyCode>(0x1b) },
		{ "space", static_cast<KeyCode>(' ') },
		{ "backspace", static_cast<KeyCode>(0x08) },
		{ "uparrow", KeyCode::kUpArrow },
		{ "leftarrow", KeyCode::kLeftArrow },
		{ "downarrow", KeyCode::kDownArrow },
		{ "rightarrow", KeyCode::kRightArrow },
		{ "ctrl", KeyCode::kCtrl },
		{ "alt", KeyCode::kAlt },
		{ "shift", KeyCode::kShift },
		{ "f1", KeyCode::kF1 },
		{ "f2", KeyCode::kF2 },
		{ "f3", KeyCode::kF3 },
		{ "f4", KeyCode::kF4 },
		{ "f5", KeyCode::kF5 },
		{ "f6", KeyCode::kF6 },
		{ "f7", KeyCode::kF7 },
		{ "f8", KeyCode::kF8 },
		{ "f9", KeyCode::kF9 },
		{ "f10", KeyCode::kF10 },
		{ "f11", KeyCode::kF11 },
		{ "f12", KeyCode::kF12 },
	};

	rkit::Span<const KeyCodeNameInfo> GetKeycodeNames()
	{
		return rkit::Span<const KeyCodeNameInfo>(g_keyCodeNameInfos);
	}
}
