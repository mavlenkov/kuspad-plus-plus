// Behavioural probe of IDD_PREFERENCE_SUB_GENERAL in the port: hidden menu
// bar with real Alt/F10 access, independent right quick commands, hidden
// status bar, restart-applied dialog font, persistence across restarts and
// the interaction with the special view modes.
#include "menuCmdID.h"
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
#include <QSettings>
#include <QStatusBar>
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
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "notepad-plus-plus", "linux-preview");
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

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_GENERAL_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "persist") stagePersist(window);
	else if (stage == "fontset") stageFontSet(window);
	else if (stage == "fontverify") stageFontVerify(window);
	else if (stage == "modes") stageModes(window);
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
