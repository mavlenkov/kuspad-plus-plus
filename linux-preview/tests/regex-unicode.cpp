// Behavioural regression of the original Windows Unicode regex semantics in
// the user-facing Find/Replace routes: current document, all opened documents,
// files on disk and saved Windows-format macros.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <cstring>
#include <tuple>
#include <unistd.h>

namespace {

void check(bool ok, const QString &message)
{
	if (!ok)
		qFatal("regex-unicode [%s]: %s", qgetenv("PREVIEW_REGEX_STAGE").constData(), qPrintable(message));
}

template <typename T>
T &control(QObject &owner, const char *name)
{
	auto *item = owner.findChild<T *>(name);
	check(item, "missing control " + QString::fromLatin1(name));
	return *item;
}

template <typename Condition>
void waitUntil(Condition done, const QString &reason)
{
	QElapsedTimer clock;
	clock.start();
	while (!done())
	{
		check(clock.elapsed() < 7000, reason);
		QEventLoop turn;
		QTimer::singleShot(10, &turn, &QEventLoop::quit);
		turn.exec();
	}
}

void pump(int turns = 30)
{
	for (int i = 0; i < turns; ++i)
		QCoreApplication::processEvents();
}

struct Editor
{
	QMainWindow &window;
	QTabWidget &tabs;
	ScintillaEditBase &page;

	QAction &action(int id) const
	{
		for (auto *item : window.findChildren<QAction *>())
			if (item->data().toInt() == id && qobject_cast<QMenu *>(item->parent()))
				return *item;
		qFatal("regex-unicode: missing menu action %d", id);
	}

	void run(int id) const
	{
		action(id).trigger();
		pump();
	}

	QByteArray text() const
	{
		return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
	}

	void reset(const QByteArray &content) const
	{
		page.send(SCI_SETREADONLY, 0);
		page.send(SCI_SETUNDOCOLLECTION, 0);
		page.send(SCI_CLEARALL);
		page.sends(SCI_ADDTEXT, content.size(), content.constData());
		page.send(SCI_EMPTYUNDOBUFFER);
		page.send(SCI_SETSAVEPOINT);
		page.send(SCI_SETUNDOCOLLECTION, 1);
		page.send(SCI_SETSEL, 0, 0);
		pump(3);
	}

	void resetText(const QString &text, const char *eol = "\r\n") const
	{
		reset(QString(text).replace("\n", QString::fromLatin1(eol)).toUtf8());
	}
};

QByteArray utf8Line(const QString &text, const char *eol = "\r\n")
{
	QString converted = QString(text).replace("\n", QString::fromLatin1(eol));
	converted += QString::fromLatin1(eol);
	return converted.toUtf8();
}

struct FindControls
{
	QDialog &dialog;
	QComboBox &what = control<QComboBox>(dialog, "findWhat");
	QComboBox &with = control<QComboBox>(dialog, "replaceWith");
	QRadioButton &normal = control<QRadioButton>(dialog, "searchModeNormal");
	QRadioButton &extended = control<QRadioButton>(dialog, "searchModeExtended");
	QRadioButton &regex = control<QRadioButton>(dialog, "searchModeRegex");
	QPushButton &replaceAll = control<QPushButton>(dialog, "replaceAll");
	QPushButton &replaceAllOpen = control<QPushButton>(dialog, "replaceAllOpened");
	QPushButton &replaceInFiles = control<QPushButton>(dialog, "replaceInFiles");
	QPushButton &findNext = control<QPushButton>(dialog, "findNext");
	QComboBox &filters = control<QComboBox>(dialog, "findFilters");
	QComboBox &directory = control<QComboBox>(dialog, "findDirectory");
	QLabel &status = control<QLabel>(dialog, "findStatus");
	QCheckBox &selection = control<QCheckBox>(dialog, "inSelection");
	QCheckBox &backwards = control<QCheckBox>(dialog, "backwardDirection");
	QCheckBox &matchCase = control<QCheckBox>(dialog, "matchCase");
	QCheckBox &wrap = control<QCheckBox>(dialog, "wrapAround");

	explicit FindControls(QDialog &owner) : dialog(owner) {}

	void fill(const QString &needle, const QString &insert, QRadioButton &mode)
	{
		what.setEditText(needle);
		with.setEditText(insert);
		mode.click();
		pump();
	}

	void replaceNow(const QString &needle, const QString &insert)
	{
		fill(needle, insert, regex);
		replaceAll.click();
		pump();
	}
};

FindControls openReplace(Editor &e)
{
	e.run(IDM_SEARCH_REPLACE);
	auto &dialog = control<QDialog>(e.window, "findDialog");
	waitUntil([&] { return dialog.isVisible(); }, "Replace dialog opens through the menu route");
	return FindControls(dialog);
}

FindControls openFiles(Editor &e)
{
	e.run(IDM_SEARCH_FINDINFILES);
	auto &dialog = control<QDialog>(e.window, "findDialog");
	waitUntil([&] { return dialog.isVisible(); }, "Find in Files dialog opens through the menu route");
	return FindControls(dialog);
}

void expectText(Editor &e, const QString &expected, const QString &what)
{
	const auto actual = e.text();
	check(actual == utf8Line(expected), what + " — actual: " + QString::fromUtf8(actual));
}

void writeFile(const QString &path, const QByteArray &bytes)
{
	QDir().mkpath(QFileInfo(path).absolutePath());
	QFile file(path);
	check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "fixture opens for writing: " + path);
	check(file.write(bytes) == bytes.size(), "fixture write is complete: " + path);
}

QByteArray readFile(const QString &path)
{
	QFile file(path);
	check(file.open(QIODevice::ReadOnly), "fixture opens for reading: " + path);
	return file.readAll();
}

void answerModal(const char *objectName, bool &answered, QMessageBox::StandardButton choice)
{
	QTimer::singleShot(20, qApp, [objectName, &answered, choice] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box && box->objectName() == objectName, "expected modal confirmation " + QString::fromLatin1(objectName));
		answered = true;
		box->button(choice)->click();
	});
}

void acceptModal(const char *objectName, bool &answered)
{
	answerModal(objectName, answered, QMessageBox::Ok);
}

void cancelModal(const char *objectName, bool &answered)
{
	answerModal(objectName, answered, QMessageBox::Cancel);
}


constexpr int standardCorpusSize = 313;
constexpr char16_t standardCorpusExtra[] = {
		0x0152, 0x0153, 0x0160, 0x0161, 0x0178, 0x017d, 0x017e, 0x0192,
		0x02c6, 0x02dc, 0x0401, 0x0402, 0x0403, 0x0404, 0x0405, 0x0406,
		0x0407, 0x0408, 0x0409, 0x040a, 0x040b, 0x040c, 0x040e, 0x040f,
		0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
		0x0418, 0x0419, 0x041a, 0x041b, 0x041c, 0x041d, 0x041e, 0x041f,
		0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
		0x0428, 0x0429, 0x042a, 0x042b, 0x042c, 0x042d, 0x042e, 0x042f,
		0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
		0x0438, 0x0439, 0x043a, 0x043b, 0x043c, 0x043d, 0x043e, 0x043f,
		0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
		0x0448, 0x0449, 0x044a, 0x044b, 0x044c, 0x044d, 0x044e, 0x044f,
		0x0451, 0x0452, 0x0453, 0x0454, 0x0455, 0x0456, 0x0457, 0x0458,
		0x0459, 0x045a, 0x045b, 0x045c, 0x045e, 0x045f, 0x0490, 0x0491,
		0x2013, 0x2014, 0x2018, 0x2019, 0x201a, 0x201c, 0x201d, 0x201e,
		0x2020, 0x2021, 0x2022, 0x2026, 0x2030, 0x2039, 0x203a, 0x20ac,
		0x2116, 0x2122
};

struct StandardClass
{
	const char *label;
	const char *expression;
	const char *matches;
	int count;
};

// Bit i of each little-endian nibble stream is the Windows 8.9.9.1 result for
// corpus character i in the same public case-insensitive Replace All route.
// The 13 streams are the fixed acceptance matrix: 313 distinct printable
// CP1251/CP1252 characters, 4069 combinations and 1863 positive matches.
const StandardClass standardClasses[] = {
	{"w", "\\w", "0000ff30efffff78efffff7000206138fffffbfffffffbffffeffffffffffffffffffffff700000", 234},
	{"d", "\\d", "0000ff3000000000000000000000601000000000000000000000000000000000000000000000000", 13},
	{"s", "\\s", "1000000000000000000000080000000000000000000000000000000000000000000000000000000", 2},
	{"alnum", "[[:alnum:]]", "0000ff30efffff70efffff7000206138fffffbfffffffbffffeffffffffffffffffffffff700000", 233},
	{"alpha", "[[:alpha:]]", "00000000efffff70efffff7000200128fffffbfffffffbffffeffffffffffffffffffffff700000", 220},
	{"blank", "[[:blank:]]", "1000000000000000000000080000000000000000000000000000000000000000000000000000000", 2},
	{"cntrl", "[[:cntrl:]]", "0000000000000000000000000001000000000000000000000000000000000000000000000000000", 1},
	{"graph", "[[:graph:]]", "effffffffffffffffffffff7ffffffffffffffffffffffffffeffffffffffffffffffffffffff30", 307},
	{"lower", "[[:lower:]]", "00000000efffff70efffff7000200128fffffbfffffffbffffeffffffffffffffffffffff700000", 220},
	{"print", "[[:print:]]", "ffffffffffffffffffffffffffffffffffffffffffffffffffeffffffffffffffffffffffffff30", 309},
	{"punct", "[[:punct:]]", "efff00cf1000008f10000087fffffff7000004000000040000000000000000000000000008fff30", 80},
	{"upper", "[[:upper:]]", "00000000efffff70efffff7000200128fffffbfffffffbffffeffffffffffffffffffffff700000", 220},
	{"xdigit", "[[:xdigit:]]", "0000ff30e7000000e70000000000000000000000000000000000000000000000000000000000000", 22},
};

QString standardCorpusChars()
{
	QString chars;
	for (char16_t u = 0x20; u <= 0x7e; ++u)
		chars.append(QChar(u));
	for (char16_t u = 0xa0; u <= 0xff; ++u)
		chars.append(QChar(u));
	for (char16_t u : standardCorpusExtra)
		chars.append(QChar(u));
	check(chars.size() == standardCorpusSize, "fixed CP1251/CP1252 corpus contains 313 distinct characters");
	return chars;
}

bool standardMatch(const StandardClass &standard, int index)
{
	const char digit = standard.matches[index / 4];
	const int value = digit <= '9' ? digit - '0' : digit - 'a' + 10;
	return ((value >> (index % 4)) & 1) != 0;
}

void checkExactBytes(const QByteArray &actual, const QByteArray &expected, const QString &message)
{
	if (actual == expected)
		return;
	int position = 0;
	while (position < actual.size() && position < expected.size() && actual[position] == expected[position])
		++position;
	qFatal("regex-unicode [%s]: %s — first differing byte %d, actual size %d, expected size %d, actual hex %s, expected hex %s",
		qgetenv("PREVIEW_REGEX_STAGE").constData(), qPrintable(message), position, int(actual.size()), int(expected.size()),
		actual.mid(position, 32).toHex().constData(), expected.mid(position, 32).toHex().constData());
}

void checkStatusCount(const QString &status, int expected, const QString &message)
{
	int value = -1;
	for (qsizetype start = 0; start < status.size(); ++start)
		if (status.at(start).isDigit())
		{
			qsizetype end = start + 1;
			while (end < status.size() && status.at(end).isDigit())
				++end;
			value = status.mid(start, end - start).toInt();
			break;
		}
	check(value == expected, message + " — expected count " + QString::number(expected) + ", status: " + status);
}

void standardCorpusChecks(Editor &e, FindControls &find)
{
	const QString chars = standardCorpusChars();
	for (const auto &standard : standardClasses)
	{
		check(std::strlen(standard.matches) == (standardCorpusSize + 3) / 4,
			"fixed corpus bitstream width for " + QString::fromLatin1(standard.label));
		int encoded = 0;
		for (int i = 0; i < standardCorpusSize; ++i)
			encoded += standardMatch(standard, i) ? 1 : 0;
		check(encoded == standard.count, "fixed corpus bitstream count for " + QString::fromLatin1(standard.label));
	}
	QStringList inputLines;
	QStringList expectedLines;
	for (const auto &standard : standardClasses)
	{
		const QString label = QString::fromLatin1(standard.label);
		for (int i = 0; i < chars.size(); ++i)
		{
			const QString prefix = label + u'.' + QString::number(chars.at(i).unicode(), 16).toUpper().rightJustified(4, u'0') + u':';
			inputLines.append(prefix + chars.at(i));
			expectedLines.append(prefix + (standardMatch(standard, i) ? u'X' : chars.at(i)));
		}
	}
	const QString input = inputLines.join(u'\n');
	const QString expected = expectedLines.join(u'\n');
	find.matchCase.setChecked(false);
	e.reset(utf8Line(input));
	for (const auto &standard : standardClasses)
	{
		const QString pattern = QStringLiteral("(%1\\.[0-9A-F]{4}:)(%2)")
			.arg(QString::fromLatin1(standard.label), QString::fromLatin1(standard.expression));
		find.replaceNow(pattern, QStringLiteral("$1X"));
		checkStatusCount(find.status.text(), standard.count, "fixed corpus replacement count for " + QString::fromLatin1(standard.label));
	}
	const QByteArray expectedBytes = utf8Line(expected);
	checkExactBytes(e.text(), expectedBytes, QStringLiteral("4069-cell fixed Windows class matrix after public Replace All"));
	e.run(IDM_FILE_SAVE);
	waitUntil([&] { return !e.page.send(SCI_GETMODIFY); }, "fixed corpus replacement saves through the public command");
	checkExactBytes(readFile(QStringLiteral("regexwords.txt")), QByteArray("\xef\xbb\xbf") + expectedBytes,
		QStringLiteral("fixed corpus Save keeps exact BOM/CRLF bytes"));
	for (int i = 0; i < int(std::size(standardClasses)); ++i)
		e.run(IDM_EDIT_UNDO);
	checkExactBytes(e.text(), utf8Line(input), QStringLiteral("thirteen public Undo commands restore the fixed corpus"));
	e.run(IDM_FILE_SAVE);
	waitUntil([&] { return !e.page.send(SCI_GETMODIFY); }, "fixed corpus Undo saves through the public command");
	checkExactBytes(readFile(QStringLiteral("regexwords.txt")), QByteArray("\xef\xbb\xbf") + utf8Line(input),
		QStringLiteral("fixed corpus Undo+Save restores exact BOM/CRLF bytes"));
	std::puts("PASS regex Windows fixed CP1251/CP1252 corpus, 4069 combinations, Save and Undo");
	fflush(stdout);
}

void interactiveDocumentChecks(Editor &e)
{
	const QByteArray originalBytes = readFile(QStringLiteral("regexwords.txt"));
	const QString original = QStringLiteral("Latin_42 Привет мир Δείγμα 和文 —!?");
	e.reset(utf8Line(original));
	auto find = openReplace(e);

	// The exact reported defect: a UTF-8 BOM/CRLF document, one regex Replace All,
	// one Undo and Save. Every script is one \w word, while punctuation stays.
	find.replaceNow(QStringLiteral("\\w+"), QStringLiteral("X"));
	expectText(e, QStringLiteral("X X X X X —!?"), "multilingual Replace All result");
	checkStatusCount(find.status.text(), 5, "Replace All counts five Unicode words");
	check(e.page.send(SCI_GETMODIFY), "replacement leaves the document dirty");
	// Saving the replaced state first makes the following Undo cross the save
	// point, so the second Save really writes instead of being a clean no-op.
	e.run(IDM_FILE_SAVE);
	waitUntil([&] { return !e.page.send(SCI_GETMODIFY); }, "Ctrl+S saves the replaced document");
	check(readFile(QStringLiteral("regexwords.txt")) == QByteArray("\xef\xbb\xbf") + utf8Line(QStringLiteral("X X X X X —!?")),
		"Save writes the replaced text with exact BOM and CRLF bytes");
	e.run(IDM_EDIT_UNDO);
	expectText(e, original, "one Undo restores the multilingual original");
	check(e.page.send(SCI_GETMODIFY), "Undo across the save point is dirty and therefore saveable");
	e.run(IDM_FILE_SAVE);
	waitUntil([&] { return !e.page.send(SCI_GETMODIFY); }, "Ctrl+S saves the restored original");
	check(readFile(QStringLiteral("regexwords.txt")) == originalBytes, "Undo+Save restores the exact BOM and CRLF bytes");

	struct Case {
		QString input, needle, insert, expected;
		const char *name;
	};
	const Case cases[] = {
		{QStringLiteral("βeta 和文 123."), QStringLiteral("\\w+"), QStringLiteral("X"), QStringLiteral("X X X."), "mixed Greek/CJK/decimal word runs"},
		{QStringLiteral("café naïve Ångström façade"), QStringLiteral("\\w+"), QStringLiteral("X"), QStringLiteral("X X X X"), "Latin letters with diacritics"},
		{QStringLiteral("١٢٣ ۱۲۳ १२३ ４５²"), QStringLiteral("\\w+"), QStringLiteral("X"), QStringLiteral("X X X X"), "non-ASCII decimal digits and the Latin-1 superscript digit"},
		{QStringLiteral("Привет-mundo Δείγμα-和文"), QStringLiteral("(\\w+)-(\\w+)"), QStringLiteral("$2/$1"), QStringLiteral("mundo/Привет 和文/Δείγμα"), "groups and numeric backreferences in replacement"},
		{QStringLiteral("xβeta βeta"), QStringLiteral("\\bβeta\\b"), QStringLiteral("X"), QStringLiteral("xβeta X"), "Unicode word boundaries do not split inside a word"},
		{QStringLiteral("é,ß;+"), QStringLiteral("\\w"), QStringLiteral("X"), QStringLiteral("X,X;+"), "punctuation and symbols are not word characters"},
		{QStringLiteral("a b c"), QStringLiteral("\\w\\s+\\w"), QStringLiteral("X"), QStringLiteral("X c"), "Unicode whitespace in regex classes"},
		{QStringLiteral("CAFÉ café"), QStringLiteral("café"), QStringLiteral("X"), QStringLiteral("X X"), "case-insensitive Unicode folding"},
	};
	for (const auto &test : cases)
	{
		e.reset(utf8Line(test.input));
		find.matchCase.setChecked(false);
		find.replaceNow(test.needle, test.insert);
		expectText(e, test.expected, QString::fromLatin1(test.name));
	}

	// Win32 CT_CTYPE1 keeps the historical ASCII punctuation boundary: + and $
	// are punctuation even though Unicode calls them math/currency symbols. The
	// graph class is the resulting alpha|digit|punct composite, so Unicode
	// symbols and combining marks outside that boundary are not graph either.
	QString asciiPunctuation;
	for (char32_t u = 0x21; u <= 0x7e; ++u)
		if (!QChar::isLetterOrNumber(u))
			asciiPunctuation.append(QChar(u));
	check(asciiPunctuation.size() == 32, "ASCII punctuation sweep covers 32 printable non-alphanumeric bytes");
	for (const auto &pattern : {QStringLiteral("[[:punct:]]"), QStringLiteral("[[:graph:]]")})
	{
		e.reset(utf8Line(asciiPunctuation));
		find.replaceNow(pattern, QStringLiteral("X"));
		expectText(e, QString(asciiPunctuation.size(), u'X'), "ASCII printable punctuation sweep for " + pattern);
	}

	const QStringList matrixChars{
		QStringLiteral("A"), QStringLiteral("Ж"), QStringLiteral("汉"), QStringLiteral("é"), QStringLiteral("_"),
		QStringLiteral("١"), QStringLiteral("９"), QStringLiteral("!"), QStringLiteral("—"), QStringLiteral("+"),
		QStringLiteral("$"), QStringLiteral("€"), QStringLiteral("∑"), QStringLiteral(" "), QStringLiteral("\t"),
		QStringLiteral("\u00a0"), QStringLiteral("\u0301"), QStringLiteral("\u200d"), QStringLiteral("😀"), QStringLiteral("𐐀")};
	const auto matrixInput = matrixChars.join(u'\n');
	const bool punctMatch[] = {false, false, false, false, true, false, false, true, true, true,
		true, false, false, false, false, false, false, false, false, false};
	const bool graphMatch[] = {true, true, true, true, true, true, true, true, true, true,
		true, false, false, false, false, false, false, false, false, false};
	for (const auto &[pattern, matches, count] : {
			std::tuple{QStringLiteral("[[:punct:]]"), static_cast<const bool *>(punctMatch), 5},
			std::tuple{QStringLiteral("[[:graph:]]"), static_cast<const bool *>(graphMatch), 11}})
	{
		QStringList expectedChars;
		for (int i = 0; i < matrixChars.size(); ++i)
			expectedChars.append(matches[i] ? QStringLiteral("X") : matrixChars[i]);
		e.reset(utf8Line(matrixInput));
		find.replaceNow(pattern, QStringLiteral("X"));
		expectText(e, expectedChars.join(u'\n'), "20-character Windows matrix for " + pattern);
		checkStatusCount(find.status.text(), count, "matrix replacement count for " + pattern);
	}

	// The compact reproduction from acceptance: every ASCII punctuation byte in
	// A+$!A is replaced, then one Undo restores the editable buffer exactly.
	const QString compactInput = QStringLiteral("A+$!A");
	e.reset(utf8Line(compactInput));
	find.replaceNow(QStringLiteral("[[:punct:]]"), QStringLiteral("X"));
	expectText(e, QStringLiteral("AXXXA"), "compact [[:punct:]] reproduction includes + and $");
	e.run(IDM_EDIT_UNDO);
	expectText(e, compactInput, "one Undo restores the compact POSIX-class replacement");

	standardCorpusChecks(e, find);

	// In-selection replacement uses byte positions of the original UTF-8 text:
	// only the selected first two Cyrillic words change, the third remains intact.
	const QString selectionInput = QStringLiteral("Привет мир Привет");
	e.reset(utf8Line(selectionInput));
	const auto inputBytes = utf8Line(selectionInput);
	const auto firstEnd = inputBytes.indexOf(QStringLiteral(" Привет").toUtf8(), 1);
	check(firstEnd > 0, "selection fixture has a repeated Cyrillic word");
	e.page.send(SCI_SETSEL, 0, firstEnd);
	// Reopening the dialog with the selection already present is the ordinary
	// user route that enables the scope checkbox; then checking it is the user's
	// explicit choice even though this short fixture is below the auto-check threshold.
	find.dialog.close();
	pump();
	e.page.send(SCI_SETSEL, 0, firstEnd);
	e.run(IDM_SEARCH_REPLACE);
	waitUntil([&] { return find.dialog.isVisible(); }, "Replace dialog reopens over the existing selection");
	check(find.selection.isEnabled(), "In selection is enabled for the pre-existing selection");
	find.selection.setChecked(true);
	find.replaceNow(QStringLiteral("\\w+"), QStringLiteral("X"));
	expectText(e, QStringLiteral("X X Привет"), "regex Replace All inside a byte-based UTF-8 selection");
	find.selection.setChecked(false);

	// The read-only refusal path must not depend on the ASCII/Unicode class of the needle.
	e.reset(utf8Line(original));
	e.page.send(SCI_SETREADONLY, 1);
	find.replaceNow(QStringLiteral("\\w+"), QStringLiteral("X"));
	expectText(e, original, "read-only buffer refuses Unicode regex replacement unchanged");
	e.page.send(SCI_SETREADONLY, 0);

	// Normal mode remains literal, including a dot that would be special in regex mode.
	e.reset(utf8Line(QStringLiteral("A.B ACB")));
	find.fill(QStringLiteral("A.B"), QStringLiteral("X"), find.normal);
	find.replaceAll.click();
	pump();
	expectText(e, QStringLiteral("X ACB"), "normal mode stays literal next to regex mode");

	// Extended mode still interprets numeric escapes in both fields.
	e.reset(utf8Line(QStringLiteral("AB")));
	find.fill(QStringLiteral("\\x42"), QStringLiteral("\\x58"), find.extended);
	find.replaceAll.click();
	pump();
	expectText(e, QStringLiteral("AX"), "extended mode keeps numeric escape semantics");

	// Find All uses the shared match-enumeration route feeding Search Results,
	// not the replacement loop: the same Unicode classes must apply there too.
	e.reset(utf8Line(original));
	find.dialog.close();
	pump();
	e.run(IDM_SEARCH_FIND);
	waitUntil([&] { return find.dialog.isVisible(); }, "Find dialog opens for the shared enumeration route");
	find.fill(QStringLiteral("\\w+"), QStringLiteral("X"), find.regex);
	control<QPushButton>(find.dialog, "findAllCurrent").click();
	pump(80);
	checkStatusCount(find.status.text(), 5, "Find All enumerates five Unicode words");

	// Ordinary Find Next uses the same public search route for the fixed
	// Latin-1 boundary: € and ™ are not punctuation, while £ and the superscript
	// digit ¹ are. Positions are byte offsets in the UTF-8 document.
	e.reset(utf8Line(QStringLiteral("€£¹™©\u00ad")));
	find.fill(QStringLiteral("[[:punct:]]"), QStringLiteral("X"), find.regex);
	e.page.send(SCI_SETSEL, 0, 0);
	find.findNext.click();
	pump();
	auto selStart = e.page.send(SCI_GETSELECTIONSTART);
	auto selEnd = e.page.send(SCI_GETSELECTIONEND);
	check(selEnd > selStart && e.text().mid(selStart, selEnd - selStart) == QStringLiteral("£").toUtf8(),
		"ordinary Find Next selects £ as the first fixed-corpus punctuation match");
	find.findNext.click();
	pump();
	selStart = e.page.send(SCI_GETSELECTIONSTART);
	selEnd = e.page.send(SCI_GETSELECTIONEND);
	check(selEnd > selStart && e.text().mid(selStart, selEnd - selStart) == QStringLiteral("¹").toUtf8(),
		"ordinary Find Next selects superscript one as punctuation and a digit");
	// print is the Win32/Boost bit intersection, not Unicode isPrint: €, ™ and
	// U+02DC do not match, while A, space and the control+punctuation soft hyphen do.
	e.reset(QString(QStringLiteral("€™˜A \u00ad")).toUtf8());
	find.fill(QStringLiteral("[[:print:]]"), QStringLiteral("X"), find.regex);
	control<QPushButton>(find.dialog, "findAllCurrent").click();
	pump(80);
	checkStatusCount(find.status.text(), 3, "Find All enumerates the three fixed print intersections");
	find.dialog.close();
	pump();
	e.run(IDM_SEARCH_REPLACE);
	waitUntil([&] { return find.dialog.isVisible(); }, "Replace dialog reopens after Find All");

	// The Function List panel may hold the same Unicode regex locale internally;
	// replacing through the user route must behave identically with it visible.
	e.run(IDM_VIEW_FUNC_LIST);
	pump(60);
	e.reset(utf8Line(original));
	find.replaceNow(QStringLiteral("\\w+"), QStringLiteral("X"));
	expectText(e, QStringLiteral("X X X X X —!?"), "Unicode replacement with the Function List panel open");
	e.run(IDM_VIEW_FUNC_LIST);
	pump(30);

	// Replace All in All Opened Documents covers both real tabs, counts every
	// occurrence and keeps an independent undo chain in each document.
	auto *secondTabsWidget = e.tabs.widget(1);
	auto *second = qobject_cast<ScintillaEditBase *>(secondTabsWidget);
	check(second, "second opened document exists");
	e.reset(utf8Line(original));
	second->send(SCI_SETREADONLY, 0);
	second->send(SCI_SETUNDOCOLLECTION, 0);
	second->send(SCI_CLEARALL);
	const auto secondOriginal = utf8Line(QStringLiteral("βeta 和文 123."));
	second->sends(SCI_ADDTEXT, secondOriginal.size(), secondOriginal.constData());
	second->send(SCI_EMPTYUNDOBUFFER);
	second->send(SCI_SETSAVEPOINT);
	second->send(SCI_SETUNDOCOLLECTION, 1);
	// An unsaved typed prefix makes the second buffer genuinely dirty: the batch
	// route must use those in-memory edits and must not silently save or clean it.
	second->sends(SCI_INSERTTEXT, 0, "draft ");
	check(second->send(SCI_GETMODIFY), "second opened document starts dirty");
	find.fill(QStringLiteral("\\w+"), QStringLiteral("X"), find.regex);
	bool answered = false;
	acceptModal("replaceInOpenDocsConfirm", answered);
	find.replaceAllOpen.click();
	waitUntil([&] { return answered && !QApplication::activeModalWidget(); }, "opened-documents confirmation completes");
	expectText(e, QStringLiteral("X X X X X —!?"), "first document replaced through opened-documents route");
	const QByteArray secondResult {reinterpret_cast<const char *>(second->send(SCI_GETCHARACTERPOINTER)), second->send(SCI_GETLENGTH)};
	check(secondResult == utf8Line(QStringLiteral("X X X X.")), "second opened document replaced through opened-documents route");
	checkStatusCount(find.status.text(), 9, "opened-documents route counts nine Unicode replacements");
	check(e.page.send(SCI_CANUNDO) && second->send(SCI_CANUNDO), "each opened document keeps its replacement undo chain");
	check(second->send(SCI_GETMODIFY), "replacement in the dirty opened document does not silently save or clean it");
	find.dialog.close();
	pump();
	std::puts("PASS regex Unicode interactive document routes");
	fflush(stdout);
}

void fileChecks(Editor &e)
{
	const QString folder = QDir::current().absoluteFilePath(QStringLiteral("unicode-targets"));
	const QString firstPath = folder + QStringLiteral("/первый.txt");
	const QString secondPath = folder + QStringLiteral("/второй.txt");
	const QByteArray firstOriginal = QByteArray("\xef\xbb\xbf") + utf8Line(QStringLiteral("Latin_42 Привет мир Δείγμα 和文 —!?"));
	const QByteArray secondOriginal = utf8Line(QStringLiteral("βeta 和文 123."), "\n");
	writeFile(firstPath, firstOriginal);
	writeFile(secondPath, secondOriginal);

	auto find = openFiles(e);
	find.fill(QStringLiteral("\\w+"), QStringLiteral("X"), find.regex);
	find.filters.setEditText(QStringLiteral("*.txt"));
	find.directory.setEditText(folder);
	bool answered = false;
	acceptModal("replaceInFilesConfirm", answered);
	find.replaceInFiles.click();
	waitUntil([&] { return answered && !QApplication::activeModalWidget() && !find.status.text().isEmpty(); },
		"replace-in-files confirmation and worker complete");
	const QByteArray firstExpected = QByteArray("\xef\xbb\xbf") + utf8Line(QStringLiteral("X X X X X —!?"));
	const QByteArray secondExpected = utf8Line(QStringLiteral("X X X."), "\n");
	check(readFile(firstPath) == firstExpected, "replace-in-files preserves BOM/CRLF exactly");
	check(readFile(secondPath) == secondExpected, "replace-in-files preserves LF and surrounding punctuation exactly");
	checkStatusCount(find.status.text(), 8, "replace-in-files counts eight Unicode replacements");
	find.dialog.close();
	pump();

	// The same POSIX class semantics apply to real disk writes: both files keep
	// their BOM while one uses CRLF and the other LF. Besides the historical
	// ASCII +/$, the fixed Latin-1 boundary covers punctuation that is
	// simultaneously alphabetic (µ) or a digit (¹), while € and ™ stay intact.
	const QString classFolder = QDir::current().absoluteFilePath(QStringLiteral("unicode-class-targets"));
	const QString crlfPath = classFolder + QStringLiteral("/классы-crlf.txt");
	const QString lfPath = classFolder + QStringLiteral("/классы-lf.txt");
	const QString classInput = QStringLiteral("A+$£¹™©µ€×÷\u00ad");
	const QString classExpected = QStringLiteral("AXXXX™XX€XXX");
	writeFile(crlfPath, QByteArray("\xef\xbb\xbf") + utf8Line(classInput));
	writeFile(lfPath, QByteArray("\xef\xbb\xbf") + utf8Line(classInput, "\n"));
	auto classFind = openFiles(e);
	classFind.fill(QStringLiteral("[[:punct:]]"), QStringLiteral("X"), classFind.regex);
	classFind.filters.setEditText(QStringLiteral("*.txt"));
	classFind.directory.setEditText(classFolder);
	answered = false;
	acceptModal("replaceInFilesConfirm", answered);
	classFind.replaceInFiles.click();
	waitUntil([&] { return answered && !QApplication::activeModalWidget() && !classFind.status.text().isEmpty(); },
		"POSIX-class replace-in-files confirmation and worker complete");
	check(readFile(crlfPath) == QByteArray("\xef\xbb\xbf") + utf8Line(classExpected),
		"fixed-class file replacement preserves BOM/CRLF exactly");
	check(readFile(lfPath) == QByteArray("\xef\xbb\xbf") + utf8Line(classExpected, "\n"),
		"fixed-class file replacement preserves BOM/LF exactly");
	checkStatusCount(classFind.status.text(), 18, "fixed-class replace-in-files counts eighteen replacements");
	classFind.dialog.close();
	pump();

	// Declining the same directory replacement is a real cancel answer, not an
	// absent worker: both target files remain byte-identical before the dialog closes.
	const QString cancelFolder = QDir::current().absoluteFilePath(QStringLiteral("unicode-class-cancel"));
	const QString cancelFirstPath = cancelFolder + QStringLiteral("/первый.txt");
	const QString cancelSecondPath = cancelFolder + QStringLiteral("/второй.txt");
	writeFile(cancelFirstPath, QByteArray("\xef\xbb\xbf") + utf8Line(classInput));
	writeFile(cancelSecondPath, QByteArray("\xef\xbb\xbf") + utf8Line(classInput, "\n"));
	auto cancelFind = openFiles(e);
	cancelFind.fill(QStringLiteral("[[:punct:]]"), QStringLiteral("X"), cancelFind.regex);
	cancelFind.filters.setEditText(QStringLiteral("*.txt"));
	cancelFind.directory.setEditText(cancelFolder);
	answered = false;
	cancelModal("replaceInFilesConfirm", answered);
	cancelFind.replaceInFiles.click();
	waitUntil([&] { return answered && !QApplication::activeModalWidget(); }, "replace-in-files cancel confirmation completes");
	check(readFile(cancelFirstPath) == QByteArray("\xef\xbb\xbf") + utf8Line(classInput),
		"cancel leaves the first fixed-class file byte-identical");
	check(readFile(cancelSecondPath) == QByteArray("\xef\xbb\xbf") + utf8Line(classInput, "\n"),
		"cancel leaves the second fixed-class file byte-identical");
	cancelFind.dialog.close();
	pump();
	std::puts("PASS regex Unicode replace-in-files route");
	fflush(stdout);
}

QAction *macroAction(Editor &e, const QString &name)
{
	for (auto *menu : e.window.findChildren<QMenu *>())
		for (auto *item : menu->actions())
			if (item->text() == name)
				return item;
	qFatal("regex-unicode: missing saved macro %s", qPrintable(name));
}

void macroChecks(Editor &e)
{
	const QByteArray original = utf8Line(QStringLiteral("Latin_42 Привет мир Δείγμα 和文 —!?"));
	e.reset(original);
	macroAction(e, QStringLiteral("unicode-current-regex"))->trigger();
	pump(80);
	expectText(e, QStringLiteral("X X X X X —!?"), "Windows-format current-document macro replays Unicode regex");
	e.page.send(SCI_UNDO);
	check(e.text() == original, "one Undo reverts the current-document macro replacement");

	bool answered = false;
	acceptModal("replaceInFilesConfirm", answered);
	macroAction(e, QStringLiteral("unicode-files-regex"))->trigger();
	waitUntil([&] { return answered && !QApplication::activeModalWidget(); }, "Windows-format file macro confirmation completes");
	const QString root = QStringLiteral("unicode-macro-targets");
	const QByteArray firstExpected = QByteArray("\xef\xbb\xbf") + utf8Line(QStringLiteral("X X X X X —!?"));
	const QByteArray secondExpected = utf8Line(QStringLiteral("X X X."), "\n");
	const auto firstActual = readFile(root + QStringLiteral("/Первый.txt"));
	check(firstActual == firstExpected, "Windows-format file macro preserves BOM/CRLF exactly — actual hex " + firstActual.toHex());
	const auto secondActual = readFile(root + QStringLiteral("/Второй.txt"));
	check(secondActual == secondExpected, "Windows-format file macro preserves LF exactly — actual hex " + secondActual.toHex());

	// The saved-macro route uses the same fixed Latin-1 classes, including the
	// overlapping punctuation/letter and punctuation/digit bits.
	const QString standardInput = QStringLiteral("A+$£¹™©µ€×÷\u00ad");
	const QString standardExpected = QStringLiteral("AXXXX™XX€XXX");
	e.reset(utf8Line(standardInput));
	macroAction(e, QStringLiteral("unicode-current-standard"))->trigger();
	pump(80);
	expectText(e, standardExpected, "Windows-format current-document macro replays fixed standard classes");
	e.page.send(SCI_UNDO);
	check(e.text() == utf8Line(standardInput), "one Undo reverts the fixed-class current-document macro");
	const QByteArray ignoredBytes("preserved raw\r\n");
	writeFile(root + QStringLiteral("/Чужой.bak"), ignoredBytes);
	writeFile(root + QStringLiteral("/Первый.txt"), QByteArray("\xef\xbb\xbf") + utf8Line(standardInput));
	writeFile(root + QStringLiteral("/Второй.txt"), utf8Line(standardInput, "\n"));
	answered = false;
	acceptModal("replaceInFilesConfirm", answered);
	macroAction(e, QStringLiteral("unicode-files-standard"))->trigger();
	waitUntil([&] { return answered && !QApplication::activeModalWidget(); }, "Windows-format fixed-class file macro confirmation completes");
	const auto firstStandardActual = readFile(root + QStringLiteral("/Первый.txt"));
	check(firstStandardActual == QByteArray("\xef\xbb\xbf") + utf8Line(standardExpected),
		"Windows-format fixed-class macro preserves BOM/CRLF exactly — actual hex " + firstStandardActual.toHex());
	const auto secondStandardActual = readFile(root + QStringLiteral("/Второй.txt"));
	check(secondStandardActual == utf8Line(standardExpected, "\n"),
		"Windows-format fixed-class macro preserves LF exactly — actual hex " + secondStandardActual.toHex());
	check(readFile(root + QStringLiteral("/Чужой.bak")) == ignoredBytes,
		"fixed-class file macro leaves the extension-excluded file byte-identical");

	// Cancelling the recorded folder operation must be a real negative answer:
	// no file worker rewrites the targets or the excluded file, and the unrelated
	// dirty editor keeps one independent undo step for its own insertion.
	writeFile(root + QStringLiteral("/Первый.txt"), QByteArray("\xef\xbb\xbf") + utf8Line(standardInput));
	writeFile(root + QStringLiteral("/Второй.txt"), utf8Line(standardInput, "\n"));
	writeFile(root + QStringLiteral("/Чужой.bak"), ignoredBytes);
	const QByteArray draftOriginal = utf8Line(QStringLiteral("unrelated draft"));
	e.reset(draftOriginal);
	e.page.sends(SCI_INSERTTEXT, e.page.send(SCI_GETLENGTH), "Z");
	const QByteArray draftEdited = draftOriginal + 'Z';
	check(e.text() == draftEdited && e.page.send(SCI_GETMODIFY), "unrelated draft starts dirty before folder macro cancel");
	answered = false;
	cancelModal("replaceInFilesConfirm", answered);
	macroAction(e, QStringLiteral("unicode-files-standard"))->trigger();
	waitUntil([&] { return answered && !QApplication::activeModalWidget(); }, "Windows-format fixed-class file macro cancel completes");
	check(e.text() == draftEdited && e.page.send(SCI_GETMODIFY), "folder macro cancel preserves the unrelated dirty draft");
	e.run(IDM_EDIT_UNDO);
	pump();
	check(e.text() == draftOriginal && !e.page.send(SCI_GETMODIFY), "one public Undo reverts the unrelated draft after folder macro cancel");
	check(readFile(root + QStringLiteral("/Первый.txt")) == QByteArray("\xef\xbb\xbf") + utf8Line(standardInput),
		"folder macro cancel leaves the first target byte-identical");
	check(readFile(root + QStringLiteral("/Второй.txt")) == utf8Line(standardInput, "\n"),
		"folder macro cancel leaves the second target byte-identical");
	check(readFile(root + QStringLiteral("/Чужой.bak")) == ignoredBytes,
		"folder macro cancel leaves the extension-excluded file byte-identical");
	std::puts("PASS regex Unicode Windows-format macro playback");
	fflush(stdout);
}

void verify()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *window = qobject_cast<QMainWindow *>(widget))
		{
			auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
			check(tabs && tabs->count() >= 1, "document tabs exist");
			// The file-opening order leaves the last command-line document active;
			// the byte-exact save checks below intentionally bind to the first tab.
			tabs->setCurrentIndex(0);
			pump();
			auto *page = qobject_cast<ScintillaEditBase *>(tabs->widget(0));
			check(page, "real editor");
			Editor editor{*window, *tabs, *page};
			const auto stage = qgetenv("PREVIEW_REGEX_STAGE");
			if (stage == "macro")
				macroChecks(editor);
			else if (stage == "user")
			{
				interactiveDocumentChecks(editor);
				fileChecks(editor);
			}
			else
				qFatal("regex-unicode: unknown stage %s", stage.constData());
			::_exit(0);
		}
	qFatal("regex-unicode: missing main editor window");
}

void schedule() { QTimer::singleShot(0, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
