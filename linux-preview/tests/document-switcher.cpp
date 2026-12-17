// Behavioural probe of the MISC Document Switcher (Ctrl+TAB) block of the
// original: the Enable/Enable MRU behaviour pair with its dependency and
// persistence, the task list popup spanning both views in MRU or tab order,
// the direct cyclic activation when the list is disabled, commit on Ctrl
// release, cancel paths and content preservation.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QKeyEvent>
#include <QListWidget>
#include <QMainWindow>
#include <QSettings>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

namespace
{

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Document switcher: %s", message);
}

QSettings settings()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
}

void command(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id && item->isEnabled())
		{
			item->trigger();
			qApp->processEvents();
			return;
		}
	qFatal("Document switcher: missing command %d", id);
}

QWidget *focused(QWidget *fallback)
{
	return QApplication::focusWidget() ? QApplication::focusWidget() : fallback;
}

void press(QWidget *target, int qtKey, Qt::KeyboardModifiers modifiers)
{
	QKeyEvent event(QEvent::KeyPress, qtKey, modifiers);
	QApplication::sendEvent(target, &event);
	qApp->processEvents();
}

void release(QWidget *target, int qtKey, Qt::KeyboardModifiers modifiers)
{
	QKeyEvent event(QEvent::KeyRelease, qtKey, modifiers);
	QApplication::sendEvent(target, &event);
	qApp->processEvents();
}

// One Ctrl+Tab step without releasing Ctrl, exactly like a user holding it.
void ctrlTab(QWidget *target, bool shift = false)
{
	press(target, Qt::Key_Tab, shift ? (Qt::ControlModifier | Qt::ShiftModifier) : Qt::ControlModifier);
	release(target, Qt::Key_Tab, shift ? (Qt::ControlModifier | Qt::ShiftModifier) : Qt::ControlModifier);
}

void ctrlRelease(QWidget *target)
{
	release(target, Qt::Key_Control, Qt::NoModifier);
}

QListWidget *switcherPopup(QTabWidget &tabs)
{
	for (auto *list : tabs.findChildren<QListWidget *>(QString(), Qt::FindDirectChildrenOnly))
		if (list->objectName() != "uiLanguage")
			return list;
	return nullptr;
}

ScintillaEditBase *pageAt(QTabWidget &tabs, int index)
{
	return qobject_cast<ScintillaEditBase *>(tabs.widget(index));
}

QByteArray contents(ScintillaEditBase *page)
{
	const auto length = page->send(SCI_GETLENGTH);
	QByteArray bytes(length, '\0');
	page->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(bytes.data()));
	return bytes;
}

void typeText(ScintillaEditBase *page, const QByteArray &bytes)
{
	page->send(SCI_ADDTEXT, bytes.size(), reinterpret_cast<sptr_t>(bytes.constData()));
}

// The full task-list interaction of the factory-default configuration: MRU
// ordering across one view, stepping in both directions, exactly one row per
// key press, commit on Ctrl release, Escape cancel and content preservation.
void stageBehavior(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 3, "third document created");

	// Deterministic activation history: activate tab 0, then 1, then 2.
	tabs->setCurrentIndex(0);
	qApp->processEvents();
	tabs->setCurrentIndex(1);
	qApp->processEvents();
	tabs->setCurrentIndex(2);
	qApp->processEvents();
	auto *doc0 = pageAt(*tabs, 0);
	auto *doc1 = pageAt(*tabs, 1);
	auto *doc2 = pageAt(*tabs, 2);
	check(doc0 && doc1 && doc2, "pages are scintilla editors");
	check(tabs->currentWidget() == doc2, "third document active");

	// Dirty content, caret and selection of the active document must survive
	// any amount of switching — the switcher never touches documents.
	typeText(doc2, "switcher-keep");
	doc2->send(SCI_SETSEL, 3, 9);
	const QByteArray before = contents(doc2);

	auto *target = focused(doc2);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "task list popup opens on Ctrl+Tab");
	check(popup->count() == 3, "popup lists every document of the view");
	// MRU ordering of the original: the active document first, then by
	// recency; the FIRST press already stands on the next document.
	const QString name0 = tabs->tabText(2).replace("&&", "&");
	const QString name1 = tabs->tabText(1).replace("&&", "&");
	const QString name2 = tabs->tabText(0).replace("&&", "&");
	check(popup->item(0)->text() == name0 && popup->item(1)->text() == name1 && popup->item(2)->text() == name2,
		"popup rows follow the MRU order exactly");
	check(popup->currentRow() == 1, "exactly one step for one Ctrl+Tab — no double processing");
	check(tabs->currentWidget() == doc2, "browsing never activates by itself");

	ctrlTab(target);
	check(popup->currentRow() == 2, "second step advances one more row");
	ctrlTab(target, true);
	check(popup->currentRow() == 1, "Ctrl+Shift+Tab steps back");
	// Arrow keys move the selection like the original list control.
	press(target, Qt::Key_Down, Qt::ControlModifier);
	check(popup->currentRow() == 2, "Ctrl+Down moves the selection down");
	press(target, Qt::Key_Up, Qt::ControlModifier);
	check(popup->currentRow() == 1, "Ctrl+Up moves the selection back up");

	ctrlRelease(target);
	check(!popup->isVisible(), "popup closes when Ctrl is released");
	check(tabs->currentWidget() == doc1, "Ctrl release commits the highlighted document");
	check(QApplication::focusWidget() && doc1->isAncestorOf(QApplication::focusWidget()), "focus lands in the committed document");
	check(contents(doc2) == before && doc2->send(SCI_GETCURRENTPOS) == 9 && doc2->send(SCI_GETANCHOR) == 3,
		"content, caret and anchor of the dirty document survive the switch");

	// The recency changed: doc1 is now the most recent, doc2 second.
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible() && popup->item(0)->text() == name1 && popup->item(1)->text() == name0,
		"the rebuilt list follows the new recency");
	check(popup->currentRow() == 1, "first press selects the previously active document");
	ctrlRelease(target);
	check(tabs->currentWidget() == doc2, "commit returns to the MRU-previous document");

	// Escape with Ctrl still held cancels the pending switch completely.
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "popup reopens");
	ctrlTab(target);
	check(popup->currentRow() == 2, "moved two rows down before cancelling");
	press(target, Qt::Key_Escape, Qt::ControlModifier);
	release(target, Qt::Key_Escape, Qt::ControlModifier);
	check(!popup->isVisible(), "Escape dismisses the popup");
	ctrlRelease(target);
	check(tabs->currentWidget() == doc2, "Escape never activates the highlighted document");

	// Input must not leak into the editor while the list absorbs the keyboard.
	const QByteArray cleanBefore = contents(doc2);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	press(target, Qt::Key_X, Qt::ControlModifier);
	release(target, Qt::Key_X, Qt::ControlModifier);
	ctrlRelease(target);
	check(contents(doc2) == cleanBefore, "no input reaches the document while the list is open");

	// A single document: nothing opens, nothing breaks. The clean startup
	// documents close without a prompt; the dirty one stays as the last tab.
	tabs->setCurrentWidget(doc0);
	qApp->processEvents();
	command(window, IDM_FILE_CLOSE);
	tabs->setCurrentWidget(doc1);
	qApp->processEvents();
	command(window, IDM_FILE_CLOSE);
	check(tabs->count() == 1 && tabs->currentWidget() == doc2, "only the dirty document remains");
	target = focused(doc2);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(!popup || !popup->isVisible(), "single document never opens the list");
	ctrlRelease(target);

	std::printf("PASS %s task list order, stepping, commit, cancel and preservation\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The unified list of the original spans both visible views; committing a
// document of the other view moves the activation there.
void stageCrossView(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && sub, "both tab widgets exist");
	check(main->count() == 2, "two startup documents in the main view");
	auto *doc0 = pageAt(*main, 0);
	auto *doc1 = pageAt(*main, 1);
	main->setCurrentWidget(doc0);
	qApp->processEvents();
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	qApp->processEvents();
	check(sub->isVisible() && sub->count() == 1, "clone opened in the sub view");
	auto *clone = pageAt(*sub, 0);
	check(clone, "clone editor exists");

	// Activate doc1 in the main view, so the MRU order is doc1, clone, ...
	main->setCurrentWidget(doc1);
	doc1->setFocus();
	qApp->processEvents();
	auto *target = focused(doc1);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(popup && popup->isVisible(), "popup opens for the active view");
	check(popup->count() == main->count() + sub->count(), "popup spans the documents of both views");
	ctrlRelease(target);
	// The clone was activated before doc1, so the first MRU row after doc1 is
	// the clone in the sub view: committing it must move the activation.
	check(sub->currentWidget() == clone && QApplication::focusWidget() && clone->isAncestorOf(QApplication::focusWidget()),
		"committing a document of the other view switches the activation there");

	std::printf("PASS %s unified cross-view list and activation\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Enable MRU behaviour unchecked: the ordering is the tab order of the
// original — current view first — and the initial row is the tab-order
// neighbour of the active document.
void stageTabOrder(QMainWindow &window)
{
	check(!settings().value("DocumentSwitcherMRU", true).toBool(), "MRU seeded off");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	auto *doc0 = pageAt(*tabs, 0);
	tabs->setCurrentIndex(0);
	qApp->processEvents();
	const QString name0 = tabs->tabText(0).replace("&&", "&");
	const QString name1 = tabs->tabText(1).replace("&&", "&");
	const QString name2 = tabs->tabText(2).replace("&&", "&");
	auto *target = focused(doc0);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "popup opens with MRU disabled");
	check(popup->item(0)->text() == name0 && popup->item(1)->text() == name1 && popup->item(2)->text() == name2,
		"rows follow the tab order, not the recency");
	check(popup->currentRow() == 1, "initial row is the tab-order neighbour");
	ctrlTab(target);
	check(popup->currentRow() == 2, "steps follow the tab order");
	ctrlTab(target);
	check(popup->currentRow() == 0, "stepping wraps around the tab order");
	ctrlRelease(target);
	check(tabs->currentWidget() == pageAt(*tabs, 0), "committed the wrapped row");
	std::printf("PASS %s tab-order listing with MRU disabled\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Enable unchecked: no popup at all — activateNextDoc of the original, a
// direct cyclic step per press, wrapping into the other visible view.
void stageDirect(QMainWindow &window)
{
	check(!settings().value("DocumentSwitcher", true).toBool(), "switcher seeded off");
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	auto *doc0 = pageAt(*main, 0);
	auto *doc1 = pageAt(*main, 1);
	auto *doc2 = pageAt(*main, 2);
	main->setCurrentIndex(0);
	qApp->processEvents();
	auto *target = focused(doc0);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(!popup || !popup->isVisible(), "no popup with the task list disabled");
	check(main->currentWidget() == doc1, "first Ctrl+Tab activates the next document directly");
	ctrlTab(target);
	check(main->currentWidget() == doc2, "second press advances again");
	ctrlTab(target);
	check(main->currentWidget() == doc0, "wrapping returns to the first document");
	ctrlTab(target, true);
	check(main->currentWidget() == doc2, "Ctrl+Shift+Tab steps backwards");
	ctrlRelease(target);

	// Cross-view wrap of activateNextDoc: forward past the last tab moves
	// into the other visible view.
	main->setCurrentWidget(doc0);
	qApp->processEvents();
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	qApp->processEvents();
	check(sub->isVisible() && sub->count() == 1, "clone opened in the sub view");
	main->setCurrentWidget(doc2);
	doc2->setFocus();
	qApp->processEvents();
	target = focused(doc2);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	check(sub->currentIndex() == 0 && QApplication::focusWidget() && sub->widget(0)->isAncestorOf(QApplication::focusWidget()),
		"wrapping forward crosses into the sub view");
	ctrlRelease(target);

	std::printf("PASS %s direct cyclic activation without the task list\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The MISC preferences block: exact captions of the original in EN/RU, both
// factory defaults checked, the Enable/MRU dependency of preferenceDlg.cpp
// and persistence into the profile.
void stagePrefs(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	QTimer::singleShot(0, [&window, russian] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		qApp->processEvents();
		auto *enable = dialog->findChild<QCheckBox *>("docSwitcherEnable");
		auto *mru = dialog->findChild<QCheckBox *>("docSwitcherMRU");
		check(enable && mru, "both switcher checkboxes exist");
		const QString groupTitle = russian ? QStringLiteral("Переключение Документов  (Ctrl+TAB)") : QStringLiteral("Document Switcher (Ctrl+TAB)");
		const QString enableText = russian ? QStringLiteral("Отображать список") : QStringLiteral("Enable");
		const QString mruText = russian ? QStringLiteral("Выстроить список по мере использ.") : QStringLiteral("Enable MRU behaviour");
		auto *group = qobject_cast<QGroupBox *>(enable->parentWidget());
		check(group && group->title() == groupTitle, "group box caption matches the original catalog");
		check(enable->text() == enableText && mru->text() == mruText, "checkbox captions match the original catalog");
		check(enable->isChecked() && mru->isChecked() && mru->isEnabled(), "factory defaults: both checked, MRU enabled");

		// The original dependency: unchecking Enable clears and disables MRU;
		// re-enabling does not bring the check back.
		enable->click();
		qApp->processEvents();
		check(!mru->isChecked() && !mru->isEnabled(), "unchecking Enable clears and disables MRU");
		check(!settings().value("DocumentSwitcher", true).toBool() && !settings().value("DocumentSwitcherMRU", true).toBool(),
			"both settings persist immediately");
		enable->click();
		qApp->processEvents();
		check(mru->isEnabled() && !mru->isChecked(), "re-enabling does not restore the MRU check");
		mru->click();
		qApp->processEvents();
		check(settings().value("DocumentSwitcherMRU", false).toBool(), "MRU choice persists immediately");
		dialog->accept();
		qApp->processEvents();

		// Live application of the original: the list is enabled again, and
		// the very next Ctrl+Tab uses it without a restart.
		auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
		check(tabs && tabs->count() >= 2, "documents present");
		auto *target = focused(tabs->currentWidget());
		press(target, Qt::Key_Control, Qt::ControlModifier);
		ctrlTab(target);
		auto *popup = switcherPopup(*tabs);
		check(popup && popup->isVisible(), "re-enabled task list applies live");
		ctrlRelease(target);
		std::printf("PASS %s preferences block captions, dependency, persistence, live apply\n",
			qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
		std::fflush(stdout);
		std::exit(0);
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_SWITCHER_STAGE");
	if (stage == "behavior") stageBehavior(window);
	else if (stage == "crossview") stageCrossView(window);
	else if (stage == "taborder") stageTabOrder(window);
	else if (stage == "direct") stageDirect(window);
	else if (stage == "prefs") stagePrefs(window);
	else qFatal("Document switcher: unknown stage %s", stage.toUtf8().constData());
}

void schedule()
{
	QTimer::singleShot(1500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("Document switcher: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
