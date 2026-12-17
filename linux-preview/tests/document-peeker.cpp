// Behavioural probe of the MISC Document Peeker block of the original:
// the independent Peek on tab / Peek on document map pair (both factory-off),
// the non-activating tab snapshot sharing the Scintilla document pointer,
// the temporary document-map mirror with its restore, the cleanup on every
// interruption and the input safety of both surfaces.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGroupBox>
#include <QHoverEvent>
#include <QListWidget>
#include <QMainWindow>
#include <QMimeData>
#include <QScreen>
#include <QSettings>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QTest>
#include <QToolTip>
#include <cstdio>
#include <cstdlib>

namespace
{

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Document peeker: %s", message);
}

QSettings settings()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
}

void settle(int ms = 60)
{
	QTest::qWait(ms);
	qApp->processEvents();
}

QAction *commandAction(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return item;
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	if (auto *item = commandAction(window, id); item && item->isEnabled())
	{
		item->trigger();
		qApp->processEvents();
		return;
	}
	qFatal("Document peeker: missing command %d", id);
}

ScintillaEditBase *pageAt(QTabWidget &tabs, int index)
{
	return qobject_cast<ScintillaEditBase *>(tabs.widget(index));
}

QByteArray bytesOf(ScintillaEditBase *view)
{
	return QByteArray(reinterpret_cast<const char *>(view->send(SCI_GETCHARACTERPOINTER)), view->send(SCI_GETLENGTH));
}

QByteArray wordCharsOf(ScintillaEditBase *view)
{
	const auto length = view->send(SCI_GETWORDCHARS, 0, 0);
	QByteArray bytes(int(length) + 1, '\0');
	view->send(SCI_GETWORDCHARS, 0, reinterpret_cast<sptr_t>(bytes.data()));
	bytes.resize(int(length));
	return bytes;
}

void typeText(ScintillaEditBase *page, const QByteArray &bytes)
{
	page->send(SCI_ADDTEXT, bytes.size(), reinterpret_cast<sptr_t>(bytes.constData()));
}

// The real event path of the tab strip: a hover move onto the tab rect. The
// original notifies synchronously from the mouse move itself — there is no
// hover delay anywhere in its design — so one event round is the whole cost.
void hoverPoint(QTabWidget &tabs, const QPoint &pos)
{
	auto *bar = tabs.tabBar();
	QHoverEvent move(QEvent::HoverMove, pos, pos + QPoint(1, 0), bar->mapToGlobal(pos));
	QApplication::sendEvent(bar, &move);
	qApp->processEvents();
}

void hoverTab(QTabWidget &tabs, int index)
{
	hoverPoint(tabs, tabs.tabBar()->tabRect(index).center());
	settle();
}

// A point of the strip occupied by no tab at all, or the middle of the strip
// when the tabs fill it completely.
QPoint emptyStripPoint(QTabWidget &tabs)
{
	auto *bar = tabs.tabBar();
	for (int x = bar->width() - 4; x > 0; x -= 4)
	{
		const QPoint candidate(x, bar->height() / 2);
		if (bar->tabAt(candidate) < 0)
			return candidate;
	}
	return QPoint(bar->width() / 2, bar->height() / 2);
}

void leaveStrip(QTabWidget &tabs)
{
	QEvent leave(QEvent::Leave);
	QApplication::sendEvent(tabs.tabBar(), &leave);
	qApp->processEvents();
	settle(90);
}

QWidget *peeker(QMainWindow &window)
{
	return window.findChild<QWidget *>(QStringLiteral("documentPeeker"), Qt::FindDirectChildrenOnly)
		? window.findChild<QWidget *>(QStringLiteral("documentPeeker"), Qt::FindDirectChildrenOnly)
		: nullptr;
}

ScintillaEditBase *peekerView(QMainWindow &window)
{
	return window.findChild<ScintillaEditBase *>(QStringLiteral("documentPeekerView"));
}

ScintillaEditBase *mapView(QMainWindow &window)
{
	return window.findChild<ScintillaEditBase *>(QStringLiteral("documentMapView"));
}

QWidget *mapDock(QMainWindow &window)
{
	return window.findChild<QWidget *>(QStringLiteral("documentMap"));
}

// The MISC page is the last category row of the original dialog, same as the
// document-switcher probe relies on.
void openPreferencesPage(QMainWindow &window, const QString &, const std::function<void(QDialog *)> &body)
{
	QTimer::singleShot(0, [body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *categories = dialog->findChild<QListWidget *>();
		check(categories, "category list present");
		categories->setCurrentRow(categories->count() - 1);
		qApp->processEvents();
		body(dialog);
	});
	command(window, IDM_SETTING_PREFERENCE);
	settle(60);
}

struct SideEffects
{
	QWidget *focus = nullptr;
	int current = -1;
	sptr_t caret = -1, anchor = -1, firstVisible = -1;
	bool modified = false;
	QByteArray bytes;

	void capture(QTabWidget &tabs)
	{
		focus = QApplication::focusWidget();
		current = tabs.currentIndex();
		auto *page = pageAt(tabs, current);
		caret = page->send(SCI_GETCURRENTPOS);
		anchor = page->send(SCI_GETANCHOR);
		firstVisible = page->send(SCI_GETFIRSTVISIBLELINE);
		modified = page->send(SCI_GETMODIFY);
		bytes = bytesOf(page);
	}

	void verifyUnchanged(QTabWidget &tabs, const char *what)
	{
		check(QApplication::focusWidget() == focus, what);
		check(tabs.currentIndex() == current, what);
		auto *page = pageAt(tabs, current);
		check(page->send(SCI_GETCURRENTPOS) == caret, what);
		check(page->send(SCI_GETANCHOR) == anchor, what);
		check(page->send(SCI_GETFIRSTVISIBLELINE) == firstVisible, what);
		check((page->send(SCI_GETMODIFY) != 0) == modified, what);
		check(bytesOf(page) == bytes, what);
	}
};

// The captions/defaults/independence of the IDC_DOCUMENTPEEK_STATIC group of
// the original in both languages.
void stagePrefs(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [russian](QDialog *dialog) {
		auto *onTab = dialog->findChild<QCheckBox *>("docPeekOnTab");
		auto *onMap = dialog->findChild<QCheckBox *>("docPeekOnMap");
		check(onTab && onMap, "both peeker checkboxes exist");
		auto *group = qobject_cast<QGroupBox *>(onTab->parentWidget());
		const QString groupTitle = russian ? QStringLiteral("Предосмотр Документа") : QStringLiteral("Document Peeker");
		const QString tabText = russian ? QStringLiteral("Миниатюра под Вкладкой") : QStringLiteral("Peek on tab");
		const QString mapText = russian ? QStringLiteral("Отображать в Карте Документа") : QStringLiteral("Peek on document map");
		check(group && group->title() == groupTitle, "group caption matches the original catalog");
		check(onTab->text() == tabText && onMap->text() == mapText, "checkbox captions match the original catalog");
		check(!onTab->isChecked() && !onMap->isChecked(), "factory defaults of the original: both off");
		check(onTab->isEnabled() && onMap->isEnabled(), "independent boxes: both enabled");
		// Independence of the original preferenceDlg: checking one never
		// touches the other, in either direction.
		onTab->click();
		qApp->processEvents();
		check(onTab->isChecked() && !onMap->isChecked() && onMap->isEnabled(), "tab peek independent of map peek");
		check(settings().value("DocumentPeekOnTab", false).toBool() && !settings().value("DocumentPeekOnMap", false).toBool(),
			"settings persist immediately and independently");
		onTab->click();
		onMap->click();
		qApp->processEvents();
		check(!onTab->isChecked() && onMap->isChecked() && onTab->isEnabled(), "map peek independent of tab peek");
		check(!settings().value("DocumentPeekOnTab", false).toBool() && settings().value("DocumentPeekOnMap", false).toBool(),
			"independent persistence in the other direction");
		onMap->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
		std::printf("PASS %s peeker group captions, factory-off defaults, independence, immediate persistence\n",
			qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
		std::fflush(stdout);
		std::exit(0);
	});
}

// Write leg of the restart persistence: toggle both on through the real
// dialog, close it, done — the driver then restarts the binary.
void stagePersistWrite(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		auto *onTab = dialog->findChild<QCheckBox *>("docPeekOnTab");
		auto *onMap = dialog->findChild<QCheckBox *>("docPeekOnMap");
		check(onTab && onMap, "both boxes present");
		onTab->click();
		onMap->click();
		qApp->processEvents();
		check(settings().value("DocumentPeekOnTab", false).toBool() && settings().value("DocumentPeekOnMap", false).toBool(),
			"both persisted before the restart");
		dialog->accept();
		qApp->processEvents();
		std::printf("PASS %s both enabled and persisted\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
		std::fflush(stdout);
		std::exit(0);
	});
}

// Verify leg: after a restart the dialog shows both checks again AND the
// behaviour itself is live without touching the preferences.
void stagePersistCheck(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		auto *onTab = dialog->findChild<QCheckBox *>("docPeekOnTab");
		auto *onMap = dialog->findChild<QCheckBox *>("docPeekOnMap");
		check(onTab && onTab->isChecked() && onMap && onMap->isChecked(), "both checks restored after the restart");
		dialog->accept();
		qApp->processEvents();
	});
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	auto *background = pageAt(*tabs, 1);
	check(background, "background document present");
	hoverTab(*tabs, 1);
	auto *peek = peeker(window);
	check(peek && peek->isVisible(), "tab peek live straight after the restart");
	check(peekerView(window)->send(SCI_GETDOCPOINTER) == background->send(SCI_GETDOCPOINTER),
		"the snapshot shares the hovered document after the restart");
	leaveStrip(*tabs);
	check(!peek->isVisible(), "hidden on leave after the restart");
	std::printf("PASS %s restart persistence: dialog state and live behaviour\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The core Peek on tab behaviour with unsaved edits, in-memory sharing and
// the complete absence of side effects on the working document.
void stageBehavior(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	auto *active = pageAt(*tabs, 0);
	auto *background = pageAt(*tabs, 1);
	check(active && background, "both pages");
	// Unsaved in-memory edit of the background document.
	tabs->setCurrentIndex(1);
	settle();
	typeText(background, "UNSAVED-PEEK-MARKER ");
	tabs->setCurrentIndex(0);
	settle();
	check(active->send(SCI_GETDOCPOINTER) != background->send(SCI_GETDOCPOINTER), "distinct documents");

	auto *peek = peeker(window);
	auto *view = peekerView(window);
	check(peek && view, "peeker popup exists");
	check(!peek->isVisible(), "no preview before any hover");

	// Factory default of the original: nothing happens on hover.
	SideEffects before;
	before.capture(*tabs);
	hoverTab(*tabs, 1);
	check(!peek->isVisible(), "factory default: no preview on hover");
	before.verifyUnchanged(*tabs, "default-off hover changes nothing");
	leaveStrip(*tabs);

	// Enable live through the real dialog.
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	check(settings().value("DocumentPeekOnTab", false).toBool(), "tab peek enabled live");

	// Hovering the inactive tab: the snapshot appears without activating,
	// and it IS the same document — unsaved edits included by construction.
	before.capture(*tabs);
	const auto activeDoc = active->send(SCI_GETDOCPOINTER);
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview visible synchronously with the hover");
	check(view->send(SCI_GETDOCPOINTER) == background->send(SCI_GETDOCPOINTER),
		"the preview shares the exact document pointer — no copying at any size");
	const auto length = view->send(SCI_GETLENGTH);
	QByteArray peekBytes(length, '\0');
	view->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(peekBytes.data()));
	check(peekBytes.contains("UNSAVED-PEEK-MARKER"), "unsaved edits visible in the preview");
	before.verifyUnchanged(*tabs, "peek does not touch focus/activation/caret/selection/scroll/modify/data");
	check(active->send(SCI_GETDOCPOINTER) == activeDoc, "the working document pointer is untouched");
	check(!peeker(window)->hasFocus() && !view->hasFocus(), "the preview never takes the focus");

	// Hovering the ACTIVE tab hides the preview, like the original.
	hoverTab(*tabs, 0);
	check(!peek->isVisible(), "hovering the active tab hides the preview");

	// Back to the inactive one, then the pointer leaves the strip: hidden.
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview back on the inactive tab");
	leaveStrip(*tabs);
	check(!peek->isVisible(), "pointer leaving the strip hides the preview");
	before.capture(*tabs);
	// After the hide the view no longer pins the document: the shared pointer
	// is released back to the scratch document.
	check(view->send(SCI_GETDOCPOINTER) != background->send(SCI_GETDOCPOINTER),
		"the hidden preview releases the document reference");

	// The ordinary tab tooltip of the original coexists with the snapshot:
	// neither eats the other, both close with the hover.
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up for the tooltip coexistence");
	{
		auto *bar = tabs->tabBar();
		const QPoint pos = bar->tabRect(1).center();
		QHelpEvent help(QEvent::ToolTip, pos, bar->mapToGlobal(pos));
		QApplication::sendEvent(bar, &help);
		qApp->processEvents();
		settle(120);
		check(peek->isVisible(), "the ordinary tooltip request does not disturb the preview");
		check(QToolTip::isVisible(), "the ordinary tab tooltip still appears next to the preview");
	}
	leaveStrip(*tabs);
	check(!peek->isVisible(), "preview hides after the tooltip coexistence pass");

	std::printf("PASS %s tab peek: immediate shared unsaved content, no side effects, active/leave hide, tooltip coexistence\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Live toggling in both directions without a restart.
void stageLive(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	auto *peek = peeker(window);
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	const QString category = russian ? QStringLiteral("Разное") : QStringLiteral("MISC");

	openPreferencesPage(window, category, [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "enabled live: preview appears without restart");
	leaveStrip(*tabs);

	openPreferencesPage(window, category, [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	check(!settings().value("DocumentPeekOnTab", true).toBool(), "disabled live in settings");
	hoverTab(*tabs, 1);
	check(!peek->isVisible(), "disabled live: no preview without restart");
	leaveStrip(*tabs);

	std::printf("PASS %s live toggling in both directions\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Peek on document map: the temporary mirror, the restore and the input
// protection of stage 56 while the foreign document is attached.
void stageMap(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(1);
	settle();
	auto *first = pageAt(*tabs, 0);
	auto *second = pageAt(*tabs, 1);
	typeText(second, "MAP-PEEK-MARKER ");
	tabs->setCurrentIndex(0);
	settle();

	// Open the map through the real toggle.
	command(window, IDM_VIEW_DOC_MAP);
	settle(160);
	check(mapDock(window) && !mapDock(window)->isHidden(), "document map open");
	auto *map = mapView(window);
	check(map, "map view present");
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER), "map mirrors the active document");

	// Default off: hovering changes nothing in the map.
	hoverTab(*tabs, 1);
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER), "factory default: map ignores the hover");
	leaveStrip(*tabs);

	// Enable the map peek alone.
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnMap")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	check(settings().value("DocumentPeekOnMap", false).toBool(), "map peek enabled");

	// The tab popup must NOT appear: the settings are independent.
	SideEffects before;
	before.capture(*tabs);
	hoverTab(*tabs, 1);
	check(map->send(SCI_GETDOCPOINTER) == second->send(SCI_GETDOCPOINTER),
		"map temporarily mirrors the hovered document");
	{
		const auto length = map->send(SCI_GETLENGTH);
		QByteArray mapBytes(length, '\0');
		map->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(mapBytes.data()));
		check(mapBytes.contains("MAP-PEEK-MARKER"), "unsaved edits visible in the temporary map");
	}
	check(!peeker(window)->isVisible(), "map peek alone: no tab popup");
	before.verifyUnchanged(*tabs, "temporary map leaves the working document untouched");

	// Stage 56 protection while the foreign document is attached: keyboard
	// and drop input aimed at the map never reaches the shared document.
	const QByteArray secondBefore = bytesOf(second);
	const QByteArray firstBefore = bytesOf(first);
	QKeyEvent key(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
	QApplication::sendEvent(map->viewport(), &key);
	QApplication::sendEvent(map, &key);
	qApp->processEvents();
	QMimeData mime;
	mime.setText(QStringLiteral("drop payload"));
	auto *handle = window.windowHandle();
	if (handle)
	{
		const QPoint pos = map->mapTo(&window, QPoint(map->width() / 2, 55));
		QDragEnterEvent enter(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(handle, &enter);
		QDragMoveEvent move(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(handle, &move);
		QDropEvent drop(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(handle, &drop);
		qApp->processEvents();
	}
	settle(90);
	check(bytesOf(second) == secondBefore, "keyboard and drop input cannot write into the peeked document");
	check(bytesOf(first) == firstBefore, "or into the active document");

	// The restore of the original mouse-leave: the active document is back.
	leaveStrip(*tabs);
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER),
		"leaving the strip restores the active document in the map");

	// Hovering the ACTIVE tab also restores/re-keeps the active mirror.
	hoverTab(*tabs, 1);
	check(map->send(SCI_GETDOCPOINTER) == second->send(SCI_GETDOCPOINTER), "temporary mirror again");
	hoverTab(*tabs, 0);
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER),
		"hovering the active tab restores the map like the original");
	leaveStrip(*tabs);

	std::printf("PASS %s map peek: temporary mirror, unsaved content, input protection, restore paths\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Both modes together: one hover feeds the popup and the map at once.
void stageBoth(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	auto *first = pageAt(*tabs, 0);
	auto *second = pageAt(*tabs, 1);
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		dialog->findChild<QCheckBox *>("docPeekOnMap")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	command(window, IDM_VIEW_DOC_MAP);
	settle(160);
	auto *map = mapView(window);
	auto *peek = peeker(window);
	hoverTab(*tabs, 1);
	check(peek->isVisible() && peekerView(window)->send(SCI_GETDOCPOINTER) == second->send(SCI_GETDOCPOINTER),
		"both modes: popup shares the hovered document");
	check(map->send(SCI_GETDOCPOINTER) == second->send(SCI_GETDOCPOINTER), "both modes: map mirrors it too");
	leaveStrip(*tabs);
	check(!peek->isVisible() && map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER),
		"both modes restore together on leave");
	std::printf("PASS %s both modes together and independent restore\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Both views and clones: the peek resolves the buffer of either strip, and
// a document already current in ANY view — a clone included — never peeks.
// Fixture built with the proven activation pattern of the switcher probe:
// cloning hands the activation to the sub view, so the second document there
// is an independent background/foreground pair next to the clone.
void stageViews(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main && main->count() == 2, "two startup documents");
	main->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});

	// Clone A into the sub view — the activation follows, like in the
	// document-switcher fixture — then create the independent C there.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(160);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "one clone in the sub view");
	command(window, IDM_FILE_NEW);
	settle();
	check(sub->count() == 2, "independent C created in the active sub view");
	auto *a = pageAt(*main, 0);
	auto *b = pageAt(*main, 1);
	auto *cloneA = pageAt(*sub, 0);
	auto *c = pageAt(*sub, 1);
	check(a && b && cloneA && c, "four pages across the views");
	check(cloneA->send(SCI_GETDOCPOINTER) == a->send(SCI_GETDOCPOINTER), "the clone shares the document");
	check(c->send(SCI_GETDOCPOINTER) != a->send(SCI_GETDOCPOINTER), "C is independent");
	check(sub->currentWidget() == c, "fixture: C current in the sub view");
	auto *peek = peeker(window);
	auto *view = peekerView(window);

	// A is still current in the main view: hovering its clone — a BACKGROUND
	// tab of the sub strip — must not peek, the original compares buffers.
	check(main->currentWidget() == a, "fixture: A current in main");
	hoverTab(*sub, 0);
	check(!peek->isVisible(), "no peek for the clone whose document is current in the other view");
	leaveStrip(*sub);

	// Switch main to B: now the clone document is current NOWHERE — the
	// sub-strip hover peeks, proving the cross-strip path of the original.
	main->setCurrentIndex(1);
	settle();
	check(main->currentWidget() == b, "fixture: B current in main");
	hoverTab(*sub, 0);
	check(peek->isVisible(), "inactive document peeked from the sub strip");
	check(view->send(SCI_GETDOCPOINTER) == cloneA->send(SCI_GETDOCPOINTER),
		"the sub-strip peek shares the hovered clone document");
	// Side effects of the cross-strip peek: nothing moves in either view.
	auto *subCurrentBefore = sub->currentWidget();
	SideEffects before;
	before.capture(*main);
	hoverTab(*sub, 0);
	check(peek->isVisible(), "peek up for the side-effect pass");
	check(sub->currentWidget() == subCurrentBefore, "the sub view activation unchanged by the peek");
	before.verifyUnchanged(*main, "cross-view peek changes nothing in the main view");
	leaveStrip(*sub);
	check(!peek->isVisible(), "hidden after the sub strip leave");

	// C is the current tab of its own strip: hovering it never peeks.
	hoverTab(*sub, 1);
	check(!peek->isVisible(), "no peek for the active tab of the sub strip");
	leaveStrip(*sub);

	// Main strip symmetry: B active — hovering it is the active case, while
	// hovering A — now current nowhere — peeks with the right pointer.
	hoverTab(*main, 1);
	check(!peek->isVisible(), "the active tab of the main strip never peeks");
	leaveStrip(*main);
	hoverTab(*main, 0);
	check(peek->isVisible(), "main strip peeks the inactive A");
	check(view->send(SCI_GETDOCPOINTER) == a->send(SCI_GETDOCPOINTER), "correct shared pointer for A");
	leaveStrip(*main);

	std::printf("PASS %s both views and clones: buffer-level comparison of the original\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The cleanup contract: no stuck or dangling preview across close, reorder,
// transfer and window operations.
void stageLifecycle(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 3, "three documents");
	tabs->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);

	// Closing the peeked tab mid-preview: no crash, no stuck popup.
	hoverTab(*tabs, 2);
	check(peek->isVisible(), "preview up before the close");
	// Programmatic close of the peeked background tab.
	{
		auto *bar = tabs->tabBar();
		const QPoint pos = bar->tabRect(2).center();
		QMouseEvent pressEvent(QEvent::MouseButtonPress, pos, bar->mapToGlobal(pos), Qt::MiddleButton, Qt::MiddleButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &pressEvent);
		QMouseEvent releaseEvent(QEvent::MouseButtonRelease, pos, bar->mapToGlobal(pos), Qt::MiddleButton, Qt::NoButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &releaseEvent);
		qApp->processEvents();
		settle(90);
	}
	check(tabs->count() == 2, "peeked tab closed");
	check(!peek->isVisible(), "no stuck preview after closing the peeked tab");

	// Activation change through an ordinary click hides the preview at once.
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up before the activation click");
	tabs->setCurrentIndex(1);
	qApp->processEvents();
	settle(60);
	check(!peek->isVisible(), "activation change ends the preview");
	tabs->setCurrentIndex(0);
	settle();

	// Reorder drag of the strip: the press ends the gesture immediately.
	leaveStrip(*tabs);
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up before the strip press");
	{
		auto *bar = tabs->tabBar();
		const QPoint pos = bar->tabRect(0).center();
		QMouseEvent pressEvent(QEvent::MouseButtonPress, pos, bar->mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &pressEvent);
		qApp->processEvents();
		QMouseEvent releaseEvent(QEvent::MouseButtonRelease, pos, bar->mapToGlobal(pos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &releaseEvent);
		qApp->processEvents();
	}
	check(!peek->isVisible(), "a press on the strip ends the preview");
	settle();

	// Transfer to the other view: no dangling reference, no stuck popup.
	leaveStrip(*tabs);
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up before the transfer");
	tabs->setCurrentIndex(1);
	settle();
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	settle(160);
	check(!peek->isVisible(), "no stuck preview after the transfer");

	std::printf("PASS %s lifecycle: close, activation, press, transfer — nothing stuck, nothing dangling\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// WM_MOUSEMOVE of the original is synchronous: entering a tab zone notifies
// TCN_MOUSEHOVERING in the same move, sliding into another tab notifies
// TCN_MOUSEHOVERSWITCHING, and reaching the empty strip space — iTabNow == -1
// of the original — notifies TCN_MOUSELEAVING at once. TrackMouseEvent only
// ever arms TME_LEAVE, so no delay of any kind can exist. This stage proves
// all three transitions against zero wait time.
void stageImmediate(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);
	auto *view = peekerView(window);
	auto *background = pageAt(*tabs, 1);

	// Entering the tab zone: visible within the very same event round — a
	// timer of ANY duration could not have fired yet.
	hoverPoint(*tabs, tabs->tabBar()->tabRect(1).center());
	check(peek->isVisible(), "TCN_MOUSEHOVERING is synchronous with the entering move");
	const auto shown = view->send(SCI_GETDOCPOINTER);
	check(shown == background->send(SCI_GETDOCPOINTER), "the synchronous preview shares the document");

	// Moving INSIDE the same tab rect does nothing at all in the original:
	// no re-notification, no rebuild, no flicker. Several positions, the
	// document pointer and visibility stay exactly as they were.
	const QRect rect = tabs->tabBar()->tabRect(1);
	for (const QPoint inside : { rect.center() + QPoint(-8, 0), rect.center() + QPoint(8, 0), rect.center() })
		hoverPoint(*tabs, inside);
	settle(120);
	check(peek->isVisible() && view->send(SCI_GETDOCPOINTER) == shown,
		"moving inside the same tab neither hides nor rebuilds the preview");

	// Sliding into ANOTHER tab is the switching notification — immediate as
	// well. Tab 0 is the active document, so the original hides there.
	hoverPoint(*tabs, tabs->tabBar()->tabRect(0).center());
	check(!peek->isVisible(), "sliding onto the active tab acts synchronously");

	// And back onto the background tab — the switching notification in the
	// other direction, again inside the same event round.
	hoverPoint(*tabs, tabs->tabBar()->tabRect(1).center());
	check(peek->isVisible() && view->send(SCI_GETDOCPOINTER) == background->send(SCI_GETDOCPOINTER),
		"sliding back re-previews synchronously");

	// The transition the original sends TCN_MOUSELEAVING for: the pointer
	// slides off the last tab onto the EMPTY strip space — not even out of
	// the control. The preview must be gone in the same event round; the
	// previous port version stuck here because empty space merely disarmed
	// its invented delay timer.
	hoverPoint(*tabs, emptyStripPoint(*tabs));
	check(!peek->isVisible(), "empty strip space hides the preview synchronously");
	settle(160);
	check(!peek->isVisible(), "nothing stuck after the empty-space leave");

	// The close/pin buttons of the port live inside the tab rectangle, like
	// the original close cross: hovering them is still hovering the tab.
	hoverPoint(*tabs, QPoint(rect.right() - 3, rect.center().y()));
	check(peek->isVisible(), "the in-tab button strip still counts as the tab");
	leaveStrip(*tabs);
	check(!peek->isVisible(), "final leave clean");

	std::printf("PASS %s immediate: synchronous enter/switch/empty-leave, no-op inside one tab\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// WM_MOUSEMOVE of the original returns before any hover processing while a
// drag is in progress: nothing switches, nothing peeks. Pressing the strip
// already ends the gesture, and after the drag is over the next hover must
// behave like a fresh one — no sticking either way.
void stageDrag(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);
	auto *bar = tabs->tabBar();

	// Press on a tab and drag it across the strip: even hover notifications
	// synthesised at the strip mid-drag must not raise the preview.
	const QPoint start = bar->tabRect(0).center();
	QMouseEvent pressEvent(QEvent::MouseButtonPress, start, bar->mapToGlobal(start), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(bar, &pressEvent);
	qApp->processEvents();
	const QPoint dragged = start + QPoint(QApplication::startDragDistance() + 30, 0);
	QMouseEvent moveEvent(QEvent::MouseMove, dragged, bar->mapToGlobal(dragged), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(bar, &moveEvent);
	qApp->processEvents();
	// The reorder drag is live now: hover moves arriving at the strip — over
	// the background tab included — are ignored entirely, like the early
	// return of the original.
	hoverPoint(*tabs, tabs->tabBar()->tabRect(1).center());
	settle(120);
	check(!peek->isVisible(), "no preview while the drag is in progress");
	QMouseEvent releaseEvent(QEvent::MouseButtonRelease, dragged, bar->mapToGlobal(dragged), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(bar, &releaseEvent);
	qApp->processEvents();
	settle(60);
	check(!peek->isVisible(), "the release itself previews nothing");

	// After the drag the next hover is a fresh gesture: the preview comes up
	// for whichever background tab the pointer rests on.
	leaveStrip(*tabs);
	int background = -1;
	for (int i = 0; i < tabs->count(); ++i)
		if (i != tabs->currentIndex())
			background = i;
	check(background >= 0, "a background tab exists after the reorder");
	hoverTab(*tabs, background);
	check(peek->isVisible(), "hover after the drag previews normally — nothing stuck");
	leaveStrip(*tabs);
	check(!peek->isVisible(), "final leave clean");

	std::printf("PASS %s drag: suppressed mid-drag, fresh afterwards\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The modal Ctrl+Tab task list owns the mouse gesture: opening it removes an
// already shown preview at once, and no hover underneath it can raise a new
// one while it stays open.
void stageCtrlTab(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	command(window, IDM_FILE_NEW);
	check(tabs->count() == 3, "three documents for the task list");
	tabs->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);
	auto *editor = pageAt(*tabs, 0);
	check(editor, "editor target");

	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up before the task list");
	// One Ctrl+Tab step through the real key path, Ctrl held.
	QKeyEvent tabDown(QEvent::KeyPress, Qt::Key_Tab, Qt::ControlModifier);
	QApplication::sendEvent(editor, &tabDown);
	qApp->processEvents();
	settle(60);
	QListWidget *switcher = nullptr;
	for (auto *list : tabs->findChildren<QListWidget *>(QString(), Qt::FindDirectChildrenOnly))
		if (list->objectName() != "uiLanguage")
			switcher = list;
	check(switcher && switcher->isVisible(), "the task list opened");
	check(!peek->isVisible(), "opening the task list removes the shown preview");
	// Hovering underneath the open list raises nothing new.
	hoverPoint(*tabs, tabs->tabBar()->tabRect(1).center());
	settle(120);
	check(!peek->isVisible(), "no preview underneath the open task list");
	// Releasing Ctrl accepts the selection and closes the list.
	QKeyEvent ctrlUp(QEvent::KeyRelease, Qt::Key_Control, Qt::NoModifier);
	QApplication::sendEvent(editor, &ctrlUp);
	qApp->processEvents();
	settle(90);
	check(!switcher->isVisible(), "the task list closed");
	check(!peek->isVisible(), "accepting the switch previews nothing by itself");
	leaveStrip(*tabs);
	// The next hover is fresh again.
	int background = -1;
	for (int i = 0; i < tabs->count(); ++i)
		if (i != tabs->currentIndex())
			background = i;
	check(background >= 0, "a background tab exists");
	hoverTab(*tabs, background);
	check(peek->isVisible(), "hover after the task list previews normally");
	leaveStrip(*tabs);

	std::printf("PASS %s ctrl+tab: preview removed at opening, suppressed underneath, fresh after\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// The temporary attachment of the document map must be CONSISTENT: every
// reload while the hover lasts re-attaches the same source with the same
// language, the periodic sync compares against it, and folding or zooming
// the ACTIVE document cannot flap the miniature between the two. Closing
// the peeked tab mid-preview restores the active mirror with no dangling.
void stageMapReload(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 3, "three startup documents, the last one C++");
	tabs->setCurrentIndex(0);
	settle();
	auto *first = pageAt(*tabs, 0);
	auto *second = pageAt(*tabs, 1);
	auto *third = pageAt(*tabs, 2);
	typeText(third, "MAP-RELOAD-MARKER ");
	// The user reproduction of the char-classes defect: a customised word
	// character set on the background C++ document — the temporary map
	// attachment must never reset it through the shared document.
	third->send(SCI_SETCHARSDEFAULT);
	const QByteArray factoryChars = wordCharsOf(third);
	check(!factoryChars.isEmpty(), "the C++ document has its word characters");
	QByteArray customChars = factoryChars;
	if (!customChars.contains('-'))
		customChars += '-';
	third->sends(SCI_SETWORDCHARS, 0, customChars.constData());
	check(wordCharsOf(third) == customChars, "customised word characters in place");
	// A selection of the background document joins the preservation set.
	third->send(SCI_SETSEL, 2, 8);
	const sptr_t selAnchor = third->send(SCI_GETANCHOR);
	const sptr_t selCaret = third->send(SCI_GETCURRENTPOS);
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnMap")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	command(window, IDM_VIEW_DOC_MAP);
	settle(160);
	auto *map = mapView(window);
	check(map, "map view present");

	hoverTab(*tabs, 2);
	check(map->send(SCI_GETDOCPOINTER) == third->send(SCI_GETDOCPOINTER), "temporary mirror attached");
	check(wordCharsOf(third) == customChars,
		"the temporary attach does not rewrite the document char classes");
	check(third->send(SCI_GETANCHOR) == selAnchor && third->send(SCI_GETCURRENTPOS) == selCaret,
		"the selection of the peeked document survives the temporary attach");
	// Real reload pressure on the ACTIVE document while the hover lasts:
	// zooming fires the original SCN_ZOOM reload path, edits fire the sync —
	// across several 30 ms timer cycles the miniature must keep mirroring
	// the temporary document instead of flapping to the active one.
	first->send(SCI_SETZOOM, 4);
	typeText(first, "active churn ");
	qApp->processEvents();
	for (int i = 0; i < 6; ++i)
	{
		settle(40);
		check(map->send(SCI_GETDOCPOINTER) == third->send(SCI_GETDOCPOINTER),
			"reload pressure keeps the consistent temporary attachment");
	}
	check(wordCharsOf(third) == customChars, "reload pressure never touches the char classes either");
	first->send(SCI_SETZOOM, 0);
	qApp->processEvents();
	// The miniature content really is the temporary document.
	{
		const auto length = map->send(SCI_GETLENGTH);
		QByteArray mapBytes(length, '\0');
		map->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(mapBytes.data()));
		check(mapBytes.contains("MAP-RELOAD-MARKER"), "the consistent mirror shows the hovered content");
		check(!mapBytes.startsWith("active churn"), "and not the churned active document");
	}

	// Closing the peeked background tab MID-preview: the restore returns the
	// active document, no dangling attachment to the dying editor, no crash.
	// The savepoint clears the modified flag of the typed marker so the close
	// does not raise the save prompt — the content itself stays.
	third->send(SCI_SETSAVEPOINT);
	{
		auto *bar = tabs->tabBar();
		const QPoint pos = bar->tabRect(2).center();
		QMouseEvent pressEvent(QEvent::MouseButtonPress, pos, bar->mapToGlobal(pos), Qt::MiddleButton, Qt::MiddleButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &pressEvent);
		QMouseEvent releaseEvent(QEvent::MouseButtonRelease, pos, bar->mapToGlobal(pos), Qt::MiddleButton, Qt::NoButton, Qt::NoModifier);
		QApplication::sendEvent(bar, &releaseEvent);
		qApp->processEvents();
		settle(120);
	}
	check(tabs->count() == 2, "peeked tab closed mid-preview");
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER),
		"the restore returns the active document even on close");
	// The periodic sync keeps the active mirror healthy afterwards.
	first->send(SCI_SETZOOM, 2);
	qApp->processEvents();
	settle(120);
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER), "the restored mirror survives further reloads");
	first->send(SCI_SETZOOM, 0);
	qApp->processEvents();
	// And a fresh hover cycle still works — nothing stuck from the close.
	hoverTab(*tabs, 1);
	check(map->send(SCI_GETDOCPOINTER) == second->send(SCI_GETDOCPOINTER), "fresh temporary mirror after the close");
	leaveStrip(*tabs);
	check(map->send(SCI_GETDOCPOINTER) == first->send(SCI_GETDOCPOINTER), "final restore");

	std::printf("PASS %s map consistency: reload pressure, close mid-preview, char classes and selection preserved, restore paths\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// SCI_SETREADONLY is a per-DOCUMENT property of this Scintilla, so the port
// must never set it on the shared document: the working editors stay fully
// writable while the preview is up. The popup instead relies on mouse
// transparency, no focus, refused drops and its input filter — synthesised
// input aimed straight at its view cannot write into the document either.
void stageWriteProtect(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	auto *active = pageAt(*tabs, 0);
	auto *background = pageAt(*tabs, 1);
	// The user reproduction of the char-classes defect: the background tab is
	// a C++ document whose word characters were customised — the '-' addition
	// of the WordChars/useDefault=false + charsAdded=- preference path — and
	// the peek must never reset them through the shared document.
	background->send(SCI_SETCHARSDEFAULT);
	const QByteArray factoryChars = wordCharsOf(background);
	check(!factoryChars.isEmpty(), "the C++ document has its word characters");
	QByteArray customChars = factoryChars;
	if (!customChars.contains('-'))
		customChars += '-';
	background->sends(SCI_SETWORDCHARS, 0, customChars.constData());
	check(wordCharsOf(background) == customChars, "customised word characters in place");
	// A selection of the background document joins the preservation set.
	background->send(SCI_SETSEL, 2, 8);
	const sptr_t selAnchor = background->send(SCI_GETANCHOR);
	const sptr_t selCaret = background->send(SCI_GETCURRENTPOS);
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);
	auto *view = peekerView(window);
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview up");
	check(view->send(SCI_GETDOCPOINTER) == background->send(SCI_GETDOCPOINTER), "shared attachment");
	check(wordCharsOf(background) == customChars,
		"the peek attach does not rewrite the document char classes");
	check(background->send(SCI_GETANCHOR) == selAnchor && background->send(SCI_GETCURRENTPOS) == selCaret,
		"the selection of the peeked document survives the peek attach");

	// The shared document must NOT be read-only anywhere: neither the working
	// editor of the peeked document nor the active one is marked.
	check(!background->send(SCI_GETREADONLY), "the shared document is never read-only in its own editor");
	check(!active->send(SCI_GETREADONLY), "the active document untouched");

	// Direct synthesised input at the popup view — bypassing the mouse
	// transparency like a hostile event injection would: typing, clicking,
	// wheeling and dropping all fail to modify the shared document.
	const QByteArray before = bytesOf(background);
	const QByteArray activeBefore = bytesOf(active);
	const bool modifiedBefore = background->send(SCI_GETMODIFY) != 0;
	QKeyEvent key(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
	QApplication::sendEvent(view, &key);
	QApplication::sendEvent(view->viewport(), &key);
	QKeyEvent paste(QEvent::KeyPress, Qt::Key_V, Qt::ControlModifier, "v");
	QApplication::sendEvent(view, &paste);
	const QPoint inside(20, 20);
	QMouseEvent click(QEvent::MouseButtonPress, inside, view->mapToGlobal(inside), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(view->viewport(), &click);
	QApplication::sendEvent(view, &click);
	QMimeData mime;
	mime.setText(QStringLiteral("peeker drop payload"));
	QDropEvent drop(inside, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(view, &drop);
	QApplication::sendEvent(view->viewport(), &drop);
	qApp->processEvents();
	settle(90);
	check(bytesOf(background) == before, "no input path through the peeker can write the shared document");
	check((background->send(SCI_GETMODIFY) != 0) == modifiedBefore, "the modify flag is untouched");
	check(bytesOf(active) == activeBefore, "active document intact");
	check(wordCharsOf(background) == customChars, "the char classes survive the whole input battery");

	leaveStrip(*tabs);
	check(!peek->isVisible(), "final leave clean");

	// The customised char classes stay FUNCTIONAL in the ordinary editor:
	// with '-' a word character, Ctrl+Right from the start of «alpha-beta
	// gamma» treats the whole hyphenated run as one word. Typing into the
	// working document itself — now the current tab — is the ordinary
	// non-shared editing path, which must stay exactly as before.
	tabs->setCurrentIndex(1);
	settle();
	background->send(SCI_SETSEL, background->send(SCI_GETLENGTH), background->send(SCI_GETLENGTH));
	const QByteArray sentence = "alpha-beta gamma";
	typeText(background, sentence);
	const sptr_t tail = background->send(SCI_GETLENGTH);
	background->send(SCI_SETSEL, tail - sentence.size(), tail - sentence.size());
	background->setFocus();
	qApp->processEvents();
	QKeyEvent wordRight(QEvent::KeyPress, Qt::Key_Right, Qt::ControlModifier);
	QApplication::sendEvent(background, &wordRight);
	qApp->processEvents();
	const sptr_t landed = background->send(SCI_GETCURRENTPOS);
	check(landed == tail - sentence.size() + 11,
		"ctrl+right skips the hyphenated run as ONE word — the custom classes are functional");
	check(wordCharsOf(background) == customChars, "ordinary editing keeps the customised classes");

	std::printf("PASS %s write protection: never read-only, input inert, char classes and selection preserved, ctrl+word functional\n",
		qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Geometry: the popup stays inside the available screen, sized after the
// editor aspect of the original, even for a tab at the strip edge.
void stageGeometry(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "two startup documents");
	tabs->setCurrentIndex(0);
	settle();
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	openPreferencesPage(window, russian ? QStringLiteral("Разное") : QStringLiteral("MISC"), [](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("docPeekOnTab")->click();
		qApp->processEvents();
		dialog->accept();
		qApp->processEvents();
	});
	auto *peek = peeker(window);
	hoverTab(*tabs, 1);
	check(peek->isVisible(), "preview visible for the geometry check");
	const QRect frame = peek->geometry();
	auto *screen = QGuiApplication::screenAt(frame.center());
	check(screen, "screen lookup");
	const QRect available = screen ? screen->availableGeometry() : QRect();
	check(available.contains(frame) || (available.intersects(frame) && frame.right() <= available.right() && frame.bottom() <= available.bottom() + 1),
		"the preview never leaves the available screen");
	check(frame.width() >= 120 && frame.height() >= 60, "sane minimum size");
	leaveStrip(*tabs);
	std::printf("PASS %s geometry bounded by the screen\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_PEEKER_STAGE");
	if (stage == "prefs") stagePrefs(window);
	else if (stage == "persistwrite") stagePersistWrite(window);
	else if (stage == "persistcheck") stagePersistCheck(window);
	else if (stage == "behavior") stageBehavior(window);
	else if (stage == "live") stageLive(window);
	else if (stage == "map") stageMap(window);
	else if (stage == "both") stageBoth(window);
	else if (stage == "views") stageViews(window);
	else if (stage == "lifecycle") stageLifecycle(window);
	else if (stage == "immediate") stageImmediate(window);
	else if (stage == "drag") stageDrag(window);
	else if (stage == "ctrltab") stageCtrlTab(window);
	else if (stage == "mapreload") stageMapReload(window);
	else if (stage == "writeprotect") stageWriteProtect(window);
	else if (stage == "geometry") stageGeometry(window);
	else qFatal("Document peeker: unknown stage %s", stage.toUtf8().constData());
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
		qFatal("Document peeker: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
