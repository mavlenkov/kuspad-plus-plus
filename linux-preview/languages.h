#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <numeric>

#include <QByteArray>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QPalette>
#include <QString>
#include <QStringList>

#include "ScintillaEditBase.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "SciLexer.h"
#include "../PowerEditor/src/menuCmdID.h"
#include "user-defined-languages.h"
#include "style-theme.h"

#include "port-languages.h"
#include "ui-language.h"
#include "bsl-lexer.h"

namespace Languages
{
namespace Detail
{
template <typename T> struct Rows
{
	const T *first;
	const T *last;
	const T *begin() const { return first; }
	const T *end() const { return last; }
};

struct Range
{
	int start;
	int count;
	template <typename T> Rows<T> in(const T *table) const { return {table + start, table + start + count}; }
};

struct Style { int id, foreground, background, fontStyle; };
struct LanguageGroups { const char *language, *names; };
struct WordList { int slot; const char *words, *styleLanguage, *keywordClass, *modelUserWords; };
struct Substyle { int base, first, count; };
struct Property { const char *name, *value; };
struct Detection { const char *pattern; int command; };

struct Definition
{
	int command, langType;
	const char *label, *name, *description, *lexer, *extensions, *wordChars;
	const char *commentLine, *commentStart, *commentEnd;
	// langs.model.xml tabSettings bitmask (0x80 replace-by-space, 0x7F size,
	// negative when the model leaves the language on the global default) and
	// the maintainIndentation language class: 0 basic fallback, 1 C-like, 2 Python, 3 C-like without braceless control structures.
	int modelTabSettings, indentClass;
	Range lightStyles, darkStyles, keywords, substyles, settings, eol;
};

#include "language-data.inc"

inline const Definition *definition(int command)
{
	for (const auto &language : definitions)
		if (language.command == command)
			return &language;
	return nullptr;
}

inline QStringList styleGroups(const Definition &language)
{
	for (const auto &row : languageGroups)
		if (!std::strcmp(row.language, language.name))
			return QString::fromLatin1(row.names).split(QLatin1Char(' '), Qt::SkipEmptyParts);
	return {QString::fromLatin1(language.name)};
}

inline const QHash<QString, int> &extensions()
{
	static const auto index = [] {
		QHash<QString, int> result;
		for (const auto &language : definitions)
		{
			for (const auto &extension : QString::fromLatin1(language.extensions).split(' ', Qt::SkipEmptyParts))
				result.insert(extension.toLower(), language.command);
		}
		return result;
	}();
	return index;
}

inline void setStyle(ScintillaEditBase &editor, int id, int fg, int bg, int font)
{
	if (fg >= 0)
		editor.send(SCI_STYLESETFORE, id, fg);
	if (bg >= 0)
		editor.send(SCI_STYLESETBACK, id, bg);
	editor.send(SCI_STYLESETBOLD, id, font & 1);
	editor.send(SCI_STYLESETITALIC, id, (font & 2) != 0);
	editor.send(SCI_STYLESETUNDERLINE, id, (font & 4) != 0);
}

inline void setThemeStyle(ScintillaEditBase &editor, int id, const NppStyleTheme::XmlStyle &style)
{
	// setSpecialStyle of the original: colorStyle decides whether a colour is
	// sent at all; the raw -1 sentinel is intentionally not hidden here.
	if (style.colorStyle & 1)
		editor.send(SCI_STYLESETFORE, id, style.foreground);
	if (style.colorStyle & 2)
		editor.send(SCI_STYLESETBACK, id, style.background);
	if (!style.fontName.isEmpty())
	{
		const auto encoded = NppStyleTheme::scintillaFontName(style.fontName);
		editor.send(SCI_STYLESETFONT, id, reinterpret_cast<sptr_t>(encoded.constData()));
	}
	if (style.fontSize > 0)
		editor.send(SCI_STYLESETSIZE, id, style.fontSize);
	// Upstream gates on fontStyle != STYLE_NOT_USED rather than non-negative:
	// the global-override merge can produce other negative values when it
	// clears bits of a styleless row, and those must still be written.
	if (style.fontStyle != -1)
	{
		editor.send(SCI_STYLESETBOLD, id, (style.fontStyle & NppStyleTheme::fontBold) != 0);
		editor.send(SCI_STYLESETITALIC, id, (style.fontStyle & NppStyleTheme::fontItalic) != 0);
		editor.send(SCI_STYLESETUNDERLINE, id, (style.fontStyle & NppStyleTheme::fontUnderline) != 0);
	}
}
}

inline QString nameOf(int command)
{
	if (const auto *found = Detail::definition(command))
		return QString::fromLatin1(found->name);
	return {};
}

inline const QList<int> &commands()
{
	static const auto list = [] {
		QList<int> result;
		for (const auto &language : Detail::definitions)
			result.append(language.command);
		return result;
	}();
	return list;
}

inline int fromLangType(int type)
{
	for (const auto &entry : Detail::definitions)
		if (entry.langType == type)
			return entry.command;
	return IDM_LANG_TEXT;
}

inline int langType(int command)
{
	if (NppUdl::isCommand(command))
		return NppUdl::langTypeUser;
	const auto *entry = Detail::definition(command);
	return entry ? entry->langType : 0;
}

// The xml base name of the language exactly as the first field of the
// original _langNameInfoArray: functionList/<name>.xml resolves through it.
inline QString nameForLangType(int type)
{
	for (const auto &entry : Detail::definitions)
		if (entry.langType == type)
			return QString::fromLatin1(entry.name);
	return {};
}

inline QString defaultExtension(int command)
{
	if (NppUdl::isCommand(command))
	{
		if (const auto *def = NppUdl::Store::instance().at(command - IDM_LANG_USER - 1))
			return def->extensions.section(u' ', 0, 0, QString::SectionSkipEmpty);
		return {};
	}
	const auto *entry = Detail::definition(command);
	return entry ? QString::fromLatin1(entry->extensions).section(' ', 0, 0, QString::SectionSkipEmpty) : QString();
}

inline QString fileFilters(int command)
{
	const auto *entry = Detail::definition(command);
	QStringList patterns;
	if (entry)
		for (const auto &extension : QString::fromLatin1(entry->extensions).split(' ', Qt::SkipEmptyParts))
			patterns.append("*." + extension);
	return patterns.isEmpty() ? QStringLiteral("*.*") : patterns.join(' ');
}

inline QString label(int command)
{
	if (command == IDM_LANG_USER)
		// getLangFromMenu of the original writes the visible localized menu
		// caption of the generic item into the session, not a fixed string.
		return NppUiLanguage::commandCaption(IDM_LANG_USER);
	if (NppUdl::isCommand(command))
		return NppUdl::Store::instance().nameForCommand(command);
	const auto *language = Detail::definition(command);
	return language ? QString::fromUtf8(language->label) : QString();
}

inline QString internalName(int command)
{
	if (NppUdl::isCommand(command))
		return QStringLiteral("udf");
	const auto *language = Detail::definition(command);
	return language ? QString::fromUtf8(language->name) : QString();
}

// The live-menu comparison of getLangFromMenuName (Notepad_plus.cpp:7373-7392):
// the captions of the CURRENT interface language in id order, built-ins first.
// lstrcmp there is case-sensitive, and so is this walk.
inline int currentMenuCommand(const QString &name)
{
	for (const int command : commands())
		if (NppUiLanguage::commandCaption(command) == name)
			return command;
	return 0;
}

inline int fromSessionName(const QString &name)
{
	// 255987b08 of the original: the user-language loop of getLangFromMenuName
	// moved BEFORE the built-in loop — an exactly cased named user language
	// wins every comparison now, including the captions of the current menu
	// and even the generic item, exactly like a UDL extension wins over a
	// stock extension. The port's compatibility additions stay strictly after
	// the original walk: (1) the generic caption of the running localization
	// denotes no restorable language (NppIO.cpp:2586 — the unnamed definition
	// is dialog state) whenever no user language literally carries it;
	// (2) the captions of the CURRENT menu decide between built-ins;
	// (3) the cross-localization fallback table is mere compatibility for
	// sessions written under another interface language and must never
	// hijack a named user language that is still present. Case sensitivity
	// follows lstrcmp of the original at every step.
	if (const int udl = NppUdl::Store::instance().commandForName(name, Qt::CaseSensitive))
		return udl;
	if (name == NppUiLanguage::commandCaption(IDM_LANG_USER))
		return IDM_LANG_TEXT;
	if (const int current = currentMenuCommand(name))
		return current;
	const auto utf8 = name.toUtf8();
	for (const auto &entry : Detail::sessionNames)
		if (utf8 == entry.pattern)
			return entry.command;
	return 0;
}

inline QString description(int command)
{
	if (command == IDM_LANG_USER)
		// _langNameInfoArray[L_USER]._longName of the original — English-only
		// there by construction, exactly like every other row of the array.
		return QStringLiteral("User Defined language file");
	if (NppUdl::isCommand(command))
		return NppUdl::Store::instance().nameForCommand(command);
	const auto *language = Detail::definition(command);
	return language ? QString::fromUtf8(language->description) : QString();
}

inline QStringList fileDialogFilters()
{
	QStringList filters{QCoreApplication::translate("QFileDialog", "All Files (*)")};
	for (const auto &language : Detail::definitions)
	{
		auto extensions = QString::fromLatin1(language.extensions).split(' ', Qt::SkipEmptyParts);
		if (extensions.isEmpty())
			continue;
		for (auto &ext : extensions)
			ext.prepend("*.");
		filters.append(QString::fromUtf8(language.description) + " (" + extensions.join(' ') + ')');
	}
	return filters;
}

inline int detect(const QString &path, const QByteArray &firstLine = {})
{
	const QString name = QFileInfo(path).fileName().toLower();
	const auto dot = name.lastIndexOf('.');
	if (dot >= 0)
	{
		if (const QString udl = NppUdl::Store::instance().detect(path); !udl.isEmpty())
			return NppUdl::Store::instance().commandForName(udl);
		const QString extension = name.mid(dot + 1);
		// getLangFromExt of the original: the user extension lists of the
		// active stylers XML are consulted BEFORE every default association,
		// so a user binding wins even over a stock extension of another
		// language — and an unknown lexer name still claims the extension,
		// returning plain text like getLangIDFromStr instead of falling
		// through.
		// getLangFromExt of the original: the user lists claim the extension
		// BEFORE every stock association. A known lexer name returns its
		// language at once; an unknown one yields L_TEXT there — the stock
		// extension table is skipped — but detection continues below exactly
		// like any other plain-text candidate: exact file names and the
		// first-line/shebang refinement of Buffer.cpp still apply.
		bool claimedByUnknownLexer = false;
		const QString userLexer = NppStyleTheme::Store::instance().lexerForUserExt(extension);
		if (!userLexer.isEmpty())
		{
			claimedByUnknownLexer = true;
			for (const auto &language : Detail::definitions)
				if (userLexer == QLatin1String(language.name))
					return language.command;
		}
		if (!claimedByUnknownLexer)
		{
			const auto command = Detail::extensions().value(extension, IDM_LANG_TEXT);
			if (command != IDM_LANG_TEXT)
				return command;
		}
	}
	for (const auto &rule : Detail::fileNames)
		if (name == QLatin1String(rule.pattern))
			return rule.command;

	if (firstLine.size() <= 3)
		return IDM_LANG_TEXT;
	qsizetype start = firstLine.startsWith("\xEF\xBB\xBF") ? 3 : 0;
	while (start < firstLine.size() && QByteArray(" \t\r\n").contains(firstLine[start]))
		++start;
	QByteArray line = firstLine.mid(start, 40);
	const auto cr = line.indexOf('\r');
	if (cr >= 0)
		line.truncate(cr);
	const auto lf = line.indexOf('\n');
	if (lf >= 0)
		line.truncate(lf);
	if (line.startsWith("#!"))
	{
		for (const auto &rule : Detail::interpreters)
			if (line.contains(rule.pattern))
				return rule.command;
	}
	else
	{
		for (const auto &rule : Detail::prefixes)
			if (line.startsWith(rule.pattern))
				return rule.command;
	}
	return IDM_LANG_TEXT;
}

inline bool apply(ScintillaEditBase &editor, int command, bool sharedLexer = false)
{
	using namespace Detail;
	if (command == IDM_LANG_USER)
		// ScintillaEditView.cpp:1884 of the original: L_USER without a
		// userDefineLangName configures the user lexer from the dialog's live
		// unnamed definition — never from a stored file.
		return NppUdl::applyDefinition(editor, NppUdl::scratch(), sharedLexer);
	if (NppUdl::isCommand(command))
		return NppUdl::apply(editor, NppUdl::Store::instance().nameForCommand(command), sharedLexer);
	const auto *lang = definition(command);
	if (!lang)
		return false;
	if (!sharedLexer)
	{
		// The port-added BSL language is not a Lexilla module: its lexer is
		// constructed inside the bridge. Everything else keeps the exact
		// upstream factory path.
		auto *lexer = !std::strcmp(lang->lexer, "bsl") ? static_cast<Scintilla::ILexer5 *>(NppBsl::createLexer()) : CreateLexer(lang->lexer);
		if (!lexer)
			return false;
		editor.send(SCI_SETILEXER, 0, reinterpret_cast<intptr_t>(lexer));
		for (const auto &item : lang->settings.in(properties))
			editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>(item.name), item.value);
	}

	if (!sharedLexer)
	{
		// SCI_SETCHARSDEFAULT/SCI_SETWORDCHARS are per-DOCUMENT operations of
		// this Scintilla: a shared-lexer consumer — the document map, the peek
		// snapshot, a clone — must never rewrite the char classes of the user's
		// document, custom word characters included. The non-shared owner of
		// the document is the only writer, exactly like the original where only
		// the working view ever applies its language.
		editor.send(SCI_SETCHARSDEFAULT);
		if (*lang->wordChars)
			editor.sends(SCI_SETWORDCHARS, 0, lang->wordChars);
	}

	std::array<int, STYLE_MAX + 1> styleIds;
	std::iota(styleIds.begin(), styleIds.end(), 0);
	for (const auto &group : lang->substyles.in(groups))
	{
		const auto actual = sharedLexer ? editor.send(SCI_GETSUBSTYLESSTART, group.base) :
			editor.send(SCI_ALLOCATESUBSTYLES, group.base, group.count);
		if (actual >= 0)
			for (int i = 0; i < group.count; ++i)
				styleIds[group.first + i] = static_cast<int>(actual) + i;
	}
	if (!sharedLexer)
	{
		for (const auto &list : lang->keywords.in(wordLists))
		{
			// concatToBuildKeywordList of the original prepends user keywords
			// from the active stylers XML to the immutable langs.xml list. With
			// the compile-time fallback the reference user rows are those of
			// stylers.model.xml; with any XML theme only that theme contributes.
			QByteArray userWords;
			if (NppStyleTheme::Store::instance().active.valid)
			{
				const int keywordClass = NppStyleTheme::keywordClassIndex(QString::fromLatin1(list.keywordClass));
				if (keywordClass >= 0)
					userWords = NppStyleTheme::Store::instance().lexerKeywords(QString::fromLatin1(list.styleLanguage), keywordClass).toUtf8();
			}
			else if (list.modelUserWords)
				userWords = list.modelUserWords;
			QByteArray words;
			if (!userWords.isEmpty())
			{
				words += userWords;
				words += ' ';
			}
			if (list.words)
				words += list.words;
			if (list.slot >= 128)
				editor.sends(SCI_SETIDENTIFIERS, styleIds[list.slot], words.constData());
			else
				editor.sends(SCI_SETKEYWORDS, list.slot, words.constData());
		}
	}

	const bool dark = editor.palette().color(QPalette::Base).lightness() < 128;
	const auto &base = baseColours[dark];
	NppStyleTheme::XmlStyle baseStyle;
	baseStyle.foreground = base[0];
	baseStyle.background = base[1];
	baseStyle.fontStyle = 0;
	baseStyle = NppStyleTheme::globalDefault(baseStyle);
	// defineDocType deliberately overrides transparency of STYLE_DEFAULT.
	baseStyle.colorStyle = 3;
	// ScintillaEditView::setStyle: the global override flags merge into EVERY
	// style of the pass, including the default one — read once per pass.
	const auto overrideFlags = NppStyleTheme::globalOverrideFlags();
	NppStyleTheme::mergeGlobalOverride(baseStyle, STYLE_DEFAULT, overrideFlags);
	setThemeStyle(editor, STYLE_DEFAULT, baseStyle);
	if (NppStyleTheme::Store::instance().active.valid)
	{
		// In XML themes an absent lexer attribute inherits STYLE_DEFAULT.
		// Scintilla implements exactly that inheritance through STYLE_CLEARALL.
		editor.send(SCI_STYLECLEARALL);
	}
	else
	{
		// The compile-time fallback intentionally keeps the view's predefined
		// styles (line numbers, brace matching and call tips), as before themes.
		for (int id = 0; id <= STYLE_MAX; ++id)
			if (id < STYLE_DEFAULT || id > STYLE_LASTPREDEFINED)
				setStyle(editor, id, base[0], base[1], 0);
	}
	for (int id = 0; id <= STYLE_MAX; ++id)
		if (id < STYLE_DEFAULT || id > STYLE_LASTPREDEFINED)
			editor.send(SCI_STYLESETEOLFILLED, id, false);
	const auto lexerGroups = styleGroups(*lang);
	// Port extension support (stage 74 rework): every upstream XML theme
	// predates the port-only languages such as 1C/BSL and therefore carries no
	// lexer rows for them at all. Strict upstream inheritance — an absent lexer
	// row falling through to Default Style after STYLE_CLEARALL — would render
	// such a language completely colourless, so when the active theme does not
	// know the lexer AT ALL the compile-time fallback rows are applied instead.
	// Languages the theme knows even partially keep the exact upstream
	// per-row inheritance, so nothing changes for any upstream language.
	bool themeKnowsLanguage = false;
	if (NppStyleTheme::Store::instance().active.valid)
		for (const auto &group : lexerGroups)
		{
			const auto found = NppStyleTheme::Store::instance().active.lexers.constFind(group);
			if (found != NppStyleTheme::Store::instance().active.lexers.constEnd() && !found.value().isEmpty())
			{
				themeKnowsLanguage = true;
				break;
			}
		}
	// The fallback rows exist in a light and a dark variant; the variant must
	// follow the background the editor will ACTUALLY show. With no XML theme
	// that is the palette-derived base colour, with a theme it is the theme's
	// own Default Style background — a dark XML under a light desktop palette
	// must still pick the dark rows and vice versa. Colours are stored as
	// Windows COLORREF (red in the low byte), matching rgb() of style-theme.h.
	const int effectiveBackground = baseStyle.background >= 0 ? baseStyle.background : base[1];
	const int lumRed = effectiveBackground & 0xff, lumGreen = (effectiveBackground >> 8) & 0xff, lumBlue = (effectiveBackground >> 16) & 0xff;
	const bool fallbackDark = (lumRed * 299 + lumGreen * 587 + lumBlue * 114) / 1000 < 128;
	for (const auto &style : (fallbackDark ? lang->darkStyles : lang->lightStyles).in(styles))
	{
		NppStyleTheme::XmlStyle fallback;
		fallback.foreground = style.foreground;
		fallback.background = style.background;
		fallback.fontStyle = style.fontStyle;
		// A -1 background means "inherit Default Style", it must never be
		// written into Scintilla as a raw colour.
		fallback.colorStyle = 1 | (style.background >= 0 ? 2 : 0);
		NppStyleTheme::XmlStyle value;
		if (NppStyleTheme::mergedLexerValue(lexerGroups, style.id, fallback, value))
		{
			NppStyleTheme::mergeGlobalOverride(value, styleIds[style.id], overrideFlags);
			setThemeStyle(editor, styleIds[style.id], value);
		}
		else if (!themeKnowsLanguage)
		{
			NppStyleTheme::mergeGlobalOverride(fallback, styleIds[style.id], overrideFlags);
			setThemeStyle(editor, styleIds[style.id], fallback);
		}
	}
	if (NppStyleTheme::Store::instance().active.valid)
		NppStyleTheme::applyGlobalFrame(editor, false);
	for (const int id : lang->eol.in(filled))
		editor.send(SCI_STYLESETEOLFILLED, id, true);

	if (!sharedLexer)
	{
		editor.send(SCI_CLEARDOCUMENTSTYLE);
		editor.send(SCI_COLOURISE, 0, -1);
	}
	return true;
}
}
