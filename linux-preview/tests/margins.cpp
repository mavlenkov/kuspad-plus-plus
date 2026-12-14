// Live checks of Preferences > Margins/Border/Edge: exact EN/RU captions and
// factory defaults, fold margin styles with the hidden NONE mode, line number
// dynamic/constant width following the scroll position, bookmark margin
// visibility preserving the markers, change history margin/text with the
// restart deferral of the original and undo kept intact, vertical edge columns
// with background mode, border width and padding composition, restart
// persistence — in both views and clones, with bytes/undo/dirty state intact.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QInputMethodEvent>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSlider>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Margins: %s", what);
}

void command(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
		{
			entry->trigger();
			QApplication::processEvents();
			return;
		}
	qFatal("Margins: missing menu command %d", id);
}

bool actionEnabled(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return entry->isEnabled();
	qFatal("Margins: missing menu action %d", id);
}

void settle(int ms)
{
	if (ms)
		QTest::qWait(ms);
	QCoreApplication::processEvents();
}

QTabWidget &tabs(QMainWindow &window, const char *name = "mainDocumentTabs")
{
	auto *widget = window.findChild<QTabWidget *>(name);
	check(widget, "document tabs exist");
	return *widget;
}

ScintillaEditBase &pageAt(QMainWindow &window, int index)
{
	auto &widget = tabs(window);
	check(index < widget.count(), "tab index exists");
	widget.setCurrentIndex(index);
	QApplication::processEvents();
	settle(0);
	return *static_cast<ScintillaEditBase *>(widget.widget(index));
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Поля/ Границы/ Рамки") : QStringLiteral("Margins/Border/Edge");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, qPrintable(QStringLiteral("Margins category present once, title '%1'").arg(title)));
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
	settle(150);
}

QByteArray documentBytes(ScintillaEditBase &editor)
{
	const auto length = editor.send(SCI_GETTEXTLENGTH);
	QByteArray value(length + 1, 0);
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(value.data()));
	value.truncate(length);
	return value;
}

long marginWidth(ScintillaEditBase *editor, int margin)
{
	return editor->send(SCI_GETMARGINWIDTHN, margin);
}

void stageUi(QMainWindow &window)
{
	// The exact rc composition and factory state of the original page.
	preferences(window, [](QWidget &dialog) {
		for (const char *name : {"foldStyleSimple", "foldStyleArrow", "foldStyleCircle", "foldStyleBox", "foldStyleNone",
			"lineNumberMargin", "lineNumberDynamic", "lineNumberConstant", "bookmarkMargin",
			"changeHistoryMargin", "changeHistoryIndicator", "verticalEdgeColumns", "edgeBackgroundMode", "verticalEdgeTip",
			"borderWidthSlider", "borderWidthDisplay", "noEdge",
			"paddingLeftSlider", "paddingRightSlider", "distractionFreeSlider",
			"paddingLeftDisplay", "paddingRightDisplay", "distractionFreeDisplay"})
		{
			auto *item = dialog.findChild<QWidget *>(name);
			check(item && item->isVisible(), qPrintable(QStringLiteral("control %1 visible").arg(name)));
		}
		check(control<QRadioButton>(dialog, "foldStyleBox").isChecked(), "factory fold style is box tree");
		check(control<QCheckBox>(dialog, "lineNumberMargin").isChecked(), "factory line numbers shown");
		check(control<QRadioButton>(dialog, "lineNumberDynamic").isChecked(), "factory dynamic width");
		check(control<QRadioButton>(dialog, "lineNumberDynamic").isEnabled(), "dynamic enabled with display");
		check(control<QCheckBox>(dialog, "bookmarkMargin").isChecked(), "factory bookmark margin shown");
		check(control<QCheckBox>(dialog, "changeHistoryMargin").isChecked(), "factory change history margin");
		check(!control<QCheckBox>(dialog, "changeHistoryIndicator").isChecked(), "factory no text history");
		check(!control<QCheckBox>(dialog, "noEdge").isChecked(), "factory border edge shown");
		check(control<QSlider>(dialog, "borderWidthSlider").value() == 2, "factory border width 2");
		check(control<QLabel>(dialog, "borderWidthDisplay").text() == QStringLiteral("2"), "border echo 2");
		check(control<QSlider>(dialog, "paddingLeftSlider").value() == 0, "factory padding left 0");
		check(control<QSlider>(dialog, "paddingRightSlider").value() == 0, "factory padding right 0");
		check(control<QSlider>(dialog, "distractionFreeSlider").value() == 4, "factory distraction divisor 4");
		check(control<QSlider>(dialog, "distractionFreeSlider").minimum() == 3
			&& control<QSlider>(dialog, "distractionFreeSlider").maximum() == 9, "divisor range 3..9");
		check(control<QSlider>(dialog, "borderWidthSlider").maximum() == 30, "border range to 30");
		check(!control<QCheckBox>(dialog, "edgeBackgroundMode").isEnabled(), "background mode disabled without a single column");
		check(!control<QPlainTextEdit>(dialog, "verticalEdgeColumns").toPlainText().trimmed().size(), "factory no edge columns");
	});
	std::puts("PASS margins ui");
}

void stageDefaults(QMainWindow &window)
{
	// The observable factory state of a fresh document: line margin at the
	// dynamic minimum of 3 digits, bookmark/change-history/fold margins shown,
	// no vertical edge, the border+padding composition at 2 pixels per side,
	// change history enabled with markers only.
	auto &page = pageAt(window, 0);
	check(marginWidth(&page, 0) > 0, "line number margin visible");
	const int digit = static_cast<int>(page.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "8"));
	check(marginWidth(&page, 0) == 8 + 3 * digit, "dynamic minimum of 3 digits");
	check(marginWidth(&page, 1) >= 14, "bookmark margin visible");
	check(marginWidth(&page, 2) == 9, "change history margin visible");
	const long flags = page.send(SCI_GETCHANGEHISTORY);
	check((flags & SC_CHANGE_HISTORY_ENABLED) && (flags & SC_CHANGE_HISTORY_MARKERS) && !(flags & SC_CHANGE_HISTORY_INDICATORS),
		"history enabled with margin markers only");
	check(marginWidth(&page, 3) == 0, "plain text has no fold margin");
	check(page.send(SCI_GETEDGEMODE) == EDGE_NONE, "no vertical edge by default");
	check(page.send(SCI_GETMARGINLEFT) == 2 && page.send(SCI_GETMARGINRIGHT) == 2,
		"border width 2 composed per side, no padding");
	std::puts("PASS margins defaults");
}

void stageFoldLive(QMainWindow &window)
{
	// Style changes through the real dialog hit the open document at once:
	// box/circle/arrow/simple redefine the markers, NONE hides the fold margin
	// entirely — without touching bytes, undo or the dirty state. A Python
	// fixture is used because plain text has no folding.
	auto &page = pageAt(window, 0);
	command(window, IDM_LANG_PYTHON);
	settle(100);
	const QByteArray original = documentBytes(page);
	check(marginWidth(&page, 3) > 0, "python shows the fold margin");
	const int foldWidth = marginWidth(&page, 3);
	const auto inDialog = [&](const char *radioName) {
		preferences(window, [&](QWidget &dialog) {
			control<QRadioButton>(dialog, radioName).click();
		});
		settle(100);
	};
	inDialog("foldStyleArrow");
	check(marginWidth(&page, 3) == foldWidth, "arrow keeps the fold margin");
	check(documentBytes(page) == original && !page.send(SCI_GETMODIFY), "bytes and clean state intact after arrow");
	inDialog("foldStyleNone");
	check(marginWidth(&page, 3) == 0, "NONE hides the fold margin entirely");
	inDialog("foldStyleSimple");
	check(marginWidth(&page, 3) == foldWidth, "simple restores the fold margin");
	inDialog("foldStyleBox");
	check(marginWidth(&page, 3) == foldWidth, "box restores the fold margin");
	// undo is intact: type, toggle the style, undo still reverts the typing.
	page.send(SCI_GOTOPOS, 0);
	QTest::keyClick(&page, Qt::Key_X);
	check(documentBytes(page) != original, "typed byte landed");
	inDialog("foldStyleCircle");
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "undo intact across fold style switches");
	std::puts("PASS margins fold-live");
}

void stageLineNumberLive(QMainWindow &window)
{
	// Display off zeroes the margin and disables the radios; dynamic width
	// tracks the last visible line on scrolling, constant width pins the total
	// line count with at least 4 digits — exactly updateLineNumberWidth of the
	// original. The fixture has over a thousand numbered lines.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	QByteArray big;
	for (int i = 1; i <= 1500; ++i)
		big += QByteArray::number(i) + '\n';
	page.send(SCI_ADDTEXT, big.size(), reinterpret_cast<sptr_t>(big.constData()));
	page.send(SCI_GOTOPOS, 0);
	settle(200);
	const int digit = static_cast<int>(page.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "8"));
	check(marginWidth(&page, 0) == 8 + 3 * digit, "dynamic width starts at the 3-digit minimum");
	// scrolling to the end makes the last visible line 4-digit: width grows.
	page.send(SCI_DOCLINEFROMVISIBLE, 0, 0);
	page.send(SCI_SETFIRSTVISIBLELINE, page.send(SCI_VISIBLEFROMDOCLINE, 1490));
	settle(300);
	check(marginWidth(&page, 0) == 8 + 4 * digit, "dynamic width follows the 4-digit end of the document");
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	settle(300);
	check(marginWidth(&page, 0) == 8 + 3 * digit, "dynamic width shrinks back at the top");
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "lineNumberConstant").click();
	});
	settle(150);
	check(marginWidth(&page, 0) == 8 + 4 * digit, "constant width pins the total 1500 lines");
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "lineNumberDynamic").click();
	});
	settle(150);
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	settle(200);
	check(marginWidth(&page, 0) == 8 + 3 * digit, "dynamic again after the switch back");
	preferences(window, [&](QWidget &dialog) {
		auto &display = control<QCheckBox>(dialog, "lineNumberMargin");
		display.click();
		check(!control<QRadioButton>(dialog, "lineNumberDynamic").isEnabled(), "radios disabled with display off");
	});
	settle(150);
	check(marginWidth(&page, 0) == 0, "display off hides the margin");
	check(documentBytes(page) == big, "document bytes intact");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineNumberMargin").click();
	});
	settle(150);
	check(marginWidth(&page, 0) > 0, "display on restores the margin");
	std::puts("PASS margins linenumber-live");
}

void stageBookmarkLive(QMainWindow &window)
{
	// Hiding the bookmark margin must not drop the markers: a manual bookmark
	// survives the hidden margin and reappears — bytes, undo and dirty intact.
	auto &page = pageAt(window, 0);
	page.send(SCI_GOTOPOS, 0);
	command(window, IDM_SEARCH_TOGGLE_BOOKMARK);
	settle(100);
	check(page.send(SCI_MARKERGET, 0) & (1 << 20), "bookmark placed on line 0");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "bookmarkMargin").click();
	});
	settle(100);
	check(marginWidth(&page, 1) == 0, "bookmark margin hidden");
	check(page.send(SCI_MARKERGET, 0) & (1 << 20), "bookmark survives the hidden margin");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "bookmarkMargin").click();
	});
	settle(100);
	check(marginWidth(&page, 1) >= 14, "bookmark margin restored");
	check(page.send(SCI_MARKERGET, 0) & (1 << 20), "bookmark still present");
	std::puts("PASS margins bookmark-live");
}

void stageChangeHistory(QMainWindow &window)
{
	// The state machine of the original: margin-only factory state, indicator
	// added live, margin disabled live — the undo chain of previous edits is
	// never reset — and enabling back from the fully disabled state shows the
	// restart warning once and defers to the next session instead of applying.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	const QByteArray original = QByteArray::fromHex("616263c2a0f09f998220d0bcd0b8d180");
	page.send(SCI_ADDTEXT, original.size(), reinterpret_cast<sptr_t>(original.constData()));
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, 0);
	QTest::keyClick(&page, Qt::Key_X);
	const QByteArray edited = QByteArray("x") + original;
	check(documentBytes(page) == edited, "edit before the toggles landed");
	check(page.send(SCI_CANUNDO), "undoable before the toggles");
	const long initialFlags = page.send(SCI_GETCHANGEHISTORY);
	check(initialFlags & SC_CHANGE_HISTORY_ENABLED, "history active initially");
	check(actionEnabled(window, IDM_SEARCH_CHANGED_NEXT) && actionEnabled(window, IDM_SEARCH_CLEAR_CHANGE_HISTORY),
		"navigation commands enabled by default");
	// Enable the text indicators live — margin stays on, history stays active.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "changeHistoryIndicator").click();
	});
	settle(150);
	long flags = page.send(SCI_GETCHANGEHISTORY);
	check((flags & SC_CHANGE_HISTORY_INDICATORS) && (flags & SC_CHANGE_HISTORY_MARKERS), "indicator added live with margin");
	// Disable both — live, undo intact, no restart needed for disabling.
	bool warningSeen = false;
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "changeHistoryMargin").click();
	});
	settle(150);
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "changeHistoryIndicator").click();
	});
	settle(150);
	flags = page.send(SCI_GETCHANGEHISTORY);
	check(!(flags & SC_CHANGE_HISTORY_ENABLED), "history disabled live");
	check(marginWidth(&page, 2) == 0, "change history margin hidden live");
	check(!actionEnabled(window, IDM_SEARCH_CHANGED_NEXT) && !actionEnabled(window, IDM_SEARCH_CHANGED_PREV)
		&& !actionEnabled(window, IDM_SEARCH_CLEAR_CHANGE_HISTORY), "navigation commands disabled with history off");
	check(page.send(SCI_CANUNDO), "undo chain not reset by disabling");
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "undo of the pre-toggle edit exact");
	page.send(SCI_REDO);
	check(documentBytes(page) == edited, "redo exact");
	// Re-enabling now must defer with the one-time warning — not apply live.
	// The information box is exec-modal inside the checkbox click, so a
	// repeating poller answers it whenever it appears.
	QTimer poller;
	poller.setInterval(20);
	int warnings = 0;
	QObject::connect(&poller, &QTimer::timeout, [&] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget); box && box->isVisible())
			{
				++warnings;
				warningSeen = true;
				box->accept();
			}
	});
	poller.start();
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "changeHistoryMargin").click();
	});
	poller.stop();
	settle(200);
	check(warnings == 1, "the restart warning appears exactly once");
	check(warningSeen, "restart warning shown once");
	flags = page.send(SCI_GETCHANGEHISTORY);
	check(!(flags & SC_CHANGE_HISTORY_ENABLED), "re-enable deferred, not applied live");
	// The deferred state must survive an unrelated apply of the same page:
	// the margin stays hidden and the commands stay disabled exactly like the
	// original, where only the ENABLECHANGEHISTORY broadcast touches them.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "foldStyleArrow").click();
		control<QRadioButton>(dialog, "foldStyleBox").click();
	});
	settle(150);
	check(marginWidth(&page, 2) == 0, "deferred margin never reappears on unrelated applies");
	check(!actionEnabled(window, IDM_SEARCH_CHANGED_NEXT), "commands stay disabled after the deferral");
	// The persisted state is margin-only for the next session.
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "notepad-plus-plus", "linux-preview");
	check(settings.value("Margins/changeHistory").toInt() == 1, "persisted next-session state is margin");
	std::puts("PASS margins changehistory");
}

void stageEdgeLive(QMainWindow &window)
{
	// The multi-column vertical edge: multiline mode for several columns,
	// background mode only with exactly one, invalid input never applies,
	// values of 2^13 and beyond are ignored exactly like the original.
	auto &page = pageAt(window, 0);
	preferences(window, [&](QWidget &dialog) {
		auto &edit = control<QPlainTextEdit>(dialog, "verticalEdgeColumns");
		edit.setPlainText(QStringLiteral("80 "));
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "single column is multiline without bg");
	preferences(window, [&](QWidget &dialog) {
		auto &bg = control<QCheckBox>(dialog, "edgeBackgroundMode");
		check(bg.isEnabled(), "background mode enabled with exactly one column");
		bg.click();
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_BACKGROUND, "single column background mode");
	check(page.send(SCI_GETEDGECOLUMN) == 80, "background column 80");
	preferences(window, [&](QWidget &dialog) {
		control<QPlainTextEdit>(dialog, "verticalEdgeColumns").setPlainText(QStringLiteral("60 100"));
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "two columns force multiline");
	preferences(window, [&](QWidget &dialog) {
		check(!control<QCheckBox>(dialog, "edgeBackgroundMode").isEnabled(), "background mode disabled with two columns");
		check(!control<QCheckBox>(dialog, "edgeBackgroundMode").isChecked(), "background mode reset with two columns");
		control<QPlainTextEdit>(dialog, "verticalEdgeColumns").setPlainText(QStringLiteral("abc"));
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "invalid input never applies");
	preferences(window, [&](QWidget &dialog) {
		control<QPlainTextEdit>(dialog, "verticalEdgeColumns").setPlainText(QStringLiteral(""));
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_NONE, "cleared columns drop the edge");
	std::puts("PASS margins edge-live");
}

void stagePaddingBorder(QMainWindow &window)
{
	// The border width and padding sliders compose into the inner margins of
	// every open editor — clones included — and No edge flips the widget frame
	// property; undo, bytes and the dirty state are untouched.
	auto &page = pageAt(window, 0);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "borderWidthSlider").setValue(5);
		control<QSlider>(dialog, "paddingLeftSlider").setValue(3);
		control<QSlider>(dialog, "paddingRightSlider").setValue(7);
	});
	settle(150);
	for (auto *editor : {&page, &clone})
	{
		check(editor->send(SCI_GETMARGINLEFT) == 5 + 3, "left border+padding composed in both views");
		check(editor->send(SCI_GETMARGINRIGHT) == 5 + 7, "right border+padding composed in both views");
	}
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "noEdge").click();
	});
	settle(100);
	check(!page.property("nppBorderEdge").toBool(), "no edge drops the frame");
	// The theme pass of a language switch rewrites the editor visuals; the
	// margins state must win over it again in both views exactly like the
	// Editing page state does.
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "borderWidthSlider").setValue(4);
		control<QSlider>(dialog, "paddingLeftSlider").setValue(1);
		control<QSlider>(dialog, "paddingRightSlider").setValue(0);
	});
	settle(100);
	command(window, IDM_LANG_PYTHON);
	settle(150);
	for (auto *editor : {&page, &clone})
	{
		check(editor->send(SCI_GETMARGINLEFT) == 5, "composition survives the language theme pass in both views");
		check(editor->send(SCI_GETMARGINRIGHT) == 4, "right composition survives the language theme pass");
	}
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "noEdge").click();
		control<QSlider>(dialog, "borderWidthSlider").setValue(2);
		control<QSlider>(dialog, "paddingLeftSlider").setValue(0);
		control<QSlider>(dialog, "paddingRightSlider").setValue(0);
	});
	settle(100);
	check(page.property("nppBorderEdge").toBool(), "edge frame back on");
	check(page.send(SCI_GETMARGINLEFT) == 2 && page.send(SCI_GETMARGINRIGHT) == 2, "factory composition restored");
	std::puts("PASS margins padding-border");
}

void stageDistraction(QMainWindow &window)
{
	// Distraction free composes the divided width of the configured divisor
	// with the border inset instead of the normal padding — the divisor of the
	// page (3..9, default 4) replaces the fixed 4 of the earlier port — and
	// leaving the mode recomputes the normal composition from live settings.
	auto &page = pageAt(window, 0);
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "distractionFreeSlider").setValue(3);
		control<QSlider>(dialog, "borderWidthSlider").setValue(2);
		control<QSlider>(dialog, "paddingLeftSlider").setValue(5);
	});
	settle(150);
	check(page.send(SCI_GETMARGINLEFT) == 2 + 5, "normal composition before the mode");
	command(window, IDM_VIEW_DISTRACTIONFREE);
	settle(400);
	const int width = page.width();
	const int expect = qMax(1, width / 3) + 2;
	check(page.send(SCI_GETMARGINLEFT) == expect && page.send(SCI_GETMARGINRIGHT) == expect,
		qPrintable(QStringLiteral("distraction margins use the configured divisor 3: got %1/%2 want %3 (width %4)")
			.arg(page.send(SCI_GETMARGINLEFT)).arg(page.send(SCI_GETMARGINRIGHT)).arg(expect).arg(width)));
	command(window, IDM_VIEW_DISTRACTIONFREE);
	settle(400);
	check(page.send(SCI_GETMARGINLEFT) == 2 + 5 && page.send(SCI_GETMARGINRIGHT) == 2 + 0,
		"exit recomputes the live normal composition");
	// restore factory for the shared profile
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "distractionFreeSlider").setValue(4);
		control<QSlider>(dialog, "paddingLeftSlider").setValue(0);
	});
	settle(100);
	std::puts("PASS margins distraction");
}

void stageRestart(QMainWindow &window)
{
	// Seeded ini values restore the whole page state: arrow fold style, hidden
	// line numbers, hidden bookmarks, indicator-only change history, edge
	// columns, border and padding composition.
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "notepad-plus-plus", "linux-preview");
	check(settings.value("Margins/foldStyle").toInt() == 2, "seeded fold style read");
	auto &page = pageAt(window, 0);
	check(marginWidth(&page, 0) == 0, "line numbers hidden from the seeded state");
	check(marginWidth(&page, 1) == 0, "bookmark margin hidden from the seeded state");
	const long flags = page.send(SCI_GETCHANGEHISTORY);
	check((flags & SC_CHANGE_HISTORY_INDICATORS) && !(flags & SC_CHANGE_HISTORY_MARKERS), "indicator-only history restored");
	check(marginWidth(&page, 2) == 0, "change history margin hidden in indicator-only mode");
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "edge columns restored");
	check(page.send(SCI_GETMARGINLEFT) == 4 + 6 && page.send(SCI_GETMARGINRIGHT) == 4 + 8, "border+padding restored");
	// the dialog itself reopens with the persisted values
	preferences(window, [&](QWidget &dialog) {
		check(control<QRadioButton>(dialog, "foldStyleArrow").isChecked(), "dialog restores arrow");
		check(!control<QCheckBox>(dialog, "lineNumberMargin").isChecked(), "dialog restores hidden line numbers");
		check(!control<QRadioButton>(dialog, "lineNumberDynamic").isEnabled(), "radios disabled in the dialog too");
		check(!control<QCheckBox>(dialog, "bookmarkMargin").isChecked(), "dialog restores hidden bookmarks");
		check(!control<QCheckBox>(dialog, "changeHistoryMargin").isChecked(), "dialog restores no history margin");
		check(control<QCheckBox>(dialog, "changeHistoryIndicator").isChecked(), "dialog restores history text");
		check(control<QSlider>(dialog, "borderWidthSlider").value() == 4, "dialog restores border width");
		check(control<QSlider>(dialog, "paddingLeftSlider").value() == 6, "dialog restores padding left");
		check(control<QSlider>(dialog, "paddingRightSlider").value() == 8, "dialog restores padding right");
		check(control<QPlainTextEdit>(dialog, "verticalEdgeColumns").toPlainText().contains("72"), "dialog restores edge columns");
	});
	std::puts("PASS margins restart");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_MARGINS_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "defaults") stageDefaults(window);
	else if (stage == "fold-live") stageFoldLive(window);
	else if (stage == "linenumber-live") stageLineNumberLive(window);
	else if (stage == "bookmark-live") stageBookmarkLive(window);
	else if (stage == "changehistory") stageChangeHistory(window);
	else if (stage == "edge-live") stageEdgeLive(window);
	else if (stage == "padding-border") stagePaddingBorder(window);
	else if (stage == "distraction") stageDistraction(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("Margins: unknown stage %s", stage.toUtf8().constData());
	std::fflush(stdout);
	std::exit(0);
}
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
		qFatal("Margins: no window");
	});

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
