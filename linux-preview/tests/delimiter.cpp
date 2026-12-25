#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QRadioButton>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Delimiter: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("Delimiter: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	check(item.isEnabled(), "menu command enabled");
	item.trigger();
	QApplication::processEvents();
}

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "an editor tab is active");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void resetEditor(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_SETREADONLY, 0);
	page.send(SCI_CLEARALL);
	page.send(SCI_EMPTYUNDOBUFFER);
	if (!bytes.isEmpty())
		page.sends(SCI_INSERTTEXT, 0, bytes.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	QApplication::processEvents();
}

QByteArray selection(ScintillaEditBase &page)
{
	const auto length = page.send(SCI_GETSELTEXT, 0, 0);
	if (length <= 0)
		return {};
	QByteArray bytes(int(length) + 1, '\0');
	page.send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(bytes.data()));
	// The terminator counting of SCI_GETSELTEXT differs across Scintilla
	// versions; the buffer is NUL-terminated either way, so the exact bytes
	// are whatever precedes the first terminator after the copied range.
	while (bytes.size() > 0 && bytes.at(bytes.size() - 1) == '\0')
		bytes.chop(1);
	return bytes;
}

void settle(int ms = 120)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

// Scintilla counts consecutive clicks of the whole probe run towards the
// double/triple-click recognition, so every scenario waits the platform
// interval out before its own sequence.
void cooldown()
{
	QTest::qWait(QApplication::doubleClickInterval() + 150);
	QCoreApplication::processEvents();
}

// Two genuine Ctrl+click input events at the document position: Scintilla's
// own timing recognises the double click and raises SCN_DOUBLECLICK.
void ctrlDoubleClick(ScintillaEditBase &page, qint64 pos)
{
	cooldown();
	page.send(SCI_ENSUREVISIBLE, page.send(SCI_LINEFROMPOSITION, pos));
	QCoreApplication::processEvents();
	const int x = int(page.send(SCI_POINTXFROMPOSITION, 0, pos));
	const int y = int(page.send(SCI_POINTYFROMPOSITION, 0, pos));
	auto *viewport = page.viewport();
	QWidget *target = viewport->childAt(x + 1, y + 1);
	if (!target)
		target = viewport;
	const QPoint inTarget = target->mapFrom(viewport, QPoint(x + 1, y + 1));
	QTest::mouseClick(target, Qt::LeftButton, Qt::ControlModifier, inTarget);
	QTest::mouseClick(target, Qt::LeftButton, Qt::ControlModifier, inTarget);
	settle();
}

void doubleClick(ScintillaEditBase &page, qint64 pos)
{
	cooldown();
	const int x = int(page.send(SCI_POINTXFROMPOSITION, 0, pos));
	const int y = int(page.send(SCI_POINTYFROMPOSITION, 0, pos));
	auto *viewport = page.viewport();
	QWidget *target = viewport->childAt(x + 1, y + 1);
	if (!target)
		target = viewport;
	const QPoint inTarget = target->mapFrom(viewport, QPoint(x + 1, y + 1));
	QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, inTarget);
	QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, inTarget);
	settle();
}

void click(ScintillaEditBase &page, qint64 pos, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
	cooldown();
	const int x = int(page.send(SCI_POINTXFROMPOSITION, 0, pos));
	const int y = int(page.send(SCI_POINTYFROMPOSITION, 0, pos));
	auto *viewport = page.viewport();
	QWidget *target = viewport->childAt(x + 1, y + 1);
	if (!target)
		target = viewport;
	const QPoint inTarget = target->mapFrom(viewport, QPoint(x + 1, y + 1));
	QTest::mouseClick(target, Qt::LeftButton, mods, inTarget);
	settle();
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Разделитель") : QStringLiteral("Delimiter");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Delimiter category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		const QString wantChars = russian ? QStringLiteral("Список Символов") : QStringLiteral("Word character list");
		const QString wantSel = russian ? QStringLiteral("Параметры разделителя  (Ctrl + 2 щелчка Мыши)") : QStringLiteral("Delimiter selection settings (Ctrl + Mouse double click)");
		const QString wantSeveral = russian ? QStringLiteral("Разрешить захват нескольких строк") : QStringLiteral("Allow on several lines");
		QStringList groups;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			groups << box->title();
		check(groups.contains(wantChars), "exact word character list group caption");
		check(groups.contains(wantSel), "exact delimiter settings group caption");
		auto &radioDefault = control<QRadioButton>(dialog, "wordCharsDefault");
		auto &radioCustom = control<QRadioButton>(dialog, "wordCharsCustom");
		auto &customEdit = control<QLineEdit>(dialog, "wordCharsEdit");
		auto &question = control<QLabel>(dialog, "wordCharsQuestion");
		auto &warning = control<QLabel>(dialog, "wordCharsWarning");
		auto &openEdit = control<QLineEdit>(dialog, "delimiterOpenEdit");
		auto &closeEdit = control<QLineEdit>(dialog, "delimiterCloseEdit");
		auto &several = control<QCheckBox>(dialog, "delimiterSeveralLines");
		// Factory state of the original: default list radio, empty disabled
		// custom edit, ( and ) delimiters, single-line scope.
		check(radioDefault.isChecked() && !radioCustom.isChecked(), "factory uses the default word character list");
		check(!customEdit.isEnabled(), "custom edit disabled in default mode");
		check(openEdit.text() == QStringLiteral("("), "factory open delimiter (");
		check(closeEdit.text() == QStringLiteral(")"), "factory close delimiter )");
		check(openEdit.maxLength() == 1 && closeEdit.maxLength() == 1, "delimiter edits limited to one character");
		check(!several.isChecked(), "factory scope is the single line");
		check(several.text() == wantSeveral, "exact several lines caption");
		check(question.text() == QStringLiteral("(?)"), "question pseudo-link present");
		check(!question.toolTip().isEmpty(), "word chars tooltip present");
		check(warning.text().isEmpty(), "no warning at factory");
		check(dialog.findChild<QLabel *>("delimiterBlaBla"), "blabla illustration present");
		// Interactions through the real controls: custom mode enables the edit,
		// a space in the list raises the exact warning, everything persists.
		radioCustom.click();
		QApplication::processEvents();
		check(radioCustom.isChecked() && !radioDefault.isChecked(), "custom radio exclusive");
		check(customEdit.isEnabled(), "custom edit enabled in custom mode");
		customEdit.setText(QStringLiteral("- "));
		QApplication::processEvents();
		const QString wantWarning = russian ? QString() : QStringLiteral("Be aware: 1 space(s)  in your character list.");
		if (!russian)
			check(warning.text() == wantWarning, "exact space warning of the original");
		else
			check(warning.text().contains(QStringLiteral("1")), "translated space warning present");
		QSettings store(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		store.sync();
		check(store.value(QStringLiteral("WordChars/useDefault")).toBool() == false, "custom mode persisted");
		check(store.value(QStringLiteral("WordChars/charsAdded")).toString() == QStringLiteral("- "), "custom characters persisted verbatim");
		several.click();
		QApplication::processEvents();
		store.sync();
		check(store.value(QStringLiteral("Delimiter/onEntireDocument")).toBool(), "several lines persisted");
		check(dialog.findChild<QLabel *>("delimiterBlaBla2")->isVisible(), "second illustration row present like the rc template");
		several.click();
		openEdit.clear();
		openEdit.setText(QStringLiteral("<"));
		closeEdit.clear();
		closeEdit.setText(QStringLiteral(">"));
		QApplication::processEvents();
		store.sync();
		check(store.value(QStringLiteral("Delimiter/leftmost")).toInt() == int('<'), "open delimiter persisted as its character code");
		check(store.value(QStringLiteral("Delimiter/rightmost")).toInt() == int('>'), "close delimiter persisted as its character code");
		// Back to the default list: the edit disables and the warning clears.
		radioDefault.click();
		QApplication::processEvents();
		check(!customEdit.isEnabled() && warning.text().isEmpty(), "default mode disables and clears like the original");
		check(store.value(QStringLiteral("WordChars/useDefault")).toBool(), "default mode persisted");
	});
	std::puts("PASS delimiter page composition, exact labels, warning and persistence");
}

void stageFactory(QMainWindow &window)
{
	auto &page = editor(window);
	// The reported acceptance case: Ctrl+double-click on b of a(b + c) selects
	// exactly the interior — no extra carets, no word selection.
	resetEditor(page, "a(b + c)");
	ctrlDoubleClick(page, 2);
	std::printf("FACT sel='%s' anchor=%d caret=%d sels=%d\n", selection(page).constData(),
		(int)page.send(SCI_GETANCHOR), (int)page.send(SCI_GETCURRENTPOS), (int)page.send(SCI_GETSELECTIONS));
	check(selection(page) == "b + c", "ctrl+double-click selects the interior");
	check(page.send(SCI_GETSELECTIONS) == 1, "exactly one selection, no double cursor");
	check(page.send(SCI_GETANCHOR) == 2 && page.send(SCI_GETCURRENTPOS) == 7, "caret at the close, anchor past the open like the original");

	// Nested pairs: the innermost pair containing the click wins.
	resetEditor(page, "(a(bc)d)");
	ctrlDoubleClick(page, 4);
	std::printf("FACT nested='%s'\n", selection(page).constData());
	check(selection(page) == "bc", "innermost nested pair selected");

	// No delimiters around: the normal word double-click is untouched.
	resetEditor(page, "plain word here");
	ctrlDoubleClick(page, 7);
	std::printf("FACT nopair='%s'\n", selection(page).constData());
	// With no delimiters around, the handler of the original consumes the
	// notification without touching anything: whatever Scintilla's own
	// ctrl+double-click word selection produced simply stays. The contract is
	// that the document is intact and nothing spans outward.
	check(contents(page) == "plain word here", "without delimiters the document is intact");
	check(selection(page) != "plain word here", "no spanning selection without delimiters");

	// Normal double-click without Ctrl still selects words.
	resetEditor(page, "alpha beta");
	doubleClick(page, 7);
	check(selection(page) == "beta", "plain double-click still selects the word");

	// Ctrl+single-click does not trigger the delimiter selection.
	resetEditor(page, "a(bcd)");
	click(page, 2, Qt::ControlModifier);
	std::printf("FACT ctrlclick='%s'\n", selection(page).constData());
	check(selection(page) != "bcd", "ctrl+single-click does not select the interior");
	std::puts("PASS ctrl+double-click interior, nesting, plain double-click and ctrl+click preservation");
}

void stageCustom(QMainWindow &window)
{
	// Seeded profile: < > delimiters on several lines.
	auto &page = editor(window);
	resetEditor(page, "x<yz>w");
	ctrlDoubleClick(page, 3);
	std::printf("FACT angle='%s'\n", selection(page).constData());
	check(selection(page) == "yz", "custom angle delimiters select the interior");
	resetEditor(page, "<ab\ncd>");
	ctrlDoubleClick(page, 4);
	std::printf("FACT multiline='%s'\n", selection(page).constData());
	check(selection(page) == "ab\ncd", "several lines mode spans lines");
	std::puts("PASS custom delimiters and the several-lines scope");
}

void stageSingleLine(QMainWindow &window)
{
	// Factory single-line scope: a pair spanning lines is not matched.
	auto &page = editor(window);
	resetEditor(page, "(ab\ncd)");
	ctrlDoubleClick(page, 4);
	std::printf("FACT singleline='%s'\n", selection(page).constData());
	check(selection(page) != "ab\ncd", "single-line scope does not match across lines");
	resetEditor(page, "(ab)");
	ctrlDoubleClick(page, 2);
	check(selection(page) == "ab", "same-line pair still matches");
	std::puts("PASS single-line scope");
}

void stageQuotes(QMainWindow &window)
{
	// Seeded profile: both delimiters are the quotation mark.
	auto &page = editor(window);
	resetEditor(page, "a\"bc\"d");
	ctrlDoubleClick(page, 3);
	std::printf("FACT quotes='%s'\n", selection(page).constData());
	check(selection(page) == "bc", "identical quote delimiters pick the closest pair");
	// Escaped quotation marks are skipped exactly like the original: in
	// "x\"y"z" the quote before y is escaped, so the pair is the outer one.
	resetEditor(page, "\"x\\\"y\"z\"");
	ctrlDoubleClick(page, 4);
	std::printf("FACT escaped='%s'\n", selection(page).constData());
	check(selection(page) == "x\\\"y", "the escaped quote is skipped and the outer pair matches");
	// Identical delimiters without a pair collapse to the click word too.
	resetEditor(page, "aa bb cc");
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	ctrlDoubleClick(page, 4);
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT quotes-nopair='%s' sels=%d\n", contents(page).constData(), (int)page.send(SCI_GETSELECTIONS));
	check(contents(page) == "aa z cc", "identical delimiters without a pair collapse to single typing");
	std::puts("PASS identical delimiters and escaped quotes");
}

void stageWordChars(QMainWindow &window)
{
	auto &page = editor(window);
	const bool custom = qEnvironmentVariable("PREVIEW_DELIM_VARIANT") == "custom";
	// Double-click word selection observes the editor word characters.
	resetEditor(page, "foo-bar end");
	doubleClick(page, 1);
	std::printf("FACT dashword='%s' variant=%s\n", selection(page).constData(), custom ? "custom" : "default");
	if (custom)
		check(selection(page) == "foo-bar", "added character joins the word for selection");
	else
		check(selection(page) == "foo", "default list breaks the word at the dash");
	// Whole-word search uses the same list: the boundary after foo depends on
	// the dash being a word character or not.
	resetEditor(page, "foo-bar end");
	page.send(SCI_SETTARGETRANGE, 0, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEARCHFLAGS, SCFIND_WHOLEWORD);
	const auto found = page.sends(SCI_SEARCHINTARGET, 3, "foo");
	std::printf("FACT wholeword=%d\n", (int)found);
	if (custom)
		check(found == -1, "with the dash a word character foo is not a whole word in foo-bar");
	else
		check(found == 0, "default list makes foo a whole word before the dash");
	std::puts("PASS word character list effects on selection and whole-word search");
}

void stageLiveApply(QMainWindow &window)
{
	// Two open tabs of the harness: editing the real controls applies the word
	// characters to every open editor immediately, without a restart.
	auto &page = editor(window);
	const auto wordChars = [](ScintillaEditBase &target) {
		const auto length = target.send(SCI_GETWORDCHARS, 0, 0);
		QByteArray bytes(int(length) + 1, '\0');
		target.send(SCI_GETWORDCHARS, 0, reinterpret_cast<sptr_t>(bytes.data()));
		bytes.chop(1);
		return bytes;
	};
	const QByteArray before = wordChars(page);
	check(!before.contains('+'), "plus not a word character before");
	preferences(window, [&](QWidget &dialog) {
		auto &radioCustom = control<QRadioButton>(dialog, "wordCharsCustom");
		auto &customEdit = control<QLineEdit>(dialog, "wordCharsEdit");
		radioCustom.click();
		QApplication::processEvents();
		customEdit.setText(QStringLiteral("+"));
		QApplication::processEvents();
	});
	const QByteArray after = wordChars(page);
	check(after.contains('+'), "added character visible in the live editor");
	check(after.contains('_'), "default characters survive the addition");
	// The second tab of the harness received the same broadcast.
	command(window, IDM_VIEW_TAB_NEXT);
	QApplication::processEvents();
	auto &second = editor(window);
	check(wordChars(second).contains('+'), "the background tab received the same list");
	command(window, IDM_VIEW_TAB_PREV);
	QApplication::processEvents();
	std::puts("PASS live word character broadcast across open tabs");
}

void stageMisc(QMainWindow &window)
{
	auto &page = editor(window);
	// The settings-driven selection must not modify the document or its undo.
	resetEditor(page, "a(bc)");
	check(!page.send(SCI_GETMODIFY), "document clean before");
	const bool couldUndo = page.send(SCI_CANUNDO);
	ctrlDoubleClick(page, 2);
	check(contents(page) == "a(bc)", "document bytes unchanged");
	check(!page.send(SCI_GETMODIFY), "document still clean after the selection");
	check(bool(page.send(SCI_CANUNDO)) == couldUndo, "undo state untouched");

	// Bytes after NUL: the scan must not crash nor shift anything.
	resetEditor(page, {});
	page.send(SCI_CLEARALL);
	const char raw[] = {'(', 'x', '\0', 'y', ')'};
	page.send(SCI_ADDTEXT, 5, reinterpret_cast<sptr_t>(raw));
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	ctrlDoubleClick(page, 1);
	std::printf("FACT nul-len=%d sel='%s'\n", (int)page.send(SCI_GETLENGTH), selection(page).constData());
	check(page.send(SCI_GETLENGTH) == 5, "content after NUL intact");

	// Empty line: no crash, no selection explosion.
	resetEditor(page, "\n");
	ctrlDoubleClick(page, 1);
	check(contents(page) == "\n", "empty line ctrl+double-click survives");

	// Unicode text around the delimiters keeps its bytes.
	resetEditor(page, "(д)");
	ctrlDoubleClick(page, 2);
	std::printf("FACT unicode='%s'\n", selection(page).constData());
	check(contents(page) == "(д)", "unicode content byte-exact");
	std::puts("PASS document/undo preservation, NUL tail, empty line and unicode");
}

void stageCollapse(QMainWindow &window)
{
	auto &page = editor(window);
	// The agreed deviation from Windows 8.9.9.1: Ctrl+double-click without a
	// matching pair collapses to exactly the one new selection, so typing
	// lands exactly once — never at the gesture's additional ctrl+click
	// caret nor at a caret left on another line.

	// Caret at the start of the line, no closing delimiter: beta is replaced
	// exactly once and the line start stays clean — x(ab z + c, not the
	// upstream zx(ab z + c.
	resetEditor(page, "x(ab beta + c");
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	ctrlDoubleClick(page, 6);
	std::printf("FACT nopair-sel='%s' sels=%d\n", selection(page).constData(), (int)page.send(SCI_GETSELECTIONS));
	check(page.send(SCI_GETSELECTIONS) == 1, "exactly one selection after an unmatched ctrl+double-click");
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT nopair-typed='%s'\n", contents(page).constData());
	check(contents(page) == "x(ab z + c", "typing replaces the word exactly once, nothing at the line start");

	// Undo restores the typed replacement completely and once.
	page.send(SCI_UNDO);
	QApplication::processEvents();
	std::printf("FACT nopair-undo='%s'\n", contents(page).constData());
	check(contents(page) == "x(ab beta + c", "undo restores the unmatched typing fully");

	// The caret sat on another line before the gesture: same single landing.
	resetEditor(page, "first line\nx(ab beta + c\nthird\n");
	page.send(SCI_SETSEL, 0, 0); // caret inside the first line
	QApplication::processEvents();
	ctrlDoubleClick(page, 17); // inside beta of the second line
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT otherline='%s'\n", contents(page).constData());
	check(contents(page) == "first line\nx(ab z + c\nthird\n", "no insertion on the previous caret line");

	// The closing delimiter sits on another line with the single-line scope:
	// no pair can match within the line, the collapse still applies.
	resetEditor(page, "(ab beta\ncd)");
	ctrlDoubleClick(page, 5);
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT crossline='%s'\n", contents(page).constData());
	check(contents(page).indexOf('z') == contents(page).lastIndexOf('z'), "exactly one typed character anywhere");
	check(contents(page).startsWith("(ab z"), "the unmatched cross-line pair collapses to the click word");

	// Pre-existing multiple carets do not survive the gesture either.
	resetEditor(page, "x(ab beta + c");
	page.send(SCI_SETSEL, 0, 0);
	page.send(SCI_ADDSELECTION, 2, 2);
	QApplication::processEvents();
	check(page.send(SCI_GETSELECTIONS) >= 1, "seeded state");
	ctrlDoubleClick(page, 6);
	std::printf("FACT preexist-sels=%d\n", (int)page.send(SCI_GETSELECTIONS));
	check(page.send(SCI_GETSELECTIONS) == 1, "previous extra carets collapse too");
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	check(contents(page) == "x(ab z + c", "single landing with pre-existing carets");

	// The matched case keeps its exact interior replacement — x(z) once.
	resetEditor(page, "x(ab beta + c)");
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	ctrlDoubleClick(page, 6);
	check(selection(page) == "ab beta + c", "matched pair still selects the interior");
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT matched-typed='%s'\n", contents(page).constData());
	check(contents(page) == "x(z)", "matched typing replaces the interior exactly once");

	// Cyrillic word at the click: the single replacement keeps the bytes.
	resetEditor(page, QByteArray("x(ab бета + c"));
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	// beta in cyrillic starts at byte 5 (x,(,a,b,space are single bytes).
	ctrlDoubleClick(page, 7);
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT cyrillic='%s'\n", contents(page).constData());
	check(contents(page) == "x(ab z + c", "cyrillic word replaced exactly once");

	// Positive control: the ordinary Ctrl+single-click still builds
	// multi-caret input — two single clicks, typing lands at both places.
	resetEditor(page, "one two");
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	click(page, 1, Qt::ControlModifier);
	click(page, 5, Qt::ControlModifier);
	std::printf("FACT ctrl-single-sels=%d\n", (int)page.send(SCI_GETSELECTIONS));
	check(page.send(SCI_GETSELECTIONS) > 1 || page.send(SCI_GETCURRENTPOS) != 0, "ctrl+single-click keeps building multiple carets");
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT ctrl-single-typed='%s'\n", contents(page).constData());
	check(contents(page).count('z') == 3, "ctrl+single-click multi-caret typing intact: the initial caret plus both ctrl+clicks");
	std::puts("PASS collapse on unmatched ctrl+double-click, matched typing, undo, cyrillic and ctrl+click control");
}

void stageCollapseDisabled(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: both delimiter characters are NUL (the empty fields of
	// the original), so nothing ever matches. The very text that selects the
	// interior with factory parentheses collapses to the click word instead.
	resetEditor(page, "x(ab beta + c)");
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	ctrlDoubleClick(page, 6);
	check(selection(page) != "ab beta + c", "disabled delimiters never select the interior");
	for (const auto ch : QStringLiteral("z"))
		QTest::keyClick(&page, ch.toLatin1());
	settle();
	std::printf("FACT disabled='%s'\n", contents(page).constData());
	check(contents(page) == "x(ab z + c)", "disabled delimiters collapse to exactly one typing");
	std::puts("PASS disabled delimiter characters collapse");
}


// Stage-131 durability proof of the preferences persistence. Upstream
// 75008a8cb writes config.xml when the Preferences dialog closes; this port
// applies the settings live, so every accepted mutation must reach the ini
// of the XDG profile immediately — a forced kill after the dialog close then
// loses nothing. The bytes are read directly from the disk: a second
// QSettings instance would only see the shared in-process cache and prove
// nothing. External edits of unrelated keys must survive in-app writes.
void stageDurability(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
		auto &radioCustom = control<QRadioButton>(dialog, "wordCharsCustom");
		auto &customEdit = control<QLineEdit>(dialog, "wordCharsEdit");
		auto &several = control<QCheckBox>(dialog, "delimiterSeveralLines");
		radioCustom.click();
		QApplication::processEvents();
		customEdit.setText(QStringLiteral("zq9"));
		QApplication::processEvents();
		if (!several.isChecked())
			several.click();
		QApplication::processEvents();
	});
	QSettings store(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	const QString iniPath = store.fileName();
	check(iniPath.contains(QStringLiteral("kuspad-plus-plus")), "ini outside the XDG profile");
	const auto rawBytes = [&iniPath]() -> QByteArray {
		QFile file(iniPath);
		if (!file.open(QIODevice::ReadOnly))
			return {};
		return file.readAll();
	};
	const QByteArray onDisk = rawBytes();
	check(onDisk.contains("charsAdded=zq9"), "accepted word characters not on the disk before exit");
	check(onDisk.contains("onEntireDocument=true"), "accepted several-lines setting not on the disk before exit");
	// An external edit of an unrelated key must survive the next in-app write.
	QFile foreign(iniPath);
	check(foreign.open(QIODevice::Append), "ini not appendable for the external edit");
	foreign.write("[External]\nforeignProbe=keepme\n");
	foreign.close();
	preferences(window, [&](QWidget &dialog) {
		auto &several = control<QCheckBox>(dialog, "delimiterSeveralLines");
		if (several.isChecked())
			several.click();
		QApplication::processEvents();
	});
	const QByteArray afterExternal = rawBytes();
	check(afterExternal.contains("foreignProbe=keepme"), "in-app write clobbered the external edit");
	check(afterExternal.contains("onEntireDocument=false"), "second accepted edit not on the disk before exit");
	std::puts("PASS preferences durability: accepted edits on disk before exit, external keys survive in-app writes");
	std::fflush(stdout);
	if (qEnvironmentVariable("PREVIEW_DELIM_PARK") == QStringLiteral("1"))
		for (;;)
			QTest::qWait(500);
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_DELIM_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "factory") stageFactory(window);
	else if (stage == "custom") stageCustom(window);
	else if (stage == "single-line") stageSingleLine(window);
	else if (stage == "quotes") stageQuotes(window);
	else if (stage == "wordchars") stageWordChars(window);
	else if (stage == "live-apply") stageLiveApply(window);
	else if (stage == "misc") stageMisc(window);
	else if (stage == "collapse") stageCollapse(window);
	else if (stage == "collapse-disabled") stageCollapseDisabled(window);
	else if (stage == "durability") stageDurability(window);
	else qFatal("Delimiter: unknown stage");
	std::fflush(stdout);
	std::exit(0);
}

void schedule()
{
	QTimer::singleShot(2500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("Delimiter: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
