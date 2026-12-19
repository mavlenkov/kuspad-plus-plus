#pragma once

// Based on the system tray MISC preference of PowerEditor: IDC_COMBO_SYSTRAY_ACTION_CHOICE
// (6307) with the IDC_SYSTRAY_STATIC (6308) label, NppGUI::_isMinimizedToTray
// and the <GUIConfig name="TrayIcon"> value of Parameters.cpp — 0 no action,
// 1 minimize, 2 close, 3 minimize/close — plus the WM_SYSCOMMAND interception
// of NppBigSwitch.cpp:3163 and the IDR_SYSTRAYPOPUP_MENU commands of
// NppCommands.cpp.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QSettings>

namespace NppSystemTray
{
// The original stores the exact 0/1/2/3 index in XML text, reading back the
// legacy yes/no spellings as 1/0 on top. The port's flat ini key keeps the
// same numeric value written by QSettings; anything outside 0..3 — corrupted
// content included — falls back to the sta_none default exactly like the
// out-of-range clamp of preferenceDlg.cpp:3393.
inline constexpr auto key = "TrayMode";
enum Mode { None = 0, Minimize = 1, Close = 2, MinimizeClose = 3 };

inline int mode(const QSettings &preferences)
{
	bool numeric = false;
	const int value = preferences.value(key, static_cast<int>(None)).toInt(&numeric);
	return numeric && value >= None && value <= MinimizeClose ? value : static_cast<int>(None);
}

// The two independent interception bits of WM_SYSCOMMAND: minimize hides in
// both sta_minimize and sta_minimize_close, close in sta_close and the same
// combined mode.
inline bool minimizeToTray(int mode) { return mode == Minimize || mode == MinimizeClose; }
inline bool closeToTray(int mode) { return mode == Close || mode == MinimizeClose; }
}
