#pragma once

// Based on PowerEditor/src/ScintillaComponent/SmartHighlighter.cpp,
// NppNotification.cpp, Notepad_plus.cpp and WinControls/Preference/preferenceDlg.cpp.
// Copyright (C) 2008 Harry Bruin <harrybharry@users.sourceforge.net>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QSettings>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"
#include "SciLexer.h"
#include "edit-commands.h"
#include "ui-language.h"

namespace NppSmartHighlight
{
inline constexpr int indicator = SCE_UNIVERSAL_FOUND_STYLE_SMART;
// MAXLINEHIGHLIGHT of the original: the scan never covers more than this many
// visible rows per update, so the cost stays bounded no matter the file size.
inline constexpr sptr_t maxLinesPerScan = 400;

inline constexpr auto enableKey = "SmartHighlight/Enable";
inline constexpr auto matchCaseKey = "SmartHighlight/MatchCase";
inline constexpr auto wholeWordKey = "SmartHighlight/WholeWordOnly";
inline constexpr auto useFindSettingsKey = "SmartHighlight/UseFindSettings";
inline constexpr auto anotherViewKey = "SmartHighlight/AnotherView";

inline void configure(ScintillaEditBase &editor)
{
	// ScintillaEditView.cpp of the original: same geometry as the other
	// universal find indicators; the foreground arrives from the theme.
	editor.send(SCI_INDICSETSTYLE, indicator, INDIC_ROUNDBOX);
	editor.send(SCI_INDICSETALPHA, indicator, 100);
	editor.send(SCI_INDICSETUNDER, indicator, true);
}

inline void clear(ScintillaEditBase &editor)
{
	editor.send(SCI_SETINDICATORCURRENT, indicator, 0);
	editor.send(SCI_INDICATORCLEARRANGE, 0, editor.send(SCI_GETLENGTH));
}

// _disableSmartHiliteTmp of the original: navigating to the next/previous
// style-token indicator lands the selection on a highlighted word, and the
// resulting SCN_UPDATEUI must not recompute the highlight once.
inline bool &suppressOnce()
{
	static bool value = false;
	return value;
}

inline void modes(const QSettings &settings, bool &wholeWord, bool &matchCase)
{
	// The "Use Find dialog settings" mode reads the live options of the Find
	// dialog (FindHistory of the original), the dedicated pair otherwise.
	if (settings.value(useFindSettingsKey, false).toBool())
	{
		wholeWord = settings.value("Search/MatchWord", false).toBool();
		matchCase = settings.value("Search/MatchCase", false).toBool();
	}
	else
	{
		wholeWord = settings.value(wholeWordKey, true).toBool();
		matchCase = settings.value(matchCaseKey, false).toBool();
	}
}

// highlightViewWithWord of the original: scan the visible lines (and only
// them) of one view and fill the smart indicator for every match, restoring
// the Scintilla target range so search/replace state is untouched.
inline void highlightWord(ScintillaEditBase &view, const QByteArray &word, bool wholeWord, bool matchCase)
{
	// RefreshStyleData of Scintilla is lazy: after SCI_SETZOOM the line height
	// (and with it SCI_LINESONSCREEN) is recomputed only inside the next paint,
	// while the SCN_ZOOM notification fires synchronously inside the zooming
	// call. SCI_TEXTHEIGHT is the public call that forces the refresh first,
	// so the visible-window scan below never reads a stale line count — it is
	// a no-op whenever the styles are already valid.
	view.send(SCI_TEXTHEIGHT, 0, 0);
	const auto originalStart = view.send(SCI_GETTARGETSTART);
	const auto originalEnd = view.send(SCI_GETTARGETEND);
	const auto originalFlags = view.send(SCI_GETSEARCHFLAGS);

	unsigned flags = 0;
	if (wholeWord)
		flags |= SCFIND_WHOLEWORD;
	if (matchCase)
		flags |= SCFIND_MATCHCASE;
	view.send(SCI_SETSEARCHFLAGS, static_cast<uptr_t>(flags));

	const sptr_t firstLine = view.send(SCI_GETFIRSTVISIBLELINE);
	const sptr_t rows = std::min(view.send(SCI_LINESONSCREEN), maxLinesPerScan) + 1;
	view.send(SCI_SETINDICATORCURRENT, indicator, 0);
	sptr_t previousDocLine = -1;
	for (sptr_t visible = firstLine; visible < firstLine + rows; ++visible)
	{
		const sptr_t docLine = view.send(SCI_DOCLINEFROMVISIBLE, visible);
		if (docLine == previousDocLine)
			continue; // still on the same wrapped line
		previousDocLine = docLine;
		sptr_t lineStart = view.send(SCI_POSITIONFROMLINE, docLine);
		if (lineStart < 0)
			// Display rows below the last document line exist when scroll
			// beyond last line is on: DOCLINEFROMVISIBLE maps them past the
			// document and POSITIONFROMLINE is -1 there. Scanning such a row
			// with the EOF fallback would search the whole document again —
			// the exact whole-document re-highlight the visible-window
			// contract forbids. Display lines map monotonically, so every
			// later row is beyond the end as well.
			break;
		sptr_t lineEnd = view.send(SCI_POSITIONFROMLINE, docLine + 1);
		if (lineEnd == -1 || lineEnd < lineStart)
			lineEnd = view.send(SCI_GETLENGTH);
		while (lineStart < lineEnd)
		{
			view.send(SCI_SETTARGETRANGE, lineStart, lineEnd);
			const sptr_t found = view.sends(SCI_SEARCHINTARGET, word.size(), word.constData());
			if (found < 0)
				break;
			const sptr_t foundEnd = view.send(SCI_GETTARGETEND);
			if (foundEnd > found)
				view.send(SCI_INDICATORFILLRANGE, found, foundEnd - found);
			// A zero-length match cannot occur for a non-empty literal word,
			// but never loop even if the document shifts under the scan.
			lineStart = std::max(found + 1, foundEnd);
		}
	}
	view.send(SCI_SETTARGETRANGE, originalStart, originalEnd);
	view.send(SCI_SETSEARCHFLAGS, static_cast<uptr_t>(originalFlags));
}

// The focused half of highlightView: decide whether the current selection is
// a highlightable token under the active mode. Returns the token or an empty
// array; an empty array also means the indicator must just stay cleared.
inline QByteArray tokenFor(ScintillaEditBase &view, bool wholeWord)
{
	if (view.send(SCI_GETSELECTIONEMPTY) == 1)
		return {};
	const auto caret = view.send(SCI_GETCURRENTPOS);
	const auto selStart = view.send(SCI_GETSELECTIONSTART);
	const auto selEnd = view.send(SCI_GETSELECTIONEND);
	if (wholeWord)
	{
		// In whole-word mode the selection must spell exactly one language word:
		// the word positions around the caret must match the selection edges.
		const auto wordStart = view.send(SCI_WORDSTARTPOSITION, caret, true);
		const auto wordEnd = view.send(SCI_WORDENDPOSITION, wordStart, true);
		if (wordStart == wordEnd || wordStart != selStart || wordEnd != selEnd)
			return {};
	}
	else
	{
		// In free mode a selection spanning a line boundary never highlights.
		const auto line = view.send(SCI_LINEFROMPOSITION, caret);
		if (selEnd - selStart > view.send(SCI_LINELENGTH, line))
			return {};
	}
	return NppEdit::textRange(view, selStart, selEnd);
}

// highlightView of the original plus its SCN_UPDATEUI gate: the suppression
// token is consumed before any clearing, so jumping onto a highlighted word
// keeps the marks; early exits mirror the original exactly, including the
// stale unfocused highlight left behind when the selection stops qualifying.
inline void update(ScintillaEditBase &focused, ScintillaEditBase *unfocused, bool unfocusedVisible,
	bool sameDocument, const QSettings &settings)
{
	if (!settings.value(enableKey, true).toBool())
		return;
	if (suppressOnce())
	{
		suppressOnce() = false;
		return;
	}
	const bool mirror = settings.value(anotherViewKey, false).toBool() && unfocused && unfocusedVisible;
	clear(focused);
	if (focused.send(SCI_GETSELECTIONEMPTY) == 1)
	{
		if (mirror && !sameDocument)
			clear(*unfocused);
		return;
	}
	bool wholeWord, matchCase;
	modes(settings, wholeWord, matchCase);
	const QByteArray token = tokenFor(focused, wholeWord);
	if (token.isEmpty())
		return;
	highlightWord(focused, token, wholeWord, matchCase);
	if (mirror)
	{
		if (!sameDocument)
			clear(*unfocused);
		highlightWord(*unfocused, token, wholeWord, matchCase);
	}
}

// The unfocused-view branch of SCN_UPDATEUI in NppNotification.cpp: scrolling
// or clicking the second view repaints its share of the focused selection
// without touching the focused scan — the raw selected text is used here,
// without the word-boundary validation of the focused path.
inline void updateUnfocused(ScintillaEditBase &focused, ScintillaEditBase &unfocused, const QSettings &settings)
{
	if (!settings.value(enableKey, true).toBool() || !settings.value(anotherViewKey, false).toBool())
		return;
	if (focused.send(SCI_GETSELECTIONEMPTY) == 1)
		return;
	bool wholeWord, matchCase;
	modes(settings, wholeWord, matchCase);
	const QByteArray token = NppEdit::textRange(focused,
		focused.send(SCI_GETSELECTIONSTART), focused.send(SCI_GETSELECTIONEND));
	if (!token.isEmpty())
		highlightWord(unfocused, token, wholeWord, matchCase);
}

inline QGroupBox *preferencesGroup(QWidget *parent, QSettings &settings, const std::function<void()> &cleared)
{
	auto *group = new QGroupBox(NppUiLanguage::dialog("Preference/Highlighting", IDC_SMARTHILITING_STATIC), parent);
	group->setObjectName("smartHighlightingGroup");
	auto *layout = new QVBoxLayout(group);
	auto *matching = new QGroupBox(NppUiLanguage::dialog("Preference/Highlighting", IDC_SMARTHILITEMATCHING_STATIC), group);
	matching->setObjectName("smartHighlightingMatching");
	auto *matchingLayout = new QVBoxLayout(matching);
	auto checkbox = [](QWidget *host, QBoxLayout *into, int id, const char *name) {
		auto *box = new QCheckBox(NppUiLanguage::dialog("Preference/Highlighting", id), host);
		box->setObjectName(name);
		into->addWidget(box);
		return box;
	};
	auto *enable = checkbox(group, layout, IDC_CHECK_ENABLSMARTHILITE, "smartHiliteEnable");
	auto *matchCase = checkbox(matching, matchingLayout, IDC_CHECK_SMARTHILITECASESENSITIVE, "smartHiliteMatchCase");
	auto *wholeWord = checkbox(matching, matchingLayout, IDC_CHECK_SMARTHILITEWHOLEWORDONLY, "smartHiliteWholeWordOnly");
	auto *useFind = checkbox(matching, matchingLayout, IDC_CHECK_SMARTHILITEUSEFINDSETTINGS, "smartHiliteUseFindSettings");
	auto *anotherView = checkbox(group, layout, IDC_CHECK_SMARTHILITEANOTHERRVIEW, "smartHiliteAnotherView");
	layout->addWidget(matching);

	enable->setChecked(settings.value(enableKey, true).toBool());
	matchCase->setChecked(settings.value(matchCaseKey, false).toBool());
	wholeWord->setChecked(settings.value(wholeWordKey, true).toBool());
	useFind->setChecked(settings.value(useFindSettingsKey, false).toBool());
	anotherView->setChecked(settings.value(anotherViewKey, false).toBool());
	const auto gate = [=](bool on) {
		for (auto *box : {matchCase, wholeWord, useFind, anotherView})
			box->setEnabled(on);
		matching->setEnabled(on);
	};
	gate(enable->isChecked());

	// preferenceDlg.cpp of the original: the dedicated case/word pair and the
	// find-dialog mode exclude each other in both directions, and every toggle
	// drops the current highlight (it is recomputed on the next update).
	QObject::connect(enable, &QCheckBox::toggled, group, [&settings, gate, cleared](bool checked) {
		settings.setValue(enableKey, checked);
		gate(checked);
		cleared();
	});
	QObject::connect(matchCase, &QCheckBox::toggled, group, [&settings, useFind, cleared](bool checked) {
		settings.setValue(matchCaseKey, checked);
		if (checked && useFind->isChecked())
		{
			useFind->setChecked(false);
			settings.setValue(useFindSettingsKey, false);
		}
		cleared();
	});
	QObject::connect(wholeWord, &QCheckBox::toggled, group, [&settings, useFind, cleared](bool checked) {
		settings.setValue(wholeWordKey, checked);
		if (checked && useFind->isChecked())
		{
			useFind->setChecked(false);
			settings.setValue(useFindSettingsKey, false);
		}
		cleared();
	});
	QObject::connect(useFind, &QCheckBox::toggled, group, [&settings, matchCase, wholeWord, cleared](bool checked) {
		settings.setValue(useFindSettingsKey, checked);
		if (checked)
		{
			for (auto *box : {matchCase, wholeWord})
			{
				box->setChecked(false);
				settings.setValue(box == matchCase ? matchCaseKey : wholeWordKey, false);
			}
		}
		cleared();
	});
	QObject::connect(anotherView, &QCheckBox::toggled, group, [&settings, cleared](bool checked) {
		settings.setValue(anotherViewKey, checked);
		cleared();
	});
	return group;
}
}
