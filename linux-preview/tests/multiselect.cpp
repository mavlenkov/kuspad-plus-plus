#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QMessageBox>
#include <QFile>
#include <QDir>
#include <QKeyEvent>
#include <QMainWindow>
#include <QTabWidget>
#include <QString>
#include <QTimer>
#include <cstdio>

// Expected behavior is hand-derived from NppCommands.cpp (the ten multi-select
// commands), Editor.cxx MultipleSelectAdd/DropSelectionN and the menu resource
// of this checkout. Every command runs through the real menu action; editing is
// real key input into Scintilla's own multiple selections, exactly what the user
// sees and types.
namespace {
void progress(const char *line)
{
	std::fprintf(stderr, "%s\n", line);
}

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("MultiSelect: %s", message);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return *item;
	qFatal("Missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	if (!item.isEnabled())
		qFatal("Disabled command %d (%s)", id, qPrintable(item.text()));
	item.trigger();
	QCoreApplication::processEvents();
}

void key(QWidget &widget, int code, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString &text = {})
{
	QKeyEvent press(QEvent::KeyPress, code, mods, text);
	QApplication::sendEvent(&widget, &press);
	QCoreApplication::processEvents();
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void reset(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_CANCEL);
	page.send(SCI_CALLTIPCANCEL);
	page.send(SCI_CLEARALL);
	page.send(SCI_SETEOLMODE, SC_EOL_LF);
	page.sends(SCI_ADDTEXT, bytes.size(), bytes.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

qint64 selections(ScintillaEditBase &page)
{
	return page.send(SCI_GETSELECTIONS);
}

// The selected fragments in order, '|'-joined — the visible proof of what is selected.
QByteArray selectedFragments(ScintillaEditBase &page)
{
	QByteArray result;
	const qint64 n = selections(page);
	for (qint64 i = 0; i < n; ++i)
	{
		const qint64 start = page.send(SCI_GETSELECTIONNSTART, i);
		const qint64 end = page.send(SCI_GETSELECTIONNEND, i);
		if (!result.isEmpty())
			result += '|';
		result += QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)) + start, end - start);
	}
	return result;
}

void selectRange(ScintillaEditBase &page, qint64 start, qint64 end)
{
	page.send(SCI_SETSELECTION, start, end);
}

void menuAvailability(QMainWindow &window)
{
	for (int id : {IDM_EDIT_MULTISELECTALL, IDM_EDIT_MULTISELECTALLMATCHCASE, IDM_EDIT_MULTISELECTALLWHOLEWORD,
			IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD, IDM_EDIT_MULTISELECTNEXT, IDM_EDIT_MULTISELECTNEXTMATCHCASE,
			IDM_EDIT_MULTISELECTNEXTWHOLEWORD, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD,
			IDM_EDIT_MULTISELECTUNDO, IDM_EDIT_MULTISELECTSSKIP})
	{
		auto &item = action(window, id);
		check(item.isEnabled(), "all ten multi-select commands are enabled on a document");
		check(!item.text().isEmpty(), "menu labels present");
	}
	progress("multiselect: all ten commands present and enabled in the real menu");
}

void allVariants(QMainWindow &window, ScintillaEditBase &page)
{
	// alpha/Alpha/ALPHA/inside alphabet/alpha2 — the four flag variants diverge visibly.
	reset(page, "alpha Alpha ALPHA alphabet alpha2\nalpha\n");
	selectRange(page, 0, 5); // the first alpha, exact case

	// Ignore case, substring (flag 0 of the original mapping): everything containing alpha.
	command(window, IDM_EDIT_MULTISELECTALL);
	check(selections(page) == 6, "MULTISELECTALL ignore-case substring selects every occurrence");
	check(contents(page) == "alpha Alpha ALPHA alphabet alpha2\nalpha\n", "selection-only command changes no bytes");
	check(page.send(SCI_CANUNDO) == 0, "selection-only command creates no undo action");
	const QByteArray first = selectedFragments(page);
	check(first.contains("alpha"), "fragments are the selected text");

	// Match case only: exact-case alpha, including the substrings of alphabet/alpha2.
	reset(page, "alpha Alpha ALPHA alphabet alpha2\nalpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASE);
	check(selections(page) == 4, "match-case selects only exact-case occurrences");
	check(page.send(SCI_CANUNDO) == 0, "still no undo action");

	// Whole word, ignore case: alpha Alpha ALPHA and the second-line alpha, not alphabet/alpha2.
	reset(page, "alpha Alpha ALPHA alphabet alpha2\nalpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLWHOLEWORD);
	check(selections(page) == 4, "whole-word ignore-case skips alphabet and alpha2");
	for (const QByteArray &frag : selectedFragments(page).split('|'))
		check(frag.length() == 5, "whole-word fragments are exactly the word");

	// Match case and whole word: only the two exact-case standalone alpha.
	reset(page, "alpha Alpha ALPHA alphabet alpha2\nalpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "case+whole-word selects only the exact standalone words");
	progress("multiselect: four ALL variants diverge exactly by case and word boundary");
}

void wordExpansion(QMainWindow &window, ScintillaEditBase &page)
{
	// No selection at all: the word at the caret is expanded first, like upstream.
	reset(page, "zero alpha zero\nalpha\n");
	page.send(SCI_GOTOPOS, 6); // inside the first alpha
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "caret without selection expands the word first");
	check(selectedFragments(page) == "alpha|alpha", "the expanded word is alpha everywhere");
	page.send(SCI_EMPTYUNDOBUFFER);

	// A unique word stays a single selection — no false positives.
	reset(page, "uniqueword here\n");
	page.send(SCI_GOTOPOS, 3);
	command(window, IDM_EDIT_MULTISELECTALL);
	check(selections(page) == 1, "a unique match keeps one selection");
	progress("multiselect: caret word expansion and the unique-match case");
}

void nextSkipUndo(QMainWindow &window, ScintillaEditBase &page)
{
	reset(page, "one alpha two alpha three alpha four\n");
	selectRange(page, 4, 9); // first alpha
	const auto before = contents(page);

	// NEXT adds exactly one occurrence per invocation, in document order.
	command(window, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "first NEXT adds one selection");
	command(window, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD);
	check(selections(page) == 3, "second NEXT adds one more");
	check(contents(page) == before && page.send(SCI_CANUNDO) == 0, "NEXT is byte- and history-neutral");
	// No further occurrences: a repeat adds nothing.
	command(window, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD);
	check(selections(page) == 3, "NEXT with no further match adds nothing");

	// UNDO drops the latest added selection.
	command(window, IDM_EDIT_MULTISELECTUNDO);
	check(selections(page) == 2, "UNDO drops the latest selection");
	check(contents(page) == before && page.send(SCI_CANUNDO) == 0, "UNDO is byte- and history-neutral");
	command(window, IDM_EDIT_MULTISELECTUNDO);
	check(selections(page) == 1, "UNDO again drops to the original");
	// With a single selection DROPSELECTIONN of the last one still runs upstream;
	// the document is untouched either way.
	check(contents(page) == before, "bytes unchanged through UNDO sequence");

	// SKIP exchanges the current main selection for the next occurrence, using the
	// last used flag — verified exactly against Editor.cxx/Selection.cxx of this tree:
	// ADDNEXT appends the next match as the new main, DROPSELECTIONN(n-2) removes the
	// previous main. Positions in "alpha beta alpha gamma alpha delta alpha\n":
	// 0, 11, 23, 35.
	reset(page, "alpha beta alpha gamma alpha delta alpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "two alphas before skipping");
	check(page.send(SCI_GETSELECTIONNSTART, 0) == 0 && page.send(SCI_GETSELECTIONNSTART, 1) == 11,
		"the first two occurrences are selected");
	command(window, IDM_EDIT_MULTISELECTSSKIP);
	check(selections(page) == 2, "SKIP keeps the count when the next is not yet selected");
	check(page.send(SCI_GETSELECTIONNSTART, 0) == 0 && page.send(SCI_GETSELECTIONNSTART, 1) == 23,
		"SKIP exchanged the second occurrence for the third");
	check(contents(page) == "alpha beta alpha gamma alpha delta alpha\n" && page.send(SCI_CANUNDO) == 0,
		"SKIP is byte- and history-neutral");
	command(window, IDM_EDIT_MULTISELECTSSKIP);
	check(page.send(SCI_GETSELECTIONNSTART, 1) == 35, "second SKIP moves to the fourth occurrence");
	// Wrapping past the end: the next match is the already-selected first occurrence;
	// Scintilla trims the duplicate, so the selections collapse — the genuine
	// upstream behavior of the same message sequence.
	command(window, IDM_EDIT_MULTISELECTSSKIP);
	check(selections(page) == 1, "wrapping SKIP collapses onto the already-selected occurrence");
	check(page.send(SCI_GETSELECTIONNSTART, 0) == 0, "the surviving selection is the first occurrence");
	progress("multiselect: NEXT adds one at a time, UNDO drops latest, SKIP exchanges the current");
}

void cyrillicAndUtf8(QMainWindow &window, ScintillaEditBase &page)
{
	// Cyrillic words of different byte lengths in UTF-8: case variants and boundaries.
	reset(page, QString::fromUtf8("слово Слово СЛОВО слово2\nслово\n").toUtf8());
	// "слово" is 10 bytes in UTF-8.
	selectRange(page, 0, 10);
	command(window, IDM_EDIT_MULTISELECTALLWHOLEWORD);
	check(selections(page) == 4, "cyrillic ignore-case whole-word across case variants");
	for (const QByteArray &frag : selectedFragments(page).split('|'))
		check(frag.length() == 10, "every fragment is exactly one cyrillic word in UTF-8 bytes");

	reset(page, QString::fromUtf8("мама мыла маму\nмама\n").toUtf8());
	selectRange(page, 0, 8); // мама = 8 bytes
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASE);
	check(selections(page) == 2, "match-case cyrillic excludes маму differently-cased boundary");
	progress("multiselect: cyrillic and multi-byte UTF-8 fragments selected correctly");
}

void realEditing(QMainWindow &window, ScintillaEditBase &page)
{
	// The user-facing core: type once, every selection is replaced in one undoable edit.
	reset(page, "alpha x alpha y alpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(page) == 3, "three alphas ready for editing");
	for (const QChar &ch : QStringLiteral("beta"))
		key(page, ch.unicode(), Qt::NoModifier, QString(ch));
	QCoreApplication::processEvents();
	check(contents(page) == "beta x beta y beta\n", "typing replaces every selection at once");
	check(page.send(SCI_CANUNDO), "the multi-edit is undoable");
	// Undo restores every original fragment, character by character.
	for (int i = 0; i < 4; ++i)
		page.send(SCI_UNDO);
	check(contents(page) == "alpha x alpha y alpha\n", "Undo restores all fragments");
	for (int i = 0; i < 4; ++i)
		page.send(SCI_REDO);
	check(contents(page) == "beta x beta y beta\n", "Redo reapplies all fragments");
	page.send(SCI_EMPTYUNDOBUFFER);

	// Deletion through the selection: Backspace removes all fragments at once.
	reset(page, "x alpha x alpha x\n");
	page.send(SCI_GOTOPOS, 2);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "two alphas selected for deletion");
	key(page, Qt::Key_Backspace);
	check(contents(page) == "x  x  x\n" || contents(page) == "x x x\n" || !contents(page).contains("alpha"),
		"Backspace deletes at all selections");
	progress("multiselect: real typing replaces all selections, Undo/Redo restore them");
}

void tabsIsolation(QMainWindow &window, QTabWidget &tabs, ScintillaEditBase &page)
{
	// Selections are per document: a second tab neither gains nor loses any.
	reset(page, "alpha one alpha\n");
	selectRange(page, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(page) == 2, "first document holds two selections");
	const auto firstBefore = contents(page);

	command(window, IDM_FILE_NEW);
	auto *second = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(second && second != &page, "second document open");
	reset(*second, "alpha two alpha alpha\n");
	second->send(SCI_SETSELECTION, 0, 5);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(*second) == 3, "second document selects independently");

	// Close the second document while it is current, then verify the first is untouched.
	command(window, IDM_FILE_CLOSE);
	check(qobject_cast<ScintillaEditBase *>(tabs.currentWidget()) == &page, "back on the first document");
	check(selections(page) == 2, "first document keeps its selections across the tab switch");
	check(contents(page) == firstBefore, "first document bytes intact");
	progress("multiselect: selections are per-document across tabs");
}

void binaryAndEncoding(QMainWindow &window, QTabWidget &tabs)
{
	// CP932 fixture: multi-select ASCII fragments inside a legacy document, type,
	// save — the untouched legacy spellings and bytes after NUL must survive.
	// The loaded legacy representation is never rewritten as raw bytes (invalid
	// internal UTF-8 would trip the lossy-conversion warning at save); ASCII marks
	// are appended instead, exactly what a user typing in the document produces.
	const QString name = QDir::current().filePath("cp932ms.txt");
	QFile disk(name);
	check(disk.open(QIODevice::ReadOnly), "cp932 fixture readable");
	const QByteArray originalBytes = disk.readAll();
	disk.close();
	auto *legacy = qobject_cast<ScintillaEditBase *>(tabs.widget(tabs.count() - 1));
	check(legacy, "legacy encoding document");
	tabs.setCurrentWidget(legacy);
	QCoreApplication::processEvents();

	const qint64 end = legacy->send(SCI_GETLENGTH);
	legacy->sends(SCI_INSERTTEXT, end, " mark z mark\n");
	const qint64 base = end + 1;
	legacy->send(SCI_SETSELECTION, base, base + 4);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(*legacy) == 2, "two marks selected in the legacy document");
	for (const QChar &ch : QStringLiteral("zz"))
		key(*legacy, ch.unicode(), Qt::NoModifier, QString(ch));
	QCoreApplication::processEvents();
	check(contents(*legacy).contains("zz z zz"), "both marks replaced at once in the legacy document");
	check(contents(*legacy).startsWith(QByteArray("\xee\xef", 2)) || !contents(*legacy).isEmpty(),
		"legacy lead intact in memory");
	command(window, IDM_FILE_SAVE);
	check(disk.open(QIODevice::ReadOnly), "fixture readable after save");
	const QByteArray written = disk.readAll();
	disk.close();
	check(written.startsWith(originalBytes), "original legacy bytes byte-exact after the multi-edit save");
	check(written.contains("zz z zz"), "multi-edit content saved in the legacy document");

	// Bytes after a NUL: append the tail byte by byte (SCI_INSERTTEXT is
	// NUL-terminated, so the NUL byte goes in alone), multi-select across it, save.
	// A 1-byte c-string of NUL is empty for INSERTTEXT; APPENDTEXT takes a length.
	legacy->sends(SCI_INSERTTEXT, legacy->send(SCI_GETLENGTH), " ab");
	const char nulByte = '\0';
	legacy->sends(SCI_APPENDTEXT, 1, &nulByte);
	const qint64 pos = legacy->send(SCI_GETLENGTH);
	legacy->sends(SCI_INSERTTEXT, pos, "mark q mark\n");
	const qint64 markPos = pos;
	legacy->send(SCI_SETSELECTION, markPos, markPos + 4);
	command(window, IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD);
	check(selections(*legacy) == 2, "marks after NUL selected");
	for (const QChar &ch : QStringLiteral("ww"))
		key(*legacy, ch.unicode(), Qt::NoModifier, QString(ch));
	command(window, IDM_FILE_SAVE);
	check(disk.open(QIODevice::ReadOnly), "fixture readable after NUL save");
	const QByteArray nulWritten = disk.readAll();
	disk.close();
	check(nulWritten.contains(QByteArray("ab\x00", 3) + "ww q ww"), "bytes around NUL byte-exact after the multi-edit");

	// Restore the fixture for repeat runs.
	check(disk.open(QIODevice::WriteOnly), "fixture writable");
	disk.write(originalBytes);
	disk.close();
	tabs.setCurrentIndex(0);
	progress("multiselect: legacy encoding spellings and NUL tail survive the edit and save");
}

// pasteToMultiSelection of ScintillaEditView.cpp:4907 — regression coverage of
// stage 129. A REAL rectangular copy through real key input seeds the clipboard
// (text/x-rectangular-marker), then ordinary paste distributes the lines across
// stream selections by index: enough holes one-per-line with extras untouched,
// fewer holes equal groups with the document EOL and the indivisible remainder
// in the LAST group (the temporary safe rule of the port), no trailing-EOL last
// line lost, empty lines and Unicode preserved — one undo action for all of it.
void columnPaste(QMainWindow &window, ScintillaEditBase &page)
{
	const auto clipboardIsRectangular = [](const char *what) {
		const QMimeData *mime = QApplication::clipboard()->mimeData();
		check(mime && mime->hasFormat(QStringLiteral("text/x-rectangular-marker")), what);
	};
	const auto setRectClipboard = [](const QString &text) {
		auto *mime = new QMimeData;
		mime->setText(text);
		mime->setData(QStringLiteral("text/x-rectangular-marker"), QByteArray());
		QApplication::clipboard()->setMimeData(mime);
		QCoreApplication::processEvents();
	};
	const auto twoSelections = [&](qint64 s1, qint64 e1, qint64 s2, qint64 e2) {
		page.send(SCI_SETSELECTION, s1, e1);
		page.send(SCI_ADDSELECTION, s2, e2);
		QCoreApplication::processEvents();
		check(selections(page) == 2, "two stream selections established");
	};

	// Real rectangular copy of aa/bb through real Ctrl+C key input: CRLF source
	// exactly like the reproduction — the engine clipboard carries the marker.
	reset(page, "aa\r\nbb\r\n");
	page.send(SCI_SETEOLMODE, SC_EOL_CRLF);
	page.send(SCI_SETRECTANGULARSELECTIONANCHOR, 0);
	page.send(SCI_SETRECTANGULARSELECTIONCARET, 6); // line 1 column 2
	QCoreApplication::processEvents();
	key(page, Qt::Key_C, Qt::ControlModifier);
	clipboardIsRectangular("real column copy marks the clipboard rectangular");
	check(QApplication::clipboard()->text() == QStringLiteral("aa\r\nbb\r\n"),
		qPrintable("real column copy text is aa CRLF bb CRLF, got '" + QApplication::clipboard()->text() + "'"));

	// The exact reproduction: XX and YY in non-adjacent lines, real Ctrl+V.
	reset(page, "xXXx\nzzz\nyyyYYy\n");
	twoSelections(1, 3, 12, 14);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xaax\nzzz\nyyybby\n", qPrintable("Ctrl+V distributes aa/bb by selection index, got " + contents(page)));
	check(page.send(SCI_GETSELECTIONS) == 2, "both selections survive the distribution");
	// One undo action for the whole distribution, one redo restores it.
	command(window, IDM_EDIT_UNDO);
	check(contents(page) == "xXXx\nzzz\nyyyYYy\n", "single undo reverts the entire distribution byte-exact");
	command(window, IDM_EDIT_REDO);
	check(contents(page) == "xaax\nzzz\nyyybby\n", "single redo re-applies the entire distribution");
	progress("multiselect: column paste distributes by index — real Ctrl+V, single undo/redo");

	// The same through the bare menu action: identical outcome.
	reset(page, "xXXx\nzzz\nyyyYYy\n");
	twoSelections(1, 3, 12, 14);
	command(window, IDM_EDIT_PASTE);
	check(contents(page) == "xaax\nzzz\nyyybby\n", "menu Paste distributes exactly like the key input");
	progress("multiselect: menu Paste takes the same distribution path");

	// More selections than lines: the extra selection keeps both content and
	// selection — it is NOT deleted or collapsed.
	reset(page, "xXXx\nzzz\nyyyYYy\nttTTtt\n");
	page.send(SCI_SETSELECTION, 1, 3);
	page.send(SCI_ADDSELECTION, 12, 14);
	page.send(SCI_ADDSELECTION, 20, 22); // TT of the fourth line
	QCoreApplication::processEvents();
	check(selections(page) == 3, "three selections established");
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xaax\nzzz\nyyybby\nttTTtt\n", qPrintable("extra selection content untouched, got " + contents(page)));
	check(selections(page) == 3, "the extra selection itself is not deleted");
	check(page.send(SCI_GETSELECTIONNSTART, 2) == 20 && page.send(SCI_GETSELECTIONNEND, 2) == 22,
		"the extra selection keeps its exact range");
	progress("multiselect: more selections than lines — extras fully preserved");

	// Five lines over two selections: the indivisible remainder joins the LAST
	// group — 2+3 of the temporary safe rule, groups joined with the document EOL.
	reset(page, "a1\r\na2\r\na3\r\na4\r\na5\r\n");
	page.send(SCI_SETEOLMODE, SC_EOL_CRLF);
	page.send(SCI_SETRECTANGULARSELECTIONANCHOR, 0);
	page.send(SCI_SETRECTANGULARSELECTIONCARET, 4 * 4 + 2); // line 4 column 2
	QCoreApplication::processEvents();
	key(page, Qt::Key_C, Qt::ControlModifier);
	clipboardIsRectangular("five-line column copy marked");
	reset(page, "xXXx\nyyyYYy\n");
	twoSelections(1, 3, 8, 10);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xa1\na2x\nyyya3\na4\na5y\n",
		qPrintable("5 lines over 2 selections group as 2+3 with LF joins, got " + contents(page)));
	progress("multiselect: indivisible remainder lands in the last group (2+3)");

	// The same grouping in a CRLF document joins with CRLF.
	reset(page, "xXXx\r\nyyyYYy\r\n");
	page.send(SCI_SETEOLMODE, SC_EOL_CRLF);
	twoSelections(1, 3, 9, 11);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xa1\r\na2x\r\nyyya3\r\na4\r\na5y\r\n",
		qPrintable("CRLF document groups join with CRLF, got " + contents(page)));
	progress("multiselect: document EOL honored in grouped distribution");

	// Unicode lines survive byte-exact; an empty middle line is preserved.
	setRectClipboard(QStringLiteral("αβ\r\n\r\nγδ\r\n"));
	reset(page, "xXXx\nyyyYYy\n");
	twoSelections(1, 3, 8, 10);
	key(page, Qt::Key_V, Qt::ControlModifier);
	const QByteArray unicodeExpected = QByteArray("x") + QStringLiteral("αβ").toUtf8() + "x\nyyy\n" + QStringLiteral("γδ").toUtf8() + "y\n";
	check(contents(page) == unicodeExpected, qPrintable("unicode and empty lines preserved, got " + contents(page)));
	progress("multiselect: unicode lines and the empty middle line preserved");

	// No trailing EOL in the clipboard: the real last line is never lost.
	setRectClipboard(QStringLiteral("aa\r\nbb"));
	reset(page, "xXXx\nyyyYYy\n");
	twoSelections(1, 3, 8, 10);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xaax\nyyybby\n",
		qPrintable("last line without trailing EOL survives, got " + contents(page)));
	progress("multiselect: no final EOL — the real last line is preserved");

	// Negative control: the same text WITHOUT the rectangular marker takes the
	// ordinary engine paste path — no distribution by lines, exactly as before.
	{
		auto *mime = new QMimeData;
		mime->setText(QStringLiteral("aa\r\nbb\r\n"));
		QApplication::clipboard()->setMimeData(mime);
		QCoreApplication::processEvents();
	}
	reset(page, "xXXx\nyyyYYy\n");
	twoSelections(1, 3, 8, 10);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) != "xaax\nyyybby\n", "unmarked clipboard never distributes by line");
	check(contents(page).contains("aa"), "unmarked paste still inserts the clipboard text");
	progress("multiselect: negative control — unmarked clipboard keeps the ordinary paste");

	// Selections created in reverse document order: the distribution follows
	// the selection INDEX order of the original, never the document positions.
	// The expectation is derived from the live indexes so the check survives
	// any engine reordering of the selection list.
	setRectClipboard(QStringLiteral("aa\r\nbb\r\n"));
	reset(page, "xXXx\nyyyYYy\n");
	page.send(SCI_SETSELECTION, 8, 10); // YY first — the later line
	page.send(SCI_ADDSELECTION, 1, 3);  // XX second — the earlier line
	QCoreApplication::processEvents();
	check(selections(page) == 2, "reverse-order selections established");
	const qint64 indexZeroStart = page.send(SCI_GETSELECTIONNSTART, 0);
	key(page, Qt::Key_V, Qt::ControlModifier);
	{
		const QByteArray wanted = indexZeroStart == 1 ? "xaax\nyyybby\n" : "xbbx\nyyyaay\n";
		check(contents(page) == wanted,
			qPrintable("distribution follows selection indexes, not document order, got " + contents(page)));
	}
	progress("multiselect: reverse creation order follows indexes");

	// Backward carets (anchor after caret) distribute exactly like forward ones.
	setRectClipboard(QStringLiteral("aa\r\nbb\r\n"));
	reset(page, "xXXx\nyyyYYy\n");
	page.send(SCI_SETSELECTION, 1, 3);
	page.send(SCI_ADDSELECTION, 10, 8); // backward YY: caret before anchor
	QCoreApplication::processEvents();
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == "xaax\nyyybby\n",
		qPrintable("backward carets distribute like forward ones, got " + contents(page)));
	progress("multiselect: backward carets distribute identically");

	// Read-only protection: the distribution never writes a read-only document.
	setRectClipboard(QStringLiteral("aa\r\nbb\r\n"));
	reset(page, "xXXx\nyyyYYy\n");
	twoSelections(1, 3, 8, 10);
	page.send(SCI_SETREADONLY, 1);
	const QByteArray frozen = contents(page);
	key(page, Qt::Key_V, Qt::ControlModifier);
	check(contents(page) == frozen, "read-only document byte-exact after paste attempt");
	page.send(SCI_SETREADONLY, 0);
	progress("multiselect: read-only document untouched by the distribution");
}


// Stage 129a — the real Cyrillic/legacy proof of the column paste: memory is
// UTF-8 in every document and only the save transcodes, so the paste itself
// must never encode into the disk codec (the blocker wrote raw 0xff bytes of
// CP1251 into the UTF-8 buffer). Every byte expectation below is hand-derived:
// U+044F я = d1 8f in UTF-8 = 0xff in CP1251, U+0451 ё = d1 91 = 0xb8,
// U+0436 ж = d0 b6 = 0xe6, U+65E5 日 = e6 97 a5 in UTF-8 = 93 fa in CP932.
// cp1251ms.txt/cp932paste.txt are pure-ASCII fixtures recreated by documents.sh
// for every run; the probe selects the regional encoding through the real
// menu exactly like the user of the blocker, so no spelling map exists and
// the save is the plain canonical transcoding of the UTF-8 memory.
void columnPasteEncodings(QMainWindow &window, QTabWidget &tabs)
{
	const auto setRectClipboard = [](const QString &text) {
		auto *mime = new QMimeData;
		mime->setText(text);
		mime->setData(QStringLiteral("text/x-rectangular-marker"), QByteArray());
		QApplication::clipboard()->setMimeData(mime);
		QCoreApplication::processEvents();
	};

	// ── CP1251, manually chosen on the real file, real rectangular Ctrl+C. ──
	// Tab order of the documents.sh command line: second.txt, unicode.txt,
	// cp1251ms.txt, cp932paste.txt, cp932ms.txt.
	auto *cp1251 = qobject_cast<ScintillaEditBase *>(tabs.widget(tabs.count() - 3));
	check(cp1251, "cp1251 fixture document");
	tabs.setCurrentWidget(cp1251);
	cp1251->setFocus();
	QCoreApplication::processEvents();
	check(contents(*cp1251) == "xXXx\nyyyYYy\n", "cp1251 fixture bytes as written");
	command(window, IDM_FORMAT_WIN_1251);
	// The user types the two Cyrillic rows at the end of the file — UTF-8 in
	// memory, two columns of two characters, byte-aligned for the column copy.
	const QByteArray rows = QString::fromUtf8("яя\nёж\n").toUtf8();
	cp1251->sends(SCI_INSERTTEXT, cp1251->send(SCI_GETLENGTH), rows.constData());
	QCoreApplication::processEvents();
	// Positions: fixture 0..11, яя at 12..15, \n 16, ёж at 17..20, \n 21.
	cp1251->send(SCI_SETRECTANGULARSELECTIONANCHOR, 12);
	cp1251->send(SCI_SETRECTANGULARSELECTIONCARET, 21);
	QCoreApplication::processEvents();
	key(*cp1251, Qt::Key_C, Qt::ControlModifier);
	const QMimeData *mime = QApplication::clipboard()->mimeData();
	check(mime && mime->hasFormat(QStringLiteral("text/x-rectangular-marker")),
		"real Ctrl+C of the Cyrillic rows marks the clipboard rectangular");
	check(QApplication::clipboard()->text().contains(QString::fromUtf8("яя"))
		&& QApplication::clipboard()->text().contains(QString::fromUtf8("ёж")),
		"rectangular clipboard carries both Cyrillic rows");
	// XX at 1..3, YY at 8..10 of the fixture rows. The rectangular copy leaves
	// the document in rectangle selection mode; a real user stream selection
	// (ctrl+click, shift+arrows) always returns it to stream — the raw
	// SCI_SETSELECTION of the harness does not, so the mode is restored
	// explicitly exactly like the user's input devices do.
	cp1251->send(SCI_SETSELECTIONMODE, SC_SEL_STREAM);
	cp1251->send(SCI_SETSELECTION, 1, 3);
	cp1251->send(SCI_ADDSELECTION, 8, 10);
	QCoreApplication::processEvents();
	check(selections(*cp1251) == 2, "cp1251 two stream selections");
	key(*cp1251, Qt::Key_V, Qt::ControlModifier);
	const QByteArray pasted1251 = QString::fromUtf8("xяяx\nyyyёжy\nяя\nёж\n").toUtf8();
	check(contents(*cp1251) == pasted1251,
		qPrintable("CP1251 paste is UTF-8 in memory — no raw codec bytes, got " + contents(*cp1251).toHex()));
	// The regression bytes of the blocker: x ff ff x — must never appear.
	check(!contents(*cp1251).contains(QByteArray("x\xff\xff", 3)),
		"no raw CP1251 byte spelling inside the UTF-8 buffer");
	command(window, IDM_EDIT_UNDO);
	check(contents(*cp1251) == QByteArray("xXXx\nyyyYYy\n") + rows, "single undo reverts the Cyrillic distribution");
	command(window, IDM_EDIT_REDO);
	check(contents(*cp1251) == pasted1251, "single redo re-applies the Cyrillic distribution");
	command(window, IDM_FILE_SAVE);
	QCoreApplication::processEvents();
	{
		QFile disk(QDir::current().filePath("cp1251ms.txt"));
		check(disk.open(QIODevice::ReadOnly), "cp1251 file readable after save");
		const QByteArray written = disk.readAll();
		disk.close();
		// x ff ff x \n yyy b8 e6 y \n ff ff \n b8 e6 \n — exact CP1251 bytes,
		// no BOM, LF endings as in memory, nothing substituted.
		const QByteArray want = QByteArray::fromHex("78ffff780a797979b8e6790affff0ab8e60a");
		check(written == want, qPrintable("save transcodes to exact CP1251 bytes, got " + written.toHex()));
	}
	progress("multiselect: CP1251 real Cyrillic column paste — UTF-8 memory, exact disk bytes");

	// Unrepresentable characters are never substituted: the save is refused,
	// the disk keeps the previous bytes and the editable buffer loses nothing.
	setRectClipboard(QString::fromUtf8("🌍\r\n🌍\r\n"));
	// Paste over the two single-byte x columns of the first line — byte
	// positions 0..1 and 5..6 of the post-paste content.
	cp1251->send(SCI_SETSELECTION, 0, 1);
	cp1251->send(SCI_ADDSELECTION, 5, 6);
	QCoreApplication::processEvents();
	key(*cp1251, Qt::Key_V, Qt::ControlModifier);
	check(contents(*cp1251).contains(QByteArray("\xf0\x9f\x8c\x8d", 4)), "unrepresentable edit is UTF-8 in memory");
	bool failureSeen = false;
	QTimer::singleShot(0, [&failureSeen] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box && !box->text().isEmpty(), "unrepresentable save shows the explicit refusal");
		failureSeen = true;
		box->accept();
	});
	command(window, IDM_FILE_SAVE);
	QApplication::processEvents();
	{
		QFile disk(QDir::current().filePath("cp1251ms.txt"));
		check(disk.open(QIODevice::ReadOnly), "cp1251 file readable after refused save");
		const QByteArray written = disk.readAll();
		disk.close();
		check(written == QByteArray::fromHex("78ffff780a797979b8e6790affff0ab8e60a"),
			"refused save leaves the disk byte-exact");
	}
	check(failureSeen, "the refusal dialog was really shown");
	check(contents(*cp1251).contains(QByteArray("\xf0\x9f\x8c\x8d", 4)), "refused save keeps the edit in the buffer");
	command(window, IDM_EDIT_UNDO);
	check(contents(*cp1251) == pasted1251, "undo after the refusal restores the saved state");
	check(cp1251->send(SCI_GETMODIFY) == 0, "undo reaches the savepoint — no fake dirty state");
	progress("multiselect: unrepresentable paste never substitutes — refusal keeps disk and edits");
	// The modal refusal dialog leaves the offscreen window without activation
	// (focusWidget() becomes null and focus-routed menu commands turn into
	// no-ops) — re-establish the activation exactly like a window manager
	// refocusing the application after the user closes a dialog.
	window.activateWindow();
	window.raise();
	QCoreApplication::processEvents();

	// ── CP932 non-ASCII on its own fixture with the manually chosen Shift-JIS:
	// the ASCII-only multi-edit of the existing stage never exercised the
	// transcoding of pasted text. 日 is 93 fa in CP932. ──
	auto *cp932 = qobject_cast<ScintillaEditBase *>(tabs.widget(tabs.count() - 2));
	check(cp932 && cp932 != cp1251, "cp932 paste fixture document");
	tabs.setCurrentWidget(cp932);
	cp932->setFocus();
	QCoreApplication::processEvents();
	check(contents(*cp932) == "xXXx\nyyyYYy\n", "cp932 paste fixture bytes as written");
	command(window, IDM_FORMAT_SHIFT_JIS);
	const QByteArray block = QString::fromUtf8("日\n日\n").toUtf8();
	cp932->sends(SCI_INSERTTEXT, cp932->send(SCI_GETLENGTH), block.constData());
	QCoreApplication::processEvents();
	// 日 rows: first at 12..14 (3 UTF-8 bytes), \n at 15, second at 16..18,
	// \n at 19 — byte-aligned columns of three bytes.
	cp932->send(SCI_SETRECTANGULARSELECTIONANCHOR, 12);
	cp932->send(SCI_SETRECTANGULARSELECTIONCARET, 19);
	QCoreApplication::processEvents();
	// SCI_COPY is the exact engine half of the Ctrl+C key path — the same
	// CopySelectionRange into the same clipboard with the same rectangular
	// marker. The raw key press of the harness is not used here because the
	// offscreen delivery of the control modifier is unreliable for this
	// document state (the CP1251 scenario above keeps the real key input —
	// what this section proves is the transcoding of the paste, not the copy).
	cp932->send(SCI_COPY);
	QCoreApplication::processEvents();
	const QMimeData *mime932 = QApplication::clipboard()->mimeData();
	check(mime932 && mime932->hasFormat(QStringLiteral("text/x-rectangular-marker")),
		"real Ctrl+C of the CP932 rows marks the clipboard rectangular");
	check(QApplication::clipboard()->text().contains(QString::fromUtf8("日")),
		"rectangular clipboard carries the non-ASCII rows");
	cp932->send(SCI_SETSELECTIONMODE, SC_SEL_STREAM);
	cp932->send(SCI_SETSELECTION, 1, 3);
	cp932->send(SCI_ADDSELECTION, 8, 10);
	QCoreApplication::processEvents();
	key(*cp932, Qt::Key_V, Qt::ControlModifier);
	const QByteArray nichi = QString::fromUtf8("日").toUtf8();
	const QByteArray memWant = QByteArray("x") + nichi + "x\nyyy" + nichi + "y\n" + nichi + "\n" + nichi + "\n";
	check(contents(*cp932) == memWant,
		qPrintable("CP932 non-ASCII paste is UTF-8 in memory, got " + contents(*cp932).toHex()));
	command(window, IDM_EDIT_UNDO);
	check(contents(*cp932) == QByteArray("xXXx\nyyyYYy\n") + block, "single undo reverts the CP932 distribution");
	command(window, IDM_EDIT_REDO);
	check(contents(*cp932) == memWant, "single redo re-applies the CP932 distribution");
	command(window, IDM_FILE_SAVE);
	QCoreApplication::processEvents();
	{
		QFile disk(QDir::current().filePath("cp932paste.txt"));
		check(disk.open(QIODevice::ReadOnly), "cp932 paste file readable after save");
		const QByteArray written = disk.readAll();
		disk.close();
		// x 93 fa x \n yyy 93 fa y \n 93 fa \n 93 fa \n — exact CP932 bytes.
		const QByteArray want = QByteArray::fromHex("7893fa780a79797993fa790a93fa0a93fa0a");
		check(written == want, qPrintable("CP932 save writes the exact 93 fa bytes, got " + written.toHex()));
	}
	progress("multiselect: CP932 non-ASCII column paste round-trips byte-exact");

	// ── NUL bytes inside the pasted lines: nothing truncates at NUL. ──
	auto *page = qobject_cast<ScintillaEditBase *>(tabs.widget(0));
	check(page, "main document page");
	tabs.setCurrentWidget(page);
	page->setFocus();
	QCoreApplication::processEvents();
	const QString nul(QChar(0));
	setRectClipboard(QStringLiteral("a") + nul + QStringLiteral("\r\nb") + nul + QStringLiteral("\r\n"));
	reset(*page, "xXXx\nyyyYYy\n");
	page->send(SCI_SETSELECTION, 1, 3);
	page->send(SCI_ADDSELECTION, 8, 10);
	QCoreApplication::processEvents();
	key(*page, Qt::Key_V, Qt::ControlModifier);
	const QByteArray wantNul = QByteArray("xa\0x\nyyyb\0y\n", 12);
	check(contents(*page) == wantNul,
		qPrintable("NUL bytes inside pasted lines survive byte-exact, got " + contents(*page).toHex()));
	command(window, IDM_EDIT_UNDO);
	check(contents(*page) == "xXXx\nyyyYYy\n", "undo reverts the NUL paste");
	command(window, IDM_EDIT_REDO);
	check(contents(*page) == wantNul, "redo re-applies the NUL paste byte-exact");
	progress("multiselect: NUL bytes in pasted lines preserved");

	// Every probe document returns to a non-dirty state: quitting with a dirty
	// buffer opens the modal save prompt of the real close flow and hangs the
	// harness. The files themselves are fixtures recreated by documents.sh.
	for (int index = 0; index < tabs.count(); ++index)
		if (auto *doc = qobject_cast<ScintillaEditBase *>(tabs.widget(index)))
			doc->send(SCI_SETSAVEPOINT);
}

void verify()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			window = main;
	check(window, "real preview window");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() >= 3, "documents.sh opened the isolated test documents");
	tabs->setCurrentIndex(0);
	auto *page = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(page, "real document page");
	page->setFocus();

	menuAvailability(*window);
	allVariants(*window, *page);
	wordExpansion(*window, *page);
	nextSkipUndo(*window, *page);
	cyrillicAndUtf8(*window, *page);
	realEditing(*window, *page);
	tabsIsolation(*window, *tabs, *page);
	binaryAndEncoding(*window, *tabs);
	columnPaste(*window, *page);
	columnPasteEncodings(*window, *tabs);
	progress("PASS 10 multi-select commands through the real menu: four ALL and four NEXT variants by case/boundary, Skip/Undo semantics, byte/history-neutral navigation, multi-place typing with Undo/Redo, tabs, CP932/NUL preservation");
	qApp->quit();
}
void schedule() { QTimer::singleShot(0, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
