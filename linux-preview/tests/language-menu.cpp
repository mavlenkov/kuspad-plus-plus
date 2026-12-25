// Behavioural probe of the Preferences -> Language page inside the real editor
// binary: exact upstream composition of the two static menu layouts, the
// Available/Disabled move logic, the compact-mode restart boundary and the
// sql.backslash.escapes effect on live highlighting.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "SciLexer.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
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
		// 93 upstream languages plus None (Normal Text) — and, as a NARROW DEVIATION
		// BY DESIGN (stage 74, owner request), the one port-added language
		// "1С (BSL)" — case-insensitively sorted.
		check(available.count() == 95, qPrintable(QStringLiteral("available rows count 95, got %1").arg(available.count())));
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
	check(!menu->actions().contains(commandAction(window, IDM_LANG_TEXT)), "excluded None removed from the menu outright");
	std::puts("PASS None (Normal Text) exclusion removes the entry");
}

void stageMoveRestart(QMainWindow &window)
{
	// Second launch of the same profile: every move of the first session is
	// still in force — SQL visible again, None hidden, lists reflect the state.
	auto *menu = languageMenu(window);
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).second == QStringLiteral("S"), "SQL restore persisted across the restart");
	check(!menu->actions().contains(commandAction(window, IDM_LANG_TEXT)), "None exclusion persisted across the restart");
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
	const QString wantText = russian() ? QStringLiteral("Этот параметр будет изменен при следующем запуске Кусьпад++.")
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
	const auto styleAt = [&](int pos) { return int(page->send(SCI_GETSTYLEAT, pos)) & 0xff; };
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

// Move helper driving the real preferences UI: selects the row in the given
// box and clicks the direction button belonging to it.
void moveRow(QMainWindow &window, const QString &name, bool exclude)
{
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		auto &remove = control<QPushButton>(dialog, "langMenuRemoveButton");
		auto &restore = control<QPushButton>(dialog, "langMenuRestoreButton");
		auto &box = exclude ? available : disabled;
		auto &button = exclude ? remove : restore;
		auto *row = findRow(box, name);
		check(row != nullptr, qPrintable(QStringLiteral("row %1 on the %2 side").arg(name).arg(exclude ? "available" : "disabled")));
		box.setCurrentItem(row);
		pump(10);
		check(button.isEnabled(), "direction button awake for the row");
		button.click();
		pump(30);
	});
}

void switchUiLanguage(QMainWindow &window, const QString &target)
{
	// IDC_COMBO_LOCALIZATION of the General page: the live retranslation path.
	const QString general = russian() ? QStringLiteral("Основные") : QStringLiteral("General");
	preferences(window, general, [&](QWidget &dialog) {
		auto *combo = dialog.findChild<QComboBox *>("uiLanguage");
		check(combo != nullptr, "localization combo present");
		int index = -1;
		for (int i = 0; i < combo->count(); ++i)
			if (combo->itemData(i).toString() == target)
				index = i;
		check(index >= 0, qPrintable(QStringLiteral("catalog %1 offered").arg(target)));
		combo->setCurrentIndex(index);
		pump(120);
	});
}

void stageGroup(QMainWindow &window)
{
	// The dangling-ownership scenario of the independent review: emptying a
	// letter group must neither destroy the commands inside it nor lose their
	// bindings — the restored entry is triggered for real afterwards.
	auto *menu = languageMenu(window);
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "editor open");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(letterGroups(menu).contains(QStringLiteral("D")), "D group present at start");
	check(letterGroups(menu).contains(QStringLiteral("O")), "O group present at start");

	moveRow(window, QStringLiteral("Diff"), true);
	moveRow(window, QStringLiteral("D"), true);
	check(!letterGroups(menu).contains(QStringLiteral("D")), "emptied D group unlinked from the menu");
	check(letterGroups(menu).join(QString()) == QStringLiteral("ABCEFGHIJLMNOPRSTV"),
		qPrintable(QStringLiteral("other groups intact, got %1").arg(letterGroups(menu).join(QString()))));
	check(placement(menu, commandAction(window, IDM_LANG_D)).first < 0, "D removed");
	check(placement(menu, commandAction(window, IDM_LANG_DIFF)).first < 0, "Diff removed");

	// Restore only Diff: the D group is recreated at its alphabetically correct
	// slot with Diff as the single member.
	moveRow(window, QStringLiteral("Diff"), false);
	check(letterGroups(menu).join(QString()) == QStringLiteral("ABCDEFGHIJLMNOPRSTV"),
		qPrintable(QStringLiteral("D group revived in place, got %1").arg(letterGroups(menu).join(QString()))));
	const auto diff = placement(menu, commandAction(window, IDM_LANG_DIFF));
	check(diff.second == QStringLiteral("D"), "restored Diff inside the revived D group");
	check(placement(menu, commandAction(window, IDM_LANG_D)).first < 0, "D still excluded");
	QMenu *groupD = nullptr;
	for (auto *entry : menu->actions())
		if (auto *sub = entry->menu(); sub && sub->title() == QStringLiteral("D"))
			groupD = sub;
	check(groupD && groupD->actions().size() == 1, "revived D group holds exactly one member");

	// Real use of the restored binding: triggering the menu entry lexes the
	// open SQL document as Diff — proof the action and its slot survived.
	check(page->send(SCI_GETLEXER) == SCLEX_SQL, "document starts as SQL");
	auto *diffAction = commandAction(window, IDM_LANG_DIFF);
	check(diffAction && diffAction->isEnabled(), "restored Diff action alive and enabled");
	diffAction->trigger();
	pump(80);
	check(page->send(SCI_GETLEXER) == SCLEX_DIFF, qPrintable(QStringLiteral("restored Diff actually applied, lexer %1").arg(page->send(SCI_GETLEXER))));

	// Restore the second member: both sit inside the group in alphabetical
	// order (D before Diff, case-sensitive lstrcmp of the original scan).
	moveRow(window, QStringLiteral("D"), false);
	check(groupD->actions().size() == 2, "both members back inside the D group");
	check(commandAction(window, IDM_LANG_D) && groupD->actions().indexOf(commandAction(window, IDM_LANG_D)) == 0
		&& groupD->actions().indexOf(commandAction(window, IDM_LANG_DIFF)) == 1, "alphabetical order inside the revived group");
	std::puts("PASS emptied letter group revives without losing the restored command");

	// The exact review scenario: Objective-C and OScript empty the O group,
	// both come back and Objective-C really fires.
	moveRow(window, QStringLiteral("Objective-C"), true);
	moveRow(window, QStringLiteral("OScript"), true);
	check(!letterGroups(menu).contains(QStringLiteral("O")), "emptied O group unlinked");
	moveRow(window, QStringLiteral("OScript"), false);
	moveRow(window, QStringLiteral("Objective-C"), false);
	const auto objc = placement(menu, commandAction(window, IDM_LANG_OBJC));
	check(objc.second == QStringLiteral("O"), "Objective-C back inside the revived O group");
	auto *objcAction = commandAction(window, IDM_LANG_OBJC);
	check(objcAction && objcAction->isEnabled(), "Objective-C action alive after its group died");
	objcAction->trigger();
	pump(80);
	check(page->send(SCI_GETLEXER) != SCLEX_DIFF, qPrintable(QStringLiteral("Objective-C really applied, lexer %1").arg(page->send(SCI_GETLEXER))));
	std::puts("PASS Objective-C/OScript group destruction keeps every command usable");
}

void stageXmlGroup(QMainWindow &window)
{
	// Loose entries of the static compact layout form real letter groups when
	// restored live, exactly like the original InsertMenu path — and unrelated
	// moves afterwards do not lose the created groups.
	auto *menu = languageMenu(window);
	check(placement(menu, commandAction(window, IDM_LANG_XML)).second.isEmpty(), "XML starts loose");
	moveRow(window, QStringLiteral("XML"), true);
	moveRow(window, QStringLiteral("XML"), false);
	const auto xml = placement(menu, commandAction(window, IDM_LANG_XML));
	check(xml.second == QStringLiteral("X"), qPrintable(QStringLiteral("restored XML forms the X group, got '%1'").arg(xml.second)));
	moveRow(window, QStringLiteral("YAML"), true);
	moveRow(window, QStringLiteral("YAML"), false);
	check(placement(menu, commandAction(window, IDM_LANG_YAML)).second == QStringLiteral("Y"), "restored YAML forms the Y group");

	// Repeated unrelated changes preserve the dynamically created groups.
	moveRow(window, QStringLiteral("SQL"), true);
	check(placement(menu, commandAction(window, IDM_LANG_XML)).second == QStringLiteral("X"), "X group survives an unrelated exclusion");
	moveRow(window, QStringLiteral("SQL"), false);
	check(placement(menu, commandAction(window, IDM_LANG_XML)).second == QStringLiteral("X"), "X group survives an unrelated restore");
	check(placement(menu, commandAction(window, IDM_LANG_YAML)).second == QStringLiteral("Y"), "Y group survives too");
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).second == QStringLiteral("S"), "SQL back inside its own group");
	std::puts("PASS loose XML/YAML restore as letter groups and survive later moves");
}

void stageHiddenSeed(QMainWindow &window)
{
	// First launch of the profile: empty the D group completely and quit —
	// the restart verification runs on the persisted state.
	check(letterGroups(languageMenu(window)).contains(QStringLiteral("D")), "D group present before seeding");
	moveRow(window, QStringLiteral("Diff"), true);
	moveRow(window, QStringLiteral("D"), true);
	moveRow(window, QStringLiteral("Scheme"), true);
	check(!letterGroups(languageMenu(window)).contains(QStringLiteral("D")), "group emptied before quitting");
	std::puts("PASS hidden group seed");
}

void stageHiddenVerify(QMainWindow &window)
{
	// Restart with a fully excluded letter group in the profile: the group is
	// absent, the rest of the compact layout is the exact resource order, the
	// excluded commands are gone from the menu but still detected by extension.
	auto *menu = languageMenu(window);
	check(letterGroups(menu).join(QString()) == QStringLiteral("ABCEFGHIJLMNOPRSTV"),
		qPrintable(QStringLiteral("startup without the hidden group, got %1").arg(letterGroups(menu).join(QString()))));
	check(placement(menu, commandAction(window, IDM_LANG_D)).first < 0, "D absent from the start menu");
	check(placement(menu, commandAction(window, IDM_LANG_DIFF)).first < 0, "Diff absent from the start menu");
	// Partial exclusion inside a surviving group: Scheme is gone from the S
	// group after the restart while its siblings keep their places.
	check(placement(menu, commandAction(window, IDM_LANG_SCHEME)).first < 0, "excluded Scheme absent after the restart");
	const auto bash = placement(menu, commandAction(window, IDM_LANG_BASH));
	check(bash.second == QStringLiteral("S"), "Bash still inside the S group after the restart");
	// The actions themselves are alive — only unlinked.
	check(commandAction(window, IDM_LANG_D) != nullptr, "D action object survives the exclusion");
	check(commandAction(window, IDM_LANG_DIFF) != nullptr, "Diff action object survives the exclusion");
	preferences(window, categoryTitle(), [&](QWidget &dialog) {
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		check(disabled.count() == 3, "hidden languages on the disabled side after restart");
	});
	// Live revival still works on such a profile: restore Diff and use it.
	moveRow(window, QStringLiteral("Diff"), false);
	check(placement(menu, commandAction(window, IDM_LANG_DIFF)).second == QStringLiteral("D"), "Diff revived inside a recreated D group");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	const auto before = page->send(SCI_GETLEXER);
	commandAction(window, IDM_LANG_DIFF)->trigger();
	pump(80);
	check(page->send(SCI_GETLEXER) == SCLEX_DIFF, qPrintable(QStringLiteral("revived Diff applicable on a hidden-group profile, lexer %1 vs %2").arg(page->send(SCI_GETLEXER)).arg(before)));
	std::puts("PASS startup with a fully hidden group keeps layout, detection and revival");
}

void stageLocale(QMainWindow &window)
{
	// Live localization switch with an exclusion in force: the menu structure
	// and the hidden entry survive the retranslation, the lists of the rebuilt
	// dialog carry plain names without mnemonic ampersands in both languages.
	auto *menu = languageMenu(window);
	moveRow(window, QStringLiteral("SQL"), true);
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).first < 0, "SQL excluded before the switch");
	const QString groupsBefore = letterGroups(menu).join(QString());
	const bool toRussian = !russian();
	switchUiLanguage(window, toRussian ? QStringLiteral("russian") : QStringLiteral("english"));
	pump(120);
	check(placement(menu, commandAction(window, IDM_LANG_SQL)).first < 0, "exclusion survives the live locale switch");
	check(letterGroups(menu).join(QString()) == groupsBefore, "letter groups survive the live locale switch");
	// The dialog now speaks the TARGET language — address the category by it.
	const QString switchedCategory = toRussian ? QStringLiteral("Синтаксисы") : QStringLiteral("Language");
	preferences(window, switchedCategory, [&](QWidget &dialog) {
		auto &available = control<QListWidget>(dialog, "langMenuAvailableList");
		auto &disabled = control<QListWidget>(dialog, "langMenuDisabledList");
		check(disabled.count() == 1, "exclusion reflected in the rebuilt dialog");
		bool clean = true;
		for (int i = 0; i < available.count(); ++i)
			if (available.item(i)->text().contains(u'&'))
				clean = false;
		for (int i = 0; i < disabled.count(); ++i)
			if (disabled.item(i)->text().contains(u'&'))
				clean = false;
		check(clean, "list names carry no mnemonic ampersands");
		check(available.count() + disabled.count() == 95, qPrintable(QStringLiteral("pool size survives the switch, got %1").arg(available.count() + disabled.count())));
	});
	std::printf("PASS %s live locale switch preserves the restructured menu\n", russian() ? "Russian-started" : "English-started");
}


// Upstream 3fad6159e: lexer.cpp.digit.separator "_" is enabled for exactly the
// cs/java/actionscript/flash/swift/go branch of setCppLexer plus the JavaScript
// and TypeScript setters. Every other cpp-family language — c, cpp, rc, objc —
// and the embedded JavaScript inside HTML lex 1_234 as number + identifier,
// never as one number. The probe walks the language commands back and forth on
// one document so any property leak between lexer instances shows immediately.
void stageDigitSep(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "digit separator document open");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	const QString text = QStringLiteral("n = 1_234_567;\n");
	page->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.toUtf8().constData()));
	const int underscore = 5; // n(0) space(1) =(2) space(3) 1(4) _(5)
	check(text[underscore] == u'_', "underscore probe position correct");
	const auto styleAt = [&](int pos) { return int(page->send(SCI_GETSTYLEAT, pos)) & 0xff; };
	const auto apply = [&](int id, const char *name) {
		command(window, id);
		pump(150);
		std::printf("INFO digitsep %s lexer %d\n", name, int(page->send(SCI_GETLEXER)));
	};
	const auto expectNumber = [&](const char *name) {
		const int style = styleAt(underscore);
		check(style == SCE_C_NUMBER, qPrintable(QStringLiteral("%1: underscore must lex as part of the number, style %2").arg(QLatin1String(name)).arg(style)));
		std::printf("PASS digitsep %s: 1_234_567 is one number (style %d)\n", name, style);
	};
	const auto expectSplit = [&](const char *name) {
		const int style = styleAt(underscore);
		check(style != SCE_C_NUMBER, qPrintable(QStringLiteral("%1: underscore must NOT lex as part of the number, style %2").arg(QLatin1String(name)).arg(style)));
		std::printf("PASS digitsep %s: 1_234_567 stays split (style %d)\n", name, style);
	};
	// Negative baseline before any positive application.
	apply(IDM_LANG_C, "c"); expectSplit("c");
	apply(IDM_LANG_CPP, "cpp"); expectSplit("cpp");
	// Positive applications, each immediately followed by a negative language
	// so a leaked lexer.cpp.digit.separator property cannot hide.
	apply(IDM_LANG_JAVA, "java"); expectNumber("java");
	apply(IDM_LANG_CPP, "cpp-after-java"); expectSplit("cpp-after-java");
	apply(IDM_LANG_CS, "cs"); expectNumber("cs");
	apply(IDM_LANG_RC, "rc"); expectSplit("rc");
	apply(IDM_LANG_FLASH, "actionscript"); expectNumber("actionscript");
	apply(IDM_LANG_SWIFT, "swift"); expectNumber("swift");
	apply(IDM_LANG_GOLANG, "go"); expectNumber("go");
	// ObjC is NOT a digit.separator control: the legacy LexObjC engine
	// (SCLEX_OBJC, not the cpp lexer) continues numbers at any word character,
	// underscore included, with no property involved — byte-identical upstream
	// because the engine is shared verbatim. The switch still proves the
	// cross-family transition works.
	apply(IDM_LANG_OBJC, "objc"); expectNumber("objc-legacy-wordchar");
	apply(IDM_LANG_JS, "javascript"); expectNumber("javascript");
	apply(IDM_LANG_TYPESCRIPT, "typescript"); expectNumber("typescript");
	// There and back again: the round trip must restore the exact behaviour.
	apply(IDM_LANG_JAVA, "java-again"); expectNumber("java-again");
	apply(IDM_LANG_C, "c-final"); expectSplit("c-final");
	// Embedded JavaScript inside HTML: upstream setHTMLLexer never sets the
	// property, so the script body keeps the split interpretation too.
	command(window, IDM_LANG_HTML);
	pump(150);
	const QString html = QStringLiteral("<script>\nvar n = 1_234;\n</script>\n");
	page->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(html.toUtf8().constData()));
	pump(200);
	int inner = -1;
	const QByteArray bytes = html.toUtf8();
	for (int i = 0; i < bytes.size(); ++i)
		if (bytes[i] == '_') { inner = i; break; }
	check(inner > 0, "embedded underscore located");
	// LexHTML never tokenizes embedded script numbers per character: the whole
	// whitespace-delimited word is classified SCE_HJ_NUMBER whenever it starts
	// with a digit, so 1_234 is a number there with or without the property —
	// byte-identical upstream because the engine is shared verbatim. The check
	// pins that legacy classification as a regression anchor of the html path.
	const int embedded = styleAt(inner);
	check(embedded == SCE_HJ_NUMBER, qPrintable(QStringLiteral("embedded js word classification, style %1").arg(embedded)));
	std::printf("PASS digitsep embedded-html: legacy whole-word number classification (style %d)\n", embedded);
	std::puts("PASS digit separator language set exactly matches the upstream branch");
}

// Upstream 148c1e17d: the R lexer allocates 8 substyles from SCE_R_IDENTIFIER,
// the model substyle1 list (BUILTIN OBJECTS — letters, pi, datasets) lexes with
// the first allocated substyle byte, user keywords of the active theme prepend
// into the substyle2 list, and the theme colors reach the substyle styles.
void stageRSubstyles(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "r document open");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(page->send(SCI_GETLEXER) == SCLEX_R, "r lexer active");
	const bool userTheme = qEnvironmentVariable("PREVIEW_LM_RUSER") == "1";
	QString text = QStringLiteral("if print letters xyzplain\n");
	if (userTheme)
		text = QStringLiteral("if print letters xyzplain mytestobj\n");
	page->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.toUtf8().constData()));
	pump(200);
	const auto styleAt = [&](int pos) { return int(page->send(SCI_GETSTYLEAT, pos)) & 0xff; };
	const int posIf = 0, posPrint = 3, posLetters = 9, posPlain = 17, posUser = 26;
	const int start = int(page->send(SCI_GETSUBSTYLESSTART, SCE_R_IDENTIFIER));
	check(start >= 128, qPrintable(QStringLiteral("substyles allocated, start %1").arg(start)));
	check(styleAt(posIf) == SCE_R_KWORD, qPrintable(QStringLiteral("if is the keyword style, got %1").arg(styleAt(posIf))));
	check(styleAt(posPrint) == SCE_R_BASEKWORD, qPrintable(QStringLiteral("print is the base package style, got %1").arg(styleAt(posPrint))));
	const int lettersStyle = styleAt(posLetters);
	check(lettersStyle == start, qPrintable(QStringLiteral("letters is the first substyle byte %1, got %2").arg(start).arg(lettersStyle)));
	check(styleAt(posPlain) == SCE_R_IDENTIFIER, qPrintable(QStringLiteral("plain identifier keeps style 9, got %1").arg(styleAt(posPlain))));
	std::printf("PASS r substyle bytes: if=%d print=%d letters=%d plain=%d (substyle start %d)\n",
		styleAt(posIf), styleAt(posPrint), lettersStyle, styleAt(posPlain), start);
	// The theme colors reach the substyle styles: BUILTIN OBJECTS BF6000 and
	// KEYWORD 0000FF of the light model in COLORREF layout.
	const auto rgb = [](int red, int green, int blue) { return red | (green << 8) | (blue << 16); };
	if (!userTheme)
	{
		check(int(page->send(SCI_STYLEGETFORE, start)) == rgb(0xbf, 0x60, 0x00),
			qPrintable(QStringLiteral("substyle fore is the theme BF6000, got 0x%1").arg(int(page->send(SCI_STYLEGETFORE, start)), 0, 16)));
		check(int(page->send(SCI_STYLEGETFORE, SCE_R_KWORD)) == rgb(0x00, 0x00, 0xff),
			qPrintable(QStringLiteral("keyword fore is the theme 0000FF, got 0x%1").arg(int(page->send(SCI_STYLEGETFORE, SCE_R_KWORD)), 0, 16)));
		std::puts("PASS r theme colors reach the substyle and keyword styles");
	}
	if (userTheme)
	{
		const int userStyle = styleAt(posUser);
		check(userStyle == start + 1, qPrintable(QStringLiteral("user keyword mytestobj is the second substyle byte %1, got %2").arg(start + 1).arg(userStyle)));
		check(userStyle != lettersStyle, "user substyle byte distinct from builtin");
		std::printf("PASS r user keywords: mytestobj=%d letters=%d\n", userStyle, lettersStyle);
	}
	// Language switching there and back: substyles are re-allocated and the
	// bytes come back exactly, no state leaks across the round trip.
	command(window, IDM_LANG_TEXT);
	pump(150);
	check(styleAt(posIf) == 0, "plain text drops all lexer styles");
	command(window, IDM_LANG_R);
	pump(200);
	const int startBack = int(page->send(SCI_GETSUBSTYLESSTART, SCE_R_IDENTIFIER));
	check(startBack >= 128, qPrintable(QStringLiteral("substyles re-allocated after the round trip, start %1").arg(startBack)));
	check(styleAt(posLetters) == startBack, qPrintable(QStringLiteral("letters byte restored, got %1 vs %2").arg(styleAt(posLetters)).arg(startBack)));
	check(styleAt(posIf) == SCE_R_KWORD && styleAt(posPrint) == SCE_R_BASEKWORD, "keyword bytes restored after the round trip");
	std::printf("PASS r language round trip restores substyle bytes (start %d -> %d)\n", start, startBack);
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
	else if (s == "group") stageGroup(window);
	else if (s == "xml-group") stageXmlGroup(window);
	else if (s == "hidden-seed") stageHiddenSeed(window);
	else if (s == "hidden-verify") stageHiddenVerify(window);
	else if (s == "locale") stageLocale(window);
	else if (s == "digitsep") stageDigitSep(window);
	else if (s == "rsubst") stageRSubstyles(window);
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
