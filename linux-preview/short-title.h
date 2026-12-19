#pragma once

// "Show only filename in title bar" of the MISC preference page —
// IDC_CHECK_SHORTTITLE (preference_rc.h 6331) of preference.rc,
// NppGUI::_shortTitlebar and the <GUIConfig name="titleBar" short="...">
// attribute of the original.
// Copyright (C) 2021 Don HO <don.h@free.fr>
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Notepad_plus.cpp:4371-4379 of the original: the window title is the dirty
// marker plus either the bare file name or the full path, then the class
// name. The port keeps its own format — the Qt modification placeholder and
// the application brand — so the flag decides exactly one thing: whether a
// file document is titled by its full native path or by its file name alone.
// Untitled documents have no path in either mode, exactly like the original
// where getFileName of an untitled buffer is the buffer name already. Only
// the visible caption changes: the window file path, the tab tooltips, the
// session, the recent-files history and every disk operation keep the full
// path regardless of the flag.

#include <QFileInfo>
#include <QMetaType>
#include <QSettings>
#include <QString>
#include <QVariant>

namespace NppShortTitle
{
// GUIConfig titleBar/short of the original, a flat ini key like the other
// MISC settings of the port, defaulting to no like
// NppGUI::_shortTitlebar = false.
constexpr auto key = "ShortTitleBar";

inline bool enabled(const QSettings &preferences)
{
	// The port's own ini reading — not the XML attribute of the original:
	// QSettings writes booleans as the true/false strings of the ini file,
	// so a clean boolean or its trimmed case-insensitive string form enables
	// the flag, while anything else — corrupted content included — falls
	// back to the false default instead of the QVariant any-nonempty-string
	// conversion that would shorten arbitrary garbage. The GUIConfig XML of
	// the original is a different strict yes/no world; nothing of it applies
	// to this flat key.
	const QVariant value = preferences.value(key, false);
	if (value.metaType().id() == QMetaType::Bool)
		return value.toBool();
	return value.toString().trimmed().compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

// buf->getFileName() versus buf->getFullPathName() of the original: the flag
// picks the bare file name of a file document, the full native path otherwise.
// The input is the full native path of the document — never applied to
// untitled names, which have no directory part in either mode.
inline QString captionPath(const QString &nativeFullPath, bool shortTitle)
{
	if (!shortTitle)
		return nativeFullPath;
	const QString name = QFileInfo(nativeFullPath).fileName();
	return name.isEmpty() ? nativeFullPath : name;
}

}
