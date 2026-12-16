#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <functional>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";

void check(bool condition, const QString &reason)
{
	if (!condition)
		qFatal("Plugin import [%s/%s]: %s", qgetenv("NPP_UI_LANGUAGE").constData(), qgetenv("PREVIEW_IMPORT_PHASE").constData(), qPrintable(reason));
}

template <typename Condition>
void waitUntil(Condition done, const QString &reason)
{
	QElapsedTimer clock;
	clock.start();
	while (!done())
	{
		check(clock.elapsed() < 7000, reason);
		QEventLoop turn;
		QTimer::singleShot(10, &turn, &QEventLoop::quit);
		turn.exec();
	}
}

QString absolute(const QString &name) { return QDir::current().absoluteFilePath(name); }

QByteArray readBytes(const QString &path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QByteArray contents(ScintillaEditBase &editor)
{
	return {reinterpret_cast<const char *>(editor.send(SCI_GETCHARACTERPOINTER)), editor.send(SCI_GETLENGTH)};
}

QString pluginsRoot()
{
	return qEnvironmentVariable("XDG_CONFIG_HOME") + QStringLiteral("/notepad-plus-plus/plugins");
}

QAction *menuCommand(QMainWindow &window, int id)
{
	for (auto *action : window.menuBar()->findChildren<QAction *>())
		if (action->data().toInt() == id)
			return action;
	return nullptr;
}

using Step = std::function<void()>;

void clickRole(QMessageBox &box, QMessageBox::ButtonRole role)
{
	for (auto *button : box.buttons())
		if (box.buttonRole(button) == role)
		{
			button->click();
			return;
		}
	qFatal("Plugin import: missing message button role %d", static_cast<int>(role));
}

Step messageStep(const char *objectName, bool accept, QString *capturedTitle, QString *capturedText, Step next = {})
{
	return [object = QString::fromLatin1(objectName), accept, capturedTitle, capturedText, next] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box && box->objectName() == object, "expected message box " + object);
		if (capturedTitle)
			*capturedTitle = box->windowTitle();
		if (capturedText)
			*capturedText = box->text();
		if (next)
			QTimer::singleShot(0, next);
		clickRole(*box, accept ? QMessageBox::AcceptRole : QMessageBox::RejectRole);
	};
}

Step mutatingConfirmStep(std::function<void()> mutation, Step next)
{
	return [mutation, next] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box && box->objectName() == QStringLiteral("pluginImportConfirm"), "expected plugin import confirmation");
		mutation();
		if (next)
			QTimer::singleShot(0, next);
		clickRole(*box, QMessageBox::AcceptRole);
	};
}

void replaceAtomically(const QString &path, const QByteArray &bytes)
{
	const QString staging = path + QStringLiteral(".atomic");
	const int output = ::open(QFile::encodeName(staging).constData(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	check(output >= 0, "create atomic replacement staging");
	for (qsizetype written = 0; written < bytes.size();)
	{
		const ssize_t step = ::write(output, bytes.constData() + written, static_cast<size_t>(bytes.size() - written));
		check(step > 0, "write atomic replacement staging");
		written += step;
	}
	check(::fchmod(output, 0755) == 0, "preserve executable fixture mode in atomic replacement");
	check(::close(output) == 0, "close atomic replacement staging");
	check(::rename(QFile::encodeName(staging).constData(), QFile::encodeName(path).constData()) == 0,
		"atomically replace the selected module");
}

void flipLastByte(const QString &path)
{
	const int fd = ::open(QFile::encodeName(path).constData(), O_RDWR | O_CLOEXEC);
	check(fd >= 0, "open selected module for in-place mutation");
	check(::lseek(fd, -1, SEEK_END) >= 0, "seek to the last selected byte");
	char ch = 0;
	check(::read(fd, &ch, 1) == 1, "read the last selected byte");
	check(::lseek(fd, -1, SEEK_END) >= 0, "seek back for in-place mutation");
	ch ^= 1;
	check(::write(fd, &ch, 1) == 1, "flip the last selected byte in place");
	check(::close(fd) == 0, "close in-place mutation");
}

void chooseFile(const QString &path, bool accept, Step next = {})
{
	QTimer::singleShot(0, [path, accept, next] {
		auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		check(chooser && chooser->objectName() == QStringLiteral("pluginImportDialog"), "import uses a real QFileDialog");
		check(chooser->fileMode() == QFileDialog::ExistingFiles, "plugin chooser accepts existing files");
		check(chooser->nameFilters().join('|').contains(QStringLiteral("*.so")), "plugin chooser advertises native .so modules");
		if (next)
			QTimer::singleShot(0, next);
		if (!accept)
		{
			QMetaObject::invokeMethod(chooser, "reject", Qt::DirectConnection);
			return;
		}
		chooser->setDirectory(QFileInfo(path).absolutePath());
		chooser->selectFile(QFileInfo(path).fileName());
		check(chooser->selectedFiles().contains(path), "chooser resolves the selected cyrillic/space path");
		QMetaObject::invokeMethod(chooser, "accept", Qt::DirectConnection);
	});
}

void triggerImport(QMainWindow &window)
{
	auto *action = menuCommand(window, IDM_SETTING_IMPORTPLUGIN);
	check(action && action->isEnabled(), "Settings / Import plugin(s) exists and is enabled");
	const QString expected = russian ? QStringLiteral("Импортировать Плагин(ы)") : QStringLiteral("Import plugin(s)...");
	check(action->text().remove('&') == expected, "import plugin menu caption follows nativeLang");
	action->trigger();
	QApplication::processEvents();
}

int menuTitleCount(QMainWindow &window, const QString &title)
{
	int count = 0;
	for (auto *menu : window.menuBar()->findChildren<QMenu *>())
		if (menu->title() == title)
			++count;
	return count;
}

QAction *onlyPluginAction(QMainWindow &window, const QString &menuTitle, const QString &actionTitle)
{
	check(menuTitleCount(window, menuTitle) == 1, "exactly one menu named " + menuTitle);
	QAction *found = nullptr;
	for (auto *menu : window.menuBar()->findChildren<QMenu *>())
		if (menu->title() == menuTitle)
			for (auto *action : menu->actions())
				if (action->text() == actionTitle)
				{
					check(!found, "no duplicate action named " + actionTitle);
					found = action;
				}
	check(found, "plugin action present: " + actionTitle);
	return found;
}

QString sourcePath(const QString &name)
{
	return absolute(QStringLiteral("исходники плагинов/") + name);
}

void prepareCollision(QMainWindow &window)
{
	Q_UNUSED(window);
	const QString root = pluginsRoot();
	check(QDir().mkpath(root + QStringLiteral("/linkfixture")), "create link collision folder");
	const QString foreign = absolute(QStringLiteral("foreign-data.bin"));
	{
		QFile file(foreign);
		check(file.open(QIODevice::WriteOnly), "create foreign backing file");
		file.write("foreign bytes\n");
	}
	const QString link = root + QStringLiteral("/linkfixture/linkfixture.so");
	QFile::remove(link);
	check(QFile::link(foreign, link), "create foreign symlink at the import destination");
}

void firstRun(QMainWindow &window)
{
	check(menuTitleCount(window, QStringLiteral("XML Tools")) == 1, "shipped XML Tools is already loaded exactly once");
	const QString root = pluginsRoot();
	const QString source = sourcePath(QStringLiteral("импорт фикстура.so"));
	const QString target = root + QStringLiteral("/импорт фикстура/импорт фикстура.so");
	const QByteArray sourceBytes = readBytes(source);
	check(sourceBytes.startsWith("\x7f" "ELF"), "fixture is a native shared object");
	const QString marker = qEnvironmentVariable("NPP_IMPORT_FIXTURE_MARK");
	check(!marker.isEmpty(), "constructor marker path configured");
	QFile::remove(marker);

	// Cancelling the real file dialog copies nothing and never reaches dlopen.
	chooseFile(source, false);
	triggerImport(window);
	check(!QFileInfo::exists(target) && !QFileInfo::exists(marker), "file-dialog cancel copies nothing and runs no constructor");

	// Cancelling the explicit security confirmation also copies nothing.
	QString confirmTitle, confirmText;
	chooseFile(source, true, messageStep("pluginImportConfirm", false, &confirmTitle, &confirmText));
	triggerImport(window);
	check(confirmText.contains(russian ? QStringLiteral("правами пользователя") : QStringLiteral("user privileges")),
		"confirmation explicitly warns that native code runs with user privileges");
	check(!QFileInfo::exists(target) && !QFileInfo::exists(marker), "security-cancel copies nothing and runs no constructor");

	// A Windows DLL is rejected by inspection: no copy and no attempt to execute it.
	QString errorTitle, errorText;
	const QString dll = sourcePath(QStringLiteral("windows-plugin.dll"));
	chooseFile(dll, true, messageStep("pluginImportError", true, &errorTitle, &errorText));
	triggerImport(window);
	check(errorText.contains(QStringLiteral(".dll")) && errorText.contains(QStringLiteral("Win32 ABI")),
		"Windows DLL rejection explains the incompatible ABI");
	check(!QFileInfo::exists(root + QStringLiteral("/windows-plugin")) && !QFileInfo::exists(marker),
		"incompatible DLL neither copied nor loaded");

	// A valid Linux shared object without nppPluginEntry is not a compatible plugin.
	errorText.clear();
	const QString plain = sourcePath(QStringLiteral("plain library.so"));
	chooseFile(plain, true, messageStep("pluginImportError", true, nullptr, &errorText));
	triggerImport(window);
	check(errorText.contains(QStringLiteral("nppPluginEntry")), "plain library rejection explains the missing plugin entry point");
	check(!QFileInfo::exists(root + QStringLiteral("/plain library")) && !QFileInfo::exists(marker),
		"plain Linux library neither copied nor loaded");

	// Names which the loader never loads are refused before publication, case-insensitively.
	for (const QString &name : {QStringLiteral("disabled.so"), QStringLiteral("CONFIG.so"), QStringLiteral(".hidden.so"), QStringLiteral(".so")})
	{
		const QString reserved = sourcePath(name);
		QFile::remove(reserved);
		check(QFile::copy(source, reserved), "copy fixture under reserved test name " + name);
		const QString base = QFileInfo(reserved).completeBaseName();
		const int entriesBefore = QDir(root).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).size();
		errorText.clear();
		chooseFile(reserved, true, messageStep("pluginImportError", true, nullptr, &errorText));
		triggerImport(window);
		const int entriesAfter = QDir(root).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).size();
		check((base.isEmpty() ? entriesAfter == entriesBefore : !QFileInfo::exists(root + QLatin1Char('/') + base)),
			"reserved or hidden plugin name is not published: " + name);
	}
	check(!QFileInfo::exists(marker), "no constructor ran for incompatible or reserved modules");

	// Confirmed import copies bytes only. Loading is deferred to the next process.
	QString restartTitle, restartText;
	confirmTitle.clear(); confirmText.clear();
	chooseFile(source, true, messageStep("pluginImportConfirm", true, &confirmTitle, &confirmText,
		messageStep("pluginImportRestart", true, &restartTitle, &restartText)));
	triggerImport(window);
	check(readBytes(target) == sourceBytes, "confirmed import copies the exact module bytes");
	check(!QFileInfo::exists(marker), "confirmed import still does not dlopen the module in this process");
	const QString expectedRestartTitle = russian ? QStringLiteral("Необходимо перезапустить Кусьпад++") : QStringLiteral("Кусьпад++ needs to be relaunched");
	const QString expectedRestartText = russian ? QStringLiteral("Для установки загруженных плагинов, необходимо перезапустить Кусьпад++.")
		: QStringLiteral("You have to restart Кусьпад++ to load plugins you installed.");
	check(restartTitle == expectedRestartTitle && restartText == expectedRestartText,
		"restart notification exactly follows NeedToRestartToLoadPlugins nativeLang");

	// Repeating the same import collides without overwriting the working module.
	errorTitle.clear(); errorText.clear(); restartText.clear();
	chooseFile(source, true, messageStep("pluginImportConfirm", true, nullptr, nullptr,
		messageStep("pluginImportError", true, &errorTitle, &errorText)));
	triggerImport(window);
	check(errorText.contains(QStringLiteral("импорт фикстура.so")), "repeat import reports the collision");
	check(restartText.isEmpty() && readBytes(target) == sourceBytes,
		"repeat import does not rewrite the working module or claim a new install");

	// The confirmation is bound to the inspected bytes. Replacing, editing or removing
	// the file while that dialog is open must refuse publication instead of copying new bytes.
	const QString mutationSource = sourcePath(QStringLiteral("mutation fixture.so"));
	const QString mutationTarget = root + QStringLiteral("/mutation fixture/mutation fixture.so");
	const auto expectMutationRefusal = [&](const QString &label, const std::function<void()> &mutation) {
		replaceAtomically(mutationSource, sourceBytes);
		errorText.clear();
		chooseFile(mutationSource, true, mutatingConfirmStep(mutation,
			messageStep("pluginImportError", true, nullptr, &errorText)));
		triggerImport(window);
		check(!QFileInfo::exists(mutationTarget) && !QFileInfo::exists(marker), label + ": nothing is published or loaded");
		check(errorText.contains(russian ? QStringLiteral("изменился или исчез") : QStringLiteral("changed or disappeared")),
			label + ": refusal explicitly reports the changed snapshot");
	};
	expectMutationRefusal(QStringLiteral("atomic text replacement"), [&] {
		replaceAtomically(mutationSource, "updated externally");
	});
	expectMutationRefusal(QStringLiteral("atomic valid-module replacement"), [&] {
		replaceAtomically(mutationSource, sourceBytes + QByteArray(1, '\0'));
	});
	expectMutationRefusal(QStringLiteral("in-place byte mutation"), [&] {
		flipLastByte(mutationSource);
	});
	expectMutationRefusal(QStringLiteral("selected file removal"), [&] {
		check(QFile::remove(mutationSource), "remove the selected module while confirmation is open");
	});

	// A symlink already occupying another destination is a collision, never a redirect.
	prepareCollision(window);
	const QString foreign = absolute(QStringLiteral("foreign-data.bin"));
	const QByteArray foreignBytes = readBytes(foreign);
	const QString linkSource = sourcePath(QStringLiteral("linkfixture.so"));
	QFile::remove(linkSource); // the two language passes share this fixture directory
	check(QFile::copy(source, linkSource), "copy fixture under the collision-test name");
	errorText.clear();
	chooseFile(linkSource, true, messageStep("pluginImportConfirm", true, nullptr, nullptr,
		messageStep("pluginImportError", true, nullptr, &errorText)));
	triggerImport(window);
	const QString occupied = root + QStringLiteral("/linkfixture/linkfixture.so");
	check(QFileInfo(occupied).isSymLink() && readBytes(foreign) == foreignBytes,
		"foreign symlink and its backing bytes survive the collision");

	// A symlinked plugin folder is not followed into a foreign directory either.
	const QString folderLinkSource = sourcePath(QStringLiteral("folderlinkfixture.so"));
	QFile::remove(folderLinkSource);
	check(QFile::copy(source, folderLinkSource), "copy fixture under the folder-symlink-test name");
	const QString foreignDir = absolute(QStringLiteral("foreign-plugin-dir"));
	check(QDir().mkpath(foreignDir), "create foreign plugin directory");
	const QString folderLink = root + QStringLiteral("/folderlinkfixture");
	QFile::remove(folderLink);
	check(QFile::link(foreignDir, folderLink), "create foreign symlink at the import folder");
	errorText.clear();
	chooseFile(folderLinkSource, true, messageStep("pluginImportConfirm", true, nullptr, nullptr,
		messageStep("pluginImportError", true, nullptr, &errorText)));
	triggerImport(window);
	check(QFileInfo(folderLink).isSymLink() && !QFileInfo::exists(foreignDir + QStringLiteral("/folderlinkfixture.so")),
		"folder symlink is rejected without writing into the foreign directory");

	// A write failure is reported after confirmation and leaves the installed module intact.
	const QString writeSource = sourcePath(QStringLiteral("writeerror.so"));
	QFile::remove(writeSource); // same shared-fixture lifetime as linkfixture.so
	check(QFile::copy(source, writeSource), "copy fixture under the write-error name");
	const QString writeFolder = root + QStringLiteral("/writeerror");
	check(QDir().mkpath(writeFolder), "create the write-error plugin folder");
	check(::chmod(QFile::encodeName(writeFolder).constData(), 0500) == 0, "make the plugin folder unwritable");
	errorText.clear();
	chooseFile(writeSource, true, messageStep("pluginImportConfirm", true, nullptr, nullptr,
		messageStep("pluginImportError", true, nullptr, &errorText)));
	triggerImport(window);
	check(::chmod(QFile::encodeName(writeFolder).constData(), 0700) == 0, "restore the plugin folder permissions");
	check(!QFileInfo::exists(writeFolder + QStringLiteral("/writeerror.so")) && readBytes(target) == sourceBytes,
		"write error creates no partial module and preserves the working one");

	// A plugins root which is itself a symlink is outside the target directory and is
	// rejected without creating anything in the linked directory. The populated real
	// root is moved aside and restored byte-for-byte around this check.
	const QString rootBackup = root + QStringLiteral(".real");
	const QString outsideRoot = absolute(QStringLiteral("outside-plugin-root"));
	const QString rootlinkSource = sourcePath(QStringLiteral("rootlinkfixture.so"));
	QFile::remove(rootlinkSource);
	check(QFile::copy(source, rootlinkSource), "copy fixture under the root-link-test name");
	check(!QFileInfo::exists(rootBackup), "root backup name is free");
	check(::rename(QFile::encodeName(root).constData(), QFile::encodeName(rootBackup).constData()) == 0,
		"move the populated real plugin root aside");
	check(QDir().mkpath(outsideRoot), "create outside root-link target");
	check(::symlink(QFile::encodeName(outsideRoot).constData(), QFile::encodeName(root).constData()) == 0,
		"replace the user plugin root by a symlink");
	errorText.clear();
	chooseFile(rootlinkSource, true, messageStep("pluginImportConfirm", true, nullptr, nullptr,
		messageStep("pluginImportError", true, nullptr, &errorText)));
	triggerImport(window);
	check(::unlink(QFile::encodeName(root).constData()) == 0, "remove the test plugin-root symlink");
	check(::rename(QFile::encodeName(rootBackup).constData(), QFile::encodeName(root).constData()) == 0,
		"restore the populated real plugin root");
	check(QDir(outsideRoot).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).isEmpty(),
		"root symlink import creates neither visible nor staging entries outside the root");
	check(errorText.contains(russian ? QStringLiteral("символическ") : QStringLiteral("symbolic links")),
		"root symlink refusal explicitly mentions symbolic links");
	check(readBytes(target) == sourceBytes, "the working module survives the root symlink refusal");

	// Same-inode duplicate for the restart pass: two directory entries, one physical module.
	check(QDir().mkpath(root + QStringLiteral("/duplicatefixture")), "create duplicate fixture folder");
	const QByteArray targetNative = QFile::encodeName(target);
	const QByteArray duplicateNative = QFile::encodeName(root + QStringLiteral("/duplicatefixture/duplicatefixture.so"));
	check(::link(targetNative.constData(), duplicateNative.constData()) == 0, "hard-link the same module into a second plugin folder");

	// User shadow of the system XML Tools module: the restart must still show one XML Tools menu.
	check(QDir().mkpath(root + QStringLiteral("/xmltools")), "create user xmltools shadow folder");
	check(QFile::copy(QCoreApplication::applicationDirPath() + QStringLiteral("/plugins/xmltools/xmltools.so"),
		root + QStringLiteral("/xmltools/xmltools.so")), "copy xmltools into the user plugin root");
	check(!QFileInfo::exists(marker), "no constructor ran during the whole first process");
	std::printf("PASS plugin import first %s: real QFileDialog, cancel paths without dlopen/constructor, security warning, exact restart localization, DLL/plain/reserved rejection, snapshot mutation refusal, root/collision/symlink/write-error preservation\n",
		russian ? "russian" : "english");
}

void restartRun(QMainWindow &window)
{
	const QString marker = qEnvironmentVariable("NPP_IMPORT_FIXTURE_MARK");
	waitUntil([&] { return QFileInfo::exists(marker); }, "confirmed user module constructor runs only in the restarted process");
	const QByteArray constructors = readBytes(marker);
	check(constructors == "constructor\n", "same physical module is dlopened exactly once despite two plugin folders");
	auto *fixture = onlyPluginAction(window, QStringLiteral("Import Fixture"), QStringLiteral("Write proof"));
	check(menuTitleCount(window, QStringLiteral("XML Tools")) == 1, "user xmltools shadow does not duplicate the shipped XML Tools menu");

	auto &tabs = *window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto &editor = *static_cast<ScintillaEditBase *>(tabs.currentWidget());
	const QByteArray original = readBytes(absolute(QStringLiteral("pretty.xml")));
	check(contents(editor) == original, "XML fixture opens exactly");
	editor.send(SCI_SETUSETABS, 1);
	editor.send(SCI_SETTABWIDTH, 4);
	onlyPluginAction(window, QStringLiteral("XML Tools"), QStringLiteral("Pretty print"))->trigger();
	QApplication::processEvents();
	check(contents(editor) == "<root>\r\n\t<child атрибут=\"значение\">текст</child>\r\n</root>\r\n" ||
		contents(editor) == "<root>\r\n\t<child атрибут=\"значение\">текст</child>\r\n</root>",
		"shipped XML Tools Pretty print formats the document");
	check(readBytes(absolute(QStringLiteral("pretty.xml"))) == original, "Pretty print leaves disk bytes untouched");
	editor.send(SCI_UNDO);
	check(contents(editor) == original, "one Undo restores the document after Pretty print");

	fixture->trigger();
	QApplication::processEvents();
	check(contents(editor) == "imported proof\n", "imported user plugin command executes after restart");
	editor.send(SCI_UNDO);
	check(contents(editor) == original, "one Undo restores the document after the imported command");
	check(readBytes(absolute(QStringLiteral("pretty.xml"))) == original, "plugin commands leave disk bytes untouched");
	std::printf("PASS plugin import restart %s: separate process loads the imported native module once, XML Tools stays single, Pretty print disk/Undo and imported command/Undo verified\n",
		russian ? "russian" : "english");
}

void schedule()
{
	const auto phase = qgetenv("PREVIEW_IMPORT_PHASE");
	if (phase.isEmpty())
		return;
	QTimer::singleShot(0, [phase] {
		auto *ready = new QTimer(qApp);
		QObject::connect(ready, &QTimer::timeout, [phase, ready] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *window = qobject_cast<QMainWindow *>(widget); window && window->isVisible())
				{
					auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
					if (!tabs || tabs->count() < 1)
						return;
					ready->stop();
					if (phase == "first")
						firstRun(*window);
					else if (phase == "restart")
						restartRun(*window);
					else
						qFatal("Plugin import: unknown phase %s", phase.constData());
					check(window->close(), "normal exit after plugin import checks");
					return;
				}
		});
		ready->start(30);
	});
}
}

Q_COREAPP_STARTUP_FUNCTION(schedule)
