// Live checks of the Default Directory preference page and the initial
// folders of the File > Open / Save As / Save a Copy As dialogs: follow
// current document, remember last used, custom with environment variables,
// the exact bytes written, cancellation and restart persistence.
#include "menuCmdID.h"
#include "../../PowerEditor/src/WinControls/ProjectPanel/ProjectPanel_rc.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSet>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <functional>
#include <unistd.h>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("DefaultDir: %s", what);
}

QAction *action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return entry;
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	auto *item = action(window, id);
	check(item && item->isEnabled(), "menu command enabled");
	item->trigger();
	QApplication::processEvents();
}

void settle(int ms = 120)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

QString pageTitle()
{
	return qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Путь По Умолчанию") : QStringLiteral("Default Directory");
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	QTimer::singleShot(0, [use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		check(list, "category list");
		const auto matches = list->findItems(pageTitle(), Qt::MatchExactly);
		check(matches.size() == 1, "Default Directory category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

// Real key-event input: keyClicks of QTest cannot represent non-ASCII paths
// (cyrillic home directories), so each character arrives as a key press and
// release carrying its unicode text exactly like a keyboard or input method
// delivers it.
void typeKeys(QWidget *target, const QString &text)
{
	for (const QChar ch : text)
	{
		QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(ch));
		QApplication::sendEvent(target, &press);
		QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(ch));
		QApplication::sendEvent(target, &release);
	}
}

// Drives the next modal file dialog: verifies the initial directory and
// either accepts the typed path or cancels. The timer fires inside the
// modal loop of the dialog.
// The non-native dialog resolves typed names correctly only once fully
// constructed; firing the driver on the very first loop turn races its own
// initialization, so poll until the dialog is visible and settled first.
// Resolution inside the non-native dialog follows the list selection, not
// the line edit: while any row stays selected the typed path is ignored
// entirely, and the dialog of the save commands opens with the suggested
// existing file already selected. Qt clears that stale selection only for
// input typed into the focused field, and a selection change of an unfocused
// field rewrites the typed text outright. A programmatic setText therefore
// races the selection state both ways — it neither reliably clears the rows
// nor survives their changes — and the overwrite confirmation then targets
// the pre-existing file the row names, destroying foreign bytes the test
// never meant to touch. The driver therefore focuses the field, types real
// key events, and accepts only inside the same synchronous callback that
// observed both the exact typed text and the wanted resolution — no event
// processing in between, so no selection change can interpose.
void fileDialog(const QString &wantDir, const QString &typePath, bool accept, const char *what)
{
	auto *ticks = new int(0);
	auto *verified = new bool(false);
	auto *typed = new bool(false);
	auto *timer = new QTimer(qApp);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, ticks, verified, typed, wantDir, typePath, accept, what] {
		++*ticks;
		check(*ticks < 200, what);
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		if (!dialog || !dialog->isVisible())
			return;
		auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!edit)
			return;
		// Accepting before the synchronous first wave races it entirely.
		if (accept && edit->text().isEmpty())
			return;
		if (!*verified)
		{
			*verified = true;
			const auto initial = dialog->directory();
			if (!wantDir.isEmpty())
			{
				std::printf("FACT initial='%s' want='%s'\n", qPrintable(initial.path()), qPrintable(wantDir));
				check(QDir::cleanPath(initial.path()) == QDir::cleanPath(wantDir), what);
			}
			if (!accept)
			{
				timer->stop();
				timer->deleteLater();
				delete ticks;
				delete verified;
				delete typed;
				QMetaObject::invokeMethod(dialog, "reject", Qt::DirectConnection);
				return;
			}
			// Capture the resolution the product acts on, logged from inside the
			// acceptance while the dialog object is certainly still alive.
			QObject::connect(dialog, &QFileDialog::accepted, qApp, [dialog, what, typePath] {
				std::printf("FACT %s: selected='%s' typed-want='%s'\n", what,
					qPrintable(dialog->selectedFiles().value(0)), qPrintable(typePath));
			});
		}
		// The contract the product acts on is the resolution, not the line edit
		// text: a stale list selection silently wins over the typed path inside
		// the dialog, so accept only when both agree in the same synchronous
		// callback — no event processing in between, no late wave can interpose.
		const auto resolved = dialog->selectedFiles().value(0);
		if (edit->text() == typePath && !resolved.isEmpty()
			&& QDir::cleanPath(resolved) == QDir::cleanPath(typePath))
		{
			timer->stop();
			timer->deleteLater();
			delete ticks;
			delete verified;
			delete typed;
			QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
			return;
		}
		if (*typed)
		{
			auto *list = dialog->findChild<QListView *>(QStringLiteral("listView"));
			QString rows;
			if (list)
				for (const auto &index : list->selectionModel()->selectedRows())
					rows += index.data().toString() + QLatin1Char(';');
			std::printf("FACT %s: unresolved edit='%s' resolved='%s' rows='%s' retyped='%s'\n", what,
				qPrintable(edit->text()), qPrintable(resolved), qPrintable(rows), qPrintable(typePath));
		}
		*typed = true;
		// Real input includes the focus: a user typing into the field holds it,
		// and the dialog clears its stale list selection only for typed input
		// while the field is focused.
		edit->setFocus(Qt::OtherFocusReason);
		edit->clear();
		typeKeys(edit, typePath);
	});
	timer->start(25);
}

// Drives a modal dialog through navigation (and optionally a typed name)
// followed by Cancel, with the same visibility polling as fileDialog.
void navigateAndCancel(const QString &navDir, const char *what, const QString &typed = {})
{
	auto *ticks = new int(0);
	auto *timer = new QTimer(qApp);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, ticks, navDir, what, typed] {
		++*ticks;
		check(*ticks < 200, what);
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		if (!dialog || !dialog->isVisible() || !dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
			return;
		timer->stop();
		timer->deleteLater();
		delete ticks;
		if (!navDir.isEmpty())
		{
			dialog->setDirectory(QDir(navDir));
			QApplication::processEvents();
		}
		if (!typed.isEmpty())
		{
			control<QLineEdit>(*dialog, "fileNameEdit").setText(typed);
			QApplication::processEvents();
		}
		QMetaObject::invokeMethod(dialog, "reject", Qt::DirectConnection);
	});
	timer->start(25);
}

// Watches overwrite confirmations: counts them and approves. Exactly one
// confirmation per existing target is the contract of the original dialog.
// The single overwrite control of the save flow is the localized own box of
// stage 141a — Overwrite/Перезаписать in the AcceptRole, never a Yes label —
// so the answer is by role, and any other overwrite box still counts and is
// answered: a second question fails the exactly-one check loudly instead of
// hanging the probe.
struct OverwriteWatch : QObject
{
	int count = 0;
	bool yes = true;
	QSet<const QMessageBox *> answered;
	void arm()
	{
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] {
			for (auto *widget : QApplication::topLevelWidgets())
			{
				auto *box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible() || answered.contains(box))
					continue;
				const auto text = box->text() + box->informativeText();
				if (box->objectName() != QStringLiteral("sessionOverwriteConfirm")
					&& !text.contains(QStringLiteral("already exists")) && !text.contains(QStringLiteral("уже существует")))
					continue;
				answered.insert(box);
				// The allocator reuses destroyed box addresses — a fresh box
				// must never be skipped as already answered.
				connect(box, &QObject::destroyed, this, [this, box] { answered.remove(box); });
				++count;
				std::printf("FACT overwrite-confirm #%d: '%s'\n", count, qPrintable(text.left(160)));
				for (auto *button : box->findChildren<QPushButton *>())
					if (button->isVisible() && (box->buttonRole(button) == QMessageBox::AcceptRole
						|| box->buttonRole(button) == QMessageBox::YesRole))
					{
						button->click();
						break;
					}
			}
		});
		timer->start(60);
	}
};

QTabWidget &tabs(QMainWindow &window)
{
	auto *found = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(found, "main tabs");
	return *found;
}

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &follow = control<QRadioButton>(dialog, "openSaveDirFollowCurrent");
		auto &remember = control<QRadioButton>(dialog, "openSaveDirRememberLast");
		auto &custom = control<QRadioButton>(dialog, "openSaveDirCustom");
		auto &edit = control<QLineEdit>(dialog, "defaultDirEdit");
		auto &browse = control<QPushButton>(dialog, "defaultDirBrowse");
		auto &drop = control<QCheckBox>(dialog, "dropFolderOpenFiles");
		const QString wantFollow = russian ? QStringLiteral("Директория текущего документа") : QStringLiteral("Follow current document");
		const QString wantRemember = russian ? QStringLiteral("Запоминать последнюю используемую директорию") : QStringLiteral("Remember last used directory");
		const QString wantDrop = russian ? QStringLiteral("Открывать все файлы папки при перетаскивании в окно Кусьпад++")
			: QStringLiteral("Open all files of folder instead of launching Folder as Workspace on folder dropping");
		const QString wantGroup = russian ? QStringLiteral("Директория Сохранения и Открытия Файла") : QStringLiteral("Default Open/Save file Directory");
		check(follow.text() == wantFollow && remember.text() == wantRemember, "exact localized radio labels");
		check(drop.text() == wantDrop, "exact localized drop-folder label");
		bool groupFound = false;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			if (box->title() == wantGroup)
				groupFound = true;
		check(groupFound, "exact localized group title");
		// Factory defaults of NppGUI: follow current, empty custom text.
		check(follow.isChecked() && !remember.isChecked() && !custom.isChecked(), "factory follows the current document");
		check(edit.text().isEmpty() && !edit.isEnabled() && !browse.isEnabled(), "custom row disabled empty at factory");
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		// Radio wiring persists immediately and gates the custom row.
		remember.click();
		check(settings.value("DefaultDir/openSaveDir").toInt() == 1, "remember persisted");
		check(!edit.isEnabled(), "custom row stays disabled in remember mode");
		custom.click();
		check(settings.value("DefaultDir/openSaveDir").toInt() == 2, "custom persisted");
		check(edit.isEnabled() && browse.isEnabled(), "custom row enabled in custom mode");
		// The raw text persists as typed — no expansion, no shell ever runs.
		edit.setText(QStringLiteral("%NPP_DD_OUT%/sub"));
		check(settings.value("DefaultDir/defaultDir").toString() == QStringLiteral("%NPP_DD_OUT%/sub"), "raw custom text persisted unexpanded");
		follow.click();
		check(settings.value("DefaultDir/openSaveDir").toInt() == 0, "follow persisted");
		drop.click();
		check(settings.value("File/isFolderDroppedOpenFiles").toBool() == true, "drop-folder persisted");
		drop.click();
		check(settings.value("File/isFolderDroppedOpenFiles").toBool() == false, "drop-folder restored");
	});
	std::puts("PASS default directory page composition, defaults, wiring and raw persistence");
}

// documents.sh seeds two directories with one file each, both opened.
void stageFollow(QMainWindow &window)
{
	const auto dirA = qEnvironmentVariable("PREVIEW_DD_DIRA");
	const auto dirB = qEnvironmentVariable("PREVIEW_DD_DIRB");
	// The last opened tab is active: the dialog starts in its own directory.
	fileDialog(dirB, {}, false, "Open follows the active document directory");
	command(window, IDM_FILE_OPEN);
	settle();
	tabs(window).setCurrentIndex(0);
	settle();
	fileDialog(dirA, {}, false, "Open follows after switching to a tab of another directory");
	command(window, IDM_FILE_OPEN);
	settle();
	// Untitled tabs carry no directory: the last tracked one stays.
	command(window, IDM_FILE_NEW);
	settle();
	fileDialog(dirA, {}, false, "untitled tab keeps the last tracked directory");
	command(window, IDM_FILE_OPEN);
	settle();
	std::puts("PASS follow-current initial directories and untitled fallback");
}

QByteArray slurp(const QString &path, bool *opened)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
	{
		*opened = false;
		return {};
	}
	*opened = true;
	return file.readAll();
}

void logBytes(const char *what, const QString &path)
{
	bool opened = false;
	const auto bytes = slurp(path, &opened);
	std::printf("FACT %s: path='%s' exists=%d bytes='%s'\n", what, qPrintable(path), int(opened), qPrintable(QString::fromUtf8(bytes.toHex())));
}

void stageSave(QMainWindow &window)
{
	const auto dirB = qEnvironmentVariable("PREVIEW_DD_DIRB");
	const auto dirOut = qEnvironmentVariable("PREVIEW_DD_DIROUT");
	OverwriteWatch watch;
	watch.arm();
	// Save As in follow mode starts in the document directory; cancel writes nothing.
	fileDialog(dirB, {}, false, "Save As starts in the document directory in follow mode");
	command(window, IDM_FILE_SAVEAS);
	settle();
	check(!QFile::exists(dirOut + QStringLiteral("/cancelled.txt")), "cancel writes nothing");
	// Custom mode redirects the suggested folder; the suggested name stays bare.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "openSaveDirCustom").click();
		control<QLineEdit>(dialog, "defaultDirEdit").setText(dirOut);
	});
	fileDialog(dirOut, dirOut + QStringLiteral("/copy-one.txt"), true, "Save a Copy As starts in the custom directory");
	command(window, IDM_FILE_SAVECOPYAS);
	settle(400);
	const auto copyPath = dirOut + QStringLiteral("/copy-one.txt");
	logBytes("copy-result", copyPath);
	bool copyOpened = false;
	check((slurp(copyPath, &copyOpened), copyOpened), "copy file exists in the custom directory");
	check(slurp(copyPath, &copyOpened) == QByteArray("beta\n"), "copy bytes exact in the custom directory");
	// The foreign pre-existing file keeps its own bytes until the one explicit
	// confirmation below: a stray resolution must never touch it.
	logBytes("foreign-before-overwrite", dirOut + QStringLiteral("/two.txt"));
	check(slurp(dirOut + QStringLiteral("/two.txt"), &copyOpened) == QByteArray("OTHER\n"), "foreign bytes intact before the confirmed overwrite");
	// The document itself is untouched: still file-backed at its own path.
	check(window.windowFilePath() == QString(dirB + QStringLiteral("/two.txt")), "copy never redirects the document");
	// An existing same-named file in the changed directory: exactly one
	// confirmation, the bytes land there, the original stays untouched.
	fileDialog(dirOut, dirOut + QStringLiteral("/two.txt"), true, "Save As accepts the existing name in the custom directory");
	command(window, IDM_FILE_SAVEAS);
	settle(600);
	check(watch.count == 1, qPrintable(QStringLiteral("exactly one overwrite confirmation, got %1").arg(watch.count)));
	logBytes("overwrite-result", dirOut + QStringLiteral("/two.txt"));
	bool overwriteOpened = false;
	check(slurp(dirOut + QStringLiteral("/two.txt"), &overwriteOpened) == QByteArray("beta\n"), "existing name overwritten once confirmed");
	check(window.windowFilePath() == QString(dirOut + QStringLiteral("/two.txt")), "Save As redirects the document to the confirmed path");
	logBytes("original-source", dirB + QStringLiteral("/two.txt"));
	bool originalOpened = false;
	check(slurp(dirB + QStringLiteral("/two.txt"), &originalOpened) == QByteArray("beta\n"), "the original same-named file untouched");
	std::puts("PASS save as / copy initial directories, cancellation, bytes and the single overwrite confirmation");
}

void stageRemember(QMainWindow &window)
{
	const auto dirOut = qEnvironmentVariable("PREVIEW_DD_DIROUT");
	const auto seeded = qEnvironmentVariable("PREVIEW_DD_REMEMBER");
	// The seeded last-used directory opens first; a confirmed choice reseeds.
	fileDialog(seeded, {}, false, "remember mode starts in the last used directory");
	command(window, IDM_FILE_OPEN);
	settle();
	fileDialog(seeded, dirOut + QStringLiteral("/copy-two.txt"), true, "the memory holds until a dialog confirms");
	command(window, IDM_FILE_SAVECOPYAS);
	settle(400);
	check(QFile::exists(dirOut + QStringLiteral("/copy-two.txt")), "copy written in the chosen directory");
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirOut), "confirmed folder remembered persistently");
	// Switching to a tab of another directory changes nothing.
	tabs(window).setCurrentIndex(0);
	settle();
	fileDialog(dirOut, {}, false, "remember mode ignores the document directory");
	command(window, IDM_FILE_OPEN);
	settle();
	// OnFolderChanging of the original: navigating inside the dialog reseeds
	// the memory even when the dialog is then cancelled.
	const auto dirA = qEnvironmentVariable("PREVIEW_DD_DIRA");
	navigateAndCancel(dirA, "Open displayed for the navigation test");
	command(window, IDM_FILE_OPEN);
	settle();
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirA),
		"cancel after navigating still reseeds the memory");
	// A merely typed name never feeds the memory: typing a path elsewhere and
	// cancelling keeps the visited folder.
	const auto dirB = qEnvironmentVariable("PREVIEW_DD_DIRB");
	navigateAndCancel({}, "Open displayed for the typed-name test", dirB + QStringLiteral("/two.txt"));
	command(window, IDM_FILE_OPEN);
	settle();
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirA),
		"a merely typed file name never reseeds the memory");
	std::puts("PASS remember-last mode: seeded start, confirmation reseeds, tabs irrelevant");
	std::puts("PASS cancel-after-navigation reseeds the memory, typed names never do");
}

void stageCustom(QMainWindow &window)
{
	const auto dirOut = qEnvironmentVariable("PREVIEW_DD_DIROUT");
	// documents.sh seeds the raw text %NPP_DD_OUT% — expansion happens at use.
	fileDialog(dirOut, {}, false, "custom directory expands the environment variable");
	command(window, IDM_FILE_OPEN);
	settle();
	// A custom path that does not exist falls back to the program directory.
	preferences(window, [&](QWidget &dialog) {
		control<QLineEdit>(dialog, "defaultDirEdit").setText(QStringLiteral("/proc/definitely-missing-npp-dd"));
	});
	fileDialog(QCoreApplication::applicationDirPath(), {}, false, "missing custom directory falls back to the program directory");
	command(window, IDM_FILE_OPEN);
	settle();
	// The process working directory never changed.
	char cwd[4096] = {};
	check(::getcwd(cwd, sizeof(cwd)) && qEnvironmentVariable("PREVIEW_DD_CWD") == QString::fromLocal8Bit(cwd), "process working directory unchanged");
	std::puts("PASS custom mode: env expansion, missing-path fallback, cwd never touched");
}

void stageSessions(QMainWindow &window)
{
	// Load/Save Session use no explicit folder in the original: the shared
	// Default Directory rules govern their initial directory too.
	const auto dirlast = qEnvironmentVariable("PREVIEW_DD_REMEMBER");
	fileDialog(dirlast, {}, false, "Load Session starts in the remembered directory");
	command(window, IDM_FILE_LOADSESSION);
	settle();
	fileDialog(dirlast, {}, false, "Save Session starts in the remembered directory");
	command(window, IDM_FILE_SAVESESSION);
	settle();
	std::puts("PASS session dialogs follow the shared directory rules");
}

void stageProjects(QMainWindow &window)
{
	// The project panel dialogs share the same fallback in the original:
	// Open Workspace and Save Workspace As of an unsaved workspace start in
	// the remembered directory, and cancelling after navigation reseeds it.
	const auto dirlast = qEnvironmentVariable("PREVIEW_DD_REMEMBER");
	const auto dirA = qEnvironmentVariable("PREVIEW_DD_DIRA");
	command(window, IDM_VIEW_PROJECT_PANEL_1);
	settle(300);
	auto *panel = window.findChild<QWidget *>(QStringLiteral("projectPanel1"));
	check(panel, "project panel one visible");
	auto *wsMenu = panel->findChild<QMenu *>(QStringLiteral("projectWorkspaceMenu"));
	check(wsMenu, "workspace menu present");
	const auto trigger = [&](int id) {
		for (auto *entry : wsMenu->actions())
			if (entry->data().toInt() == id)
			{
				entry->trigger();
				QApplication::processEvents();
				return;
			}
		qFatal("DefaultDir: project menu command %d missing", id);
	};
	fileDialog(dirlast, {}, false, "Open Workspace starts in the remembered directory");
	trigger(IDM_PROJECT_OPENWS);
	settle();
	// Navigating and cancelling reseeds the memory here as well.
	navigateAndCancel(dirA, "Open Workspace displayed for the navigation test");
	trigger(IDM_PROJECT_OPENWS);
	settle();
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirA),
		"project open cancellation after navigation reseeds the memory");
	// Save Workspace As of the unsaved workspace falls back to the memory;
	// cancelling it neither writes nor redirects anything.
	fileDialog(dirA, {}, false, "Save Workspace As of an unsaved workspace starts in the memory");
	trigger(IDM_PROJECT_SAVEASWS);
	settle();
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirA),
		"workspace save cancellation keeps the visited memory");
	std::puts("PASS project panel dialogs share the directory rules incl. cancel memory");
}

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_DD_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "follow") stageFollow(window);
	else if (stage == "save") stageSave(window);
	else if (stage == "remember") stageRemember(window);
	else if (stage == "custom") stageCustom(window);
	else if (stage == "sessions") stageSessions(window);
	else if (stage == "projects") stageProjects(window);
	else qFatal("DefaultDir: unknown stage");
	qApp->quit();
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(2500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
			{
				verify(*window);
				return;
			}
		qFatal("DefaultDir: missing main window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
