#pragma once

// "Mute all sounds" of the MISC preference page — IDC_CHECK_MUTE_SOUNDS
// (preference_rc.h 6360) of preference.rc, NppGUI::_muteSounds and the
// GUIConfig muteSounds attribute of the original.
// Copyright (C) 2021 Don HO <don.h@free.fr>
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The original gates every audible hint of the application behind the flag:
// the re-selected text direction command (NppCommands.cpp IDM_EDIT_RTL/LTR,
// MessageBeep(MB_OK)), the change-history navigation that finds no changed
// line (Notepad_plus.cpp changedHistoryGoTo, MB_ICONEXCLAMATION) and the
// Windows dialog typeahead missing every row (WindowsDlg.cpp, 0xFFFFFFFF).
// The find dialog pairs the same beep with a window flash on its FSNotFound
// status; the flash is visual feedback and is never part of the muting.
// Only the sound is gated everywhere — never a message, a flash or a status.

#include <QApplication>
#include <QSettings>
#include <QVariant>

namespace NppMuteSounds
{
// GUIConfig muteSounds of the original, a flat ini key like the other MISC
// settings of the port, defaulting to no like NppGUI::_muteSounds = false.
constexpr auto key = "MuteSounds";

inline bool muted(const QSettings &preferences)
{
	// getBoolAttribute of the original accepts only a clean yes/no: corrupted
	// content falls back to the default — unmuted — instead of the QVariant
	// any-nonempty-string conversion that would mute on arbitrary garbage.
	const QVariant value = preferences.value(key, false);
	if (value.metaType().id() == QMetaType::Bool)
		return value.toBool();
	return value.toString().trimmed().compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

// The single sound source of the port: every audible hint goes through here,
// so the flag silences the application completely — and only the sound.
inline void beep(const QSettings &preferences)
{
	if (!muted(preferences))
		QApplication::beep();
}
}
