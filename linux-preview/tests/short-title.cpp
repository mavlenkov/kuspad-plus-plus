// Behavioural probe of "Show only filename in title bar" —
// IDC_CHECK_SHORTTITLE (6331) of the MISC preference page,
// NppGUI::_shortTitlebar and the GUIConfig titleBar/short attribute of the
// original (Notepad_plus.cpp:4371-4379): the window caption is the dirty
// marker plus either the bare file name or the full path. The port keeps its
// own caption format — the modification star and the application brand — so
// the flag decides exactly the path-versus-name part, live on the toggle
// like NPPM_INTERNAL_UPDATETITLEBAR of preferenceDlg.cpp. The caption is
// composed manually: the Qt "[*]" placeholder series merges with a literal
// marker of the file name itself, so the probe asserts the exact NATIVE
// windowHandle()->title() for clean and dirty documents, including names
// with leading, repeated and middle "[*]".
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
#include <QWindow>
#include <cstdio>

namespace {

const QString brand = QStringLiteral("Кусьпад++");

// The stderr regression of the placeholder mechanism: setWindowModified
// warns whenever a dirty transition meets a title without any "[*]". The
// probe counts exactly that warning — it must never fire on ordinary names.
int placeholderWarnings = 0;
void countPlaceholderWarnings(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
	if (message.contains(QLatin1String("setWindowModified")) && message.contains(QLatin1String("does not contain")))
	{
		++placeholderWarnings;
		return;
	}
	// Keep the rest of the noise visible exactly like the default handler.
	std::fprintf(stderr, "%s\n", qPrintable(message));
	if (type == QtFatalMsg)
		abort();
}

void checkNoPlaceholderWarning(const char *what)
{
	if (placeholderWarnings != 0)
		qFatal("Short title: %s — %d setWindowModified placeholder warnings fired", what, placeholderWarnings);
}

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

// The exact caption of the port: the modification star of a dirty document,
// the document part and the brand — composed manually, so the widget title
// and the native window title are the same final string.
QString expected(const QString &documentPart, bool dirty)
{
	return (dirty ? QStringLiteral("*") : QString()) + documentPart + QStringLiteral(" — ") + brand;
}

void checkTitle(QMainWindow &window, const QString &documentPart, bool dirty, const char *what)
{
	const auto want = expected(documentPart, dirty);
	// The native caption is the exact final string in both shapes. The widget
	// title is the template: names not starting with a literal marker carry
	// the static standard Qt template — leading placeholder plus the doubled
	// document part, identical clean and dirty — while leading-marker names
	// carry the manually composed caption, escaped as a whole.
	QString templ;
	if (documentPart.startsWith(QLatin1String("[*]")))
	{
		templ = want;
		templ.replace("[*]", "[*][*]");
	}
	else
	{
		templ = documentPart;
		templ.replace("[*]", "[*][*]");
		templ = QStringLiteral("[*]") + templ + QStringLiteral(" — ") + brand;
	}
	if (window.windowTitle() != templ)
		qFatal("Short title: %s — widget template got [%s], want [%s]", what, qPrintable(window.windowTitle()), qPrintable(templ));
	check(window.windowHandle(), "the window handle exists for the native caption");
	if (window.windowHandle()->title() != want)
		qFatal("Short title: %s — native got [%s], want [%s]", what, qPrintable(window.windowHandle()->title()), qPrintable(want));
	check(window.isWindowModified() == dirty, "isWindowModified carries the dirty state");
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
// preference.rc, factory default unchecked, immediate persistence both ways,
// the caption fitting the page width.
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
		auto *page = box->parentWidget();
		check(page && box->sizeHint().width() <= page->width() + 40, "the caption fits the page width without overflow");
		box->setChecked(true);
		check(Store().value(QStringLiteral("ShortTitleBar")).toBool(), "checking persists immediately");
		box->setChecked(false);
		check(!Store().value(QStringLiteral("ShortTitleBar")).toBool(), "unchecking persists immediately");
		dialog->accept();
		pass(russian ? "RU подпись 6331, позиция preference.rc, дефолт выкл, персистентность, без переполнения" :
			"EN caption 6331, preference.rc position, factory default, persistence, no overflow");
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
	checkTitle(window, QStringLiteral("shared.txt"), false, "restart profile opens with the short caption");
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
	checkTitle(window, full, false, "corrupted key falls back to the full path");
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

// The leading-marker regression of the acceptance: file names starting with
// a literal "[*]", with a repeated "[*][*]" and a middle marker inside a
// marked directory — the exact native caption in clean and dirty states,
// the dirty transition by typing, undo, redo and saving without any tab
// switch, in both modes.
void stageMarkers(QMainWindow &window)
{
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main && main->count() == 4, "the four marker fixtures open in order");
	const QString leading = QStringLiteral("[*]начало.txt");
	const QString repeated = QStringLiteral("[*][*]двойной.txt");
	const QString separated = QStringLiteral("[*]x[*]y[*].txt");
	const QString middleDir = QFileInfo(QStringLiteral("d[*]ir/mid[*]name.txt")).absoluteFilePath();

	// Full mode first: the exact full paths, markers and all.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), false, "leading marker full path clean");
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, middleDir, false, "marked directory and middle marker full path clean");

	// The dirty transition without any tab switch: typing, undo back to the
	// savepoint, redo and saving — the native caption follows every step.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	auto &page = editor(window);
	append(page, "x");
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), true, "typing stars the native caption without a tab switch");
	command(window, IDM_EDIT_UNDO);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), false, "undo to the savepoint unstars the native caption");
	command(window, IDM_EDIT_REDO);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), true, "redo restars the native caption");
	command(window, IDM_FILE_SAVE);
	settle(200);
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), false, "saving unstars the native caption");

	// Short mode — the reported failure shape: the modification star of a
	// dirty document must sit ahead of the literal leading marker exactly.
	toggleShortTitle(window, true);
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, leading, false, "leading marker short clean");
	append(editor(window), "y");
	QCoreApplication::processEvents();
	checkTitle(window, leading, true, "leading marker short dirty — star ahead of the literal marker exactly");
	command(window, IDM_FILE_SAVE);
	settle(200);
	main->setCurrentIndex(1);
	QCoreApplication::processEvents();
	checkTitle(window, repeated, false, "repeated leading markers short clean");
	append(editor(window), "z");
	QCoreApplication::processEvents();
	checkTitle(window, repeated, true, "repeated leading markers short dirty");
	command(window, IDM_EDIT_UNDO);
	QCoreApplication::processEvents();
	checkTitle(window, repeated, false, "repeated leading markers undo unstars");
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("mid[*]name.txt"), false, "middle marker short clean");

	// Markers separated by a single character: every single-marker series
	// of the name collapses back exactly, clean and dirty, in short mode.
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	checkTitle(window, separated, false, "separated markers short clean");
	append(editor(window), "s");
	QCoreApplication::processEvents();
	checkTitle(window, separated, true, "separated markers short dirty");
	command(window, IDM_FILE_SAVE);
	settle(200);
	checkTitle(window, separated, false, "separated markers short saved");

	// Back to full mode: the same names stay exact inside the full path.
	toggleShortTitle(window, false);
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(leading).absoluteFilePath(), false, "leading marker full path after toggling back");
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(QStringLiteral("[*]x[*]y[*].txt")).absoluteFilePath(), false, "separated markers full path clean");
	checkNoPlaceholderWarning("marker-name operations");
	pass("leading/repeated/separated/middle markers exact natively, type/undo/redo/save transitions, both modes");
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
	checkTitle(window, sharedA, false, "default mode titles the first file by its full path");
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(unicodeName).absoluteFilePath(), false, "default mode titles the Unicode file by its full path");
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	checkTitle(window, QFileInfo(QStringLiteral("bracket[*]name.txt")).absoluteFilePath(), false,
		"the literal marker of the file name stays exact in the full path");

	// The live toggle through the real preferences dialog.
	toggleShortTitle(window, true);
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), false, "live toggle shortens the caption of the current document");
	check(window.windowFilePath() == sharedA, "the window file path keeps the full path in short mode");

	// Two directories, one file name: the captions are identical by design —
	// the linkage never is. Tooltips and the file path keep telling them apart.
	main->setCurrentIndex(1);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), false, "the same-name file of the other directory captions identically");
	check(window.windowFilePath() == sharedB, "the second same-name file keeps its own linkage");
	check(main->tabToolTip(0).contains(QStringLiteral("/a/")) && main->tabToolTip(1).contains(QStringLiteral("/b/")),
		"the tab tooltips keep the full paths telling the same-name files apart");

	// Dirty indication and saving the right one of the identical captions.
	auto &pageB = editor(window);
	append(pageB, "written-to-b\n");
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), true, "the modification star survives short mode");
	command(window, IDM_FILE_SAVE);
	settle(200);
	checkTitle(window, QStringLiteral("shared.txt"), false, "saving clears the star in short mode");
	QFile verifyB(sharedB);
	check(verifyB.open(QIODevice::ReadOnly) && verifyB.readAll().contains("written-to-b"), "the save reached the b copy of the same-name pair");
	QFile verifyA(sharedA);
	check(verifyA.open(QIODevice::ReadOnly) && !verifyA.readAll().contains("written-to-b"), "the a copy stayed untouched");

	// Unicode file name in short mode.
	main->setCurrentIndex(2);
	QCoreApplication::processEvents();
	checkTitle(window, unicodeName, false, "the Unicode file captions by its bare name");
	// Literal modification marker of the file name: exact in short mode.
	main->setCurrentIndex(3);
	QCoreApplication::processEvents();
	checkTitle(window, QStringLiteral("bracket[*]name.txt"), false, "the literal marker stays exact in short mode");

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
	checkTitle(window, unicodeName, false, "the clone captions by the same bare name in the second view");
	// Back to the main view: switching panes retitles like the original.
	main->setCurrentIndex(0);
	QCoreApplication::processEvents();
	main->setCurrentWidget(main->widget(0));
	static_cast<QWidget *>(main->widget(0))->setFocus();
	QApplication::processEvents();
	checkTitle(window, QStringLiteral("shared.txt"), false, "switching back to the main pane retitles at once");

	// A new untitled document has no directory part in either mode.
	command(window, IDM_FILE_NEW);
	settle();
	const QString draftName = main->tabText(main->currentIndex());
	checkTitle(window, draftName, false, "an untitled draft captions by its name in short mode");

	// Save As of the draft into a name carrying a literal marker: the caption
	// follows the new file at once, exact, still short.
	driveFileDialog(QStringLiteral("saved[*]draft.txt"), true, "save as picker");
	command(window, IDM_FILE_SAVEAS);
	settle(300);
	checkTitle(window, QStringLiteral("saved[*]draft.txt"), false, "Save As retitles the exact bare name at once");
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
	checkTitle(window, QStringLiteral("renamed-a.txt"), false, "the rename retitles at once in short mode");
	check(window.windowFilePath().endsWith(QStringLiteral("renamed-a.txt")), "the rename moved the linkage");

	// Toggling back off restores the full path live.
	toggleShortTitle(window, false);
	checkTitle(window, QFileInfo(QStringLiteral("a/renamed-a.txt")).absoluteFilePath(), false, "toggling off restores the full path live");

	// The stderr regression: every dirty transition above ran on ordinary
	// names — the standard Qt template carries its placeholder, so the
	// setWindowModified warning must never have fired.
	checkNoPlaceholderWarning("ordinary-name operations");
	pass("two directories one name, Unicode, literal marker, dirty/save, clone, panes, draft, Save As, rename, live both ways");
}

void verify(QMainWindow &window)
{
	const QByteArray stage = qgetenv("PREVIEW_SHORTTITLE_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "unit") stageUnit(window);
	else if (stage == "behave") stageBehave(window);
	else if (stage == "markers") stageMarkers(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "corrupt") stageCorrupt(window);
	else qFatal("Short title: unknown stage");
	std::fflush(stdout);
	std::exit(0);
}

void schedule()
{
	qInstallMessageHandler(countPlaceholderWarnings);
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
