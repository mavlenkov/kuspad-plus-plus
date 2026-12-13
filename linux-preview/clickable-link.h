#pragma once

// Port of the Clickable Link Settings of Notepad++: the URL hotspot scanner of
// Notepad_plus.cpp (addHotSpot, isUrl and its scan helpers), the SCN_DOUBLECLICK
// activation of NppNotification.cpp and the Clickable Link Settings group of the
// Cloud & Link preference page (preferenceDlg.cpp CloudAndLinkSubDlg).
// Copyright (C) 2021 Don HO <don.h@free.fr>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QString>
#include <QVBoxLayout>
#include <functional>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"
#include "SciLexer.h"
#include "edit-commands.h"
#include "ui-language.h"

namespace NppClickableLink
{
// URL_INDIC of ScintillaEditView.h.
inline constexpr int urlIndicator = 8;
// enum urlMode of NppConstants.h.
inline constexpr int urlDisable = 0;
inline constexpr int urlNoUnderLineFg = 1;
inline constexpr int urlUnderLineFg = 2;
inline constexpr int urlNoUnderLineBg = 3;
inline constexpr int urlUnderLineBg = 4;

inline constexpr auto modeKey = "ClickableLink/urlMode";
inline constexpr auto schemesKey = "ClickableLink/uriSchemes";
// NppGUI::_uriSchemes factory value of Parameters.h.
inline const QString defaultSchemes = QStringLiteral("svn:// cvs:// git:// imap:// irc:// irc6:// ircs:// ldap:// ldaps:// news: telnet:// gopher:// ssh:// sftp:// smb:// skype: snmp:// spotify: steam:// sms: slack:// chrome:// bitcoin:");

inline int mode(const QSettings &settings)
{
	// The ini-load clamp of Parameters.cpp: values outside urlMin..urlMax and
	// malformed input both fall back to the factory urlUnderLineFg.
	bool ok = false;
	const int value = settings.value(modeKey, urlUnderLineFg).toInt(&ok);
	if (!ok || value < urlDisable || value > urlUnderLineBg)
		return urlUnderLineFg;
	return value;
}

inline QString schemes(const QSettings &settings)
{
	return settings.value(schemesKey, defaultSchemes).toString();
}

inline void configureStyle(ScintillaEditBase &view, int urlMode)
{
	// addHotSpot of the original: plain/hidden base, explorer-link/fullbox
	// hover, alpha 70 and the value-as-foreground flag.
	const sptr_t style = (urlMode == urlNoUnderLineFg || urlMode == urlNoUnderLineBg) ? INDIC_HIDDEN : INDIC_PLAIN;
	const sptr_t hover = (urlMode == urlNoUnderLineBg || urlMode == urlUnderLineBg) ? INDIC_FULLBOX : INDIC_EXPLORERLINK;
	if (view.send(SCI_INDICGETSTYLE, urlIndicator) != style || view.send(SCI_INDICGETHOVERSTYLE, urlIndicator) != hover)
	{
		view.send(SCI_INDICSETSTYLE, urlIndicator, style);
		view.send(SCI_INDICSETHOVERSTYLE, urlIndicator, hover);
		view.send(SCI_INDICSETALPHA, urlIndicator, 70);
		view.send(SCI_INDICSETFLAGS, urlIndicator, SC_INDICFLAG_VALUEFORE);
	}
}

// --- isUrl of the original, on UTF-16 code units ---------------------------

inline bool isSchemeStartChar(QChar c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

inline bool isSchemeDelimiter(QChar c)
{
	// Characters allowed immediately before a scheme: everything except
	// alphanumeric and underscore.
	return !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_');
}

inline bool isTextChar(QChar c)
{
	if (c <= ' ')
		return false;
	switch (c.unicode())
	{
		case 0x0020: case 0x00A0: case 0x2002: case 0x2003: case 0x3000:
		case 0x2004: case 0x2005: case 0x2006: case 0x2007: case 0x2008:
		case 0x2009: case 0x200A: case 0x200B: case 0x202F: case 0x205F:
		case 0xFEFF:
			return false;
	}
	switch (c.unicode())
	{
		case '"': case '#': case '<': case '>': case '{': case '}': case '?': case 0x007F:
			return false;
	}
	return true;
}

inline bool isQueryDelimiter(QChar c)
{
	return c == '&' || c == '+' || c == '=' || c == ';';
}

inline bool isSchemeSupported(QStringView text, sptr_t offset, int remainingLength, const QString &customSchemes)
{
	// wcsnicmp against the factory scheme list plus the customized schemes,
	// tokens separated by spaces exactly as the original concatenates them.
	const QString all = QStringLiteral("ftp:// http:// https:// mailto: file:// ") + customSchemes + QLatin1Char(' ');
	int pos = 0;
	while (pos < all.size() && all[pos] != QLatin1Char('\0'))
	{
		int len = 0;
		while (pos + len < all.size() && all[pos + len] != QLatin1Char(' '))
			++len;
		if (len == 0)
			return false;
		if (len <= remainingLength && text.mid(offset, len).compare(all.mid(pos, len), Qt::CaseInsensitive) == 0)
			return true;
		pos += len;
		while (pos < all.size() && all[pos] == QLatin1Char(' '))
			++pos;
	}
	return false;
}

inline bool scanToStart(QStringView text, int start, int *distance, int *schemeLength, const QString &customSchemes)
{
	const int textLen = static_cast<int>(text.size());
	int p = start;
	int p0 = 0;
	enum { unknown, scheme } state = unknown;
	while (p < textLen)
	{
		switch (state)
		{
			case unknown:
				if (isSchemeStartChar(text[p]) && (p == 0 || isSchemeDelimiter(text[p - 1])))
				{
					p0 = p;
					state = scheme;
				}
				break;
			case scheme:
				if (text[p] == QLatin1Char(':') && isSchemeSupported(text, p0, textLen - p0, customSchemes))
				{
					*distance = p0 - start;
					*schemeLength = p - p0 + 1;
					return true;
				}
				if (!isSchemeStartChar(text[p]))
					state = unknown;
				break;
		}
		++p;
	}
	*schemeLength = 0;
	*distance = p - start;
	return false;
}

inline void scanToEnd(QStringView text, int start, int *distance)
{
	const int textLen = static_cast<int>(text.size());
	int p = start;
	QChar quote;
	enum { hostAndPath, query, queryAfterDelimiter, queryQuotes, queryAfterQuotes, fragment } state = hostAndPath;
	while (p < textLen)
	{
		switch (state)
		{
			case hostAndPath:
				if (text[p] == QLatin1Char('?'))
					state = query;
				else if (text[p] == QLatin1Char('#'))
					state = fragment;
				else if (!isTextChar(text[p]))
				{
					*distance = p - start;
					return;
				}
				break;
			case query:
				if (text[p] == QLatin1Char('#'))
					state = fragment;
				else if (isQueryDelimiter(text[p]))
					state = queryAfterDelimiter;
				else if (!isTextChar(text[p]))
				{
					*distance = p - start;
					return;
				}
				break;
			case queryAfterDelimiter:
				if (text[p] == QLatin1Char('\'') || text[p] == QLatin1Char('"') || text[p] == QLatin1Char('`'))
				{
					quote = text[p];
					state = queryQuotes;
				}
				else if (text[p] == QLatin1Char('(')) { quote = QLatin1Char(')'); state = queryQuotes; }
				else if (text[p] == QLatin1Char('[')) { quote = QLatin1Char(']'); state = queryQuotes; }
				else if (text[p] == QLatin1Char('{')) { quote = QLatin1Char('}'); state = queryQuotes; }
				else if (isTextChar(text[p]))
					state = query;
				else
				{
					*distance = p - start;
					return;
				}
				break;
			case queryQuotes:
				if (text[p] < QLatin1Char(' '))
				{
					*distance = p - start;
					return;
				}
				if (text[p] == quote)
					state = queryAfterQuotes;
				break;
			case queryAfterQuotes:
				if (isQueryDelimiter(text[p]))
					state = queryAfterDelimiter;
				else
				{
					*distance = p - start;
					return;
				}
				break;
			case fragment:
				if (text[p] != QLatin1Char('?') && !isTextChar(text[p]))
				{
					*distance = p - start;
					return;
				}
				break;
		}
		++p;
	}
	*distance = p - start;
}

inline void stripEnclosedTrailing(int start, QStringView text, int *length)
{
	if (start > 0 && text[start - 1] == QLatin1Char('\'') && text[start + *length - 1] == QLatin1Char('\''))
		*length -= 1;
	if (start > 0 && text[start - 1] == QLatin1Char('`') && text[start + *length - 1] == QLatin1Char('`'))
		*length -= 1;
}

inline bool stripTrailing(QStringView text, int *length)
{
	const int l = *length - 1;
	if (l <= 0)
		return false;
	const QString singles = QStringLiteral(".,:;?!#");
	if (singles.contains(text[l]))
	{
		*length = l;
		return true;
	}
	const QString closing = QStringLiteral(")]");
	const QString opening = QStringLiteral("([");
	const int kind = closing.indexOf(text[l]);
	if (kind >= 0)
	{
		int count = 0;
		for (int j = l - 1; j >= 0; --j)
		{
			if (text[j] == closing[kind])
				++count;
			if (text[j] == opening[kind])
			{
				if (count > 0)
					--count;
				else
					return false;
			}
		}
		if (count != 0)
			return false;
		*length = l;
		return true;
	}
	return false;
}

// isUrl of the original: segment the text into URL and non-URL spans. The
// InternetCrackUrl validation step of the original is reduced to the state
// machine checks here — the scanner already rejects malformed input, and the
// divergence is documented in PORTING.md.
inline bool isUrl(QStringView text, int start, int *segmentLen, const QString &customSchemes)
{
	int dist = 0, schemeLen = 0;
	if (scanToStart(text, start, &dist, &schemeLen, customSchemes))
	{
		if (dist)
		{
			*segmentLen = dist;
			return false;
		}
		int len = 0;
		scanToEnd(text, start + schemeLen, &len);
		if (len)
		{
			len += schemeLen;
			stripEnclosedTrailing(start, text, &len);
			while (stripTrailing(text.mid(start), &len))
				;
			*segmentLen = len;
			return true;
		}
		len = 1;
		const int lMax = static_cast<int>(text.size()) - start;
		while (len < lMax && isSchemeStartChar(text[start + len]))
			++len;
		*segmentLen = len;
		return false;
	}
	*segmentLen = dist;
	return false;
}

// --- addHotSpot of the original ---------------------------------------------

inline void visibleRange(ScintillaEditBase &view, sptr_t &startPos, sptr_t &endPos)
{
	// getVisibleStartAndEndPosition of the original: the scan covers the
	// complete lines visible in the viewport, including their invisible
	// horizontal overflow.
	sptr_t pos = view.send(SCI_POSITIONFROMPOINT, 0, 0);
	sptr_t line = view.send(SCI_LINEFROMPOSITION, pos);
	startPos = view.send(SCI_POSITIONFROMLINE, line);
	pos = view.send(SCI_POSITIONFROMPOINT, view.width(), view.height());
	line = view.send(SCI_LINEFROMPOSITION, pos);
	endPos = view.send(SCI_GETLINEENDPOSITION, line);
}

inline void clearVisible(ScintillaEditBase &view)
{
	sptr_t startPos = 0, endPos = -1;
	visibleRange(view, startPos, endPos);
	if (startPos < endPos)
	{
		view.send(SCI_SETINDICATORCURRENT, urlIndicator);
		view.send(SCI_INDICATORCLEARRANGE, startPos, endPos - startPos);
	}
}

inline void clearAll(ScintillaEditBase &view)
{
	view.send(SCI_SETINDICATORCURRENT, urlIndicator);
	view.send(SCI_INDICATORCLEARRANGE, 0, view.send(SCI_GETLENGTH));
}

// addHotSpot: scan the visible lines, filling the URL indicator for every
// address and clearing non-URL segments; the byte offsets are mapped back
// through the same UTF-8 conversion as the original roundtrip.
// `allowed` is the buffer-level allowClickableLink hook of the original,
// wired to the large-file restriction in a later stage.
inline void update(ScintillaEditBase &view, const QSettings &settings, bool allowed = true)
{
	const int urlMode = mode(settings);
	configureStyle(view, urlMode);

	sptr_t startPos = 0, endPos = -1;
	visibleRange(view, startPos, endPos);
	if (startPos >= endPos)
		return;
	view.send(SCI_SETINDICATORCURRENT, urlIndicator);

	if (urlMode == urlDisable || !allowed)
	{
		view.send(SCI_INDICATORCLEARRANGE, startPos, endPos - startPos);
		return;
	}

	const sptr_t fore = view.send(SCI_STYLEGETFORE, STYLE_DEFAULT);
	view.send(SCI_SETINDICATORVALUE, static_cast<uptr_t>(fore));

	const sptr_t length = endPos - startPos;
	QByteArray bytes(static_cast<int>(length), '\0');
	Sci_TextRangeFull range{};
	range.chrg.cpMin = startPos;
	range.chrg.cpMax = endPos;
	range.lpstrText = bytes.data();
	view.send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
	const QString wide = QString::fromUtf8(bytes);
	if (wide.isEmpty())
		return;

	const QString custom = schemes(settings);
	const QStringView text(wide);
	int startWide = 0;
	int startEncoded = 0;
	const int wideLen = static_cast<int>(text.size());
	while (true)
	{
		int lenWide = 0;
		const bool found = isUrl(text, startWide, &lenWide, custom);
		if (lenWide <= 0)
			break;
		const int lenEncoded = QStringView(wide).mid(startWide, lenWide).toUtf8().size();
		if (found)
			view.send(SCI_INDICATORFILLRANGE, startEncoded + startPos, lenEncoded);
		else
			view.send(SCI_INDICATORCLEARRANGE, startEncoded + startPos, lenEncoded);
		startWide += lenWide;
		startEncoded += lenEncoded;
		if (startWide >= wideLen || startEncoded + startPos >= endPos)
			break;
	}
}

// --- activation -------------------------------------------------------------

// The SCN_DOUBLECLICK branch of the original for plain double-click on a URL:
// the word selection of the gesture is reverted and the address under the
// click is handed to the desktop. The string is never shell-interpreted —
// xdg-open receives it as a single argv element.
inline bool activateAt(ScintillaEditBase &view, sptr_t position)
{
	const auto mask = view.send(SCI_INDICATORALLONFOR, position);
	if (!(mask & (1 << urlIndicator)))
		return false;
	const sptr_t startPos = view.send(SCI_INDICATORSTART, urlIndicator, position);
	const sptr_t endPos = view.send(SCI_INDICATOREND, urlIndicator, position);
	if (position < startPos || position > endPos)
		return false;
	view.send(SCI_SETSEL, position, position);
	const sptr_t length = endPos - startPos;
	if (length <= 0)
		return false;
	QByteArray bytes(static_cast<int>(length), '\0');
	Sci_TextRangeFull range{};
	range.chrg.cpMin = startPos;
	range.chrg.cpMax = endPos;
	range.lpstrText = bytes.data();
	view.send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
	const QString url = QString::fromUtf8(bytes);
	if (url.isEmpty())
		return false;
	// The desktop handler must not inherit the instrumentation of the editor
	// process: LD_PRELOAD/LD_LIBRARY_PATH aimed at the preview binary would
	// break (or worse, silently alter) the browser/script being launched.
	QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
	environment.remove(QStringLiteral("LD_PRELOAD"));
	environment.remove(QStringLiteral("LD_LIBRARY_PATH"));
	QProcess process;
	process.setProcessEnvironment(environment);
	process.setProgram(QStringLiteral("xdg-open"));
	process.setArguments({url});
	return process.startDetached();
}

// --- preferences ------------------------------------------------------------

inline QGroupBox *preferencesGroup(QWidget *parent, QSettings &settings, const std::function<void(bool disabled)> &changed)
{
	auto *group = new QGroupBox(NppUiLanguage::dialog("Preference/Cloud", IDC_CLICKABLELINK_STATIC), parent);
	group->setObjectName("clickableLinkGroup");
	auto *layout = new QVBoxLayout(group);
	const int initialMode = mode(settings);

	auto *enable = new QCheckBox(NppUiLanguage::dialog("Preference/Cloud", IDC_CHECK_CLICKABLELINK_ENABLE), group);
	enable->setObjectName("clickableLinkEnable");
	auto *noUnderline = new QCheckBox(NppUiLanguage::dialog("Preference/Cloud", IDC_CHECK_CLICKABLELINK_NOUNDERLINE), group);
	noUnderline->setObjectName("clickableLinkNoUnderline");
	auto *fullbox = new QCheckBox(NppUiLanguage::dialog("Preference/Cloud", IDC_CHECK_CLICKABLELINK_FULLBOXMODE), group);
	fullbox->setObjectName("clickableLinkFullbox");
	auto *schemesLabel = new QLabel(NppUiLanguage::dialog("Preference/Cloud", IDC_URISCHEMES_STATIC), group);
	auto *schemesEdit = new QPlainTextEdit(schemes(settings), group);
	schemesEdit->setObjectName("clickableUriSchemes");
	schemesEdit->setMaximumBlockCount(64);
	schemesLabel->setBuddy(schemesEdit);

	enable->setChecked(initialMode != urlDisable);
	noUnderline->setChecked(initialMode == urlNoUnderLineFg || initialMode == urlNoUnderLineBg);
	fullbox->setChecked(initialMode == urlNoUnderLineBg || initialMode == urlUnderLineBg);
	noUnderline->setEnabled(enable->isChecked());
	fullbox->setEnabled(enable->isChecked());
	schemesEdit->setEnabled(enable->isChecked());
	schemesLabel->setEnabled(enable->isChecked());

	layout->addWidget(enable);
	layout->addWidget(noUnderline);
	layout->addWidget(fullbox);
	layout->addWidget(schemesLabel);
	layout->addWidget(schemesEdit);

	// IDC_CHECK_CLICKABLELINK_ENABLE of the original: unchecking clears both
	// children (blocked from recomputing the mode), the mode collapses to
	// urlDisable; re-enabling restores the factory urlUnderLineFg. Every
	// change is applied live like NPPM_INTERNAL_UPDATECLICKABLELINKS.
	QObject::connect(enable, &QCheckBox::toggled, group, [&settings, noUnderline, fullbox, schemesEdit, schemesLabel, changed](bool checked) {
		if (!checked)
		{
			QSignalBlocker blockU(noUnderline), blockF(fullbox);
			noUnderline->setChecked(false);
			fullbox->setChecked(false);
		}
		noUnderline->setEnabled(checked);
		fullbox->setEnabled(checked);
		schemesEdit->setEnabled(checked);
		schemesLabel->setEnabled(checked);
		settings.setValue(modeKey, checked ? urlUnderLineFg : urlDisable);
		changed(!checked);
	});
	auto recompute = [&settings, noUnderline, fullbox, changed] {
		const bool noU = noUnderline->isChecked();
		const bool box = fullbox->isChecked();
		int value;
		if (box)
			value = noU ? urlNoUnderLineBg : urlUnderLineBg;
		else
			value = noU ? urlNoUnderLineFg : urlUnderLineFg;
		settings.setValue(modeKey, value);
		changed(false);
	};
	QObject::connect(noUnderline, &QCheckBox::toggled, group, [recompute](bool) { recompute(); });
	QObject::connect(fullbox, &QCheckBox::toggled, group, [recompute](bool) { recompute(); });

	// EM_SETLIMITTEXT 2048 of the original.
	QObject::connect(schemesEdit, &QPlainTextEdit::textChanged, group, [&settings, schemesEdit, changed] {
		QString text = schemesEdit->toPlainText();
		if (text.size() > 2048)
		{
			text.truncate(2048);
			QSignalBlocker block(schemesEdit);
			schemesEdit->setPlainText(text);
		}
		settings.setValue(schemesKey, text);
		changed(false);
	});
	return group;
}
}
