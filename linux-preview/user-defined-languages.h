#pragma once

#include <array>
#include <algorithm>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QLockFile>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStringList>
#include <QtXml/QDomDocument>

#include "style-theme.h"
#include "ScintillaEditBase.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "LexerModule.h"
#include "SciLexer.h"
#include "../PowerEditor/src/menuCmdID.h"

// Runtime implementation of the userDefineLang*.xml schema of Notepad++.
// The port keeps definitions entirely in the per-user configuration area:
// userDefineLang.xml plus every xml file in userDefineLangs/ (the same two
// layers Parameters.cpp loads on Windows). No installed file is ever edited.
extern const Lexilla::LexerModule lmUserDefine;
namespace NppUdl
{
inline constexpr int maxCount = IDM_LANG_USER_LIMIT - IDM_LANG_USER - 1;
inline constexpr int langTypeUser = 15; // L_USER in the original enum.

inline const QHash<QString, int> &keywordIds()
{
	static const QHash<QString, int> ids = {
		{"Comments", SCE_USER_KWLIST_COMMENTS}, {"Numbers, prefix1", SCE_USER_KWLIST_NUMBER_PREFIX1},
		{"Numbers, prefix2", SCE_USER_KWLIST_NUMBER_PREFIX2}, {"Numbers, extras1", SCE_USER_KWLIST_NUMBER_EXTRAS1},
		{"Numbers, extras2", SCE_USER_KWLIST_NUMBER_EXTRAS2}, {"Numbers, suffix1", SCE_USER_KWLIST_NUMBER_SUFFIX1},
		{"Numbers, suffix2", SCE_USER_KWLIST_NUMBER_SUFFIX2}, {"Numbers, range", SCE_USER_KWLIST_NUMBER_RANGE},
		{"Operators", SCE_USER_KWLIST_OPERATORS1}, {"Operators1", SCE_USER_KWLIST_OPERATORS1},
		{"Operators2", SCE_USER_KWLIST_OPERATORS2}, {"Folder+", SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN},
		{"Folder-", SCE_USER_KWLIST_FOLDERS_IN_CODE1_CLOSE},
		{"Folders in code1, open", SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN},
		{"Folders in code1, middle", SCE_USER_KWLIST_FOLDERS_IN_CODE1_MIDDLE},
		{"Folders in code1, close", SCE_USER_KWLIST_FOLDERS_IN_CODE1_CLOSE},
		{"Folders in code2, open", SCE_USER_KWLIST_FOLDERS_IN_CODE2_OPEN},
		{"Folders in code2, middle", SCE_USER_KWLIST_FOLDERS_IN_CODE2_MIDDLE},
		{"Folders in code2, close", SCE_USER_KWLIST_FOLDERS_IN_CODE2_CLOSE},
		{"Folders in comment, open", SCE_USER_KWLIST_FOLDERS_IN_COMMENT_OPEN},
		{"Folders in comment, middle", SCE_USER_KWLIST_FOLDERS_IN_COMMENT_MIDDLE},
		{"Folders in comment, close", SCE_USER_KWLIST_FOLDERS_IN_COMMENT_CLOSE},
		{"Words1", SCE_USER_KWLIST_KEYWORDS1}, {"Words2", SCE_USER_KWLIST_KEYWORDS2},
		{"Words3", SCE_USER_KWLIST_KEYWORDS3}, {"Words4", SCE_USER_KWLIST_KEYWORDS4},
		{"Keywords1", SCE_USER_KWLIST_KEYWORDS1}, {"Keywords2", SCE_USER_KWLIST_KEYWORDS2},
		{"Keywords3", SCE_USER_KWLIST_KEYWORDS3}, {"Keywords4", SCE_USER_KWLIST_KEYWORDS4},
		{"Keywords5", SCE_USER_KWLIST_KEYWORDS5}, {"Keywords6", SCE_USER_KWLIST_KEYWORDS6},
		{"Keywords7", SCE_USER_KWLIST_KEYWORDS7}, {"Keywords8", SCE_USER_KWLIST_KEYWORDS8},
		{"Delimiters", SCE_USER_KWLIST_DELIMITERS},
		{"Numbers, additional", SCE_USER_KWLIST_NUMBER_RANGE}, {"Numbers, prefixes", SCE_USER_KWLIST_NUMBER_PREFIX2},
		{"Numbers, extras with prefixes", SCE_USER_KWLIST_NUMBER_EXTRAS2}, {"Numbers, suffixes", SCE_USER_KWLIST_NUMBER_SUFFIX2}
	};
	return ids;
}

inline const QHash<int, QString> &keywordNames()
{
	static const QHash<int, QString> names = [] {
		QHash<int, QString> out;
		const QStringList ordered = {"Comments", "Numbers, prefix1", "Numbers, prefix2", "Numbers, extras1",
			"Numbers, extras2", "Numbers, suffix1", "Numbers, suffix2", "Numbers, range", "Operators1", "Operators2",
			"Folders in code1, open", "Folders in code1, middle", "Folders in code1, close",
			"Folders in code2, open", "Folders in code2, middle", "Folders in code2, close",
			"Folders in comment, open", "Folders in comment, middle", "Folders in comment, close",
			"Keywords1", "Keywords2", "Keywords3", "Keywords4", "Keywords5", "Keywords6", "Keywords7", "Keywords8", "Delimiters"};
		for (int i = 0; i < ordered.size(); ++i)
			out.insert(i, ordered[i]);
		return out;
	}();
	return names;
}

inline const QHash<QString, int> &styleIds()
{
	static const QHash<QString, int> ids = {
		{"DEFAULT", 0}, {"COMMENTS", 1}, {"COMMENT", 1}, {"LINE COMMENTS", 2}, {"COMMENT LINE", 2}, {"NUMBERS", 3}, {"NUMBER", 3},
		{"KEYWORDS1", 4}, {"KEYWORD1", 4}, {"KEYWORDS2", 5}, {"KEYWORD2", 5}, {"KEYWORDS3", 6}, {"KEYWORD3", 6},
		{"KEYWORDS4", 7}, {"KEYWORD4", 7}, {"KEYWORDS5", 8}, {"KEYWORDS6", 9}, {"KEYWORDS7", 10}, {"KEYWORDS8", 11},
		{"OPERATORS", 12}, {"OPERATOR", 12}, {"FOLDER IN CODE1", 13}, {"FOLDEROPEN", 13}, {"FOLDERCLOSE", 13},
		{"FOLDER IN CODE2", 14}, {"FOLDER IN COMMENT", 15},
		{"DELIMITERS1", 16}, {"DELIMINER1", 16}, {"DELIMITERS2", 17}, {"DELIMINER2", 17}, {"DELIMITERS3", 18}, {"DELIMINER3", 18},
		{"DELIMITERS4", 19}, {"DELIMITERS5", 20}, {"DELIMITERS6", 21}, {"DELIMITERS7", 22}, {"DELIMITERS8", 23}
	};
	return ids;
}

inline const char *styleName(int id)
{
	static const char *names[] = {"DEFAULT", "COMMENTS", "LINE COMMENTS", "NUMBERS", "KEYWORDS1", "KEYWORDS2", "KEYWORDS3", "KEYWORDS4",
		"KEYWORDS5", "KEYWORDS6", "KEYWORDS7", "KEYWORDS8", "OPERATORS", "FOLDER IN CODE1", "FOLDER IN CODE2", "FOLDER IN COMMENT",
		"DELIMITERS1", "DELIMITERS2", "DELIMITERS3", "DELIMITERS4", "DELIMITERS5", "DELIMITERS6", "DELIMITERS7", "DELIMITERS8"};
	return id >= 0 && id < 24 ? names[id] : "DEFAULT";
}

struct Style
{
	bool present = false;
	int foreground = -1, background = -1, fontStyle = -1, fontSize = 0, colorStyle = 3, nesting = 0;
	QString fontName;
	// Verbatim carriers for foreign color values that do not parse as hex —
	// a hand-written fgColor="red" must round-trip byte-exact instead of
	// being silently substituted or erased by any unrelated edit.
	QString foregroundRaw, backgroundRaw;
};

inline QString decodeIndexedPart(const QString &encoded, int part);

struct Definition
{
	QString name, extensions, sourcePath;
	bool caseIgnored = false, allowFoldOfComments = false, foldCompact = false;
	int forcePureLC = 0, decimalSeparator = 0;
	std::array<bool, 8> prefix{};
	std::array<QString, SCE_USER_KWLIST_TOTAL> keywords{};
	std::array<Style, 24> styles{};
};

inline bool sameStyle(const Style &a, const Style &b)
{
	return a.foreground == b.foreground && a.background == b.background &&
		a.fontStyle == b.fontStyle && a.fontSize == b.fontSize && a.colorStyle == b.colorStyle &&
		a.nesting == b.nesting && a.fontName == b.fontName &&
		a.foregroundRaw.isNull() == b.foregroundRaw.isNull() && a.backgroundRaw.isNull() == b.backgroundRaw.isNull() &&
		a.foregroundRaw == b.foregroundRaw && a.backgroundRaw == b.backgroundRaw;
}

inline bool sameDefinition(const Definition &a, const Definition &b)
{
	if (a.name != b.name || a.extensions != b.extensions || a.caseIgnored != b.caseIgnored ||
		a.allowFoldOfComments != b.allowFoldOfComments || a.foldCompact != b.foldCompact ||
		a.forcePureLC != b.forcePureLC || a.decimalSeparator != b.decimalSeparator ||
		a.prefix != b.prefix)
		return false;
	for (int i = 0; i < SCE_USER_KWLIST_TOTAL; ++i)
	{
		if (a.keywords[i] == b.keywords[i])
			continue;
		if (i != SCE_USER_KWLIST_COMMENTS && i != SCE_USER_KWLIST_DELIMITERS)
			return false;
		// Empty indexed parts may be explicit positional markers (00 01 ...),
		// absent in sparse XML, or differently spaced in imported upstream files.
		// They are the same editable UDL value, not a synthetic modification.
		const int parts = i == SCE_USER_KWLIST_COMMENTS ? 5 : 24;
		for (int part = 0; part < parts; ++part)
			if (decodeIndexedPart(a.keywords[i], part) != decodeIndexedPart(b.keywords[i], part))
				return false;
	}
	for (int i = 0; i < 24; ++i)
		if (!sameStyle(a.styles[i], b.styles[i]))
			return false;
	return true;
}

inline bool yes(const QString &value) { return value.compare(QLatin1String("yes"), Qt::CaseInsensitive) == 0 || value == QLatin1String("true") || value == QLatin1String("1"); }

inline bool parseColour(const QString &hex, int &out)
{
	// strVal/hexStrVal of the original (Parameters.cpp:658-673): strtol in
	// base 16 over the FULL string. strtol skips leading ASCII whitespace
	// only (space/\\t/\\n/\\v/\\f/\\r — never NBSP), accepts an optional sign
	// and the 0x prefix, saturates at the 32-bit long limits on overflow
	// exactly like the Win32 long accumulation (LONG_MAX/LONG_MIN — never
	// modular wraparound), and any trailing byte invalidates the parse.
	// The empty string is 0. Valid extended values contribute their low RGB
	// in Win32 COLORREF order with the high byte OR-ed into the alpha region
	// exactly like RGB()|(result & 0xFF000000) of Parameters.cpp:5496-5506.
	if (hex.isEmpty())
	{
		out = 0;
		return true;
	}
	int pos = 0;
	auto asciiSpace = [](QChar c) {
		return c == QLatin1Char(' ') || c == QLatin1Char('\t') || c == QLatin1Char('\n')
			|| c == QLatin1Char('\v') || c == QLatin1Char('\f') || c == QLatin1Char('\r');
	};
	while (pos < hex.size() && asciiSpace(hex[pos]))
		++pos;
	bool negative = false;
	if (pos < hex.size() && (hex[pos] == QLatin1Char('+') || hex[pos] == QLatin1Char('-')))
		negative = hex[pos++] == QLatin1Char('-');
	if (pos + 1 < hex.size() && hex[pos] == QLatin1Char('0') && (hex[pos + 1] == QLatin1Char('x') || hex[pos + 1] == QLatin1Char('X')))
		pos += 2;
	quint32 value = 0;
	int digits = 0;
	bool overflow = false;
	for (; pos < hex.size(); ++pos)
	{
		const ushort c = hex[pos].unicode();
		int digit = -1;
		if (c >= '0' && c <= '9') digit = c - '0';
		else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
		else break;
		// Saturate exactly like the 32-bit signed long of Win32 strtol: the
		// positive ceiling is LONG_MAX, the negative one LONG_MIN — the
		// accumulation never wraps modularly.
		const quint32 limit = negative ? 0x80000000u : 0x7fffffffu;
		if (!overflow && (value > (limit - quint32(digit)) / 16u))
			overflow = true;
		if (!overflow)
		{
			value = value * 16 + quint32(digit);
			++digits;
		}
		else
			++digits;
	}
	if (!digits || pos != hex.size())
		return false;
	if (overflow)
		value = negative ? 0x80000000u : 0x7fffffffu;
	else if (negative)
		value = quint32(0) - value;
	out = int(((value >> 16) & 0xff) | (value & 0xff00) | ((value & 0xff) << 16) | (value & 0xff000000));
	return true;
}

inline int colour(const QString &hex)
{
	// Compatibility wrapper: -1 is both the invalid sentinel and the valid
	// parse of "-1" (Win32 strtol cannot tell them apart either — the original
	// even paints garbage white because of it). Every consumer that must
	// distinguish a valid negative colour from garbage uses parseColour.
	int value = 0;
	return parseColour(hex, value) ? value : -1;
}

inline QString hexColour(int color)
{
	return color < 0 ? QString() : QStringLiteral("%1").arg((color & 0xff) << 16 | (color & 0xff00) | ((color >> 16) & 0xff), 6, 16, QLatin1Char('0')).toUpper();
}

inline void writeColourAttributes(QDomElement &item, const Style &input)
{
	if (!input.foregroundRaw.isNull())
		item.setAttribute(QStringLiteral("fgColor"), input.foregroundRaw);
	else if (input.foreground >= 0)
		item.setAttribute(QStringLiteral("fgColor"), hexColour(input.foreground));
	else
		item.removeAttribute(QStringLiteral("fgColor"));
	if (!input.backgroundRaw.isNull())
		item.setAttribute(QStringLiteral("bgColor"), input.backgroundRaw);
	else if (input.background >= 0)
		item.setAttribute(QStringLiteral("bgColor"), hexColour(input.background));
	else
		item.removeAttribute(QStringLiteral("bgColor"));
}


inline bool readDefinition(const QDomElement &node, Definition &out, QString *error = nullptr)
{
	out = Definition();
	out.name = node.attribute(QStringLiteral("name"));
	out.extensions = node.attribute(QStringLiteral("ext")).trimmed();
	if (out.name.isEmpty())
	{
		if (error) *error = QStringLiteral("missing UserLang name");
		return false;
	}
	const auto settings = node.firstChildElement(QStringLiteral("Settings"));
	if (settings.isNull())
	{
		if (error) *error = QStringLiteral("missing Settings");
		return false;
	}
	const auto global = settings.firstChildElement(QStringLiteral("Global"));
	out.caseIgnored = yes(global.attribute(QStringLiteral("caseIgnored")));
	out.allowFoldOfComments = yes(global.attribute(QStringLiteral("allowFoldOfComments")));
	out.foldCompact = yes(global.attribute(QStringLiteral("foldCompact")));
	out.forcePureLC = global.attribute(QStringLiteral("forcePureLC")).toInt();
	out.decimalSeparator = global.attribute(QStringLiteral("decimalSeparator")).toInt();
	const auto prefix = settings.firstChildElement(QStringLiteral("Prefix"));
	// feedUserSettings of the original (Parameters.cpp:5165-5183): the Prefix
	// attribute names depend on the version — 2.0/2.1 files use Keywords1..8
	// for all eight groups, everything else (versionless pre-2.0 files and
	// any unrecognized version alike, the upstream strcmp accepts nothing
	// else) falls into the legacy branch reading words1..words4 for the
	// first four groups only, leaving the rest false.
	const QString udlVersion = node.attribute(QStringLiteral("udlVersion"));
	if (udlVersion == QStringLiteral("2.1") || udlVersion == QStringLiteral("2.0"))
		for (int i = 0; i < 8; ++i)
			out.prefix[i] = yes(prefix.attribute(QStringLiteral("Keywords%1").arg(i + 1)));
	else
		for (int i = 0; i < 4; ++i)
			out.prefix[i] = yes(prefix.attribute(QStringLiteral("words%1").arg(i + 1)));
	const auto lists = node.firstChildElement(QStringLiteral("KeywordLists"));
	if (lists.isNull())
	{
		if (error) *error = QStringLiteral("missing KeywordLists");
		return false;
	}
	for (auto child = lists.firstChildElement(QStringLiteral("Keywords")); !child.isNull(); child = child.nextSiblingElement(QStringLiteral("Keywords")))
	{
		const QString keywordsName = child.attribute(QStringLiteral("name"));
		const auto first = child.firstChild();
		// feedUserKeywordList of the original (Parameters.cpp:5182-5193): a
		// Keywords element without any child node — self-closed, empty or
		// whitespace-only, all equivalent after either parser — is skipped
		// entirely (if(valueNode)), so it can never shadow an earlier non-empty
		// duplicate. A node WITH a child assigns unconditionally as the loop
		// iterates, making the LAST childed occurrence (including aliased
		// names) the effective one. The value is the first child's own value —
		// getValue(valueNode) reads exactly that node, text and CDATA give
		// their content — never the concatenation of mixed siblings.
		if (first.isNull())
			continue;
		// Parameters.cpp:5197-5230 of the original, both legacy conversions.
		// The packed pre-2.0 Delimiters layout applies whenever the UserLang
		// carries NO udlVersion attribute: six single characters in the order
		// open1 open2 open3 close1 close2 close3, indexed into the part
		// positions 0/3/1/4/2/5, a '0' byte meaning "no character". Upstream
		// once read past the end of a short value (59deaaefd); the padded copy
		// below is the upstream fix itself, and QString indexing stays
		// bounds-safe regardless. The Comment conversion is NOT version-gated
		// upstream — it keys on the pre-2.0 singular element name, which no
		// 2.x writer ever emits.
		if (udlVersion.isEmpty() && keywordsName == QStringLiteral("Delimiters"))
		{
			// Positions are single characters of the packed layout. Upstream
			// indexes bytes of the UTF-8 value, slicing any multibyte
			// character into meaningless fragments; the port cannot hold
			// invalid bytes in a QString at all, and naive UTF-16 indexing
			// would slice an astral character into lone surrogates — which
			// cannot be written back as valid XML and would corrupt the
			// user's file on the first edit. Positions are therefore Unicode
			// code points: identical for the BMP input the format carries in
			// practice, never corrupting astral input.
			auto padded = first.nodeValue().toUcs4();
			while (padded.size() < 6)
				padded += u'0';
			const auto part = [&padded](int i) { return padded[i] == uint(u'0') ? QString() : QString::fromUcs4(reinterpret_cast<const char32_t *>(&padded[i]), 1); };
			out.keywords[SCE_USER_KWLIST_DELIMITERS] =
				QStringLiteral("00") + part(0) + QStringLiteral(" 01")
				+ QStringLiteral(" 02") + part(3)
				+ QStringLiteral(" 03") + part(1) + QStringLiteral(" 04")
				+ QStringLiteral(" 05") + part(4)
				+ QStringLiteral(" 06") + part(2) + QStringLiteral(" 07")
				+ QStringLiteral(" 08") + part(5)
				+ QStringLiteral(" 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23");
			continue;
		}
		if (keywordsName == QStringLiteral("Comment"))
		{
			// The exact upstream reindexing loop, positional quirks included:
			// " 0"->" 00" scanning forward from the last hit, then " 1"->" 03"
			// and " 2"->" 04" each rescanning from the string start.
			QString temp = u' ' + first.nodeValue();
			for (qsizetype pos = temp.indexOf(QStringLiteral(" 0")); pos >= 0; pos = temp.indexOf(QStringLiteral(" 0"), pos + 1))
				temp.replace(pos, 2, QStringLiteral(" 00"));
			for (qsizetype pos = temp.indexOf(QStringLiteral(" 1")); pos >= 0; pos = temp.indexOf(QStringLiteral(" 1")))
				temp.replace(pos, 2, QStringLiteral(" 03"));
			for (qsizetype pos = temp.indexOf(QStringLiteral(" 2")); pos >= 0; pos = temp.indexOf(QStringLiteral(" 2")))
				temp.replace(pos, 2, QStringLiteral(" 04"));
			temp += QStringLiteral(" 01 02");
			if (temp.startsWith(u' '))
				temp.remove(0, 1);
			out.keywords[SCE_USER_KWLIST_COMMENTS] = temp;
			continue;
		}
		const int id = keywordIds().value(keywordsName, -1);
		if (id < 0)
			continue;
		out.keywords[id] = first.nodeValue();
	}
	const auto styles = node.firstChildElement(QStringLiteral("Styles"));
	if (styles.isNull())
	{
		if (error) *error = QStringLiteral("missing Styles");
		return false;
	}
	for (auto child = styles.firstChildElement(QStringLiteral("WordsStyle")); !child.isNull(); child = child.nextSiblingElement(QStringLiteral("WordsStyle")))
	{
		const int id = styleIds().value(child.attribute(QStringLiteral("name")), -1);
		if (id < 0 || id >= int(out.styles.size()))
			continue;
		auto &style = out.styles[id];
		// StyleArray::addStyler of the original (Parameters.cpp:5467-5475)
		// refuses a repeated styleID outright (findByID), so the FIRST
		// WordsStyle occurrence wins and later duplicates are inert.
		if (style.present)
			continue;
		style.present = true;
		// Presence IS the semantics (Parameters.cpp:5488-5506): the attribute
		// only enters the parse when present, so a missing fgColor inherits
		// while fgColor="" parses as the empty string — 0, black. The raw
		// carrier (null vs non-null QString) keeps every non-canonical source
		// text verbatim — unparseable garbage, lowercase/padded hex and the
		// empty string alike — never substituted, never erased.
		const bool hasFg = child.hasAttribute(QStringLiteral("fgColor"));
		const bool hasBg = child.hasAttribute(QStringLiteral("bgColor"));
		const QString fgAttr = child.attribute(QStringLiteral("fgColor"));
		const QString bgAttr = child.attribute(QStringLiteral("bgColor"));
		// Valid negative values (-1, -2, -80000001...) are real colours in the
		// original — white/#FFFFFE/black through the same COLORREF transform —
		// not inheritance. parseColour carries the validity bit the bare int
		// cannot, so garbage still means inheritance while a valid negative
		// reaches Scintilla with its exact bits.
		if (hasFg)
		{
			int parsed = 0;
			style.foreground = parseColour(fgAttr, parsed) ? parsed : -1;
		}
		if (hasBg)
		{
			int parsed = 0;
			style.background = parseColour(bgAttr, parsed) ? parsed : -1;
		}
		const QString fgCanonical = hasFg && style.foreground >= 0 ? hexColour(style.foreground) : QString();
		const QString bgCanonical = hasBg && style.background >= 0 ? hexColour(style.background) : QString();
		if (hasFg && fgAttr != fgCanonical)
			style.foregroundRaw = fgAttr;
		if (hasBg && bgAttr != bgCanonical)
			style.backgroundRaw = bgAttr;
		// intAttribute(..., STYLE_NOT_USED) of the original: a missing
		// fontStyle is -1 and therefore never written into Scintilla at all —
		// the style inherits the bold/italic/underline of the default instead
		// of being forcibly unstyled. A present-but-empty attribute is 0.
		style.fontStyle = child.hasAttribute(QStringLiteral("fontStyle")) ? child.attribute(QStringLiteral("fontStyle")).toInt() : -1;
		style.fontSize = child.attribute(QStringLiteral("fontSize")).toInt();
		style.colorStyle = child.attribute(QStringLiteral("colorStyle"), QStringLiteral("3")).toInt();
		style.nesting = child.attribute(QStringLiteral("nesting")).toInt();
		style.fontName = child.attribute(QStringLiteral("fontName"));
	}
	return true;
}

inline QDomDocument documentFor(const Definition &def)
{
	QDomDocument doc;
	doc.appendChild(doc.createProcessingInstruction(QStringLiteral("xml"), QStringLiteral("version=\"1.0\" encoding=\"UTF-8\"")));
	auto root = doc.createElement(QStringLiteral("NotepadPlus"));
	doc.appendChild(root);
	auto node = doc.createElement(QStringLiteral("UserLang"));
	root.appendChild(node);
	node.setAttribute(QStringLiteral("name"), def.name);
	node.setAttribute(QStringLiteral("ext"), def.extensions);
	node.setAttribute(QStringLiteral("udlVersion"), QStringLiteral("2.1"));
	auto settings = doc.createElement(QStringLiteral("Settings"));
	node.appendChild(settings);
	auto global = doc.createElement(QStringLiteral("Global"));
	settings.appendChild(global);
	global.setAttribute(QStringLiteral("caseIgnored"), def.caseIgnored ? "yes" : "no");
	global.setAttribute(QStringLiteral("allowFoldOfComments"), def.allowFoldOfComments ? "yes" : "no");
	global.setAttribute(QStringLiteral("foldCompact"), def.foldCompact ? "yes" : "no");
	global.setAttribute(QStringLiteral("forcePureLC"), def.forcePureLC);
	global.setAttribute(QStringLiteral("decimalSeparator"), def.decimalSeparator);
	auto prefix = doc.createElement(QStringLiteral("Prefix"));
	settings.appendChild(prefix);
	for (int i = 0; i < 8; ++i)
		prefix.setAttribute(QStringLiteral("Keywords%1").arg(i + 1), def.prefix[i] ? "yes" : "no");
	auto lists = doc.createElement(QStringLiteral("KeywordLists"));
	node.appendChild(lists);
	for (int i = 0; i < SCE_USER_KWLIST_TOTAL; ++i)
	{
		auto item = doc.createElement(QStringLiteral("Keywords"));
		lists.appendChild(item);
		item.setAttribute(QStringLiteral("name"), keywordNames().value(i));
		QString text = def.keywords[i];
		item.appendChild(doc.createTextNode(text));
	}
	auto styles = doc.createElement(QStringLiteral("Styles"));
	node.appendChild(styles);
	for (int i = 0; i < 24; ++i)
	{
		const auto &input = def.styles[i];
		auto item = doc.createElement(QStringLiteral("WordsStyle"));
		styles.appendChild(item);
		item.setAttribute(QStringLiteral("name"), QString::fromLatin1(styleName(i)));
		writeColourAttributes(item, input);
		item.setAttribute(QStringLiteral("colorStyle"), input.colorStyle);
		item.setAttribute(QStringLiteral("fontName"), input.fontName);
		item.setAttribute(QStringLiteral("fontStyle"), input.fontStyle);
		item.setAttribute(QStringLiteral("fontSize"), input.fontSize ? QString::number(input.fontSize) : QString());
		item.setAttribute(QStringLiteral("nesting"), input.nesting);
	}
	return doc;
}


// UDL comment and delimiter editors encode every editable part as a
// whitespace-separated token whose first two characters are the decimal part
// number (00..04 for comments, 00..23 for delimiters). The original codec is
// ASCII-space-only (UserDefineDialog.cpp:65 convertTo, :575/:770 retrieve,
// verified): tabs and line breaks are NOT token boundaries — they are
// verbatim content of the token they sit in, both when reading a part into
// its edit box and when canonicalizing an edited part back. A ((multi word))
// group is one logical token; ungrouped words repeat the numeric prefix.

// canonicalEncode — convertTo of the original for ONE part: the prefix is
// always written (a bare NN marker for an empty part), runs of spaces
// collapse to one, every ungrouped word repeats the prefix, a space followed
// by (( opens a group under a fresh prefix, every other byte — tabs, line
// breaks included — is copied verbatim.
inline QString canonicalIndexedPart(int part, const QString &text)
{
	const QString prefix = QStringLiteral("%1").arg(part, 2, 10, QLatin1Char('0'));
	QString out = prefix;
	bool inGroup = false;
	for (int i = 0; i < text.size(); ++i)
	{
		if (i == 0 && text.mid(0, 2) == QStringLiteral("(("))
			inGroup = true;
		else if (text[i] == u' ' && i + 2 < text.size() && text[i + 1] == u'(' && text[i + 2] == u'(')
		{
			inGroup = true;
			out += u' ';
			out += prefix;
			++i; // skip the space, the loop continues at the first '('
		}
		if (inGroup && i >= 2 && text[i - 1] == u')' && text[i - 2] == u')')
			inGroup = false;
		if (i >= text.size())
			break;
		if (text[i] == u' ')
		{
			const bool last = i + 1 >= text.size();
			if (!last && text[i + 1] != u' ')
			{
				out += u' ';
				if (!inGroup)
					out += prefix;
			}
		}
		else
			out += text[i];
	}
	return out;
}

// decodeIndexedPart — retrieve of the original: a token boundary is the
// ASCII space only; a restart on the exact two prefix characters happens at
// the string start or after any space — even inside a group, mirroring the
// original loop — and repeated tokens of the same part join with one space.
inline QString decodeIndexedPart(const QString &encoded, int part)
{
	const QChar p0 = QLatin1Char('0' + part / 10);
	const QChar p1 = QLatin1Char('0' + part % 10);
	QString value;
	bool begin2Copy = false;
	bool inGroup = false;
	for (int i = 0; i < encoded.size(); ++i)
	{
		const QChar c = encoded[i];
		if ((i == 0 || encoded[i - 1] == u' ') && c == p0 && i + 1 < encoded.size() && encoded[i + 1] == p1)
		{
			if (!value.isEmpty())
			{
				// Repeated tokens of the same part join with a single space —
				// but only across a real token restart, matching retrieve.
				value += u' ';
			}
			begin2Copy = true;
			++i;
			continue;
		}
		if (c == u'(' && i + 1 < encoded.size() && encoded[i + 1] == u'(' && !inGroup && begin2Copy)
			inGroup = true;
		if (c != u')' && i >= 2 && encoded[i - 1] == u')' && encoded[i - 2] == u')' && inGroup)
			inGroup = false;
		if (c == u' ' && begin2Copy)
			begin2Copy = false;
		if (begin2Copy || inGroup)
			value += c;
	}
	return value;
}

// One structural unit of an encoded indexed list for the surgical splice:
// the exact leading ASCII-space gap plus the exact token bytes. Tokens are
// maximal runs between ASCII spaces outside ((...)) groups; anything not
// starting with two decimal digits — or with a foreign index — is alien and
// must survive any edit byte-exact, including the hand-written whitespace
// layout, tabs and line breaks glued inside tokens, unknown indices and
// their ordering.
struct IndexedUnit
{
	QString gap;
	QString token;
	int part = -1; // -1 alien/foreign, otherwise the two-digit index
};

inline QVector<IndexedUnit> parseIndexedUnits(const QString &encoded)
{
	QVector<IndexedUnit> units;
	int pos = 0;
	while (pos < encoded.size())
	{
		IndexedUnit unit;
		int start = pos;
		while (pos < encoded.size() && encoded[pos] == u' ')
			++pos;
		unit.gap = encoded.mid(start, pos - start);
		if (pos >= encoded.size())
		{
			// Trailing whitespace belongs to the last unit's gap tail; keep it
			// as an alien empty token so nothing is ever dropped silently.
			if (!unit.gap.isEmpty())
			{
				unit.token.clear();
				units.append(unit);
			}
			break;
		}
		start = pos;
		bool inGroup = false;
		while (pos < encoded.size())
		{
			const QChar c = encoded[pos];
			if (c == u'(' && pos + 1 < encoded.size() && encoded[pos + 1] == u'(' && !inGroup)
				inGroup = true;
			// The close mirrors the original retrieve/convertTo pair exactly:
			// the group ends at the first non-')' character after a '))'
			// pair — a third consecutive parenthesis stays inside.
			if (inGroup && c != u')' && pos >= 2 && encoded[pos - 1] == u')' && encoded[pos - 2] == u')')
				inGroup = false;
			if (c == u' ' && !inGroup)
				break;
			++pos;
		}
		unit.token = encoded.mid(start, pos - start);
		// Indices are strictly ASCII: the original prefix is _itow output and
		// retrieve compares exact characters, so non-ASCII digits (Arabic-Indic
		// ٢٣ and friends) are alien content, never part numbers. QChar::isDigit
		// is deliberately NOT used here.
		if (unit.token.size() >= 2 && unit.token[0] >= u'0' && unit.token[0] <= u'9'
			&& unit.token[1] >= u'0' && unit.token[1] <= u'9')
			unit.part = (unit.token[0].unicode() - u'0') * 10 + (unit.token[1].unicode() - u'0');
		units.append(unit);
	}
	return units;
}

// Nested restart scan of one token, mirroring decodeIndexedPart exactly: a
// part restarts where two ASCII digits follow an interior space. Inside a
// token spaces exist only within ((...)) groups, so nested restarts are the
// ambiguous hand-written overlap the original itself cannot round-trip. The
// scan returns positions in ascending order for surgical excision.
struct NestedRestart
{
	int part;
	int pos; // token offset of the first prefix digit
};

inline QVector<NestedRestart> scanNestedRestarts(const QString &token)
{
	QVector<NestedRestart> restarts;
	for (int k = 1; k + 1 < token.size(); ++k)
	{
		if (token[k - 1] != u' ')
			continue;
		if (token[k] >= u'0' && token[k] <= u'9' && token[k + 1] >= u'0' && token[k + 1] <= u'9')
			restarts.append({(token[k].unicode() - u'0') * 10 + (token[k + 1].unicode() - u'0'), k});
	}
	return restarts;
}

// Unedited nested parts whose host token is edited or relocated lose
// their nested bytes — they relocate to canonical tokens of their full
// original display instead. Every token of a relocated part is then
// superseded everywhere, so the relocation never duplicates. Shared by the
// splice and the reparse oracle so both always agree on the emitted set.
inline QSet<int> indexedRelocateSet(const QVector<IndexedUnit> &units, const QSet<int> &edited)
{
	QSet<int> relocate;
	bool scan = true;
	while (scan) // relocation of a host cascades to its own nested parts
	{
		scan = false;
		for (const auto &unit : units)
		{
			if (!edited.contains(unit.part) && !relocate.contains(unit.part))
				continue;
			for (const auto &restart : scanNestedRestarts(unit.token))
			{
				if (restart.part == unit.part || edited.contains(restart.part) || relocate.contains(restart.part))
					continue;
				relocate.insert(restart.part);
				scan = true;
			}
		}
	}
	return relocate;
}

// Display-level excision of nested restart digit pairs, the sanctioned
// overlap boundary: wherever a space is followed by the two ASCII digits of
// an emitted part inside the decoded display, exactly those two digit bytes
// are jointly owned and drop out — everything else stays verbatim.
inline QString exciseNestedDisplayDigits(const QString &display, const QSet<int> &emitted)
{
	QString out;
	int i = 0;
	while (i < display.size())
	{
		if (display[i] == u' ' && i + 2 < display.size()
			&& display[i + 1] >= u'0' && display[i + 1] <= u'9' && display[i + 2] >= u'0' && display[i + 2] <= u'9')
		{
			const int part = (display[i + 1].unicode() - u'0') * 10 + (display[i + 2].unicode() - u'0');
			if (emitted.contains(part))
			{
				out += u' ';
				i += 3;
				continue;
			}
		}
		out += display[i];
		++i;
	}
	return out;
}

// Reparse oracle for the spliced result — the general mechanism replacing
// per-case heuristics. Every visible part is decoded back from the result
// and compared with the expected meaning: an edited part must round-trip to
// exactly its canonical fixpoint (the strongest form the original format
// can represent), an unedited part must decode to its original display —
// with the single sanctioned exception of the jointly owned nested restart
// digit pairs excised at the overlap boundary. Anything else — a nested
// restart re-formed by excision, stale bytes re-decoding into an edited
// part, a relocated canonical form re-entering another part — means the
// combination is genuinely unrepresentable without silent loss, and the
// caller must refuse the write instead of persisting corruption. Returns
// an empty string when the result verifies, otherwise a short technical
// description of the first divergence for the refusal dialog.
inline QString verifyIndexedSplice(const QString &originalEncoded, const QString &result,
	const QHash<int, QString> &editedDisplays, int partCount)
{
	const QVector<IndexedUnit> units = parseIndexedUnits(originalEncoded);
	const QSet<int> edited = QSet<int>(editedDisplays.keyBegin(), editedDisplays.keyEnd());
	QSet<int> emitted = indexedRelocateSet(units, edited);
	for (auto it = edited.begin(); it != edited.end(); ++it)
		emitted.insert(*it);
	for (int part = 0; part < partCount; ++part)
	{
		const QString actual = decodeIndexedPart(result, part);
		if (editedDisplays.contains(part))
		{
			// The canonical fixpoint of the user's text: decode of the lone
			// canonical encoding. This is exactly what the original format
			// round-trips — anything less means stale bytes elsewhere in the
			// result re-enter the edited display.
			const QString expected = decodeIndexedPart(canonicalIndexedPart(part, editedDisplays.value(part)), part);
			if (actual != expected)
				return QStringLiteral("part %1 edited decode [%2] want [%3]")
					.arg(part).arg(actual).arg(expected);
			continue;
		}
		const QString base = decodeIndexedPart(originalEncoded, part);
		if (actual == base)
			continue;
		const QString excised = exciseNestedDisplayDigits(base, emitted);
		if (actual != excised)
			return QStringLiteral("part %1 neighbour decode [%2] want [%3] (original [%4])")
				.arg(part).arg(actual).arg(excised).arg(base);
	}
	return QString();
}

// Surgical rebuild of an encoded indexed list after editing some parts.
// Untouched parts, alien tokens, unknown indices, gaps and ordering are
// copied byte-exact; the tokens of each edited part collapse into the
// canonical encoding at the position of the part's first original token.
// A part without any original token is appended at the end — the only place
// that never disturbs the preserved layout. Because edited parts canonicalize
// and unedited parts are verbatim, neither gluing nor silent loss can occur:
// every byte of the output is either canonical by the original format or a
// byte that was already there.
//
// Nested restarts — two ASCII digits after a space inside a ((...)) group —
// make one byte range visible in two part boxes at once (retrieve restarts
// even inside groups, so 23((a 01b)) shows ((a 01b)) in part 23 AND b)) in
// part 01). Exact co-preservation under an edit of either side is provably
// impossible — the original itself corrupts this case by canonical rebuild.
// The port's documented safe resolution, verified by reparse in both
// directions:
//  * editing the ENCLOSING part relocates every unedited nested part into
//    its own canonical token (the part's full original display, re-encoded
//    by convertTo) — nothing is lost: 23((a 01b)) with 23→z becomes
//    "23z 01b))", and both sides reparse to their exact displays;
//  * editing a NESTED part excises exactly the two prefix digits of its
//    nested restart inside the unedited host token — the edited part can
//    then never re-decode the stale bytes, while every other byte of the
//    host display survives: 23((a 01b)) with 01→X becomes "23((a b)) 01X".
//    The two excised digits are the documented boundary: they are jointly
//    owned by both displays and re-attribute to the edited part.
// New and relocated parts append in numeric order — never in hash order.
inline QString spliceIndexedParts(const QString &originalEncoded, const QHash<int, QString> &canonicalByPart)
{
	const QVector<IndexedUnit> units = parseIndexedUnits(originalEncoded);
	const QSet<int> edited = QSet<int>(canonicalByPart.keyBegin(), canonicalByPart.keyEnd());

	const QSet<int> relocate = indexedRelocateSet(units, edited);

	// The canonical text of a relocated part is its full original display
	// re-encoded by convertTo of the original — the visible content survives
	// exactly; only the encoding layout normalizes to the original format.
	QHash<int, QString> emitText = canonicalByPart;
	for (const int part : relocate)
		emitText.insert(part, canonicalIndexedPart(part, decodeIndexedPart(originalEncoded, part)));
	const QSet<int> emitParts = QSet<int>(emitText.keyBegin(), emitText.keyEnd());

	QString out;
	QSet<int> emitted;
	for (const auto &unit : units)
	{
		if (emitParts.contains(unit.part))
		{
			if (!emitted.contains(unit.part))
			{
				out += unit.gap;
				out += emitText.value(unit.part);
				emitted.insert(unit.part);
			}
			// Later tokens of an emitted part collapse into the canonical
			// replacement — their exact bytes are superseded, never lost:
			// their content is what the edit box showed when editing began.
			continue;
		}
		// Unedited leading token: excise the two prefix digits of every
		// nested restart belonging to an emitted part — those parts now live
		// in their own canonical tokens, and leaving the stale digits would
		// re-decode the old bytes into the edited display. Every other byte
		// of the token — group structure, content, whitespace — is verbatim.
		QString token = unit.token;
		const QVector<NestedRestart> restarts = scanNestedRestarts(token);
		for (int r = restarts.size() - 1; r >= 0; --r)
			if (emitParts.contains(restarts[r].part))
				token.remove(restarts[r].pos, 2);
		out += unit.gap;
		out += token;
	}
	// Parts without any leading token append at the end in numeric order —
	// the only place that never disturbs the preserved layout.
	QList<int> pending;
	for (auto it = emitText.begin(); it != emitText.end(); ++it)
		if (!emitted.contains(it.key()))
			pending.append(it.key());
	std::sort(pending.begin(), pending.end());
	for (const int part : pending)
	{
		if (!out.isEmpty() && !out.endsWith(u' '))
			out += u' ';
		out += emitText.value(part);
	}
	return out;
}

class Store
{
public:
	static Store &instance()
	{
		static Store store;
		return store;
	}

	void configure(const QString &profileDir)
	{
		if (_configured && _profileDir == profileDir)
			return;
		_profileDir = profileDir;
		_configured = true;
		reload();
	}

	QString profileDir() const { return _profileDir; }
	QString folderPath() const { return _profileDir + QStringLiteral("/userDefineLangs"); }
	const QVector<Definition> &definitions() const { return _definitions; }
	int count() const { return _definitions.size(); }

	// Identity of the store content across time: bumped only when a reload
	// actually rebuilds. A live panel compares it before every positional
	// access — any rebuild from any caller (menu refresh, discard, mutation)
	// is detected, while no-op reloads are invisible by construction.
	quint64 reloadSerial() const { return _reloadSerial; }

	void reload()
	{
		// Reloading is expensive in a subtle way: rebuilding invalidates every
		// positional mapping observers may hold. When the inputs are byte-exact
		// what they were — the common case for repeated menu refreshes and the
		// second half of mutation+notification — the rebuild is skipped, so a
		// silent reload can never realias rows under a live panel. In-memory
		// mutations always write through and update the digests, and failed
		// mutations roll back in memory, so the digest comparison is a faithful
		// equivalence test.
		if (!_profileDir.isEmpty() && inputsUnchanged())
			return;
		_definitions.clear();
		_defaultMalformed = false;
		_malformedFiles.clear();
		_revisions.clear();
		if (_profileDir.isEmpty())
			return;
		loadFile(_profileDir + QStringLiteral("/userDefineLang.xml"), false);
		QDir dir(folderPath());
		const auto files = dir.entryList({QStringLiteral("*.xml")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
		for (const auto &file : files)
			loadFile(dir.absoluteFilePath(file), true);
		++_reloadSerial;
	}

	bool inputsUnchanged() const
	{
		QHash<QString, Revision> scanned;
		const auto scanOne = [&scanned](const QString &path) {
			QFile file(path);
			if (!file.open(QIODevice::ReadOnly))
			{
				scanned.insert(path, {});
				return;
			}
			scanned.insert(path, {true, digest(file.readAll())});
		};
		scanOne(defaultPath());
		QDir dir(folderPath());
		const auto files = dir.entryList({QStringLiteral("*.xml")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
		for (const auto &file : files)
			scanOne(dir.absoluteFilePath(file));
		if (scanned.size() != _revisions.size())
			return false;
		for (auto it = scanned.constBegin(); it != scanned.constEnd(); ++it)
		{
			const auto current = _revisions.value(it.key());
			if (current.exists != it.value().exists || current.hash != it.value().hash)
				return false;
		}
		return true;
	}

	const Definition *at(int index) const
	{
		return index >= 0 && index < _definitions.size() ? &_definitions[index] : nullptr;
	}
	const Definition *byName(const QString &name) const
	{
		for (const auto &def : _definitions)
			if (def.name.compare(name, Qt::CaseInsensitive) == 0)
				return &def;
		return nullptr;
	}
	int indexOfName(const QString &name, Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive) const
	{
		for (int i = 0; i < _definitions.size(); ++i)
			if (_definitions[i].name.compare(name, sensitivity) == 0)
				return i;
		return -1;
	}
	QString nameForCommand(int command) const
	{
		const int index = command - IDM_LANG_USER - 1;
		const auto *def = at(index);
		return def ? def->name : QString();
	}
	int commandForName(const QString &name, Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive) const
	{
		const int index = indexOfName(name, sensitivity);
		return index >= 0 ? IDM_LANG_USER + 1 + index : 0;
	}
	QString detect(const QString &path) const
	{
		const QString ext = QFileInfo(path).suffix().toLower();
		if (ext.isEmpty())
			return {};
		for (const auto &def : _definitions)
			for (const auto &candidate : def.extensions.split(u' ', Qt::SkipEmptyParts))
				if (candidate.compare(ext, Qt::CaseInsensitive) == 0)
					return def.name;
		return {};
	}

	bool add(Definition def, QString *error)
	{
		if (def.name.trimmed().isEmpty())
		{
			if (error) *error = QStringLiteral("empty name");
			return false;
		}
		if (byName(def.name))
		{
			if (error) *error = QStringLiteral("duplicate name");
			return false;
		}
		if (_definitions.size() >= maxCount)
		{
			if (error) *error = QStringLiteral("language limit");
			return false;
		}
		if (_defaultMalformed)
		{
			if (error) *error = QStringLiteral("userDefineLang.xml is not valid XML; it was left unchanged");
			return false;
		}
		const auto before = _definitions;
		_definitions.append(def);
		if (!saveDefaultAppending({def}, error))
		{
			_definitions = before;
			return false;
		}
		return true;
	}

	bool replace(int index, const Definition &def, QString *error, const QString &expectName = {})
	{
		const auto *old = at(index);
		if (!old)
			return false;
		// Last-resort insurance below the panel's own identity re-resolution:
		// a positional write may only ever land on the language the caller
		// actually meant. If the position now belongs to a different name —
		// any stale-index regression, any unmissed external reshuffle — the
		// write is refused rather than written into the neighbour's XML.
		if (!expectName.isEmpty() && old->name.compare(expectName, Qt::CaseInsensitive) != 0)
		{
			if (error) *error = QStringLiteral("target language changed position externally; nothing was written");
			return false;
		}
		if (const int duplicate = indexOfName(def.name); duplicate >= 0 && duplicate != index)
		{
			if (error) *error = QStringLiteral("duplicate name");
			return false;
		}
		const QString oldName = old->name;
		const QString separate = old->sourcePath;
		if (separate != defaultPath() && _malformedFiles.contains(separate))
		{
			if (error) *error = QStringLiteral("source UDL XML is invalid; it was left unchanged");
			return false;
		}
		if (separate == defaultPath() && _defaultMalformed)
		{
			if (error) *error = QStringLiteral("userDefineLang.xml is not valid XML; it was left unchanged");
			return false;
		}
		const auto before = _definitions;
		_definitions[index] = def;
		// Definitions loaded from userDefineLangs/name.xml stay in their own file;
		// the other UserLang nodes of that file are preserved in the existing DOM.
		const bool ok = !separate.isEmpty() && separate != defaultPath() ? saveSeparate(index, oldName, error) : saveDefaultTarget(def, oldName, error);
		if (!ok)
		{
			_definitions = before;
			return false;
		}
		return true;
	}

	bool remove(int index, QString *error)
	{
		const auto *old = at(index);
		if (!old)
			return false;
		const QString separate = old->sourcePath;
		const QString name = old->name;
		if (separate != defaultPath() && _malformedFiles.contains(separate))
		{
			if (error) *error = QStringLiteral("source UDL XML is invalid; it was left unchanged");
			return false;
		}
		if (separate == defaultPath() && _defaultMalformed)
		{
			if (error) *error = QStringLiteral("userDefineLang.xml is not valid XML; it was left unchanged");
			return false;
		}
		const auto before = _definitions;
		_definitions.removeAt(index);
		bool ok = false;
		ok = removeFromSeparate(separate.isEmpty() ? defaultPath() : separate, name, error);
		if (!ok)
		{
			_definitions = before;
			return false;
		}
		return true;
	}

	bool exportDefinition(int index, const QString &path, QString *error) const
	{
		const auto *def = at(index);
		return def && exportDefinition(*def, path, error);
	}

	bool exportDefinition(const Definition &def, const QString &path, QString *error) const
	{
		QSaveFile file(path);
		if (!file.open(QIODevice::WriteOnly))
		{
			if (error) *error = file.errorString();
			return false;
		}
		const QByteArray output = documentFor(def).toByteArray(2);
		if (file.write(output) != output.size())
		{
			if (error) *error = file.errorString();
			return false;
		}
		if (!file.commit())
		{
			if (error) *error = file.errorString();
			return false;
		}
		return true;
	}

	QVector<Definition> importDefinitions(const QString &path, QString *error) const
	{
		QVector<Definition> out;
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
		{
			if (error) *error = file.errorString();
			return out;
		}
		QDomDocument doc;
		QString parseError;
		int line = 0, column = 0;
		if (!doc.setContent(&file, false, &parseError, &line, &column))
		{
			if (error) *error = QStringLiteral("%1:%2: %3").arg(line).arg(column).arg(parseError);
			return out;
		}
		for (auto node = doc.documentElement().firstChildElement(QStringLiteral("UserLang")); !node.isNull(); node = node.nextSiblingElement(QStringLiteral("UserLang")))
		{
			Definition def;
			QString reason;
			if (readDefinition(node, def, &reason) && !byName(def.name) && std::none_of(out.begin(), out.end(), [&](const Definition &existing) { return existing.name.compare(def.name, Qt::CaseInsensitive) == 0; }))
				out.append(def);
		}
		if (out.isEmpty() && error && error->isEmpty())
			*error = QStringLiteral("no new valid UserLang");
		return out;
	}

	bool importFile(const QString &path, int *added, QString *error)
	{
		auto defs = importDefinitions(path, error);
		if (defs.isEmpty())
			return false;
		// Capacity is checked before anything is appended or written — the
		// command slots of the original (IDM_LANG_USER+1 .. IDM_LANG_USER_LIMIT)
		// bound the reachable languages, and loadFile/add enforce the same
		// bound at load and creation time. Writing more than that would create
		// languages unreachable from any menu that additionally crowd out the
		// trailing existing ones after the next restart — a silent partial
		// import is not acceptable either, so the whole batch is refused
		// atomically with a distinct reason the panel can surface.
		if (_definitions.size() + defs.size() > maxCount)
		{
			if (error) *error = QStringLiteral("language limit");
			return false;
		}
		const auto before = _definitions;
		for (auto &def : defs)
		{
			def.sourcePath = defaultPath();
			_definitions.append(def);
		}
		if (!saveDefaultAppending(defs, error))
		{
			// Roll back exactly like add/replace/remove: the write was atomic
			// (freshness refusal or QSaveFile), so the pre-import in-memory state
			// still matches the disk byte for byte. A reloading rollback would
			// additionally adopt every unrelated external change — with a live
			// panel that silently realiased every positional row, and the next
			// ordinary edit landed in a neighbour's XML.
			_definitions = before;
			return false;
		}
		if (added) *added = defs.size();
		return true;
	}

	QString defaultPath() const { return _profileDir + QStringLiteral("/userDefineLang.xml"); }

	// The shared userDefineLang.xml may hold languages the user never opened
	// in the editor — legacy pre-2.0 ones included. Rewriting every node from
	// memory on any change (what the upstream wholesale rewrite does) would
	// canonicalize neighbours that were never touched: packed pre-2.0
	// payloads replaced by their converted form, udlVersion stamped 2.1,
	// legacy prefix attributes dropped, aliases renamed, inactive duplicates
	// collapsed. Writes therefore touch ONLY the target nodes: creation and
	// import append their own new nodes, editing patches the single target
	// node, removal drops the single victim — neighbours keep their original
	// structure, version, payloads, prefix attributes, aliases and
	// duplicates. QDom re-serializes the document, so byte-level formatting
	// of the file may normalize — the guarantee is structural: no neighbour
	// value, attribute, node or ordering is ever altered.
	bool saveDefaultAppending(const QVector<Definition> &added, QString *error)
	{
		if (_defaultMalformed)
		{
			if (error) *error = QStringLiteral("userDefineLang.xml is not valid XML; it was left unchanged");
			return false;
		}
		return writeMerged(defaultPath(), [&](QDomDocument &doc) {
			for (const auto &def : added)
				appendUserLang(doc, def);
			return true;
		}, error);
	}

	bool saveDefaultTarget(const Definition &def, const QString &lookupName, QString *error)
	{
		if (_defaultMalformed)
		{
			if (error) *error = QStringLiteral("userDefineLang.xml is not valid XML; it was left unchanged");
			return false;
		}
		return writeMerged(defaultPath(), [&](QDomDocument &doc) {
			auto node = findUserLang(doc, lookupName);
			if (node.isNull())
				appendUserLang(doc, def);
			else
				updateUserLangNode(doc, node, def);
			return true;
		}, error);
	}

private:
	QString _profileDir;
	bool _configured = false;
	bool _defaultMalformed = false;
	QSet<QString> _malformedFiles;
	struct Revision { bool exists = false; QByteArray hash; };
	QHash<QString, Revision> _revisions;
	quint64 _reloadSerial = 0;
	QVector<Definition> _definitions;

	void loadFile(const QString &path, bool separate)
	{
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
		{
			_revisions.insert(path, {});
			return;
		}
		const QByteArray original = file.readAll();
		_revisions.insert(path, {true, digest(original)});
		QDomDocument doc;
		if (!doc.setContent(original, false) || doc.documentElement().tagName() != QStringLiteral("NotepadPlus"))
		{
			// Bad or foreign-schema user XML is ignored for highlighting and is
			// explicitly protected: no later editor/import action may replace it
			// with a partial rewrite.
			_malformedFiles.insert(path);
			if (path == defaultPath())
				_defaultMalformed = true;
			return;
		}
		for (auto node = doc.documentElement().firstChildElement(QStringLiteral("UserLang")); !node.isNull(); node = node.nextSiblingElement(QStringLiteral("UserLang")))
		{
			Definition def;
			if (!readDefinition(node, def) || byName(def.name) || _definitions.size() >= maxCount)
				continue;
			def.sourcePath = separate ? path : defaultPath();
			_definitions.append(def);
		}
	}

	static QByteArray digest(const QByteArray &bytes)
	{
		return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
	}

	static QDomElement findUserLang(QDomDocument &doc, const QString &name)
	{
		// Targeting must agree with loadFile exactly: loading picks the first
		// node that both carries the name AND parses as a valid definition —
		// an invalid same-name node (missing Styles, KeywordLists or a name)
		// never reaches memory, so it must never receive the write or the
		// removal meant for its valid namesake either. Without the validity
		// filter an edit or delete lands in the foreign invalid node while
		// the real target keeps the stale value — and the next read still
		// skips the invalid one, so the user's change silently never applies.
		for (auto node = doc.documentElement().firstChildElement(QStringLiteral("UserLang")); !node.isNull(); node = node.nextSiblingElement(QStringLiteral("UserLang")))
			if (node.attribute(QStringLiteral("name")).compare(name, Qt::CaseInsensitive) == 0)
			{
				Definition probe;
				if (readDefinition(node, probe))
					return node;
			}
		return {};
	}

	static QDomElement ensureChild(QDomDocument &doc, QDomElement &parent, const QString &name)
	{
		auto child = parent.firstChildElement(name);
		if (child.isNull())
		{
			child = doc.createElement(name);
			parent.appendChild(child);
		}
		return child;
	}

	static void replaceTextPreserveForeignNodes(QDomDocument &doc, QDomElement &node, const QString &text, bool cdata = false)
	{
		for (auto child = node.firstChild(); !child.isNull();)
		{
			auto next = child.nextSibling();
			if (child.isText() || child.isCDATASection())
				node.removeChild(child);
			child = next;
		}
		// The value must be the FIRST child: both parsers (pugixml of the
		// original and QDom here) hand the reader exactly the first child
		// node, so a preserved foreign comment or element must never precede
		// it. Empty CDATA is a real child in both parsers (verified against
		// pugixml of this tree and Qt), which is what lets an explicitly
		// cleared list stay effective instead of resurrecting a shadowed
		// duplicate on the next read.
		const auto content = cdata ? QDomNode(doc.createCDATASection(text)) : QDomNode(doc.createTextNode(text));
		if (node.firstChild().isNull())
			node.appendChild(content);
		else
			node.insertBefore(content, node.firstChild());
	}

	static void appendUserLang(QDomDocument &doc, const Definition &def)
	{
		auto single = documentFor(def);
		auto node = single.documentElement().firstChildElement(QStringLiteral("UserLang"));
		if (doc.documentElement().isNull())
			doc.appendChild(doc.createElement(QStringLiteral("NotepadPlus")));
		doc.documentElement().appendChild(doc.importNode(node, true));
	}

	// Update only the understood schema values of an existing node. Unknown
	// attributes, foreign child elements and comments stay in the DOM; keywords
	// and styles are patched in place rather than replacing the whole language.
	static void updateUserLangNode(QDomDocument &doc, QDomElement &node, const Definition &def)
	{
		node.setAttribute(QStringLiteral("name"), def.name);
		node.setAttribute(QStringLiteral("ext"), def.extensions);
		node.setAttribute(QStringLiteral("udlVersion"), QStringLiteral("2.1"));
		auto settings = ensureChild(doc, node, QStringLiteral("Settings"));
		auto global = ensureChild(doc, settings, QStringLiteral("Global"));
		global.setAttribute(QStringLiteral("caseIgnored"), def.caseIgnored ? "yes" : "no");
		global.setAttribute(QStringLiteral("allowFoldOfComments"), def.allowFoldOfComments ? "yes" : "no");
		global.setAttribute(QStringLiteral("foldCompact"), def.foldCompact ? "yes" : "no");
		global.setAttribute(QStringLiteral("forcePureLC"), def.forcePureLC);
		global.setAttribute(QStringLiteral("decimalSeparator"), def.decimalSeparator);
		auto prefix = ensureChild(doc, settings, QStringLiteral("Prefix"));
		for (int i = 0; i < 8; ++i)
			prefix.setAttribute(QStringLiteral("Keywords%1").arg(i + 1), def.prefix[i] ? "yes" : "no");
		// The write migrates the node to udlVersion 2.1, whose reader looks at
		// Keywords1..8 only. The legacy words1..words4 attributes of a pre-2.0
		// source are the same semantic data now carried under the new names —
		// leaving them behind would emit a contradictory hybrid no writer of
		// the original produces. Any other unrecognized attribute stays
		// untouched.
		for (int i = 0; i < 4; ++i)
			prefix.removeAttribute(QStringLiteral("words%1").arg(i + 1));
		auto lists = ensureChild(doc, node, QStringLiteral("KeywordLists"));
		// Duplicated Keywords nodes — including aliased names mapping to the
		// same list — collapse at read time to the LAST occurrence that has
		// any child node (feedUserKeywordList of the original assigns as it
		// iterates but skips childless elements outright). The update must
		// patch that same effective node; with no childed occurrence the last
		// duplicate is the safe target, since writing into it makes it the
		// only childed one. Inactive duplicates and comments are preserved
		// untouched.
		QHash<int, QVector<QDomElement>> keywordNodes;
		for (auto child = lists.firstChildElement(QStringLiteral("Keywords")); !child.isNull(); child = child.nextSiblingElement(QStringLiteral("Keywords")))
		{
			const QString childName = child.attribute(QStringLiteral("name"));
			// The singular pre-2.0 Comment belongs to the COMMENTS slot as
			// much as its 2.x plural alias: it is absent from the read-time
			// id map only because reading routes it through the legacy
			// conversion instead. Patching must find it — a versioned write
			// carrying user-edited comments next to an untouched legacy
			// Comment row would let the re-read conversion shadow the edit
			// whenever the legacy row sits later in document order.
			int id = keywordIds().value(childName, -1);
			if (childName == QStringLiteral("Comment"))
				id = SCE_USER_KWLIST_COMMENTS;
			if (id >= 0)
				keywordNodes[id].append(child);
		}
		for (int i = 0; i < SCE_USER_KWLIST_TOTAL; ++i)
		{
			const auto copies = keywordNodes.value(i);
			QDomElement item;
			for (const auto &copy : copies)
				if (!copy.firstChild().isNull())
					item = copy;
			if (item.isNull() && !copies.isEmpty())
				item = copies.last();
			if (item.isNull())
			{
				item = doc.createElement(QStringLiteral("Keywords"));
				lists.appendChild(item);
			}
			// The write is always a 2.1 document, so the patched row takes the
			// canonical 2.x name: a legacy alias left in place would be a
			// hybrid no writer of the original produces — and for the singular
			// Comment it is worse than cosmetic, since the versionless-only
			// read conversion keys on that very name and would re-convert the
			// already-converted value. Inactive duplicates keep their original
			// names; reading still resolves them through the same alias map in
			// document order, where the patched node is the last childed one.
			item.setAttribute(QStringLiteral("name"), keywordNames().value(i));
			// Clearing a list that has duplicates must survive the next read:
			// a childless node would be skipped and the shadowed copy would
			// resurrect, so the explicit empty is written as an empty CDATA
			// section — a real child in both parsers with an empty value. A
			// whitespace-only value takes the same path because whitespace-only
			// text children are dropped by both parsers. Without duplicates a
			// plain childless element is exact and nothing can resurrect.
			const QString &value = def.keywords[i];
			const bool duplicates = copies.size() > 1;
			if (value.isEmpty() && !duplicates)
			{
				for (auto child = item.firstChild(); !child.isNull();)
				{
					auto next = child.nextSibling();
					if (child.isText() || child.isCDATASection())
						item.removeChild(child);
					child = next;
				}
				// Preserved foreign children must never become the list value:
				// both parsers hand the reader exactly the first child node,
				// so a surviving comment or processing instruction would be
				// read back as keyword text («word<!--keep-->» cleared without
				// this guard resurrects «keep» as a keyword). Pin explicit
				// emptiness — an empty CDATA section, a real child in both
				// parsers with an empty value — before every foreign child.
				// A truly childless element needs nothing: without duplicates
				// there is no shadowed copy that could resurrect.
				if (!item.firstChild().isNull())
					item.insertBefore(doc.createCDATASection(QString()), item.firstChild());
			}
			else if (value.isEmpty() || value.trimmed().isEmpty())
				replaceTextPreserveForeignNodes(doc, item, value, true);
			else
				replaceTextPreserveForeignNodes(doc, item, value);
		}
		auto styles = ensureChild(doc, node, QStringLiteral("Styles"));
		// WordsStyle duplicates collapse to the FIRST occurrence — addStyler
		// of the original refuses a repeated styleID — so the first node is
		// the one the reader sees and the only one the writer may patch.
		QHash<int, QDomElement> styleNodes;
		for (auto child = styles.firstChildElement(QStringLiteral("WordsStyle")); !child.isNull(); child = child.nextSiblingElement(QStringLiteral("WordsStyle")))
		{
			const int id = styleIds().value(child.attribute(QStringLiteral("name")), -1);
			if (id >= 0 && id < 24 && !styleNodes.contains(id))
				styleNodes.insert(id, child);
		}
		for (int i = 0; i < 24; ++i)
		{
			const auto &input = def.styles[i];
			auto item = styleNodes.value(i);
			if (item.isNull())
			{
				item = doc.createElement(QStringLiteral("WordsStyle"));
				item.setAttribute(QStringLiteral("name"), QString::fromLatin1(styleName(i)));
				styles.appendChild(item);
			}
			writeColourAttributes(item, input);
			item.setAttribute(QStringLiteral("colorStyle"), input.colorStyle);
			item.setAttribute(QStringLiteral("fontName"), input.fontName);
			item.setAttribute(QStringLiteral("fontStyle"), input.fontStyle);
			item.setAttribute(QStringLiteral("fontSize"), input.fontSize ? QString::number(input.fontSize) : QString());
			item.setAttribute(QStringLiteral("nesting"), input.nesting);
		}
	}

	// Serialize interacting instances through a small profile-local lock, then
	// prove that the exact bytes loaded by this Store are still current before
	// merging. Any external edit, deletion or corruption is a hard refusal.
	bool writeMerged(const QString &path, const std::function<bool(QDomDocument &)> &mutate, QString *error)
	{
		QLockFile lock(path + QStringLiteral(".lock"));
		if (!lock.tryLock(500))
		{
			if (error) *error = lock.error() == QLockFile::PermissionError ? QStringLiteral("UDL profile is not writable") : QStringLiteral("another UDL writer is active");
			return false;
		}
		const auto expected = _revisions.value(path);
		const bool exists = QFileInfo::exists(path);
		if (exists != expected.exists)
		{
			if (error) *error = exists ? QStringLiteral("UDL XML appeared externally; it was left unchanged") : QStringLiteral("UDL XML disappeared externally; nothing was written");
			return false;
		}
		QByteArray original;
		if (exists)
		{
			QFile input(path);
			if (!input.open(QIODevice::ReadOnly))
			{
				if (error) *error = input.errorString();
				return false;
			}
			original = input.readAll();
			if (digest(original) != expected.hash)
			{
				if (error) *error = QStringLiteral("UDL XML changed externally; it was left unchanged");
				return false;
			}
		}
		QDomDocument doc;
		if (exists && (!doc.setContent(original, false) || doc.documentElement().tagName() != QStringLiteral("NotepadPlus")))
		{
			if (error) *error = QStringLiteral("source UDL XML is invalid; it was left unchanged");
			return false;
		}
		if (!exists)
		{
			doc.appendChild(doc.createProcessingInstruction(QStringLiteral("xml"), QStringLiteral("version=\"1.0\" encoding=\"UTF-8\"")));
			doc.appendChild(doc.createElement(QStringLiteral("NotepadPlus")));
		}
		if (!mutate(doc))
			return false;
		const QByteArray output = doc.toByteArray(2);
		QSaveFile file(path);
		if (!file.open(QIODevice::WriteOnly))
		{
			if (error) *error = file.errorString();
			return false;
		}
		if (file.write(output) != output.size())
		{
			if (error) *error = file.errorString();
			return false;
		}
		if (!file.commit())
		{
			if (error) *error = file.errorString();
			return false;
		}
		_revisions.insert(path, {true, digest(output)});
		return true;
	}

	bool saveSeparate(int index, const QString &oldName, QString *error)
	{
		const auto *def = at(index);
		if (!def || def->sourcePath.isEmpty())
			return false;
		return writeMerged(def->sourcePath, [&](QDomDocument &doc) {
			auto node = findUserLang(doc, oldName);
			if (node.isNull())
				appendUserLang(doc, *def);
			else
				updateUserLangNode(doc, node, *def);
			return true;
		}, error);
	}

	bool removeFromSeparate(const QString &path, const QString &name, QString *error)
	{
		return writeMerged(path, [&](QDomDocument &doc) {
			auto victim = findUserLang(doc, name);
			if (!victim.isNull())
				doc.documentElement().removeChild(victim);
			return true;
		}, error);
	}

};

inline bool isCommand(int command)
{
	return command > IDM_LANG_USER && command < IDM_LANG_USER_LIMIT;
}

// UserDefineDialog::_pCurrentUserLang of the original: the live unnamed
// definition the dialog edits in its first combo row. It is never written to
// any profile file, survives closing and reopening the panel and exists
// before the panel is first opened, exactly like the always-constructed
// original dialog member. The preview runs one window per process, so one
// process-wide instance is the faithful equivalent.
inline Definition &scratch()
{
	static Definition def;
	return def;
}

inline void configureFromSettings()
{
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	Store::instance().configure(QFileInfo(settings.fileName()).absolutePath());
}

inline QByteArray keywordSetBytes(QString text)
{
	// ScintillaEditView::setUserLexer: quote-delimited multi-part keywords keep
	// their inner whitespace as vertical-tab/backspace control markers; unquoted
	// whitespace remains the token separator and quote/backslash escapes are removed.
	const QByteArray input = text.toUtf8();
	QByteArray out;
	bool inDouble = false, inSingle = false, nonWhitespace = false;
	for (int i = 0; i < input.size() && out.size() < 30719; ++i)
	{
		const char c = input[i];
		if (!inSingle && c == '"') { inDouble = !inDouble; continue; }
		if (!inDouble && c == '\'') { inSingle = !inSingle; continue; }
		if (c == '\\' && i + 1 < input.size() && (input[i + 1] == '"' || input[i + 1] == '\'' || input[i + 1] == '\\'))
		{
			out += input[++i];
			continue;
		}
		if (inDouble || inSingle)
		{
			if (c > ' ')
			{
				out += c;
				nonWhitespace = true;
			}
			else if (nonWhitespace && i > 0 && input[i - 1] != '"' && i + 1 < input.size() && input[i + 1] != '"' && input[i + 1] > ' ')
				out += inDouble ? '\v' : '\b';
			continue;
		}
		out += c;
	}
	return out;
}

// LexUser keeps its parsed vectors in process-global maps keyed by the two
// numeric properties below. The original uses the UserLangContainer and Buffer
// addresses merely as unique tokens; stable process-local small integers give
// the same isolation without depending on pointer decimal conversion.
inline uintptr_t stableUdlToken(const QString &name)
{
	static QHash<QString, uintptr_t> tokens;
	static uintptr_t next = 1;
	if (name.isEmpty())
		return 0;
	auto it = tokens.constFind(name);
	if (it != tokens.constEnd())
		return *it;
	const uintptr_t token = next++;
	tokens.insert(name, token);
	return token;
}

inline uintptr_t stableBufferToken(ScintillaEditBase &editor)
{
	quintptr key = static_cast<quintptr>(editor.send(SCI_GETDOCPOINTER));
	if (!key)
		key = reinterpret_cast<quintptr>(&editor);
	static QHash<quintptr, uintptr_t> tokens;
	static uintptr_t next = 1;
	auto it = tokens.constFind(key);
	if (it != tokens.constEnd())
		return *it;
	const uintptr_t token = next++;
	tokens.insert(key, token);
	return token;
}

// setUserLexer of the original: properties first, keyword sets in the compact
// sequence expected by LexUser, then style colours and nesting masks.
inline bool applyDefinition(ScintillaEditBase &editor, const Definition &def, bool sharedLexer = false)
{
	if (!sharedLexer)
	{
		auto *lexer = lmUserDefine.Create();
		if (!lexer)
			return false;
		editor.send(SCI_SETILEXER, 0, reinterpret_cast<intptr_t>(lexer));
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("fold"), "1");
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.isCaseIgnored"), def.caseIgnored ? "1" : "0");
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.allowFoldOfComments"), def.allowFoldOfComments ? "1" : "0");
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.foldCompact"), def.foldCompact ? "1" : "0");
		for (int i = 0; i < 8; ++i)
			editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>(QByteArray("userDefine.prefixKeywords" + QByteArray::number(i + 1)).constData()), def.prefix[i] ? "1" : "0");
		static const QHash<int, QByteArray> property = {
			{SCE_USER_KWLIST_COMMENTS, "userDefine.comments"}, {SCE_USER_KWLIST_DELIMITERS, "userDefine.delimiters"},
			{SCE_USER_KWLIST_OPERATORS1, "userDefine.operators1"}, {SCE_USER_KWLIST_NUMBER_PREFIX1, "userDefine.numberPrefix1"},
			{SCE_USER_KWLIST_NUMBER_PREFIX2, "userDefine.numberPrefix2"}, {SCE_USER_KWLIST_NUMBER_EXTRAS1, "userDefine.numberExtras1"},
			{SCE_USER_KWLIST_NUMBER_EXTRAS2, "userDefine.numberExtras2"}, {SCE_USER_KWLIST_NUMBER_SUFFIX1, "userDefine.numberSuffix1"},
			{SCE_USER_KWLIST_NUMBER_SUFFIX2, "userDefine.numberSuffix2"}, {SCE_USER_KWLIST_NUMBER_RANGE, "userDefine.numberRange"},
			{SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN, "userDefine.foldersInCode1Open"},
			{SCE_USER_KWLIST_FOLDERS_IN_CODE1_MIDDLE, "userDefine.foldersInCode1Middle"},
			{SCE_USER_KWLIST_FOLDERS_IN_CODE1_CLOSE, "userDefine.foldersInCode1Close"}
		};
		int slot = 0;
		for (int i = 0; i < SCE_USER_KWLIST_TOTAL; ++i)
		{
			const QByteArray utf8 = def.keywords[i].toUtf8();
			if (property.contains(i))
				editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>(property[i].constData()), utf8.constData());
			else
			{
				const QByteArray converted = keywordSetBytes(def.keywords[i]);
				editor.sends(SCI_SETKEYWORDS, slot++, converted.constData());
			}
		}
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.forcePureLC"), QByteArray::number(def.forcePureLC).constData());
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.decimalSeparator"), QByteArray::number(def.decimalSeparator).constData());
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.udlName"), QByteArray::number(qulonglong(stableUdlToken(def.name))).constData());
		editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("userDefine.currentBufferID"), QByteArray::number(qulonglong(stableBufferToken(editor))).constData());
	}

	// defineDocType of the original for L_USER is not a separate world: the
	// theme's Default Style — merged with the global override — owns
	// STYLE_DEFAULT first, SCI_STYLECLEARALL makes every other style inherit
	// it, and only then the UDL rows land on top. Transparent rows therefore
	// inherit the correct themed base, and fonts of a previously shown
	// language can never linger inside untouched slots.
	const auto udlOverride = NppStyleTheme::globalOverrideFlags();
	const bool dark = editor.palette().color(QPalette::Base).lightness() < 128;
	const int defaultFg = dark ? 0xdadada : 0x000000;
	const int defaultBg = dark ? 0x202020 : 0xffffff;
	NppStyleTheme::XmlStyle baseStyle;
	baseStyle.foreground = defaultFg;
	baseStyle.background = defaultBg;
	baseStyle.fontStyle = 0;
	baseStyle = NppStyleTheme::globalDefault(baseStyle);
	baseStyle.colorStyle = 3;
	NppStyleTheme::mergeGlobalOverride(baseStyle, STYLE_DEFAULT, udlOverride);
	if (baseStyle.colorStyle & 1)
		editor.send(SCI_STYLESETFORE, STYLE_DEFAULT, baseStyle.foreground);
	if (baseStyle.colorStyle & 2)
		editor.send(SCI_STYLESETBACK, STYLE_DEFAULT, baseStyle.background);
	if (!baseStyle.fontName.isEmpty())
	{
		const auto encoded = NppStyleTheme::scintillaFontName(baseStyle.fontName);
		editor.send(SCI_STYLESETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(encoded.constData()));
	}
	if (baseStyle.fontSize > 0)
		editor.send(SCI_STYLESETSIZE, STYLE_DEFAULT, baseStyle.fontSize);
	if (baseStyle.fontStyle != -1)
	{
		editor.send(SCI_STYLESETBOLD, STYLE_DEFAULT, (baseStyle.fontStyle & 1) != 0);
		editor.send(SCI_STYLESETITALIC, STYLE_DEFAULT, (baseStyle.fontStyle & 2) != 0);
		editor.send(SCI_STYLESETUNDERLINE, STYLE_DEFAULT, (baseStyle.fontStyle & 4) != 0);
	}
	if (NppStyleTheme::Store::instance().active.valid)
	{
		editor.send(SCI_STYLECLEARALL);
		for (int id = 0; id <= STYLE_MAX; ++id)
			if (id < STYLE_DEFAULT || id > STYLE_LASTPREDEFINED)
				editor.send(SCI_STYLESETEOLFILLED, id, false);
	}
	else
	{
		// No XML theme: the compile-time default base fills every style
		// manually, as before themes existed in the port.
		for (int id = 0; id <= STYLE_MAX; ++id)
			if (id < STYLE_DEFAULT || id > STYLE_LASTPREDEFINED)
			{
				editor.send(SCI_STYLESETFORE, id, defaultFg);
				editor.send(SCI_STYLESETBACK, id, defaultBg);
				editor.send(SCI_STYLESETBOLD, id, false);
				editor.send(SCI_STYLESETITALIC, id, false);
				editor.send(SCI_STYLESETUNDERLINE, id, false);
				editor.send(SCI_STYLESETEOLFILLED, id, false);
			}
	}
	for (int id = 0; id < 24; ++id)
	{
		const auto &style = def.styles[id];
		if (!style.present)
			continue;
		NppStyleTheme::XmlStyle merged;
		merged.foreground = style.foreground;
		merged.background = style.background;
		merged.colorStyle = style.colorStyle;
		merged.fontStyle = style.fontStyle;
		merged.fontSize = style.fontSize;
		merged.fontName = style.fontName;
		NppStyleTheme::mergeGlobalOverride(merged, id, udlOverride);
		// Valid negative XML colours (-1 white, -2 #FFFFFE, saturated black)
		// carry their exact COLORREF bits in the stored int — the bare >= 0
		// test cannot tell them from the inheritance sentinel, so validity is
		// resolved through the verbatim carrier: a present attribute re-parses
		// (garbage keeps the agreed inheritance), an absent/carrier-less value
		// applies when non-negative exactly as before. A global-override theme
		// colour — always positive — wins over the resolution unchanged.
		bool fgApply = false, bgApply = false;
		int fgValue = 0, bgValue = 0;
		if (!style.foregroundRaw.isNull())
		{
			int v = 0;
			if (parseColour(style.foregroundRaw, v)) { fgApply = true; fgValue = v; }
		}
		else if (style.foreground >= 0) { fgApply = true; fgValue = style.foreground; }
		if (!style.backgroundRaw.isNull())
		{
			int v = 0;
			if (parseColour(style.backgroundRaw, v)) { bgApply = true; bgValue = v; }
		}
		else if (style.background >= 0) { bgApply = true; bgValue = style.background; }
		const bool fgOverridden = merged.foreground != style.foreground;
		const bool bgOverridden = merged.background != style.background;
		if ((merged.colorStyle & 1) && (fgOverridden ? merged.foreground >= 0 : fgApply))
			editor.send(SCI_STYLESETFORE, id, fgOverridden ? uptr_t(quint32(merged.foreground)) : uptr_t(quint32(fgValue)));
		if ((merged.colorStyle & 2) && (bgOverridden ? merged.background >= 0 : bgApply))
			editor.send(SCI_STYLESETBACK, id, bgOverridden ? uptr_t(quint32(merged.background)) : uptr_t(quint32(bgValue)));
		if (merged.fontStyle != -1)
		{
			editor.send(SCI_STYLESETBOLD, id, merged.fontStyle & 1);
			editor.send(SCI_STYLESETITALIC, id, merged.fontStyle & 2);
			editor.send(SCI_STYLESETUNDERLINE, id, merged.fontStyle & 4);
		}
			if (!merged.fontName.isEmpty())
			{
				// setSpecialStyle substitutes the upstream default when the
				// host lacks the named font rather than passing it down raw.
				const auto encoded = NppStyleTheme::scintillaFontName(merged.fontName);
				editor.send(SCI_STYLESETFONT, id, reinterpret_cast<sptr_t>(encoded.constData()));
			}
			if (merged.fontSize > 0)
				editor.send(SCI_STYLESETSIZE, id, merged.fontSize);
		if (!sharedLexer)
		{
			const QByteArray key = "userDefine.nesting." + QByteArray::number(id).rightJustified(2, '0');
			editor.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>(key.constData()), QByteArray::number(style.nesting).constData());
		}
	}
	if (!sharedLexer)
	{
		editor.send(SCI_CLEARDOCUMENTSTYLE);
		editor.send(SCI_COLOURISE, 0, -1);
	}
	return true;
}

inline bool apply(ScintillaEditBase &editor, const QString &name, bool sharedLexer = false)
{
	const auto *def = Store::instance().byName(name);
	return def && applyDefinition(editor, *def, sharedLexer);
}
}
