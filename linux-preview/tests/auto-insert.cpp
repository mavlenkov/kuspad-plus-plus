#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "send-trace.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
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
		qFatal("AutoInsert: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("AutoInsert: missing menu command %d", id);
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

void key(QWidget &widget, int code, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString &text = {})
{
	QKeyEvent press(QEvent::KeyPress, code, mods, text);
	QApplication::sendEvent(&widget, &press);
	QCoreApplication::processEvents();
}

void type(ScintillaEditBase &page, const char *text)
{
	for (const char *it = text; *it; ++it)
		QTest::keyClick(&page, *it);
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

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Автозавершение") : QStringLiteral("Auto-Completion");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Auto-Completion category present once");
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
		const QString wantGroup = russian ? QStringLiteral("Автовставка") : QStringLiteral("Auto-Insert");
		const QString wantTag = russian ? QStringLiteral(" html/xml закр. тег") : QStringLiteral(" html/xml close tag");
		const QString wantOpen = russian ? QStringLiteral("Откр.") : QStringLiteral("Open");
		const QString wantClose = russian ? QStringLiteral("Закр.") : QStringLiteral("Close");
		const QString wantPair1 = russian ? QStringLiteral("Заказная пара 1:") : QStringLiteral("Matched pair 1:");
		const QString wantPair3 = russian ? QStringLiteral("Заказная пара 3:") : QStringLiteral("Matched pair 3:");
		QStringList groups;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			groups << box->title();
		check(groups.contains(wantGroup), "exact localized Auto-Insert group caption");
		auto &parens = control<QCheckBox>(dialog, "autoInsertparentheses");
		auto &brackets = control<QCheckBox>(dialog, "autoInsertbrackets");
		auto &curly = control<QCheckBox>(dialog, "autoInsertcurlyBrackets");
		auto &dquotes = control<QCheckBox>(dialog, "autoInsertdoubleQuotes");
		auto &quotes = control<QCheckBox>(dialog, "autoInsertquotes");
		auto &tag = control<QCheckBox>(dialog, "autoInsertHtmlXmlTag");
		check(tag.text() == wantTag, "exact html/xml close tag caption");
		// Factory: everything unchecked, opener-only labels of the original rc.
		for (auto *box : {&parens, &brackets, &curly, &dquotes, &quotes, &tag})
			check(!box->isChecked(), "factory auto-insert fully off like the original");
		check(parens.text() == QStringLiteral(" ("), "parens unchecked label");
		check(brackets.text() == QStringLiteral(" ["), "brackets unchecked label");
		check(curly.text() == QStringLiteral(" {"), "curly unchecked label");
		check(dquotes.text() == QStringLiteral(" \""), "dquotes unchecked label");
		check(quotes.text() == QStringLiteral(" '"), "quotes unchecked label");
		// The morphing labels of the original: checked shows the pair.
		parens.click();
		QApplication::processEvents();
		check(parens.text() == QStringLiteral(" (  )"), "checked parens shows the pair like the original");
		parens.click();
		QApplication::processEvents();
		check(parens.text() == QStringLiteral(" ("), "unchecked returns to the opener alone");
		QSettings store(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		store.sync();
		check(!store.value(QStringLiteral("AutoInsert/parentheses")).toBool(), "untoggled pair stays off in the ini");
		// Column headers and the three pair rows with one-char edits.
		QStringList labels;
		for (auto *label : dialog.findChildren<QLabel *>())
			labels << label->text();
		check(labels.contains(wantOpen) && labels.contains(wantClose), "Open/Close column headers");
		check(labels.contains(wantPair1) && labels.contains(wantPair3), "matched pair row captions");
		auto &open1 = control<QLineEdit>(dialog, "autoInsertPair1Open");
		auto &close1 = control<QLineEdit>(dialog, "autoInsertPair1Close");
		check(open1.maxLength() == 1 && close1.maxLength() == 1, "pair edits limited to one character");
		// User pair editing persists; non-ASCII simply stays stored like the
		// original edit, the engine ignores it exactly like upstream.
		open1.setText(QStringLiteral("<"));
		close1.setText(QStringLiteral(">"));
		QApplication::processEvents();
		store.sync();
		check(store.value(QStringLiteral("AutoInsert/pair1/open")).toString() == QStringLiteral("<"), "user pair open persisted");
		check(store.value(QStringLiteral("AutoInsert/pair1/close")).toString() == QStringLiteral(">"), "user pair close persisted");
		// The re-enable semantics of the original: disabling unchecks the
		// radios and brief, re-enabling forces the both mode.
		auto &enable = control<QCheckBox>(dialog, "autocEnable");
		auto &func = control<QRadioButton>(dialog, "autocFunc");
		auto &word = control<QRadioButton>(dialog, "autocWord");
		auto &both = control<QRadioButton>(dialog, "autocBoth");
		auto &brief = control<QCheckBox>(dialog, "autocBrief");
		auto &numbers = control<QCheckBox>(dialog, "autocIgnoreNumbers");
		check(enable.isChecked(), "autocompletion enabled at factory");
		word.click();
		QApplication::processEvents();
		check(numbers.isEnabled(), "numbers filter enabled in word mode");
		enable.click(); // off
		QApplication::processEvents();
		check(!word.isChecked() && !func.isChecked() && !both.isChecked(), "disabling unchecks the radios like the original");
		check(!brief.isChecked(), "disabling clears brief like the original");
		enable.click(); // on again
		QApplication::processEvents();
		check(both.isChecked(), "re-enabling forces the both mode like the original");
		check(!numbers.isChecked(), "re-enabling clears the numbers filter");
		// The function radio disables and clears the numbers filter.
		func.click();
		QApplication::processEvents();
		check(!numbers.isEnabled() && !numbers.isChecked(), "function mode disables ignore-numbers like the original");
		both.click();
		QApplication::processEvents();
		numbers.click();
		QApplication::processEvents();
		store.sync();
		check(store.contains(QStringLiteral("AutoCompletion/autoCIgnoreNumbers")), "ignore numbers persists through the real control");
	});
	std::puts("PASS auto-insert page composition, exact labels, morphing, re-enable semantics");
}

void stagePairs(QMainWindow &window)
{
	auto &page = editor(window);
	// Round brackets: insertion between, skip-over, plain close after text.
	resetEditor(page, {});
	type(page, "(");
	std::printf("FACT paren='%s' pos=%d\n", contents(page).constData(), (int)page.send(SCI_GETCURRENTPOS));
	check(contents(page) == "()", "open paren inserts the close");
	check(page.send(SCI_GETCURRENTPOS) == 1, "caret between the pair");
	type(page, ")");
	std::printf("FACT paren-close='%s' pos=%d\n", contents(page).constData(), (int)page.send(SCI_GETCURRENTPOS));
	check(contents(page) == "()", "typed close skips over instead of doubling");
	check(page.send(SCI_GETCURRENTPOS) == 2, "caret moved past the close");

	resetEditor(page, {});
	type(page, "(x");
	type(page, ")");
	std::printf("FACT paren-text='%s'\n", contents(page).constData());
	check(contents(page) == "(x)", "close after typed text still skips over the auto-inserted one");

	// No insertion before a non-blank character.
	resetEditor(page, "xy");
	page.send(SCI_GOTOPOS, 0);
	type(page, "(");
	check(contents(page) == "(xy", "no close insertion before a letter");

	// Insertion before an existing close symbol is allowed like the original.
	resetEditor(page, ")");
	page.send(SCI_GOTOPOS, 0);
	type(page, "(");
	std::printf("FACT paren-before-close='%s'\n", contents(page).constData());
	check(contents(page) == "())", "insertion before a close symbol happens like the original");

	// Square/curly brackets and quotes.
	resetEditor(page, {});
	type(page, "[");
	check(contents(page) == "[]", "brackets pair");
	type(page, "]");
	check(contents(page) == "[]", "brackets skip-over");
	resetEditor(page, {});
	type(page, "{");
	check(contents(page) == "{}", "curly pair");

	// Quotes: inserted in blank surroundings, skipped over, not after a letter.
	resetEditor(page, {});
	type(page, "\"");
	std::printf("FACT dquote='%s' pos=%d\n", contents(page).constData(), (int)page.send(SCI_GETCURRENTPOS));
	check(contents(page) == "\"\"", "double quote pair in blank context");
	type(page, "\"");
	check(contents(page) == "\"\"", "quote skip-over");
	check(page.send(SCI_GETCURRENTPOS) == 2, "caret past the quote");
	resetEditor(page, "x");
	type(page, "\"");
	check(contents(page) == "x\"", "no quote pair after a letter");
	resetEditor(page, {});
	type(page, "'");
	check(contents(page) == "''", "single quote pair in blank context");

	// The user-defined pair of the profile: < and >, checked before the defaults.
	resetEditor(page, {});
	type(page, "<");
	std::printf("FACT userpair='%s'\n", contents(page).constData());
	check(contents(page) == "<>", "user-defined pair inserts its close");
	std::puts("PASS matched pairs insertion, skip-over and user pairs");
}

void stagePairsOff(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, {});
	type(page, "(");
	check(contents(page) == "(", "factory default inserts nothing");
	resetEditor(page, {});
	type(page, "\"");
	check(contents(page) == "\"", "no quote pair when disabled");
	std::puts("PASS factory default has no auto-insertion");
}

void stageTags(QMainWindow &window)
{
	auto &page = editor(window);
	const auto which = qEnvironmentVariable("PREVIEW_AUTOINSERT_FILE");
	if (which == "html")
	{
		resetEditor(page, {});
		type(page, "<div>");
		std::printf("FACT html-div='%s' pos=%d\n", contents(page).constData(), (int)page.send(SCI_GETCURRENTPOS));
		check(contents(page) == "<div></div>", "html open tag closes itself");
		check(page.send(SCI_GETCURRENTPOS) == 5, "caret inside the tag pair");
		resetEditor(page, {});
		type(page, "<br>");
		check(contents(page) == "<br>", "html void element stays open");
		resetEditor(page, {});
		type(page, "<div/>");
		check(contents(page) == "<div/>", "self-closing tag untouched");
		resetEditor(page, {});
		type(page, "<!-->");
		check(contents(page) == "<!-->", "comment close untouched");
		std::puts("PASS html tag auto-close with void/self-close/comment exclusions");
	}
	else if (which == "xml")
	{
		resetEditor(page, {});
		type(page, "<root>");
		check(contents(page) == "<root></root>", "xml open tag closes itself");
		resetEditor(page, {});
		type(page, "<?xml>");
		check(contents(page) == "<?xml>", "processing instruction untouched");
		resetEditor(page, {});
		type(page, "<br>");
		check(contents(page) == "<br></br>", "xml has no void-element exclusion");
		std::puts("PASS xml tag auto-close with PI exclusion and no void elements");
	}
	else if (which == "cpp")
	{
		resetEditor(page, {});
		type(page, "<div>");
		check(contents(page) == "<div>", "no tag closing outside html/xml");
		std::puts("PASS tag closing gated to html/xml languages");
	}
	else
		qFatal("AutoInsert: unknown tags variant");
}

void stageIndentCombo(QMainWindow &window)
{
	// The accepted interaction order: maintainIndentation first, the pair
	// insertion second — Enter between braces splits like plain advanced
	// indentation, and the pair state invalidates across the newline.
	auto &page = editor(window);
	resetEditor(page, {});
	type(page, "{");
	check(contents(page) == "{}", "curly inserted");
	key(page, Qt::Key_Return);
	QApplication::processEvents();
	std::printf("FACT brace-enter='%s'\n", contents(page).constData());
	check(contents(page) == "{\n\t\n}", "enter between braces splits with indent and keeps the close");
	// The newline invalidates the tracker exactly like the original, so a
	// typed close does not skip: it lands plainly and the dedent branch of
	// maintainIndentation pulls the middle line back to the brace level.
	type(page, "}");
	std::printf("FACT brace-close='%s' pos=%d\n", contents(page).constData(), (int)page.send(SCI_GETCURRENTPOS));
	check(contents(page) == "{\n}\n}", "typed close after newline dedents like the original and does not skip");
	// Newline invalidation for round brackets: the skip-over does not survive.
	resetEditor(page, {});
	type(page, "(");
	key(page, Qt::Key_Return);
	QApplication::processEvents();
	type(page, ")");
	std::printf("FACT newline-invalidate='%s'\n", contents(page).constData());
	check(contents(page) == "(\n))", "close typed after a newline does not skip anything");
	std::puts("PASS interaction with maintainIndentation and newline invalidation");
}

void stageUndo(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, {});
	type(page, "(");
	check(contents(page) == "()", "pair present before undo");
	int steps = 0;
	while (contents(page) != "" && steps < 5)
	{
		page.send(SCI_UNDO);
		QApplication::processEvents();
		++steps;
	}
	std::printf("FACT undo-steps=%d\n", steps);
	check(contents(page).isEmpty(), "undo returns to the empty document");
	check(steps <= 3, "undo collapses the pair insertion into few steps");
	for (int i = 0; i < steps; ++i)
		page.send(SCI_REDO);
	std::printf("FACT redo='%s'\n", contents(page).constData());
	check(contents(page) == "()", "redo restores the exact paired bytes");
	std::puts("PASS undo/redo of the pair insertion");
}

void stageMisc(QMainWindow &window)
{
	auto &page = editor(window);
	// Read-only: nothing happens.
	resetEditor(page, "frozen");
	page.send(SCI_SETREADONLY, 1);
	type(page, "(");
	check(contents(page) == "frozen", "read-only document unchanged");
	page.send(SCI_SETREADONLY, 0);

	// Bytes after NUL: the insertion must not truncate or shift the tail.
	resetEditor(page, {});
	page.send(SCI_CLEARALL);
	const char raw[] = {'a', '\0', 'z'};
	page.send(SCI_ADDTEXT, 3, reinterpret_cast<sptr_t>(raw));
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	type(page, "(");
	std::printf("FACT nul-len=%d c3=%d c4=%d\n", (int)page.send(SCI_GETLENGTH),
		(int)page.send(SCI_GETCHARAT, 3), (int)page.send(SCI_GETCHARAT, 4));
	check(page.send(SCI_GETLENGTH) == 5, "content length exact after the pair insertion");
	check(page.send(SCI_GETCHARAT, 1) == 0 && page.send(SCI_GETCHARAT, 2) == 'z', "bytes after NUL keep their positions");
	check(page.send(SCI_GETCHARAT, 3) == '(' && page.send(SCI_GETCHARAT, 4) == ')', "pair inserted after the NUL tail");

	// cp1251 cyrillic bytes: single-byte insertion in a legacy encoding document.
	resetEditor(page, "");
	page.send(SCI_CLEARALL);
	const char cp1251[] = {'\xCF', '\xF0', '\xE8', 0}; // "При" in cp1251
	page.sends(SCI_INSERTTEXT, 0, cp1251);
	page.send(SCI_GOTOPOS, 3);
	type(page, "(");
	const QByteArray after = contents(page);
	check(after.size() == 5 && after.at(3) == '(' && after.at(4) == ')', "legacy encoding bytes intact around the pair");

	// Macros: recording suppresses the pairs; playback is literal.
	resetEditor(page, {});
	command(window, IDM_MACRO_STARTRECORDINGMACRO);
	type(page, "(");
	command(window, IDM_MACRO_STOPRECORDINGMACRO);
	check(contents(page) == "(", "recording suppresses auto-insertion like the original guard");
	resetEditor(page, {});
	command(window, IDM_MACRO_PLAYBACKRECORDEDMACRO);
	QCoreApplication::processEvents();
	check(contents(page) == "(", "playback reproduces the literal bytes once");

	// Multi-selection: no pair insertion, exactly the upstream column-mode gate.
	resetEditor(page, "ab\ncd");
	page.send(SCI_SETSEL, 0, 0);
	page.send(SCI_ADDSELECTION, 3, 3);
	type(page, "(");
	std::printf("FACT multisel='%s'\n", contents(page).constData());
	check(contents(page) == "(ab\n(cd", "multi-selection inserts plainly at every caret");
	page.send(SCI_SETSEL, 0, 0);
	std::puts("PASS read-only, NUL tail, legacy encoding, macros and multi-selection");
}

void stageIcons(QMainWindow &window)
{
	// The completion list entries carry the upstream type separator + image id,
	// observed through the real send traffic of SCI_AUTOCSHOW/SCI_REGISTERIMAGE.
	auto &page = editor(window);
	command(window, IDM_LANG_CPP);
	resetEditor(page, "int main() {\nprint\n}");
	page.send(SCI_GOTOPOS, 18);
	page.send(SCI_SETSEL, 18, 18);
	SendTrace::capture().reset();
	key(page, Qt::Key_Space, Qt::ControlModifier);
	QApplication::processEvents();
	std::printf("FACT autocshows=%d images=%d img0=%d\n", SendTrace::capture().autocShows,
		(int)SendTrace::capture().registeredImages.size(),
		SendTrace::capture().registeredImages.isEmpty() ? -1 : SendTrace::capture().registeredImages.first());
	check(SendTrace::capture().autocShows > 0, "autocshow observed through the real send path");
	const QString list = QString::fromUtf8(SendTrace::capture().autocShow);
	std::printf("FACT list='%s'\n", qPrintable(list));
	check(list.contains(QString(QChar(0x1E)) + QStringLiteral("1000")), "function entries carry the function image id");
	check(SendTrace::capture().registeredImages.contains(1000), "function image registered at the upstream slot");
	check(SendTrace::capture().registeredImages.contains(1001), "box image registered at the upstream slot");
	key(page, Qt::Key_Escape);
	std::puts("PASS completion list icons through the real send traffic");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_AUTOINSERT_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "pairs") stagePairs(window);
	else if (stage == "pairs-off") stagePairsOff(window);
	else if (stage == "tags") stageTags(window);
	else if (stage == "indent-combo") stageIndentCombo(window);
	else if (stage == "undo") stageUndo(window);
	else if (stage == "misc") stageMisc(window);
	else if (stage == "icons") stageIcons(window);
	else qFatal("AutoInsert: unknown stage");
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
		qFatal("AutoInsert: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
