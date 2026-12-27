#pragma once

// Linux port of the Save As / Save a Copy As file type filters and the
// Append extension machinery of the original: NppIO.cpp:1994-2041
// (fileSaveAs), setFileOpenSaveDlgFilters + exts2Filters (NppIO.cpp:969-1140)
// and the extension rules of CustomFileDialog.cpp — findExtPos/replaceExt,
// the initial name completion, the OnTypeChange replacement, the onPreFileOk
// append and the file-save-assign-type checkbox persisting the inverted
// saveDlgExtFilterToAllTypes GUI preference.
//
// The model is a pure value type so both the widget dialog and the in-process
// native KDE dialog share one code path: the final path is computed after the
// dialog closes from the ACTUAL typed name and the ACTUAL selected filter —
// no second dialog is ever needed, a manual or already applied extension is
// never duplicated, and the overwrite confirmation of writeFile stays the
// single question about the final target.

#include <QFileInfo>
#include <QSettings>
#include <QSet>
#include <algorithm>
#include <QString>
#include <QStringList>

#include "languages.h"
#include "style-theme.h"
#include "user-defined-languages.h"

namespace NppSaveFilters
{
// GUIConfig saveDlgExtFilterToAllTypes of the original, inverted checkbox
// state: true means the dialog starts on the All types filter and no
// extension is appended automatically.
inline constexpr char preferenceKey[] = "SaveDialog/extFilterToAllTypes";

inline bool allTypesPreferred(const QSettings &prefs)
{
	return prefs.value(QLatin1String(preferenceKey), false).toBool();
}

inline void storeCheckboxState(QSettings &prefs, bool appendChecked)
{
	// fileSaveAs of the original: _setSaveDlgExtFiltToAllTypes = !checkbox.
	prefs.setValue(QLatin1String(preferenceKey), !appendChecked);
}

// exts2Filters of the original: the space separated extension list becomes
// "*.ext" patterns, truncated once the input position reaches maxLen (the
// literal " ... " the original appends is display noise inside the Windows
// spec and carries no pattern — the truncation itself is what matters: later
// extensions genuinely stop matching the filter there).
inline QStringList exts2list(const QString &exts, int maxLen)
{
	QStringList out;
	QString current;
	const int len = exts.size();
	for (int i = 0; i < len; ++i)
	{
		if (exts.at(i) == u' ')
		{
			if (!current.isEmpty())
			{
				out.append(current);
				current.clear();
				if (maxLen != -1 && i >= maxLen)
					return out;
			}
		}
		else
			current += exts.at(i);
	}
	if (!current.isEmpty())
		out.append(current);
	// A UDL or user extension is a bare suffix by contract: one carrying a
	// path separator would turn the appended completion into a path of its
	// own — filtered out here so neither the patterns nor firstExt can ever
	// contain one.
	out.erase(std::remove_if(out.begin(), out.end(), [](const QString &ext) {
		return ext.contains(u'/') || ext.contains(u'\\');
	}), out.end());
	return out;
}

// findExtPos of the original: a dot only counts as an extension separator
// when it sits after the last path separator.
inline int extensionPos(const QString &name)
{
	const int lastDot = name.lastIndexOf(u'.');
	if (lastDot < 0)
		return -1;
	const int lastSlash = name.lastIndexOf(u'/');
	if (lastSlash >= 0 && lastDot < lastSlash)
		return -1;
	return lastDot;
}

inline bool hasExtension(const QString &name)
{
	return extensionPos(name) >= 0;
}

// replaceExt of the original: erase the existing extension of the file NAME
// (never of a directory part) and append the new one.
inline QString replaceExtension(QString name, const QString &ext)
{
	if (name.isEmpty() || ext.isEmpty())
		return name;
	const int dot = extensionPos(name);
	if (dot >= 0)
		name.truncate(dot);
	return name + ext;
}

struct Entry
{
	QString label;      // filter description as shown in the combo
	QStringList exts;   // bare extensions without the dot, empty for All types
	QString qtFilter;   // "Label (*.ext1 *.ext2)" / "All types (*)"
};

struct Model
{
	QList<Entry> entries; // entries[0] is always All types
	int languageIndex = 0;  // index of the document language filter, 0 when not found

	QStringList qtFilters() const
	{
		QStringList out;
		for (const auto &entry : entries)
			out.append(entry.qtFilter);
		return out;
	}

	// get1stExt of the original: first extension of the filter WITH the dot,
	// empty for the wildcard — the exact string appended to extension-less
	// names.
	QString firstExt(int index) const
	{
		if (index <= 0 || index >= entries.size() || entries[index].exts.isEmpty())
			return {};
		const QString ext = u'.' + entries[index].exts.constFirst();
		// CustomFileDialog.cpp:479/:777 of the original: an extension spec
		// ending in ".*" is the wildcard — never appended or replaced into
		// the name literally, however it entered the user or UDL list.
		if (ext.endsWith(QStringLiteral(".*")))
			return {};
		return ext;
	}

	bool isWildcard(int index) const
	{
		return index <= 0 || index >= entries.size() || entries[index].exts.isEmpty();
	}
};

// setFileOpenSaveDlgFilters of the original: All types first, then every
// non-excluded language with its default plus user extension list, then
// every user defined language. maxLen is the exts2Filters truncation of the
// input position — 40 of the SAVE dialog, -1 (never) of fileOpen: the open
// dialog of the original shows every extension untruncated. languageCommand
// is the IDM_LANG_* command of the document; the index of its filter is
// reported like the langTypeIndex+1 of the original — 0 (All types) when the
// language carries no extensions or is excluded.
inline Model build(int languageCommand, const QSet<int> &excludedIds, int maxLen = 40)
{
	Model model;
	// "All types" is a hardcoded English-only string of the original
	// fileSaveAs — setExtFilter(L"All types", L".*") never round-trips the
	// native speaker.
	Entry all;
	all.label = QStringLiteral("All types");
	all.qtFilter = all.label + QStringLiteral(" (*)");
	model.entries.append(all);

	int index = 0;
	bool found = false;
	for (const auto &language : Languages::Detail::definitions)
	{
		if (excludedIds.contains(language.command))
			continue;
		QString merged = QString::fromLatin1(language.extensions);
		const QString user = NppStyleTheme::Store::instance().lexerUserExt(QString::fromLatin1(language.name));
		if (!user.isEmpty())
			merged += u' ' + user;
		const QStringList exts = exts2list(merged, maxLen);
		if (exts.isEmpty())
			continue;
		++index;
		QStringList patterns;
		for (const auto &ext : exts)
			patterns.append(QStringLiteral("*.") + ext);
		Entry entry;
		entry.label = QString::fromUtf8(language.description);
		entry.exts = exts;
		entry.qtFilter = entry.label + u' ' + u'(' + patterns.join(u' ') + u')';
		model.entries.append(entry);
		if (!found && language.command == languageCommand)
		{
			model.languageIndex = index;
			found = true;
		}
	}

	const auto &udlStore = NppUdl::Store::instance();
	for (int u = 0;; ++u)
	{
		const auto *def = udlStore.at(u);
		if (!def)
			break;
		const QStringList exts = exts2list(def->extensions, maxLen);
		if (exts.isEmpty())
			continue;
		++index;
		QStringList patterns;
		for (const auto &ext : exts)
			patterns.append(QStringLiteral("*.") + ext);
		Entry entry;
		entry.label = def->name;
		entry.exts = exts;
		entry.qtFilter = entry.label + u' ' + u'(' + patterns.join(u' ') + u')';
		model.entries.append(entry);
		if (!found && NppUdl::isCommand(languageCommand) && languageCommand - IDM_LANG_USER - 1 == u)
		{
			model.languageIndex = index;
			found = true;
		}
	}
	return model;
}

// onPreFileOk of the original reduced to the final path: a name typed without
// any extension gets the first extension of the current filter when appending
// is on — a manual extension, a dotless wildcard choice and an already
// completed name all pass through verbatim, so the operation can never
// duplicate an extension whatever the dialog (or the KDE platform) already
// did on its own.
inline QString finalize(const QString &path, const Model &model, int filterIndex, bool appendOn)
{
	if (!appendOn || model.isWildcard(filterIndex))
		return path;
	const QString fileName = QFileInfo(path).fileName();
	if (fileName.isEmpty() || hasExtension(fileName))
		return path;
	const QString ext = model.firstExt(filterIndex);
	if (ext.isEmpty())
		return path;
	return path + ext;
}

} // namespace NppSaveFilters
