#include "menuCmdID.h"
#include "ui-language.h"
#include "ScintillaEditBase.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QMenu>
#include <QMessageBox>
#include <QToolBar>
#include <QToolButton>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QPushButton>
#include <QTabBar>
#include <QTabWidget>
#include <QStatusBar>
#include <QTimer>
#include <cstdio>

namespace {
struct Labels
{
	const char *language, *file, *replace, *projects, *count, *result;
};

constexpr Labels cases[] = {
	{"german", "&Datei", "Ersetzen", "In Projekten suchen", "Z&ählen", "Zähler: 2 Treffer"},
	{"russian", "&Файл", "Замена", "Найти в Проектах", "&Подсчитать", "Подсчёт: 2 совпадений"},
	{"english", "&File", "Replace", "Find in Projects", "Coun&t", "Count: 2 matches"},
	{"welsh", "&Ffeil", "Newid", "Find in Projects", "Cyfrif", "Count: 2 matches"},
	{"arabic", "&ملف", "استبدال", "Find in Projects", "مجمو&ع", "المجموع: 2 تطابق."}
};

struct PreferenceLabels
{
	const char *language, *title, *global;
};

// Dialog/Preference title and the Global sub-dialog title of the upstream
// nativeLang files — the live rebuild of the open Preferences dialog must
// reproduce exactly these after a switch.
constexpr PreferenceLabels preferenceCases[] = {
	{"german", "Optionen", "Allgemein"},
	{"russian", "Настройки", "Основные"},
	{"english", "Preferences", "General"},
	{"welsh", "Dewisiadau", "Cyffredin"},
	{"arabic", "تفضيلات", "عام"}
};

const Labels *labelsFor(const QByteArray &language)
{
	for (const auto &entry : cases)
		if (QByteArray(entry.language) == language)
			return &entry;
	return nullptr;
}

const PreferenceLabels *preferenceFor(const QByteArray &language)
{
	for (const auto &entry : preferenceCases)
		if (QByteArray(entry.language) == language)
			return &entry;
	return nullptr;
}

// The language the selection of this run resolves to: explicit names map
// verbatim, the empty system choice resolves through the de_DE locale.
QByteArray targetLanguage(const QByteArray &expected)
{
	if (expected == "german") return "russian";
	if (expected == "russian") return "welsh";
	if (expected == "welsh") return "arabic";
	if (expected == "arabic") return "german";
	return "english";
}

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Interface language: %s", message);
}

void command(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id && item->isEnabled())
		{
			item->trigger();
			return;
		}
	qFatal("Missing command %d", id);
}

void verify(QMainWindow &window, const Labels &labels)
{
	check(window.menuBar()->actions().first()->text() == labels.file, "main menu follows selected language");
	check(qApp->isRightToLeft() == (QByteArray(labels.language) == "arabic"), "interface layout direction");
	command(window, IDM_SEARCH_REPLACE);
	auto *dialog = window.findChild<QDialog *>("findDialog");
	check(dialog && dialog->isVisible() && dialog->windowTitle() == labels.replace, "Replace dialog title");
	check(dialog->findChild<QTabBar *>()->tabText(3) == labels.projects, "missing translated tab falls back to English");
	command(window, IDM_SEARCH_FIND);
	auto *field = dialog->findChild<QComboBox *>("findWhat");
	check(field, "language-independent Find field");
	field->setEditText("fn");
	QPushButton *count = nullptr;
	for (auto *button : dialog->findChildren<QPushButton *>())
		if (button->text() == labels.count && button->isVisible())
			count = button;
	check(count, "localized Count button");
	count->click();
	const auto message = dialog->findChild<QLabel *>("findStatus")->text();
	if (!message.startsWith(labels.result))
		qFatal("Expected '%s', received '%s'", labels.result, qPrintable(message));
	dialog->reject();

	if (!qEnvironmentVariableIsSet("PREVIEW_SELECT_LANGUAGE"))
	{
		std::printf("PASS %s menus, Replace tabs, counted search and language preference\n", labels.language);
		qApp->quit();
		return;
	}
	const QString select = qEnvironmentVariable("PREVIEW_SELECT_LANGUAGE");
	const bool integrity = qgetenv("PREVIEW_INTEGRITY") == "1";
	const QByteArray target = targetLanguage(labels.language);
	const Labels *targetMenu = labelsFor(target);
	const PreferenceLabels *targetPreference = preferenceFor(target);
	check(targetMenu && targetPreference, "expectations exist for the switch target language");

	// The switch happens in the middle of real work: a dirty document in a
	// non-trivial encoding with undo history and a selection, cloned into the
	// second view. Nothing of it may be lost or reset by the retranslation.
	ScintillaEditBase *editor = nullptr;
	QString editedContent;
	if (integrity)
	{
		auto *mainTabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
		check(mainTabs, "main tab widget for the integrity setup");
		editor = qobject_cast<ScintillaEditBase *>(mainTabs->currentWidget());
		check(editor, "editor for the integrity setup");
		editor->setFocus();
		editor->send(SCI_REPLACESEL, 0, sptr_t("XYZ"));
		check(editor->send(SCI_GETMODIFY) && editor->send(SCI_CANUNDO), "dirty document with undo history before the switch");
		command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
		check(window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs")), "cloned into the second view before the switch");
		editor->send(SCI_SETSEL, 0, 3);
		editedContent = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));

		// Baseline in the startup (German) language, before any switch and before
		// the modal Preferences grabs the input: the toolbar's copy of the Save
		// caption and the TranslateID folder of the editor context menu.
		QString saveTip;
		for (auto *action : window.findChildren<QAction *>())
			if (action->data().toInt() == IDM_FILE_SAVE)
				saveTip = action->toolTip();
		check(saveTip == QStringLiteral("Speichern"), "Save tool tip in the startup language");
		QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
		QApplication::sendEvent(editor, &popup);
		qApp->processEvents();
		auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
		check(menu && menu->objectName() == QLatin1String("editorContextMenu"), "editor context menu opens before the switch");
		QString folderTitle;
		for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
			if (folderTitle.isEmpty() && !sub->title().isEmpty())
				folderTitle = sub->title();
		check(folderTitle == QStringLiteral("Alle Treffer hervorheben"), "TranslateID folder in the startup language");
		menu->hide();
		qApp->processEvents();
	}

	// Snapshot of every shortcut before the switch: the retranslation must not
	// gain, lose or alter a single binding.
	QHash<int, QString> shortcutsBefore;
	if (integrity)
		for (auto *action : window.findChildren<QAction *>())
			if (action->data().toInt() > 0)
				shortcutsBefore.insert(action->data().toInt(), action->shortcut().toString());

	QTimer::singleShot(0, [&window, select, target, targetMenu, targetPreference, integrity, editor, editedContent, shortcutsBefore, labels] {
		auto *preferences = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(preferences, "Preferences opens from the translated Settings menu");
		preferences->findChild<QListWidget *>()->setCurrentRow(0);
		auto *list = preferences->findChild<QComboBox *>("uiLanguage");
		check(list && list->isVisible(), "the General page has a language selector");
		const int index = list->findData(select);
		check(index >= 0, "the catalog or system language is selectable");
		if (integrity)
		{
			// Several consecutive switches: an intermediate language first —
			// the final one afterwards. Repeated rebuilds must not multiply
			// slots nor lose anything.
			const int intermediate = list->findData(QStringLiteral("english"));
			check(intermediate >= 0 && intermediate != index, "intermediate language for the repeated switch");
			list->setCurrentIndex(intermediate);
			check(window.menuBar()->actions().first()->text() == QLatin1String("&File"), "intermediate switch retranslates live");
			// The rebuild replaces the selector itself; the stale one is still
			// pending its deferred deletion, so let it die before re-fetching.
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created by the rebuild");
		}
		list->setCurrentIndex(index);

		// The IDC_COMBO_LOCALIZATION moment of the original, verified while the
		// dialog is still open: the menu bar already speaks the new language,
		// the Preferences title and its rebuilt category list follow, the page
		// row survives the in-place rebuild.
		if (window.menuBar()->actions().first()->text() != QString::fromUtf8(targetMenu->file))
			qFatal("Interface language: main menu retranslated live while Preferences is open — caption '%s' expected '%s' catalog '%s' combo '%s' idx %d",
				qPrintable(window.menuBar()->actions().first()->text()), targetMenu->file,
				qPrintable(NppUiLanguage::catalog().id), qPrintable(list->currentData().toString()), list->currentIndex());
		check(preferences->windowTitle() == QString::fromUtf8(targetPreference->title), "Preferences title retranslated live");
		auto *categories = preferences->findChild<QListWidget *>();
		check(categories && categories->item(0)->text() == QString::fromUtf8(targetPreference->global), "rebuilt category list in the new language");
		check(categories->currentRow() == 0, "the current page survives the rebuild");
		check(preferences->findChild<QComboBox *>("uiLanguage"), "the rebuilt General page still has the selector");
		preferences->accept();

		QTimer::singleShot(150, [&window, target, targetMenu, integrity, editor, editedContent, shortcutsBefore, labels] {
			// Menus keep every command and binding: same action count, same ids,
			// same shortcuts — and triggering one command fires exactly one slot.
			if (integrity)
			{
				// Per-id verification against the pre-switch snapshot: a command
				// that disappeared from the action tree or lost/changed its
				// binding fails individually and by name — never silently.
				QStringList broken;
				for (auto it = shortcutsBefore.constBegin(); it != shortcutsBefore.constEnd(); ++it)
				{
					QString after;
					bool present = false;
					for (auto *action : window.findChildren<QAction *>())
						if (action->data().toInt() == it.key())
						{
							present = true;
							after = action->shortcut().toString();
							break;
						}
					if (!present)
						broken.append(QStringLiteral("id %1 vanished").arg(it.key()));
					else if (after != it.value())
						broken.append(QStringLiteral("id %1 changed %2->%3").arg(it.key()).arg(it.value(), after));
				}
				int extra = 0;
				for (auto *action : window.findChildren<QAction *>())
					if (action->data().toInt() > 0 && !shortcutsBefore.contains(action->data().toInt()))
						++extra;
				if (extra)
					broken.append(QStringLiteral("%1 commands appeared").arg(extra));
				if (!broken.isEmpty())
					qFatal("Interface language: bindings broken by the switches: %s", qPrintable(broken.join(u';')));
				// The focus sits in the clone view after the split: count both
				// tab widgets — the new tab may land in either.
				auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
				auto *subTabs = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
				check(tabs && subTabs, "tab widgets for the slot check");
				const auto totalTabs = [&] { return tabs->count() + subTabs->count(); };
				const int before = totalTabs();
				command(window, IDM_FILE_NEW);
				check(totalTabs() == before + 1, "one trigger creates exactly one tab — no multiplied slots");
				command(window, IDM_FILE_CLOSE);
				check(totalTabs() == before, "the scratch tab closes again");

				// The work in progress is untouched: content, dirtiness, undo
				// depth, selection and both views of the clone.
				check(editor && editor->send(SCI_GETMODIFY), "document still dirty after the switch");
				check(editor->send(SCI_CANUNDO), "undo history survives the switch");
				const QString now = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
				check(now == editedContent, "document bytes unchanged by the switch");
				check(editor->send(SCI_GETSELECTIONSTART) == 0 && editor->send(SCI_GETSELECTIONEND) == 3, "selection survives the switch");
				check(window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs")), "the second view survives the switch");

				// The live retranslation of the running window reaches the
				// toolbar copies, the TranslateID folders of the editor context
				// menu and the Qt standard buttons of newly created dialogs.
				if (target == "russian")
				{
					QString saveTip;
					for (auto *action : window.findChildren<QAction *>())
						if (action->data().toInt() == IDM_FILE_SAVE)
							saveTip = action->toolTip();
					check(saveTip == QStringLiteral("Сохранить"), "Save tool tip retranslated live");
					auto *toolBar = window.findChild<QToolBar *>(QStringLiteral("editorToolBar"));
					check(toolBar, "editor toolbar present");
					bool namedButton = false;
					for (auto *button : toolBar->findChildren<QToolButton *>())
						if (button->accessibleName() == QStringLiteral("Сохранить"))
							namedButton = true;
					check(namedButton, "toolbar button accessible name retranslated live");
					check(!toolBar->windowTitle().isEmpty() && toolBar->windowTitle() != QStringLiteral("Toolbar"), "toolbar caption follows the catalog");

					if (editor)
					{
						QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
						QApplication::sendEvent(editor, &popup);
						qApp->processEvents();
						auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
						check(menu && menu->objectName() == QLatin1String("editorContextMenu"), "editor context menu reopens after the switch");
						QString folderTitle;
						for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
							if (folderTitle.isEmpty() && !sub->title().isEmpty())
								folderTitle = sub->title();
						check(folderTitle == QStringLiteral("Пометить все Совпадения"), "TranslateID folder retranslated live");
						menu->hide();
						qApp->processEvents();
					}

					QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel, &window);
					auto *cancelButton = box.button(QMessageBox::Cancel);
					check(cancelButton && NppUiLanguage::plainCaption(cancelButton->text()) == QStringLiteral("Отмена"),
						"Qt standard Cancel button of a new dialog in Russian");
				}
				// Saving writes the file and reports in the new language.
				command(window, IDM_FILE_SAVE);
				check(!editor->send(SCI_GETMODIFY), "save after the switch succeeds");
				const QString message = window.statusBar()->currentMessage();
				if (target == "russian")
				{
					check(message.contains(QStringLiteral("Файл сохранён")), "save confirmation in Russian on the status bar");
					std::printf("PASS %s menus, Replace tabs, counted search and live language switch\n", labels.language);

					// The reverse direction RU→EN through the same Preferences
					// path: every retranslated surface switches back. The timer
					// is armed before the trigger because exec() of the modal
					// dialog does not return until it closes.
					QTimer::singleShot(100, [&window, editor] {
						auto *back = qobject_cast<QDialog *>(QApplication::activeModalWidget());
						check(back, "Preferences reopens in the new language");
						back->findChild<QListWidget *>()->setCurrentRow(0);
						auto *combo = back->findChild<QComboBox *>("uiLanguage");
						check(combo, "language selector after reopening");
						const int englishIndex = combo->findData(QStringLiteral("english"));
						check(englishIndex >= 0, "english selectable for the reverse switch");
						combo->setCurrentIndex(englishIndex);
						check(window.menuBar()->actions().first()->text() == QLatin1String("&File"), "reverse switch retranslates the menu bar");
						back->accept();
						QTimer::singleShot(150, [&window, editor] {
							QString saveTip;
							for (auto *action : window.findChildren<QAction *>())
								if (action->data().toInt() == IDM_FILE_SAVE)
									saveTip = action->toolTip();
							check(saveTip == QLatin1String("Save"), "Save tool tip retranslated back to English");
							auto *toolBar = window.findChild<QToolBar *>(QStringLiteral("editorToolBar"));
							bool namedButton = false;
							for (auto *button : toolBar->findChildren<QToolButton *>())
								if (button->accessibleName() == QLatin1String("Save"))
									namedButton = true;
							check(namedButton, "toolbar button accessible name retranslated back");
							if (editor)
							{
								QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
								QApplication::sendEvent(editor, &popup);
								qApp->processEvents();
								auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
								check(menu, "editor context menu reopens after the reverse switch");
								QString folderTitle;
								for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
									if (folderTitle.isEmpty() && !sub->title().isEmpty())
										folderTitle = sub->title();
								check(folderTitle == QLatin1String("Style all occurrences of token"), "TranslateID folder retranslated back to English");
								menu->hide();
								qApp->processEvents();
							}
							QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel, &window);
							auto *cancelButton = box.button(QMessageBox::Cancel);
							check(cancelButton && NppUiLanguage::plainCaption(cancelButton->text()) == QLatin1String("Cancel"),
								"Qt standard Cancel button back in English");
							// The probe chain of documents.sh expects this run to
							// PERSIST the target language for the next launch:
							// restore it through the same combo — a third live
							// switch in the same session.
							QTimer::singleShot(100, [&window] {
								auto *restore = qobject_cast<QDialog *>(QApplication::activeModalWidget());
								check(restore, "Preferences reopens for the restore switch");
								restore->findChild<QListWidget *>()->setCurrentRow(0);
								auto *combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "language selector for the restore switch");
								const int russianIndex = combo->findData(QStringLiteral("russian"));
								check(russianIndex >= 0, "russian selectable for the restore switch");
								combo->setCurrentIndex(russianIndex);
								check(window.menuBar()->actions().first()->text() == QStringLiteral("&Файл"),
									"third consecutive switch retranslates the menu bar");
								restore->accept();
								std::printf("PASS reverse switch RU->EN: menus, toolbar, context folders, standard buttons\n");
								qApp->quit();
							});
							command(window, IDM_SETTING_PREFERENCE);
						});
					});
					command(window, IDM_SETTING_PREFERENCE);
					return;
				}
			}
			// The status bar panes speak the new language: the position pane of
			// the upstream statusbar-Ln-Col string.
			if (target == "russian")
			{
				QString paneText;
				for (auto *pane : window.statusBar()->findChildren<QLabel *>())
					paneText += pane->text() + u'|';
				check(paneText.contains(QStringLiteral("Стр:")) || paneText.contains(QStringLiteral("Кол:")), "status bar position pane in Russian");
			}
			std::printf("PASS %s menus, Replace tabs, counted search and live language switch\n", labels.language);
			qApp->quit();
		});
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void schedule()
{
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
				for (const auto &labels : cases)
					if (qEnvironmentVariable("PREVIEW_EXPECT_LANGUAGE") == labels.language)
					{
						verify(*window, labels);
						return;
					}
		qFatal("Missing editor or unknown language case");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
