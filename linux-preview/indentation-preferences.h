#pragma once

// Indentation settings and the maintainIndentation typing behavior of the
// original (Parameters.h NppGUI defaults, langs.model.xml tabSettings,
// ScintillaEditView::setTabSettings/setLineIndent and
// Notepad_plus::maintainIndentation with all its branches). Factory defaults
// exactly as the original: indent size 4, hard Tab characters, no Backspace
// unindent, Auto-indent Advanced. Per-language values layer over the global
// ones: an explicit user choice wins, then the langs.model.xml tabSettings
// bitmask baked into the language definitions, then the global values.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QSettings>
#include <QString>

#include "languages.h"

namespace NppIndentation
{
enum class AutoIndent { None = 0, Basic = 1, Advanced = 2 };

inline constexpr char tabSizeKey[] = "Indentation/tabSize";
inline constexpr char replaceBySpaceKey[] = "Indentation/replaceBySpace";
inline constexpr char backspaceUnindentKey[] = "Indentation/backspaceUnindent";
inline constexpr char autoIndentKey[] = "Indentation/autoIndent";

inline QString langLeaf(int command, const char *leaf)
{
	return QStringLiteral("Indentation/lang/") + Languages::internalName(command) + QLatin1Char('/') + QLatin1String(leaf);
}

inline constexpr char leafUseDefault[] = "useDefault";
inline constexpr char leafSize[] = "size";
inline constexpr char leafReplaceBySpace[] = "replaceBySpace";
inline constexpr char leafBackspaceUnindent[] = "backspaceUnindent";

struct Effective
{
	int tabSize = 4;
	bool useTabs = true;
	bool backspaceUnindent = false;
};

inline Effective global(const QSettings &prefs)
{
	Effective out;
	out.tabSize = std::clamp(prefs.value(QLatin1String(tabSizeKey), 4).toInt(), 1, 127);
	out.useTabs = !prefs.value(QLatin1String(replaceBySpaceKey), false).toBool();
	out.backspaceUnindent = prefs.value(QLatin1String(backspaceUnindentKey), false).toBool();
	return out;
}

// The model layer: true when langs.model.xml itself pins explicit indentation
// for the language (python and yaml ship 132 = 4 spaces upstream).
inline bool modelSettings(int command, int &encoded)
{
	if (const auto *def = Languages::Detail::definition(command); def && def->modelTabSettings != -1 && (def->modelTabSettings & 0x7F))
	{
		encoded = def->modelTabSettings;
		return true;
	}
	return false;
}

// True when the user touched this language's row at all — the useDefault flag
// is written either way, so its presence is the user-layer marker.
inline bool hasUserLayer(const QSettings &prefs, int command)
{
	return prefs.contains(langLeaf(command, leafUseDefault));
}

inline Effective resolve(const QSettings &prefs, int command)
{
	const Effective base = global(prefs);
	const auto *def = Languages::Detail::definition(command);
	if (!def || !def->name || !*def->name)
		return base;
	if (hasUserLayer(prefs, command))
	{
		if (prefs.value(langLeaf(command, leafUseDefault), true).toBool())
			return base;
		Effective out;
		out.tabSize = std::clamp(prefs.value(langLeaf(command, leafSize), base.tabSize).toInt(), 1, 127);
		out.useTabs = !prefs.value(langLeaf(command, leafReplaceBySpace), !base.useTabs).toBool();
		out.backspaceUnindent = prefs.value(langLeaf(command, leafBackspaceUnindent), base.backspaceUnindent).toBool();
		return out;
	}
	int encoded = 0;
	if (modelSettings(command, encoded))
	{
		Effective out;
		out.tabSize = encoded & 0x7F;
		out.useTabs = !(encoded & 0x80);
		out.backspaceUnindent = false;
		return out;
	}
	return base;
}

inline AutoIndent autoIndent(const QSettings &prefs)
{
	return static_cast<AutoIndent>(std::clamp(prefs.value(QLatin1String(autoIndentKey), static_cast<int>(AutoIndent::Advanced)).toInt(), 0, 2));
}

inline int indentClass(int command)
{
	if (const auto *def = Languages::Detail::definition(command))
		return def->indentClass;
	return 0;
}

template <typename Editor>
void apply(Editor &editor, const Effective &settings)
{
	editor.send(SCI_SETTABWIDTH, settings.tabSize);
	editor.send(SCI_SETUSETABS, settings.useTabs ? 1 : 0);
	editor.send(SCI_SETBACKSPACEUNINDENTS, settings.backspaceUnindent ? 1 : 0);
}

template <typename Editor>
void apply(Editor &editor, int command, const QSettings &prefs)
{
	apply(editor, resolve(prefs, command));
}

// --- maintainIndentation -------------------------------------------------

template <typename Editor>
intptr_t lineLength(Editor &editor, intptr_t line)
{
	return editor.send(SCI_GETLINEENDPOSITION, line) - editor.send(SCI_POSITIONFROMLINE, line);
}

template <typename Editor>
intptr_t lineIndent(Editor &editor, intptr_t line)
{
	return editor.send(SCI_GETLINEINDENTATION, line);
}

// ScintillaEditView::setLineIndent of the original, including the selection
// adjustment for one selection and the per-selection loop in multi-selection.
template <typename Editor>
void setLineIndent(Editor &editor, intptr_t line, intptr_t indent)
{
	const auto selections = editor.send(SCI_GETSELECTIONS);
	if (selections == 1)
	{
		const auto anchor = editor.send(SCI_GETANCHOR);
		const auto caret = editor.send(SCI_GETCURRENTPOS);
		int64_t cpMin = std::min(anchor, caret), cpMax = std::max(anchor, caret);
		const int64_t posBefore = editor.send(SCI_GETLINEINDENTPOSITION, line);
		editor.send(SCI_SETLINEINDENTATION, line, indent);
		const int64_t posAfter = editor.send(SCI_GETLINEINDENTPOSITION, line);
		const int64_t diff = posAfter - posBefore;
		if (diff > 0)
		{
			if (cpMin >= posBefore)
				cpMin += diff;
			if (cpMax >= posBefore)
				cpMax += diff;
		}
		else if (diff < 0)
		{
			if (cpMin >= posAfter)
				cpMin = cpMin >= posBefore ? cpMin + diff : posAfter;
			if (cpMax >= posAfter)
				cpMax = cpMax >= posBefore ? cpMax + diff : posAfter;
		}
		editor.send(SCI_SETSEL, cpMin, cpMax);
		return;
	}
	editor.send(SCI_BEGINUNDOACTION);
	for (intptr_t i = 0; i < selections; ++i)
	{
		int64_t posStart = editor.send(SCI_GETSELECTIONNSTART, i);
		int64_t posEnd = editor.send(SCI_GETSELECTIONNEND, i);
		const auto l = editor.send(SCI_LINEFROMPOSITION, posStart);
		const int64_t posBefore = editor.send(SCI_GETLINEINDENTPOSITION, l);
		editor.send(SCI_SETLINEINDENTATION, l, indent);
		const int64_t posAfter = editor.send(SCI_GETLINEINDENTPOSITION, l);
		const int64_t diff = posAfter - posBefore;
		if (diff > 0)
		{
			if (posStart >= posBefore)
				posStart += diff;
			if (posEnd >= posBefore)
				posEnd += diff;
		}
		else if (diff < 0)
		{
			if (posStart >= posAfter)
				posStart = posStart >= posBefore ? posStart + diff : posAfter;
			if (posEnd >= posAfter)
				posEnd = posEnd >= posBefore ? posEnd + diff : posAfter;
		}
		editor.send(SCI_SETSELECTIONNSTART, i, posStart);
		editor.send(SCI_SETSELECTIONNEND, i, posEnd);
	}
	editor.send(SCI_ENDUNDOACTION);
}

// isConditionExprLine of the original: a line ending in if/else/for/while
// with the parenthesised condition, or a bare trailing else.
template <typename Editor>
bool isConditionExprLine(Editor &editor, intptr_t line)
{
	if (line < 0 || line >= editor.send(SCI_GETLINECOUNT))
		return false;
	const auto startPos = editor.send(SCI_POSITIONFROMLINE, line);
	const auto endPos = editor.send(SCI_GETLINEENDPOSITION, line);
	editor.send(SCI_SETSEARCHFLAGS, SCFIND_REGEXP | SCFIND_POSIX);
	editor.send(SCI_SETTARGETRANGE, startPos, endPos);
	static const char expr[] = "((else[ \t]+)?if|for|while)[ \t]*[(].*[)][ \t]*|else[ \t]*";
	if (editor.sends(SCI_SEARCHINTARGET, sizeof expr - 1, expr) >= 0)
		return editor.send(SCI_GETTARGETEND) == endPos;
	return false;
}

template <typename Editor>
intptr_t findMatchedBracePos(Editor &editor, intptr_t startPos, intptr_t endPos, char targetSymbol, char matchedSymbol)
{
	if (startPos == endPos)
		return -1;
	if (startPos > endPos) // backward
	{
		int balance = 0;
		for (intptr_t i = startPos; i >= endPos; --i)
		{
			const char aChar = static_cast<char>(editor.send(SCI_GETCHARAT, i));
			if (aChar == targetSymbol)
			{
				if (balance == 0)
					return i;
				--balance;
			}
			else if (aChar == matchedSymbol)
				++balance;
		}
	}
	return -1;
}

// Copy the indentation of the nearest non-empty line above — the shared core
// of the basic mode and of every non-specialised language in advanced mode.
template <typename Editor>
void basicNewlineIndent(Editor &editor, intptr_t curLine, intptr_t prevLine)
{
	while (prevLine >= 0 && lineLength(editor, prevLine) == 0)
		--prevLine;
	intptr_t amount = 0;
	if (prevLine >= 0)
		amount = lineIndent(editor, prevLine);
	if (amount > 0)
		setLineIndent(editor, curLine, amount);
}

// Notepad_plus::maintainIndentation, all branches. indentClass is the baked
// language class: 1 C-like, 2 Python, 0 everything else (basic fallback even
// in advanced mode, exactly like the unlisted languages of the original).
template <typename Editor>
void maintainIndentation(Editor &editor, int indentClass, AutoIndent mode, wchar_t ch)
{
	if (mode == AutoIndent::None)
		return;
	const intptr_t eolMode = editor.send(SCI_GETEOLMODE);
	const intptr_t curLine = editor.send(SCI_LINEFROMPOSITION, editor.send(SCI_GETCURRENTPOS));
	intptr_t prevLine = curLine - 1;
	intptr_t indentPrev = 0;
	const intptr_t tabWidth = editor.send(SCI_GETTABWIDTH);
	const bool isNewline = ((eolMode == SC_EOL_CRLF || eolMode == SC_EOL_LF) && ch == '\n') || (eolMode == SC_EOL_CR && ch == '\r');

	// Do not alter indentation if we were at the beginning of the line and we pressed Enter.
	if (isNewline && prevLine >= 0 && lineLength(editor, prevLine) == 0)
		return;

	if (mode == AutoIndent::Basic)
	{
		if (isNewline)
			basicNewlineIndent(editor, curLine, prevLine);
		return;
	}

	// Advanced.
	if (indentClass == 1 || indentClass == 3)
	{
		if (isNewline)
		{
			while (prevLine >= 0 && lineLength(editor, prevLine) == 0)
				--prevLine;
			if (prevLine >= 0)
				indentPrev = lineIndent(editor, prevLine);
			const auto prevPos = editor.send(SCI_GETCURRENTPOS) - (eolMode == SC_EOL_CRLF ? 3 : 2);
			const auto prevChar = static_cast<unsigned char>(editor.send(SCI_GETCHARAT, prevPos));
			const auto curPos = editor.send(SCI_GETCURRENTPOS);
			const auto nextChar = static_cast<unsigned char>(editor.send(SCI_GETCHARAT, curPos));
			if (prevChar == '{')
			{
				if (nextChar == '}')
				{
					const char *eolChars = eolMode == SC_EOL_CRLF ? "\r\n" : eolMode == SC_EOL_LF ? "\n" : "\r";
					editor.sends(SCI_INSERTTEXT, editor.send(SCI_GETCURRENTPOS), eolChars);
					setLineIndent(editor, curLine + 1, indentPrev);
				}
				setLineIndent(editor, curLine, indentPrev + tabWidth);
			}
			else if (nextChar == '{')
			{
				setLineIndent(editor, curLine, indentPrev);
			}
			// These languages do not support single line control structures without braces.
			else if (indentClass == 3)
			{
				setLineIndent(editor, curLine, indentPrev);
			}
			else if (isConditionExprLine(editor, prevLine))
			{
				setLineIndent(editor, curLine, indentPrev + tabWidth);
			}
			else
			{
				if (indentPrev > 0)
				{
					if (prevLine > 0 && isConditionExprLine(editor, prevLine - 1))
						setLineIndent(editor, curLine, indentPrev - tabWidth);
					else
						setLineIndent(editor, curLine, indentPrev);
				}
			}
		}
		else if (ch == '{')
		{
			// If no character in front of {, align with the previous line's indentation.
			const auto startPos = editor.send(SCI_POSITIONFROMLINE, curLine);
			const auto endPos = editor.send(SCI_GETCURRENTPOS);
			for (intptr_t i = endPos - 2; i > 0 && i >= startPos; --i)
			{
				const auto aChar = static_cast<unsigned char>(editor.send(SCI_GETCHARAT, i));
				if (aChar != ' ' && aChar != '\t')
					return;
			}
			while (prevLine >= 0 && lineLength(editor, prevLine) == 0)
				--prevLine;
			if (prevLine >= 0)
			{
				indentPrev = lineIndent(editor, prevLine);
				const auto startPos2 = editor.send(SCI_POSITIONFROMLINE, prevLine);
				const auto endPos2 = editor.send(SCI_GETLINEENDPOSITION, prevLine);
				editor.send(SCI_SETSEARCHFLAGS, SCFIND_REGEXP | SCFIND_POSIX);
				editor.send(SCI_SETTARGETRANGE, startPos2, endPos2);
				static const char braceExpr[] = "[ \t]*\\{.*";
				if (editor.sends(SCI_SEARCHINTARGET, sizeof braceExpr - 1, braceExpr) >= 0)
					if (editor.send(SCI_GETTARGETEND) == endPos2)
						indentPrev += tabWidth;
			}
			setLineIndent(editor, curLine, indentPrev);
		}
		else if (ch == '}')
		{
			// Look backward for the pair {.
			intptr_t startPos = editor.send(SCI_GETCURRENTPOS);
			if (startPos != 0)
				startPos -= 1;
			const intptr_t found = findMatchedBracePos(editor, startPos - 1, 0, '{', '}');
			if (found == -1)
				return;
			const intptr_t matchedLine = editor.send(SCI_LINEFROMPOSITION, found);
			if (matchedLine == curLine)
				return;
			indentPrev = lineIndent(editor, matchedLine);
			setLineIndent(editor, curLine, indentPrev);
		}
		return;
	}
	if (indentClass == 2) // Python
	{
		if (isNewline)
		{
			while (prevLine >= 0 && lineLength(editor, prevLine) == 0)
				--prevLine;
			if (prevLine >= 0)
				indentPrev = lineIndent(editor, prevLine);
			editor.send(SCI_SETSEARCHFLAGS, SCFIND_REGEXP | SCFIND_POSIX);
			const auto startPos = editor.send(SCI_POSITIONFROMLINE, prevLine);
			const auto endPos = editor.send(SCI_GETLINEENDPOSITION, prevLine);
			// The original reads an already-painted line; typing faster than
			// the paint cycle (or an unpainted offscreen view) must see the
			// same styles, so style the line before reading them.
			editor.send(SCI_COLOURISE, startPos, endPos);
			editor.send(SCI_SETTARGETRANGE, startPos, endPos);
			// Colon optionally followed by only whitespace and/or start-of-comment.
			static const char colonExpr[] = ":[ \t]*(#|$)";
			const auto posColon = editor.sends(SCI_SEARCHINTARGET, sizeof colonExpr - 1, colonExpr);
			if (posColon >= 0 && editor.send(SCI_GETSTYLEAT, posColon) == SCE_P_OPERATOR)
				setLineIndent(editor, curLine, indentPrev + tabWidth);
			else if (indentPrev > 0)
				setLineIndent(editor, curLine, indentPrev);
		}
		return;
	}
	// Every other language: basic behavior inside advanced mode.
	if (isNewline)
		basicNewlineIndent(editor, curLine, prevLine);
}
}
