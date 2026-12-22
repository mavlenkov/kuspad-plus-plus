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
#include <QImage>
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
#include <QWheelEvent>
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
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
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

void stageChangeMultiDoc(QMainWindow &window)
{
	// Defect 50a-1: disabling the change history must hit every document,
	// every view and every later tab — not only the first editor that
	// tripped the stop flag. Two documents plus a clone in the second view:
	// all three views must report DISABLED at zero margin width, with the
	// typed text, its undo, the dirty state and a manual bookmark intact.
	check(tabs(window).count() >= 2, "two documents open");
	auto &page = pageAt(window, 0);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	auto &main0 = pageAt(window, 0);
	// REPLACESEL is the same undoable document modification user typing
	// produces — deterministic in the two-view layout where the keyboard
	// focus sits in the freshly created clone.
	main0.send(SCI_GOTOPOS, 0);
	main0.send(SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>("Z"));
	settle(100);
	const QByteArray withZ = documentBytes(main0);
	check(withZ.startsWith('Z'), "typed Z before opening the settings");
	main0.send(SCI_GOTOPOS, 0);
	command(window, IDM_SEARCH_TOGGLE_BOOKMARK);
	settle(100);
	const long chMargin = 2;
	for (auto *editor : {&main0, &clone})
		check(editor->send(SCI_GETCHANGEHISTORY) & SC_CHANGE_HISTORY_ENABLED, "history enabled before the toggle");
	// margin is the only enabled box initially: unchecking it disables all.
	preferences(window, [&](QWidget &dialog) {
		check(control<QCheckBox>(dialog, "changeHistoryMargin").isChecked(), "margin initially the only enabled");
		check(!control<QCheckBox>(dialog, "changeHistoryIndicator").isChecked(), "indicator initially off");
		control<QCheckBox>(dialog, "changeHistoryMargin").click();
	});
	settle(200);
	auto &second = pageAt(window, 1);
	for (auto *editor : {&main0, &clone, &second})
	{
		check(editor->send(SCI_GETCHANGEHISTORY) == SC_CHANGE_HISTORY_DISABLED || !(editor->send(SCI_GETCHANGEHISTORY) & SC_CHANGE_HISTORY_ENABLED),
			"every view of every document reports disabled history");
		check(marginWidth(editor, 2) == 0, "change history margin zero in every view");
	}
	check(!actionEnabled(window, IDM_SEARCH_CHANGED_NEXT) && !actionEnabled(window, IDM_SEARCH_CLEAR_CHANGE_HISTORY),
		"navigation commands disabled everywhere");
	// undo, bytes, dirty and the manual bookmark survive the broadcast.
	check(main0.send(SCI_CANUNDO), "undo chain intact in the first document");
	main0.send(SCI_UNDO);
	check(!documentBytes(main0).startsWith('Z'), "undo of Z exact after the broadcast");
	main0.send(SCI_REDO);
	check(documentBytes(main0) == withZ, "redo of Z exact");
	check(main0.send(SCI_MARKERGET, 0) & (1 << 20), "manual bookmark intact");
	// a tab created after the disable starts disabled too.
	command(window, IDM_FILE_NEW);
	settle(200);
	auto &fresh = pageAt(window, tabs(window).count() - 1);
	check(!(fresh.send(SCI_GETCHANGEHISTORY) & SC_CHANGE_HISTORY_ENABLED), "later tabs start disabled");
	check(marginWidth(&fresh, 2) == 0, "later tabs have no change margin");
	std::puts("PASS margins ch-multidoc");
}

void stageChangeStartDisabled(QMainWindow &window)
{
	// Defect 50a-2: a session that starts with changeHistory=0 applied the
	// startup broadcast of the original — DISABLED — which already sets
	// stopActionUntilNextSession. No checkbox dance of the single dialog may
	// resurrect flags, width or commands before the restart.
	auto &page = pageAt(window, 0);
	check(!(page.send(SCI_GETCHANGEHISTORY) & SC_CHANGE_HISTORY_ENABLED), "history disabled from the seeded state");
	check(!actionEnabled(window, IDM_SEARCH_CHANGED_NEXT), "commands disabled from the start");
	page.send(SCI_GOTOPOS, static_cast<sptr_t>(page.send(SCI_GETTEXTLENGTH)));
	QTest::keyClick(&page, Qt::Key_Z);
	settle(100);
	QTimer poller;
	poller.setInterval(20);
	QObject::connect(&poller, &QTimer::timeout, [&] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget); box && box->isVisible())
				box->accept();
	});
	poller.start();
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "changeHistoryMargin").click();
		control<QCheckBox>(dialog, "changeHistoryIndicator").click();
	});
	poller.stop();
	settle(200);
	check(!(page.send(SCI_GETCHANGEHISTORY) & SC_CHANGE_HISTORY_ENABLED), "both boxes checked still leave the flags disabled");
	check(marginWidth(&page, 2) == 0, "no margin width before the restart");
	check(!actionEnabled(window, IDM_SEARCH_CHANGED_NEXT) && !actionEnabled(window, IDM_SEARCH_CLEAR_CHANGE_HISTORY),
		"commands stay disabled before the restart");
	// the undo of the typed text is intact through the whole dance.
	check(page.send(SCI_CANUNDO), "undo intact");
	// persisted for the next session: marginIndicator — both were checked.
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	check(settings.value("Margins/changeHistory").toInt() == 3, "persisted marginIndicator for the restart");
	std::puts("PASS margins ch-startdisabled");
}

void stageChangeStartDisabledVerify(QMainWindow &window)
{
	// Second launch of the same profile: the persisted marginIndicator state
	// of the previous run applies — flags, width and commands all live.
	auto &page = pageAt(window, 0);
	const long flags = page.send(SCI_GETCHANGEHISTORY);
	check((flags & SC_CHANGE_HISTORY_ENABLED) && (flags & SC_CHANGE_HISTORY_MARKERS) && (flags & SC_CHANGE_HISTORY_INDICATORS),
		"restart enables history with margin and text");
	check(marginWidth(&page, 2) == 9, "change margin shown after the restart");
	check(actionEnabled(window, IDM_SEARCH_CHANGED_NEXT) && actionEnabled(window, IDM_SEARCH_CLEAR_CHANGE_HISTORY),
		"commands enabled after the restart");
	std::puts("PASS margins ch-startdisabled-verify");
}

void stageEdgeBoundary(QMainWindow &window)
{
	// Defect 50a-3: the original ignores columns strictly greater than 2^13 —
	// 8192 itself is a valid column. Verified through the mode: a single
	// skipped column means EDGE_NONE, a single added one EDGE_MULTILINE.
	auto &page = pageAt(window, 0);
	const auto setColumns = [&](const char *text) {
		preferences(window, [&](QWidget &dialog) {
			control<QPlainTextEdit>(dialog, "verticalEdgeColumns").setPlainText(QString::fromLatin1(text));
		});
		settle(150);
	};
	setColumns("8191");
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "8191 is a valid column");
	setColumns("8192");
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "8192 exactly is still valid — only greater is ignored");
	setColumns("8193");
	check(page.send(SCI_GETEDGEMODE) == EDGE_NONE, "8193 exceeds 2^13 and is ignored");
	setColumns("8192 8193");
	check(page.send(SCI_GETEDGEMODE) == EDGE_MULTILINE, "mixed input keeps the valid column");
	setColumns("12345");
	check(page.send(SCI_GETEDGEMODE) == EDGE_NONE, "five-digit numbers drop at parsing already");
	// the background column readback proves 8192 is the applied column.
	preferences(window, [&](QWidget &dialog) {
		control<QPlainTextEdit>(dialog, "verticalEdgeColumns").setPlainText(QStringLiteral("8192"));
	});
	settle(150);
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "edgeBackgroundMode").click();
	});
	settle(150);
	check(page.send(SCI_GETEDGEMODE) == EDGE_BACKGROUND, "background mode applies at 8192");
	check(page.send(SCI_GETEDGECOLUMN) == 8192, "edge column readback exactly 8192");
	setColumns("");
	preferences(window, [&](QWidget &dialog) {
		if (control<QCheckBox>(dialog, "edgeBackgroundMode").isChecked())
			control<QCheckBox>(dialog, "edgeBackgroundMode").click();
	});
	settle(100);
	std::puts("PASS margins edge-boundary");
}

void stageDistractionLive(QMainWindow &window)
{
	// The distraction free padding is one computation for entry, resize and
	// live updates: changing the divisor and the border inside the mode —
	// without leaving it — recomposes the margins at once.
	auto &page = pageAt(window, 0);
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "distractionFreeSlider").setValue(3);
		control<QSlider>(dialog, "borderWidthSlider").setValue(4);
	});
	settle(150);
	command(window, IDM_VIEW_DISTRACTIONFREE);
	settle(400);
	int width = page.width();
	int expect = width / 3 + 4;
	check(page.send(SCI_GETMARGINLEFT) == expect && page.send(SCI_GETMARGINRIGHT) == expect,
		qPrintable(QStringLiteral("entry margins: got %1 want %2").arg(page.send(SCI_GETMARGINLEFT)).arg(expect)));
	// live update inside the mode, no exit/re-enter.
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "distractionFreeSlider").setValue(9);
		control<QSlider>(dialog, "borderWidthSlider").setValue(7);
	});
	settle(300);
	width = page.width();
	expect = width / 9 + 7;
	check(page.send(SCI_GETMARGINLEFT) == expect && page.send(SCI_GETMARGINRIGHT) == expect,
		qPrintable(QStringLiteral("live-updated margins inside the mode: got %1 want %2 width %3").arg(page.send(SCI_GETMARGINLEFT)).arg(expect).arg(width)));
	check(page.send(SCI_GETMARGINLEFT) != width / 3 + 4 || width / 3 + 4 == expect, "the update really recomputed");
	command(window, IDM_VIEW_DISTRACTIONFREE);
	settle(400);
	check(page.send(SCI_GETMARGINLEFT) == 7 + 0 && page.send(SCI_GETMARGINRIGHT) == 7 + 0,
		"exit composes the live border with the zero padding");
	preferences(window, [&](QWidget &dialog) {
		control<QSlider>(dialog, "distractionFreeSlider").setValue(4);
		control<QSlider>(dialog, "borderWidthSlider").setValue(2);
	});
	settle(100);
	std::puts("PASS margins distraction-live");
}

// Real-pixel verification of the editor frame: the ring is present on the
// editing surface with the factory settings, disappears with No edge and
// comes back, survives the pixel-copy scroll optimization without smearing
// or ghost lines, resizing, RTL mirroring, cloning and undo.
QImage grabViewport(ScintillaEditBase &page)
{
	settle(120);
	return page.viewport()->grab().toImage();
}

int darkInRow(const QImage &image, int y, int x0, int x1)
{
	int dark = 0;
	for (int x = x0; x <= x1 && x < image.width(); ++x)
		if (qGray(image.pixel(x, y)) < 128)
			++dark;
	return dark;
}

void checkFrameOn(ScintillaEditBase &page, const char *context)
{
	const QImage image = grabViewport(page);
	const int width = image.width(), height = image.height();
	check(width > 100 && height > 40, "viewport grabbed at a sane size");
	const int span = width - 20;
	check(darkInRow(image, 0, 10, width - 10) > span * 9 / 10, qPrintable(QStringLiteral("frame top edge drawn: %1").arg(context)));
	check(darkInRow(image, height - 1, 10, width - 10) > span * 9 / 10, qPrintable(QStringLiteral("frame bottom edge drawn: %1").arg(context)));
	int darkLeft = 0, darkRight = 0;
	for (int y = 2; y < height - 2; ++y)
	{
		if (qGray(image.pixel(0, y)) < 128)
			++darkLeft;
		if (qGray(image.pixel(width - 1, y)) < 128)
			++darkRight;
	}
	check(darkLeft > (height - 4) * 9 / 10, qPrintable(QStringLiteral("frame left edge drawn: %1").arg(context)));
	check(darkRight > (height - 4) * 9 / 10, qPrintable(QStringLiteral("frame right edge drawn: %1").arg(context)));
}

void checkFrameOff(ScintillaEditBase &page, const char *context)
{
	const QImage image = grabViewport(page);
	const int width = image.width(), height = image.height();
	check(darkInRow(image, 0, 10, width - 10) < (width - 20) / 10, qPrintable(QStringLiteral("frame top edge gone: %1").arg(context)));
	check(darkInRow(image, height - 1, 10, width - 10) < (width - 20) / 10, qPrintable(QStringLiteral("frame bottom edge gone: %1").arg(context)));
}

void stageBorderPixels(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	// Enough lines for the pixel-copy scroll path plus text on the first row.
	QStringList lines;
	for (int i = 0; i < 120; ++i)
		lines << QStringLiteral("abcde line %1").arg(i);
	page.send(SCI_SETCARETPERIOD, 0);
	page.send(SCI_SETCARETSTYLE, CARETSTYLE_INVISIBLE);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(lines.join(QLatin1Char('\n')).toUtf8().constData()));
	settle(150);

	// 1. Factory state: the frame ring is really painted on the surface.
	checkFrameOn(page, "factory border on");

	// 2. No edge drops the ring pixels, re-enabling repaints them — the
	// toggle itself must repaint the surface, not just flip the property.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "noEdge").click();
	});
	check(!page.property("nppBorderEdge").toBool(), "no edge flips the property");
	checkFrameOff(page, "no edge applied");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "noEdge").click();
	});
	check(page.property("nppBorderEdge").toBool(), "edge back on as a property");
	checkFrameOn(page, "edge repainted");

	// 3. The pixel-copy scroll (<=10 lines hits the blit path) must not smear
	// the ring nor leave ghost lines inside: after the scroll the four edges
	// are intact and no interior row is a solid dark line.
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	settle(80);
	for (int step = 0; step < 3; ++step)
	{
		const long before = page.send(SCI_GETFIRSTVISIBLELINE);
		page.send(SCI_SETFIRSTVISIBLELINE, before + 4);
		settle(120);
	}
	const QImage scrolled = grabViewport(page);
	const int width = scrolled.width(), height = scrolled.height();
	const int span = width - 20;
	check(darkInRow(scrolled, 0, 10, width - 10) > span * 9 / 10, "top edge intact after blit scrolls");
	check(darkInRow(scrolled, height - 1, 10, width - 10) > span * 9 / 10, "bottom edge intact after blit scrolls");
	bool ghost = false;
	for (int y = 3; y < height - 3 && !ghost; ++y)
		if (darkInRow(scrolled, y, 10, width - 10) > span * 9 / 10)
			ghost = true;
	check(!ghost, "no ghost frame line smeared inside by the pixel copy");
	// scrolling back up is the opposite blit direction
	for (int step = 0; step < 3; ++step)
	{
		const long before = page.send(SCI_GETFIRSTVISIBLELINE);
		page.send(SCI_SETFIRSTVISIBLELINE, before - 4);
		settle(120);
	}
	checkFrameOn(page, "after scrolling back up");

	// 4. Resize forces a full repaint — the ring follows the new geometry.
	const QSize grown = window.size() + QSize(60, 40);
	window.resize(grown);
	settle(200);
	checkFrameOn(page, "after resize");

	// 5. RTL mirroring keeps the ring on all four edges.
	window.setLayoutDirection(Qt::RightToLeft);
	settle(200);
	checkFrameOn(page, "RTL mirrored");
	window.setLayoutDirection(Qt::LeftToRight);
	settle(200);
	checkFrameOn(page, "back to LTR");

	// 6. The clone view paints the same frame, and undo/bytes are neutral.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	checkFrameOn(clone, "clone view");
	const long len = page.send(SCI_GETLENGTH);
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	settle(80);
	page.send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("X"));
	settle(80);
	checkFrameOn(page, "after typing");
	page.send(SCI_UNDO);
	settle(80);
	check(page.send(SCI_GETLENGTH) == len, "undo restores the bytes");
	checkFrameOn(page, "after undo");
	std::puts("PASS margins border-pixels");
}

void stageRestart(QMainWindow &window)
{
	// Seeded ini values restore the whole page state: arrow fold style, hidden
	// line numbers, hidden bookmarks, indicator-only change history, edge
	// columns, border and padding composition.
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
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

// Stage-102 flicker regression. The user scenario: an XML with folded
// top-level tags whose blob lines are huge Base64 strings, word wrap on, the
// viewport near the 999/1000 visible-line boundary. Before the fix the
// dynamic margin width oscillated 32/40 pixels without any further wheel
// input — every width change rewrapped the long lines, which moved the last
// visible document line back across the boundary, which toggled the width
// again (measured 6-12 flips within 700ms at endline 999-1005, matching the
// user-counted 35 flips in 2.8s on X11). The stage drives the exact user
// procedure with real wheel events, then proves width/top-line stability in
// the deterministic critical positions, both boundary sides of 1000 and
// 10000, wrap off, constant and hidden numbering, zoom/resize/fold disturbance
// and caret/selection/content/dirty/undo/fold preservation.
namespace {

struct ViewScan
{
	ScintillaEditBase *editor;
	int flips = 0;
	long lastWidth = -1;
	long lastFirst = -1;
	long drift = 0;
	long anchor = -1;
	QVector<long> widths;
	void sample()
	{
		const long w = editor->send(SCI_GETMARGINWIDTHN, 0);
		const long f = editor->send(SCI_GETFIRSTVISIBLELINE);
		if (lastWidth >= 0 && w != lastWidth)
		{
			++flips;
			if (widths.isEmpty() || widths.last() != w)
				widths.append(w);
		}
		if (lastWidth < 0)
			widths.append(w);
		lastWidth = w;
		lastFirst = f;
		if (anchor < 0)
			anchor = f;
		drift = qAbs(f - anchor);
	}
	void reset()
	{
		flips = 0;
		lastWidth = -1;
		lastFirst = -1;
		anchor = -1;
		drift = 0;
		widths.clear();
	}
	QString widthList() const
	{
		QStringList l;
		for (long w : widths)
			l << QString::number(w);
		return l.join(u',');
	}
};

void scanFor(ViewScan &scan, int ms)
{
	for (int elapsed = 0; elapsed < ms; elapsed += 40)
	{
		QTest::qWait(40);
		QCoreApplication::processEvents();
		scan.sample();
	}
	scan.sample();
}

// a settle that keeps counting width flips — the oscillation must be caught
// during the positioning iterations too, not only inside the scan windows
void settleScan(ViewScan &scan, int ms)
{
	scanFor(scan, ms);
}

} // namespace

// Diagnostic trace stage: park at the critical position, print every
// Diagnostic for phase D: replicate its exact sequence on the big document
void stageFlicker(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	window.resize(846, 445 + 60); // viewport ≈ 846x445 under the window frame
	settle(200);
	// word wrap on through the real menu command
	if (!page.send(SCI_GETWRAPMODE))
		command(window, IDM_VIEW_WRAP);
	settle(200);
	check(page.send(SCI_GETWRAPMODE) == SC_WRAP_WORD, "wrap enabled");
	page.send(SCI_COLOURISE, 0, -1);
	settle(300);
	page.send(SCI_GOTOLINE, 1007);
	settle(120);
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(200);
	// the fold must hide the big blob line (document line 1008, 0-based)
	check(page.send(SCI_GETLINEVISIBLE, 1008) == 0, "big blob line hidden by the fold");
	const long linesOnScreen = page.send(SCI_LINESONSCREEN);
	const long firstTarget = page.send(SCI_VISIBLEFROMDOCLINE, 1007) - linesOnScreen - 15;
	page.send(SCI_SETFIRSTVISIBLELINE, firstTarget);
	settle(650);
	page.send(SCI_SETCARETPERIOD, 0);

	// the digit-pixel widths of this very build and font — never hardcoded
	const long digitPx = page.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "8");
	const long width3 = 8 + 3 * digitPx;
	const long width4 = 8 + 4 * digitPx;
	const long width5 = 8 + 5 * digitPx;
	auto endline = [&]() -> long {
		return page.send(SCI_DOCLINEFROMVISIBLE, page.send(SCI_LINESONSCREEN) + page.send(SCI_GETFIRSTVISIBLELINE) + 1);
	};
	// Width sufficiency: after stabilization the margin must at least fit the
	// digits of the last visible document line. Exact equality is NOT required
	// at an unresolvable conflict position — there the guard legitimately
	// commits to the wider side — but clipping line numbers is never allowed.
	auto digitsOf = [](long v) { int d = 1; while (v >= 10) { v /= 10; ++d; } return d; };
	auto widthSuffices = [&]() -> bool {
		const int needed = qMax(3, digitsOf(endline()));
		return page.send(SCI_GETMARGINWIDTHN, 0) >= 8 + needed * digitPx;
	};
	// Placing the viewport end at a document line is iterative: the width
	// correction triggered by the jump rewraps the text and shifts the
	// mapping, so re-place until the reading settles at the target.
	auto placeEndline = [&](long target) {
		long at = -1;
		for (int tries = 0; tries < 6; ++tries)
		{
			page.send(SCI_SETFIRSTVISIBLELINE, page.send(SCI_VISIBLEFROMDOCLINE, target) - page.send(SCI_LINESONSCREEN));
			settle(300);
			at = endline();
			if (qAbs(at - target) <= 1)
				break;
		}
		return at;
	};

	// preservation snapshot: caret, selection, bytes, dirty, folds
	const long caret0 = page.send(SCI_GETCURRENTPOS);
	const long anchor0 = page.send(SCI_GETANCHOR);
	const QByteArray bytes0 = documentBytes(page);
	const bool modified0 = page.send(SCI_GETMODIFY);
	const long foldCount0 = [&] {
		long hidden = 0;
		for (long line = 0; line < page.send(SCI_GETLINECOUNT); ++line)
			hidden += page.send(SCI_GETLINEVISIBLE, line) == 0 ? 1 : 0;
		return hidden;
	}();

	ViewScan scan{&page};

	// Phase A — the exact user procedure: four real wheel steps down through
	// the viewport, then silence. After the wheel stops the width must commit
	// and the top line must rest — no self-sustaining oscillation.
	auto *viewport = page.viewport();
	for (int i = 0; i < 4; ++i)
	{
		QWheelEvent wheel(viewport->rect().center(), viewport->mapToGlobal(viewport->rect().center()),
			QPoint(0, 0), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(viewport, &wheel);
		settle(110);
	}
	settle(400); // the one legitimate width correction happens here
	scan.reset();
	scanFor(scan, 1000);
	check(scan.flips == 0, qPrintable(QStringLiteral("phase A: width oscillating after the wheel stopped: %1 flips, widths %2")
		.arg(scan.flips).arg(scan.widthList())));
	check(scan.drift <= 3, qPrintable(QStringLiteral("phase A: top line jumping after the wheel stopped: drift %1").arg(scan.drift)));

	// Phase B — the deterministic critical band: endline 999/1002/1005 were
	// measured oscillating 6-12 flips per 700ms before the fix. One committed
	// correction per repositioning is allowed inside the settle; afterwards
	// the width and the top line must be frozen.
	for (long target : {999L, 1002L, 1005L})
	{
		scan.reset();
		long at = -1;
		for (int tries = 0; tries < 6; ++tries)
		{
			page.send(SCI_SETFIRSTVISIBLELINE, page.send(SCI_VISIBLEFROMDOCLINE, target) - page.send(SCI_LINESONSCREEN));
			settleScan(scan, 300);
			at = endline();
			if (qAbs(at - target) <= 1)
				break;
		}
		check(qAbs(at - target) <= 1, qPrintable(QStringLiteral("phase B: critical position %1 converged, endline %2").arg(target).arg(at)));
		// give the guard its engage time inside the placement budget, then the
		// strict scan window must be completely frozen
		settleScan(scan, 700);
		// the committed correction of the repositioning may flip the width
		// once or twice while converging; anything beyond is the oscillation
		check(scan.flips <= 3, qPrintable(QStringLiteral("phase B: width oscillating during placement at endline %1: %2 flips, widths %3")
			.arg(at).arg(scan.flips).arg(scan.widthList())));
		scan.reset();
		scanFor(scan, 800);
		check(scan.flips == 0, qPrintable(QStringLiteral("phase B: width not frozen after settling at endline %1: %2 flips, widths %3")
			.arg(at).arg(scan.flips).arg(scan.widthList())));
		check(scan.drift <= 3, qPrintable(QStringLiteral("phase B: top line jumping at endline %1: drift %2").arg(at).arg(scan.drift)));
		check(widthSuffices(), qPrintable(QStringLiteral("phase B: width sufficient at endline %1, width %2").arg(at).arg(page.send(SCI_GETMARGINWIDTHN, 0))));
	}

	// Phase C — the dynamic width still tracks the boundary in BOTH directions:
	// clearly below 1000 the margin takes the 3-digit width, clearly above it
	// the 4-digit one, and the way back narrows it again.
	placeEndline(993);
	settle(200);
	check(endline() < 1000 && page.send(SCI_GETMARGINWIDTHN, 0) == width3,
		qPrintable(QStringLiteral("phase C: 3-digit width below the boundary, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	placeEndline(1013);
	settle(200);
	check(endline() >= 1000 && page.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase C: 4-digit width above the boundary, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	placeEndline(993);
	settle(200);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == width3,
		qPrintable(QStringLiteral("phase C: width narrows back below the boundary, width %1").arg(page.send(SCI_GETMARGINWIDTHN, 0))));
	scan.reset();
	scanFor(scan, 500);
	check(scan.flips == 0, "phase C: width stable after plain boundary crossings");
	check(widthSuffices(), "phase C: width sufficient after the crossings");

	// Phase D — the 10000 boundary in the second document: same structure
	// shifted, blocks straddling line 10000. Stability inside the critical
	// band and the correct 4/5-digit widths on both sides.
	auto &big = pageAt(window, 1);
	settle(300);
	const long bigDigitPx = big.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "8");
	check(bigDigitPx == digitPx, "same font across documents");
	ViewScan bigScan{&big};
	auto bigEndline = [&]() -> long {
		return big.send(SCI_DOCLINEFROMVISIBLE, big.send(SCI_LINESONSCREEN) + big.send(SCI_GETFIRSTVISIBLELINE) + 1);
	};
	auto bigPlace = [&](long target) {
		long at = -1;
		for (int tries = 0; tries < 6; ++tries)
		{
			big.send(SCI_SETFIRSTVISIBLELINE, big.send(SCI_VISIBLEFROMDOCLINE, target) - big.send(SCI_LINESONSCREEN));
			settle(300);
			at = bigEndline();
			if (qAbs(at - target) <= 1)
				break;
		}
		return at;
	};
	const long bigAt = bigPlace(10003);
	check(bigAt >= 9997 && bigAt <= 10012, qPrintable(QStringLiteral("phase D: critical position reached, endline %1").arg(bigAt)));
	bigScan.reset();
	scanFor(bigScan, 800);
	check(bigScan.flips == 0, qPrintable(QStringLiteral("phase D: width oscillating at endline %1: %2 flips, widths %3")
		.arg(bigAt).arg(bigScan.flips).arg(bigScan.widthList())));
	bigPlace(9980);
	settle(200);
	check(bigEndline() < 10000 && big.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase D: 4-digit width below 10000, width %1 endline %2")
			.arg(big.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndline())));
	bigPlace(10130);
	settle(200);
	check(bigEndline() >= 10000 && big.send(SCI_GETMARGINWIDTHN, 0) == width5,
		qPrintable(QStringLiteral("phase D: 5-digit width above 10000, width %1 endline %2")
			.arg(big.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndline())));
	bigPlace(9980);
	settle(200);
	check(big.send(SCI_GETMARGINWIDTHN, 0) == width4, "phase D: width narrows back below 10000");

	// back to the first document for the mode and disturbance phases
	pageAt(window, 0);
	settle(200);

	// Phase E — wrap off: no feedback exists at all, the width must still
	// track the boundary exactly and stay put.
	if (page.send(SCI_GETWRAPMODE))
		command(window, IDM_VIEW_WRAP);
	settle(250);
	check(page.send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "wrap off");
	placeEndline(1013);
	settle(200);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == width4, qPrintable(QStringLiteral("phase E: 4-digit width without wrap, width %1")
		.arg(page.send(SCI_GETMARGINWIDTHN, 0))));
	placeEndline(993);
	settle(200);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == width3, "phase E: 3-digit width without wrap");
	scan.reset();
	scanFor(scan, 500);
	check(scan.flips == 0, "phase E: width stable without wrap");
	// The exact reviewed defect scenario, wrap off: caret on the fold header
	// of the first block (line 987), the viewport end steered across the
	// boundary by SCI_SETFIRSTVISIBLELINE arithmetic. Folding the block pulls
	// the endline across the boundary — the width must GROW immediately even
	// though nothing in the view moved; unfolding must shrink it back.
	page.send(SCI_GOTOLINE, 987);
	settle(150);
	const long n = page.send(SCI_LINESONSCREEN);
	page.send(SCI_SETFIRSTVISIBLELINE, 1000 - n + 3);
	settle(400);
	check(endline() == 1004 && page.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase E fold: width 4 digits at endline 1004, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	page.send(SCI_SETFIRSTVISIBLELINE, 1000 - n - 2);
	settle(400);
	check(endline() == 999 && page.send(SCI_GETMARGINWIDTHN, 0) == width3,
		qPrintable(QStringLiteral("phase E fold: width 3 digits at endline 999, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	page.send(SCI_GOTOLINE, 987);
	settle(120);
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(400);
	check(page.send(SCI_GETLINEVISIBLE, 988) == 0, "phase E fold: block hidden");
	check(endline() >= 1000 && page.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase E fold: width grows with the fold, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(400);
	check(page.send(SCI_GETLINEVISIBLE, 988) == 1, "phase E fold: block revealed again");
	check(endline() == 999 && page.send(SCI_GETMARGINWIDTHN, 0) == width3,
		qPrintable(QStringLiteral("phase E fold: width shrinks back with the unfold, width %1 endline %2")
			.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));
	// the same boundary arithmetic at 10000 in the big document
	auto &bigE = pageAt(window, 1);
	settle(250);
	if (bigE.send(SCI_GETWRAPMODE))
		command(window, IDM_VIEW_WRAP);
	settle(250);
	bigE.send(SCI_GOTOLINE, 9987);
	settle(150);
	const long bn = bigE.send(SCI_LINESONSCREEN);
	bigE.send(SCI_SETFIRSTVISIBLELINE, 10000 - bn + 3);
	settle(400);
	auto bigEndE = [&]() -> long {
		return bigE.send(SCI_DOCLINEFROMVISIBLE, bigE.send(SCI_LINESONSCREEN) + bigE.send(SCI_GETFIRSTVISIBLELINE) + 1);
	};
	check(bigEndE() == 10004 && bigE.send(SCI_GETMARGINWIDTHN, 0) == width5,
		qPrintable(QStringLiteral("phase E fold 10k: width 5 digits at endline 10004, width %1 endline %2")
			.arg(bigE.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndE())));
	bigE.send(SCI_SETFIRSTVISIBLELINE, 10000 - bn - 2);
	settle(400);
	check(bigEndE() == 9999 && bigE.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase E fold 10k: width 4 digits at endline 9999, width %1 endline %2")
			.arg(bigE.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndE())));
	bigE.send(SCI_GOTOLINE, 9987);
	settle(120);
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(400);
	check(bigEndE() >= 10000 && bigE.send(SCI_GETMARGINWIDTHN, 0) == width5,
		qPrintable(QStringLiteral("phase E fold 10k: width grows with the fold, width %1 endline %2")
			.arg(bigE.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndE())));
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(400);
	check(bigEndE() == 9999 && bigE.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase E fold 10k: width shrinks back with the unfold, width %1 endline %2")
			.arg(bigE.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndE())));
	pageAt(window, 0);
	settle(200);
	// wrap back on through the real menu command
	if (!page.send(SCI_GETWRAPMODE))
		command(window, IDM_VIEW_WRAP);
	settle(300);
	check(page.send(SCI_GETWRAPMODE) == SC_WRAP_WORD, "wrap restored");

	// Phase F — constant width and hidden numbering through the real
	// preferences dialog: constant follows the document line count regardless
	// of scrolling, hidden takes width zero; neither can feed back.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "lineNumberConstant").setChecked(true);
	});
	settle(250);
	placeEndline(1002);
	settle(200);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == width4,
		qPrintable(QStringLiteral("phase F: constant width above, width %1").arg(page.send(SCI_GETMARGINWIDTHN, 0))));
	placeEndline(993);
	settle(200);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == width4, "phase F: constant width stays below");
	scan.reset();
	scanFor(scan, 400);
	check(scan.flips == 0, "phase F: constant width never oscillates");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineNumberMargin").setChecked(false);
	});
	settle(250);
	check(page.send(SCI_GETMARGINWIDTHN, 0) == 0, "phase F: hidden numbering takes width zero");
	scan.reset();
	scanFor(scan, 400);
	check(scan.flips == 0 && page.send(SCI_GETMARGINWIDTHN, 0) == 0, "phase F: hidden numbering stable");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineNumberMargin").setChecked(true);
		control<QRadioButton>(dialog, "lineNumberDynamic").setChecked(true);
	});
	settle(300);

	// Phase G — disturbances at the critical position: zoom both ways, window
	// resize, fold/unfold. Each may legitimately recompute the width once;
	// afterwards everything must be frozen again, the text must not jump.
	placeEndline(1002);
	settle(200);
	command(window, IDM_VIEW_ZOOMIN);
	settle(350);
	command(window, IDM_VIEW_ZOOMOUT);
	settle(350);
	scan.reset();
	scanFor(scan, 600);
	check(scan.flips == 0, qPrintable(QStringLiteral("phase G: width oscillating after zoom: %1 flips").arg(scan.flips)));
	const QSize before = window.size();
	window.resize(before.width() + 36, before.height());
	settle(350);
	window.resize(before.width(), before.height());
	settle(350);
	scan.reset();
	scanFor(scan, 600);
	check(scan.flips == 0, qPrintable(QStringLiteral("phase G: width oscillating after resize: %1 flips").arg(scan.flips)));
	// fold/unfold the block under the caret through the real menu command
	page.send(SCI_GOTOLINE, 1007);
	settle(120);
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(300);
	check(page.send(SCI_GETLINEVISIBLE, 1008) == 1, "unfold reveals the blob line");
	command(window, IDM_VIEW_FOLD_CURRENT); // refold
	settle(300);
	check(page.send(SCI_GETLINEVISIBLE, 1008) == 0, "refold hides the blob line again");
	placeEndline(1002);
	scan.reset();
	scanFor(scan, 700);
	check(scan.flips == 0, qPrintable(QStringLiteral("phase G: width oscillating after fold/unfold: %1 flips").arg(scan.flips)));
	check(scan.drift <= 3, "phase G: top line steady after fold/unfold");
	check(widthSuffices(), qPrintable(QStringLiteral("phase G: width sufficient after fold/unfold, width %1 endline %2")
		.arg(page.send(SCI_GETMARGINWIDTHN, 0)).arg(endline())));

	// Phase G2 — rewrap-noise immunity at zoom 2, the reviewed oscillation:
	// the blob line is UNFOLDED, so giant lines sit inside and above the
	// viewport and every width change rewraps megabytes of text — the visual
	// row of the viewport top shakes back and forth with the width itself
	// (measured on the user fixture: firstVisible 40602/40603 alternating
	// with the width 32/40 after the wheel stopped). That shake is not
	// navigation and must not re-arm anything: the strict windows must be
	// frozen, convergence bounded to a few direct transitions.
	page.send(SCI_GOTOLINE, 1007);
	settle(120);
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(350);
	check(page.send(SCI_GETLINEVISIBLE, 1008) == 1, "phase G2: blob line unfolded above the viewport");
	command(window, IDM_VIEW_ZOOMIN);
	settle(250);
	command(window, IDM_VIEW_ZOOMIN);
	settle(400);
	check(page.send(SCI_GETZOOM) == 2, qPrintable(QStringLiteral("phase G2: zoom 2, got %1").arg(page.send(SCI_GETZOOM))));
	for (long target : {999L, 1002L})
	{
		scan.reset();
		long at = -1;
		for (int tries = 0; tries < 6; ++tries)
		{
			page.send(SCI_SETFIRSTVISIBLELINE, page.send(SCI_VISIBLEFROMDOCLINE, target) - page.send(SCI_LINESONSCREEN));
			settleScan(scan, 300);
			at = endline();
			if (qAbs(at - target) <= 1)
				break;
		}
		check(qAbs(at - target) <= 1, qPrintable(QStringLiteral("phase G2: position %1 converged at zoom 2, endline %2").arg(target).arg(at)));
		settleScan(scan, 700);
		check(scan.flips <= 3, qPrintable(QStringLiteral("phase G2: direct transitions at zoom 2 endline %1: %2 flips, widths %3")
			.arg(at).arg(scan.flips).arg(scan.widthList())));
		scan.reset();
		scanFor(scan, 900);
		check(scan.flips == 0, qPrintable(QStringLiteral("phase G2: width frozen at zoom 2 endline %1: %2 flips, widths %3")
			.arg(at).arg(scan.flips).arg(scan.widthList())));
		check(widthSuffices(), qPrintable(QStringLiteral("phase G2: width sufficient at zoom 2 endline %1, width %2")
			.arg(at).arg(page.send(SCI_GETMARGINWIDTHN, 0))));
	}
	// the exact reviewed repro: real wheel steps with zoom 2 and unfolded
	// giants, then silence — not a single flip after the wheel stops
	placeEndline(1001);
	settle(200);
	for (int i = 0; i < 4; ++i)
	{
		QWheelEvent wheel2(viewport->rect().center(), viewport->mapToGlobal(viewport->rect().center()),
			QPoint(0, 0), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(viewport, &wheel2);
		settle(110);
	}
	settle(400);
	scan.reset();
	scanFor(scan, 1200);
	check(scan.flips == 0, qPrintable(QStringLiteral("phase G2: width oscillating after the wheel stopped at zoom 2: %1 flips, widths %2")
		.arg(scan.flips).arg(scan.widthList())));
	check(widthSuffices(), "phase G2: width sufficient after the wheel stop at zoom 2");
	// the same noise immunity at the 10000 boundary of the big document —
	// reusing the phase-D view handle, scan object and endline helper
	pageAt(window, 1);
	settle(300);
	if (!big.send(SCI_GETWRAPMODE))
		command(window, IDM_VIEW_WRAP);
	settle(300);
	command(window, IDM_VIEW_ZOOMIN);
	settle(250);
	command(window, IDM_VIEW_ZOOMIN);
	settle(400);
	long bigAtG2 = -1;
	bigScan.reset();
	for (int tries = 0; tries < 6; ++tries)
	{
		big.send(SCI_SETFIRSTVISIBLELINE, big.send(SCI_VISIBLEFROMDOCLINE, 10002) - big.send(SCI_LINESONSCREEN));
		settleScan(bigScan, 300);
		bigAtG2 = bigEndline();
		if (qAbs(bigAtG2 - 10002) <= 1)
			break;
	}
	check(qAbs(bigAtG2 - 10002) <= 1, qPrintable(QStringLiteral("phase G2: big position converged at zoom 2, endline %1").arg(bigAtG2)));
	settleScan(bigScan, 700);
	check(bigScan.flips <= 3, qPrintable(QStringLiteral("phase G2: direct transitions at 10000 zoom 2: %1 flips, widths %2")
		.arg(bigScan.flips).arg(bigScan.widthList())));
	bigScan.reset();
	scanFor(bigScan, 900);
	check(bigScan.flips == 0, qPrintable(QStringLiteral("phase G2: width frozen at 10000 zoom 2: %1 flips, widths %2")
		.arg(bigScan.flips).arg(bigScan.widthList())));
	{
		const int bigNeeded = qMax(3, digitsOf(bigEndline()));
		check(big.send(SCI_GETMARGINWIDTHN, 0) >= 8 + bigNeeded * digitPx,
			qPrintable(QStringLiteral("phase G2: big width sufficient at 10000 zoom 2, width %1 endline %2")
				.arg(big.send(SCI_GETMARGINWIDTHN, 0)).arg(bigEndline())));
	}
	// restore everything the preservation phase compares: zoom 0 in both
	// documents, the blob refolded, the caret back at the fold header
	command(window, IDM_VIEW_ZOOMOUT);
	settle(200);
	command(window, IDM_VIEW_ZOOMOUT);
	settle(250);
	pageAt(window, 0);
	settle(250);
	command(window, IDM_VIEW_ZOOMOUT);
	settle(200);
	command(window, IDM_VIEW_ZOOMOUT);
	settle(250);
	check(page.send(SCI_GETZOOM) == 0, qPrintable(QStringLiteral("phase G2: zoom restored, got %1").arg(page.send(SCI_GETZOOM))));
	page.send(SCI_GOTOLINE, 1007);
	settle(120);
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(300);
	check(page.send(SCI_GETLINEVISIBLE, 1008) == 0, "phase G2: blob line refolded for the preservation phase");

	// Phase H — preservation: caret, selection, bytes, dirty flag and the
	// hidden-line set survived every phase; undo then restores exact bytes.
	check(page.send(SCI_GETMODIFY) == modified0, "document dirty state preserved");
	check(documentBytes(page) == bytes0, "document bytes preserved");
	long hidden = 0;
	for (long line = 0; line < page.send(SCI_GETLINECOUNT); ++line)
		hidden += page.send(SCI_GETLINEVISIBLE, line) == 0 ? 1 : 0;
	check(hidden == foldCount0, qPrintable(QStringLiteral("fold state preserved: %1 vs %2 hidden").arg(hidden).arg(foldCount0)));
	check(page.send(SCI_GETCURRENTPOS) == caret0 && page.send(SCI_GETANCHOR) == anchor0,
		qPrintable(QStringLiteral("caret/selection preserved: %1/%2 vs %3/%4")
			.arg(page.send(SCI_GETCURRENTPOS)).arg(page.send(SCI_GETANCHOR)).arg(caret0).arg(anchor0)));
	// undo integrity: a real typing step and its undo through the real keys
	page.send(SCI_DOCUMENTEND);
	QTest::keyClick(&page, Qt::Key_X);
	settle(150);
	check(page.send(SCI_GETMODIFY), "typing modifies");
	QTest::keyClick(&page, Qt::Key_Z, Qt::ControlModifier);
	settle(150);
	check(documentBytes(page) == bytes0, "undo restores exact bytes after the scroll phases");

	std::puts("PASS margins flicker: width, top line and painting stable after wheel stop");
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
	else if (stage == "ch-multidoc") stageChangeMultiDoc(window);
	else if (stage == "ch-startdisabled") stageChangeStartDisabled(window);
	else if (stage == "ch-startdisabled-verify") stageChangeStartDisabledVerify(window);
	else if (stage == "edge-boundary") stageEdgeBoundary(window);
	else if (stage == "distraction-live") stageDistractionLive(window);
	else if (stage == "border-pixels") stageBorderPixels(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "flicker") stageFlicker(window);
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
