#pragma once

// Port of the Auto-Insert behaviour of the original Auto-Completion page:
// AutoCompletion::insertMatchedChars with InsertedMatchedChars tracking and
// getCloseTag of PowerEditor/src/ScintillaComponent/AutoCompletion.cpp, the
// MatchedPairConf persistence of Parameters.cpp and the gate order of
// NppNotification.cpp SCN_CHARADDED (maintainIndentation first, then the
// matched pairs, then the completion update — all inside the macro guard).
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QSettings>
#include <QByteArray>

#include "ScintillaEditBase.h"
#include "autocompletion.h"

namespace NppAutoInsert
{
struct Config
{
	bool doParentheses = false;
	bool doBrackets = false;
	bool doCurlyBrackets = false;
	bool doQuotes = false;
	bool doDoubleQuotes = false;
	bool doHtmlXmlTag = false;
	// Up to three user-defined pairs, like the fixed rows of the original dialog.
	std::vector<std::pair<char, char>> userPairs;

	bool hasAny() const
	{
		return doParentheses || doBrackets || doCurlyBrackets || doQuotes || doDoubleQuotes || doHtmlXmlTag || !userPairs.empty();
	}

	static Config load(const QSettings &prefs)
	{
		Config out;
		out.doParentheses = prefs.value(QStringLiteral("AutoInsert/parentheses"), false).toBool();
		out.doBrackets = prefs.value(QStringLiteral("AutoInsert/brackets"), false).toBool();
		out.doCurlyBrackets = prefs.value(QStringLiteral("AutoInsert/curlyBrackets"), false).toBool();
		out.doQuotes = prefs.value(QStringLiteral("AutoInsert/quotes"), false).toBool();
		out.doDoubleQuotes = prefs.value(QStringLiteral("AutoInsert/doubleQuotes"), false).toBool();
		out.doHtmlXmlTag = prefs.value(QStringLiteral("AutoInsert/htmlXmlTag"), false).toBool();
		for (int i = 0; i < 3; ++i)
		{
			const QString base = QStringLiteral("AutoInsert/pair") + QString::number(i + 1);
			const QString open = prefs.value(base + QStringLiteral("/open")).toString();
			const QString close = prefs.value(base + QStringLiteral("/close")).toString();
			// Only single-byte characters below 0x80 form a pair, exactly the
			// filter of the original EN_CHANGE handler.
			if (open.size() == 1 && close.size() == 1 && open.at(0).unicode() < 0x80 && open.at(0).unicode() != 0
				&& close.at(0).unicode() < 0x80 && close.at(0).unicode() != 0)
				out.userPairs.emplace_back(static_cast<char>(open.at(0).unicode()), static_cast<char>(close.at(0).unicode()));
		}
		return out;
	}
};

// InsertedMatchedChars of the original: tracks the positions of the inserted
// opening characters of this one view, so a typed closing character can skip
// over the auto-inserted one instead of doubling it.
struct MatchedCharInserted
{
	char c = 0;
	qint64 pos = 0;
};

template <typename Editor>
class Tracker
{
public:
	bool isEmpty() const { return _items.empty(); }

	void clear() { _items.clear(); }

	void removeInvalid(Editor &editor, MatchedCharInserted mci)
	{
		if (mci.c == '\n' || mci.c == '\r')
		{
			_items.clear();
			return;
		}
		for (int i = int(_items.size()) - 1; i >= 0; --i)
		{
			const auto posToDetectLine = editor.send(SCI_LINEFROMPOSITION, mci.pos);
			const auto startPosLine = editor.send(SCI_LINEFROMPOSITION, _items[size_t(i)].pos);
			if (_items[size_t(i)].pos < mci.pos)
			{
				if (posToDetectLine != startPosLine)
					_items.erase(_items.begin() + i);
			}
			else
				_items.erase(_items.begin() + i);
		}
	}

	void add(Editor &editor, MatchedCharInserted mci)
	{
		removeInvalid(editor, mci);
		_items.push_back(mci);
	}

	// Search the innermost tracked startChar whose line carries only spaces
	// between the caret and endChar; returns the position of that endChar or -1.
	intptr_t search(Editor &editor, char startChar, char endChar, qint64 posToDetect)
	{
		if (_items.empty())
			return -1;
		const auto posToDetectLine = editor.send(SCI_LINEFROMPOSITION, posToDetect);
		for (int i = int(_items.size()) - 1; i >= 0; --i)
		{
			if (_items[size_t(i)].c != startChar)
				continue;
			if (_items[size_t(i)].pos < posToDetect)
			{
				const auto startPosLine = editor.send(SCI_LINEFROMPOSITION, _items[size_t(i)].pos);
				if (posToDetectLine == startPosLine)
				{
					const qint64 endPos = editor.send(SCI_GETLINEENDPOSITION, startPosLine);
					for (qint64 j = posToDetect; j <= endPos; ++j)
					{
						const char aChar = static_cast<char>(editor.send(SCI_GETCHARAT, j));
						if (aChar != ' ')
						{
							const bool found = aChar == endChar;
							_items.erase(_items.begin() + i);
							return found ? j : -1;
						}
					}
				}
				else
					_items.erase(_items.begin() + i);
			}
			else
				_items.erase(_items.begin() + i);
		}
		return -1;
	}

private:
	std::vector<MatchedCharInserted> _items;
};

inline constexpr int tagMaxLen = 256;

// getCloseTag of the original: scans backward for the just-closed opening tag
// and composes the matching "</tag>". Empty string when the context is not a
// plain opening tag — self-closing, closing tags, comments, processing
// instructions and the HTML void elements are all excluded upstream.
template <typename Editor>
QByteArray closeTag(Editor &editor, qint64 caretPos, bool isHTML)
{
	if (isHTML)
	{
		// Skip when the caret is inside any scripting language of the document.
		editor.send(SCI_COLOURISE, 0, caretPos);
		const auto style = editor.send(SCI_GETSTYLEAT, caretPos);
		if (style >= SCE_HJ_START)
			return {};
	}
	const char prev = static_cast<char>(editor.send(SCI_GETCHARAT, caretPos - 2));
	const char prevprev = static_cast<char>(editor.send(SCI_GETCHARAT, caretPos - 3));
	if (prevprev == '-' && prev == '-') // closing a comment "-->"
		return {};
	if (prev == '/') // self-closing "<toto/>"
		return {};

	editor.send(SCI_SETSEARCHFLAGS, SCFIND_REGEXP | SCFIND_POSIX);
	static const char tag2find[] = "<[^\\s>]*";
	editor.send(SCI_SETTARGETRANGE, caretPos, 0);
	const intptr_t targetStart = editor.sends(SCI_SEARCHINTARGET, sizeof tag2find - 1, tag2find);
	if (targetStart < 0)
		return {};
	const intptr_t targetEnd = editor.send(SCI_GETTARGETEND);
	const intptr_t foundTextLen = targetEnd - targetStart;
	if (foundTextLen < 2) // "<>" ignored
		return {};
	if (foundTextLen > tagMaxLen - 2)
		return {};
	const QByteArray tagHead = NppAutoCompletion::editorBytes(editor, targetStart, targetEnd);
	if (tagHead.size() < 2)
		return {};
	if (tagHead[1] == '/') // "</toto>" closing tag
		return {};
	if (tagHead[1] == '?') // "<?" processing instruction
		return {};
	if (tagHead.startsWith("<!--"))
		return {};
	if (isHTML)
	{
		static const char *disallowed[] = {
			"area", "base", "br", "col", "embed", "hr", "img", "input",
			"keygen", "link", "meta", "param", "source", "track", "wbr", "!doctype"
		};
		const QByteArray inner = tagHead.mid(1).toLower();
		for (const char *tag : disallowed)
			if (inner.startsWith(tag))
				return {};
	}
	QByteArray result = "</" + tagHead.mid(1) + '>';
	return result;
}

// insertMatchedChars of the original, all branches.
template <typename Editor>
void insertMatchedChars(Editor &editor, Tracker<Editor> &tracker, int character, const Config &conf, bool isHtml, bool isXml)
{
	const qint64 caretPos = editor.send(SCI_GETCURRENTPOS);
	if (character > 127)
	{
		if (!tracker.isEmpty())
			tracker.removeInvalid(editor, {'\0', caretPos - 1});
		return;
	}
	const auto ch = static_cast<char>(character);
	const char charPrev = static_cast<char>(editor.send(SCI_GETCHARAT, caretPos - 2));
	const char charNext = static_cast<char>(editor.send(SCI_GETCHARAT, caretPos));
	const bool isCharPrevBlank = charPrev == ' ' || charPrev == '\t' || charPrev == '\n' || charPrev == '\r' || charPrev == '\0';
	const qint64 docLen = editor.send(SCI_GETLENGTH);
	const bool isCharNextBlank = charNext == ' ' || charNext == '\t' || charNext == '\n' || charNext == '\r' || caretPos == docLen;
	const bool isCharNextCloseSymbol = charNext == ')' || charNext == ']' || charNext == '}';
	const bool isInSandwich = (charPrev == '(' && charNext == ')') || (charPrev == '[' && charNext == ']') || (charPrev == '{' && charNext == '}');

	const char *matchedChars = nullptr;
	QByteArray matchedBytes;

	// User defined matched pairs are checked first.
	for (const auto &pair : conf.userPairs)
	{
		if (pair.first == ch && isCharNextBlank)
		{
			const char userMatched[2] = {pair.second, '\0'};
			editor.sends(SCI_INSERTTEXT, caretPos, userMatched);
			return;
		}
	}

	switch (ch)
	{
		case '(':
			if (conf.doParentheses && (isCharNextBlank || isCharNextCloseSymbol))
			{
				matchedChars = ")";
				tracker.add(editor, {ch, caretPos - 1});
			}
			break;
		case '[':
			if (conf.doBrackets && (isCharNextBlank || isCharNextCloseSymbol))
			{
				matchedChars = "]";
				tracker.add(editor, {ch, caretPos - 1});
			}
			break;
		case '{':
			if (conf.doCurlyBrackets && (isCharNextBlank || isCharNextCloseSymbol))
			{
				matchedChars = "}";
				tracker.add(editor, {ch, caretPos - 1});
			}
			break;
		case '"':
		case '\'':
		{
			const bool enabled = ch == '"' ? conf.doDoubleQuotes : conf.doQuotes;
			if (enabled)
			{
				if (!tracker.isEmpty())
				{
					const intptr_t pos = tracker.search(editor, ch, ch, caretPos);
					if (pos != -1)
					{
						editor.send(SCI_DELETERANGE, pos, 1);
						editor.send(SCI_GOTOPOS, pos);
						return;
					}
				}
				if ((isCharPrevBlank && isCharNextBlank) || isInSandwich
					|| (charPrev == '(' && isCharNextBlank) || (isCharPrevBlank && charNext == ')')
					|| (charPrev == '[' && isCharNextBlank) || (isCharPrevBlank && charNext == ']')
					|| (charPrev == '{' && isCharNextBlank) || (isCharPrevBlank && charNext == '}'))
				{
					matchedChars = ch == '"' ? "\"" : "'";
					tracker.add(editor, {ch, caretPos - 1});
				}
			}
			break;
		}
		case '>':
			if (conf.doHtmlXmlTag && (isHtml || isXml))
			{
				matchedBytes = closeTag(editor, caretPos, isHtml);
				if (!matchedBytes.isEmpty())
					matchedChars = matchedBytes.constData();
			}
			break;
		case ')':
		case ']':
		case '}':
		{
			if (!tracker.isEmpty())
			{
				char startChar;
				if (ch == ')')
				{
					if (!conf.doParentheses)
						return;
					startChar = '(';
				}
				else if (ch == ']')
				{
					if (!conf.doBrackets)
						return;
					startChar = '[';
				}
				else
				{
					if (!conf.doCurlyBrackets)
						return;
					startChar = '{';
				}
				const intptr_t pos = tracker.search(editor, startChar, ch, caretPos);
				if (pos != -1)
				{
					editor.send(SCI_DELETERANGE, pos, 1);
					editor.send(SCI_GOTOPOS, pos);
				}
				return;
			}
			break;
		}
		default:
			if (!tracker.isEmpty())
				tracker.removeInvalid(editor, {ch, caretPos - 1});
	}
	if (matchedChars)
		editor.sends(SCI_INSERTTEXT, caretPos, matchedChars);
}
}
