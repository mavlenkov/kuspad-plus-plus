#include "menuCmdID.h"
#include "ui-language.h"
#include "navigation.h"
#include "ScintillaEditBase.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QMenu>
#include <QMessageBox>
#include <QToolBar>
#include <QToolButton>
#include <QLabel>
#include <QLineEdit>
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
	// The dialog state captured across the timers: the dialogs themselves are
	// created once and only retranslated in place, so the pointers stay valid
	// for the whole scenario.
	QDialog *findDialog = nullptr;
	NppNavigation *navigation = nullptr;
	QComboBox *findWhat = nullptr;
	QLineEdit *targetInput = nullptr;
	QString countStatusBefore;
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
	if (integrity)
	{
		// The two modeless dialogs of changeFindReplaceDlgLang/changeDlgLang of
		// the original: both open with real user input in the startup (German)
		// language — Find on the Replace tab with needle/replacement/filter/
		// directory/checkbox state, Go To with a typed target and caret.
		command(window, IDM_SEARCH_FIND);
		findDialog = window.findChild<QDialog *>(QStringLiteral("findDialog"));
		check(findDialog && findDialog->isVisible(), "Find dialog open before the switch");
		findWhat = findDialog->findChild<QComboBox *>(QStringLiteral("findWhat"));
		auto *replaceWith = findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"));
		auto *filters = findDialog->findChild<QComboBox *>(QStringLiteral("findFilters"));
		auto *directory = findDialog->findChild<QComboBox *>(QStringLiteral("findDirectory"));
		auto *matchCase = findDialog->findChild<QCheckBox *>(QStringLiteral("matchCase"));
		auto *findTabs = findDialog->findChild<QTabBar *>();
		check(findWhat && replaceWith && filters && directory && matchCase && findTabs, "Find dialog input controls");
		findWhat->setEditText(QStringLiteral("needle"));
		findWhat->lineEdit()->setCursorPosition(3);
		replaceWith->setEditText(QStringLiteral("Ersatz"));
		filters->setEditText(QStringLiteral("*.cpp *.h"));
		directory->setEditText(QStringLiteral("/tmp/stage88"));
		matchCase->setChecked(true);
		findTabs->setCurrentIndex(1);
		check(findDialog->windowTitle() == QStringLiteral("Ersetzen"), "Replace tab caption in the startup language");
		// A count executed before the switch: writes needle into the field
		// history and leaves a German status line that must survive verbatim.
		// After the last tab switch on purpose: setTab of the original clears
		// the status line, so only a count after it tests the switch itself.
		findDialog->findChild<QPushButton *>(QStringLiteral("countAll"))->click();
		countStatusBefore = findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text();
		check(!countStatusBefore.isEmpty(), "counted search status recorded before the switch");
		check(findTabs->tabText(0) == QStringLiteral("Suchen") && findTabs->tabText(1) == QStringLiteral("Ersetzen")
			&& findTabs->tabText(2) == QStringLiteral("In Dateien suchen") && findTabs->tabText(3) == QStringLiteral("In Projekten suchen")
			&& findTabs->tabText(4) == QStringLiteral("Hervorheben"), "all five tab captions in the startup language");
		command(window, IDM_SEARCH_GOTOLINE);
		for (auto *child : window.findChildren<QDialog *>())
			if (auto *nav = dynamic_cast<NppNavigation *>(child))
				navigation = nav; // no Q_OBJECT in the class: dynamic_cast instead of findChild
		check(navigation && navigation->isVisible(), "Go To dialog open before the switch");
		check(navigation->windowTitle() == QStringLiteral("Gehe zu"), "Go To title in the startup language");
		for (auto *field : navigation->findChildren<QLineEdit *>())
			if (!field->isReadOnly())
				targetInput = field;
		check(targetInput, "Go To target input");
		targetInput->setText(QStringLiteral("12"));
		targetInput->setCursorPosition(2);
		// Offset mode armed before the switches: the mode radios are runtime
		// state the retranslation must never reset.
		bool armedOffset = false;
		for (auto *radio : navigation->findChildren<QRadioButton *>())
			if (NppUiLanguage::plainCaption(radio->text()) == QStringLiteral("Zeichen"))
			{
				radio->click();
				armedOffset = radio->isChecked();
			}
		check(armedOffset, "offset mode armed before the switch");
	}

	// Snapshot of every shortcut before the switch: the retranslation must not
	// gain, lose or alter a single binding.
	QHash<int, QString> shortcutsBefore;
	if (integrity)
		for (auto *action : window.findChildren<QAction *>())
			if (action->data().toInt() > 0)
				shortcutsBefore.insert(action->data().toInt(), action->shortcut().toString());

	QTimer::singleShot(0, [&window, select, target, targetMenu, targetPreference, integrity, editor, editedContent, shortcutsBefore, labels, findDialog, navigation, findWhat, targetInput, countStatusBefore] {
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
			check(navigation->windowTitle() == QLatin1String("Go to..."), "Go To retranslated at the intermediate EN switch");
			check(findDialog->findChild<QTabBar *>()->tabText(0) == QLatin1String("Find"), "Find tab retranslated at the intermediate EN switch");
			check(findDialog->windowTitle() == QLatin1String("Replace"), "empty EN title attribute: open dialog caption follows the current tab");
			// Second intermediate switch EN->DE on the open dialog: the non-empty
			// dialog/Find/@title of the catalog wins over the tab captions —
			// the changeDlgLang rule of localization.cpp:1253-1257.
			const int germanIndex = list->findData(QStringLiteral("german"));
			check(germanIndex >= 0, "german selectable for the title-attribute switch");
			list->setCurrentIndex(germanIndex);
			check(findDialog->windowTitle() == QStringLiteral("Suchen und ersetzen"), "DE title attribute wins on the open dialog");
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created after the german switch");
			// The rebuild replaces the selector itself; the stale one is still
			// pending its deferred deletion, so let it die before re-fetching.
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created by the rebuild");
		}
		preferences->setFocus();
		auto *focusBefore = QApplication::focusWidget();
		list->setCurrentIndex(index);
		check(QApplication::focusWidget() == focusBefore, "the live switch itself does not move the focus");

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

		QTimer::singleShot(150, [&window, target, targetMenu, integrity, editor, editedContent, shortcutsBefore, labels, findDialog, navigation, findWhat, targetInput, countStatusBefore] {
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

					// changeFindReplaceDlgLang/changeDlgLang of the original: the two
					// open modeless dialogs retranslated in place — captions, input,
					// caret positions, flags, visibility and the current tab intact.
					check(navigation->isVisible() && navigation->windowTitle() == QStringLiteral("Перейти к..."), "open Go To retranslated live");
					QRadioButton *lineRadioRu = nullptr, *offsetRadioRu = nullptr;
					for (auto *radio : navigation->findChildren<QRadioButton *>())
					{
						if (radio->text() == QStringLiteral("Строка"))
							lineRadioRu = radio;
						if (radio->text() == QStringLiteral("Символ"))
							offsetRadioRu = radio;
					}
					check(lineRadioRu && offsetRadioRu, "Go To mode radios retranslated live");
					check(offsetRadioRu->isChecked(), "offset mode survives the switch");
					QPushButton *goButton = nullptr;
					for (auto *button : navigation->findChildren<QPushButton *>())
						if (NppUiLanguage::plainCaption(button->text()) == QStringLiteral("Вперед!"))
							goButton = button;
					check(goButton, "Go button retranslated live");
					check(targetInput->text() == QStringLiteral("12") && targetInput->cursorPosition() == 2, "Go To input and caret survive the switch");
					check(findDialog->isVisible(), "Find visibility survives the switch");
					auto *findTabs = findDialog->findChild<QTabBar *>();
					check(findTabs->tabText(0) == QStringLiteral("Найти") && findTabs->tabText(1) == QStringLiteral("Замена")
						&& findTabs->tabText(2) == QStringLiteral("Найти в файлах") && findTabs->tabText(3) == QStringLiteral("Найти в Проектах")
						&& findTabs->tabText(4) == QStringLiteral("Пометки"), "all five tabs retranslated live");
					check(findTabs->currentIndex() == 1 && findDialog->windowTitle() == QStringLiteral("Замена"), "current tab and window title survive the switch");
					check(findWhat->currentText() == QStringLiteral("needle") && findWhat->lineEdit()->cursorPosition() == 3, "find input and caret survive the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"))->currentText() == QStringLiteral("Ersatz"), "replace input survives the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("findFilters"))->currentText() == QStringLiteral("*.cpp *.h"), "filters input survives the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("findDirectory"))->currentText() == QStringLiteral("/tmp/stage88"), "directory input survives the switch");
					check(findDialog->findChild<QCheckBox *>(QStringLiteral("matchCase"))->isChecked(), "match case flag survives the switch");
					auto *nextButton = findDialog->findChild<QPushButton *>(QStringLiteral("findNext"));
					check(nextButton && NppUiLanguage::plainCaption(nextButton->text()) == QStringLiteral("Найти Далее"), "Find Next retranslated live");
					auto *countButton = findDialog->findChild<QPushButton *>(QStringLiteral("countAll"));
					check(countButton && NppUiLanguage::plainCaption(countButton->text()) == QStringLiteral("Подсчитать"), "Count retranslated live");

					// The status of the count executed before the switch is a
					// result, not a caption: it survives verbatim in the startup
					// language instead of being re-written or cleared.
					check(findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text() == countStatusBefore,
						"executed count status survives the switch verbatim");
					// The accessible name of Find Next is the stable meaningful
					// id-1 caption in both direction modes — never the bare arrow
					// of the split-mode caption (Russian 1723 is literally "▼").
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name without the arrow");
					auto *twoDirections = findDialog->findChild<QCheckBox *>(QStringLiteral("twoFindButtons"));
					check(twoDirections, "two-buttons toggle present");
					twoDirections->setChecked(true);
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name stable in the split mode");
					twoDirections->setChecked(false);
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name stable back in the single mode");

					// Repeated work after the switch: a counted search reports in the
					// new language, Go To navigates and clears its input on accept.
					lineRadioRu->click();
					check(lineRadioRu->isChecked(), "line mode selectable after the switch");
					findTabs->setCurrentIndex(0);
					findWhat->setEditText(QStringLiteral("fn"));
					countButton->click();
					check(findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text().startsWith(QStringLiteral("Подсчёт: 2")),
						"counted search reports in Russian after the switch");
					targetInput->setText(QStringLiteral("2"));
					goButton->click();
					check(!navigation->isVisible() && targetInput->text().isEmpty(), "Go To accepts and clears input after the switch");
					check(editor->send(SCI_LINEFROMPOSITION, editor->send(SCI_GETCURRENTPOS)) == 1, "Go To navigates to the line after the switch");
					const QString afterGoto = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
					check(afterGoto == editedContent, "document bytes unchanged by the post-switch navigation");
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
					findDialog->reject();
					check(!findDialog->isVisible() && !navigation->isVisible(), "both dialogs hidden for the hidden-dialog switch");
					QTimer::singleShot(100, [&window, editor, navigation, findDialog, findWhat] {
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
						QTimer::singleShot(150, [&window, editor, navigation, findDialog, findWhat] {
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
							// The hidden dialogs retranslated in place: captions
							// follow English while the widgets were never shown,
							// the field input is exactly what the user left.
							check(!navigation->isVisible() && navigation->windowTitle() == QLatin1String("Go to..."), "hidden Go To retranslated in place");
							bool lineRadio = false, offsetRadio = false;
							for (auto *radio : navigation->findChildren<QRadioButton *>())
							{
								lineRadio |= NppUiLanguage::plainCaption(radio->text()) == QLatin1String("Line");
								offsetRadio |= NppUiLanguage::plainCaption(radio->text()) == QLatin1String("Offset");
							}
							check(lineRadio && offsetRadio, "hidden Go To radios retranslated in place");
							check(!findDialog->isVisible() && findDialog->findChild<QTabBar *>()->tabText(0) == QLatin1String("Find"),
								"hidden Find retranslated in place");
							check(findDialog->windowTitle() == QLatin1String("Find"), "hidden EN caption follows the current tab");
							check(findWhat->currentText() == QStringLiteral("fn"), "hidden find input preserved");
							check(findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"))->currentText() == QStringLiteral("Ersatz"),
								"hidden replace input preserved");
							auto *nextEn = findDialog->findChild<QPushButton *>(QStringLiteral("findNext"));
							check(nextEn && NppUiLanguage::plainCaption(nextEn->text()) == QLatin1String("Find Next"), "Find Next back in English while hidden");
							// Reopened after the hidden switch: visible, English, and
							// the find history still offers the earlier needle entry.
							command(window, IDM_SEARCH_GOTOLINE);
							check(navigation->isVisible() && navigation->windowTitle() == QLatin1String("Go to..."), "Go To reopens in English");
							bool fnInHistory = false, needleInHistory = false;
							for (int i = 0; i < findWhat->count(); ++i)
							{
								fnInHistory |= findWhat->itemText(i) == QStringLiteral("fn");
								needleInHistory |= findWhat->itemText(i) == QStringLiteral("needle");
							}
							check(fnInHistory, "find history of the counted search survives the switches");
							check(needleInHistory, "history recorded before the switches survives them");
							QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel, &window);
							auto *cancelButton = box.button(QMessageBox::Cancel);
							check(cancelButton && NppUiLanguage::plainCaption(cancelButton->text()) == QLatin1String("Cancel"),
								"Qt standard Cancel button back in English");
							// The probe chain of documents.sh expects this run to
							// PERSIST the target language for the next launch:
							// restore it through the same combo — a third live
							// switch in the same session.
							QTimer::singleShot(100, [&window, navigation, findDialog] {
								auto *restore = qobject_cast<QDialog *>(QApplication::activeModalWidget());
								check(restore, "Preferences reopens for the restore switch");
								restore->findChild<QListWidget *>()->setCurrentRow(0);
								auto *combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "language selector for the restore switch");
								// The hidden-dialog title rule in both directions:
								// EN->DE applies the non-empty catalog title, DE->EN
								// returns to the current tab caption.
								const int germanIndex = combo->findData(QStringLiteral("german"));
								check(germanIndex >= 0, "german selectable for the hidden title switch");
								combo->setCurrentIndex(germanIndex);
								check(findDialog->windowTitle() == QStringLiteral("Suchen und ersetzen"), "hidden EN->DE applies the title attribute");
								qApp->processEvents();
								combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "selector re-created after the hidden german switch");
								const int englishIndex = combo->findData(QStringLiteral("english"));
								check(englishIndex >= 0, "english selectable for the hidden reverse title switch");
								combo->setCurrentIndex(englishIndex);
								check(findDialog->windowTitle() == QLatin1String("Find"), "hidden DE->EN returns to the tab caption");
								qApp->processEvents();
								combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "selector re-created after the hidden english switch");
								const int russianIndex = combo->findData(QStringLiteral("russian"));
								check(russianIndex >= 0, "russian selectable for the restore switch");
								combo->setCurrentIndex(russianIndex);
								check(findDialog->windowTitle() == QStringLiteral("Найти"), "final hidden switch returns the Russian tab caption");
								check(window.menuBar()->actions().first()->text() == QStringLiteral("&Файл"),
									"third consecutive switch retranslates the menu bar");
								check(navigation->windowTitle() == QStringLiteral("Перейти к..."), "third switch retranslates Go To back to Russian");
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
