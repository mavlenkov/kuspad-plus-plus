// Live checks of the Default Directory preference page and the initial
// folders of the File > Open / Save As / Save a Copy As dialogs: follow
// current document, remember last used, custom with environment variables,
// the exact bytes written, cancellation and restart persistence.
#include "menuCmdID.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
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

// Drives the next modal file dialog: verifies the initial directory and
// either accepts the typed path or cancels. The timer fires inside the
// modal loop of the dialog.
void fileDialog(const QString &wantDir, const QString &typePath, bool accept, const char *what)
{
	QTimer::singleShot(0, [wantDir, typePath, accept, what] {
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		check(dialog, what);
		const auto initial = dialog->directory();
		if (!wantDir.isEmpty())
		{
			std::printf("FACT initial='%s' want='%s'\n", qPrintable(initial.path()), qPrintable(wantDir));
			check(QDir::cleanPath(initial.path()) == QDir::cleanPath(wantDir), what);
		}
		if (accept)
		{
			control<QLineEdit>(*dialog, "fileNameEdit").setText(typePath);
			QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
		}
		else
			QMetaObject::invokeMethod(dialog, "reject", Qt::DirectConnection);
	});
}

// Watches overwrite confirmations: counts them and answers Yes. Exactly one
// confirmation per existing target is the contract of the original dialog.
struct OverwriteWatch : QObject
{
	int count = 0;
	bool yes = true;
	void arm()
	{
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] {
			for (auto *widget : QApplication::topLevelWidgets())
			{
				auto *box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible())
					continue;
				const auto text = box->text() + box->informativeText();
				if (!text.contains(QStringLiteral("already exists")) && !text.contains(QStringLiteral("уже существует")))
					continue;
				++count;
				for (auto *button : box->findChildren<QPushButton *>())
					if (button->isVisible() && (button->text().contains(QStringLiteral("Yes")) || button->text().contains(QStringLiteral("Да"))))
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
		const QString wantDrop = russian ? QStringLiteral("Открывать все файлы папки при перетаскивании в окно Notepad++")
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
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, "notepad-plus-plus", "linux-preview");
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
	QFile copy(dirOut + QStringLiteral("/copy-one.txt"));
	check(copy.open(QIODevice::ReadOnly) && copy.readAll() == QByteArray("beta\n"), "copy bytes exact in the custom directory");
	copy.close();
	// The document itself is untouched: still file-backed at its own path.
	check(window.windowFilePath() == QString(dirB + QStringLiteral("/two.txt")), "copy never redirects the document");
	// An existing same-named file in the changed directory: exactly one
	// confirmation, the bytes land there, the original stays untouched.
	fileDialog(dirOut, dirOut + QStringLiteral("/two.txt"), true, "Save As accepts the existing name in the custom directory");
	command(window, IDM_FILE_SAVEAS);
	settle(600);
	check(watch.count == 1, qPrintable(QStringLiteral("exactly one overwrite confirmation, got %1").arg(watch.count)));
	QFile overwritten(dirOut + QStringLiteral("/two.txt"));
	check(overwritten.open(QIODevice::ReadOnly) && overwritten.readAll() == QByteArray("beta\n"), "existing name overwritten once confirmed");
	check(window.windowFilePath() == QString(dirOut + QStringLiteral("/two.txt")), "Save As redirects the document to the confirmed path");
	QFile original(dirB + QStringLiteral("/two.txt"));
	check(original.open(QIODevice::ReadOnly) && original.readAll() == QByteArray("beta\n"), "the original same-named file untouched");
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
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "notepad-plus-plus", "linux-preview");
	settings.sync();
	check(QDir::cleanPath(settings.value("DefaultDir/lastUsedDir").toString()) == QDir::cleanPath(dirOut), "confirmed folder remembered persistently");
	// Switching to a tab of another directory changes nothing.
	tabs(window).setCurrentIndex(0);
	settle();
	fileDialog(dirOut, {}, false, "remember mode ignores the document directory");
	command(window, IDM_FILE_OPEN);
	settle();
	std::puts("PASS remember-last mode: seeded start, confirmation reseeds, tabs irrelevant");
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

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_DD_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "follow") stageFollow(window);
	else if (stage == "save") stageSave(window);
	else if (stage == "remember") stageRemember(window);
	else if (stage == "custom") stageCustom(window);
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
