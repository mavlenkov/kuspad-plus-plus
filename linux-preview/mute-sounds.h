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
#include <QByteArrayView>
#include <QSettings>
#include <QVariant>

namespace NppMuteSounds
{
// GUIConfig muteSounds of the original, a flat ini key like the other MISC
// settings of the port, defaulting to no like NppGUI::_muteSounds = false.
constexpr auto key = "MuteSounds";

inline bool muted(const QSettings &preferences)
{
	// The port's own ini reading — not the XML attribute of the original:
	// QSettings writes booleans as the true/false strings of the ini file,
	// so a clean boolean or its trimmed case-insensitive string form mutes,
	// while anything else — corrupted content included — falls back to the
	// unmuted default instead of the QVariant any-nonempty-string conversion
	// that would mute on arbitrary garbage. The GUIConfig XML of the
	// original is a different strict yes/no world; nothing of it applies to
	// this flat key.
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

// The FindStatus classes of FindReplaceDlg::setStatusbarMessage of the
// original, keyed by the stable untranslated status ids of the search engine
// — never by any localized text. FSNotFound — a failed interactive
// single-target operation — rings once (when not muted) and flashes the
// window even while muted: find/replace missing the text, an invalid regular
// expression in the operations checking it interactively (find next, replace,
// replace-all, count, mark-all — and both Find All commands, whose callers
// Notepad_plus.cpp:2480/2554 check it after the scan) or replacing into a
// read-only document. The status ids are the semantic keys of the original
// nativeLang strings, not translations.
inline bool findNotFound(const char *statusId)
{
	if (!statusId)
		return false;
	const QByteArrayView id(statusId);
	return id == "find-status-cannot-find" || id == "find-status-replace-not-found"
		|| id == "find-status-invalid-re" || id == "find-status-replaceall-readonly"
		|| id == "find-status-replace-readonly";
}

// FSTopReached/FSEndReached of the original: a successful wrap never rings —
// it only flashes while the find dialog is invisible (the plain F3 case).
// The bulk-operation results, "replaced, no more occurrences", engine
// failures and the disabled backward-regex message are FSMessage-class and
// produce neither sound nor flash, exactly like the original.
inline bool findWrapped(const char *statusId)
{
	if (!statusId)
		return false;
	const QByteArrayView id(statusId);
	return id == "find-status-top-reached" || id == "find-status-end-reached"
		|| id == "find-status-replace-top-reached" || id == "find-status-replace-end-reached";
}
}
