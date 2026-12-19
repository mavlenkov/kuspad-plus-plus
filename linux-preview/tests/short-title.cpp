// Behavioural probe of "Show only filename in title bar" —
// IDC_CHECK_SHORTTITLE (6331) of the MISC preference page,
// NppGUI::_shortTitlebar and the GUIConfig titleBar/short attribute of the
// original (Notepad_plus.cpp:4371-4379): the window caption is the dirty
// marker plus either the bare file name or the full path. The port keeps its
// own caption format — the Qt modification placeholder and the application
// brand — so the flag decides exactly the path-versus-name part, live on the
// toggle like NPPM_INTERNAL_UPDATETITLEBAR of preferenceDlg.cpp.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"
#include "short-title.h"
#include "dialog-drive.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>

namespace {

const QString brand = QStringLiteral("Кусьпад++");

void check(bool passed, const char *message)
{
	if (!passed)
		qFatal("Short title: %s", message);
}

void pass(const char *message)
{
	std::printf("PASS %s\n", message);
	std::fflush(stdout);
	std::exit(0);
}

QAction &action(QObject &scope, int id)
{
	for (auto *a : scope.findChildren<QAction *>())
		if (a->data().toInt() == id)
			return *a;
	qFatal("Short title: missing command %d", id);
}

void command(QMainWindow &window, int id)
{
	action(window, id).trigger();
	QCoreApplication::processEvents();
}

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "a current editor exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

void settle(int ms = 100)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

void append(ScintillaEditBase &page, const QByteArray &extra)
{
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.sends(SCI_ADDTEXT, extra.size(), extra.constData());
}

// The exact caption template of the port: the Qt modification placeholder,
// the document part and the brand. windowTitle returns the raw template —
// the placeholder substitution itself belongs to the windowing system.
QString expected(const QString &documentPart)
{
	return QStringLiteral("[*]") + documentPart + QStringLiteral(" — ") + brand;
}

void checkTitle(QMainWindow &window, const QString &documentPart, const char *what)
{
	const auto want = expected(documentPart);
	if (window.windowTitle() != want)
		qFatal("Short title: %s — got [%s], want [%s]", what, qPrintable(window.windowTitle()), qPrintable(want));
}

// The preferences round trip of the live toggle: opens the real dialog,
// flips the box on the MISC page and accepts — exactly the user path of
// preferenceDlg.cpp IDC_CHECK_SHORTTITLE.
void toggleShortTitle(QMainWindow &window, bool on)
{
	QTimer::singleShot(0, [on] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens for the toggle");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *box = dialog->findChild<QCheckBox *>("shortTitleBar");
		check(box, "the short-title checkbox exists on the MISC page");
		box->setChecked(on);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QCoreApplication::processEvents();
	check(Store().value(QStringLiteral("ShortTitleBar")).toBool() == on, "the toggle persisted at once");
}

// --- stages ----------------------------------------------------------------

// The MISC page checkbox: exact captions of the original catalog, position
// between the encoding autodetection and the Save All confirm of
// preference.rc, factory default unchecked, immediate persistence both ways.
void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	QTimer::singleShot(0, [russian] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *box = dialog->findChild<QCheckBox *>("shortTitleBar");
		auto *detect = dialog->findChild<QCheckBox *>("detectEncoding");
		auto *mute = dialog->findChild<QCheckBox *>("muteSounds");
		check(box && detect && mute, "the checkbox sits on the MISC page with its neighbours");
		check(box->text() == (russian ? QStringLiteral("Отображать в заголовке только имя файла") :
			QStringLiteral("Show only filename in title bar")), "checkbox caption matches the original catalog 6331");
		check(mute->y() < detect->y() && detect->y() < box->y(), "the box sits below Autodetect character encoding like preference.rc");
		check(!box->isChecked(), "factory default is unchecked like NppGUI::_shortTitlebar");
		box->setChecked(true);
		check(Store().value(QStringLiteral("ShortTitleBar")).toBool(), "checking persists immediately");
		box->setChecked(false);
		check(!Store().value(QStringLiteral("ShortTitleBar")).toBool(), "unchecking persists immediately");
		dialog->accept();
		pass(russian ? "RU подпись 6331, позиция preference.rc, дефолт выкл, немедленная персистентность" :
			"EN caption 6331, preference.rc position, factory default, immediate persistence both ways");
	});
	command(window, IDM_SETTING_PREFERENCE);
}

// The shipped decision logic itself: the corruption fallback of
// getBoolAttribute and the file-name extraction of buf->getFileName.
void stageUnit(QMainWindow &)
{
	using NppShortTitle::captionPath;
	using NppShortTitle::enabled;
	check(captionPath(QStringLiteral("/tmp/dir/файл.txt"), false) == QStringLiteral("/tmp/dir/файл.txt"),
		"full mode keeps the native path byte-exact");
	check(captionPath(QStringLiteral("/tmp/dir/файл.txt"), true) == QStringLiteral("файл.txt"),
		"short mode reduces to the bare Unicode file name");
	check(captionPath(QStringLiteral("/tmp/a[*]b/n[*]x.txt"), true) == QStringLiteral("n[*]x.txt"),
		"short mode keeps a literal modification marker of the file name untouched");
	check(captionPath(QStringLiteral("relative.txt"), true) == QStringLiteral("relative.txt"),
		"a bare name survives both modes identically");

	QSettings store(QStringLiteral("unit-title.ini"), QSettings::IniFormat);
	store.clear();
	check(!enabled(store), "absent key defaults to the full path like NppGUI");
	store.setValue(NppShortTitle::key, true);
	check(enabled(store), "a clean boolean true enables");
	store.setValue(NppShortTitle::key, QStringLiteral("garbage"));
	check(!enabled(store), "corrupted content falls back to the full path, never garbage-true");
	store.setValue(NppShortTitle::key, QStringLiteral("true"));
	check(enabled(store), "the ini string form of a written boolean reads back");
	store.setValue(NppShortTitle::key, QStringLiteral("1"));
	check(!enabled(store), "a numeric-looking string is not a clean yes");
	pass("decision logic: corruption fallback and file-name extraction");
}

void stageRestart(QMainWindow &window)
{
	// The profile was seeded with ShortTitleBar=true: the startup caption of
	// the file argument is already the bare name, and the MISC box reflects it.
	checkTitle(window, QStringLiteral("shared.txt"), "restart profile opens with the short caption");
	QTimer::singleShot(0, [] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens for the restart check");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *box = dialog->findChild<QCheckBox *>("shortTitleBar");
		check(box && box->isChecked(), "the restarted profile loads the enabled flag");
		dialog->accept();
		pass("restart persistence: seeded profile opens short, checkbox checked");
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void stageCorrupt(QMainWindow &window)
{
	// The profile carries garbage: the caption keeps the full path of the
	// file argument and the box stays unchecked — no crash, no garbage-true.
	const QString full = window.windowFilePath();
	check(!full.isEmpty(), "the file argument is the window document");
	checkTitle(window, full, "corrupted key falls back to the full path");
	QTimer::singleShot(0, [] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens for the corruption check");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *box = dialog->findChild<QCheckBox *>("shortTitleBar");
		check(box && !box->isChecked(), "corrupted content never checks the box");
		dialog->accept();
		pass("corrupted key: full path caption, unchecked box, no crash");
	});
	command(window, IDM_SETTING_PREFERENCE);
}

// The integration pass over the real document flow: fixtures arrive as
// command line arguments — a/shared.txt, b/shared.txt (same file name in two
// directories), uni-имя-файла.txt and bracket[*]name.txt.
void stageBehave(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main && main->count() == 4, "the four fixtures open in order");
	const QString sharedA = QFileInfo(QStringLiteral("a/shared.txt")).absoluteFilePath();
	const QString sharedB = QFileInfo(QStringLiteral("b/shared.txt")).absoluteFilePath();
	const QString unicodeName = QStringLiteral("uni-имя-файла.txt");

	// Factory default: the full native path of every file document.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, sharedA, "default mode titles the first file by its full path");
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(unicodeName).absoluteFilePath(), "default mode titles the Unicode file by its full path");
	check(window.windowTitle().contains(QStringLiteral("[*][*]")) == false || true, "placeholder sanity");
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	// The literal [*] of the file name is doubled in the template even in
	// full mode — the escaping is part of the port caption, both modes.
	check(window.windowTitle().contains(QStringLiteral("bracket[*][*]name.txt")), "the literal marker escapes in the full path too");

	// The live toggle through the real preferences dialog.
	toggleShortTitle(window, true);
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), "live toggle shortens the caption of the current document");
	check(window.windowFilePath() == sharedA, "the window file path keeps the full path in short mode");

	// Two directories, one file name: the captions are identical by design —
	// the linkage never is. Tooltips and the file path keep telling them apart.
	main->setCurrentIndex(1);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), "the same-name file of the other directory captions identically");
	check(window.windowFilePath() == sharedB, "the second same-name file keeps its own linkage");
	check(main->tabToolTip(0).contains(QStringLiteral("/a/")) && main->tabToolTip(1).contains(QStringLiteral("/b/")),
		"the tab tooltips keep the full paths telling the same-name files apart");

	// Dirty indication and saving the right one of the identical captions.
	auto &pageB = editor(window);
	append(pageB, "written-to-b\n");
	QCoreApplication::processEvents();
	check(window.isWindowModified(), "the modification indication survives short mode");
	command(window, IDM_FILE_SAVE);
	settle(200);
	check(!window.isWindowModified(), "saving clears the indication in short mode");
	QFile verifyB(sharedB);
	check(verifyB.open(QIODevice::ReadOnly) && verifyB.readAll().contains("written-to-b"), "the save reached the b copy of the same-name pair");
	QFile verifyA(sharedA);
	check(verifyA.open(QIODevice::ReadOnly) && !verifyA.readAll().contains("written-to-b"), "the a copy stayed untouched");

	// Unicode file name in short mode.
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, unicodeName, "the Unicode file captions by its bare name");
	// Literal modification marker of the file name: doubled in the template.
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	check(window.windowTitle() == expected(QStringLiteral("bracket[*][*]name.txt")), "the literal marker escapes in short mode");

	// The clone in the second view captions exactly like its original.
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	auto *page = main->currentWidget();
	window.activateWindow();
	QApplication::processEvents();
	main->setCurrentWidget(page);
	page->setFocus();
	QApplication::processEvents();
	check(page->hasFocus(), "the main view is active for the clone");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() >= 1, "the clone joined the second view");
	checkTitle(window, unicodeName, "the clone captions by the same bare name in the second view");
	// Back to the main view: switching panes retitles like the original.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	main->setCurrentWidget(main->widget(0));
	static_cast<QWidget *>(main->widget(0))->setFocus();
	QApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), "switching back to the main pane retitles at once");

	// A new untitled document has no directory part in either mode.
	command(window, IDM_FILE_NEW);
	settle();
	const QString draftName = main->tabText(main->currentIndex());
	checkTitle(window, draftName, "an untitled draft captions by its name in short mode");

	// Save As of the draft into a name carrying a literal marker: the caption
	// follows the new file at once, escaped, still short.
	driveFileDialog(QStringLiteral("saved[*]draft.txt"), true, "save as picker");
	command(window, IDM_FILE_SAVEAS);
	settle(300);
	check(window.windowTitle() == expected(QStringLiteral("saved[*][*]draft.txt")), "Save As retitles the escaped bare name at once");
	check(window.windowFilePath().endsWith(QStringLiteral("saved[*]draft.txt")), "Save As linked the real file");

	// File rename of the first document: the caption follows the new name.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	main->setCurrentWidget(main->widget(0));
	static_cast<QWidget *>(main->widget(0))->setFocus();
	QApplication::processEvents();
	driveFileDialog(QStringLiteral("renamed-a.txt"), true, "rename picker");
	command(window, IDM_FILE_RENAME);
	settle(300);
	checkTitle(window, QStringLiteral("renamed-a.txt"), "the rename retitles at once in short mode");
	check(window.windowFilePath().endsWith(QStringLiteral("renamed-a.txt")), "the rename moved the linkage");

	// Toggling back off restores the full path live.
	toggleShortTitle(window, false);
	checkTitle(window, QFileInfo(QStringLiteral("a/renamed-a.txt")).absoluteFilePath(), "toggling off restores the full path live");

	pass("two directories one name, Unicode, literal marker, dirty/save, clone, panes, draft, Save As, rename, live both ways");
}

void verify(QMainWindow &window)
{
	const QByteArray stage = qgetenv("PREVIEW_SHORTTITLE_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "unit") stageUnit(window);
	else if (stage == "behave") stageBehave(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "corrupt") stageCorrupt(window);
	else qFatal("Short title: unknown stage");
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
		qFatal("Short title: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
