#pragma once

// Based on PowerEditor/src/ScintillaComponent/xmlMatchedTagsHighlighter.cpp
// and the Highlight Matching Tags page of WinControls/Preference/preferenceDlg.cpp.
// Copyright (C) 2021 Don HO <don.h@free.fr>
// Tags matching rewritten by Dave Brotherstone May 2012.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QSettings>
#include <QVBoxLayout>
#include <QString>
#include <algorithm>
#include <cstring>
#include <functional>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"
#include "SciLexer.h"
#include "edit-commands.h"
#include "ui-language.h"

namespace NppTagMatch
{
// Positions in the original LangType enum of Notepad_plus_msgs.h (the header
// itself is win32-only; user-defined-languages.h keeps L_USER the same way).
inline constexpr int langPhp = 1, langHtml = 8, langXml = 9, langAsp = 16, langJsp = 55;

inline constexpr int matchIndicator = SCE_UNIVERSAL_TAGMATCH;
inline constexpr int attrIndicator = SCE_UNIVERSAL_TAGATTR;

inline constexpr auto enableKey = "TagMatch/Enable";
inline constexpr auto attributesKey = "TagMatch/Attributes";
inline constexpr auto nonHtmlZoneKey = "TagMatch/NonHtmlZone";

inline void configure(ScintillaEditBase &editor)
{
	// ScintillaEditView.cpp of the original: the same universal geometry.
	for (int indicator : {matchIndicator, attrIndicator})
	{
		editor.send(SCI_INDICSETSTYLE, indicator, INDIC_ROUNDBOX);
		editor.send(SCI_INDICSETALPHA, indicator, 100);
		editor.send(SCI_INDICSETUNDER, indicator, true);
	}
}

inline void clear(ScintillaEditBase &editor)
{
	for (int indicator : {matchIndicator, attrIndicator})
	{
		editor.send(SCI_SETINDICATORCURRENT, indicator, 0);
		editor.send(SCI_INDICATORCLEARRANGE, 0, editor.send(SCI_GETLENGTH));
	}
}

inline bool isWhitespace(sptr_t ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }

struct FindResult
{
	sptr_t start = 0;
	sptr_t end = 0;
	bool success = false;
};

struct TagsPos
{
	sptr_t tagOpenStart = 0;
	sptr_t tagNameEnd = 0;
	sptr_t tagOpenEnd = 0;
	sptr_t tagCloseStart = 0;
	sptr_t tagCloseEnd = 0;
};

struct Scanner
{
	ScintillaEditBase &view;
	bool matchCase;

	// findText of the original: SCI_FINDTEXTFULL semantics — an inverted range
	// searches backwards. XML (and XHTML) compare case-sensitively.
	FindResult findText(const char *text, sptr_t start, sptr_t end) const
	{
		const auto originalStart = view.send(SCI_GETTARGETSTART);
		const auto originalEnd = view.send(SCI_GETTARGETEND);
		const auto originalFlags = view.send(SCI_GETSEARCHFLAGS);
		view.send(SCI_SETSEARCHFLAGS, matchCase ? SCFIND_MATCHCASE : 0);
		view.send(SCI_SETTARGETRANGE, start, end);
		FindResult result;
		const sptr_t found = view.sends(SCI_SEARCHINTARGET, strlen(text), text);
		if (found >= 0)
		{
			result.success = true;
			result.start = found;
			result.end = view.send(SCI_GETTARGETEND);
		}
		view.send(SCI_SETTARGETRANGE, originalStart, originalEnd);
		view.send(SCI_SETSEARCHFLAGS, static_cast<uptr_t>(originalFlags));
		return result;
	}

	sptr_t charAt(sptr_t pos) const { return view.send(SCI_GETCHARAT, pos); }
	sptr_t styleAt(sptr_t pos) const { return view.send(SCI_GETSTYLEAT, pos); }

	static bool markupStyle(sptr_t style)
	{
		return style == SCE_H_DOUBLESTRING || style == SCE_H_SINGLESTRING || style == SCE_H_COMMENT;
	}

	// findCloseAngle: the next '>' that is not inside an attribute string or
	// comment — <TAG attrib="val>ue"> is valid XML.
	sptr_t findCloseAngle(sptr_t startPosition, sptr_t endPosition) const
	{
		if (startPosition > endPosition)
			std::swap(startPosition, endPosition);
		for (;;)
		{
			const FindResult closeAngle = findText(">", startPosition, endPosition);
			if (!closeAngle.success)
				return -1;
			if (!markupStyle(styleAt(closeAngle.start)))
				return closeAngle.start;
			startPosition = closeAngle.end;
		}
	}

	FindResult findOpenTag(const QByteArray &tagName, sptr_t start, sptr_t end) const
	{
		const QByteArray search = "<" + tagName;
		FindResult openTagFound;
		FindResult result;
		sptr_t searchStart = start;
		const sptr_t searchEnd = end;
		const bool forward = start < end;
		do
		{
			result = findText(search.constData(), searchStart, searchEnd);
			if (result.success)
			{
				const sptr_t nextChar = charAt(result.end);
				const sptr_t style = styleAt(result.start);
				if (style != SCE_H_CDATA && !markupStyle(style))
				{
					if (nextChar == '>')
					{
						openTagFound.end = result.end;
						openTagFound.success = true;
					}
					else if (isWhitespace(nextChar))
					{
						const sptr_t closeAngle = findCloseAngle(result.end, forward ? end : start);
						if (closeAngle != -1 && charAt(closeAngle - 1) != '/')
						{
							openTagFound.end = closeAngle;
							openTagFound.success = true;
						}
					}
				}
			}
			searchStart = forward ? result.end + 1 : result.start - 1;
		} while (result.success && !openTagFound.success);
		openTagFound.start = result.start;
		return openTagFound;
	}

	FindResult findCloseTag(const QByteArray &tagName, sptr_t start, sptr_t end) const
	{
		const QByteArray search = "</" + tagName;
		FindResult closeTagFound;
		FindResult result;
		sptr_t searchStart = start;
		const sptr_t searchEnd = end;
		const bool forward = start < end;
		bool validCloseTag;
		do
		{
			validCloseTag = false;
			result = findText(search.constData(), searchStart, searchEnd);
			if (result.success)
			{
				sptr_t nextChar = charAt(result.end);
				const sptr_t style = styleAt(result.start);
				searchStart = forward ? result.end + 1 : result.start - 1;
				if (style != SCE_H_CDATA && !markupStyle(style))
				{
					if (nextChar == '>')
					{
						validCloseTag = true;
						closeTagFound.start = result.start;
						closeTagFound.end = result.end;
						closeTagFound.success = true;
					}
					else if (isWhitespace(nextChar))
					{
						sptr_t whitespacePoint = result.end;
						do
						{
							++whitespacePoint;
							nextChar = charAt(whitespacePoint);
						} while (isWhitespace(nextChar));
						if (nextChar == '>')
						{
							validCloseTag = true;
							closeTagFound.start = result.start;
							closeTagFound.end = whitespacePoint;
							closeTagFound.success = true;
						}
					}
				}
			}
		} while (result.success && !validCloseTag);
		return closeTagFound;
	}
};

using AttributeRanges = QList<QPair<sptr_t, sptr_t>>;

// getAttributesPos of the original: a small state machine over the tag body,
// accepting double- and single-quoted strings and bare values.
inline AttributeRanges attributesPos(ScintillaEditBase &view, sptr_t start, sptr_t end)
{
	AttributeRanges attributes;
	const QByteArray buf = NppEdit::textRange(view, start, end + 1);
	enum State { invalid, key, preAssign, assign, string, singleQuotString, value, valid } state = invalid;
	int startPos = -1;
	int oneMoreChar = 1;
	int i = 0;
	const int bufLen = buf.size();
	for (; i < bufLen; ++i)
	{
		switch (buf.at(i))
		{
			case ' ': case '\t': case '\n': case '\r':
				if (state == key)
					state = preAssign;
				else if (state == value)
				{
					state = valid;
					oneMoreChar = 0;
				}
				break;
			case '=':
				if (state == key || state == preAssign)
					state = assign;
				else if (state == assign || state == value)
					state = invalid;
				break;
			case '"':
				if (state == string)
				{
					state = valid;
					oneMoreChar = 1;
				}
				else if (state == key || state == preAssign || state == value)
					state = invalid;
				else if (state == assign)
					state = string;
				break;
			case '\'':
				if (state == singleQuotString)
				{
					state = valid;
					oneMoreChar = 1;
				}
				else if (state == key || state == preAssign || state == value)
					state = invalid;
				else if (state == assign)
					state = singleQuotString;
				break;
			default:
				if (state == invalid)
				{
					state = key;
					startPos = i;
				}
				else if (state == preAssign)
					state = invalid;
				else if (state == assign)
					state = value;
		}
		if (state == valid)
		{
			attributes.append({start + startPos, start + i + oneMoreChar});
			state = invalid;
		}
	}
	if (state == value)
		attributes.append({start + startPos, start + i - 1});
	return attributes;
}

inline bool matchedTagsPos(Scanner &scan, TagsPos &xmlTags)
{
	bool tagFound = false;
	const sptr_t caret = scan.view.send(SCI_GETCURRENTPOS);
	sptr_t searchStartPoint = caret;
	sptr_t style;
	FindResult openFound;

	// Search back for the previous open angle bracket, skipping the ones
	// inside attribute strings or comments.
	do
	{
		openFound = scan.findText("<", searchStartPoint, 0);
		style = scan.styleAt(openFound.start);
		searchStartPoint = openFound.start - 1;
	} while (openFound.success && scan.markupStyle(style) && searchStartPoint > 0);

	if (openFound.success && style != SCE_H_CDATA)
	{
		// Inside a tag only if no closing angle stands between it and the caret.
		FindResult closeFound;
		searchStartPoint = openFound.start;
		do
		{
			closeFound = scan.findText(">", searchStartPoint, caret);
			style = scan.styleAt(closeFound.start);
			searchStartPoint = closeFound.end;
		} while (closeFound.success && scan.markupStyle(style) && searchStartPoint <= caret);

		if (!closeFound.success)
		{
			sptr_t nextChar = scan.charAt(openFound.start + 1);
			if ('/' == nextChar)
			{
				//////////////////// CURSOR IN CLOSE TAG ////////////////////
				xmlTags.tagCloseStart = openFound.start;
				const sptr_t docLength = scan.view.send(SCI_GETLENGTH);
				const FindResult endCloseTag = scan.findText(">", caret, docLength);
				if (endCloseTag.success)
					xmlTags.tagCloseEnd = endCloseTag.end;
				sptr_t position = openFound.start + 2;
				QByteArray tagName;
				nextChar = scan.charAt(position);
				while (position < docLength && !isWhitespace(nextChar) && nextChar != '/' && nextChar != '>' && nextChar != '"' && nextChar != '\'')
				{
					tagName += static_cast<char>(nextChar);
					++position;
					nextChar = scan.charAt(position);
				}
				if (!tagName.isEmpty())
				{
					sptr_t currentEndPoint = xmlTags.tagCloseStart;
					sptr_t openTagsRemaining = 1;
					FindResult nextOpenTag;
					do
					{
						nextOpenTag = scan.findOpenTag(tagName, currentEndPoint, 0);
						if (nextOpenTag.success)
						{
							--openTagsRemaining;
							FindResult inbetweenCloseTag;
							sptr_t currentStartPosition = nextOpenTag.end;
							sptr_t closeTagsFound = 0;
							const bool forward = currentStartPosition < currentEndPoint;
							do
							{
								inbetweenCloseTag = scan.findCloseTag(tagName, currentStartPosition, currentEndPoint);
								if (inbetweenCloseTag.success)
								{
									++closeTagsFound;
									currentStartPosition = forward ? inbetweenCloseTag.end : inbetweenCloseTag.start - 1;
								}
							} while (inbetweenCloseTag.success);
							if (closeTagsFound == 0 && openTagsRemaining == 0)
							{
								xmlTags.tagOpenStart = nextOpenTag.start;
								xmlTags.tagOpenEnd = nextOpenTag.end + 1;
								xmlTags.tagNameEnd = nextOpenTag.start + tagName.size() + 1;
								tagFound = true;
							}
							else
							{
								openTagsRemaining += closeTagsFound;
								currentEndPoint = nextOpenTag.start;
							}
						}
					} while (!tagFound && openTagsRemaining > 0 && nextOpenTag.success);
				}
			}
			else
			{
				//////////////////// CURSOR IN OPEN TAG ////////////////////
				sptr_t position = openFound.start + 1;
				const sptr_t docLength = scan.view.send(SCI_GETLENGTH);
				xmlTags.tagOpenStart = openFound.start;
				QByteArray tagName;
				nextChar = scan.charAt(position);
				while (position < docLength && !isWhitespace(nextChar) && nextChar != '/' && nextChar != '>' && nextChar != '"' && nextChar != '\'')
				{
					tagName += static_cast<char>(nextChar);
					++position;
					nextChar = scan.charAt(position);
				}
				if (!tagName.isEmpty())
				{
					xmlTags.tagNameEnd = openFound.start + tagName.size() + 1;
					const sptr_t closeAnglePosition = scan.findCloseAngle(position, docLength);
					if (-1 != closeAnglePosition)
					{
						xmlTags.tagOpenEnd = closeAnglePosition + 1;
						if (scan.charAt(closeAnglePosition - 1) == '/')
						{
							// A self-closing tag highlights itself and has no close tag.
							xmlTags.tagCloseEnd = -1;
							xmlTags.tagCloseStart = -1;
							tagFound = true;
						}
						else
						{
							sptr_t currentStartPosition = xmlTags.tagOpenEnd;
							sptr_t closeTagsRemaining = 1;
							FindResult nextCloseTag;
							do
							{
								nextCloseTag = scan.findCloseTag(tagName, currentStartPosition, docLength);
								if (nextCloseTag.success)
								{
									--closeTagsRemaining;
									FindResult inbetweenOpenTag;
									sptr_t currentEndPosition = nextCloseTag.start;
									sptr_t openTagsFound = 0;
									do
									{
										inbetweenOpenTag = scan.findOpenTag(tagName, currentStartPosition, currentEndPosition);
										if (inbetweenOpenTag.success)
										{
											++openTagsFound;
											currentStartPosition = inbetweenOpenTag.end;
										}
									} while (inbetweenOpenTag.success);
									if (openTagsFound == 0 && closeTagsRemaining == 0)
									{
										xmlTags.tagCloseStart = nextCloseTag.start;
										xmlTags.tagCloseEnd = nextCloseTag.end + 1;
										tagFound = true;
									}
									else
									{
										closeTagsRemaining += openTagsFound;
										currentStartPosition = nextCloseTag.end;
									}
								}
							} while (!tagFound && closeTagsRemaining > 0 && nextCloseTag.success);
						}
					}
				}
			}
		}
	}
	return tagFound;
}

// tagMatch of the original: clear first, then refill when the caret sits in a
// tag of an html-family language. Search target and flags are restored even
// though the scans already restore themselves — the outer state is what the
// search/replace machinery observes.
inline void tagMatch(ScintillaEditBase &view, int langType, const QString &fileName, bool doHiliteAttr)
{
	clear(view);
	if (langType != langXml && langType != langHtml && langType != langPhp && langType != langAsp && langType != langJsp)
		return;

	Scanner scan{view, langType == langXml || (langType == langHtml && fileName.endsWith(QStringLiteral(".xhtml"), Qt::CaseInsensitive))};

	// Inside a php/asp/jsp code block there is no markup to match.
	if (langType == langPhp || langType == langAsp || langType == langJsp)
	{
		const QByteArray codeBegin = langType == langPhp ? "<?" : "<%";
		const QByteArray codeEnd = langType == langPhp ? "?>" : "%>";
		const sptr_t caret = 1 + view.send(SCI_GETCURRENTPOS);
		const FindResult startFound = scan.findText(codeBegin.constData(), caret, 0);
		const FindResult endFound = scan.findText(codeEnd.constData(), caret, 0);
		if (startFound.success && (!endFound.success || endFound.start <= startFound.end))
			return;
	}

	TagsPos xmlTags;
	if (!matchedTagsPos(scan, xmlTags))
		return;

	view.send(SCI_SETINDICATORCURRENT, matchIndicator, 0);
	sptr_t openTagTailLen = 2;
	if (xmlTags.tagCloseStart != -1 && xmlTags.tagCloseEnd != -1)
	{
		view.send(SCI_INDICATORFILLRANGE, xmlTags.tagCloseStart, xmlTags.tagCloseEnd - xmlTags.tagCloseStart);
		openTagTailLen = 1;
	}
	view.send(SCI_INDICATORFILLRANGE, xmlTags.tagOpenStart, xmlTags.tagNameEnd - xmlTags.tagOpenStart);
	view.send(SCI_INDICATORFILLRANGE, xmlTags.tagOpenEnd - openTagTailLen, openTagTailLen);

	if (doHiliteAttr)
	{
		const AttributeRanges attributes = attributesPos(view, xmlTags.tagNameEnd, xmlTags.tagOpenEnd - openTagTailLen);
		view.send(SCI_SETINDICATORCURRENT, attrIndicator, 0);
		for (const auto &range : attributes)
			view.send(SCI_INDICATORFILLRANGE, range.first, range.second - range.first);
	}

	// The indent-guide brace highlight of the original.
	if (view.send(SCI_GETINDENTATIONGUIDES) != SC_IV_NONE && xmlTags.tagCloseStart != -1)
	{
		const sptr_t columnAtCaret = view.send(SCI_GETCOLUMN, xmlTags.tagOpenStart);
		const sptr_t columnOpposite = view.send(SCI_GETCOLUMN, xmlTags.tagCloseStart);
		const sptr_t lineAtCaret = view.send(SCI_LINEFROMPOSITION, xmlTags.tagOpenStart);
		const sptr_t lineOpposite = view.send(SCI_LINEFROMPOSITION, xmlTags.tagCloseStart);
		if (lineAtCaret != lineOpposite)
		{
			view.send(SCI_BRACEHIGHLIGHT, xmlTags.tagOpenStart, xmlTags.tagCloseEnd - 1);
			view.send(SCI_SETHIGHLIGHTGUIDE, std::min(columnAtCaret, columnOpposite));
		}
	}
}

inline QGroupBox *preferencesGroup(QWidget *parent, QSettings &settings, const std::function<void(bool attributesOnly)> &cleared)
{
	auto *group = new QGroupBox(NppUiLanguage::dialog("Preference/Highlighting", IDC_TAGMATCHEDHILITE_STATIC), parent);
	group->setObjectName("tagMatchGroup");
	auto *layout = new QVBoxLayout(group);
	auto checkbox = [](QWidget *host, QBoxLayout *into, int id, const char *name) {
		auto *box = new QCheckBox(NppUiLanguage::dialog("Preference/Highlighting", id), host);
		box->setObjectName(name);
		into->addWidget(box);
		return box;
	};
	auto *enable = checkbox(group, layout, IDC_CHECK_ENABLTAGSMATCHHILITE, "tagMatchEnable");
	auto *attrs = checkbox(group, layout, IDC_CHECK_ENABLTAGATTRHILITE, "tagMatchAttributes");
	auto *nonHtml = checkbox(group, layout, IDC_CHECK_HIGHLITENONEHTMLZONE, "tagMatchNonHtmlZone");
	enable->setChecked(settings.value(enableKey, true).toBool());
	attrs->setChecked(settings.value(attributesKey, true).toBool());
	nonHtml->setChecked(settings.value(nonHtmlZoneKey, false).toBool());
	const auto gate = [=](bool on) {
		attrs->setEnabled(on);
		nonHtml->setEnabled(on);
	};
	gate(enable->isChecked());
	// preferenceDlg.cpp of the original: only the disabling transitions clear
	// indicators — enable clears both, the attributes toggle just its own.
	QObject::connect(enable, &QCheckBox::toggled, group, [&settings, gate, cleared](bool checked) {
		settings.setValue(enableKey, checked);
		gate(checked);
		if (!checked)
			cleared(false);
	});
	QObject::connect(attrs, &QCheckBox::toggled, group, [&settings, cleared](bool checked) {
		settings.setValue(attributesKey, checked);
		if (!checked)
			cleared(true);
	});
	QObject::connect(nonHtml, &QCheckBox::toggled, group, [&settings](bool checked) {
		settings.setValue(nonHtmlZoneKey, checked);
	});
	return group;
}
}
