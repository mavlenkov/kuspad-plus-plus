// Live checks of Preferences > Editing 1: exact EN/RU captions, factory
// defaults, gating and persistence; the observable Scintilla effects of the
// caret width/style and blink rate, current line indicator modes and frame
// width, line wrap indent methods, smooth font, virtual space, scrolling
// beyond the last line, drag-and-drop, selection foreground, Copy/Cut line
// without selection, toggleable folding, right-click keeping the selection
// and word wrap by default — through the real preferences dialog, clones in
// both views and a restart.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"
#include "../editing-preferences.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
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
		qFatal("Editing1: %s", what);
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
	qFatal("Editing1: missing menu command %d", id);
}

QAction *item(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return entry;
	return nullptr;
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

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Правка 1") : QStringLiteral("Editing 1");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, qPrintable(QStringLiteral("Editing 1 category present once, title '%1'").arg(title)));
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
	settle(150);
}

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		check(control<QRadioButton>(dialog, "currentLineNone").text() == (russian ? QStringLiteral("Нет") : QStringLiteral("None")), "exact 6652");
		check(control<QRadioButton>(dialog, "currentLineHilite").text() == (russian ? QStringLiteral("Выделение Фона") : QStringLiteral("Highlight Background")), "exact 6653");
		check(control<QRadioButton>(dialog, "currentLineFrame").text() == (russian ? QStringLiteral("Рамка") : QStringLiteral("Frame")), "exact 6654");
		bool clmGroup = false, caretGroup = false, wrapGroup = false;
		for (auto *group : dialog.findChildren<QGroupBox *>())
		{
			if (group->title() == (russian ? QStringLiteral("Индикация Текущей Строки") : QStringLiteral("Current Line Indicator")))
				clmGroup = true;
			if (group->title() == (russian ? QStringLiteral("Текстовый  Курсор") : QStringLiteral("Caret Settings")))
				caretGroup = true;
			if (group->title() == (russian ? QStringLiteral("Стиль Переноса Строк") : QStringLiteral("Line Wrap")))
				wrapGroup = true;
		}
		check(clmGroup && caretGroup && wrapGroup, "exact group captions 6651/6216/6227");
		check(control<QLabel>(dialog, "frameWidthStatic").text() == (russian ? QStringLiteral("Ширина:") : QStringLiteral("Width:")), "exact 6655");
		check(control<QLabel>(dialog, "caretWidthStatic").text() == (russian ? QStringLiteral("Ширина") : QStringLiteral("Width:")), "exact 6217");
		check(control<QLabel>(dialog, "blinkRateStatic").text() == (russian ? QStringLiteral("Частота мерц. :") : QStringLiteral("Blink rate:")), "exact 6219");
		check(control<QLabel>(dialog, "blinkRateFast").text() == (russian ? QStringLiteral("Ч") : QStringLiteral("F")), "exact 6221");
		check(control<QLabel>(dialog, "blinkRateSlow").text() == (russian ? QStringLiteral("Р") : QStringLiteral("S")), "exact 6222");
		auto &combo = control<QComboBox>(dialog, "caretWidthCombo");
		check(combo.count() == 6 && combo.itemText(0) == QStringLiteral("0") && combo.itemText(3) == QStringLiteral("3")
			&& combo.itemText(4) == QStringLiteral("Block") && combo.itemText(5) == QStringLiteral("Block After"), "caret width combo items");
		check(control<QRadioButton>(dialog, "lineWrapDefault").text() == (russian ? QStringLiteral("Стандартный") : QStringLiteral("Default")), "exact 6228");
		check(control<QRadioButton>(dialog, "lineWrapAligned").text() == (russian ? QStringLiteral("Выровненный") : QStringLiteral("Aligned")), "exact 6229");
		check(control<QRadioButton>(dialog, "lineWrapIndent").text() == (russian ? QStringLiteral("С отступом") : QStringLiteral("Indent")), "exact 6230");
		const auto exact = [&](const char *name, const QString &en, const QString &ru) {
			const QString text = control<QCheckBox>(dialog, name).text();
			check(text == (russian && !ru.isEmpty() ? ru : en), qPrintable(QStringLiteral("exact caption %1: %2").arg(name).arg(text)));
		};
		exact("smoothFont", QStringLiteral("Enable smooth font"), QStringLiteral("Сглаживание шрифтов"));
		exact("virtualSpace", QStringLiteral("Enable virtual space"), QStringLiteral("Разрешить 'Виртуальный Пробел'"));
		exact("foldingToggle", QStringLiteral("Make current level folding/unfolding commands toggleable"), QStringLiteral("Сделать команды 'Свернуть/Развернуть текущий блок' переключаемыми"));
		exact("rightClickKeepsSelection", QStringLiteral("Keep selection when right-click outside of selection"), QStringLiteral("Сохранять выделение текста при правом щелчке за его пределами"));
		exact("lineCopyCutWithoutSelection", QStringLiteral("Enable Copy/Cut Line without selection"), QStringLiteral("Возможность Копировать/Вырезать Строку без её выделения"));
		exact("selectedTextSingleColor", QStringLiteral("Apply custom color to selected text foreground"), QStringLiteral("Применить пользоват. цвет к переднему плану выбранного текста"));
		exact("scrollBeyondLastLine", QStringLiteral("Enable scrolling beyond last line"), QStringLiteral("Прокрутка за пределы последней строки документа"));
		exact("disableAdvancedScrolling", QStringLiteral("Disable advanced scrolling feature due to touchpad issue"), QStringLiteral("Отключить расширенные функции прокрутки при проблеме с Тачпадом"));
		exact("disableSelectedTextDragDrop", QStringLiteral("Disable selected text drag-and-drop"), QStringLiteral("Отключить перетаскивание выделенного текста"));
		// b8038606a: nativeLang caught up — 6280 now comes from the upstream
		// russian.xml itself ("Включить"), the port supplement is retired.
		exact("wordWrapByDefault", QStringLiteral("Enable word wrap by default for each document"), QStringLiteral("Включить перенос слов по умолчанию для каждого документа"));
		// Factory ScintillaViewParams/NppGUI values.
		check(combo.currentIndex() == 1, "factory caret width 1");
		check(control<QSlider>(dialog, "caretBlinkRateSlider").value() == 600, "factory blink rate 600");
		check(control<QRadioButton>(dialog, "currentLineHilite").isChecked(), "factory line hilite mode");
		check(!control<QSlider>(dialog, "frameWidthSlider").isEnabled(), "frame slider gated outside Frame mode");
		check(control<QLabel>(dialog, "frameWidthDisplay").text() == QStringLiteral("1"), "factory frame width 1");
		check(control<QRadioButton>(dialog, "lineWrapAligned").isChecked(), "factory wrap aligned");
		check(!control<QCheckBox>(dialog, "smoothFont").isChecked(), "factory smooth font off");
		check(!control<QCheckBox>(dialog, "virtualSpace").isChecked(), "factory virtual space off");
		check(!control<QCheckBox>(dialog, "foldingToggle").isChecked(), "factory fold toggle off");
		check(!control<QCheckBox>(dialog, "rightClickKeepsSelection").isChecked(), "factory right-click keeps off");
		check(control<QCheckBox>(dialog, "lineCopyCutWithoutSelection").isChecked(), "factory line copy/cut on");
		check(!control<QCheckBox>(dialog, "selectedTextSingleColor").isChecked(), "factory selected color off");
		check(control<QCheckBox>(dialog, "scrollBeyondLastLine").isChecked(), "factory scroll beyond on");
		check(!control<QCheckBox>(dialog, "disableAdvancedScrolling").isChecked(), "factory advanced scrolling on");
		check(!control<QCheckBox>(dialog, "disableSelectedTextDragDrop").isChecked(), "factory drag/drop enabled");
		check(!control<QCheckBox>(dialog, "wordWrapByDefault").isChecked(), "factory wrap by default off");
		// Gating of the original: the frame-width row is live in Frame mode only.
		control<QRadioButton>(dialog, "currentLineFrame").setChecked(true);
		QApplication::processEvents();
		check(control<QSlider>(dialog, "frameWidthSlider").isEnabled(), "frame slider enabled in Frame mode");
		control<QRadioButton>(dialog, "currentLineHilite").setChecked(true);
		QApplication::processEvents();
		check(!control<QSlider>(dialog, "frameWidthSlider").isEnabled(), "frame slider gated back");
	});
	std::puts("PASS editing1 page composition, captions, defaults and gating");
}

void stageDefaults(QMainWindow &window)
{
	// Untouched factory profile: the observable states match the original defaults.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETCARETWIDTH) == 1 && page.send(SCI_GETCARETSTYLE) == CARETSTYLE_LINE, "default caret line width 1");
	check(page.send(SCI_GETCARETPERIOD) == 600, "default blink period 600");
	check(page.send(SCI_GETCARETLINEFRAME) == 0, "default no frame");
	check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) != 0, "default caret line colour set");
	check(page.send(SCI_GETWRAPINDENTMODE) == SC_WRAPINDENT_SAME, "default wrap indent aligned");
	check(page.send(SCI_GETENDATLASTLINE) == 0, "default scroll beyond last line enabled");
	check(page.send(SCI_GETFONTQUALITY) == SC_EFF_QUALITY_DEFAULT, "default font quality");
	check(page.send(SCI_GETVIRTUALSPACEOPTIONS) == SCVS_RECTANGULARSELECTION, "default rectangular-only virtual space");
	check(page.send(SCI_GETDRAGDROPENABLED) != 0, "default drag/drop enabled");
	std::puts("PASS factory observable Scintilla state matches the original defaults");
}

void stageLive(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	preferences(window, [&](QWidget &dialog) {
		// Caret width Block After applies to the open editor immediately.
		control<QComboBox>(dialog, "caretWidthCombo").setCurrentIndex(5);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETSTYLE) == (CARETSTYLE_BLOCK | CARETSTYLE_BLOCK_AFTER), "live block-after caret style");
		check(page.send(SCI_GETCARETWIDTH) == 1, "block caret keeps width 1");
		control<QComboBox>(dialog, "caretWidthCombo").setCurrentIndex(3);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETSTYLE) == CARETSTYLE_LINE && page.send(SCI_GETCARETWIDTH) == 3, "live caret width 3");
		Store store;
		check(store.value(NppEditing::caretWidthKey).toInt() == 3, "caret width persisted live");
		// The slowest blink slider end stores 0 — the steady caret.
		control<QSlider>(dialog, "caretBlinkRateSlider").setValue(2500);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETPERIOD) == 0, "slowest end is the steady caret");
		check(store.value(NppEditing::caretBlinkRateKey).toInt() == 0, "zero blink persisted");
		control<QSlider>(dialog, "caretBlinkRateSlider").setValue(120);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETPERIOD) == 120, "blink rate applied live");
		// Frame mode with the width slider.
		control<QRadioButton>(dialog, "currentLineFrame").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETLINEFRAME) == 1, "frame mode applies width 1");
		control<QSlider>(dialog, "frameWidthSlider").setValue(4);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETLINEFRAME) == 4, "frame width slider live");
		check(control<QLabel>(dialog, "frameWidthDisplay").text() == QStringLiteral("4"), "frame width display follows");
		control<QRadioButton>(dialog, "currentLineNone").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETCARETLINEFRAME) == 0, "none mode drops the frame");
		control<QRadioButton>(dialog, "currentLineHilite").setChecked(true);
		QApplication::processEvents();
		// Line wrap methods.
		control<QRadioButton>(dialog, "lineWrapIndent").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETWRAPINDENTMODE) == SC_WRAPINDENT_INDENT, "wrap indent mode live");
		control<QRadioButton>(dialog, "lineWrapDefault").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETWRAPINDENTMODE) == SC_WRAPINDENT_FIXED, "wrap default mode live");
		control<QRadioButton>(dialog, "lineWrapAligned").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETWRAPINDENTMODE) == SC_WRAPINDENT_SAME, "wrap aligned mode live");
		// The checkboxes with direct Scintilla effects.
		control<QCheckBox>(dialog, "smoothFont").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETFONTQUALITY) == SC_EFF_QUALITY_LCD_OPTIMIZED, "smooth font live");
		control<QCheckBox>(dialog, "virtualSpace").setChecked(true);
		QApplication::processEvents();
		check((page.send(SCI_GETVIRTUALSPACEOPTIONS) & (SCVS_RECTANGULARSELECTION | SCVS_USERACCESSIBLE | SCVS_NOWRAPLINESTART)) ==
			(SCVS_RECTANGULARSELECTION | SCVS_USERACCESSIBLE | SCVS_NOWRAPLINESTART), "virtual space flags live");
		control<QCheckBox>(dialog, "scrollBeyondLastLine").setChecked(false);
		QApplication::processEvents();
		check(page.send(SCI_GETENDATLASTLINE) != 0, "scroll-beyond off ends at last line");
		control<QCheckBox>(dialog, "disableSelectedTextDragDrop").setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_GETDRAGDROPENABLED) == 0, "drag/drop disabled live");
	});
	// Closing the dialog keeps the state; reopening shows the persisted values.
	preferences(window, [&](QWidget &dialog) {
		check(control<QComboBox>(dialog, "caretWidthCombo").currentIndex() == 3, "reopened caret width persisted");
		check(control<QSlider>(dialog, "caretBlinkRateSlider").value() == 120, "reopened blink persisted");
		check(control<QSlider>(dialog, "frameWidthSlider").value() == 4, "reopened frame width persisted");
		check(control<QCheckBox>(dialog, "smoothFont").isChecked(), "reopened smooth font persisted");
	});
	std::puts("PASS live application of caret, blink, frame, wrap method and checkbox states");
}

void stageCloneLive(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(400);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->currentWidget(), "clone view exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	preferences(window, [&](QWidget &dialog) {
		control<QComboBox>(dialog, "caretWidthCombo").setCurrentIndex(4);
		QApplication::processEvents();
	});
	check(page.send(SCI_GETCARETSTYLE) == CARETSTYLE_BLOCK && clone.send(SCI_GETCARETSTYLE) == CARETSTYLE_BLOCK,
		"live caret style reaches the clone in the second view");
	check(clone.send(SCI_GETCARETPERIOD) == page.send(SCI_GETCARETPERIOD), "clone shares the blink rate");
	std::puts("PASS clone views share the live editing state");
}


// Stage-131 — the exact owner reproducer of the lost setting. A real click
// on the lineCopyCutWithoutSelection checkbox, accept() in the very same
// stack, and the byte check of the ini the instant the Preferences trigger
// returns — no event processing anywhere between the change, the close and
// the check. Upstream writes config.xml when the dialog closes (75008a8cb,
// both the Close button and IDCANCEL); the port applies live, so the single
// sync at the exec boundary must already have flushed the mutation. Anything
// less means a process dying right here — the owner's std::_Exit(0) — loses
// the accepted edit.
void stageClosePersist(QMainWindow &window)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Правка 1") : QStringLiteral("Editing 1");
	QTimer::singleShot(0, [title] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Editing 1 category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		auto &box = control<QCheckBox>(*dialog, "lineCopyCutWithoutSelection");
		check(box.isChecked(), "factory line copy/cut without selection is enabled");
		box.click();
		check(!box.isChecked(), "real click did not toggle the checkbox");
		dialog->accept();
	});
	// Trigger the command directly: the helper's trailing processEvents would
	// already be one queue pumping too many for this proof.
	QAction *action = nullptr;
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == IDM_SETTING_PREFERENCE && qobject_cast<QMenu *>(entry->parent()))
		{
			action = entry;
			break;
		}
	check(action, "preferences action missing");
	action->trigger();
	// No processEvents, no settle: the bytes must be on the disk NOW. The raw
	// XDG path is read directly because merely constructing a QSettings
	// instance for the same ini flushes the shared pending writes and would
	// mask the very defect under test.
	QFile ini(QString::fromUtf8(qgetenv("XDG_CONFIG_HOME")) + QStringLiteral("/kuspad-plus-plus/kuspad-plus-plus.ini"));
	check(ini.open(QIODevice::ReadOnly), "ini unreadable at close");
	const QByteArray bytes = ini.readAll();
	check(bytes.contains("lineCopyCutWithoutSelection=false"),
		qPrintable(QStringLiteral("accepted edit not on the disk at dialog close: ") + QString::fromUtf8(bytes.left(400))));
	std::puts("PASS close-persist: accepted checkbox on the disk the instant Preferences returns, zero queue pumping");
}

// The Escape path of the same boundary: the original saves the settings on
// IDCANCEL exactly like on the Close button because the edits already applied
// live — nothing is rolled back, so the flush must happen just the same.
void stageClosePersistEsc(QMainWindow &window)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Правка 1") : QStringLiteral("Editing 1");
	QTimer::singleShot(0, [title] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Editing 1 category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		auto &box = control<QCheckBox>(*dialog, "lineCopyCutWithoutSelection");
		check(box.isChecked(), "factory line copy/cut without selection is enabled");
		box.click();
		check(!box.isChecked(), "real click did not toggle the checkbox");
		QTest::keyClick(dialog, Qt::Key_Escape);
	});
	QAction *action = nullptr;
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == IDM_SETTING_PREFERENCE && qobject_cast<QMenu *>(entry->parent()))
		{
			action = entry;
			break;
		}
	check(action, "preferences action missing");
	action->trigger();
	QFile ini(QString::fromUtf8(qgetenv("XDG_CONFIG_HOME")) + QStringLiteral("/kuspad-plus-plus/kuspad-plus-plus.ini"));
	check(ini.open(QIODevice::ReadOnly), "ini unreadable at close");
	const QByteArray bytes = ini.readAll();
	check(bytes.contains("lineCopyCutWithoutSelection=false"), "Escape-close lost the accepted edit");
	std::puts("PASS close-persist-esc: Escape close flushes the live-applied edit like IDCANCEL of the original");
}

// The restart half of the owner reproducer: a fresh process on the same
// profile must read the persisted false — the reopened dialog shows the
// checkbox cleared, not the factory true.
void stageClosePersistVerify(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
		check(!control<QCheckBox>(dialog, "lineCopyCutWithoutSelection").isChecked(),
			"restart read back true instead of the persisted false");
	});
	std::puts("PASS close-persist-verify: restart reads the persisted false");
}

void stageCopyCut(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	QApplication::clipboard()->clear();
	command(window, IDM_EDIT_COPY);
	settle(150);
	check(!QApplication::clipboard()->text().isEmpty(), "line copy without selection fills the clipboard");
	const QString copied = QApplication::clipboard()->text();
	auto &page2 = pageAt(window, 0);
	(void)page2;
	// Disabling the preference live: copy without selection is a no-op and the
	// menu commands follow the selection like the original enableCommand.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineCopyCutWithoutSelection").setChecked(false);
		QApplication::processEvents();
	});
	page.send(SCI_SETEMPTYSELECTION, 0);
	QApplication::processEvents();
	settle(200);
	auto *copyItem = item(window, IDM_EDIT_COPY);
	auto *cutItem = item(window, IDM_EDIT_CUT);
	check(copyItem && cutItem, "copy/cut menu items exist");
	check(!copyItem->isEnabled() && !cutItem->isEnabled(), "menu copy/cut disabled without selection when the feature is off");
	QApplication::clipboard()->clear();
	page.send(SCI_COPY);
	QApplication::clipboard()->clear();
	command(window, IDM_EDIT_COPY);
	settle(150);
	check(QApplication::clipboard()->text().isEmpty(), "disabled feature copies nothing without selection");
	// Re-selecting re-enables, re-enabling the preference restores line copy.
	page.send(SCI_SETSEL, 0, 3);
	QApplication::processEvents();
	settle(200);
	check(copyItem->isEnabled() && cutItem->isEnabled(), "selection re-enables copy/cut");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineCopyCutWithoutSelection").setChecked(true);
		QApplication::processEvents();
	});
	page.send(SCI_SETEMPTYSELECTION, 0);
	QApplication::processEvents();
	settle(200);
	check(copyItem->isEnabled() && cutItem->isEnabled(), "feature-on copy/cut enabled without selection");
	command(window, IDM_EDIT_COPY);
	settle(150);
	check(QApplication::clipboard()->text() == copied, "line copy works again");
	std::puts("PASS Copy/Cut line without selection: behavior, menu gating and live toggle");
}

void stageFoldToggle(QMainWindow &window)
{
	// The fixture is a small cpp with braces: the caret inside a block.
	auto &page = pageAt(window, 0);
	settle(300);
	// Find the first fold header the lexer produced and park the caret inside
	// that block, since FOLD_CURRENT/UNFOLD_CURRENT work off the caret.
	sptr_t header = -1;
	for (sptr_t line = 0; line < page.send(SCI_GETLINECOUNT); ++line)
		if (page.send(SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG)
		{
			header = line;
			break;
		}
	check(header >= 0, "fixture has a foldable block");
	const auto inner = page.send(SCI_POSITIONFROMLINE, header + 1);
	page.send(SCI_GOTOPOS, inner);
	settle(150);
	// Without the preference, UNFOLD of an expanded block changes nothing.
	check(page.send(SCI_GETFOLDEXPANDED, header), "block starts expanded");
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(150);
	check(page.send(SCI_GETFOLDEXPANDED, header), "unfold of expanded is a no-op without the preference");
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(150);
	check(!page.send(SCI_GETFOLDEXPANDED, header), "fold collapses");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "foldingToggle").setChecked(true);
		QApplication::processEvents();
	});
	// Toggleable: the same command now expands, and collapses again.
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(150);
	check(page.send(SCI_GETFOLDEXPANDED, header) != 0, "toggleable fold expands the collapsed block");
	command(window, IDM_VIEW_FOLD_CURRENT);
	settle(150);
	check(!page.send(SCI_GETFOLDEXPANDED, header), "toggleable fold collapses again");
	command(window, IDM_VIEW_UNFOLD_CURRENT);
	settle(150);
	check(page.send(SCI_GETFOLDEXPANDED, header) != 0, "unfold toggles too");
	std::puts("PASS toggleable current-level folding commands");
}

void stageRightClick(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_SETSEL, 0, 8);
	QApplication::processEvents();
	settle(150);
	const auto scalePoint = [&](sptr_t pos) {
		const int x = page.send(SCI_POINTXFROMPOSITION, 0, pos);
		const int y = page.send(SCI_POINTYFROMPOSITION, 0, pos) + 4;
		return QPoint(x, y);
	};
	// Default behavior: a right-click in the editing area moves the caret and
	// drops the selection (the press reaches Scintilla).
	const auto clickRight = [&](const QPoint &point) {
		QMouseEvent press(QEvent::MouseButtonPress, point, page.viewport()->mapToGlobal(point), Qt::RightButton, Qt::RightButton, Qt::NoModifier);
		QApplication::sendEvent(page.viewport(), &press);
		QApplication::processEvents();
	};
	clickRight(scalePoint(40));
	settle(150);
	if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
		menu->hide();
	check(page.send(SCI_GETSELECTIONEMPTY) != 0, "default right-click drops the selection");
	// With the preference the press never reaches Scintilla: the selection survives.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "rightClickKeepsSelection").setChecked(true);
		QApplication::processEvents();
	});
	page.send(SCI_SETSEL, 0, 8);
	QApplication::processEvents();
	settle(150);
	clickRight(scalePoint(40));
	settle(150);
	if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
		menu->hide();
	check(page.send(SCI_GETSELECTIONEMPTY) == 0, "right-click keeps the selection when enabled");
	check(page.send(SCI_GETSELECTIONSTART) == 0 && page.send(SCI_GETSELECTIONEND) == 8, "exact selection range preserved");
	std::puts("PASS keep selection when right-click outside of selection");
}

void stageCloneNone(QMainWindow &window)
{
	// Exact acceptance of the stage: Editing 1 > currentLineNone + Block After
	// + blink 300, then a clone must keep the element unset and colourless.
	auto &page = pageAt(window, 0);
	page.send(SCI_APPENDTEXT, 4, reinterpret_cast<sptr_t>("undo"));
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "currentLineNone").setChecked(true);
		QApplication::processEvents();
		control<QComboBox>(dialog, "caretWidthCombo").setCurrentIndex(5);
		QApplication::processEvents();
		control<QSlider>(dialog, "caretBlinkRateSlider").setValue(300);
		QApplication::processEvents();
	});
	check(page.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) == 0, "original element unset in None mode");
	check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) == 0, "original element colourless in None mode");
	check(page.send(SCI_GETCARETSTYLE) == (CARETSTYLE_BLOCK | CARETSTYLE_BLOCK_AFTER), "block-after caret on the original");
	check(page.send(SCI_GETCARETPERIOD) == 300, "blink 300 on the original");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(300);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->currentWidget(), "clone view exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(clone.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) == 0, "clone keeps the element unset in None mode");
	check(clone.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) == 0, "clone keeps the element colourless");
	check(clone.send(SCI_GETCARETSTYLE) == (CARETSTYLE_BLOCK | CARETSTYLE_BLOCK_AFTER), "clone caret style correct");
	check(clone.send(SCI_GETCARETPERIOD) == 300, "clone blink rate correct");
	check(clone.send(SCI_GETCARETLINEFRAME) == 0, "clone has no frame in None mode");
	check(clone.send(SCI_CANUNDO) != 0, "undo survives the clone");
	check(clone.send(SCI_GETLENGTH) == page.send(SCI_GETLENGTH), "text length shared");
	// Frame mode is unaffected: width survives the clone too.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "currentLineFrame").setChecked(true);
		QApplication::processEvents();
		control<QSlider>(dialog, "frameWidthSlider").setValue(5);
		QApplication::processEvents();
	});
	check(clone.send(SCI_GETCARETLINEFRAME) == 5, "frame width 5 reaches the existing clone");
	// Back to None: the clone drops the colour again live.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "currentLineNone").setChecked(true);
		QApplication::processEvents();
	});
	check(clone.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) == 0, "clone drops the colour live when None returns");
	check(clone.send(SCI_GETCARETLINEFRAME) == 0, "frame dropped in None mode");
	std::puts("PASS clone keeps current-line None: element unset and colourless, undo intact");
}

void stageLanguageNone(QMainWindow &window)
{
	// The fixture ini seeds None mode before the restart; switching the
	// document language runs the theme pass, which must not resurrect colour.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) == 0, "seeded None survives startup");
	check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) == 0, "seeded None colourless at startup");
	command(window, IDM_LANG_CPP);
	settle(300);
	check(page.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) == 0, "language switch keeps the element unset");
	check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) == 0, "language switch keeps the element colourless");
	check(page.send(SCI_GETCARETLINEFRAME) == 0, "no frame after the language switch");
	// A seeded frame width survives the theme pass as well.
	std::puts("PASS language/theme pass preserves current-line None");
}

void stageLanguageFrame(QMainWindow &window)
{
	// Seeded frame mode width 5: the theme pass rewrites the frame correctly.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETCARETLINEFRAME) == 5, "seeded frame width at startup");
	command(window, IDM_LANG_CPP);
	settle(300);
	check(page.send(SCI_GETCARETLINEFRAME) == 5, "frame width survives the language switch");
	check(page.send(SCI_GETELEMENTISSET, SC_ELEMENT_CARET_LINE_BACK) != 0, "frame mode keeps the theme element set");
	std::puts("PASS language/theme pass preserves the frame width");
}

void stageCutRace(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	// Feature disabled: with an empty selection Cut/Copy are menu-disabled.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "lineCopyCutWithoutSelection").setChecked(false);
		QApplication::processEvents();
	});
	page.setFocus();
	QApplication::processEvents();
	page.send(SCI_SETEMPTYSELECTION, 0);
	QApplication::processEvents();
	settle(100);
	// Mouse-select the first three characters and press Ctrl+X immediately,
	// before the idle-queued updateUI has had any chance to flip the menu.
	const auto pointAt = [&](sptr_t pos) {
		const int x = page.send(SCI_POINTXFROMPOSITION, 0, pos);
		const int y = page.send(SCI_POINTYFROMPOSITION, 0, pos) + 4;
		return QPoint(x, y);
	};
	QTest::mousePress(page.viewport(), Qt::LeftButton, Qt::NoModifier, pointAt(0), 0);
	QTest::mouseMove(page.viewport(), pointAt(3), 0);
	QTest::mouseRelease(page.viewport(), Qt::LeftButton, Qt::NoModifier, pointAt(3), 0);
	check(page.send(SCI_GETSELECTIONEMPTY) == 0, "mouse selection of three characters");
	// No settle() here — this is the whole point of the regression: the menu
	// state still lags in the idle queue when the keypress arrives.
	QTest::keyClick(&page, Qt::Key_X, Qt::ControlModifier, 0);
	QApplication::processEvents();
	check(QApplication::clipboard()->text() == QStringLiteral("alp"), qPrintable("immediate Ctrl+X cuts the selection, got '" + QApplication::clipboard()->text() + "'"));
	check(QString::fromUtf8(QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, 5)), 5)).startsWith(QStringLiteral("ha")), "document lost exactly the selected bytes");
	// Ctrl+C immediately after a fresh selection must not be lost either.
	page.send(SCI_SETSEL, 0, 3);
	QTest::keyClick(&page, Qt::Key_C, Qt::ControlModifier, 0);
	QApplication::processEvents();
	check(QApplication::clipboard()->text().startsWith(QStringLiteral("ha")), "immediate Ctrl+C copies the selection");
	// And the menu-disabled path stays honest: with an empty selection and
	// the feature off, Ctrl+X still changes nothing.
	page.send(SCI_SETEMPTYSELECTION, 0);
	QApplication::processEvents();
	settle(400);
	const auto lengthBefore = page.send(SCI_GETLENGTH);
	QTest::keyClick(&page, Qt::Key_X, Qt::ControlModifier, 0);
	QApplication::processEvents();
	check(page.send(SCI_GETLENGTH) == lengthBefore, "no-selection Ctrl+X with the feature off is a no-op");
	std::puts("PASS immediate Ctrl+X/Ctrl+C after mouse selection, empty-selection no-op intact");
}

// Regression of stage 128a: the deferred focus restoration of modal dialogs
// must never override a newer deliberate focus move. The incremental search
// field keeps a query with a match selected in the document, the editor owns
// the focus before Settings opens; right after the dialog closes the user
// clicks into the field — synchronously, before any event turn. 550 ms later
// the queued restoration has long fired: the focus claim must still belong to
// the field, and a real focus-routed Ctrl+X must cut the FIELD selection —
// the document stays byte-exact and clean.
void stageFocusGuard(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>("xx second yy second zz\n"));
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	QApplication::processEvents();
	command(window, IDM_SEARCH_FINDINCREMENT);
	settle(200);
	auto *field = window.findChild<QLineEdit *>(QStringLiteral("incrementalField"));
	check(field && field->isVisible(), "incremental field visible for the focus guard");
	field->setText(QStringLiteral("second"));
	settle(200);
	check(page.send(SCI_GETSELECTIONEMPTY) == 0, "incremental match selected in the document");
	const auto bytesOf = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	const QByteArray original = bytesOf();
	check(!page.send(SCI_GETMODIFY), "document starts clean for the focus guard");
	// Focus in the Scintilla editor — the state a user is in before Settings.
	page.setFocus();
	QApplication::processEvents();
	settle(100);
	// Drive the dialog like the preferences() helper but keep the post-return
	// sequence strictly synchronous: no event turn between trigger() returning
	// and the deliberate focus move — the race the regression lives in.
	QTimer::singleShot(0, [] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened for the focus guard");
		dialog->accept();
	});
	bool triggered = false;
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == IDM_SETTING_PREFERENCE && qobject_cast<QMenu *>(entry->parent()))
		{
			entry->trigger();
			triggered = true;
			break;
		}
	check(triggered, "preferences action triggered");
	// Synchronously after the return of QAction::trigger(): the user clicks
	// into the incremental field and selects part of the query.
	field->setFocus();
	field->setSelection(1, 3);
	QApplication::processEvents();
	// The focus claim of the window belongs to the field now — the decisive
	// state the restoration must respect. (focusWidget() itself can read null
	// on a windowing system that has not reactivated the window yet.)
	auto *handle = window.windowHandle();
	check(handle, "window handle exists");
	check(handle->focusObject() == field, "field owns the focus claim right after the deliberate move");
	// 550 ms later the deferred restoration has long fired.
	settle(550);
	check(handle->focusObject() == field, "focus claim still belongs to the field — no steal by the restoration");
	check(field->text() == QStringLiteral("second") && field->selectionStart() == 1, "field text and selection intact before the cut");
	// A real focus-routed Ctrl+X: delivered to the window like physical input,
	// it reaches whoever owns the focus. It must cut the FIELD selection
	// ("eco" of "second" -> "snd"); the document stays byte-exact and clean.
	const auto lengthBefore = page.send(SCI_GETLENGTH);
	window.activateWindow();
	QApplication::processEvents();
	QTest::keyClick(handle, Qt::Key_X, Qt::KeyboardModifiers(Qt::ControlModifier));
	QApplication::processEvents();
	settle(100);
	check(field->text() == QStringLiteral("snd"), qPrintable("Ctrl+X cut the field selection, got '" + field->text() + "'"));
	check(page.send(SCI_GETLENGTH) == lengthBefore, "document length untouched by the field cut");
	check(bytesOf() == original, "document byte-exact after the field cut");
	check(!page.send(SCI_GETMODIFY), "document still clean after the field cut");
	std::puts("PASS focus restoration respects a newer deliberate focus: Ctrl+X cuts the field, document untouched");
}

void stageWrapDefault(QMainWindow &window)
{
	// The fixture profile enables wrap-by-default: the freshly opened file starts wrapped.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "opened file starts wrapped by default");
	command(window, IDM_FILE_NEW);
	settle(200);
	auto &draft = pageAt(window, 1);
	check(draft.send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "new untitled document starts wrapped");
	// The per-document View toggle still wins over the default for that document.
	command(window, IDM_VIEW_WRAP);
	settle(200);
	check(draft.send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "manual wrap toggle unaffected");
	std::puts("PASS word wrap by default for fresh documents");
}

void stageWrapLarge(QMainWindow &window)
{
	// wrapByDefault on + large-file restriction with deactivate-wrap: the
	// large file starts unwrapped exactly like Buffer.cpp:138 of the original.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "large file not wrapped despite wrap-by-default");
	std::puts("PASS large-file deactivate-wrap wins over wrap-by-default");
}

void stageNoWrapDefault(QMainWindow &window)
{
	// Factory profile: documents keep starting unwrapped like before the page.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "factory documents start unwrapped");
	std::puts("PASS factory profile keeps documents unwrapped");
}

void stageRestart(QMainWindow &window)
{
	// The driver seeds non-default values into the ini before this run.
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETCARETWIDTH) == 3, "restart caret width");
	check(page.send(SCI_GETCARETPERIOD) == 120, "restart blink rate");
	check(page.send(SCI_GETWRAPINDENTMODE) == SC_WRAPINDENT_INDENT, "restart wrap indent");
	check(page.send(SCI_GETFONTQUALITY) == SC_EFF_QUALITY_LCD_OPTIMIZED, "restart smooth font");
	check((page.send(SCI_GETVIRTUALSPACEOPTIONS) & SCVS_USERACCESSIBLE) != 0, "restart virtual space");
	check(page.send(SCI_GETENDATLASTLINE) != 0, "restart scroll-beyond off");
	check(page.send(SCI_GETDRAGDROPENABLED) == 0, "restart drag/drop off");
	check(page.send(SCI_GETCARETLINEFRAME) == 4, "restart frame mode width");
	std::puts("PASS restart persistence of the editing state");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_EDITING1_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "defaults") stageDefaults(window);
	else if (stage == "live") stageLive(window);
	else if (stage == "clone-live") stageCloneLive(window);
	else if (stage == "copycut") stageCopyCut(window);
	else if (stage == "closepersist") stageClosePersist(window);
	else if (stage == "closepersist-verify") stageClosePersistVerify(window);
	else if (stage == "closepersist-esc") stageClosePersistEsc(window);
	else if (stage == "fold") stageFoldToggle(window);
	else if (stage == "rightclick") stageRightClick(window);
	else if (stage == "clone-none") stageCloneNone(window);
	else if (stage == "language-none") stageLanguageNone(window);
	else if (stage == "language-frame") stageLanguageFrame(window);
	else if (stage == "cutrace") stageCutRace(window);
	else if (stage == "focusguard") stageFocusGuard(window);
	else if (stage == "wrapdefault") stageWrapDefault(window);
	else if (stage == "wrap-large") stageWrapLarge(window);
	else if (stage == "nowrap-default") stageNoWrapDefault(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("Editing1: unknown stage %s", stage.toUtf8().constData());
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
		qFatal("Editing1: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
