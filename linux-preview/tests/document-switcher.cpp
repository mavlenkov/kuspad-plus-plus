// Behavioural probe of the MISC Document Switcher (Ctrl+TAB) block of the
// original: the Enable/Enable MRU behaviour pair with its dependency and
// persistence, the task list popup spanning both views in MRU or tab order,
// the direct cyclic activation when the list is disabled, commit on Ctrl
// release, cancel paths and content preservation.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QApplication>
#include <QAbstractButton>
#include <QCheckBox>
#include <QDir>
#include <QMouseEvent>
#include <QTabBar>
#include <QWheelEvent>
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
	const QString name0 = tabs->tabToolTip(2);
	const QString name1 = tabs->tabToolTip(1);
	const QString name2 = tabs->tabToolTip(0);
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

	// The clone shares the recency tag of doc0 — among equal tags the active
	// view comes first, so while the main representation exists it always
	// outranks the clone in the main view's list. Close it (inactive close
	// through the tab button): the document itself survives in the sub view.
	auto *group = main->tabBar()->tabButton(0, QTabBar::RightSide);
	auto *close = group ? group->findChild<QAbstractButton *>("tabCloseButton") : nullptr;
	check(close, "close button of doc0");
	close->click();
	qApp->processEvents();
	check(main->count() == 1 && sub->count() == 1, "only the sub representation of doc0 remains");

	// Activate doc1 in the main view: the MRU order is doc1, then the clone —
	// the first row after the current document belongs to the OTHER view.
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
	const QString name0 = tabs->tabToolTip(0);
	const QString name1 = tabs->tabToolTip(1);
	const QString name2 = tabs->tabToolTip(2);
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


// fileClose of the original with _styleMRU: closing the active document
// activates the most recently used one of the SAME view — while closing an
// inactive tab changes no activation at all.
void stageCloseMru(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 4, "A B C D present");
	auto *a = pageAt(*tabs, 0);
	auto *b = pageAt(*tabs, 1);
	auto *c = pageAt(*tabs, 2);
	auto *d = pageAt(*tabs, 3);
	// Controlled recency: C, then A — everything else is older.
	tabs->setCurrentWidget(c);
	qApp->processEvents();
	tabs->setCurrentWidget(a);
	qApp->processEvents();
	check(tabs->currentWidget() == a, "A active");
	command(window, IDM_FILE_CLOSE);
	check(tabs->count() == 3 && tabs->currentWidget() == c,
		"closing the active document activates the MRU candidate of the same view, not the neighbour");

	// Inactive close through the tab close button: the activation stays put.
	auto *group = tabs->tabBar()->tabButton(tabs->count() - 1, QTabBar::RightSide);
	auto *close = group ? group->findChild<QAbstractButton *>("tabCloseButton") : nullptr;
	check(close, "close button of the inactive last tab exists");
	auto *before = tabs->currentWidget();
	close->click();
	qApp->processEvents();
	check(tabs->count() == 2 && tabs->currentWidget() == before,
		"closing an inactive tab never moves the activation");
	(void)b; (void)d;
	std::printf("PASS %s MRU close activation and inactive close\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The same closing with Enable MRU behaviour cleared — but the task list
// itself still enabled: Notepad_plus.cpp:4992 — the neighbour on the RIGHT
// activates, closing the last tab falls back to the left one.
void stageCloseTabOrder(QMainWindow &window)
{
	check(settings().value("DocumentSwitcher", true).toBool(), "task list itself stays enabled");
	check(!settings().value("DocumentSwitcherMRU", true).toBool(), "MRU seeded off");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	command(window, IDM_FILE_NEW);
	auto *a = pageAt(*tabs, 0);
	auto *b = pageAt(*tabs, 1);
	auto *c = pageAt(*tabs, 2);
	// The same misleading recency as in the acceptance scenario: visit C,
	// then A — with MRU off the recency must not matter at all.
	tabs->setCurrentWidget(c);
	qApp->processEvents();
	tabs->setCurrentWidget(a);
	qApp->processEvents();
	command(window, IDM_FILE_CLOSE);
	check(tabs->count() == 3 && tabs->currentWidget() == b,
		"closing A with MRU off activates the right neighbour B, not the recent C");
	// Closing the LAST tab falls back to the left neighbour.
	tabs->setCurrentIndex(tabs->count() - 1);
	qApp->processEvents();
	auto *last = pageAt(*tabs, tabs->count() - 1);
	auto *left = pageAt(*tabs, tabs->count() - 2);
	check(tabs->currentWidget() == last, "last tab active");
	command(window, IDM_FILE_CLOSE);
	check(tabs->currentWidget() == left, "closing the last tab activates the left neighbour");
	std::printf("PASS %s tab-order close activation with MRU off\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The recent tag of the original lives on the shared Buffer: main A B with
// the clone of B in the sub view — visiting A and then the main B puts BOTH
// representations of B at the top, the active view first, so the first
// Ctrl+Tab row after the current one is the clone — not A.
void stageCloneRecency(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "startup documents A B in the main view");
	auto *a = pageAt(*main, 0);
	auto *b = pageAt(*main, 1);
	main->setCurrentWidget(b);
	qApp->processEvents();
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	qApp->processEvents();
	check(sub->isVisible() && sub->count() == 1, "clone of B in the sub view");
	auto *clone = pageAt(*sub, 0);
	// Visit A, then the main representation of B.
	main->setCurrentWidget(a);
	a->setFocus();
	qApp->processEvents();
	main->setCurrentWidget(b);
	b->setFocus();
	qApp->processEvents();
	auto *target = focused(b);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(popup && popup->isVisible() && popup->count() == 3, "popup lists both representations and A");
	ctrlRelease(target);
	check(sub->currentWidget() == clone && QApplication::focusWidget() && clone->isAncestorOf(QApplication::focusWidget()),
		"Ctrl+Tab selects the sub-view clone of the just activated document, not A");
	// The representations share one document: edits in the clone are edits
	// of B, and closing the clone keeps both content and recency identity.
	typeText(clone, "shared-b");
	qApp->processEvents();
	check(contents(b) == contents(clone), "clone edits reach the same document");
	const QByteArray sharedBefore = contents(b);
	command(window, IDM_FILE_CLOSE);
	qApp->processEvents();
	check(main->indexOf(b) >= 0 && contents(b) == sharedBefore,
		"closing the clone representation keeps the document in the main view");
	std::printf("PASS %s clone-shared recency tag across views\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// TaskListDlg.cpp:171,228 — the rows carry the full path of the document:
// same-named files of different directories stay distinguishable, ampersands
// and Unicode survive verbatim, untitled documents show their real name.
void stageRows(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two same-named startup documents");
	const QString path0 = tabs->tabToolTip(0);
	const QString path1 = tabs->tabToolTip(1);
	check(path0 != path1 && path0.endsWith(QStringLiteral("samé&n.txt")) && path1.endsWith(QStringLiteral("samé&n.txt")),
		"fixtures are same-named files of different directories");
	auto *target = focused(pageAt(*tabs, 0));
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*tabs);
	check(popup && popup->isVisible() && popup->count() == 2, "popup lists both documents");
	const QString row0 = popup->item(0)->text();
	const QString row1 = popup->item(1)->text();
	check(row0 != row1, "same-named rows differ by directory");
	check((row0 == path0 && row1 == path1) || (row0 == path1 && row1 == path0),
		"rows are the verbatim full paths of the documents");
	check(row0.contains('/') && row0.contains('&') && row0.contains(QStringLiteral("é")),
		"the row is a full path with the ampersand and Unicode verbatim");
	ctrlRelease(target);

	// An untitled document shows its real name, not a path.
	command(window, IDM_FILE_NEW);
	qApp->processEvents();
	const int untitled = tabs->count() - 1;
	tabs->setCurrentIndex(untitled);
	qApp->processEvents();
	target = focused(pageAt(*tabs, untitled));
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	const QString untitledName = tabs->tabToolTip(untitled);
	bool untitledRow = false;
	for (int row = 0; row < popup->count(); ++row)
		if (popup->item(row)->text() == untitledName)
			untitledRow = true;
	check(!untitledName.contains('/') && untitledRow, "untitled document row is its real name");
	ctrlRelease(target);

	// Reordering the tabs keeps every row resolved to the right page.
	tabs->tabBar()->moveTab(0, 1);
	qApp->processEvents();
	target = focused(tabs->currentWidget());
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible() && popup->count() == 3, "rows rebuild after the reorder");
	ctrlRelease(target);
	check(tabs->currentWidget() != nullptr, "commit after reorder still activates a live document");
	std::printf("PASS %s full-path rows, same names, ampersand, untitled, reorder\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The modal absorption of the original: while the list is open a click past
// it is eaten — it must not close or activate anything underneath — and the
// wheel moves the selection only inside the owner window.
void stageInputModal(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 3, "three documents");
	tabs->setCurrentIndex(2);
	qApp->processEvents();
	auto *target = focused(tabs->currentWidget());

	// Clicking the close button of another tab while the list is open must
	// not close anything — the press only dismisses the list.
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "popup open");
	auto *group = tabs->tabBar()->tabButton(0, QTabBar::RightSide);
	auto *close = group ? group->findChild<QAbstractButton *>("tabCloseButton") : nullptr;
	check(close, "close button of the first tab");
	const QPoint center = close->rect().center();
	QMouseEvent pressEvent(QEvent::MouseButtonPress, center, close->mapToGlobal(center), Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
	QApplication::sendEvent(close, &pressEvent);
	qApp->processEvents();
	check(tabs->count() == 3, "the eaten click never reaches the close button");
	check(!popup->isVisible(), "the click dismisses the list");
	ctrlRelease(target);
	check(tabs->currentIndex() == 2, "no activation changed underneath");

	// The wheel moves the selection inside the owner window…
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible() && popup->currentRow() == 1, "popup reopened on row one");
	auto *page = pageAt(*tabs, 2);
	QWheelEvent wheelInWindow(page->rect().center(), page->mapToGlobal(page->rect().center()),
		QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
	QApplication::sendEvent(page, &wheelInWindow);
	qApp->processEvents();
	check(popup->currentRow() == 0, "wheel inside the owner window moves the selection");

	// …but nothing is absorbed out of another window of the application.
	// The dialog never shows: showing it would deactivate the main window
	// and dismiss the list for an unrelated reason — direct delivery still
	// exercises exactly the filter branch of the foreign window.
	QDialog otherWindow;
	QWheelEvent wheelOutside(QPoint(20, 20), QPoint(200, 200),
		QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
	QApplication::sendEvent(&otherWindow, &wheelOutside);
	qApp->processEvents();
	check(popup->isVisible() && popup->currentRow() == 0, "wheel in another window is not absorbed");
	// The list is still alive: the wheel inside the owner window keeps working.
	QApplication::sendEvent(page, &wheelInWindow);
	qApp->processEvents();
	check(popup->currentRow() == 2, "wheel inside the owner window moves the selection down again");
	ctrlRelease(target);
	std::printf("PASS %s modal clicks and window-scoped wheel\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}


// Shared fixture of the two-view stages: main [A, B, C] and an independent
// untitled D alone in the sub view. The clone of A ferries the activation
// into the sub view so that IDM_FILE_NEW creates D there; the clone then
// closes through its tab button without moving anything.
void buildTwoViews(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	check(main.count() == 2, "two startup documents in the main view");
	command(window, IDM_FILE_NEW);
	check(main.count() == 3, "main A B C");
	main.setCurrentIndex(0);
	qApp->processEvents();
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	qApp->processEvents();
	check(sub.isVisible() && sub.count() == 1, "clone ferried into the sub view");
	command(window, IDM_FILE_NEW);
	check(sub.count() == 2, "independent D created in the active sub view");
	auto *group = sub.tabBar()->tabButton(0, QTabBar::RightSide);
	auto *close = group ? group->findChild<QAbstractButton *>("tabCloseButton") : nullptr;
	check(close, "close button of the ferry clone");
	close->click();
	qApp->processEvents();
	check(sub.count() == 1, "only the independent D remains in the sub view");
	// Return the activation to the main view and establish a known recency:
	// B most recent, then C, then A — and D of the sub view at the very
	// bottom, so that every later recency assertion discriminates.
	pageAt(main, 1)->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	main.setCurrentIndex(0);
	qApp->processEvents();
	main.setCurrentIndex(2);
	qApp->processEvents();
	main.setCurrentIndex(1);
	qApp->processEvents();
	check(main.currentIndex() == 1, "B is the current tab of the main view");
}

void mouseClick(QWidget *target, const QPoint &pos, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
	const auto global = target->mapToGlobal(pos);
	QMouseEvent pressEvent(QEvent::MouseButtonPress, pos, global, Qt::LeftButton, Qt::LeftButton, modifiers);
	QApplication::sendEvent(target, &pressEvent);
	qApp->processEvents();
	QMouseEvent releaseEvent(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, modifiers);
	QApplication::sendEvent(target, &releaseEvent);
	qApp->processEvents();
}

// switchEditViewTo → notifyBufferActivated → increaseRecentTag of the
// original: moving the focus between the views reactivates the current
// buffer of the target view even when its tab never changes.
void stageFocusRecency(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	buildTwoViews(window, *main, *sub);
	auto *b = pageAt(*main, 1);
	auto *d = pageAt(*sub, 0);
	// Focus D first, then back to B — pure focus moves without tab changes.
	d->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	check(d->isAncestorOf(QApplication::focusWidget()) || QApplication::focusWidget() == d, "focus moved into D");
	b->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	// The recency now is B, then D — the first Ctrl+Tab must pick D.
	auto *target = focused(b);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(popup && popup->isVisible(), "popup opens in the main view");
	ctrlRelease(target);
	check(sub->currentWidget() == d && QApplication::focusWidget() && (QApplication::focusWidget() == d || d->isAncestorOf(QApplication::focusWidget())),
		"focus-only activation fed the recency: Ctrl+Tab commits D of the other view");
	std::printf("PASS %s focus-only view activation bumps the recency\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The reverse hazard of the same fix: a click landing directly on ANOTHER
// tab of the inactive view must not bump the previously current tab of that
// view — it was never really reactivated.
void stageClickTabRecency(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	buildTwoViews(window, *main, *sub);
	auto *d = pageAt(*sub, 0);
	auto *c = pageAt(*main, 2);
	// Establish D as the most recent document, then click directly on tab C
	// of the inactive main view (its current tab is B).
	d->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	mouseClick(main->tabBar(), main->tabBar()->tabRect(2).center());
	qApp->processEvents();
	check(main->currentWidget() == c, "the click activated tab C");
	auto *target = focused(c);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(popup && popup->isVisible(), "popup opens");
	ctrlRelease(target);
	// If the intermediate activation had bumped B, the first row would be B.
	check(sub->currentWidget() == d && QApplication::focusWidget() && (QApplication::focusWidget() == d || d->isAncestorOf(QApplication::focusWidget())),
		"no false intermediate activation of B: Ctrl+Tab commits D");
	std::printf("PASS %s direct click on another tab skips the false bump\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The modal barrier of the original: while the task list is open, a click
// anywhere in the window — including the OTHER view's tab bar and close
// buttons — only dismisses the list. Neither the press nor the release
// reaches anything; afterwards clicks work normally again.
void stageBarrier(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	buildTwoViews(window, *main, *sub);
	auto *b = pageAt(*main, 1);
	auto *d = pageAt(*sub, 0);
	const auto inside = [](QWidget *page) {
		auto *focus = QApplication::focusWidget();
		return focus && (focus == page || page->isAncestorOf(focus));
	};

	// Direction one: the main view owns the open list, the click lands on
	// the tab bar of the SUB view.
	b->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	auto *target = focused(b);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*main);
	check(popup && popup->isVisible(), "list open in the main view");
	mouseClick(sub->tabBar(), sub->tabBar()->tabRect(0).center(), Qt::ControlModifier);
	check(!popup->isVisible(), "the click dismisses the list");
	check(inside(b), "focus never left the main view");
	check(main->currentWidget() == b && sub->currentWidget() == d, "no tab activation changed anywhere");
	ctrlRelease(target);
	check(main->currentWidget() == b, "no commit happened after the dismissal");

	// The same barrier covers the close buttons: nothing may close.
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	popup = switcherPopup(*main);
	check(popup && popup->isVisible(), "list open again");
	auto *group = sub->tabBar()->tabButton(0, QTabBar::RightSide);
	auto *close = group ? group->findChild<QAbstractButton *>("tabCloseButton") : nullptr;
	check(close, "close button of D");
	mouseClick(close, close->rect().center(), Qt::ControlModifier);
	check(sub->count() == 1 && main->count() == 3, "the eaten click never reached the close button");
	ctrlRelease(target);

	// Direction two: the sub view owns the list, the click lands in main.
	d->setFocus(Qt::MouseFocusReason);
	qApp->processEvents();
	target = focused(d);
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *subPopup = switcherPopup(*sub);
	check(subPopup && subPopup->isVisible(), "list open in the sub view");
	mouseClick(main->tabBar(), main->tabBar()->tabRect(2).center(), Qt::ControlModifier);
	check(!subPopup->isVisible(), "the click dismisses the sub list");
	check(inside(d), "focus never left the sub view");
	check(main->currentIndex() == 1, "the clicked tab C did not activate");
	ctrlRelease(target);

	// After the dismissal the clicks work normally again.
	mouseClick(main->tabBar(), main->tabBar()->tabRect(2).center());
	qApp->processEvents();
	check(main->currentIndex() == 2, "a normal click after the dismissal activates the tab");
	std::printf("PASS %s modal click barrier in both directions\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}


// The exact acceptance gesture: with the list open, a Left+Middle chord on
// the tab bar in either release order is eaten to the very end — the middle
// release must not close the neighbour tab — a lost release must not stick
// the eating state, and an ordinary middle click still closes the tab.
void stageGesture(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 3, "three documents");
	tabs->setCurrentIndex(2);
	qApp->processEvents();
	auto *bar = tabs->tabBar();
	const QPoint onTab = bar->tabRect(1).center();
	auto mouse = [&](QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons buttons) {
		QMouseEvent event(type, QPointF(onTab), bar->mapToGlobal(onTab), button, buttons, Qt::ControlModifier);
		QApplication::sendEvent(bar, &event);
		qApp->processEvents();
	};
	auto *target = focused(tabs->currentWidget());

	// Forward release order: Left press, Middle press, Middle release, Left
	// release — every piece of the gesture is eaten.
	press(target, Qt::Key_Control, Qt::ControlModifier);
	ctrlTab(target);
	auto *popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "list open");
	mouse(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
	check(!popup->isVisible(), "the first press dismisses the list");
	mouse(QEvent::MouseButtonPress, Qt::MiddleButton, Qt::LeftButton | Qt::MiddleButton);
	mouse(QEvent::MouseButtonRelease, Qt::MiddleButton, Qt::LeftButton);
	mouse(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
	check(tabs->count() == 3 && tabs->currentIndex() == 2,
		"the middle release of the chord never closed the neighbour tab");

	// Reverse release order: Left release first, then Middle release.
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "list open for the reverse order");
	mouse(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
	mouse(QEvent::MouseButtonPress, Qt::MiddleButton, Qt::LeftButton | Qt::MiddleButton);
	mouse(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::MiddleButton);
	mouse(QEvent::MouseButtonRelease, Qt::MiddleButton, Qt::NoButton);
	check(tabs->count() == 3 && tabs->currentIndex() == 2,
		"the reverse release order is eaten to the end too");
	ctrlRelease(target);

	// Lost release: the dismissal press is eaten, its release never arrives —
	// the next independent click must not be swallowed, and an ordinary
	// middle click on the tab still closes it.
	ctrlTab(target);
	popup = switcherPopup(*tabs);
	check(popup && popup->isVisible(), "list open for the lost release");
	mouse(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
	check(!popup->isVisible(), "the press dismisses the list");
	// No release at all: the gesture state desynchronizes.
	mouse(QEvent::MouseButtonPress, Qt::MiddleButton, Qt::MiddleButton);
	mouse(QEvent::MouseButtonRelease, Qt::MiddleButton, Qt::NoButton);
	check(tabs->count() == 2, "the independent middle click after the lost release closes the tab normally");
	ctrlRelease(target);

	std::printf("PASS %s chord gesture eaten, lost release unstuck, normal middle close\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_SWITCHER_STAGE");
	if (stage == "behavior") stageBehavior(window);
	else if (stage == "crossview") stageCrossView(window);
	else if (stage == "taborder") stageTabOrder(window);
	else if (stage == "direct") stageDirect(window);
	else if (stage == "prefs") stagePrefs(window);
	else if (stage == "closemru") stageCloseMru(window);
	else if (stage == "closetaborder") stageCloseTabOrder(window);
	else if (stage == "clonerecency") stageCloneRecency(window);
	else if (stage == "rows") stageRows(window);
	else if (stage == "inputmodal") stageInputModal(window);
	else if (stage == "focusrecency") stageFocusRecency(window);
	else if (stage == "clicktabrecency") stageClickTabRecency(window);
	else if (stage == "barrier") stageBarrier(window);
	else if (stage == "gesture") stageGesture(window);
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
