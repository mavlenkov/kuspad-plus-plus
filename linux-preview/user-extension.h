#pragma once

#include <QString>
#include <QStringView>

namespace NppUserExtension
{
// The single safety rule for the user-defined file extensions of the
// original NppGUI (sessionExt and workspaceExt alike): the value is
// compared with or without a leading dot, and an empty configuration
// disables the feature. A value that is not one extension at all disables
// it too: a path separator would let the save dialog resolve a completely
// different file through the appended "suffix", a wildcard would turn the
// filter into an arbitrary mask, and a remainder without any non-dot
// character can only ever match files that have no extension — which
// PathFindExtension of the original reports as an empty string that never
// equals the configured value.
inline QString normalized(const QString &configured)
{
	if (configured.isEmpty() || configured.contains(u'/') || configured.contains(u'\\')
		|| configured.contains(u'*') || configured.contains(u'?'))
		return {};
	const auto dotted = configured.startsWith(u'.') ? configured : u'.' + configured;
	const auto remainder = QStringView(dotted).mid(1);
	if (remainder.isEmpty() || remainder.count(u'.') == remainder.size())
		return {};
	return dotted;
}
}
