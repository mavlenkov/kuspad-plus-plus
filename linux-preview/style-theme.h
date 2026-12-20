#pragma once

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHash>
#include <QLockFile>
#include <QTemporaryFile>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <algorithm>
#include <QStringList>
#include <QUuid>
#include <QtXml/QDomDocument>

#include <array>

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#include "ScintillaEditBase.h"
#include "autocomplete-colours.h"
#include "SciLexer.h"

// Runtime representation of the Notepad++ stylers XML schema. The document is
// kept whole in memory and is written back as XML, so unknown elements,
// comments and attributes survive edits in the user file.
namespace NppStyleTheme
{
inline constexpr int fontBold = 1, fontItalic = 2, fontUnderline = 4;
inline constexpr auto settingsKey = "Style/ThemeFile";
inline constexpr auto defaultThemeName = "Default (stylers.xml)";

inline int xmlColour(const QString &text)
{
	// Parameters.cpp::strVal/hexStrVal: an empty attribute is numeric zero,
	// while invalid text is the -1 sentinel. pugixml integer attributes share
	// the same distinction for the numeric style fields below.
	if (text.isEmpty())
		return 0;
	bool ok = false;
	const long parsed = text.toLong(&ok, 16);
	if (!ok)
		return -1;
	// Parameters.cpp keeps the high byte of the parsed value when converting
	// RRGGBB to Windows BGR, so the invalid-value sentinel -1 survives as -1.
	const unsigned long result = static_cast<unsigned long>(parsed);
	return int(((result >> 16) & 0xff) | (((result >> 8) & 0xff) << 8) | ((result & 0xff) << 16) | (result & 0xff000000ul));
}

inline QByteArray scintillaFontName(const QString &fontName)
{
	// ScintillaEditView substitutes the upstream default when XML names a font
	// absent from the host font list, rather than passing the unknown name down.
	if (!QFontDatabase::families().contains(fontName, Qt::CaseInsensitive))
		return QByteArrayLiteral("Courier New");
	return fontName.toUtf8();
}

inline QString colourXml(int colour)
{
	return QStringLiteral("%1%2%3")
		.arg((colour >> 0) & 0xff, 2, 16, QLatin1Char('0'))
		.arg((colour >> 8) & 0xff, 2, 16, QLatin1Char('0'))
		.arg((colour >> 16) & 0xff, 2, 16, QLatin1Char('0'))
		.toUpper();
}

struct XmlStyle
{
	QString name;
	int id = -1, foreground = -1, background = -1, fontStyle = -1, fontSize = -1, colorStyle = 3, keywordClass = -1;
	QString fontName, keywords;
	bool fontEnabled = false;
};

inline int keywordClassIndex(const QString &name)
{
	// getKwClassFromName of Parameters.cpp: named classes occupy the same
	// indexes as LANG_INDEX_*; a one-digit numeric class is accepted as well.
	static const QHash<QString, int> classes{
		{QStringLiteral("instre1"), 0}, {QStringLiteral("instre2"), 1},
		{QStringLiteral("type1"), 2}, {QStringLiteral("type2"), 3}, {QStringLiteral("type3"), 4},
		{QStringLiteral("type4"), 5}, {QStringLiteral("type5"), 6}, {QStringLiteral("type6"), 7}, {QStringLiteral("type7"), 8},
		{QStringLiteral("substyle1"), 9}, {QStringLiteral("substyle2"), 10}, {QStringLiteral("substyle3"), 11},
		{QStringLiteral("substyle4"), 12}, {QStringLiteral("substyle5"), 13}, {QStringLiteral("substyle6"), 14},
		{QStringLiteral("substyle7"), 15}, {QStringLiteral("substyle8"), 16}
	};
	if (name.size() == 1 && name.at(0) >= QLatin1Char('0') && name.at(0) <= QLatin1Char('8'))
		return name.at(0).unicode() - QLatin1Char('0').unicode();
	return classes.value(name, -1);
}

struct Theme
{
	QString name, path;
	QDomDocument document;
	QHash<QString, XmlStyle> globals;
	QHash<QString, QHash<int, XmlStyle>> lexers;
	// The ext attribute of every LexerType — the USER extension list of the
	// original LexerStyler (space separated, empty when the row never got
	// one). It is user data of the theme XML exactly like the keywords text.
	QHash<QString, QString> lexerExts;
	// The desc attribute of every LexerType — the display name the original
	// SortLexersInAlphabeticalOrder compares. Needed wherever a scan over
	// lexers must be deterministic: QHash iteration order is random per
	// process, the original order never is.
	QHash<QString, QString> lexerDescs;
	// findByID(STYLE_DEFAULT) of the original is a positional scan: the FIRST
	// WidgetStyle with styleID 32 in XML document order, raw and unmerged —
	// even when its name is not "Default Style" and even when names or ids
	// duplicate. Captured here at parse time because the keyed hashes below
	// remember neither document order nor duplicate rows.
	bool hasDefaultStyleRow = false;
	XmlStyle defaultStyleRow;
	bool valid = false;
};

// Byte-exact state of the user-writable target at the moment this instance
// loaded the theme. Existence and link-ness are part of the state: recreating
// a deleted file or replacing an externally installed symlink is as much a
// stale write as overwriting different XML bytes.
struct TargetRevision
{
	bool exists = false, symlink = false, regular = false, readable = false;
	bool parentExists = false, parentSymlink = false;
	QByteArray hash;
	QString parentCanonical;
};

inline QByteArray revisionDigest(const QByteArray &bytes)
{
	return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

inline TargetRevision readTargetRevision(const QString &path)
{
	TargetRevision revision;
	const QFileInfo info(path);
	revision.symlink = info.isSymLink();
	// QFileInfo::exists follows a link and therefore reports false for a
	// broken one. A dangling link is still an existing directory entry and
	// must never be silently replaced by a stale configurator write.
	revision.exists = revision.symlink || info.exists();
	revision.regular = !revision.symlink && info.isFile();
	const QFileInfo parent(info.absolutePath());
	revision.parentExists = parent.exists();
	revision.parentSymlink = parent.isSymLink();
	revision.parentCanonical = parent.canonicalFilePath();
	if (!revision.exists || revision.symlink || !revision.regular)
		return revision;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return revision;
	const QByteArray bytes = file.readAll();
	revision.readable = file.error() == QFileDevice::NoError;
	revision.hash = revisionDigest(bytes);
	return revision;
}

inline bool sameTargetRevision(const TargetRevision &a, const TargetRevision &b)
{
	return a.exists == b.exists && a.symlink == b.symlink && a.regular == b.regular &&
		a.readable == b.readable && a.parentExists == b.parentExists &&
		a.parentSymlink == b.parentSymlink && a.parentCanonical == b.parentCanonical && a.hash == b.hash;
}

inline QString normalized(const QString &name)
{
	return name.trimmed().toCaseFolded();
}

// pugixml string_to_integer semantics of the original NppXml::intAttribute:
// leading whitespace and sign, a 0x prefix selects hex, leading zeros stay
// decimal ("08" is eight, never an octal error), overflow CLAMPS to the int
// range instead of truncating (4294967296 becomes INT_MAX, never the 0 a
// narrowing cast would produce — a dead huge row, not a corrupted DEFAULT).
// One deliberate divergence, because upstream's is data corruption: pugixml
// reads a digit-less value ("abc", "0x", "-") as zero, which for styleID is
// the DEFAULT row of the lexer. Garbage here parses as ABSENT instead, so a
// malformed hand-written theme can never rewrite style 0.
inline int xmlIntAttributeImpl(const QByteArray &raw, int digitless, int *digitsOut = nullptr)
{
	int pos = (raw.startsWith('+') || raw.startsWith('-')) ? 1 : 0;
	const bool negative = pos == 1 && raw.startsWith('-');
	int base = 10;
	if (raw.mid(pos).startsWith("0x") || raw.mid(pos).startsWith("0X"))
	{
		base = 16;
		pos += 2;
	}
	int digits = 0;
	qint64 value = 0;
	const qint64 limit = negative ? qint64(1) + INT_MAX : qint64(INT_MAX);
	bool clamped = false;
	for (int i = pos; i < raw.size(); ++i)
	{
		const char c = raw.at(i);
		int digit = -1;
		if (c >= '0' && c <= '9')
			digit = c - '0';
		else if (base == 16 && c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else if (base == 16 && c >= 'A' && c <= 'F')
			digit = c - 'A' + 10;
		if (digit < 0 || digit >= base)
			break;
		++digits;
		if (!clamped)
		{
			value = value * base + digit;
			if (value > limit)
			{
				value = limit;
				clamped = true;
			}
		}
	}
	if (digitsOut)
		*digitsOut = digits;
	if (!digits)
		return digitless;
	// -0 is 0; negative INT_MIN exactly is representable through the unsigned
	// mirror of the original — the clamp above already bounded the magnitude.
	return static_cast<int>(negative ? -value : value);
}

inline int xmlIntAttribute(const QDomElement &element, const QString &name, int fallback)
{
	if (!element.hasAttribute(name))
		return fallback;
	return xmlIntAttributeImpl(element.attribute(name).toUtf8().trimmed(), fallback);
}

// Validity-exposing variant for the numeric-twin guard of the model merge:
// styleID 0 IS a legitimate WordsStyle key (71 lexers of the real model
// carry styleID="0" rows), so every numerically valid zero spelling —
// "0", "00", "0x0", signed zeros — must meet the decimal model row like
// any other number. Garbage, empty and digitless-after-prefix spellings
// ("abc", "", "0x") yield no digits in the pugixml scan and must never
// occupy the zero slot.
inline bool xmlIntAttributeValid(const QDomElement &element, const QString &name, int &value)
{
	if (!element.hasAttribute(name))
		return false;
	int digits = 0;
	const int parsed = xmlIntAttributeImpl(element.attribute(name).toUtf8().trimmed(), 0, &digits);
	if (!digits)
		return false;
	value = parsed;
	return true;
}

// Same pugixml numeric semantics for the non-destructive numeric fields
// (colorStyle/fontStyle/fontSize): there a present-but-nonnumeric value —
// empty text included — is the real ZERO of the original, never the
// fallback, because zero only switches features off instead of rewriting an
// unrelated row the way a zero styleID would.
inline int xmlIntAttributeOrZero(const QDomElement &element, const QString &name, int fallback)
{
	if (!element.hasAttribute(name))
		return fallback;
	return xmlIntAttributeImpl(element.attribute(name).toUtf8().trimmed(), 0);
}

// The keyword payload of a WordsStyle is the value of its FIRST text-type
// child node (text or CDATA). This is close to, but deliberately not
// identical with, the original's NppXml::firstChild + getValue: upstream
// reads the first child WHATEVER it is — a leading comment or foreign
// element would be read as keywords there — and writes back onto the last
// child node, potentially overwriting a foreign node. Both are data
// corruption for hand-written mixed XML and are not copied: here only
// text-type nodes carry keywords, comments and foreign child elements are
// never read as payload, never overwritten and never duplicated.
// QDomElement::text() is equally unacceptable — it concatenates every
// descendant text, so foreign child content would silently join the user
// keyword list and round-trip into it on the next edit.
inline QString wordsStyleText(const QDomElement &element)
{
	for (auto node = element.firstChild(); !node.isNull(); node = node.nextSibling())
		if (node.isText() || node.isCDATASection())
			return node.nodeValue();
	return {};
}

inline void readStyle(XmlStyle &style, const QDomElement &element)
{
	style.name = element.attribute(QStringLiteral("name"));
	style.id = xmlIntAttribute(element, QStringLiteral("styleID"), -1);
	style.colorStyle = xmlIntAttributeOrZero(element, QStringLiteral("colorStyle"), 3);
	// A present but empty numeric attribute parses as zero in the original;
	// only a missing attribute is STYLE_NOT_USED (-1). Zero is meaningful for
	// fontStyle: it explicitly clears bold/italic/underline after STYLE_CLEARALL.
	style.fontStyle = xmlIntAttributeOrZero(element, QStringLiteral("fontStyle"), -1);
	style.fontSize = xmlIntAttributeOrZero(element, QStringLiteral("fontSize"), -1);
	style.fontName = element.attribute(QStringLiteral("fontName"));
	style.fontEnabled = element.hasAttribute(QStringLiteral("fontName"));
	style.keywordClass = keywordClassIndex(element.attribute(QStringLiteral("keywordClass")));
	// makeStyle consumes only non-empty WordsStyle text as the user-keyword
	// prefix; the element itself is otherwise left untouched in the XML.
	style.keywords = wordsStyleText(element);
	// Keep the raw colour even when a colorStyle bit is off. Upstream uses the
	// bit only at application time for lexer styles; most GlobalStyles widgets
	// read the stored colour directly regardless of that bit.
	style.foreground = element.hasAttribute(QStringLiteral("fgColor")) ? xmlColour(element.attribute(QStringLiteral("fgColor"))) : -1;
	style.background = element.hasAttribute(QStringLiteral("bgColor")) ? xmlColour(element.attribute(QStringLiteral("bgColor"))) : -1;
}

// One later row merged into the accumulated state of the same styleID,
// following the application order of the original: each channel moves only
// when the later row would APPLY it — a colour needs both the attribute and
// its colorStyle bit, a font name must be non-empty, a size positive, a
// fontStyle merely present (zero is a real clear). Channels the later row
// does not apply stay exactly where the earlier rows put them.
inline void mergeStyleRow(XmlStyle &accumulated, const XmlStyle &later)
{
	// setSpecialStyle of the original sends the colour whenever the bit is
	// set — the raw -1 sentinel included — so the bit alone decides whether
	// the row applies the channel, never the value.
	if (later.colorStyle & 1)
	{
		accumulated.foreground = later.foreground;
		accumulated.colorStyle |= 1;
	}
	if (later.colorStyle & 2)
	{
		accumulated.background = later.background;
		accumulated.colorStyle |= 2;
	}
	if (!later.fontName.isEmpty())
	{
		accumulated.fontName = later.fontName;
		accumulated.fontEnabled = true;
	}
	if (later.fontSize > 0)
		accumulated.fontSize = later.fontSize;
	if (later.fontStyle != -1)
		accumulated.fontStyle = later.fontStyle;
	if (later.keywordClass != -1)
		accumulated.keywordClass = later.keywordClass;
	if (!later.keywords.isEmpty())
		accumulated.keywords = later.keywords;
	if (!later.name.isEmpty())
		accumulated.name = later.name;
}

inline bool parseDocument(const QDomDocument &document, Theme &theme)
{
	theme = Theme();
	const auto root = document.documentElement();
	if (root.tagName() != QLatin1String("NotepadPlus"))
		return false;
	const auto lexerStyles = root.firstChildElement(QStringLiteral("LexerStyles"));
	const auto globalStyles = root.firstChildElement(QStringLiteral("GlobalStyles"));
	if (lexerStyles.isNull() || globalStyles.isNull())
		return false;
	QSet<QString> seenLexers;
	for (auto lexer = lexerStyles.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
	{
		const auto lexerName = lexer.attribute(QStringLiteral("name"));
		if (lexerName.isEmpty())
			continue;
		// One lexer row is ACTIVE per EXACT name — getLexerStylerByName of
		// the original compares with wcscmp, so "CPP" is a different lexer
		// from "cpp", never its shadow. Only exact-name duplicates collapse
		// to the first occurrence; such rows stay in the XML untouched — they
		// are foreign data, never lost — but they drive nothing, because
		// editing them could never produce a visible effect.
		if (seenLexers.contains(lexerName))
			continue;
		seenLexers.insert(lexerName);
		theme.lexerExts.insert(lexerName, lexer.attribute(QStringLiteral("ext")));
		theme.lexerDescs.insert(lexerName, lexer.attribute(QStringLiteral("desc")));
		auto &styles = theme.lexers[lexerName];
		for (auto element = lexer.firstChildElement(QStringLiteral("WordsStyle")); !element.isNull(); element = element.nextSiblingElement(QStringLiteral("WordsStyle")))
		{
			XmlStyle style;
			readStyle(style, element);
			if (style.id < 0)
				continue;
			if (!styles.contains(style.id))
			{
				styles.insert(style.id, style);
				continue;
			}
			// Duplicate styleID rows of one lexer: the original applies every
			// row in document order and Scintilla accumulates, so a later row
			// overrides exactly the attributes it would itself apply — never
			// erasing an earlier attribute with its own absence.
			mergeStyleRow(styles[style.id], style);
		}
	}
	for (auto element = globalStyles.firstChildElement(QStringLiteral("WidgetStyle")); !element.isNull(); element = element.nextSiblingElement(QStringLiteral("WidgetStyle")))
	{
		XmlStyle style;
		readStyle(style, element);
		// Positional before the keyed insert: duplicates of either the name
		// or the id never shadow the first occurrence for this capture.
		if (style.id == STYLE_DEFAULT && !theme.hasDefaultStyleRow)
		{
			theme.hasDefaultStyleRow = true;
			theme.defaultStyleRow = style;
		}
		if (!theme.globals.contains(style.name))
			theme.globals.insert(style.name, style);
	}
	theme.document = document;
	theme.valid = true;
	return true;
}

// updateStylesXml of the original Parameters.cpp for the Linux layout.
// The upstream merge exists because user theme copies age while the
// application gains languages and styles: with the model gated strictly
// newer, missing WidgetStyle/LexerType elements are cloned and missing
// attributes are added — user values, even intentionally blank ones, are
// never overwritten. The port inherits the semantics with two deliberate,
// documented deviations:
//   * the write-back is NOT immediate. Upstream persists the merged user
//     file at load time; the port merges in memory only, and the merged
//     content reaches the disk exclusively through an explicit save in
//     the Style Configurator, serialized by the same baseline/lock race
//     protection every other theme write uses. A read-only installation
//     bank file is therefore never touched, and a crashed or cancelled
//     session leaves bytes exactly as they were.
//   * the filesystem-mtime pre-filter (modelFileLastModifiedDate) is
//     dropped. In the Linux layout the model ships inside the read-only
//     installation, so its mtime is package-installation noise unrelated
//     to content. The modelDate attribute gate is the real versioning
//     gate upstream too; the mtime check there only ever skips work, so
//     dropping it changes cost, never correctness.
// The langs half of upstream updateFromModelXml is NOT APPLICABLE to the
// port at all: there is no user langs.xml — keyword/comment/extension
// data of built-in languages are compile-time tables regenerated from the
// bundled langs.model.xml at build time, so package updates propagate
// them to every user with no merge machinery, and the user halves of
// keywords/ext live inside the theme XML where this very merge covers
// them. Verified: no runtime path of the port ever opens a langs.xml.
inline void mergeModelStylesXml(QDomDocument &userDocument, const QDomDocument &modelDocument, const QString &userPath)
{
	auto rootUser = userDocument.documentElement();
	const auto rootModel = modelDocument.documentElement();
	if (rootUser.isNull() || rootModel.isNull() || rootUser.tagName() != QStringLiteral("NotepadPlus") || rootModel.tagName() != QStringLiteral("NotepadPlus"))
		return;
	// XML integer attributes are read through the same pugixml-faithful
	// parser the rest of the port uses: hex 0x prefixes, signs, partial
	// parses and clamping — a hex modelDate or a hex styleID must not be
	// misread as zero and thereby either force a wrong merge or duplicate
	// a keyed row. Plain QString::toInt has neither the prefix nor the
	// partial-parse semantics and is never correct here.
	const int vModel = xmlIntAttribute(rootModel, QStringLiteral("modelDate"), 0);
	if (vModel == 0)
		return;  // a model without modelDate never updates anything — upstream rule
	const int vUser = xmlIntAttribute(rootUser, QStringLiteral("modelDate"), 0);
	if (vUser >= vModel)
		return;  // already current — the idempotency gate

	auto mainUser = rootUser.firstChildElement(QStringLiteral("LexerStyles"));
	const auto mainModel = rootModel.firstChildElement(QStringLiteral("LexerStyles"));
	const auto gsUser = rootUser.firstChildElement(QStringLiteral("GlobalStyles"));
	const auto gsModel = rootModel.firstChildElement(QStringLiteral("GlobalStyles"));
	// The applicability gate is strict on purpose, unlike the upstream
	// ordering: there the user file is stamped contemporary BEFORE the
	// structure checks, so even a structurally unmergeable file is marked
	// current. Here nothing is stamped unless the merge can actually apply
	// — a partial or foreign model (no LexerStyles/GlobalStyles pair on
	// either side) must never masquerade the user copy as up to date.
	if (mainUser.isNull() || mainModel.isNull() || gsUser.isNull() || gsModel.isNull())
		return;
	rootUser.setAttribute(QStringLiteral("modelDate"), vModel);

	// useDefaultColors of the original: every theme EXCEPT the plain
	// stylers.xml repaints added rows with the theme's own Default Style
	// colours, so a dark theme never gains glaring white default rows.
	const bool useDefaultColors = !userPath.endsWith(QLatin1String("stylers.xml"));

	const auto cloneInto = [&](QDomElement userParent, const QDomNode &modelNode) {
		return userParent.appendChild(userDocument.importNode(modelNode, true)).toElement();
	};

	// --- GlobalStyles WidgetStyle rows ---
	QString defaultFg, defaultBg;
	{
		const auto widgetKeyOf = [](const QDomElement &widget) {
			// intAttribute of the original — hex prefixes included: a
			// styleID="0x20" widget IS the numeric key 32 and must meet the
			// decimal model row instead of being duplicated by name.
			const int styleID = xmlIntAttribute(widget, QStringLiteral("styleID"), 0);
			if (styleID > 0 && styleID <= 256)
				return QString::number(styleID);
			return widget.attribute(QStringLiteral("name"));
		};
		QHash<QString, QDomElement> userWidgets;
		for (auto widget = gsUser.firstChildElement(QStringLiteral("WidgetStyle")); !widget.isNull(); widget = widget.nextSiblingElement(QStringLiteral("WidgetStyle")))
		{
			const QString key = widgetKeyOf(widget);
			if (!key.isEmpty())
			{
				userWidgets.insert(key, widget);  // upstream last-write-wins
				if (key == QStringLiteral("32"))
				{
					defaultFg = widget.attribute(QStringLiteral("fgColor"));
					defaultBg = widget.attribute(QStringLiteral("bgColor"));
				}
			}
		}
		for (auto modelWidget = gsModel.firstChildElement(QStringLiteral("WidgetStyle")); !modelWidget.isNull(); modelWidget = modelWidget.nextSiblingElement(QStringLiteral("WidgetStyle")))
		{
			const QString key = widgetKeyOf(modelWidget);
			if (key.isEmpty())
				continue;
			const auto found = userWidgets.constFind(key);
			if (found != userWidgets.constEnd())
			{
				// Missing attributes are added; present ones — even blank —
				// are intentional user data and are never overwritten.
				const auto attributes = modelWidget.attributes();
				for (int i = 0; i < attributes.count(); ++i)
				{
					const auto attr = attributes.item(i).toAttr();
					if (!found->hasAttribute(attr.nodeName()))
					{
						QString value = attr.nodeValue();
						// Upstream writes the theme default even when it is
						// EMPTY — an explicitly blank source colour is a
						// value, not an absence.
						if (useDefaultColors && attr.nodeName() == QStringLiteral("fgColor"))
							value = defaultFg;
						else if (useDefaultColors && attr.nodeName() == QStringLiteral("bgColor"))
							value = defaultBg;
						QDomElement userWidget = found.value();
						userWidget.setAttribute(attr.nodeName(), value);
					}
				}
			}
			else
			{
				auto clone = cloneInto(gsUser, modelWidget);
				if (useDefaultColors)
				{
					if (clone.hasAttribute(QStringLiteral("fgColor")))
						clone.setAttribute(QStringLiteral("fgColor"), defaultFg);
					if (clone.hasAttribute(QStringLiteral("bgColor")))
						clone.setAttribute(QStringLiteral("bgColor"), defaultBg);
				}
			}
		}
	}

	// --- LexerType rows, with the upstream javascript.js colour mapping ---
	QHash<QString, QDomElement> userLexers;
	for (auto lexer = mainUser.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
	{
		const QString name = lexer.attribute(QStringLiteral("name"));
		if (!name.isEmpty())
			userLexers.insert(name, lexer);  // upstream last-write-wins
	}
	// The DOTJS rows of the split javascript.js lexer inherit the user's
	// colours of the corresponding EMBEDDED javascript rows. The pairs are
	// the upstream mapping IN THE EXACT UPSTREAM CALL ORDER with upstream
	// last-write-wins semantics — styleID 19 is fed from embedded 47 first
	// and overwritten by embedded 44 when the user theme has both rows.
	static const QList<QPair<QString, QString>> dotJsFeedOrder = {
		{QStringLiteral("11"), QStringLiteral("41")}, {QStringLiteral("4"), QStringLiteral("45")},
		{QStringLiteral("16"), QStringLiteral("46")}, {QStringLiteral("5"), QStringLiteral("47")},
		{QStringLiteral("19"), QStringLiteral("47")}, {QStringLiteral("6"), QStringLiteral("48")},
		{QStringLiteral("20"), QStringLiteral("48")}, {QStringLiteral("7"), QStringLiteral("49")},
		{QStringLiteral("10"), QStringLiteral("50")}, {QStringLiteral("14"), QStringLiteral("52")},
		{QStringLiteral("1"), QStringLiteral("42")}, {QStringLiteral("2"), QStringLiteral("43")},
		{QStringLiteral("3"), QStringLiteral("44")}, {QStringLiteral("15"), QStringLiteral("44")},
		{QStringLiteral("17"), QStringLiteral("44")}, {QStringLiteral("18"), QStringLiteral("44")},
		{QStringLiteral("19"), QStringLiteral("44")}, {QStringLiteral("128"), QStringLiteral("200")},
		{QStringLiteral("129"), QStringLiteral("201")}, {QStringLiteral("130"), QStringLiteral("202")},
		{QStringLiteral("131"), QStringLiteral("203")}, {QStringLiteral("132"), QStringLiteral("204")},
		{QStringLiteral("133"), QStringLiteral("205")}, {QStringLiteral("134"), QStringLiteral("206")},
		{QStringLiteral("135"), QStringLiteral("207")},
	};
	for (auto modelLexer = mainModel.firstChildElement(QStringLiteral("LexerType")); !modelLexer.isNull(); modelLexer = modelLexer.nextSiblingElement(QStringLiteral("LexerType")))
	{
		const QString lexerName = modelLexer.attribute(QStringLiteral("name"));
		if (lexerName.isEmpty())
			continue;
		// Colours of the user's embedded javascript rows, harvested only
		// when the model row is the split dot-js lexer — upstream logic.
		QHash<QString, QHash<QString, QString>> dotJsColours;
		if (lexerName == QStringLiteral("javascript.js") && userLexers.contains(QStringLiteral("javascript")))
		{
			const auto embedded = userLexers.value(QStringLiteral("javascript"));
			for (auto row = embedded.firstChildElement(QStringLiteral("WordsStyle")); !row.isNull(); row = row.nextSiblingElement(QStringLiteral("WordsStyle")))
			{
				const QString id = row.attribute(QStringLiteral("styleID"));
				for (const auto &pair : dotJsFeedOrder)
					if (pair.second == id)
					{
						if (row.hasAttribute(QStringLiteral("fgColor")))
							dotJsColours[pair.first][QStringLiteral("fgColor")] = row.attribute(QStringLiteral("fgColor"));
						if (row.hasAttribute(QStringLiteral("bgColor")))
							dotJsColours[pair.first][QStringLiteral("bgColor")] = row.attribute(QStringLiteral("bgColor"));
					}
			}
		}
		const auto repaintWithDefaults = [&](QDomElement row) {
			if (!useDefaultColors)
				return;
			QString newFg = defaultFg, newBg = defaultBg;
			const QString id = row.attribute(QStringLiteral("styleID"));
			const auto mapped = dotJsColours.constFind(id);
			if (mapped != dotJsColours.constEnd())
			{
				if (mapped->contains(QStringLiteral("fgColor")))
					newFg = mapped->value(QStringLiteral("fgColor"));
				if (mapped->contains(QStringLiteral("bgColor")))
					newBg = mapped->value(QStringLiteral("bgColor"));
			}
			if (row.hasAttribute(QStringLiteral("fgColor")))
				row.setAttribute(QStringLiteral("fgColor"), newFg);
			if (row.hasAttribute(QStringLiteral("bgColor")))
				row.setAttribute(QStringLiteral("bgColor"), newBg);
		};

		const auto userFound = userLexers.constFind(lexerName);
		if (userFound == userLexers.constEnd())
		{
			// The whole lexer is new to the user file — clone it wholesale.
			// The repaint is upstream-exact, including the quirk: newFg/newBg
			// live OUTSIDE the row loop, so once a mapped row replaces them
			// the colour STICKS to every following unmapped row until the
			// next mapped row replaces it again — it never falls back to the
			// theme default mid-lexer.
			auto clone = cloneInto(mainUser, modelLexer);
			if (useDefaultColors)
			{
				QString newFg = defaultFg, newBg = defaultBg;
				for (auto row = clone.firstChildElement(QStringLiteral("WordsStyle")); !row.isNull(); row = row.nextSiblingElement(QStringLiteral("WordsStyle")))
				{
					const QString id = row.attribute(QStringLiteral("styleID"));
					const auto mapped = dotJsColours.constFind(id);
					if (!id.isEmpty() && mapped != dotJsColours.constEnd())
					{
						if (row.hasAttribute(QStringLiteral("fgColor")) && mapped->contains(QStringLiteral("fgColor")))
							newFg = mapped->value(QStringLiteral("fgColor"));
						if (row.hasAttribute(QStringLiteral("bgColor")) && mapped->contains(QStringLiteral("bgColor")))
							newBg = mapped->value(QStringLiteral("bgColor"));
					}
					if (row.hasAttribute(QStringLiteral("fgColor")))
						row.setAttribute(QStringLiteral("fgColor"), newFg);
					if (row.hasAttribute(QStringLiteral("bgColor")))
						row.setAttribute(QStringLiteral("bgColor"), newBg);
				}
			}
			continue;
		}
		const QDomElement userLexer = userFound.value();
		QHash<QString, QDomElement> userRows;
		QHash<int, QDomElement> userRowsNumeric;
		for (auto row = userLexer.firstChildElement(QStringLiteral("WordsStyle")); !row.isNull(); row = row.nextSiblingElement(QStringLiteral("WordsStyle")))
		{
			const QString id = row.attribute(QStringLiteral("styleID"));
			if (!id.isEmpty())
			{
				userRows.insert(id, row);  // upstream last-write-wins
				int numeric = 0;
				if (xmlIntAttributeValid(row, QStringLiteral("styleID"), numeric))
					userRowsNumeric.insert(numeric, row);  // valid zeros included, garbage never
			}
		}
		for (auto modelRow = modelLexer.firstChildElement(QStringLiteral("WordsStyle")); !modelRow.isNull(); modelRow = modelRow.nextSiblingElement(QStringLiteral("WordsStyle")))
		{
			const QString id = modelRow.attribute(QStringLiteral("styleID"));
			if (id.isEmpty())
				continue;
			auto rowFound = userRows.constFind(id);
			if (rowFound == userRows.constEnd())
			{
				// The upstream key is the literal string — but cloning a
				// decimal model row next to the user's hex spell of the SAME
				// numeric style would silently shadow the user colours in
				// application order. A numeric twin is therefore treated as
				// the existing row: it gains the missing attributes and no
				// clone is ever made for it.
				int modelNumeric = 0;
				const auto numericTwin = xmlIntAttributeValid(modelRow, QStringLiteral("styleID"), modelNumeric)
					? userRowsNumeric.constFind(modelNumeric) : userRowsNumeric.constEnd();
				if (numericTwin != userRowsNumeric.constEnd())
					rowFound = userRows.constFind(numericTwin.value().attribute(QStringLiteral("styleID")));
			}
			if (rowFound == userRows.constEnd())
			{
				auto clone = cloneInto(userLexer, modelRow);
				repaintWithDefaults(clone);
				continue;
			}
			const auto attributes = modelRow.attributes();
			for (int i = 0; i < attributes.count(); ++i)
			{
				const auto attr = attributes.item(i).toAttr();
				if (rowFound->hasAttribute(attr.nodeName()))
					continue;  // user data, even intentionally blank — never overwritten
				QString value = attr.nodeValue();
				if (useDefaultColors)
				{
					QString newFg = defaultFg, newBg = defaultBg;
					const auto mapped = dotJsColours.constFind(id);
					if (mapped != dotJsColours.constEnd())
					{
						if (mapped->contains(QStringLiteral("fgColor")))
							newFg = mapped->value(QStringLiteral("fgColor"));
						if (mapped->contains(QStringLiteral("bgColor")))
							newBg = mapped->value(QStringLiteral("bgColor"));
					}
					if (attr.nodeName() == QStringLiteral("fgColor"))
						value = newFg;
					else if (attr.nodeName() == QStringLiteral("bgColor"))
						value = newBg;
				}
				QDomElement userRow = rowFound.value();
				userRow.setAttribute(attr.nodeName(), value);
			}
		}
	}
	// The upstream tail: the searchResult LexerType is ALWAYS moved to the
	// end of LexerStyles after the merge, regardless of where it appeared
	// in the user XML or where freshly cloned lexers were appended.
	QDomElement searchResult;
	for (auto lexer = mainUser.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
		if (lexer.attribute(QStringLiteral("name")) == QStringLiteral("searchResult"))
		{
			searchResult = lexer;
			break;
		}
	if (!searchResult.isNull())
	{
		mainUser.removeChild(searchResult);
		mainUser.appendChild(searchResult);
	}
}

// Structural truth test of a would-be model document: complete parse,
// styler root, nonzero modelDate and the LexerStyles/GlobalStyles pair.
// Exposed for the regression probe — the merge never accepts less.
inline bool isValidModelDocument(const QDomDocument &document)
{
	const auto root = document.documentElement();
	if (root.isNull() || root.tagName() != QStringLiteral("NotepadPlus"))
		return false;
	if (xmlIntAttribute(root, QStringLiteral("modelDate"), 0) == 0)
		return false;
	return !root.firstChildElement(QStringLiteral("LexerStyles")).isNull() && !root.firstChildElement(QStringLiteral("GlobalStyles")).isNull();
}

// The model the merge reads: the verbatim stylers.model.xml copy of the
// read-only installation bank. Loaded raw once per process — never through
// loadFile, so no recursion is possible — and absent/invalid/missing-model
// situations degrade to an empty document, which the merge quietly skips.
// Defined after Store; loadFile only needs the declaration.
inline QDomDocument modelStylesDocument();

inline bool loadFile(const QString &path, Theme &theme)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return false;
	QDomDocument document;
	if (!document.setContent(&file))
		return false;
	// updateFromModelXml(ConfXml::styles) of the original, in memory only:
	// an outdated user copy gains the missing languages/styles of the
	// current model before parsing, so the editor and the configurator
	// both see them. Nothing is written back here — the bytes on disk
	// change exclusively through the explicit race-protected save.
	mergeModelStylesXml(document, modelStylesDocument(), path);
	if (!parseDocument(document, theme))
		return false;
	theme.path = path;
	theme.name = QFileInfo(path).completeBaseName();
	return true;
}

inline QDomElement firstElement(QDomDocument &document, const QString &rootName, const QString &elementName)
{
	auto root = document.documentElement();
	if (root.isNull())
		root = document.appendChild(document.createElement(QStringLiteral("NotepadPlus"))).toElement();
	auto group = root.firstChildElement(rootName);
	if (group.isNull())
		group = root.appendChild(document.createElement(rootName)).toElement();
	return group.firstChildElement(elementName);
}

// The ini path never changes during the process, and resolving it once —
// early, while the profile is healthy — is a correctness requirement, not a
// micro-optimization: even a bare QSettings CONSTRUCTOR in a blocked window
// already reloads the unreadable file and thereby hollows the shared cache
// (proven by spike), so the refusal path must never construct one.
inline const QString &settingsFilePath()
{
	static const QString path = [] {
		const QSettings probe(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		return probe.fileName();
	}();
	return path;
}

// The ONE safe read of the real ini: the outcome is trustworthy or the
// call fails — never a confusion of an unreadable file with an empty one.
// An absent file is a success with empty bytes (the first save creates
// it), and so is an empty readable one; an existing file — a dangling
// symlink included — is owed a successful open AND a clean readAll, with
// file.error() == NoError verified exactly like readTargetRevision.
inline bool readSettingsBytesSafely(QByteArray *bytes)
{
	bytes->clear();
	const QString path = settingsFilePath();
	const QFileInfo info(path);
	if (!info.exists() && !info.isSymLink())
		return true;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return false;
	*bytes = file.readAll();
	return file.error() == QFileDevice::NoError;
}

// The persisted theme selection owes the same honesty as the override
// flags, and the truth about it is read with Qt's OWN escaping semantics:
// the file bytes are copied to a private randomly-named file and parsed by
// a throwaway QSettings — outside the shared cache, with no hand-rolled
// parser. A hand parser comparing raw bytes misreads every value Qt had to
// quote or escape (a comma in the theme name is legitimate and quoted, a
// quote or backslash is escaped), and a rollback fed with raw text would
// re-escape it into garbage the original never wrote.
inline bool readIniValueFromDisk(const QString &key, QString *value, bool *present)
{
	*present = false;
	QByteArray bytes;
	if (!readSettingsBytesSafely(&bytes))
		return false;
	// An empty readable ini is not a read failure — it is simply a profile
	// without any keys yet.
	if (bytes.isEmpty())
		return true;
	QTemporaryFile copy(QDir::temp().filePath(QStringLiteral("npp-ini-read-XXXXXX.ini")));
	if (!copy.open())
		return false;
	if (copy.write(bytes) != bytes.size() || !copy.flush())
		return false;
	QString result;
	bool found = false;
	bool ok = false;
	{
		// The destructor must run before the copy is removed; the status is
		// checked so a malformed copy is a read failure, not a silent absence.
		const QSettings reader(copy.fileName(), QSettings::IniFormat);
		found = reader.contains(key);
		if (found)
			result = reader.value(key).toString();
		ok = reader.status() == QSettings::NoError;
	}
	if (!ok)
		return false;
	*present = found;
	if (found)
		*value = result;
	return true;
}

// The ini usability preflight — run UNDER the write lock BEFORE any
// QSettings modification of the save. The check reads the real file
// directly, never through the settings cache: when the profile path is a
// directory or any other unsuitable object, when an existing file cannot be
// read, or when the keys this save must capture cannot be captured, the
// whole intent is refused up front — the cache is never poisoned by a
// half-failed write, foreign values are never rewritten, and nothing is
// saved at all. An absent ini is fine: the first save creates it.
inline bool preflightIniUsable(QString *reason)
{
	const QString path = settingsFilePath();
	const QFileInfo info(path);
	if (info.exists() || info.isSymLink())
	{
		if (!info.isFile())
		{
			if (reason)
				*reason = QStringLiteral("the profile path is not a regular file");
			return false;
		}
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
		{
			if (reason)
				*reason = QStringLiteral("the profile file cannot be read");
			return false;
		}
		file.close();
		QString value;
		bool present = false;
		if (!readIniValueFromDisk(QLatin1String(settingsKey), &value, &present))
		{
			if (reason)
				*reason = QStringLiteral("the profile file cannot be parsed");
			return false;
		}
	}
	return true;
}

struct ThemeSelectionIniState
{
	bool present = false;
	QString value;
};

// The success is returned apart from the state: when the capture itself
// fails, the state is NOTHING — neither a present key nor a trusted
// absence — and the caller must neither write nor roll back from it:
// scrubbing towards a fabricated absence could delete the real ThemeFile.
inline bool captureThemeSelectionIni(ThemeSelectionIniState *state)
{
	*state = ThemeSelectionIniState();
	QString value;
	bool present = false;
	if (!readIniValueFromDisk(QLatin1String(settingsKey), &value, &present))
		return false;
	if (present)
	{
		state->present = true;
		state->value = value;
	}
	return true;
}

inline bool verifyThemeSelectionOnDisk(const QString &target)
{
	QString value;
	bool present = false;
	return readIniValueFromDisk(QLatin1String(settingsKey), &value, &present) && present && value == target;
}

struct Store
{
	QString profileDir, appDir;
	Theme active;
	bool darkDefault = false;

	static Store &instance()
	{
		static Store store;
		return store;
	}

	QString userThemeDir() const { return profileDir + QStringLiteral("/themes"); }
	QString userStylersPath() const { return profileDir + QStringLiteral("/stylers.xml"); }
	QString installedThemeDir() const { return appDir + QStringLiteral("/themes"); }
	QString installedDefaultPath() const { return appDir + QStringLiteral("/stylers.xml"); }

	void configure(const QString &profile, const QString &application, bool darkPalette)
	{
		if (!profileDir.isEmpty() && profileDir == profile)
			return;
		profileDir = profile;
		appDir = application;
		darkDefault = darkPalette;
		QDir().mkpath(profileDir);
		const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		const QString saved = settings.value(QLatin1String(settingsKey)).toString();
		if (!saved.isEmpty() && loadFile(saved, active))
			return;
		// A per-user stylers.xml always outranks the read-only installation bank.
		if (loadFile(userStylersPath(), active))
			return;
		// The Linux preview historically follows a dark desktop palette even before
		// the user opens the configurator; retain that as the implicit initial theme.
		if (darkPalette && loadFile(installedThemeDir() + QStringLiteral("/DarkModeDefault.xml"), active))
			return;
		loadFile(installedDefaultPath(), active);
	}

	const XmlStyle *global(const QString &name) const
	{
		const auto found = active.globals.constFind(name);
		return found == active.globals.constEnd() ? nullptr : &found.value();
	}

	const XmlStyle *lexer(const QString &language, int styleId) const
	{
		const auto group = active.lexers.constFind(language);
		if (group == active.lexers.constEnd())
			return nullptr;
		const auto found = group.value().constFind(styleId);
		return found == group.value().constEnd() ? nullptr : &found.value();
	}

	QString lexerKeywords(const QString &language, int keywordClass) const
	{
		// makeStyle of the original walks the lexer styles in XML document
		// order and keywordArray[class] = keywords OVERWRITES — with several
		// WordsStyle rows sharing one keywordClass the LAST row in document
		// order wins. The styleID hash has no order at all (QHash iteration
		// is random per process), so the scan runs on the document itself.
		const auto group = active.document.documentElement().firstChildElement(QStringLiteral("LexerStyles"));
		QDomElement lexer;
		for (auto candidate = group.firstChildElement(QStringLiteral("LexerType")); !candidate.isNull(); candidate = candidate.nextSiblingElement(QStringLiteral("LexerType")))
			if (candidate.attribute(QStringLiteral("name")) == language)
			{
				lexer = candidate;
				break;
			}
		QString result;
		for (auto element = lexer.firstChildElement(QStringLiteral("WordsStyle")); !element.isNull(); element = element.nextSiblingElement(QStringLiteral("WordsStyle")))
			if (keywordClassIndex(element.attribute(QStringLiteral("keywordClass"))) == keywordClass)
			{
				const QString keywords = wordsStyleText(element);
				if (!keywords.isEmpty())
					result = keywords;
			}
		return result;
	}

	// getLexerUserExt of the original LexerStyler: the raw user list of this
	// lexer — empty both when the row carries none and when the theme does
	// not know the lexer at all (the model rows are all empty too).
	QString lexerUserExt(const QString &language) const
	{
		return active.lexerExts.value(language);
	}

	// getLangFromExt of the original, user half: the user lists of EVERY
	// lexer take priority over all default associations, and the first lexer
	// naming the extension wins. Matching is case-insensitive like the
	// lowercased extension the detection feeds in.
	QString lexerForUserExt(const QString &extension) const
	{
		if (!active.valid || extension.isEmpty())
			return {};
		// getLangFromExt scans the lexer array sorted ONCE at load by
		// SortLexersInAlphabeticalOrder: ascending by desc with "Search
		// result" pinned last. Iterating the QHash instead made every
		// conflict a per-process coin toss (the cs = C++/Python split of
		// the acceptance test). QChar-wise QString comparison is the
		// original wcscmp ordering; equal descs break by lexer name so the
		// result never depends on hash order.
		QStringList names = active.lexerExts.keys();
		std::sort(names.begin(), names.end(), [this](const QString &a, const QString &b) {
			const QString da = active.lexerDescs.value(a), db = active.lexerDescs.value(b);
			const bool sa = da == QLatin1String("Search result"), sb = db == QLatin1String("Search result");
			if (sa != sb)
				return sb;
			if (da != db)
				return da < db;
			return a < b;
		});
		for (const auto &name : names)
			for (const auto &word : active.lexerExts.value(name).split(QLatin1Char(' '), Qt::SkipEmptyParts))
				if (!word.compare(extension, Qt::CaseInsensitive))
					return name;
		return {};
	}

	QList<QPair<QString, QString>> themes() const
	{
		QList<QPair<QString, QString>> out;
		out.append({QString::fromLatin1(defaultThemeName), userStylersPath()});
		QSet<QString> names{normalized(QString::fromLatin1(defaultThemeName))};
		for (const auto &root : {userThemeDir(), installedThemeDir()})
		{
			const QDir dir(root);
			for (const auto &info : dir.entryInfoList({QStringLiteral("*.xml")}, QDir::Files | QDir::Readable, QDir::Name))
			{
				const QString name = info.completeBaseName();
				const QString key = normalized(name);
				if (!key.isEmpty() && !names.contains(key))
				{
					names.insert(key);
					out.append({name, info.absoluteFilePath()});
				}
			}
		}
		return out;
	}

	bool themeNameExists(const QString &name) const
	{
		const QString key = normalized(name);
		for (const auto &entry : themes())
			if (normalized(entry.first) == key)
				return true;
		return false;
	}

	QString saveTargetFor(const QString &themeName) const
	{
		if (normalized(themeName) == normalized(QString::fromLatin1(defaultThemeName)))
			return userStylersPath();
		// Deliberately no mkpath here: creating the directory before the
		// freshness check would itself hide an externally removed/appeared
		// parent. saveActive creates it only after proving the captured state.
		return userThemeDir() + QLatin1Char('/') + themeName + QStringLiteral(".xml");
	}

	void captureSaveTarget(const QString &themeName)
	{
		const QString target = saveTargetFor(themeName);
		_saveRevisions.insert(target, readTargetRevision(target));
	}

	enum class SaveFailure { none, conflict, locked, write, selection, iniRefused };

	QString lockFilePath() const { return profileDir + QStringLiteral("/style-themes-write.lock"); }

	// The baseline conflict half of the save, runnable on its own BEFORE any
	// ini write happens: a conflict detected here means the whole user intent
	// is refused with the profile still byte-identical — no rollback of the
	// override flags is ever needed. The caller must hold the write lock.
	bool checkSaveBaseline(const QString &themeName, QString *error = nullptr, SaveFailure *failure = nullptr)
	{
		const auto fail = [&](SaveFailure kind, const QString &reason) {
			if (failure)
				*failure = kind;
			if (error)
				*error = reason;
			return false;
		};
		if (failure)
			*failure = SaveFailure::none;
		const QString target = saveTargetFor(themeName);
		const TargetRevision current = readTargetRevision(target);
		auto baseline = _saveRevisions.constFind(target);
		if (baseline == _saveRevisions.constEnd())
			return fail(SaveFailure::conflict, QStringLiteral("no trusted style theme baseline was captured"));
		if (!sameTargetRevision(current, baseline.value()) || current.symlink ||
			(current.exists && (!current.regular || !current.readable)))
			return fail(SaveFailure::conflict, QStringLiteral("style theme XML changed externally; it was left unchanged"));
		return true;
	}

	bool saveActive(const QString &themeName, QString *error = nullptr, SaveFailure *failure = nullptr)
	{
		// Coordinating instances serialize the small compare/write/publish
		// critical section. An instance whose baseline was written by another
		// instance then fails the byte comparison instead of overwriting it.
		// The lock lives in the always-created profile root rather than beside
		// the target: themes/ may legitimately be absent before the first save
		// of an installed bank theme, and creating it must remain part of the
		// protected critical section.
		QLockFile lock(lockFilePath());
		if (!lock.tryLock(500))
		{
			const bool permission = lock.error() == QLockFile::PermissionError;
			if (failure)
				*failure = permission ? SaveFailure::write : SaveFailure::locked;
			if (error)
				*error = permission ? QStringLiteral("theme profile is not writable")
					: QStringLiteral("another style theme writer is active");
			return false;
		}
		return saveActiveLocked(themeName, error, failure);
	}

	// The critical section itself. The caller serializes it — either through
	// saveActive above or through the wider Save & Close lock of the style
	// configurator, which spans the override-flag write, this publish and any
	// rollback as ONE critical section. It must never re-acquire the lock:
	// QLockFile is not re-entrant even inside one process (verified: a second
	// tryLock in the same process fails).
	bool saveActiveLocked(const QString &themeName, QString *error = nullptr, SaveFailure *failure = nullptr)
	{
		const auto fail = [&](SaveFailure kind, const QString &reason) {
			if (failure)
				*failure = kind;
			if (error)
				*error = reason;
			return false;
		};
		if (failure)
			*failure = SaveFailure::none;
		const QString target = saveTargetFor(themeName);

		// The ini preflight runs BEFORE anything is written — XML, flags,
		// selection. A profile that cannot take the selection refuses the
		// whole intent up front: nothing is published, nothing is half-saved,
		// and — critically — no failed settings write ever poisons the shared
		// cache into dropping foreign values at the next flush.
		QString iniReason;
		if (!preflightIniUsable(&iniReason))
			return fail(SaveFailure::iniRefused, iniReason);

		if (!checkSaveBaseline(themeName, error, failure))
			return false;
		// The preflight just proved the baseline exists and still matches.
		auto baseline = _saveRevisions.constFind(target);

		const QByteArray output = active.document.toString(2).toUtf8();
		const QFileInfo targetInfo(target);
		if (!QDir().mkpath(targetInfo.absolutePath()))
			return fail(SaveFailure::write, QStringLiteral("cannot create the user theme directory"));

		// Creating a missing themes/ directory is our own expected transition for
		// the first save of a bank theme. Re-read after mkpath and accept only that
		// narrow transition: the target itself must still be absent and the new
		// parent must be a real directory. Anything else is external interference.
		TargetRevision publishBaseline = baseline.value();
		const TargetRevision prepared = readTargetRevision(target);
		if (!sameTargetRevision(prepared, baseline.value()))
		{
			const bool onlyOurParentCreation = !baseline->exists && !prepared.exists &&
				!baseline->parentExists && prepared.parentExists && !prepared.parentSymlink &&
				!prepared.parentCanonical.isEmpty();
			if (!onlyOurParentCreation)
				return fail(SaveFailure::conflict, QStringLiteral("style theme XML changed externally while its directory was prepared"));
			publishBaseline = prepared;
		}
		// QSaveFile itself follows an existing destination symlink. Therefore it
		// is used only for a unique same-directory staging file; publication is a
		// separate rename(2) of that regular file over the final directory entry.
		// Even a symlink installed in the check/publish gap is replaced as a name,
		// never followed into the third-party target it points at.
		const QString stage = targetInfo.absolutePath() + QLatin1Char('/') + QStringLiteral(".theme-write-%1")
			.arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
		const auto failStage = [&](const QString &reason) {
			QFile::remove(stage);
			return fail(SaveFailure::write, reason);
		};
		QSaveFile file(stage);
		file.setDirectWriteFallback(false);
		if (!file.open(QIODevice::WriteOnly))
			return failStage(file.errorString());
		if (file.write(output) != output.size())
			return failStage(file.errorString());
		if (!file.flush())
			return failStage(file.errorString());
		if (::fsync(file.handle()) != 0)
			return failStage(QString::fromLocal8Bit(std::strerror(errno)));
		if (!file.commit())
			return failStage(file.errorString());
		// QSaveFile derives the mode from its own nonexistent staging destination,
		// so copying the real target's permissions has to happen after that commit
		// and before the final rename publishes the staged regular file.
		if (prepared.exists && prepared.regular && !QFile::setPermissions(stage, QFileInfo(target).permissions()))
			return failStage(QStringLiteral("cannot preserve the existing theme file permissions"));

		// Narrow the unavoidable check/publish race as far as userspace can:
		// re-check the exact target state after the bytes are fully staged and
		// immediately before the atomic rename, then re-read the final entry.
		const TargetRevision beforePublish = readTargetRevision(target);
		if (!sameTargetRevision(beforePublish, publishBaseline) || beforePublish.symlink ||
			(beforePublish.exists && (!beforePublish.regular || !beforePublish.readable)))
		{
			QFile::remove(stage);
			return fail(SaveFailure::conflict, QStringLiteral("style theme XML changed externally before publication; it was left unchanged"));
		}
		if (std::rename(QFile::encodeName(stage).constData(), QFile::encodeName(target).constData()) != 0)
		{
			const QString reason = QString::fromLocal8Bit(std::strerror(errno));
			QFile::remove(stage);
			return fail(SaveFailure::write, reason);
		}

		// Re-read the published entry before accepting it: a racing replacement,
		// a link or a short/unreadable result is a failed write, not a new
		// trusted baseline and not a persisted theme choice.
		const TargetRevision written = readTargetRevision(target);
		if (!written.exists || written.symlink || !written.regular || !written.readable || written.hash != revisionDigest(output))
			return fail(SaveFailure::write, QStringLiteral("published style theme XML could not be verified"));
		_saveRevisions.insert(target, written);

		active.path = target;
		active.name = themeName;
		// The selection write is a first-class part of the save, not a silent
		// afterthought: sync is forced, the status is checked and the bytes on
		// disk are verified. A refusal here is LATE — the user's theme XML is
		// already published and stays (it is their work, not this save's
		// victim) — but there is no false success either: the failure is
		// reported for what it is, the cache is scrubbed back to the exact
		// prior state so the rejected value cannot land later when the ini
		// path becomes writable again, and the caller keeps the dialog open.
		// The prior state of exactly ONE key — the selection itself — captured
		// moments before the write, while the preflight just proved the file
		// readable. Nothing else is captured because nothing else is touched:
		// foreign keys, typed values, parallel edits all stay exactly as they
		// are, before and after any rollback.
		ThemeSelectionIniState priorSelection;
		if (!captureThemeSelectionIni(&priorSelection))
		{
			// The preflight proved the file readable moments ago, so the disk
			// worsened in between. Neither the write nor a rollback of a
			// snapshot that does not exist may happen — and the published XML
			// is reported exactly for what it is.
			return fail(SaveFailure::selection, QStringLiteral("the theme XML was published, but the selection could not be persisted"));
		}
		bool selectionOk;
		{
			QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
			settings.setValue(QLatin1String(settingsKey), target);
			settings.sync();
			selectionOk = settings.status() == QSettings::NoError && verifyThemeSelectionOnDisk(target);
		}
		if (selectionOk)
			return true;
		// Scrub exactly the key this operation touched: the prior value back,
		// or the prior absence — never a rewrite of anything else, never a
		// type-destroying toString round-trip. Anything more would clobber
		// parallel edits; anything less would be a delayed write the user was
		// told did not happen.
		{
			QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
			if (priorSelection.present)
				settings.setValue(QLatin1String(settingsKey), priorSelection.value);
			else
				settings.remove(QLatin1String(settingsKey));
			settings.sync();
		}
		return fail(SaveFailure::selection, QStringLiteral("the theme XML was published, but the selection could not be persisted"));
	}

private:
	QHash<QString, TargetRevision> _saveRevisions;

public:

	void replaceActive(const Theme &theme)
	{
		active = theme;
	}
};

inline bool selectionTextSingleColor()
{
	// Same upstream configuration name. The Qt Preferences editing page is a
	// separate stage, but a user-provided setting is honoured here already.
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return settings.value(QStringLiteral("Scintilla/selectedTextForegroundSingleColor"), false).toBool();
}

// ScintillaViewParams::_currentLineHiliteMode / _currentLineFrameWidth of the
// original, read from the same Qt keys the Editing 1 page persists. The theme
// pass needs them because performGlobalStyles gates the caret-line element on
// the indicator mode instead of applying the theme colour unconditionally.
inline int currentLineHiliteMode()
{
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return qBound(0, settings.value(QStringLiteral("Editing/currentLineHiliteMode"), 1).toInt(), 2);
}

inline int currentLineFrameWidth()
{
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return qBound(1, settings.value(QStringLiteral("Editing/currentLineFrameWidth"), 1).toInt(), 6);
}

inline constexpr int rgb(int red, int green, int blue) { return red | (green << 8) | (blue << 16); }
inline constexpr int findDlgHighlightIndicator = 30;
inline constexpr int urlIndicator = 8;

// struct GlobalOverride of Parameters.h: the seven independent force flags of
// the GUIConfig "globalOverride" node. They are application configuration,
// not theme data — the Qt profile carries them in its own ini keys exactly
// like the original carries them in config.xml, separate from every XML the
// user edits in the Style Configurator.
struct GlobalOverride
{
	bool fg = false, bg = false, font = false, fontSize = false, bold = false, italic = false, underline = false;
	bool any() const { return fg || bg || font || fontSize || bold || italic || underline; }
	bool operator==(const GlobalOverride &other) const
	{
		return fg == other.fg && bg == other.bg && font == other.font && fontSize == other.fontSize
			&& bold == other.bold && italic == other.italic && underline == other.underline;
	}
};

inline constexpr auto globalOverrideKeys = {
	"Style/GlobalOverride/fg", "Style/GlobalOverride/font", "Style/GlobalOverride/bold",
	"Style/GlobalOverride/bg", "Style/GlobalOverride/fontSize", "Style/GlobalOverride/italic",
	"Style/GlobalOverride/underline"
};

inline GlobalOverride iniGlobalOverrideFlags()
{
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	GlobalOverride flags;
	flags.fg = settings.value(QStringLiteral("Style/GlobalOverride/fg"), false).toBool();
	flags.bg = settings.value(QStringLiteral("Style/GlobalOverride/bg"), false).toBool();
	flags.font = settings.value(QStringLiteral("Style/GlobalOverride/font"), false).toBool();
	flags.fontSize = settings.value(QStringLiteral("Style/GlobalOverride/fontSize"), false).toBool();
	flags.bold = settings.value(QStringLiteral("Style/GlobalOverride/bold"), false).toBool();
	flags.italic = settings.value(QStringLiteral("Style/GlobalOverride/italic"), false).toBool();
	flags.underline = settings.value(QStringLiteral("Style/GlobalOverride/underline"), false).toBool();
	return flags;
}

// The live in-memory state — the exact role of NppParameters' own glo object
// of the original: preview edits mutate it without touching the profile,
// every paint reads it instead of re-parsing configuration, and the ini is
// loaded once at first use. Persistence happens only on an explicit save.
inline GlobalOverride &liveGlobalOverride()
{
	static GlobalOverride state = iniGlobalOverrideFlags();
	return state;
}

inline GlobalOverride globalOverrideFlags()
{
	return liveGlobalOverride();
}

inline constexpr std::array<const char *, 7> globalOverrideKeyNames = {
	"fg", "bg", "font", "fontSize", "bold", "italic", "underline"
};

inline QString globalOverrideKey(const char *name)
{
	return QStringLiteral("Style/GlobalOverride/") + QString::fromLatin1(name);
}

inline void assignGlobalOverride(GlobalOverride &flags, int index, bool value)
{
	switch (index)
	{
	case 0: flags.fg = value; break;
	case 1: flags.bg = value; break;
	case 2: flags.font = value; break;
	case 3: flags.fontSize = value; break;
	case 4: flags.bold = value; break;
	case 5: flags.italic = value; break;
	case 6: flags.underline = value; break;
	}
}

inline bool globalOverrideMember(const GlobalOverride &flags, int index)
{
	switch (index)
	{
	case 0: return flags.fg;
	case 1: return flags.bg;
	case 2: return flags.font;
	case 3: return flags.fontSize;
	case 4: return flags.bold;
	case 5: return flags.italic;
	case 6: return flags.underline;
	}
	return false;
}

// The exact persisted state, presence included: a key that was never written
// is NOT the same as a key holding false, because the rollback after a
// refused or reverted save owes the profile the absence itself — restoring
// false where nothing stood would be a write of its own.
struct GlobalOverrideIniState
{
	GlobalOverride values;
	std::array<bool, 7> present{};
};

// Capture/verify read the override keys with Qt's OWN ini semantics —
// never a hand parser: the file bytes are copied once per snapshot to a
// private randomly-named file and parsed by a throwaway QSettings outside
// the shared cache (no sync of the real profile, no parser of our own).
// Presence comes from contains() — a key that was never written is not the
// same as a key holding false — and the value from QVariant::toBool(),
// exactly what the live code reads. A hand parser misreads every foreign
// spelling Qt itself parses fine — a QUOTED "false" above all — and a
// rollback fed with it would destroy the very value it owes the profile.
// A read error is never treated as absence: the bytes are taken only from
// a file proven openable here, and a malformed copy fails the snapshot.
inline bool readGlobalOverrideIniState(const QByteArray &bytes, GlobalOverrideIniState *state)
{
	QTemporaryFile copy(QDir::temp().filePath(QStringLiteral("npp-ini-read-XXXXXX.ini")));
	if (!copy.open())
		return false;
	if (!bytes.isEmpty() && (copy.write(bytes) != bytes.size() || !copy.flush()))
		return false;
	bool ok = false;
	{
		// The destructor must run before the copy is removed; the status is
		// checked so a malformed copy is a read failure, not a silent absence.
		const QSettings reader(copy.fileName(), QSettings::IniFormat);
		for (int i = 0; i < 7; ++i)
		{
			const QString key = globalOverrideKey(globalOverrideKeyNames[i]);
			state->present[i] = reader.contains(key);
			if (state->present[i])
				assignGlobalOverride(state->values, i, reader.value(key).toBool());
		}
		ok = reader.status() == QSettings::NoError;
	}
	return ok;
}

// The pre-save truth is parsed from the file BYTES, never the QSettings
// cache: the cache is blind to a concurrent instance rewriting the profile,
// and a rollback built from it would restore values that are not on the
// disk anymore — a clobber of foreign parallel edits of its own. Returns
// false when the existing file cannot even be read: a read error is not
// the absence of keys. An absent or empty readable ini means no keys.
inline bool captureGlobalOverrideIni(GlobalOverrideIniState *state)
{
	QByteArray bytes;
	if (!readSettingsBytesSafely(&bytes))
		return false;
	return readGlobalOverrideIniState(bytes, state);
}

using GlobalOverrideMask = std::array<bool, 7>;

inline GlobalOverrideMask globalOverrideDiffMask(const GlobalOverride &a, const GlobalOverride &b)
{
	GlobalOverrideMask mask{};
	for (int i = 0; i < 7; ++i)
		mask[i] = globalOverrideMember(a, i) != globalOverrideMember(b, i);
	return mask;
}

inline bool globalOverrideMaskAny(const GlobalOverrideMask &mask)
{
	for (bool bit : mask)
		if (bit)
			return true;
	return false;
}

// Writes ONLY the masked keys — the ones the user actually changed inside
// their own dialog. Untouched keys are never serialized, so values a
// parallel instance committed meanwhile survive exactly as they are.
// Returns false when the profile refused the write — the caller must not
// pretend the flags were saved.
inline bool writeGlobalOverrideKeys(const GlobalOverride &flags, const GlobalOverrideMask &mask)
{
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	for (int i = 0; i < 7; ++i)
		if (mask[i])
			settings.setValue(globalOverrideKey(globalOverrideKeyNames[i]), globalOverrideMember(flags, i));
	settings.sync();
	return settings.status() == QSettings::NoError;
}

// Best-effort exact restore of the masked keys of a captured state: present
// keys go back to their values, absent keys are removed again. Crucially
// this mutates the SAME cache any later QSettings flush writes from, so
// values the disk refused can never resurrect when the permissions return.
inline bool restoreGlobalOverrideKeys(const GlobalOverrideIniState &state, const GlobalOverrideMask &mask)
{
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	for (int i = 0; i < 7; ++i)
		if (mask[i])
		{
			const QString key = globalOverrideKey(globalOverrideKeyNames[i]);
			if (state.present[i])
				settings.setValue(key, globalOverrideMember(state.values, i));
			else
				settings.remove(key);
		}
	settings.sync();
	return settings.status() == QSettings::NoError;
}

// The honest verification parses the file bytes with the same section-aware
// parser — never the shared QSettings cache, which reports even values the
// disk refused, and never a bare substring, which a foreign section could
// satisfy. Only the masked keys are checked.
inline bool verifyGlobalOverrideOnDisk(const GlobalOverride &flags, const GlobalOverrideMask &mask)
{
	GlobalOverrideIniState disk;
	if (!captureGlobalOverrideIni(&disk))
		return false;
	for (int i = 0; i < 7; ++i)
		if (mask[i] && (!disk.present[i] || globalOverrideMember(disk.values, i) != globalOverrideMember(flags, i)))
			return false;
	return true;
}

// ScintillaEditView::setStyle of the original, merge half: EVERY style sent
// to Scintilla passes through this — the arithmetic is replicated bit for
// bit, including the forcing of an UNSET property (a checked flag whose
// override value is off actively clears the bit in every language style),
// the transparent-colour exception of STYLE_DEFAULT (it keeps its own colour
// bit while all other styles become transparent), the empty-font and
// zero-size guard (they never force) and the fontStyle gate (bold/italic/
// underline merge only when the override row itself carries a fontStyle).
inline void mergeGlobalOverride(XmlStyle &styleToSet, int scintillaId, const GlobalOverride &go)
{
	if (!go.any())
		return;
	const auto *pStyle = Store::instance().global(QStringLiteral("Global override"));
	if (!pStyle)
		return;
	if (go.fg)
	{
		if (pStyle->colorStyle & 1)
		{
			styleToSet.colorStyle |= 1;
			styleToSet.foreground = pStyle->foreground;
		}
		else if (scintillaId == STYLE_DEFAULT)
			styleToSet.colorStyle |= 1;
		else
			styleToSet.colorStyle &= ~1;
	}
	if (go.bg)
	{
		if (pStyle->colorStyle & 2)
		{
			styleToSet.colorStyle |= 2;
			styleToSet.background = pStyle->background;
		}
		else if (scintillaId == STYLE_DEFAULT)
			styleToSet.colorStyle |= 2;
		else
			styleToSet.colorStyle &= ~2;
	}
	if (go.font && !pStyle->fontName.isEmpty())
		styleToSet.fontName = pStyle->fontName;
	if (go.fontSize && pStyle->fontSize > 0)
		styleToSet.fontSize = pStyle->fontSize;
	if (pStyle->fontStyle != -1)
	{
		if (go.bold)
		{
			if (pStyle->fontStyle & fontBold)
				styleToSet.fontStyle |= fontBold;
			else
				styleToSet.fontStyle &= ~fontBold;
		}
		if (go.italic)
		{
			if (pStyle->fontStyle & fontItalic)
				styleToSet.fontStyle |= fontItalic;
			else
				styleToSet.fontStyle &= ~fontItalic;
		}
		if (go.underline)
		{
			if (pStyle->fontStyle & fontUnderline)
				styleToSet.fontStyle |= fontUnderline;
			else
				styleToSet.fontStyle &= ~fontUnderline;
		}
	}
}

inline void applyGlobalFrame(ScintillaEditBase &editor, bool clearAll = true)
{
	const auto &store = Store::instance();
	if (!store.active.valid)
		return;
	const auto applyStyle = [&](int style, const XmlStyle *value) {
		if (!value)
			return;
		// ScintillaEditView::setSpecialStyle honours the colorStyle bitmask at
		// this layer. The raw sentinel is still passed when the bit is enabled,
		// matching the original malformed/incomplete-attribute behaviour.
		if (value->colorStyle & 1)
			editor.send(SCI_STYLESETFORE, style, value->foreground);
		if (value->colorStyle & 2)
			editor.send(SCI_STYLESETBACK, style, value->background);
		if (!value->fontName.isEmpty())
		{
			const auto encoded = scintillaFontName(value->fontName);
			editor.send(SCI_STYLESETFONT, style, reinterpret_cast<sptr_t>(encoded.constData()));
		}
		if (value->fontSize > 0)
			editor.send(SCI_STYLESETSIZE, style, value->fontSize);
		if (value->fontStyle != -1)
		{
			editor.send(SCI_STYLESETBOLD, style, (value->fontStyle & fontBold) != 0);
			editor.send(SCI_STYLESETITALIC, style, (value->fontStyle & fontItalic) != 0);
			editor.send(SCI_STYLESETUNDERLINE, style, (value->fontStyle & fontUnderline) != 0);
		}
	};
	// Upstream routes the indent-guide and brace styles through the merging
	// setStyle, while the line-number margin is the exception painted by the
	// raw setSpecialStyle — the override never touches it.
	const auto frameOverride = globalOverrideFlags();
	if (const auto *defaultStyle = store.global(QStringLiteral("Default Style")))
	{
		// defineDocType deliberately overrides transparency of STYLE_DEFAULT:
		// its colour channels are applied even if colorStyle says otherwise.
		XmlStyle forced = *defaultStyle;
		forced.colorStyle = 3;
		mergeGlobalOverride(forced, STYLE_DEFAULT, frameOverride);
		applyStyle(STYLE_DEFAULT, &forced);
	}
	// drawAutocompleteColoursFromTheme of Notepad_plus.cpp:6724 followed by
	// AutoCompletion::drawAutocomplete — at startup (Notepad_plus.cpp:489)
	// and on every WM_UPDATESCINTILLAS (NppBigSwitch.cpp:2670) of the
	// original, both of which funnel into this very routine in the port.
	// The row is the parse-time positional capture above — findByID of the
	// original — deliberately NOT the "Default Style" name lookup of the
	// styling logic. The channels go RAW, never merged with the global
	// override and never substituted: upstream keeps STYLE_NOT_USED
	// (0xffffffff) for an attribute missing in the XML, so a missing bg does
	// NOT take the white system branch but the arithmetic one —
	// 0xffffffff != 0x00ffffff — yielding RGB(235,235,235). Crucially the
	// per-editor SEND is unconditional (AutoCompletion::drawAutocomplete is
	// called for both views even when the theme carries no such row): a
	// rowless theme merely skips the RECOMPUTE, so the previous colours —
	// or the initial seven of AutoCompletion.cpp:1269-1276 on a rowless
	// first start — reach every editor, clone and new document alike.
	if (store.active.hasDefaultStyleRow)
		NppAutocompleteColours::recompute(static_cast<unsigned>(store.active.defaultStyleRow.foreground),
			static_cast<unsigned>(store.active.defaultStyleRow.background));
	NppAutocompleteColours::sendToEditor(editor);
	if (clearAll)
		editor.send(SCI_STYLECLEARALL);
	applyStyle(STYLE_LINENUMBER, store.global(QStringLiteral("Line number margin")));
	const auto mergedGlobal = [&](int styleId, const char *name) {
		const auto *found = store.global(QString::fromLatin1(name));
		if (!found)
			return;
		XmlStyle merged = *found;
		mergeGlobalOverride(merged, styleId, frameOverride);
		applyStyle(styleId, &merged);
	};
	mergedGlobal(STYLE_BRACELIGHT, "Brace highlight style");
	mergedGlobal(STYLE_BRACEBAD, "Bad brace colour");
	mergedGlobal(STYLE_INDENTGUIDE, "Indent guideline style");
	// Scintilla global widgets with dedicated element/message channels rather
	// than lexer style IDs. These direct reads intentionally ignore colorStyle,
	// as ScintillaEditView::performGlobalStyles does; rows absent from an
	// incomplete XML fall back to the same colours hard-coded upstream.
	const auto element = [&](int elementId, int colour) {
		editor.send(SCI_SETELEMENTCOLOUR, elementId, static_cast<sptr_t>(static_cast<unsigned>(colour) | 0xff000000u));
	};
	// performGlobalStyles of ScintillaEditView.cpp: the theme colour reaches
	// the caret-line element only outside the None mode, and the frame width
	// is rewritten from the editing settings on every pass. An explicit reset
	// in None keeps the element unset even if it was coloured before.
	if (currentLineHiliteMode() != 0)
	{
		if (const auto *line = store.global(QStringLiteral("Current line background colour")); line)
			element(SC_ELEMENT_CARET_LINE_BACK, line->background);
	}
	else
		editor.send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
	editor.send(SCI_SETCARETLINEFRAME, currentLineHiliteMode() == 2 ? currentLineFrameWidth() : 0);
	constexpr int black = 0, grey = rgb(128, 128, 128), liteGrey = rgb(192, 192, 192), veryLiteGrey = rgb(224, 224, 224);
	const auto *selection = store.global(QStringLiteral("Selected text colour"));
	const int selectionBack = selection ? selection->background : grey;
	const int selectionFore = selection ? selection->foreground : black;
	// Upstream applies the foreground only when the separate
	// selectedTextForegroundSingleColor preference is enabled; disabling that
	// preference resets the three selection-text elements.
	if (selectionTextSingleColor())
	{
		element(SC_ELEMENT_SELECTION_TEXT, selectionFore);
		element(SC_ELEMENT_SELECTION_INACTIVE_TEXT, selectionFore);
		element(SC_ELEMENT_SELECTION_ADDITIONAL_TEXT, selectionFore);
	}
	else
	{
		editor.send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT);
		editor.send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_TEXT);
		editor.send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT);
	}
	element(SC_ELEMENT_SELECTION_BACK, selectionBack);
	element(SC_ELEMENT_SELECTION_INACTIVE_BACK, selectionBack);
	const auto *multi = store.global(QStringLiteral("Multi-selected text color"));
	element(SC_ELEMENT_SELECTION_ADDITIONAL_BACK, multi ? multi->background : liteGrey);
	const auto *caret = store.global(QStringLiteral("Caret colour"));
	element(SC_ELEMENT_CARET, caret ? caret->foreground : black);
	const auto *multiCaret = store.global(QStringLiteral("Multi-edit carets color"));
	element(SC_ELEMENT_CARET_ADDITIONAL, multiCaret ? multiCaret->foreground : rgb(64, 64, 64));
	const auto *edge = store.global(QStringLiteral("Edge colour"));
	editor.send(SCI_SETEDGECOLOUR, edge ? edge->foreground : liteGrey);
	// Margin numbers and marker numbers mirror ScintillaEditView and the port's
	// bookmarks/change-history/folding modules: 1 symbols, 2 change history, 3 fold.
	const auto *foldMargin = store.global(QStringLiteral("Fold margin"));
	editor.send(SCI_SETFOLDMARGINCOLOUR, true, foldMargin ? foldMargin->background : grey);
	editor.send(SCI_SETFOLDMARGINHICOLOUR, true, foldMargin ? foldMargin->foreground : rgb(255, 255, 255));
	const auto *bookmark = store.global(QStringLiteral("Bookmark margin"));
	const auto *lineNumber = store.global(QStringLiteral("Line number margin"));
	editor.send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_COLOUR);
	editor.send(SCI_SETMARGINBACKN, 1, bookmark ? bookmark->background : lineNumber ? lineNumber->background : veryLiteGrey);
	const auto *historyMargin = store.global(QStringLiteral("Change History margin"));
	editor.send(SCI_SETMARGINTYPEN, 2, SC_MARGIN_COLOUR);
	editor.send(SCI_SETMARGINBACKN, 2, historyMargin ? historyMargin->background : lineNumber ? lineNumber->background : veryLiteGrey);
	const auto historyColour = [&](const QString &name, int marker, int insertionIndicator, int deletionIndicator, int fallback) {
		const auto *value = store.global(name);
		const int foreground = value ? value->foreground : fallback;
		const int background = value ? value->background : fallback;
		editor.send(SCI_MARKERSETFORE, marker, foreground);
		editor.send(SCI_MARKERSETBACK, marker, background);
		editor.send(SCI_INDICSETFORE, insertionIndicator, foreground);
		editor.send(SCI_INDICSETFORE, deletionIndicator, foreground);
	};
	historyColour(QStringLiteral("Change History modified"), SC_MARKNUM_HISTORY_MODIFIED,
		INDICATOR_HISTORY_MODIFIED_INSERTION, INDICATOR_HISTORY_MODIFIED_DELETION, rgb(0xff, 0x80, 0x00));
	historyColour(QStringLiteral("Change History revert modified"), SC_MARKNUM_HISTORY_REVERTED_TO_MODIFIED,
		INDICATOR_HISTORY_REVERTED_TO_MODIFIED_INSERTION, INDICATOR_HISTORY_REVERTED_TO_MODIFIED_DELETION, rgb(0xa0, 0xc0, 0x00));
	historyColour(QStringLiteral("Change History revert origin"), SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN,
		INDICATOR_HISTORY_REVERTED_TO_ORIGIN_INSERTION, INDICATOR_HISTORY_REVERTED_TO_ORIGIN_DELETION, rgb(0x40, 0xa0, 0xbf));
	historyColour(QStringLiteral("Change History saved"), SC_MARKNUM_HISTORY_SAVED,
		INDICATOR_HISTORY_SAVED_INSERTION, INDICATOR_HISTORY_SAVED_DELETION, rgb(0x00, 0xa0, 0x00));
	const auto *url = store.global(QStringLiteral("URL hovered"));
	editor.send(SCI_INDICSETHOVERFORE, urlIndicator, url ? url->foreground : grey);
	// Upstream's getFoldColor swaps the two channels of the widget row: fgColor
	// is the marker background and bgColor the marker foreground.
	int foldForeground = rgb(255, 255, 255), foldBackground = grey, foldActive = rgb(255, 0, 0);
	if (const auto *fold = store.global(QStringLiteral("Fold")); fold)
	{
		foldForeground = fold->background;
		foldBackground = fold->foreground;
	}
	if (const auto *active = store.global(QStringLiteral("Fold active")); active)
		foldActive = active->foreground;
	for (const int marker : {SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDERSUB, SC_MARKNUM_FOLDERTAIL,
		SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID, SC_MARKNUM_FOLDERMIDTAIL})
	{
		editor.send(SCI_MARKERSETFORE, marker, foldForeground);
		editor.send(SCI_MARKERSETBACK, marker, foldBackground);
		editor.send(SCI_MARKERSETBACKSELECTED, marker, foldActive);
	}
	editor.send(SCI_MARKERENABLEHIGHLIGHT, true);
	const auto *whitespace = store.global(QStringLiteral("White space symbol"));
	editor.send(SCI_SETWHITESPACEFORE, 1, whitespace ? whitespace->foreground : black);
	// The universal indicator numbers are styleID values of GlobalStyles rows;
	// setSpecialIndicator upstream reads bgColor directly and ignores colorStyle.
	const auto indicator = [&](const QString &name, int indicatorId, int fallback) {
		const auto *value = store.global(name);
		const int colour = value ? value->background : fallback;
		editor.send(SCI_INDICSETFORE, indicatorId, colour);
		return colour;
	};
	indicator(QStringLiteral("Smart Highlighting"), SCE_UNIVERSAL_FOUND_STYLE_SMART, rgb(0, 0xff, 0));
	indicator(QStringLiteral("Find Mark Style"), SCE_UNIVERSAL_FOUND_STYLE, rgb(0xff, 0, 0));
	const int incremental = indicator(QStringLiteral("Find matches highlight all"), SCE_UNIVERSAL_FOUND_STYLE_INC, rgb(0, 0, 0xff));
	editor.send(SCI_INDICSETFORE, findDlgHighlightIndicator, incremental);
	indicator(QStringLiteral("Tags match highlighting"), SCE_UNIVERSAL_TAGMATCH, rgb(0x80, 0, 0xff));
	indicator(QStringLiteral("Tags attribute"), SCE_UNIVERSAL_TAGATTR, rgb(0xff, 0xff, 0));
	indicator(QStringLiteral("Mark Style 1"), SCE_UNIVERSAL_FOUND_STYLE_EXT1, rgb(0, 0xff, 0xff));
	indicator(QStringLiteral("Mark Style 2"), SCE_UNIVERSAL_FOUND_STYLE_EXT2, rgb(0xff, 0x80, 0));
	indicator(QStringLiteral("Mark Style 3"), SCE_UNIVERSAL_FOUND_STYLE_EXT3, rgb(0xff, 0xff, 0));
	indicator(QStringLiteral("Mark Style 4"), SCE_UNIVERSAL_FOUND_STYLE_EXT4, rgb(0x80, 0, 0xff));
	indicator(QStringLiteral("Mark Style 5"), SCE_UNIVERSAL_FOUND_STYLE_EXT5, rgb(0, 0x80, 0));
	// The EOL/non-printing representation colours are intentionally not written
	// here: SCI_SETREPRESENTATIONCOLOUR force-enables the COLOUR appearance flag
	// inside Scintilla, so the appearance mode would be lost on every theme pass.
	// ViewOptions owns the representation state and re-applies it — reading the
	// colours from this very theme — after each language/theme update, exactly
	// like the setCRLF/maintainStateForNpc calls of the original.
}

inline bool mergedLexerValue(const QStringList &languages, int id, const XmlStyle &fallback, XmlStyle &value)
{
	const auto &store = Store::instance();
	if (!store.active.valid)
	{
		value = fallback;
		return true;
	}
	// A theme is applied by itself, not merged with the compile-time model.
	// Missing rows stay untouched after STYLE_CLEARALL and therefore inherit the
	// theme's Default Style. Embedded markup languages are applied by upstream in
	// html/javascript/php/asp order, so the later group wins a duplicate style ID.
	for (auto it = languages.crbegin(); it != languages.crend(); ++it)
		if (const auto *found = store.lexer(*it, id))
		{
			value = *found;
			return true;
		}
	return false;
}

inline bool mergedLexerValue(const QString &language, int id, const XmlStyle &fallback, XmlStyle &value)
{
	return mergedLexerValue(QStringList{language}, id, fallback, value);
}

inline XmlStyle globalDefault(const XmlStyle &fallback)
{
	const auto &store = Store::instance();
	if (!store.active.valid)
		return fallback;
	// Like the lexer rows, the active XML is authoritative rather than merged
	// with the compile-time light/dark model.
	if (const auto *found = store.global(QStringLiteral("Default Style")))
		return *found;
	return fallback;
}



inline QDomDocument modelStylesDocument()
{
	static const QDomDocument model = [] {
		QDomDocument document;
		QFile file(Store::instance().installedDefaultPath());
		// A model is trusted only when it is complete and structurally a
		// styler model: a read failure, a parse error, foreign XML, or a
		// partial document without the LexerStyles/GlobalStyles pair all
		// degrade to an empty document — never a half-parsed or foreign
		// substitute the merge would stamp user files contemporary against.
		if (!file.open(QIODevice::ReadOnly))
			return QDomDocument();
		if (!document.setContent(&file))
			return QDomDocument();
		if (!isValidModelDocument(document))
			return QDomDocument();
		return document;
	}();
	return model;
}

}
