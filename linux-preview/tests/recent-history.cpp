// Live checks of the Recent Files History preference page and the behavior
// behind it: the launch-time existence check, the entries limit including
// zero, the submenu switch, the display modes and the numbering of the
// entries, the duplicates and the correct file opening.
#include "menuCmdID.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStackedWidget>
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
		qFatal("RecentFiles: %s", what);
}

QAction *action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return entry;
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	auto *item = action(window, id);
	check(item && item->isEnabled(), "menu command enabled");
	item->trigger();
	QApplication::processEvents();
}

void settle(int ms = 120)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

// The dialog is modal: the interaction is scheduled before triggering the
// command and completes inside the nested event loop, after which the stage
// continues synchronously. The Recent Files History page is located by its
// real control, never by the row index: pages appear as the porting stages
// land, and a hardcoded row silently opens a foreign page.
void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	QTimer::singleShot(0, [use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		auto *stack = dialog->findChild<QStackedWidget *>();
		check(list && stack, "categories list and page stack present");
		bool found = false;
		for (int row = 0; row < list->count(); ++row)
		{
			list->setCurrentRow(row);
			QApplication::processEvents();
			if (auto *probe = stack->currentWidget(); probe && probe->findChild<QCheckBox *>(QStringLiteral("dontCheckHistoryAtLaunch")))
			{
				found = true;
				break;
			}
		}
		check(found, "Recent Files History page open with its real control");
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

QWidget &recentPage(QWidget &dialog)
{
	auto *stack = dialog.findChild<QStackedWidget *>();
	check(stack, "page stack present");
	return *stack->currentWidget();
}

// The entry row actions carry IDM_FILEMENU_LASTONE+1+row as data.
QList<QAction *> entries(QMainWindow &window)
{
	QList<QAction *> rows;
	for (int row = 0; row < 30; ++row)
		if (auto *item = action(window, IDM_FILEMENU_LASTONE + 1 + row))
			rows << item;
	return rows;
}

// Positions in the history shift as entries open and close; find rows by
// their full-path tooltip instead of by index.
QAction *rowWithTooltip(QMainWindow &window, const QString &fragment)
{
	for (auto *item : entries(window))
		if (item->isVisible() && item->toolTip().contains(fragment))
			return item;
	return nullptr;
}

QStringList visibleLabels(QMainWindow &window, bool inSubmenu)
{
	QStringList labels;
	for (auto *item : entries(window))
		if (item->isVisible() && !inSubmenu)
			labels << item->text();
	if (inSubmenu)
	{
		auto *sub = window.findChild<QMenu *>("recentFilesSubmenu");
		if (!sub)
			return labels;
		for (auto *item : entries(window))
			if (sub->actions().contains(item) && item->isVisible())
				labels << item->text();
	}
	return labels;
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

void stageUi(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
	auto *page = &recentPage(dialog);
	auto &dontCheck = control<QCheckBox>(*page, "dontCheckHistoryAtLaunch");
	auto &entriesEdit = control<QLineEdit>(*page, "maxNbFileEdit");
	auto &inSub = control<QCheckBox>(*page, "recentFilesInSubMenu");
	auto &onlyName = control<QRadioButton>(*page, "recentFilesOnlyFileName");
	auto &fullPath = control<QRadioButton>(*page, "recentFilesFullPath");
	auto &customize = control<QRadioButton>(*page, "recentFilesCustomizeLength");
	auto &lengthEdit = control<QLineEdit>(*page, "customLengthEdit");

	// Factory defaults of NppGUI/Parameters.h.
	// Parameters.h:750: _checkHistoryFiles is false out of the box — a launch
	// never drops entries of temporarily missing files unless asked to.
	check(dontCheck.isChecked(), "factory does not check the history files at launch");
	check(entriesEdit.text() == QStringLiteral("10"), "factory keeps 10 entries");
	check(!inSub.isChecked(), "factory shows the entries directly");
	check(fullPath.isChecked() && !onlyName.isChecked() && !customize.isChecked(), "factory displays full paths");
	check(lengthEdit.text() == QStringLiteral("0") && !lengthEdit.isEnabled(), "custom length edit disabled at zero");

	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	// The entries edit: empty restores, above 30 clamps, zero is a valid limit.
	entriesEdit.setText(QString());
	emit entriesEdit.editingFinished();
	check(entriesEdit.text() == QStringLiteral("10"), "emptied entries edit restores the stored value");
	entriesEdit.setText(QStringLiteral("31"));
	emit entriesEdit.editingFinished();
	check(entriesEdit.text() == QStringLiteral("30"), "entries above 30 clamp to 30");
	check(settings.value("History/nbMaxFile").toInt() == 30, "entries clamp persisted");
	entriesEdit.setText(QStringLiteral("0"));
	emit entriesEdit.editingFinished();
	check(settings.value("History/nbMaxFile").toInt() == 0, "zero entries limit accepted");
	entriesEdit.setText(QStringLiteral("12"));
	emit entriesEdit.editingFinished();
	check(settings.value("History/nbMaxFile").toInt() == 12, "entries limit persisted");

	// The custom length row: picking the radio proposes the default 100.
	customize.click();
	check(customize.isChecked() && lengthEdit.isEnabled(), "customize enables the length edit");
	check(lengthEdit.text() == QStringLiteral("100"), "customize proposes the default 100");
	check(settings.value("History/customLength").toInt() == 100, "custom length persisted");
	lengthEdit.setText(QStringLiteral("0"));
	emit lengthEdit.editingFinished();
	check(lengthEdit.text() == QStringLiteral("100"), "zero length turns into the default 100");
	lengthEdit.setText(QStringLiteral("260"));
	emit lengthEdit.editingFinished();
	check(lengthEdit.text() == QStringLiteral("259"), "length above 259 clamps");
	check(settings.value("History/customLength").toInt() == 259, "length clamp persisted");
	lengthEdit.setText(QStringLiteral("20"));
	emit lengthEdit.editingFinished();
	check(settings.value("History/customLength").toInt() == 20, "custom length persisted");
	lengthEdit.setText(QString());
	emit lengthEdit.editingFinished();
	check(lengthEdit.text() == QStringLiteral("20"), "emptied length restores the stored value");
	// The radios zero the edit and disable it, storing their mode.
	onlyName.click();
	check(lengthEdit.text() == QStringLiteral("0") && !lengthEdit.isEnabled(), "only-name zeroes and disables the edit");
	check(settings.value("History/customLength").toInt() == 0, "only-name persisted as 0");
	fullPath.click();
	check(settings.value("History/customLength").toInt() == -1, "full path persisted as -1");
	// The checkboxes persist immediately.
	dontCheck.click();
	check(settings.value("History/checkHistoryFiles").toBool() == true, "unchecking dont-check enables the launch check");
	inSub.click();
	check(settings.value("History/inSubMenu").toBool() == true, "submenu persisted");
	inSub.click();
	dontCheck.click();
	});
	std::puts("PASS recent files page composition, defaults, clamps and persistence");
}

void stageStartupCheck(QMainWindow &window)
{
	// documents.sh seeds the history with one existing and one missing file.
	// Default: the missing entry never enters the list; with checkHistoryFiles
	// off it survives the launch.
	const auto variant = qEnvironmentVariable("PREVIEW_RECENT_VARIANT");
	const auto labels = visibleLabels(window, false);
	if (variant == "check")
	{
		// Only the explicit opt-in drops entries of missing files.
		check(labels.size() == 1, "explicit launch check drops the missing file");
		check(labels.first().contains(QStringLiteral("exists")), "surviving entry is the existing file");
		std::puts("PASS explicit launch check drops missing entries");
	}
	else
	{
		check(labels.size() == 2, "missing file survives the launch without the opt-in");
		check(labels.first().contains(QStringLiteral("missing")) || labels.last().contains(QStringLiteral("missing")), "missing entry present");
		std::puts(variant == "dontcheck" ? "PASS explicit dont-check keeps missing entries" : "PASS factory default keeps missing entries");
	}
}

void stageDisplay(QMainWindow &window)
{
	// documents.sh seeds: two same-named files in different directories, an
	// ampersand file, a unicode file and a very long path — all existing.
	// Default full-path mode.
	auto labels = visibleLabels(window, false);
	check(labels.size() == 5, "five entries visible in full path mode");
	check(labels.first().startsWith(QStringLiteral("&1: ")), "first entry numbered with the accelerator");
	check(labels.at(1).startsWith(QStringLiteral("&2: ")), "second entry numbered");
	check(labels.first().contains(QStringLiteral("alpha/одинаково.txt")), "full path of the first duplicate");
	check(labels.at(1).contains(QStringLiteral("beta/одинаково.txt")), "full path of the second duplicate");
	check(labels.at(2).contains(QStringLiteral("a&&b.txt")), "ampersand escaped in the menu text");
	// Entries open exactly their own file, duplicates included. The rows are
	// found by tooltip because opening and closing reshuffles the history.
	const auto openAndCheck = [&](const QString &fragment, const char *what) {
		auto *row = rowWithTooltip(window, fragment);
		check(row, what);
		row->trigger();
		settle();
		check(window.windowFilePath().contains(fragment), what);
		command(window, IDM_FILE_CLOSE);
		settle();
	};
	openAndCheck(QStringLiteral("alpha/одинаково.txt"), "first duplicate opens its own file");
	openAndCheck(QStringLiteral("beta/одинаково.txt"), "second duplicate opens its own file");

	// Live switching inside the running editor: only file names.
	preferences(window, [&](QWidget &dialog) {
		auto &onlyName = control<QRadioButton>(recentPage(dialog), "recentFilesOnlyFileName");
		onlyName.click();
		QApplication::processEvents();
	});
	labels = visibleLabels(window, false);
	check(labels.size() == 5, "entries survive the mode switch");
	check(labels.first().startsWith(QStringLiteral("&1: ")), "numbering survives the mode switch");
	check(labels.first().mid(4) == QStringLiteral("одинаково.txt"), "only-name mode shows plain names");
	check(labels.first().mid(4) == labels.at(1).mid(4), "same names display identically but for the number");
	check(labels.at(2).mid(4) == QStringLiteral("a&&b.txt"), "ampersand escaped in only-name mode");
	check(labels.at(3).mid(4) == QStringLiteral("файл-ё.txt"), "unicode name intact");
	openAndCheck(QStringLiteral("a&b.txt"), "ampersand file opens correctly");

	// Custom length compaction.
	preferences(window, [&](QWidget &dialog) {
		auto &page = recentPage(dialog);
		auto &customize = control<QRadioButton>(page, "recentFilesCustomizeLength");
		auto &lengthEdit = control<QLineEdit>(page, "customLengthEdit");
		customize.click();
		lengthEdit.setText(QStringLiteral("20"));
		emit lengthEdit.editingFinished();
		QApplication::processEvents();
	});
	labels = visibleLabels(window, false);
	std::printf("FACT compact='%s'\n", labels.first().toUtf8().constData());
	// The budget applies to the logical path of the original; the menu-level
	// ampersand escaping is display-only.
	auto body = labels.first().mid(4);
	body.replace(QStringLiteral("&&"), QStringLiteral("&"));
	check(body.size() <= 20, "custom length compacts the path inside the budget");
	check(body.contains(QStringLiteral("...")), "compaction carries the ellipsis");
	check(body.endsWith(QStringLiteral(".txt")), "compaction keeps the tail");
	// The boundary lengths 1/2/3/4: the output never overflows the budget
	// (negative left/right counts of QString returned the whole string).
	for (int tiny = 1; tiny <= 4; ++tiny)
	{
		preferences(window, [&](QWidget &dialog) {
			auto &lengthEdit = control<QLineEdit>(recentPage(dialog), "customLengthEdit");
			lengthEdit.setText(QString::number(tiny));
			emit lengthEdit.editingFinished();
			QApplication::processEvents();
		});
		for (const auto &label : visibleLabels(window, false))
		{
			auto body = label.mid(4);
			body.replace(QStringLiteral("&&"), QStringLiteral("&"));
			check(body.size() <= tiny, "tiny length stays inside the budget");
			check(!body.isEmpty(), "tiny length never empties the entry");
		}
	}
	openAndCheck(QStringLiteral("beta/одинаково.txt"), "tiny-length entry opens its exact file");
	preferences(window, [&](QWidget &dialog) {
		auto &lengthEdit = control<QLineEdit>(recentPage(dialog), "customLengthEdit");
		lengthEdit.setText(QStringLiteral("20"));
		emit lengthEdit.editingFinished();
		QApplication::processEvents();
	});
	// The very long path keeps its ends in every mode and still opens.
	auto *longRow = rowWithTooltip(window, QStringLiteral("leaf.txt"));
	check(longRow, "very long path entry present");
	check(longRow->text().size() < 260 + 8, "very long path trimmed for the menu");
	check(longRow->text().contains(QStringLiteral("...")), "very long path carries the middle ellipsis");
	longRow->trigger();
	settle();
	check(window.windowFilePath().length() > 200, "the compacted entry opens the very long path");
	command(window, IDM_FILE_CLOSE);
	std::puts("PASS display modes, duplicates, ampersand, unicode and compaction open the right files");
}

void stageLimit(QMainWindow &window)
{
	// Seeded: 12 existing files, limit 5.
	auto labels = visibleLabels(window, false);
	check(labels.size() == 5, "limit truncates the visible entries");
	check(labels.first().startsWith(QStringLiteral("&1: ")), "numbering starts at the accelerator one");
	// Live shrinking drops the oldest for good: regrowing must not resurrect.
	preferences(window, [&](QWidget &dialog) {
		auto &entriesEdit = control<QLineEdit>(recentPage(dialog), "maxNbFileEdit");
		entriesEdit.setText(QStringLiteral("2"));
		emit entriesEdit.editingFinished();
		QApplication::processEvents();
	});
	labels = visibleLabels(window, false);
	check(labels.size() == 2, "live shrinking trims the entries");
	preferences(window, [&](QWidget &dialog) {
		auto &entriesEdit = control<QLineEdit>(recentPage(dialog), "maxNbFileEdit");
		entriesEdit.setText(QStringLiteral("30"));
		emit entriesEdit.editingFinished();
		QApplication::processEvents();
	});
	labels = visibleLabels(window, false);
	check(labels.size() == 2, "shrunk entries stay gone when the limit regrows");
	std::puts("PASS entries limit, live shrinking and no resurrection");
}

void stageLimitZero(QMainWindow &window)
{
	// Seeded limit 0: no entries, no command group at all.
	const auto labels = visibleLabels(window, false);
	check(labels.isEmpty(), "zero limit hides every entry");
	auto *restore = action(window, IDM_FILE_RESTORELASTCLOSEDFILE);
	check(restore && !restore->isVisible(), "zero limit hides the command group");
	std::puts("PASS zero entries limit");
}

void stageSubmenu(QMainWindow &window)
{
	// Seeded inSubMenu: everything lives inside the Recent Files submenu.
	auto *sub = window.findChild<QMenu *>("recentFilesSubmenu");
	auto *subAction = window.findChild<QAction *>("recentFilesSubmenuAction");
	check(sub && subAction, "submenu objects present");
	check(subAction->isVisible(), "submenu visible in the file menu");
	std::printf("FACT submenutitle='%s'\n", sub->title().toUtf8().constData());
	auto rows = entries(window);
	check(!rows.isEmpty() && sub->actions().contains(rows.first()), "entries inside the submenu");
	check(!rows.first()->isVisible() || !window.findChild<QMenu *>()->actions().contains(rows.first()), "entries not duplicated in the file menu");
	auto *restore = action(window, IDM_FILE_RESTORELASTCLOSEDFILE);
	check(restore && sub->actions().contains(restore), "commands inside the submenu");
	// Activation from the submenu opens the file.
	rows.first()->trigger();
	settle();
	check(!window.windowFilePath().isEmpty(), "submenu entry opens its file");
	command(window, IDM_FILE_CLOSE);

	// Live switch back to the direct mode inside the running editor.
	preferences(window, [&](QWidget &dialog) {
		auto &inSub = control<QCheckBox>(recentPage(dialog), "recentFilesInSubMenu");
		inSub.click();
		QApplication::processEvents();
	});
	check(!subAction->isVisible(), "submenu hidden after the live switch");
	auto direct = visibleLabels(window, false);
	check(direct.size() == rows.size() || !direct.isEmpty(), "entries back in the file menu");
	auto *fileMenu = window.findChild<QMenu *>();
	check(fileMenu && fileMenu->actions().contains(rows.first()), "entry rows reinserted into the file menu");
	std::puts("PASS submenu mode and the live switch");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_RECENT_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "startup-check") stageStartupCheck(window);
	else if (stage == "display") stageDisplay(window);
	else if (stage == "limit") stageLimit(window);
	else if (stage == "limit-zero") stageLimitZero(window);
	else if (stage == "submenu") stageSubmenu(window);
	else qFatal("RecentFiles: unknown stage");
	std::fflush(stdout);
	std::exit(0);
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(2500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("RecentFiles: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
