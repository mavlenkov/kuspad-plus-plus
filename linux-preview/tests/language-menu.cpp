// Behavioural probe of the Preferences -> Language page inside the real editor
// binary: exact upstream composition of the two static menu layouts, the
// Available/Disabled move logic, the compact-mode restart boundary and the
// sql.backslash.escapes effect on live highlighting.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "SciLexer.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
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
		qFatal("LanguageMenu: %s", what);
}

void pump(int ms = 30)
{
	QApplication::processEvents();
	if (ms)
		QTest::qWait(ms);
	QApplication::processEvents();
}

bool russian() { return qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian"; }
QString stage() { return qEnvironmentVariable("PREVIEW_LM_STAGE"); }

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item != nullptr, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

QAction *commandAction(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id)
			return entry;
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	auto *item = commandAction(window, id);
	check(item && item->isEnabled(), "menu command enabled");
	item->trigger();
	QApplication::processEvents();
}

QMenu *languageMenu(QMainWindow &window)
{
	auto *text = commandAction(window, IDM_LANG_TEXT);
	check(text, "None (Normal Text) action exists");
	auto *menu = qobject_cast<QMenu *>(text->parent());
	check(menu, "language menu object");
	return menu;
}

// All positions of a language command in the visible menu structure:
// {depth-1 index or -1, letter group or empty}.
QPair<int, QString> placement(QMenu *menu, QAction *action)
{
	int index = 0;
	for (auto *entry : menu->actions())
	{
		if (!entry->isVisible() && entry != action)
			continue;
		if (entry == action)
			return entry->isVisible() ? QPair<int, QString>{index, QString()} : QPair<int, QString>{-1, QString()};
		if (auto *sub = entry->menu())
		{
			if (sub->actions().contains(action))
				return {index, sub->title()};
		}
		++index;
	}
	return {-1, QString()};
}

QStringList letterGroups(QMenu *menu)
{
	QStringList result;
	for (auto *entry : menu->actions())
		if (auto *sub = entry->menu())
			if (sub->title().size() == 1 && sub->title().at(0).isLetter())
				result.append(sub->title());
	return result;
}

void preferences(QMainWindow &window, const QString &category, const std::function<void(QWidget &)> &use)
{
	QTimer::singleShot(0, [category, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		check(list, "category list");
		const auto matches = list->findItems(category, Qt::MatchExactly);
		check(matches.size() == 1, "Language category present exactly once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
	pump(60);
}

QString categoryTitle()
{
	return russian() ? QStringLiteral("Синтаксисы") : QStringLiteral("Language");
}

QListWidgetItem *findRow(QListWidget &list, const QString &name)
{
	for (int i = 0; i < list.count(); ++i)
		if (list.item(i)->text() == name)
			return list.item(i);
	return nullptr;
}

void stageUi(QMainWindow &window)
{
	// The compact arrangement is the upstream factory layout: letter groups in
	// the exact resource order, XML/YAML loose after them.
	auto *menu = languageMenu(window);
	const auto groups = letterGroups(menu);
	check(groups.join(QString()) == QStringLiteral("ABCDEFGHIJLMNOPRSTV"),
		qPrintable(QStringLiteral("factory compact letter groups in resource order, got %1").arg(groups.join(QString()))));
	check(placement(menu, commandAction(window, IDM_LANG_XML)).second.isEmpty(), "XML loose outside letter groups");
	check(placement(menu, commandAction(window, IDM_LANG_YAML)).second.isEmpty(), "YAML loose outside letter groups");
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).second == QStringLiteral("S"), "SQL inside the S group");

	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		// Exact localized captions of IDD_PREFERENCE_SUB_LANGUAGE.
		const QString wantGroup = russian() ? QStringLiteral("Меню Синтаксисов") : QStringLiteral("Language Menu");
		const QString wantCompact = russian() ? QStringLiteral("Компактное меню Синтаксисов") : QStringLiteral("Make language menu compact");
		const QString wantAvailable = russian() ? QStringLiteral("Доступные") : QStringLiteral("Available items");
		const QString wantDisabled = russian() ? QStringLiteral("Отключённые") : QStringLiteral("Disabled items");
		const QString wantSql = russian() ? QStringLiteral("Обратный слэш это экранирующий символ для SQL") : QStringLiteral("Treat backslash as escape character for SQL");
		QStringList titles;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			titles << box->title();
		check(titles.contains(wantGroup), "exact localized Language Menu group");
		auto &compact = control<QCheckBox>(dialog, "langMenuCompact");
		auto &sql = control<QCheckBox>(dialog, "langMenuSqlBackslash");
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		auto &remove = control<QPushButton>(dialog, "langMenuRemoveButton");
		auto &restore = control<QPushButton>(dialog, "langMenuRestoreButton");
		check(compact.text() == wantCompact, qPrintable("exact compact checkbox label: " + compact.text()));
		check(sql.text() == wantSql, qPrintable("exact SQL checkbox label: " + sql.text()));
		check(remove.text() == QStringLiteral("->") && restore.text() == QStringLiteral("<-"), "move buttons carry the upstream arrows");
		QStringList labelTexts;
		for (auto *lab : dialog.findChildren<QLabel *>())
			labelTexts << lab->text();
		check(labelTexts.contains(wantAvailable), "exact Available items caption");
		check(labelTexts.contains(wantDisabled), "exact Disabled items caption");
		// Factory state: compact on, sql escapes on, nothing disabled, both
		// direction buttons dead until a selection exists.
		check(compact.isChecked(), "compact is the upstream factory default");
		check(sql.isChecked(), "sql.backslash.escapes is the upstream factory default");
		check(!remove.isEnabled() && !restore.isEnabled(), "both move buttons disabled without a selection");
		check(disabled.count() == 0, "disabled list empty on a factory profile");
		// 93 languages plus None (Normal Text), case-insensitively sorted.
		check(available.count() == 94, qPrintable(QStringLiteral("available rows count 94, got %1").arg(available.count())));
		check(findRow(available, russian() ? available.item(0)->text() : QStringLiteral("None (Normal Text)")), "None (Normal Text) is part of the pool");
		QStringList names;
		for (int i = 0; i < available.count(); ++i)
			names.append(available.item(i)->text());
		auto sortedCopy = names;
		std::sort(sortedCopy.begin(), sortedCopy.end(), [](const QString &a, const QString &b) {
			return a.compare(b, Qt::CaseInsensitive) < 0;
		});
		check(names == sortedCopy, "initial fill sorted case-insensitively");
		check(names.contains(QStringLiteral("SQL")) && names.contains(QStringLiteral("Visual Basic")), "expected languages present");
	});
	std::printf("PASS %s language page composition, exact labels, factory defaults\n", russian() ? "Russian" : "English");
}

void stageMove(QMainWindow &window)
{
	auto *menu = languageMenu(window);
	auto *sqlAction = commandAction(window, IDM_LANG_SQL);
	check(placement(menu, sqlAction).first >= 0, "SQL visible in the factory menu");

	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		auto &remove = control<QPushButton>(dialog, "langMenuRemoveButton");
		auto &restore = control<QPushButton>(dialog, "langMenuRestoreButton");
		// Selecting in the available box wakes only the remove button.
		auto *row = findRow(available, QStringLiteral("SQL"));
		check(row, "SQL row present");
		available.setCurrentItem(row);
		pump(10);
		check(remove.isEnabled() && !restore.isEnabled(), "selection wakes the remove button only");
		remove.click();
		pump(30);
		// LB_ADDSTRING semantics: the moved row is the LAST one of the box.
		check(disabled.count() == 1 && disabled.item(0)->text() == QStringLiteral("SQL"), "SQL appended to the disabled box");
		check(disabled.currentItem() == disabled.item(0), "moved row becomes the destination selection");
		check(restore.isEnabled() && !remove.isEnabled(), "direction buttons follow the destination selection");
		check(!findRow(available, QStringLiteral("SQL")), "SQL left the available box");
	});
	// The live menu lost the entry immediately — like DeleteMenu of the original.
	check(placement(menu, sqlAction).first < 0, "excluded SQL disappears from the live menu");
	const auto groupsAfter = letterGroups(menu);
	check(groupsAfter.join(QString()) == QStringLiteral("ABCDEFGHIJLMNOPRSTV"), "non-empty S group survives the exclusion");

	// Detection by file name does not consult the menu exclusion: a freshly
	// opened .sql document is still lexed as SQL.
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "editor open");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(page->send(SCI_GETLEXER) == SCLEX_SQL, qPrintable(QStringLiteral("excluded SQL still detected by extension, lexer %1").arg(page->send(SCI_GETLEXER))));
	std::puts("PASS exclusion hides the menu entry without breaking detection");

	// Restore through a double click on the disabled row: the row moves back,
	// the menu entry reappears inside the S group at once.
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		auto *row = findRow(disabled, QStringLiteral("SQL"));
		check(row, "SQL still on the disabled side");
		disabled.setCurrentItem(row);
		pump(10);
		auto *item = disabled.item(0);
		// itemDoubleClicked path of the original fires the restore move.
		emit disabled.itemDoubleClicked(item);
		pump(30);
		check(!findRow(disabled, QStringLiteral("SQL")), "disabled box empty again");
		// The restored row is appended at the END of the available box.
		check(available.item(available.count() - 1)->text() == QStringLiteral("SQL"), "restored row appended at the end of available");
	});
	check(placement(menu, sqlAction).second == QStringLiteral("S"), "restored SQL back inside the S group");
	std::puts("PASS restore by double click returns the entry to the menu");

	// None (Normal Text) is a first-class member of the pool: excluding it
	// hides the entry but the action — and plain-text detection — stay alive.
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &remove = control<QPushButton>(dialog, "langMenuRemoveButton");
		auto *row = findRow(available, QStringLiteral("None (Normal Text)"));
		check(row, "None row present");
		available.setCurrentItem(row);
		pump(10);
		check(remove.isEnabled(), "remove wakes for the None row");
		remove.click();
		pump(30);
	});
	check(!commandAction(window, IDM_LANG_TEXT)->isVisible(), "excluded None hidden in the menu");
	std::puts("PASS None (Normal Text) exclusion hides the entry");
}

void stageMoveRestart(QMainWindow &window)
{
	// Second launch of the same profile: every move of the first session is
	// still in force — SQL visible again, None hidden, lists reflect the state.
	auto *menu = languageMenu(window);
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).second == QStringLiteral("S"), "SQL restore persisted across the restart");
	check(!commandAction(window, IDM_LANG_TEXT)->isVisible(), "None exclusion persisted across the restart");
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		check(disabled.count() == 1 && disabled.item(0)->text() == QStringLiteral("None (Normal Text)"), "disabled side persisted");
		check(!findRow(available, QStringLiteral("None (Normal Text)")), "available side persisted");
	});
	std::puts("PASS language menu exclusions survive the restart");
}

void stageCompactToggle(QMainWindow &window)
{
	// The checkbox flips immediately, the localized warning pops on every
	// click and the running session keeps its current arrangement.
	bool sawWarning = false;
	QString warningText, warningTitle;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			sawWarning = true;
			warningText = box->text();
			warningTitle = box->windowTitle();
			box->accept();
		}
	});
	watcher.start();
	auto *menu = languageMenu(window);
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &compact = control<QCheckBox>(dialog, "langMenuCompact");
		compact.click();
		pump(60);
	});
	watcher.stop();
	check(sawWarning, "compact toggle shows the warning");
	const QString wantText = russian() ? QStringLiteral("Этот параметр будет изменен при следующем запуске Notepad++.")
		: QStringLiteral("This option will be changed on the next launch.");
	const QString wantTitle = russian() ? QStringLiteral("Компактное меню Синтаксисов") : QStringLiteral("Compact Language Menu");
	check(warningText == wantText, qPrintable("exact warning text: " + warningText));
	check(warningTitle == wantTitle, qPrintable("exact warning title: " + warningTitle));
	check(!letterGroups(menu).isEmpty(), "running session keeps the compact arrangement");
	std::printf("PASS %s compact warning exact, arrangement unchanged within session\n", russian() ? "Russian" : "English");
}

void stageFlatRestart(QMainWindow &window)
{
	// Same profile relaunched: the flat static layout of the resource replays
	// exactly — no letter groups, entries in the upstream flat order, which is
	// NOT a plain case-insensitive sort (CSound before CoffeeScript, LISP
	// before LaTeX, Fortran free form before fixed form).
	auto *menu = languageMenu(window);
	check(letterGroups(menu).isEmpty(), "flat restart shows no letter groups");
	const auto sql = placement(menu, commandAction(window, IDM_LANG_SQL));
	check(sql.first >= 0 && sql.second.isEmpty(), "SQL at the top level of the flat layout");
	const auto pos = [&](int id) { return placement(menu, commandAction(window, id)).first; };
	check(pos(IDM_LANG_FLASH) < pos(IDM_LANG_ADA), "flat order ActionScript before Ada");
	check(pos(IDM_LANG_CSOUND) < pos(IDM_LANG_COFFEESCRIPT), "flat order CSound before CoffeeScript — not a re-sort");
	check(pos(IDM_LANG_LISP) < pos(IDM_LANG_LATEX), "flat order LISP before LaTeX — exact resource order");
	check(pos(IDM_LANG_FORTRAN) < pos(IDM_LANG_FORTRAN_77), "flat order free-form Fortran before fixed-form");
	check(pos(IDM_LANG_XML) < pos(IDM_LANG_YAML), "flat order XML before YAML at the tail");
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &compact = control<QCheckBox>(dialog, "langMenuCompact");
		check(!compact.isChecked(), "compact checkbox persisted unchecked");
	});
	std::puts("PASS flat layout replays the exact resource order after restart");
}

void stageSql(QMainWindow &window)
{
	// sql.backslash.escapes live effect through the real Lexilla lexer: with
	// escapes enabled the \' pair does not terminate the string, so the tail
	// after it keeps the string style; disabling relexes without the escape.
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "sql document open");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(page->send(SCI_GETLEXER) == SCLEX_SQL, "sql lexer active");
	const QString text = QStringLiteral("select 'a\\'b';\n");
	page->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.toUtf8().constData()));
	pump(150);
	const auto styleAt = [&](int pos) { return int(page->send(SCI_GETSTYLEAT, pos)); };
	// Position of b: inside the string only when backslash escapes the quote.
	const int posB = 11;
	const int escaped = styleAt(posB);
	check(escaped == SCE_SQL_CHARACTER, qPrintable(QStringLiteral("factory default treats \\' as escape, style %1").arg(escaped)));
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &sql = control<QCheckBox>(dialog, "langMenuSqlBackslash");
		check(sql.isChecked(), "sql checkbox starts checked");
		sql.click();
		pump(30);
		check(!sql.isChecked(), "sql checkbox flipped off");
	});
	pump(150);
	const int plain = styleAt(posB);
	check(plain != SCE_SQL_CHARACTER, qPrintable(QStringLiteral("disabling relexes the escape away, style %1 vs %2").arg(plain).arg(escaped)));
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &sql = control<QCheckBox>(dialog, "langMenuSqlBackslash");
		check(!sql.isChecked(), "sql checkbox reflects the toggled state");
		sql.click();
		pump(30);
	});
	pump(150);
	check(styleAt(posB) == SCE_SQL_CHARACTER, "re-enabling restores the escape interpretation");
	std::puts("PASS sql.backslash.escapes live effect on highlighting both ways");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto s = stage();
	if (s == "ui") stageUi(window);
	else if (s == "move") stageMove(window);
	else if (s == "move-restart") stageMoveRestart(window);
	else if (s == "compact-toggle") stageCompactToggle(window);
	else if (s == "flat-restart") stageFlatRestart(window);
	else if (s == "sql") stageSql(window);
	else qFatal("LanguageMenu: unknown stage");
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
		qFatal("LanguageMenu: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
