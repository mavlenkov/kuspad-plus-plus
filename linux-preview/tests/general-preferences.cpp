// Behavioural probe of IDD_PREFERENCE_SUB_GENERAL in the port: hidden menu
// bar with real Alt/F10 access, independent right quick commands, hidden
// status bar, restart-applied dialog font, persistence across restarts and
// the interaction with the special view modes.
#include "menuCmdID.h"
#include "shortcut-mapper.h"
#include "ScintillaEditBase.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <functional>
#include <cstdlib>

namespace
{

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("General preferences: %s", message);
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
			return;
		}
	qFatal("General preferences: missing command %d", id);
}

void key(QWidget *target, int qtKey, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
	QKeyEvent press(QEvent::KeyPress, qtKey, modifiers);
	QApplication::sendEvent(target, &press);
	QKeyEvent release(QEvent::KeyRelease, qtKey, modifiers);
	QApplication::sendEvent(target, &release);
	qApp->processEvents();
}

void keyPressOnly(QWidget *target, int qtKey, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
	QKeyEvent press(QEvent::KeyPress, qtKey, modifiers);
	QApplication::sendEvent(target, &press);
	qApp->processEvents();
}

void keyReleaseOnly(QWidget *target, int qtKey, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
	QKeyEvent release(QEvent::KeyRelease, qtKey, modifiers);
	QApplication::sendEvent(target, &release);
	qApp->processEvents();
}

QWidget *focused(QWidget *fallback)
{
	return QApplication::focusWidget() ? QApplication::focusWidget() : fallback;
}

bool popupOpen()
{
	return QApplication::activePopupWidget() != nullptr;
}

void closePopup()
{
	if (auto *popup = QApplication::activePopupWidget())
		key(popup, Qt::Key_Escape);
	qApp->processEvents();
}

QWidget *corner(QMainWindow &window)
{
	return window.menuBar()->cornerWidget(Qt::TopRightCorner);
}

void openPreferencesPage(QMainWindow &window, const std::function<void(QDialog *)> &body)
{
	// The dialog is application-modal: exec() never returns control here, so
	// the interaction is queued before the trigger and runs inside the nested
	// loop — the same pattern the ui-language probe uses.
	QTimer::singleShot(0, [body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		dialog->findChild<QListWidget *>()->setCurrentRow(0);
		qApp->processEvents();
		body(dialog);
		dialog->accept();
		qApp->processEvents();
	});
	command(window, IDM_SETTING_PREFERENCE);
}

// Full interactive behaviour in one session: checkboxes apply live, the
// transient Alt/F10 loop opens and closes, shortcuts survive the hidden bar.
void stageUi(QMainWindow &window)
{
	check(window.menuBar()->isVisible(), "menu bar starts visible in a clean profile");
	check(corner(window) && corner(window)->isVisible(), "right quick commands start visible");
	check(window.statusBar()->isVisible(), "status bar starts visible");

	openPreferencesPage(window, [&](QDialog *dialog) {
		auto *hideMenu = dialog->findChild<QCheckBox *>("hideMenuBar");
		auto *hideRight = dialog->findChild<QCheckBox *>("hideMenuRightShortcuts");
		auto *hideStatus = dialog->findChild<QCheckBox *>("hideStatusBar");
		check(hideMenu && hideRight && hideStatus, "all three visibility checkboxes exist");
		check(dialog->findChild<QComboBox *>("dialogFontSize") && dialog->findChild<QComboBox *>("dialogFontName"),
			"dialog font combos exist");
		check(!hideMenu->isChecked() && !hideRight->isChecked() && !hideStatus->isChecked(), "factory defaults unchecked");
		hideMenu->click();
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "menu bar hides live");
		check(settings().value("Interface/HideMenuBar", false).toBool(), "menu choice persisted immediately");
	});
	check(window.menuBar()->isHidden(), "menu stays hidden after Preferences closes");
	check(window.statusBar()->isVisible(), "status bar unaffected by the menu choice");

	// F10 is the documented access: the bar appears and the first menu opens.
	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	check(window.menuBar()->isVisible(), "F10 shows the bar transiently");
	check(popupOpen(), "F10 opens the first menu");
	closePopup();
	check(!popupOpen(), "Escape closes the menu loop");
	QTimer::singleShot(400, [&window] {
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "bar returns hidden when the loop exits");

		// Bare Alt press-release is the second documented access key.
		keyPressOnly(focused(&window), Qt::Key_Alt, Qt::AltModifier);
		keyReleaseOnly(focused(&window), Qt::Key_Alt, Qt::NoModifier);
		qApp->processEvents();
		check(window.menuBar()->isVisible() && popupOpen(), "bare Alt opens the menu loop");
		closePopup();
		QTimer::singleShot(400, [&window] {
			check(window.menuBar()->isHidden(), "bar re-hides after the Alt loop");

			// Alt-bearing input must not trigger the transient loop: simulate
			// an Alt+X chord — nothing may open.
			keyPressOnly(focused(&window), Qt::Key_Alt, Qt::AltModifier);
			keyPressOnly(focused(&window), Qt::Key_X, Qt::AltModifier);
			keyReleaseOnly(focused(&window), Qt::Key_X, Qt::AltModifier);
			keyReleaseOnly(focused(&window), Qt::Key_Alt, Qt::NoModifier);
			qApp->processEvents();
			check(!popupOpen() && window.menuBar()->isHidden(), "Alt+letter chord never opens the transient loop");

			// A window-level shortcut still fires with the bar hidden: Ctrl+N
			// must create a document exactly like with the bar visible.
			// WindowShortcut matching needs the window active; the offscreen
			// platform drops activation when a grab popup closes, exactly like
			// a real focus steal — the user clicking back into the window is
			// what activateWindow stands in for here.
			window.activateWindow();
			if (auto *tabs0 = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")))
				if (tabs0->currentWidget())
					tabs0->currentWidget()->setFocus();
			qApp->processEvents();
			auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
			check(tabs, "main tabs exist");
			const int before = tabs->count();
			keyPressOnly(focused(&window), Qt::Key_N, Qt::ControlModifier);
			keyReleaseOnly(focused(&window), Qt::Key_N, Qt::ControlModifier);
			qApp->processEvents();
			check(tabs->count() == before + 1, "Ctrl+N works with the menu hidden");

			// Restore visibility live: the user is never locked out.
			openPreferencesPage(window, [&](QDialog *dialog) {
				dialog->findChild<QCheckBox *>("hideMenuBar")->click();
				qApp->processEvents();
				check(window.menuBar()->isVisible(), "unchecking restores the bar live inside the open dialog");
				// Now exercise the remaining two checkboxes to their hidden state.
				dialog->findChild<QCheckBox *>("hideMenuRightShortcuts")->click();
				qApp->processEvents();
				check(corner(window) && corner(window)->isHidden(), "right quick commands hide independently live");
				dialog->findChild<QCheckBox *>("hideStatusBar")->click();
				qApp->processEvents();
				check(window.statusBar()->isHidden(), "status bar hides live");
			});
			check(settings().value("Interface/HideMenuRightShortcuts", false).toBool(), "right shortcut choice persisted");
			check(settings().value("Interface/HideStatusBar", false).toBool(), "status bar choice persisted");
			check(window.menuBar()->isVisible(), "menu visible at the end of the ui stage");
			check(corner(window)->isHidden() && window.statusBar()->isHidden(), "right commands and status bar hidden at the end");
			std::printf("PASS %s live visibility, Alt/F10 loop, chords and shortcuts\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
			std::fflush(stdout);
			std::exit(0);
		});
	});
}

// Category column width regression of the Preferences dialog: the widest
// localized title must fit the visible viewport in every language, a live
// language switch resizes the column in place, enlarged dialog fonts stay
// readable, and the pinned width never exceeds the screen cap — tight
// desktops fall back to horizontal scrolling instead of pushing the dialog
// off-screen or squeezing the column below readability.
void stageCategoryWidth(QMainWindow &window)
{
	struct Measure {
		int maxText = 0;
		int contentHint = 0;
		int viewportWidth = 0;
		int fixedWidth = 0;
		int cap = 0;
	};
	const auto measure = [](QDialog *dialog, const char *tag, Measure &out) {
		auto *list = dialog->findChild<QListWidget *>();
		check(list && list->count() > 10, "category list populated");
		check(list->minimumWidth() == list->maximumWidth() && list->minimumWidth() > 0, "category column width is pinned");
		check(list->horizontalScrollBarPolicy() != Qt::ScrollBarAlwaysOff, "horizontal scrolling stays available for tight screens");
		// Tight-screen accessibility structure: the pages live inside a
		// resizable scroll area and the Close button is inside the visible
		// dialog rect, so neither is ever pushed off the window.
		auto *scroll = dialog->findChild<QScrollArea *>("preferencesPageScroll");
		check(scroll && scroll->widgetResizable() && scroll->widget(), "pages scroll area exists and resizes");
		auto *closeButton = dialog->findChild<QPushButton *>("preferencesClose");
		check(closeButton, "close button exists");
		const QRect closeRect(closeButton->mapTo(dialog, QPoint(0, 0)), closeButton->size());
		check(dialog->rect().contains(closeRect), "close button fully inside the dialog");
		if (const QScreen *screen = dialog->screen())
		{
			const QRect available = screen->availableGeometry();
			check(dialog->width() <= available.width() && dialog->height() <= available.height(),
				"dialog never exceeds the available desktop");
		}
		for (int i = 0; i < list->count(); ++i)
			out.maxText = qMax(out.maxText, list->fontMetrics().horizontalAdvance(list->item(i)->text()));
		out.contentHint = list->sizeHintForColumn(0);
		out.viewportWidth = list->viewport()->width();
		// The pinned constraint is the design width; the realized width can
		// still be smaller when the whole dialog is clamped to a tight screen,
		// which no column sizing can prevent — the right pages have their own
		// minimum. Assertions below separate the two.
		out.fixedWidth = list->minimumWidth();
		const QScreen *screen = list->screen();
		if (screen)
			out.cap = qMax(140, screen->availableGeometry().width() / 3);
		if (out.fixedWidth > out.cap)
			qFatal("Category width: %s column %dpx exceeds the screen cap %dpx", tag, out.fixedWidth, out.cap);
		const bool screenClamped = screen && dialog->width() >= screen->availableGeometry().width() - 2;
		if (out.fixedWidth < out.cap && !screenClamped)
		{
			// Uncapped and unclamped: the full content must be visible — this
			// is the exact clipping the user reported.
			if (out.viewportWidth < out.contentHint)
				qFatal("Category width: %s viewport %dpx clips the content hint %dpx", tag, out.viewportWidth, out.contentHint);
			if (out.viewportWidth < out.maxText)
				qFatal("Category width: %s viewport %dpx clips the widest title %dpx", tag, out.viewportWidth, out.maxText);
		}
		else if (out.contentHint > out.viewportWidth && list->horizontalScrollBar()->maximum() <= 0)
		{
			// Tight-screen fallback: whatever does not fit must remain
			// reachable through the horizontal scrollbar.
			qFatal("Category width: %s clipped content %dpx without horizontal scrolling", tag, out.contentHint);
		}
	};

	int measurePasses = 0;
	int firstContentWidth = 0;
	openPreferencesPage(window, [&](QDialog *dialog) {
		Measure first;
		measure(dialog, "initial", first);
		firstContentWidth = first.fixedWidth;
		measurePasses++;

		// Live language switch inside the open dialog — the column must be
		// re-sized by the rebuild, not frozen at the opening language.
		auto *languages = dialog->findChild<QComboBox *>("uiLanguage");
		check(languages && languages->count() > 1, "language combo exists");
		const QString current = languages->currentData().toString();
		int target = -1;
		for (int i = 0; i < languages->count(); ++i)
			if (!languages->itemData(i).toString().isEmpty() && languages->itemData(i).toString() != current)
			{
				target = i;
				break;
			}
		check(target >= 0, "a non-English catalog language is available");
		languages->setCurrentIndex(target);
		qApp->processEvents();
		Measure switched;
		measure(dialog, "switched", switched);
		check(switched.fixedWidth != 0, "column width survives the live language switch");
		measurePasses++;
	});
	check(measurePasses == 2, "initial and language-switched measurements done");

	// Enlarged application font: a reopened dialog must size the column from
	// the wider metrics — nothing is cached across openings.
	const QFont base = QApplication::font("QDialog");
	QFont bigger(base);
	bigger.setPointSize(qMax(6, base.pointSize() + 5));
	QApplication::setFont(bigger, "QDialog");
	openPreferencesPage(window, [&](QDialog *dialog) {
		Measure wide;
		measure(dialog, "enlarged font", wide);
		check(wide.fixedWidth >= firstContentWidth, "enlarged font never shrinks the pinned column below the default");
	});
	std::printf("PASS %s preferences category column width\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Seeded hidden state at startup: everything hidden before the first show,
// access still real, modes keep the configuration, restore through the dialog.
void stagePersist(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden at startup from the persisted setting");
	check(corner(window) && corner(window)->isHidden(), "right quick commands hidden at startup");
	check(window.statusBar()->isHidden(), "status bar hidden at startup");

	// F10 still reaches the menus — the user is never locked out of Settings.
	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	check(popupOpen(), "F10 loop opens with everything hidden");
	closePopup();
	QTimer::singleShot(400, [&window] {
		check(window.menuBar()->isHidden(), "transient bar hides again in the persisted configuration");

		// Fullscreen with a user-hidden menu: inside and after the mode the
		// configuration survives exactly like the original's capture.
		command(window, IDM_VIEW_FULLSCREENTOGGLE);
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "menu stays hidden inside fullscreen");
		command(window, IDM_VIEW_FULLSCREENTOGGLE);
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "menu stays hidden after fullscreen");

		// Post-it: the user-hidden status bar must not reappear on exit.
		command(window, IDM_VIEW_POSTIT);
		qApp->processEvents();
		command(window, IDM_VIEW_POSTIT);
		qApp->processEvents();
		check(window.statusBar()->isHidden(), "user-hidden status bar survives post-it");
		check(window.menuBar()->isHidden(), "user-hidden menu survives post-it");

		// Restore everything through the real dialog: no lockout ever.
		openPreferencesPage(window, [](QDialog *dialog) {
			dialog->findChild<QCheckBox *>("hideMenuBar")->click();
			dialog->findChild<QCheckBox *>("hideMenuRightShortcuts")->click();
			dialog->findChild<QCheckBox *>("hideStatusBar")->click();
			qApp->processEvents();
		});
		check(window.menuBar()->isVisible() && corner(window)->isVisible() && window.statusBar()->isVisible(),
			"everything restored through the dialog in the seeded profile");
		std::puts("PASS persisted hidden startup, mode interaction and restore");
		std::fflush(stdout);
		std::exit(0);
	});
}

// Choose a deliberately non-default dialog font through the real combos.
void stageFontSet(QMainWindow &window)
{
	openPreferencesPage(window, [&](QDialog *dialog) {
		auto *name = dialog->findChild<QComboBox *>("dialogFontName");
		auto *size = dialog->findChild<QComboBox *>("dialogFontSize");
		check(name && size && name->count() > 3, "font combos populated");
		const QString system = QApplication::font().family();
		int chosen = -1;
		for (int i = 0; i < name->count() && chosen < 0; ++i)
			if (name->itemText(i) != system && !name->itemText(i).isEmpty())
				chosen = i;
		check(chosen >= 0, "a non-system family exists to choose");
		name->setCurrentIndex(chosen);
		const int index14 = size->findData(14);
		check(index14 >= 0, "size 14 in the original size list");
		size->setCurrentIndex(index14);
		qApp->processEvents();
	});
	check(settings().value("Interface/DialogFontSize").toInt() == 14, "font size persisted");
	check(!settings().value("Interface/DialogFontName").toString().isEmpty(), "font name persisted");
	// The running session must NOT re-font its dialogs: restart-only exactly
	// like the original.
	QDialog probe;
	probe.ensurePolished();
	check(probe.font().pointSize() != 14 || probe.font().family() != settings().value("Interface/DialogFontName").toString(),
		"the running session keeps the system dialog font");
	std::puts("PASS dialog font chosen through the real controls and persisted");
	std::fflush(stdout);
	std::exit(0);
}

void stageFontVerify(QMainWindow &window)
{
	const QString family = settings().value("Interface/DialogFontName").toString();
	check(!family.isEmpty() && settings().value("Interface/DialogFontSize").toInt() == 14, "font settings survived the restart");
	QDialog dialog;
	QLabel inside("x", &dialog);
	dialog.ensurePolished();
	inside.ensurePolished();
	check(dialog.font().family() == family && dialog.font().pointSize() == 14, "dialog carries the configured font after restart");
	check(inside.font().family() == family && inside.font().pointSize() == 14, "dialog children inherit the configured font");
	check(window.menuBar()->font().family() != family || window.menuBar()->font().pointSize() != 14,
		"menu bar keeps its own font");
	// The editor surface: Scintilla renders its own style fonts — the widget
	// font staying off the configured family is the visible proof of the
	// document contents being untouched.
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs && tabs->currentWidget(), "editor exists");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(editor, "editor widget");
	char styleFont[256] = {};
	editor->send(SCI_STYLEGETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(styleFont));
	check(QString::fromUtf8(styleFont) != family, "document rendering font untouched by the dialog font");
	std::puts("PASS restart-applied dialog font, editor and menus untouched");
	std::fflush(stdout);
	std::exit(0);
}

// Fullscreen + post-it composition with a visible-menu configuration: the
// modes must restore exactly what was visible before them.
void stageModes(QMainWindow &window)
{
	check(window.menuBar()->isVisible() && window.statusBar()->isVisible(), "everything visible in the clean modes profile");
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	check(window.menuBar()->isHidden(), "fullscreen hides the menu");
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	check(window.menuBar()->isVisible(), "fullscreen exit restores a user-visible menu");
	command(window, IDM_VIEW_POSTIT);
	qApp->processEvents();
	check(window.statusBar()->isHidden(), "post-it hides the status bar");
	command(window, IDM_VIEW_POSTIT);
	qApp->processEvents();
	check(window.statusBar()->isVisible() && window.menuBar()->isVisible(), "post-it exit restores visible chrome");
	// Focus restoration after the modes, proven by real input: the editor
	// accepts typed text again exactly like the original returning focus to
	// the edit view. The offscreen platform drops activation on mode
	// transitions, so the probe clicks the window back first.
	window.activateWindow();
	auto *editor = qobject_cast<ScintillaEditBase *>(window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
	check(editor, "editor exists after the modes");
	editor->setFocus();
	qApp->processEvents();
	const auto lengthBefore = editor->send(SCI_GETLENGTH);
	QKeyEvent typeA(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
	QApplication::sendEvent(editor, &typeA);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == lengthBefore + 1, "typed input reaches the editor after the modes");
	editor->send(SCI_UNDO);
	qApp->processEvents();
	std::puts("PASS special modes restore visible chrome and focus");
	std::fflush(stdout);
	std::exit(0);
}

// The root menu bar entry whose popup is currently open, or -1.
int openRootMenu(QMainWindow &window)
{
	auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
	if (!popup)
		return -1;
	const auto actions = window.menuBar()->actions();
	for (int i = 0; i < actions.size(); ++i)
		if (actions.at(i)->menu() == popup)
			return i;
	return -2; // a popup that is no root menu of the bar
}

// Modal and alien refusal: F10/Alt inside the modal Preferences dialog and
// inside an alien popup never open the menu loop, and a user binding of F10
// wins over the menu activation exactly like an original accelerator.
void stageModalGuard(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden at startup in the guard profile");

	// 1. Inside the modal dialog the menu access keys belong to the dialog.
	openPreferencesPage(window, [&](QDialog *dialog) {
		key(dialog, Qt::Key_F10);
		qApp->processEvents();
		check(!popupOpen() && window.menuBar()->isHidden(), "F10 inside the modal dialog opens no menu loop");
		keyPressOnly(dialog, Qt::Key_Alt, Qt::AltModifier);
		keyReleaseOnly(dialog, Qt::Key_Alt, Qt::NoModifier);
		qApp->processEvents();
		check(!popupOpen() && window.menuBar()->isHidden(), "bare Alt inside the modal dialog opens no menu loop");
	});
	QTimer::singleShot(300, [&window] {
		check(window.menuBar()->isHidden(), "bar still hidden after the dialog closed");

		// 2. An alien popup — anything but a root menu of the bar — owns its keys.
		QMenu alien;
		alien.addAction(QStringLiteral("alien"));
		alien.popup(window.mapToGlobal(QPoint(30, 30)));
		qApp->processEvents();
		check(QApplication::activePopupWidget() == &alien, "alien popup active");
		key(&alien, Qt::Key_F10);
		qApp->processEvents();
		check(QApplication::activePopupWidget() == &alien || !popupOpen(), "F10 never replaces an alien popup with the menu loop");
		check(window.menuBar()->isHidden(), "alien popup keeps the bar hidden");
		key(&alien, Qt::Key_Escape);
		qApp->processEvents();
		check(!popupOpen(), "alien popup closed");

		// 3. A user-bound F10 belongs to its command: no menu activation at
		// all, and the binding fires — the original accelerator behaviour.
		QAction *victim = nullptr;
		for (auto *item : window.findChildren<QAction *>())
			if (item->data().toInt() == IDM_FILE_NEW && item->isEnabled())
				victim = item;
		check(victim, "IDM_FILE_NEW action exists");
		const auto original = victim->shortcuts();
		victim->setShortcut(QKeySequence(Qt::Key_F10));
		qApp->processEvents();
		auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
		const int before = tabs->count();
		window.activateWindow();
		tabs->currentWidget()->setFocus();
		qApp->processEvents();
		key(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(!popupOpen() && window.menuBar()->isHidden(), "user-bound F10 opens no menu loop");
		check(tabs->count() == before + 1, "user-bound F10 fires its command");
		victim->setShortcuts(original);
		qApp->processEvents();

		// 4. With the binding gone the same key opens the loop again.
		key(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(popupOpen(), "unbound F10 opens the loop again");
		closePopup();
		std::puts("PASS modal/alien refusal and user-bound F10 precedence");
		std::fflush(stdout);
		std::exit(0);
	});
}

// Root navigation inside the transient loop after a fullscreen round-trip —
// the acceptance sequence. Left/Right hop across root menus, submenu input
// stays Qt's own, selection and Escape close the loop with the bar hidden
// again and focus back in the editor.
void stageNavigation(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden at startup in the navigation profile");
	// The exact acceptance composition: hidden menu, fullscreen in and out.
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	check(window.menuBar()->isHidden(), "menu still hidden after the fullscreen round-trip");
	window.activateWindow();
	if (auto *tabs0 = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")))
		if (tabs0->currentWidget())
			tabs0->currentWidget()->setFocus();
	qApp->processEvents();

	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	check(openRootMenu(window) == 0, "F10 opens the first root menu");

	auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
	key(popup, Qt::Key_Right);
	qApp->processEvents();
	check(openRootMenu(window) == 1, "Right hops to the second root menu");
	key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Right);
	qApp->processEvents();
	check(openRootMenu(window) == 2, "Right hops to the third root menu");
	key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Left);
	qApp->processEvents();
	check(openRootMenu(window) == 1, "Left hops back to the second root menu");
	const int last = window.menuBar()->actions().size() - 1;
	key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Left);
	key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Left);
	qApp->processEvents();
	check(openRootMenu(window) == last, "Left wraps around to the last root menu");

	// Submenu input is Qt's own: Right on a highlighted item carrying a
	// submenu opens the submenu instead of hopping. Find a root menu with a
	// submenu item — the first root menu always has one in this menu set.
	key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Escape);
	qApp->processEvents();
	QTimer::singleShot(400, [&window] {
		key(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(openRootMenu(window) == 0, "loop reopened at the first root menu");
		auto *root = qobject_cast<QMenu *>(QApplication::activePopupWidget());
		QAction *withSub = nullptr;
		for (auto *item : root->actions())
			if (item->menu() && item->isEnabled())
			{
				withSub = item;
				break;
			}
		check(withSub, "first root menu has a submenu item");
		root->setActiveAction(withSub);
		qApp->processEvents();
		key(root, Qt::Key_Right);
		qApp->processEvents();
		check(withSub->menu()->isVisible(), "Right on a submenu item opens the submenu, no hop");
		// Left inside the submenu chain closes the submenu — Qt's own again.
		key(withSub->menu(), Qt::Key_Left);
		qApp->processEvents();
		check(!withSub->menu()->isVisible() && root->isVisible(), "Left closes the submenu back to the root");
		// The highlight stays on the submenu parent after the close, so Right
		// would re-enter it — exactly like the original. Move the highlight to
		// a leaf item first: the hop belongs to the leaf positions.
		QAction *leaf = nullptr;
		for (auto *item : root->actions())
			if (!item->menu() && !item->isSeparator() && item->isEnabled())
			{
				leaf = item;
				break;
			}
		check(leaf, "first root menu has a leaf item");
		root->setActiveAction(leaf);
		qApp->processEvents();
		key(root, Qt::Key_Right);
		qApp->processEvents();
		check(openRootMenu(window) == 1, "Right on a leaf item hops across the root menus");

		// Escape closes the loop: the bar re-hides and the focus returns to
		// the editor — proven by real typed input afterwards.
		key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Escape);
		qApp->processEvents();
		check(!popupOpen(), "Escape closes the whole loop");
		QTimer::singleShot(400, [&window] {
			check(window.menuBar()->isHidden(), "bar re-hidden after Escape");
			auto *editor = qobject_cast<ScintillaEditBase *>(window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
			check(editor, "editor exists");
			const auto lengthBefore = editor->send(SCI_GETLENGTH);
			QKeyEvent typeA(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
			QApplication::sendEvent(focused(editor), &typeA);
			qApp->processEvents();
			check(editor->send(SCI_GETLENGTH) == lengthBefore + 1, "focus returned to the editor after the loop");
			editor->send(SCI_UNDO);
			qApp->processEvents();

			// Activation by F10 twice toggles the loop closed — no slot
			// multiplication: a single watcher follows the hops.
			key(focused(&window), Qt::Key_F10);
			qApp->processEvents();
			check(popupOpen(), "loop reopened for the toggle check");
			key(qobject_cast<QMenu *>(QApplication::activePopupWidget()), Qt::Key_Right);
			qApp->processEvents();
			QTimer::singleShot(500, [&window] {
				key(focused(&window), Qt::Key_F10);
				qApp->processEvents();
				check(!popupOpen(), "second F10 inside the loop closes it after a hop");
				QTimer::singleShot(400, [&window] {
					check(window.menuBar()->isHidden(), "bar re-hidden after the toggle close");
					std::puts("PASS root navigation, submenu behaviour, close paths and focus return");
					std::fflush(stdout);
					std::exit(0);
				});
			});
		});
	});
}

// Independent dialog font halves: only the size written through the real
// combo — the family key must stay absent from the profile.
void stageFontSetSize(QMainWindow &window)
{
	openPreferencesPage(window, [&](QDialog *dialog) {
		auto *size = dialog->findChild<QComboBox *>("dialogFontSize");
		const int index14 = size->findData(14);
		check(index14 >= 0, "size 14 listed");
		size->setCurrentIndex(index14);
		qApp->processEvents();
	});
	check(settings().value("Interface/DialogFontSize").toInt() == 14, "size persisted alone");
	check(!settings().contains("Interface/DialogFontName"), "family key untouched when only the size changes");
	std::puts("PASS size-only font persisted independently");
	std::fflush(stdout);
	std::exit(0);
}

void stageFontVerifySize(QMainWindow &window)
{
	QDialog dialog;
	dialog.ensurePolished();
	const QFont system = QApplication::font("QDialog");
	check(dialog.font().pointSize() == 14, "size-only choice applies after restart");
	check(dialog.font().family() == system.family(), "size-only choice keeps the system family");
	std::puts("PASS restart font: configured size with system family");
	std::fflush(stdout);
	std::exit(0);
}

void stageFontSetName(QMainWindow &window)
{
	openPreferencesPage(window, [&](QDialog *dialog) {
		auto *name = dialog->findChild<QComboBox *>("dialogFontName");
		const QString system = QApplication::font().family();
		int chosen = -1;
		for (int i = 0; i < name->count() && chosen < 0; ++i)
			if (!name->itemText(i).isEmpty() && name->itemText(i) != system)
				chosen = i;
		check(chosen >= 0, "a non-system family exists");
		name->setCurrentIndex(chosen);
		qApp->processEvents();
	});
	check(!settings().value("Interface/DialogFontName").toString().isEmpty(), "family persisted alone");
	check(!settings().contains("Interface/DialogFontSize"), "size key untouched when only the family changes");
	std::puts("PASS family-only font persisted independently");
	std::fflush(stdout);
	std::exit(0);
}

void stageFontVerifyName(QMainWindow &window)
{
	const QString family = settings().value("Interface/DialogFontName").toString();
	QDialog dialog;
	dialog.ensurePolished();
	const QFont system = QApplication::font("QDialog");
	check(dialog.font().family() == family, "family-only choice applies after restart");
	check(dialog.font().pointSize() == system.pointSize(), "family-only choice keeps the system size");
	std::puts("PASS restart font: configured family with system size");
	std::fflush(stdout);
	std::exit(0);
}

// A family that does not exist on this machine degrades to the system family
// while the configured size still applies — the safe Linux fallback.
void stageFontVerifyBogus(QMainWindow &window)
{
	QDialog dialog;
	dialog.ensurePolished();
	const QFont system = QApplication::font("QDialog");
	check(dialog.font().pointSize() == 12, "configured size survives a missing family");
	check(dialog.font().family() == system.family(), "missing family falls back to the system family");
	std::puts("PASS restart font: missing family fallback keeps the size");
	std::fflush(stdout);
	std::exit(0);
}

// Live visibility changes INSIDE the special modes win over the entry state
// in both directions — the exit restore follows the current configuration.
void stageModesLive(QMainWindow &window)
{
	check(window.menuBar()->isVisible() && window.statusBar()->isVisible(), "everything visible at the start");
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	check(window.menuBar()->isHidden(), "fullscreen hides the menu");
	// Hide the menu by preference INSIDE the mode: the mode keeps owning the
	// chrome (the bar does not reappear mid-mode), the choice persists.
	openPreferencesPage(window, [&](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("hideMenuBar")->click();
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "mode still owns the hidden bar after the live toggle");
	});
	QTimer::singleShot(300, [&window] {
		check(settings().value("Interface/HideMenuBar", false).toBool(), "choice persisted inside the mode");
		command(window, IDM_VIEW_FULLSCREENTOGGLE);
		qApp->processEvents();
		check(window.menuBar()->isHidden(), "fullscreen exit keeps the NEW hidden state — not the stale visible capture");

		// The reverse direction inside the mode: show again, exit, visible.
		command(window, IDM_VIEW_FULLSCREENTOGGLE);
		qApp->processEvents();
		openPreferencesPage(window, [&](QDialog *dialog) {
			dialog->findChild<QCheckBox *>("hideMenuBar")->click();
			qApp->processEvents();
		});
		QTimer::singleShot(300, [&window] {
			check(!settings().value("Interface/HideMenuBar", true).toBool(), "reverse choice persisted inside the mode");
			command(window, IDM_VIEW_FULLSCREENTOGGLE);
			qApp->processEvents();
			check(window.menuBar()->isVisible(), "fullscreen exit restores the NEW visible state");

			// Post-it and the status bar, both directions nested with
			// fullscreen: hide the status inside the nested composition.
			command(window, IDM_VIEW_FULLSCREENTOGGLE);
			qApp->processEvents();
			command(window, IDM_VIEW_POSTIT);
			qApp->processEvents();
			openPreferencesPage(window, [&](QDialog *dialog) {
				dialog->findChild<QCheckBox *>("hideStatusBar")->click();
				dialog->findChild<QCheckBox *>("hideMenuBar")->click();
				qApp->processEvents();
			});
			QTimer::singleShot(300, [&window] {
				command(window, IDM_VIEW_POSTIT);
				qApp->processEvents();
				command(window, IDM_VIEW_FULLSCREENTOGGLE);
				qApp->processEvents();
				check(window.statusBar()->isHidden(), "nested exit keeps the NEW hidden status bar");
				check(window.menuBar()->isHidden(), "nested exit keeps the NEW hidden menu");
				// And back to fully visible without a restart.
				openPreferencesPage(window, [](QDialog *dialog) {
					dialog->findChild<QCheckBox *>("hideStatusBar")->click();
					dialog->findChild<QCheckBox *>("hideMenuBar")->click();
					qApp->processEvents();
				});
				QTimer::singleShot(300, [&window] {
					check(window.menuBar()->isVisible() && window.statusBar()->isVisible(),
						"everything restored live without a restart");
					std::puts("PASS in-mode visibility changes win in both directions, nested modes included");
					std::fflush(stdout);
					std::exit(0);
				});
			});
		});
	});
}

// Two physically independent fast F10 presses toggle the loop closed — the
// re-delivery protection must distinguish copies of one press (no release in
// between) from a real second press, however quickly it follows.
void stageF10Toggle(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden in the toggle profile");
	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	check(popupOpen(), "first F10 opens the loop");
	// The second press immediately after the popup appeared — far inside the
	// old 300 ms guard window — is a genuine toggle-off.
	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	check(!popupOpen(), "fast independent second F10 closes the loop");
	QTimer::singleShot(400, [&window] {
		check(!popupOpen() && window.menuBar()->isHidden(), "nothing reopens after the toggle close");

		// Copies of one press arrive WITHOUT an intervening release: they
		// must neither open a second loop nor close the one just opened.
		keyPressOnly(focused(&window), Qt::Key_F10);
		keyPressOnly(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(popupOpen(), "re-delivered copies of one press open the loop exactly once");
		keyReleaseOnly(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(popupOpen(), "the release of the copied press keeps the loop open");
		key(focused(&window), Qt::Key_F10);
		qApp->processEvents();
		check(!popupOpen(), "the next genuine press closes the loop");
		std::puts("PASS fast double F10 toggles, re-delivered copies suppressed");
		std::fflush(stdout);
		std::exit(0);
	});
}

// A Scintilla-only binding of F10 in shortcuts.xml: the key reaches Scintilla
// in VK form exactly once — one SCI_CHARRIGHT over Cyrillic text moves the
// caret by one character (two bytes in UTF-8) — and never opens the menu.
void stageScintillaF10(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden in the scintilla key profile");
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(editor, "editor exists");
	check(editor->send(SCI_GETLENGTH) > 0, "document loaded");
	window.activateWindow();
	editor->setFocus();
	qApp->processEvents();
	editor->send(SCI_GOTOPOS, 0);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 0, "caret at the start");
	key(editor, Qt::Key_F10);
	qApp->processEvents();
	check(!popupOpen() && window.menuBar()->isHidden(), "scintilla-bound F10 never opens the menu loop");
	const auto pos = editor->send(SCI_GETCURRENTPOS);
	if (pos != 2)
		qFatal("General preferences: exactly one SCI_CHARRIGHT over one Cyrillic character: position 2, got %lld", static_cast<long long>(pos));
	// A second press is a second command — proof the delivery is repeatable
	// and not a one-shot side effect.
	key(editor, Qt::Key_F10);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 4, "second press repeats the command exactly once more");
	std::puts("PASS Scintilla-only F10 binding delivered in VK form exactly once, menu untouched");
	std::fflush(stdout);
	std::exit(0);
}

// The punctuation/keypad binding delivery: a trusted shortcuts.xml binds
// Ctrl+semicolon (VK_OEM_1 of 186) to SCI_CHARRIGHT over the Cyrillic fixture
// plus the default keypad zoom bindings. Every press must execute exactly
// once in the translated VK form, exact modifiers only, plain text input and
// the unbound combinations untouched, and the keypad divide must reset the
// zoom the keypad plus raised.
void stageScintillaKeys(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(editor, "editor exists");
	check(editor->send(SCI_GETLENGTH) > 0, "document loaded");
	window.activateWindow();
	editor->setFocus();
	qApp->processEvents();
	editor->send(SCI_GOTOPOS, 0);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 0, "caret at the start");
	// Ctrl+semicolon: one physical press, exactly one SCI_CHARRIGHT over one
	// Cyrillic character (2 bytes in UTF-8) — repeatability proves delivery.
	key(editor, Qt::Key_Semicolon, Qt::ControlModifier);
	qApp->processEvents();
	const auto first = editor->send(SCI_GETCURRENTPOS);
	if (first != 2)
		qFatal("General preferences: Ctrl+semicolon must move one Cyrillic character: position 2, got %lld", static_cast<long long>(first));
	key(editor, Qt::Key_Semicolon, Qt::ControlModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 4, "second press repeats exactly once more — no double execution");
	// Exact modifiers only: Ctrl+Shift+semicolon has no binding and must not move.
	key(editor, Qt::Key_Semicolon, Qt::ControlModifier | Qt::ShiftModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 4, "Ctrl+Shift+semicolon is unbound and leaves the caret alone");
	// The keypad zoom cycle: Ctrl+KP_Add zooms in twice, Ctrl+KP_Divide resets to 0.
	check(editor->send(SCI_GETZOOM) == 0, "zoom starts at zero");
	key(editor, Qt::Key_Plus, Qt::ControlModifier | Qt::KeypadModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == 1, "Ctrl+KP_Add zooms in once");
	key(editor, Qt::Key_Plus, Qt::ControlModifier | Qt::KeypadModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == 2, "Ctrl+KP_Add again reaches +2");
	key(editor, Qt::Key_Slash, Qt::ControlModifier | Qt::KeypadModifier);
	qApp->processEvents();
	const auto zoomAfterDivide = editor->send(SCI_GETZOOM);
	if (zoomAfterDivide != 0)
		qFatal("General preferences: Ctrl+KP_Divide must reset the zoom to 0, got %lld", static_cast<long long>(zoomAfterDivide));
	// The unbound keypad divide press must not swallow a following main-row
	// slash either: plain text input is untouched by the re-dispatch.
	editor->send(SCI_GOTOPOS, 0);
	const auto lengthBefore = editor->send(SCI_GETLENGTH);
	QKeyEvent typeSemicolon(QEvent::KeyPress, Qt::Key_Semicolon, Qt::NoModifier, QStringLiteral(";"));
	QApplication::sendEvent(editor, &typeSemicolon);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == lengthBefore + 1, "plain semicolon still types its character");
	std::puts("PASS punctuation/keypad Scintilla bindings: Ctrl+semicolon once per press, KP_Divide resets zoom, input intact");
	std::fflush(stdout);
	std::exit(0);
}

// Without any semicolon binding the same physical press does nothing at all —
// the re-dispatch is driven by the assigned bindings, not by the key itself.
void stageScintillaUnbound(QMainWindow &window)
{
	auto *editor = qobject_cast<ScintillaEditBase *>(window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
	check(editor, "editor exists");
	window.activateWindow();
	editor->setFocus();
	qApp->processEvents();
	editor->send(SCI_GOTOPOS, 0);
	qApp->processEvents();
	key(editor, Qt::Key_Semicolon, Qt::ControlModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 0, "unbound Ctrl+semicolon moves nothing");
	const auto lengthBefore = editor->send(SCI_GETLENGTH);
	key(editor, Qt::Key_Semicolon, Qt::ControlModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == lengthBefore, "unbound Ctrl+semicolon inserts nothing");
	std::puts("PASS unbound Ctrl+semicolon is inert");
	std::fflush(stdout);
	std::exit(0);
}

// The shifted-key class: Qt delivers the SHIFTED character as the key
// (Ctrl+Shift+[ is Qt::Key_BraceLeft, Ctrl+Shift+; is Qt::Key_Colon,
// Ctrl+Shift+5 is Qt::Key_Percent) while the bindings of shortcuts.xml are
// stored against the shift-independent physical VK. Over the UTF-8 fixture
// "Первый\r\nsecond 😀\r\n" x80 (2160 bytes, one single paragraph) the
// extend bindings must move the caret exactly as on Windows, the reassigned
// SCI_CHARRIGHT must answer both its ctrl+shift keys, and Shift-punctuation
// typing must stay plain text input.
void stageScintillaShifted(QMainWindow &window)
{
	// The capture path of the mapper (strokeFromSequence feeding vkForQtKey)
	// resolves the same shifted characters to their physical VKs.
	const auto stroke = NppShortcutMapper::strokeFromSequence(
		QKeySequence(Qt::Key_BraceLeft | Qt::CTRL | Qt::SHIFT));
	check(stroke.key == 0xdb && stroke.ctrl && stroke.shift && !stroke.alt,
		"mapper capture: Ctrl+Shift+[ records VK_OEM_4 with exact modifiers");
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Percent, false, true) == 0x35,
		"mapper capture: shifted percent resolves to the digit-five VK");
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Percent, false, false) == 0,
		"the shifted table never applies without Shift held (non-US layouts)");
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Plus, true) == 0x6b,
		"keypad plus still resolves to VK_ADD, never to the main-row plus");
	// '<' is two different physical keys: the ISO <> key keeps VK_OEM_102 by
	// its scan code (94/86, any shift), shifted comma of the main row resolves
	// to VK_OEM_COMMA — with the scan-less synthetic fallback on the main row.
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, true, 94) == 0xe2
		&& NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, true, 86) == 0xe2
		&& NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, false, 94) == 0xe2,
		"ISO scan codes keep VK_OEM_102 in any shift state");
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, true, 59) == 0xbc
		&& NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, true, 0) == 0xbc
		&& NppShortcutMapper::vkForQtKey(Qt::Key_Greater, false, true, 0) == 0xbe,
		"shifted comma/period resolve to VK_OEM_COMMA/VK_OEM_PERIOD");
	check(NppShortcutMapper::vkForQtKey(Qt::Key_Less, false, false, 59) == 0,
		"a real non-ISO scan without Shift is never stolen for VK_OEM_102");
	// Round trip of every keyOptions key with modifiers: a stroke built into
	// its sequence form must parse back to the identical VK — Ctrl+Shift+<>
	// (VK 226) included, where Key_Less in a stored sequence can only be the
	// ISO key itself because comma bindings use the unshifted comma key.
	for (const auto &option : NppShortcutMapper::keyOptions)
		if (option.vk)
		for (bool shiftBit : {false, true})
		{
			const NppShortcutMapper::KeyStroke stroke{true, false, shiftBit, option.vk};
			const auto back = NppShortcutMapper::strokeFromSequence(stroke.sequence());
			if (back.key != option.vk || back.ctrl != stroke.ctrl || back.shift != stroke.shift)
				qFatal("General preferences: round trip lost VK %#x shift %d — got VK %#x shift %d",
					option.vk, int(shiftBit), back.key, int(back.shift));
		}
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(editor, "editor exists");
	const auto length = editor->send(SCI_GETLENGTH);
	if (length != 2160)
		qFatal("General preferences: shifted fixture must be 2160 bytes, got %lld", static_cast<long long>(length));
	window.activateWindow();
	editor->setFocus();
	qApp->processEvents();
	editor->send(SCI_SETSEL, 0, 0);
	qApp->processEvents();
	// SCI_CHARRIGHT reassigned to Ctrl+Shift+semicolon: one press, one step
	// over one Cyrillic character — the press arrives as Qt::Key_Colon.
	key(editor, Qt::Key_Colon, Qt::ControlModifier | Qt::ShiftModifier);
	qApp->processEvents();
	if (editor->send(SCI_GETCURRENTPOS) != 2)
		qFatal("General preferences: Ctrl+Shift+semicolon must move one Cyrillic character: position 2, got %lld",
			static_cast<long long>(editor->send(SCI_GETCURRENTPOS)));
	// …and to its NextKey Ctrl+Shift+comma (VK 188), which arrives as
	// Qt::Key_Less — the scan-less synthetic press falls back to the main row.
	key(editor, Qt::Key_Less, Qt::ControlModifier | Qt::ShiftModifier);
	qApp->processEvents();
	if (editor->send(SCI_GETCURRENTPOS) != 4)
		qFatal("General preferences: Ctrl+Shift+comma must repeat the reassigned command: position 4, got %lld",
			static_cast<long long>(editor->send(SCI_GETCURRENTPOS)));
	// The same key event stamped with the ISO scan code is the <> key instead:
	// VK_OEM_102 has no binding here and must not move — the scan code wins.
	editor->send(SCI_SETSEL, 4, 4);
	editor->send(SCI_SETEMPTYSELECTION, 4);
	qApp->processEvents();
	{
		QKeyEvent isoPress(QEvent::KeyPress, Qt::Key_Less, Qt::ControlModifier | Qt::ShiftModifier, 94, 0, 0);
		QApplication::sendEvent(editor, &isoPress);
		QKeyEvent isoRelease(QEvent::KeyRelease, Qt::Key_Less, Qt::ControlModifier | Qt::ShiftModifier, 94, 0, 0);
		QApplication::sendEvent(editor, &isoRelease);
		qApp->processEvents();
	}
	check(editor->send(SCI_GETCURRENTPOS) == 4, "scan 94 is the ISO <> key, not the comma binding");
	{
		QKeyEvent commaPress(QEvent::KeyPress, Qt::Key_Less, Qt::ControlModifier | Qt::ShiftModifier, 59, 0, 0);
		QApplication::sendEvent(editor, &commaPress);
		QKeyEvent commaRelease(QEvent::KeyRelease, Qt::Key_Less, Qt::ControlModifier | Qt::ShiftModifier, 59, 0, 0);
		QApplication::sendEvent(editor, &commaRelease);
		qApp->processEvents();
	}
	check(editor->send(SCI_GETCURRENTPOS) == 6, "scan 59 is the comma key and fires the binding exactly once");
	struct { int qtKey; const char *name; sptr_t caret; sptr_t anchor; } cases[] =
	{
		{Qt::Key_BraceLeft, "Ctrl+Shift+[ paraupextend", 0, 4},
		{Qt::Key_BraceRight, "Ctrl+Shift+] paradownextend", 2160, 4},
		{Qt::Key_Question, "Ctrl+Shift+/ wordpartleftextend", 0, 4},
		{Qt::Key_Bar, "Ctrl+Shift+\\ wordpartrightextend", 12, 4},
	};
	for (const auto &one : cases)
	{
		editor->send(SCI_SETSEL, 4, 4);
		editor->send(SCI_SETEMPTYSELECTION, 4);
		qApp->processEvents();
		key(editor, one.qtKey, Qt::ControlModifier | Qt::ShiftModifier);
		qApp->processEvents();
		const auto caret = editor->send(SCI_GETCURRENTPOS);
		const auto anchorPos = editor->send(SCI_GETANCHOR);
		if (caret != one.caret || anchorPos != one.anchor)
			qFatal("General preferences: %s must select to %lld/%lld, got caret %lld anchor %lld", one.name,
				static_cast<long long>(one.caret), static_cast<long long>(one.anchor),
				static_cast<long long>(caret), static_cast<long long>(anchorPos));
	}
	// Exact modifiers only: Ctrl+Shift+brackets with Alt added have no binding.
	editor->send(SCI_SETSEL, 4, 4);
	editor->send(SCI_SETEMPTYSELECTION, 4);
	qApp->processEvents();
	key(editor, Qt::Key_BraceLeft, Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETCURRENTPOS) == 4 && editor->send(SCI_GETANCHOR) == 4,
		"Ctrl+Alt+Shift+[ is unbound and leaves caret and anchor alone");
	// Shifted punctuation without Ctrl is plain typing — the text arrives.
	editor->send(SCI_GOTOPOS, 0);
	const auto beforeType = editor->send(SCI_GETLENGTH);
	QKeyEvent typeColon(QEvent::KeyPress, Qt::Key_Colon, Qt::ShiftModifier, QStringLiteral(":"));
	QApplication::sendEvent(editor, &typeColon);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == beforeType + 1, "Shift+semicolon still types its colon");
	// Plain '<' input and Undo: the character arrives as text exactly once
	// and a single undo reverts it — the binding machinery never intercepts
	// unbound typing nor duplicates the insertion.
	editor->send(SCI_GOTOPOS, 0);
	const auto beforeLess = editor->send(SCI_GETLENGTH);
	QKeyEvent typeLess(QEvent::KeyPress, Qt::Key_Less, Qt::ShiftModifier, QStringLiteral("<"));
	QApplication::sendEvent(editor, &typeLess);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == beforeLess + 1, "plain less-than types its character exactly once");
	editor->send(SCI_UNDO);
	qApp->processEvents();
	check(editor->send(SCI_GETLENGTH) == beforeLess, "one undo reverts the less-than insertion");
	std::puts("PASS shifted punctuation/keypad class: ctrl+shift bindings exact, reassignments delivered, typing intact");
	std::fflush(stdout);
	std::exit(0);
}

// ini font sizes: invalid values fall back to the system size, valid ones off
// the pickable list still apply — and in every case the displayed pair IS the
// applied truth, the stored setting never rewritten by merely opening the page.
void stageFontInvalid(QMainWindow &window)
{
	const int ini = settings().value("Interface/DialogFontSize").toInt();
	const bool valid = ini >= 8 && ini <= 24;
	QDialog probe;
	probe.ensurePolished();
	const QFont system = QApplication::font("QDialog");
	const int expected = valid ? ini : system.pointSize();
	if (probe.font().pointSize() != expected)
		qFatal("General preferences: ini %d applied as %d, expected %d", ini, probe.font().pointSize(), expected);
	openPreferencesPage(window, [&](QDialog *dialog) {
		auto *size = dialog->findChild<QComboBox *>("dialogFontSize");
		check(size, "size combo exists");
		if (size->currentData().toInt() != expected)
			qFatal("General preferences: displayed size %d != applied size %d", size->currentData().toInt(), expected);
		check(size->findData(expected) >= 0, "the applied size is a real combo item, inserted when unlisted");
	});
	// Merely opening and closing the page must not rewrite the stored value:
	// the invalid ini entry survives exactly as the user wrote it.
	if (settings().value("Interface/DialogFontSize").toInt() != ini)
		qFatal("General preferences: ini size %d rewritten to %d without user input",
			ini, settings().value("Interface/DialogFontSize").toInt());
	std::puts("PASS ini size validation: applied and displayed agree, settings uncorrupted");
	std::fflush(stdout);
	std::exit(0);
}

// Ctrl+minus and Ctrl+KP_Subtract keep their default zoom bindings — the VK
// re-dispatch of the function keys must never rewrite punctuation delivery.
void stageZoomKeys(QMainWindow &window)
{
	auto *editor = qobject_cast<ScintillaEditBase *>(window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
	check(editor, "editor exists");
	window.activateWindow();
	editor->setFocus();
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == 0, "zoom starts at zero");
	keyPressOnly(editor, Qt::Key_Minus, Qt::ControlModifier);
	keyReleaseOnly(editor, Qt::Key_Minus, Qt::ControlModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == -1, "Ctrl+minus zooms out once");
	keyPressOnly(editor, Qt::Key_Minus, Qt::ControlModifier | Qt::KeypadModifier);
	keyReleaseOnly(editor, Qt::Key_Minus, Qt::ControlModifier | Qt::KeypadModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == -2, "Ctrl+keypad-minus zooms out once more");
	keyPressOnly(editor, Qt::Key_Plus, Qt::ControlModifier);
	keyReleaseOnly(editor, Qt::Key_Plus, Qt::ControlModifier);
	qApp->processEvents();
	check(editor->send(SCI_GETZOOM) == -1, "Ctrl+plus zooms back in");
	std::puts("PASS Ctrl+minus/keypad-minus/plus zoom bindings intact");
	std::fflush(stdout);
	std::exit(0);
}

// F10 deep inside a submenu chain of the transient loop closes the WHOLE
// loop: every popup hides, the bar re-hides, the focus returns to the editor.
void stageF10InSubmenu(QMainWindow &window)
{
	check(window.menuBar()->isHidden(), "menu hidden in the submenu profile");
	key(focused(&window), Qt::Key_F10);
	qApp->processEvents();
	auto *root = qobject_cast<QMenu *>(QApplication::activePopupWidget());
	check(root, "loop open");
	QAction *withSub = nullptr;
	for (auto *item : root->actions())
		if (item->menu() && item->isEnabled())
		{
			withSub = item;
			break;
		}
	check(withSub, "submenu item found");
	root->setActiveAction(withSub);
	qApp->processEvents();
	key(root, Qt::Key_Right);
	qApp->processEvents();
	check(withSub->menu()->isVisible(), "submenu chain open");
	// F10 aimed at the submenu itself — the deepest point of the chain.
	key(withSub->menu(), Qt::Key_F10);
	qApp->processEvents();
	check(!popupOpen(), "F10 inside the submenu closes the whole chain");
	QTimer::singleShot(400, [&window] {
		check(window.menuBar()->isHidden(), "bar re-hidden after the chain close");
		auto *editor = qobject_cast<ScintillaEditBase *>(window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
		const auto lengthBefore = editor->send(SCI_GETLENGTH);
		QKeyEvent typeA(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
		QApplication::sendEvent(focused(editor), &typeA);
		qApp->processEvents();
		check(editor->send(SCI_GETLENGTH) == lengthBefore + 1, "focus returned to the editor after the chain close");
		editor->send(SCI_UNDO);
		qApp->processEvents();
		std::puts("PASS F10 inside submenu closes the chain, bar hidden, focus returned");
		std::fflush(stdout);
		std::exit(0);
	});
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_GENERAL_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "persist") stagePersist(window);
	else if (stage == "fontset") stageFontSet(window);
	else if (stage == "fontverify") stageFontVerify(window);
	else if (stage == "modes") stageModes(window);
	else if (stage == "modal-guard") stageModalGuard(window);
	else if (stage == "navigation") stageNavigation(window);
	else if (stage == "fontset-size") stageFontSetSize(window);
	else if (stage == "fontverify-size") stageFontVerifySize(window);
	else if (stage == "fontset-name") stageFontSetName(window);
	else if (stage == "fontverify-name") stageFontVerifyName(window);
	else if (stage == "fontverify-bogus") stageFontVerifyBogus(window);
	else if (stage == "modes-live") stageModesLive(window);
	else if (stage == "f10-toggle") stageF10Toggle(window);
	else if (stage == "scintilla-f10") stageScintillaF10(window);
	else if (stage == "scintilla-keys") stageScintillaKeys(window);
	else if (stage == "categorywidth") stageCategoryWidth(window);
	else if (stage == "scintilla-unbound") stageScintillaUnbound(window);
	else if (stage == "scintilla-shifted") stageScintillaShifted(window);
	else if (stage == "font-invalid") stageFontInvalid(window);
	else if (stage == "zoom-keys") stageZoomKeys(window);
	else if (stage == "f10-submenu") stageF10InSubmenu(window);
	else qFatal("General preferences: unknown stage %s", stage.toUtf8().constData());
	// No fallback exit here: the interactive stages finish asynchronously
	// inside their own timers, and exiting early would skip them silently.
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
		qFatal("General preferences: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
