#pragma once

// Port of the Delimiter preference page (IDD_PREFERENCE_SUB_DELIMITER of
// PowerEditor/src/WinControls/Preference/preference.rc) and both behaviour
// groups behind it: the Ctrl+double-click delimiter selection of
// NppNotification.cpp SCN_DOUBLECLICK and the word character list of
// ScintillaEditView::setWordChars/restoreDefaultWordChars/addCustomWordChars
// with the NppGUI defaults of Parameters.h (_leftmostDelimiter '(',
// _rightmostDelimiter ')', single-line scope, default word characters).
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QSettings>
#include <QString>

#include <functional>
#include <string>
#include <stack>

#include "ScintillaEditBase.h"

namespace NppDelimiter
{
inline constexpr char leftmostKey[] = "Delimiter/leftmost";
inline constexpr char rightmostKey[] = "Delimiter/rightmost";
inline constexpr char severalLinesKey[] = "Delimiter/onEntireDocument";
inline constexpr char wordCharsDefaultKey[] = "WordChars/useDefault";
inline constexpr char wordCharsAddedKey[] = "WordChars/charsAdded";

// The runtime edit semantics of the original: an empty field stores character
// 0 and the scan simply never matches; only a missing key means the factory
// delimiter. The ini-load clamp of Parameters.cpp (1..255) applies to values
// written outside the dialog.
inline char leftmost(const QSettings &prefs)
{
	if (!prefs.contains(QLatin1String(leftmostKey)))
		return '(';
	int value = prefs.value(QLatin1String(leftmostKey)).toInt();
	if (value < 0 || value > 255)
		value = '(';
	return static_cast<char>(value);
}

inline char rightmost(const QSettings &prefs)
{
	if (!prefs.contains(QLatin1String(rightmostKey)))
		return ')';
	int value = prefs.value(QLatin1String(rightmostKey)).toInt();
	if (value < 0 || value > 255)
		value = ')';
	return static_cast<char>(value);
}

// The one-time capture of ScintillaEditView::_defaultCharList: the built-in
// word characters of the editor before anything modifies them. applyWordChars
// is the only writer of SCI_SETWORDCHARS in the port, so the first read on a
// pristine editor observes the factory list.
inline const std::string &defaultCharList(ScintillaEditBase &editor)
{
	static std::string list;
	if (list.empty())
	{
		const auto length = editor.send(SCI_GETWORDCHARS, 0, 0);
		if (length > 0)
		{
			QByteArray bytes(int(length) + 1, '\0');
			editor.send(SCI_GETWORDCHARS, 0, reinterpret_cast<sptr_t>(bytes.data()));
			list.assign(bytes.constData(), size_t(length));
		}
	}
	return list;
}

// ScintillaEditView::setWordChars: the default radio restores the factory
// list, the custom radio adds exactly the characters that are not already
// part of it — and does nothing at all while the custom text is empty,
// including leaving the previous list in place, like the early return of
// addCustomWordChars upstream.
inline void applyWordChars(ScintillaEditBase &editor, const QSettings &prefs)
{
	const std::string &base = defaultCharList(editor);
	if (base.empty())
		return;
	if (prefs.value(QLatin1String(wordCharsDefaultKey), true).toBool())
	{
		editor.sends(SCI_SETWORDCHARS, 0, base.c_str());
		return;
	}
	const QByteArray custom = prefs.value(QLatin1String(wordCharsAddedKey), QString()).toString().toUtf8();
	if (custom.isEmpty())
		return;
	std::string additions;
	for (const char c : custom)
		if (base.find(c) == std::string::npos && c != '\0')
			additions.push_back(c);
	if (additions.empty())
		return;
	const std::string merged = base + additions;
	editor.sends(SCI_SETWORDCHARS, 0, merged.c_str());
}

// The Ctrl+double-click branch of SCN_DOUBLECLICK in NppNotification.cpp, all
// scan cases transcribed: same delimiters pick the closest pair around the
// click and respect backslash-escaped quotation marks, different delimiters
// match nesting with a stack and choose the innermost pair containing the
// click; the selection covers strictly the interior. Returns true when a
// selection was made.
inline bool selectInsideDelimiters(ScintillaEditBase &editor, qint64 clickPos, char openChar, char closeChar, bool entireDocument)
{
	std::string bufstring;
	qint64 position_of_click = clickPos;
	qint64 lineStart = 0;
	if (entireDocument)
	{
		const auto length = editor.send(SCI_GETLENGTH);
		QByteArray bytes(int(length) + 1, '\0');
		editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(bytes.data()));
		bufstring = bytes.constData(); // the C-string truncation at NUL of the original
	}
	else
	{
		const auto length = editor.send(SCI_GETCURLINE, 0, 0);
		QByteArray bytes(int(length) + 1, '\0');
		editor.send(SCI_GETCURLINE, length, reinterpret_cast<sptr_t>(bytes.data()));
		bufstring = bytes.constData();
		lineStart = editor.send(SCI_POSITIONFROMLINE, editor.send(SCI_LINEFROMPOSITION, position_of_click));
		position_of_click -= lineStart;
	}

	qint64 leftmostPos = -1;
	qint64 rightmostPos = -1;
	// The agreed deviation from Windows 8.9.9.1: Ctrl+double-click always
	// collapses to exactly one selection — the interior when a pair matches,
	// otherwise the single word selection or caret the gesture itself
	// produced — even on every early exit below. Upstream keeps the
	// additional ctrl+click caret alive on an unmatched scan and the next
	// typing lands at both places (zx(z) / zx(ab z + c instead of
	// x(z) / x(ab z + c); the port never does.
	const auto collapse = [&editor, lineStart, position_of_click] {
		// Scintilla's ctrl+click sequence only adds empty carets, so the one
		// new selection of the gesture is made explicit: the word at the
		// click when there is one, the caret at the click otherwise.
		const qint64 at = lineStart + position_of_click;
		const auto wordStart = editor.send(SCI_WORDSTARTPOSITION, at, true);
		const auto wordEnd = editor.send(SCI_WORDENDPOSITION, at, true);
		editor.send(SCI_CLEARSELECTIONS);
		if (wordEnd > wordStart)
			editor.send(SCI_SETSEL, wordStart, wordEnd);
		else
			editor.send(SCI_SETSEL, at, at);
	};
	if (closeChar == openChar)
	{
		// Same delimiter on both ends (e.g. quotation marks): the closest
		// delimiters around the click, skipping backslash-escaped quotes.
		for (qint64 i = position_of_click; i >= 0; --i)
		{
			if (i >= static_cast<qint64>(bufstring.size()))
			{
				collapse();
				return true;
			}
			if (bufstring.at(size_t(i)) == openChar)
			{
				if (openChar == '"')
				{
					if (!(i > 0 && bufstring.at(size_t(i - 1)) == '\\'))
					{
						leftmostPos = i;
						break;
					}
				}
				else
				{
					leftmostPos = i;
					break;
				}
			}
		}
		if (leftmostPos == -1)
		{
			collapse();
			return true; // consumed: upstream breaks out of the handler, no selection
		}
		for (size_t i = size_t(position_of_click); i < bufstring.length(); ++i)
		{
			if (bufstring.at(i) == closeChar)
			{
				if (closeChar == '"')
				{
					if (!(i > 0 && bufstring.at(i - 1) == '\\'))
					{
						rightmostPos = static_cast<qint64>(i);
						break;
					}
				}
				else
				{
					rightmostPos = static_cast<qint64>(i);
					break;
				}
			}
		}
	}
	else
	{
		// Nested pairs: a stack of opening positions; every closing delimiter
		// pops one and the innermost pair still containing the click wins.
		std::stack<qint64> opens;
		for (qint64 i = 0; i < static_cast<qint64>(bufstring.length()); ++i)
		{
			if (bufstring.at(size_t(i)) == openChar)
				opens.push(i);
			else if (bufstring.at(size_t(i)) == closeChar && !opens.empty())
			{
				const qint64 matching = opens.top();
				opens.pop();
				if (matching <= position_of_click && i >= position_of_click && (leftmostPos == -1 || matching > leftmostPos))
				{
					leftmostPos = matching;
					rightmostPos = i;
				}
			}
		}
	}
	if (rightmostPos == -1 || leftmostPos == -1)
	{
		collapse();
		return true; // consumed without a selection, exactly like the upstream break
	}
	// The port can carry extra carets from the first Ctrl+click when
	// multi-selection is enabled upstream collapses to exactly the one
	// interior selection, so the additional selections are dropped first.
	editor.send(SCI_CLEARSELECTIONS);
	editor.send(SCI_SETCURRENTPOS, lineStart + rightmostPos);
	editor.send(SCI_SETANCHOR, lineStart + leftmostPos + 1);
	return true;
}
}

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>

#include "ui-language.h"
#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"

namespace NppDelimiter
{
inline QString caption(int id) { return NppUiLanguage::dialog("Preference/Delimiter", id); }

// The space/tab warning of the original: counts both characters in the
// custom list and composes the localized MiscStrings sentence, falling back
// to the hardcoded English of preferenceDlg.cpp when the translation is
// partial — half translation is not allowed upstream either.
inline QString warningText(const QString &custom)
{
	int spaces = 0, tabs = 0;
	for (const QChar c : custom)
	{
		if (c == u' ')
			++spaces;
		else if (c == u'\t')
			++tabs;
	}
	if (!spaces && !tabs)
		return {};
	const auto begin = NppUiLanguage::misc("word-chars-list-warning-begin");
	const auto space = NppUiLanguage::misc("word-chars-list-space-warning");
	const auto tab = NppUiLanguage::misc("word-chars-list-tab-warning");
	const auto end = NppUiLanguage::misc("word-chars-list-warning-end");
	const auto compose = [&](bool withSpace, bool withTab) -> QString {
		if (begin.isEmpty() || end.isEmpty() || (withSpace && space.isEmpty()) || (withTab && tab.isEmpty()))
		{
			QString out = QStringLiteral("Be aware: ");
			if (withSpace && withTab)
				out += QString::number(spaces) + QStringLiteral(" space(s) && ") + QString::number(tabs) + QStringLiteral(" TAB(s)");
			else if (withSpace)
				out += QString::number(spaces) + QStringLiteral(" space(s)");
			else
				out += QString::number(tabs) + QStringLiteral(" TAB(s)");
			return out + QStringLiteral(" in your character list.");
		}
		QString out = begin;
		if (withSpace)
			out += QString(space).replace(QStringLiteral("$INT_REPLACE$"), QString::number(spaces));
		if (withSpace && withTab)
			out += QStringLiteral(" && ");
		if (withTab)
			out += QString(tab).replace(QStringLiteral("$INT_REPLACE$"), QString::number(tabs));
		return out + end;
	};
	return compose(spaces > 0, tabs > 0);
}

// IDD_PREFERENCE_SUB_DELIMITER: the word character list radios/edit/tooltip
// and the delimiter selection row with the one-character open/close edits.
// Every change is persisted and broadcast immediately like the
// NPPM_INTERNAL_SETWORDCHARS message of the original; applyAll reapplies the
// word characters on every open editor.
inline QWidget *page(QWidget *parent, QSettings &prefs, const std::function<void()> &applyAll)
{
	auto *widget = new QWidget(parent);
	auto *layout = new QVBoxLayout(widget);

	// --- Word character list group ---
	auto *charsBox = new QGroupBox(caption(IDC_WORDCHARLIST_GB_STATIC), widget);
	charsBox->setAlignment(Qt::AlignHCenter);
	auto *charsLayout = new QVBoxLayout(charsBox);
	const bool useDefault = prefs.value(QLatin1String(wordCharsDefaultKey), true).toBool();
	auto *radioDefault = new QRadioButton(caption(IDC_RADIO_WORDCHAR_DEFAULT), charsBox);
	radioDefault->setObjectName(QStringLiteral("wordCharsDefault"));
	auto *radioCustom = new QRadioButton(caption(IDC_RADIO_WORDCHAR_CUSTOM).replace(QLatin1String("\r\n"), QLatin1String("\n")), charsBox);
	radioCustom->setObjectName(QStringLiteral("wordCharsCustom"));

	radioDefault->setChecked(useDefault);
	radioCustom->setChecked(!useDefault);
	charsLayout->addWidget(radioDefault);
	charsLayout->addWidget(radioCustom);
	auto *customRow = new QHBoxLayout;
	customRow->setContentsMargins(11, 0, 0, 0);
	auto *customEdit = new QLineEdit(prefs.value(QLatin1String(wordCharsAddedKey), QString()).toString(), charsBox);
	customEdit->setObjectName(QStringLiteral("wordCharsEdit"));
	customEdit->setEnabled(!useDefault);
	customRow->addWidget(customEdit, 1);
	// The (?) pseudo-link of the original carries the word-chars tooltip.
	auto *question = new QLabel(QStringLiteral("(?)"), charsBox);
	question->setObjectName(QStringLiteral("wordCharsQuestion"));
	question->setToolTip(NppUiLanguage::misc("word-chars-list-tip",
		QStringLiteral("This allows you to include additional character into current word characters while double clicking for selection or searching with \"Match whole word only\" option checked.")));
	customRow->addWidget(question);
	charsLayout->addLayout(customRow);
	auto *warning = new QLabel(charsBox);
	warning->setObjectName(QStringLiteral("wordCharsWarning"));
	if (!useDefault)
		warning->setText(warningText(customEdit->text()));
	charsLayout->addWidget(warning);
	layout->addWidget(charsBox);

	// --- Delimiter selection settings group ---
	auto *selBox = new QGroupBox(caption(6251), widget);
	selBox->setAlignment(Qt::AlignHCenter);
	auto *selLayout = new QVBoxLayout(selBox);
	auto *row = new QHBoxLayout;
	auto *openLabel = new QLabel(caption(6252), selBox);
	row->addWidget(openLabel);
	auto *openEdit = new QLineEdit(selBox);
	openEdit->setObjectName(QStringLiteral("delimiterOpenEdit"));
	openEdit->setMaxLength(1); // EM_LIMITTEXT 1 of the original
	openEdit->setMaximumWidth(30);
	openEdit->setAlignment(Qt::AlignRight);
	const char openChar = leftmost(prefs);
	if (openChar)
		openEdit->setText(QString::fromUtf8(&openChar, 1));
	openLabel->setBuddy(openEdit);
	row->addWidget(openEdit);
	auto *blabla = new QLabel(NppUiLanguage::dialog("Preference/Delimiter", IDD_STATIC_BLABLA, QStringLiteral("bla bla bla bla bla bla")), selBox);
	blabla->setObjectName(QStringLiteral("delimiterBlaBla"));
	row->addWidget(blabla, 1);
	auto *closeEdit = new QLineEdit(selBox);
	closeEdit->setObjectName(QStringLiteral("delimiterCloseEdit"));
	closeEdit->setMaxLength(1);
	closeEdit->setMaximumWidth(30);
	const char closeChar = rightmost(prefs);
	if (closeChar)
		closeEdit->setText(QString::fromUtf8(&closeChar, 1));
	row->addWidget(closeEdit);
	auto *closeLabel = new QLabel(caption(6255), selBox);
	closeLabel->setBuddy(closeEdit);
	row->addWidget(closeLabel);
	selLayout->addLayout(row);
	// The multiline illustration row of the original rc template: both blabla
	// labels are always part of the dialog, the several-lines mode only
	// rearranges the close controls upstream.
	auto *blabla2 = new QLabel(NppUiLanguage::dialog("Preference/Delimiter", IDD_STATIC_BLABLA2NDLINE, QStringLiteral("bla bla bla bla bla bla bla bla bla bla bla bla")), selBox);
	blabla2->setObjectName(QStringLiteral("delimiterBlaBla2"));
	selLayout->addWidget(blabla2);
	auto *several = new QCheckBox(caption(IDD_SEVERALLINEMODEON_CHECK), selBox);
	several->setObjectName(QStringLiteral("delimiterSeveralLines"));
	several->setChecked(prefs.value(QLatin1String(severalLinesKey), false).toBool());
	selLayout->addWidget(several);
	layout->addWidget(selBox);
	layout->addStretch();

	// --- persistence and the live broadcast ---
	QObject::connect(radioDefault, &QRadioButton::toggled, widget, [&prefs, customEdit, warning, applyAll](bool checked) {
		if (!checked)
			return;
		prefs.setValue(QLatin1String(wordCharsDefaultKey), true);
		customEdit->setEnabled(false);
		warning->clear();
		applyAll();
	});
	QObject::connect(radioCustom, &QRadioButton::toggled, widget, [&prefs, customEdit, warning, applyAll](bool checked) {
		if (!checked)
			return;
		prefs.setValue(QLatin1String(wordCharsDefaultKey), false);
		customEdit->setEnabled(true);
		warning->setText(warningText(customEdit->text()));
		applyAll();
	});
	QObject::connect(customEdit, &QLineEdit::textChanged, widget, [&prefs, radioCustom, warning, applyAll](const QString &text) {
		prefs.setValue(QLatin1String(wordCharsAddedKey), text);
		if (radioCustom->isChecked())
			warning->setText(warningText(text));
		applyAll();
	});
	QObject::connect(openEdit, &QLineEdit::textChanged, widget, [&prefs](const QString &text) {
		prefs.setValue(QLatin1String(leftmostKey), text.isEmpty() ? 0 : int(text.at(0).unicode()) & 0xFF);
	});
	QObject::connect(closeEdit, &QLineEdit::textChanged, widget, [&prefs](const QString &text) {
		prefs.setValue(QLatin1String(rightmostKey), text.isEmpty() ? 0 : int(text.at(0).unicode()) & 0xFF);
	});
	QObject::connect(several, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(severalLinesKey), checked);
	});
	return widget;
}
}
