#include "ScintillaEditBase.h"
#include "dialog-drive.h"
#include <sys/stat.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include "menuCmdID.h"
#include "../project-panel.h"
#include "../../PowerEditor/src/WinControls/ProjectPanel/ProjectPanel_rc.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QDir>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QTreeView>
#include <QTreeWidget>

// C++20 makes u8 literals char8_t arrays that no longer decay to const char *.
// Reinterpreting preserves the exact compile-time UTF-8 bytes at the
// QByteArray/QString boundary; the u8 prefix stays as proof of the encoding.
inline const char *asUtf8(const char8_t *text)
{
	return reinterpret_cast<const char *>(text);
}


namespace {
const QString one = QStringLiteral("один.rs"), two = QStringLiteral("два.rs");
const QString marker = QStringLiteral("МЕТКА"), replacement = QStringLiteral("ЗАМЕНА");

QString localized(const char *en, const char *ru)
{
	return QString::fromUtf8(qgetenv("NPP_UI_LANGUAGE") == "russian" ? ru : en);
}
QString absolute(const QString &name) { return QFileInfo(name).absoluteFilePath(); }

void check(bool condition, const QString &reason)
{
	if (!condition)
		qFatal("ProjectPanel [%s]: %s", qgetenv("NPP_SESSION_TEST_STAGE").constData(), qPrintable(reason));
}

template <typename Condition>
void waitFor(Condition condition, const QString &reason)
{
	QElapsedTimer clock;
	clock.start();
	while (!condition())
	{
		check(clock.elapsed() < 5000, reason);
		QEventLoop turn;
		QTimer::singleShot(10, &turn, &QEventLoop::quit);
		turn.exec();
	}
}

template <typename T>
T &control(QObject &owner, const QString &name)
{
	auto *item = owner.findChild<T *>(name);
	check(item, "missing control " + name);
	return *item;
}

QAction &command(QMainWindow &window, int id)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == id)
			return *action;
	qFatal("ProjectPanel: missing command %d", id);
}

QAction &menuAction(QObject &owner, const QString &menuName, int id)
{
	auto &menu = control<QMenu>(owner, menuName);
	for (auto *action : menu.actions())
		if (action->data().toInt() == id)
			return *action;
	qFatal("ProjectPanel: missing menu action %d in %s", id, qPrintable(menuName));
}

QString caption(const QAction &action) { return action.text().section('\t', 0, 0).remove('&'); }

ProjectPanel &panel(QMainWindow &window, int index)
{
	return *static_cast<ProjectPanel *>(&control<QDockWidget>(window, QStringLiteral("projectPanel%1").arg(index)));
}

QTreeWidgetItem *fileItem(ProjectPanel &panel, const QString &path)
{
	const auto target = absolute(path);
	for (QTreeWidgetItemIterator it(panel.tree()); *it; ++it)
		if (ProjectTree::kind(*it) == ProjectTree::File && ProjectTree::path(*it) == target)
			return *it;
	return nullptr;
}

void key(QWidget &target, Qt::Key code, Qt::KeyboardModifiers modifiers = {})
{
	QKeyEvent down(QEvent::KeyPress, code, modifiers), up(QEvent::KeyRelease, code, modifiers);
	QApplication::sendEvent(&target, &down);
	QApplication::sendEvent(&target, &up);
	QApplication::processEvents();
}

void answerModal(QMessageBox::StandardButton standard, const QString &objectName = {})
{
	QTimer::singleShot(0, [standard, objectName] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box, "expected a modal confirmation");
		if (!objectName.isEmpty())
			check(box->objectName() == objectName, "modal object " + box->objectName());
		auto *button = box->button(standard);
		check(button, "requested modal button exists");
		button->click();
	});
}

QByteArray bytes(const QString &path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void closeWindow(QMainWindow &window)
{
	QTimer::singleShot(0, [] {
		auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (dialog)
			qFatal("Unexpected exit dialog: %s", qPrintable(dialog->text()));
	});
	check(window.close(), "window close accepted");
}

// A chain of expected modal boxes answered in order: every tick inspects the
// active modal, and only the box matching the front of the queue is answered —
// a missing or unexpected modal fails the test by timeout instead of silently
// passing. capture (when set) receives the exact text of the answered box.
struct ModalStep
{
	QString objectName;
	QMessageBox::StandardButton button;
	QString *capture = nullptr;
	bool clicked = false;
};

void answerSequence(std::shared_ptr<QVector<ModalStep>> steps)
{
	auto *timer = new QTimer(qApp);
	QObject::connect(timer, &QTimer::timeout, qApp, [steps, timer] {
		if (steps->isEmpty())
		{
			timer->stop();
			timer->deleteLater();
			return;
		}
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box)
			return;
		auto &step = steps->first();
		if (step.clicked)
			return; // the click is processed; wait for the box to close
		if (!step.objectName.isEmpty() && box->objectName() != step.objectName)
			qFatal("Modal sequence: expected %s, active %s", qPrintable(step.objectName), qPrintable(box->objectName()));
		auto *button = box->button(step.button);
		if (!button)
			qFatal("Modal sequence: missing button in %s", qPrintable(box->objectName()));
		if (step.capture)
			*step.capture = box->text();
		step.clicked = true;
		button->click();
		QTimer::singleShot(0, [steps] {
			if (!steps->isEmpty() && steps->first().clicked)
				steps->removeFirst();
		});
	});
	timer->start(15);
}

void exercisePanels(QMainWindow &window)
{
	auto &toggle1 = command(window, IDM_VIEW_PROJECT_PANEL_1);
	auto &toggle2 = command(window, IDM_VIEW_PROJECT_PANEL_2);
	auto &toggle3 = command(window, IDM_VIEW_PROJECT_PANEL_3);
	for (auto *action : {&toggle1, &toggle2, &toggle3})
		check(action->isCheckable() && !action->isChecked(), "project panel actions start unchecked");
	check(caption(toggle1) == localized("Project Panel 1", "Проект-панель 1"), "localized first panel menu caption");
	auto &first = panel(window, 1), &second = panel(window, 2), &third = panel(window, 3);
	check(first.isHidden() && second.isHidden() && third.isHidden(), "panels start hidden");
	toggle1.trigger();
	toggle2.trigger();
	QApplication::processEvents();
	check(first.isVisible() && second.isVisible() && toggle1.isChecked() && toggle2.isChecked(), "menu commands open the first two panels");
	check(first.windowTitle() == localized("Project 1", "Проект 1"), "localized dock title");
	auto *tree = first.tree();
	check(tree->topLevelItemCount() == 1 && tree->topLevelItem(0)->text(0) == localized("Workspace", "Рабочая область"),
		"empty workspace root uses the localized upstream name");
	auto *workspaceButton = first.findChild<QAbstractButton *>("projectWorkspaceButton");
	auto *editButton = first.findChild<QAbstractButton *>("projectEditButton");
	check(workspaceButton && editButton && workspaceButton->text() == localized("Workspace", "Проект") &&
		editButton->text() == localized("Edit", "Правка"), "localized panel toolbar buttons");
	auto &workspaceMenu = control<QMenu>(first, "projectWorkspaceMenu");
	const auto workspaceCaptions = QStringList{
		localized("New Workspace", "Новый проект"), localized("Open Workspace", "Открыть проект"),
		localized("Reload Workspace", "Обновить проект"), localized("Save", "Сохранить"),
		localized("Save As...", "Сохранить как..."), localized("Save a Copy As...", "Сохранить копию как..."), {},
		localized("Add New Project", "Добавить Новый проект"), {}, localized("Find in Projects...", "Найти в Проекте...")};
	QStringList actual;
	for (auto *action : workspaceMenu.actions())
		actual << (action->isSeparator() ? QString() : caption(*action));
	check(actual == workspaceCaptions, "workspace menu order and translations: " + actual.join('|'));

	check(first.openWorkspace(absolute("панель-1.xml"), true), "load first XML workspace");
	check(second.openWorkspace(absolute("панель-2.xml"), true), "load second XML workspace");
	auto *root = tree->root();
	check(root && root->text(0) == QStringLiteral("панель-1.xml") && root->childCount() == 1, "workspace root adopts the file name");
	auto *project = root->child(0);
	check(ProjectTree::kind(project) == ProjectTree::Project && project->text(0) == QStringLiteral("Проект один"),
		"project node parsed");
	auto *folder = project->child(0);
	check(ProjectTree::kind(folder) == ProjectTree::Folder && folder->text(0) == QStringLiteral("каталог") && folder->childCount() == 2,
		"nested folder parsed");
	check(fileItem(first, "каталог/один.rs") && fileItem(first, "каталог/один.txt") && fileItem(first, "корень.rs"),
		"relative file paths resolve against the workspace file");
	check(!fileItem(first, "каталог/один.rs")->icon(0).isNull() && !fileItem(first, "отсутствует.rs")->icon(0).isNull(),
		"valid and invalid project file icons are assigned");
	check(!first.openWorkspace(absolute("повреждено.xml"), true) && first.workspaceFilePath() == absolute("панель-1.xml") &&
		fileItem(first, "каталог/один.rs"), "malformed workspace XML leaves the current tree intact");

	tree->setCurrentItem(fileItem(first, "каталог/один.rs"));
	tree->setFocus();
	key(*tree, Qt::Key_Return);
	waitFor([&] { return window.windowFilePath() == absolute("каталог/один.rs"); }, "Enter opens the project file");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 1, "opening a project file replaces the empty startup draft");

	// Rename a folder through the same inline editor used by F2.
	tree->setCurrentItem(folder);
	key(*tree, Qt::Key_F2);
	waitFor([&] { return !tree->findChildren<QLineEdit *>().isEmpty(); }, "F2 opens the inline tree editor");
	auto editors = tree->findChildren<QLineEdit *>();
	editors.first()->setText(QStringLiteral("переименован"));
	editors.first()->setFocus();
	QApplication::processEvents();
	QFocusEvent focusOut(QEvent::FocusOut, Qt::OtherFocusReason);
	QApplication::sendEvent(editors.first(), &focusOut);
	tree->setFocus();
	QApplication::processEvents();
	waitFor([&] { return folder->text(0) == QStringLiteral("переименован") && first.isDirty(); },
		QString("inline rename marks the workspace dirty; text=%1 dirty=%2 editors=%3").arg(folder->text(0)).arg(first.isDirty()).arg(tree->findChildren<QLineEdit *>().size()));
	// Move the first file below its sibling, then save and verify the exact virtual order in XML.
	tree->setCurrentItem(fileItem(first, "каталог/один.rs"));
	menuAction(first, "projectFolderMenu", IDM_PROJECT_MOVEDOWN).trigger();
	check(ProjectTree::kind(folder->child(0)) == ProjectTree::File && folder->child(0)->text(0) == QStringLiteral("один.txt"),
		"Move Down changes virtual project order");
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	check(!first.isDirty(), "Save clears the dirty workspace state");
	const auto saved = bytes("панель-1.xml");
	check(saved.contains("<Folder name=\"переименован\">") && saved.indexOf("один.txt") < saved.indexOf("один.rs") &&
		saved.contains("<File name=\"каталог\\корень.rs\"/>") == false, "workspace save preserves project structure and order");

	// Removal uses the upstream confirmation, then saving persists the virtual deletion.
	tree->setCurrentItem(fileItem(first, "каталог/один.txt"));
	answerModal(QMessageBox::Yes);
	key(*tree, Qt::Key_Delete);
	QApplication::processEvents();
	waitFor([&] { return !fileItem(first, "каталог/один.txt"); }, "confirmed Delete removes the file node");
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();

	// Cancelling the dirty-workspace question keeps the panel open and its menu checked.
	tree->setCurrentItem(fileItem(first, "корень.rs"));
	menuAction(first, "projectFileMenu", IDM_PROJECT_MOVEUP).trigger();
	check(first.isDirty(), "moving a root-level file makes the workspace dirty");
	answerModal(QMessageBox::Cancel);
	toggle1.trigger();
	QApplication::processEvents();
	check(first.isVisible() && toggle1.isChecked(), "cancel closing a dirty project panel preserves the checked menu item");
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	check(!first.isDirty(), "saving after the cancelled close makes the workspace clean");

	// The Workspace menu opens Find in Projects with only this panel preselected.
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_FINDINPROJECTSWS).trigger();
	auto &find = control<QDialog>(window, "findDialog");
	waitFor([&] { return find.isVisible(); }, "Find in Projects dialog opens");
	auto *findTabs = find.findChild<QTabBar *>();
	check(findTabs && findTabs->currentIndex() == 3 && findTabs->isTabEnabled(3), "Find in Projects tab is active and enabled");
	auto &check1 = control<QCheckBox>(find, "findProject1");
	auto &check2 = control<QCheckBox>(find, "findProject2");
	auto &check3 = control<QCheckBox>(find, "findProject3");
	check(check1.isEnabled() && check1.isChecked() && check2.isEnabled() && !check2.isChecked() &&
		!check3.isEnabled() && !check3.isChecked(), "project checkboxes follow visible panels and the invoking panel");
	check(check1.text().remove('&') == localized("Project Panel 1", "Проект-панель 1"), "localized project checkbox");
	check2.setChecked(true);
	auto &findWhat = control<QComboBox>(find, "findWhat");
	auto &filters = control<QComboBox>(find, "findFilters");
	auto &all = control<QPushButton>(find, "findFilesAll");
	findWhat.setEditText(marker);
	filters.setEditText(QStringLiteral("*.rs"));
	auto &resultsDock = control<QDockWidget>(window, "searchResults");
	auto *results = resultsDock.findChild<QTreeView *>();
	check(results && results->model(), "search result tree exists");
	check(all.isEnabled(), "project Find All button is enabled");
	check(first.filePaths().size() == 3 && second.filePaths().size() == 1,
		QString("workspace file enumeration %1/%2").arg(first.filePaths().size()).arg(second.filePaths().size()));
	const int before = results->model()->rowCount();
	all.click();
	waitFor([&] { return results->model()->rowCount() > before || !control<QLabel>(find, "findStatus").text().isEmpty(); }, "project search finishes");
	check(results->model()->rowCount() > before, QString("project search status: %1 visible=%2 enabled=%3 tab=%4")
		.arg(control<QLabel>(find, "findStatus").text()).arg(all.isVisible()).arg(all.isEnabled()).arg(findTabs->currentIndex()));
	const auto group = results->model()->index(before, 0);
	QStringList found;
	for (int i = 0; i < results->model()->rowCount(group); ++i)
		found << results->model()->index(i, 0, group).data(Qt::ToolTipRole).toString();
	found.sort();
	QStringList expected{absolute("каталог/один.rs"), absolute("два.rs")};
	expected.sort();
	check(found == expected, "project search enumerates exactly the selected panels and *.rs files: " + found.join('|'));

	// Cancel must leave every byte intact; OK performs the replacement in the selected panels.
	auto &replaceProjects = control<QPushButton>(find, "replaceInProjects");
	auto &replaceWith = control<QComboBox>(find, "replaceWith");
	replaceWith.setEditText(replacement);
	answerModal(QMessageBox::Cancel, "replaceInProjectsConfirm");
	replaceProjects.click();
	waitFor([&] { return !QApplication::activeModalWidget(); }, "cancel closes the project replacement confirmation");
	check(bytes("каталог/один.rs").contains(marker.toUtf8()) && bytes("два.rs").contains(marker.toUtf8()),
		"cancelling project replacement leaves files unchanged");
	answerModal(QMessageBox::Ok, "replaceInProjectsConfirm");
	replaceProjects.click();
	waitFor([&] { return bytes("каталог/один.rs").contains(replacement.toUtf8()) &&
		bytes("два.rs").contains(replacement.toUtf8()); }, "confirmed replacement updates selected project files");
	check(!bytes("каталог/один.rs").contains(marker.toUtf8()) && !bytes("два.rs").contains(marker.toUtf8()),
		"replacement removed the original marker");

	// Hiding a panel disables its checkbox again without closing the dialog.
	toggle2.trigger();
	QApplication::processEvents();
	check(!second.isVisible() && !check2.isEnabled() && !check2.isChecked(), "hidden panels are excluded from project searches");
	toggle2.trigger();
	QApplication::processEvents();
	check(second.isVisible() && check2.isEnabled(), "reopened panels become searchable again");
	check2.setChecked(true);

	key(find, Qt::Key_Escape);
	closeWindow(window);
}

void verifyRestart(QMainWindow &window)
{
	auto &first = panel(window, 1), &second = panel(window, 2), &third = panel(window, 3);
	check(first.isVisible() && second.isVisible() && third.isHidden(), "open project panels restore their visibility");
	check(first.workspaceFilePath() == absolute("панель-1.xml") && second.workspaceFilePath() == absolute("панель-2.xml"),
		"workspace file paths persist across restart");
	check(first.tree()->root() && first.tree()->root()->text(0) == QStringLiteral("панель-1.xml") &&
		fileItem(first, "каталог/один.rs") && !fileItem(first, "каталог/один.txt"), "workspace XML reloads with saved virtual edits");
	command(window, IDM_SEARCH_FINDINFILES).trigger();
	auto &find = control<QDialog>(window, "findDialog");
	waitFor([&] { return find.isVisible(); }, "Find dialog reopens after restart");
	check(control<QCheckBox>(find, "findProject1").isChecked() && control<QCheckBox>(find, "findProject2").isChecked() &&
		!control<QCheckBox>(find, "findProject3").isChecked(), "selected project panels persist in find history");
	key(find, Qt::Key_Escape);
	closeWindow(window);
}

void verifyWorkspaceOpen(QMainWindow &window)
{
	auto &first = panel(window, 1), &second = panel(window, 2), &third = panel(window, 3);
	check(first.isVisible() && command(window, IDM_VIEW_PROJECT_PANEL_1).isChecked() && second.isHidden() && third.isHidden(),
		"opening a configured workspace file launches only Project Panel 1");
	check(first.workspaceFilePath() == absolute("запуск.NPPWSP") && first.tree()->root() &&
		first.tree()->root()->text(0) == QStringLiteral("запуск.NPPWSP"), "the command-line workspace loads into the first panel");
	auto *project = first.tree()->root()->child(0);
	check(project && project->text(0) == QStringLiteral("Проект запуска"), "workspace XML project parsed from the custom extension");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 1 && window.windowFilePath().isEmpty(), "workspace file does not open as a document");
	closeWindow(window);
}


void verifyNestedWorkspaceOpen(QMainWindow &window)
{
	auto &first = panel(window, 1);
	check(first.isVisible() && first.workspaceFilePath() == absolute("снаружи.NPPWSP"), "outer workspace opens in the first panel");
	auto *tree = first.tree();
	auto *inner = fileItem(first, "внутри.NPPWSP"), *plain = fileItem(first, "файл.rs");
	check(inner && plain, "outer workspace lists the nested workspace and a plain file");

	// Make the workspace dirty, then Cancel the save prompt: activation must leave the tree untouched.
	tree->setCurrentItem(plain);
	menuAction(first, "projectFileMenu", IDM_PROJECT_MOVEUP).trigger();
	check(first.isDirty(), "reordering a file marks the outer workspace dirty");
	tree->setCurrentItem(inner);
	tree->setFocus();
	answerModal(QMessageBox::Cancel);
	key(*tree, Qt::Key_Return);
	QApplication::processEvents();
	check(first.workspaceFilePath() == absolute("снаружи.NPPWSP") && fileItem(first, "внутри.NPPWSP") && first.isDirty(),
		"cancelling the dirty prompt keeps the outer workspace");

	// Saving the dirty outer workspace allows the intercepted open. Rebuilding the tree during activation must not crash.
	answerModal(QMessageBox::Yes);
	key(*tree, Qt::Key_Return);
	waitFor([&] { return first.workspaceFilePath() == absolute("внутри.NPPWSP"); }, "nested workspace replaces the saved outer workspace");
	check(first.tree()->root() && first.tree()->root()->text(0) == QStringLiteral("внутри.NPPWSP") &&
		fileItem(first, "файл.rs"), "nested workspace tree loaded after activation");
	closeWindow(window);
}

void verifyNoSession(QMainWindow &window)
{
	auto &first = panel(window, 1), &second = panel(window, 2);
	check(first.isHidden() && second.isHidden(), "-nosession ignores project panel visibility by default");
	check(first.workspaceFilePath() == absolute("панель-1.xml") && first.tree()->root() &&
		first.tree()->root()->text(0) == QStringLiteral("панель-1.xml"), "hidden restored panel still loads its workspace");
	closeWindow(window);
}

// The overwrite rounds interleave the file chooser with the overwrite
// confirmation modal. This driver types the bare name through the proven
// stable-tick sequence of dialog-drive.h (the asynchronous prefill of a save
// dialog clobbers anything typed too early), answers the single confirmation
// as requested and — after a decline — rejects the returning chooser so the
// save ends without writing.
struct OverwriteDriver
{
	int ticks = 0, stable = 0, phase = 0, confirms = 0;
	bool acceptOverwrite;
	bool done = false;
};

void driveOverwriteRound(ProjectPanel &first, bool acceptOverwrite, int &confirms)
{
	auto state = std::make_shared<OverwriteDriver>();
	state->acceptOverwrite = acceptOverwrite;
	auto *timer = new QTimer(qApp);
	std::function<void()> tick;
	QObject::connect(timer, &QTimer::timeout, qApp, [state, timer] {
		++state->ticks;
		check(state->ticks < 500, "overwrite round resolves in bounded time");
		if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			if (dialog->objectName() != QStringLiteral("workspaceOverwriteConfirm") || state->phase != 1)
				return;
			++state->confirms;
			const auto wanted = state->acceptOverwrite ? QMessageBox::AcceptRole : QMessageBox::RejectRole;
			for (auto *button : dialog->buttons())
				if (dialog->buttonRole(button) == wanted)
				{
					state->phase = 2;
					button->click();
					return;
				}
			qFatal("workspace overwrite confirm misses the requested button");
		}
		auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		if (!chooser || !chooser->isVisible())
			return;
		if (state->phase == 2)
		{
			// The declined confirmation returned to the same chooser: reject it
			// to end the save exactly like a user dismissing the picker.
			state->phase = 3;
			state->done = true;
			QMetaObject::invokeMethod(chooser, "reject", Qt::DirectConnection);
			return;
		}
		if (state->phase != 0)
			return;
		auto *edit = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!edit || edit->text().isEmpty())
			return;
		if (++state->stable < 3)
			return;
		state->phase = 1;
		chooser->selectNameFilter(NppUiLanguage::port("project.all-files-filter"));
		typeFileNameKeys(edit, QStringLiteral("existing"));
		QMetaObject::invokeMethod(chooser, "accept", Qt::DirectConnection);
	});
	timer->start(25);
	const bool result = first.saveWorkspaceAs(true);
	timer->stop();
	timer->deleteLater();
	confirms = state->confirms;
	check(result == acceptOverwrite, acceptOverwrite ? "accepted overwrite saves the copy" : "cancelled overwrite ends the copy-as without saving");
	check(state->done || acceptOverwrite, "cancelled overwrite returned to the chooser exactly once");
}

void exerciseWorkspaceSaveInvalid(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();
	check(first.openWorkspace(absolute("панель-1.xml"), true), "fixture workspace loaded");
	const auto kept = first.workspaceFilePath();
	check(first.workspaceFileExtension().isEmpty(), "x/../wrong is not one extension: the feature disables entirely");
	check(!first.workspaceFileFilter().contains("wrong"), "invalid value never becomes a filter mask");
	bool probed = false;
	driveFileDialog({}, true, "workspace copy picker", [&probed](QFileDialog &dialog, QLineEdit &edit) {
		check(dialog.defaultSuffix().isEmpty(), "invalid extension: no default suffix redirection");
		typeFileNameKeys(&edit, QStringLiteral("existing"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		probed = true;
		return true;
	});
	check(first.saveWorkspaceAs(true), "copy-as with an invalid extension still saves under the typed name");
	check(probed, "save dialog driven");
	check(bytes(QStringLiteral("existing")).contains("<Project"), "invalid extension: saved under the bare typed name");
	check(!QFileInfo::exists(QStringLiteral("wrong")), "invalid extension: no traversal-resolved file is created");
	check(QDir(QStringLiteral("existing.x")).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty(),
		"invalid extension: the look-alike directory stays untouched");
	check(first.workspaceFilePath() == kept, "Save a Copy As never switches the workspace");
	closeWindow(window);
}

void exerciseWorkspaceSaveOverwrite(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();
	check(first.openWorkspace(absolute("панель-1.xml"), true), "fixture workspace loaded");
	const auto kept = first.workspaceFilePath();
	check(first.workspaceFileExtension() == QStringLiteral(".nppwsp"), "valid extension normalized");
	// Round one: a bare typed name under the All-files filter still gets the
	// suffix — and writes exactly that final path.
	bool probed = false;
	driveFileDialog({}, true, "workspace copy picker round one", [&probed](QFileDialog &dialog, QLineEdit &edit) {
		dialog.selectNameFilter(NppUiLanguage::port("project.all-files-filter"));
		typeFileNameKeys(&edit, QStringLiteral("existing"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		probed = true;
		return true;
	});
	check(first.saveWorkspaceAs(true), "copy-as round one saves");
	check(probed, "round one dialog driven");
	check(bytes(QStringLiteral("existing.nppwsp")).contains("<Project"), "bare name under All-files filter writes the suffixed final path");
	check(!QFileInfo::exists(QStringLiteral("existing")), "no extensionless file is written");
	check(first.workspaceFilePath() == kept, "Save a Copy As never switches the workspace");
	// Round two: exactly one overwrite confirmation on the final path —
	// cancelling preserves the bytes.
	const QByteArray before = bytes(QStringLiteral("existing.nppwsp"));
	int confirms = 0;
	driveOverwriteRound(first, false, confirms);
	check(confirms == 1, "exactly one overwrite confirmation on the final path");
	check(bytes(QStringLiteral("existing.nppwsp")) == before, "cancelled overwrite preserves the file byte for byte");
	// Round three: accepting the single confirmation rewrites the target.
	QFile(QStringLiteral("existing.nppwsp")).remove();
	QFile sentinel(QStringLiteral("existing.nppwsp"));
	check(sentinel.open(QIODevice::WriteOnly) && sentinel.write("sentinel") == 8, "sentinel target planted");
	sentinel.close();
	confirms = 0;
	driveOverwriteRound(first, true, confirms);
	check(confirms == 1, "exactly one overwrite confirmation before the accepted write");
	const auto rewritten = bytes(QStringLiteral("existing.nppwsp"));
	check(rewritten.contains("<Project") && !rewritten.contains("sentinel"), "accepted overwrite updates the chosen file");
	check(first.workspaceFilePath() == kept, "Save a Copy As never switches the workspace across all rounds");
	closeWindow(window);
}

void exerciseWorkspaceSaveUnicode(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();
	check(first.openWorkspace(absolute("панель-1.xml"), true), "fixture workspace loaded");
	check(first.workspaceFileExtension() == QString::fromUtf8(asUtf8(u8".область")), "correct Unicode extension normalized");
	bool probed = false;
	driveFileDialog({}, true, "workspace copy picker unicode", [&probed](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QStringLiteral("копия"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		probed = true;
		return true;
	});
	check(first.saveWorkspaceAs(true), "unicode copy-as saves");
	check(probed, "unicode save dialog driven");
	check(bytes(QString::fromUtf8(asUtf8(u8"копия.область"))).contains("<Project"), "correct Unicode extension appended to the bare name");
	closeWindow(window);
}

void verifyExtensionlessOpen(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 1 && tabs->tabText(0) == QStringLiteral("README"),
		"workspaceExt of one dot never captures extensionless names: README opens as a document");
	check(panel(window, 1).workspaceFilePath().isEmpty() && panel(window, 1).isHidden(), "no workspace is loaded");
	closeWindow(window);
}

void verifyRecognizedWorkspace(QMainWindow &window, const QString &file)
{
	auto &first = panel(window, 1);
	check(first.isVisible() && command(window, IDM_VIEW_PROJECT_PANEL_1).isChecked(), "recognized workspace file opens the first panel");
	check(first.workspaceFilePath() == absolute(file) && first.tree()->root() && first.tree()->root()->text(0) == file,
		"recognized workspace loads into the panel");
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 1 && window.windowFilePath().isEmpty(), "workspace file does not open as a document");
	closeWindow(window);
}

// Stage 92: overwrite protection of the workspace file. The original
// writeWorkSpace replaces the target unconditionally; the port must replace
// only the exact content the panel read or wrote itself — anything else is a
// safe localized refusal that keeps the tree, the dirty flag and the path.
void renameProjectNode(ProjectPanel &panel, const QString &name)
{
	auto *project = panel.tree()->root()->child(0);
	panel.tree()->setCurrentItem(project);
	panel.tree()->setFocus();
	key(*panel.tree(), Qt::Key_F2);
	waitFor([&] { return !panel.tree()->findChildren<QLineEdit *>().isEmpty(); }, "F2 opens the inline tree editor");
	auto editors = panel.tree()->findChildren<QLineEdit *>();
	editors.first()->setText(name);
	editors.first()->setFocus();
	QApplication::processEvents();
	QFocusEvent focusOut(QEvent::FocusOut, Qt::OtherFocusReason);
	QApplication::sendEvent(editors.first(), &focusOut);
	panel.tree()->setFocus();
	QApplication::processEvents();
	waitFor([&] { return project->text(0) == name && panel.isDirty(); }, "inline rename marks the workspace dirty");
}

void exerciseWorkspaceExternal(QMainWindow &window)
{
	auto &first = panel(window, 1), &second = panel(window, 2);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	command(window, IDM_VIEW_PROJECT_PANEL_2).trigger();
	QApplication::processEvents();
	check(first.openWorkspace(absolute("панель-1.xml"), true), "fixture workspace loaded in the first panel");
	check(second.openWorkspace(absolute("панель-1.xml"), true), "same file loaded in the second panel");
	const QByteArray original = bytes("панель-1.xml");
	check(original.contains("Проект один"), "fixture project content");
	struct stat originalStat {};
	check(::stat(QFile::encodeName(absolute("панель-1.xml")).constData(), &originalStat) == 0, "fixture stat");

	// A local draft in the first panel, then an external in-place rewrite of
	// the SAME byte length with the SAME restored mtime: only the content
	// revision can catch it — exactly the acceptance scenario.
	renameProjectNode(first, QStringLiteral("Local draft"));
	QByteArray external = "<NotepadPlus>\n    <Project name=\"External change\">\n        <File name=\"external.rs\" />\n    </Project>\n</NotepadPlus>\n";
	if (external.size() < original.size())
		external.append(QByteArray(original.size() - external.size(), ' '));
	external.truncate(original.size());
	{
		QFile victim(QStringLiteral("панель-1.xml"));
		check(victim.open(QIODevice::WriteOnly | QIODevice::Truncate) && victim.write(external) == external.size(), "external in-place rewrite");
	}
	// Restore the exact mtime of the original: the length is already identical.
	struct timespec times[2] = {{originalStat.st_atim.tv_sec, originalStat.st_atim.tv_nsec}, {originalStat.st_mtim.tv_sec, originalStat.st_mtim.tv_nsec}};
	check(::utimensat(AT_FDCWD, QFile::encodeName(absolute("панель-1.xml")).constData(), times, 0) == 0, "mtime restored externally");
	struct stat fooled {};
	check(::stat(QFile::encodeName(absolute("панель-1.xml")).constData(), &fooled) == 0 &&
		fooled.st_size == originalStat.st_size && fooled.st_mtim.tv_sec == originalStat.st_mtim.tv_sec && fooled.st_mtim.tv_nsec == originalStat.st_mtim.tv_nsec,
		"same length and mtime after the external rewrite — metadata alone cannot tell");

	QString refusedText;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &refusedText}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !refusedText.isEmpty(); }, "plain Save of the externally rewritten workspace is refused");
	check(bytes("панель-1.xml") == external, "external bytes untouched by the refused save");
	check(first.isDirty() && first.workspaceFilePath() == absolute("панель-1.xml") && first.tree()->root()->child(0)->text(0) == QStringLiteral("Local draft"),
		"refusal keeps the tree, the dirty flag and the path");
	check(refusedText == localized(
		"The workspace file was changed or replaced outside the editor. It was left unchanged. Use Save As to save the workspace under a different name.",
		"Файл рабочей области был изменён или заменён вне редактора. Он оставлен без изменений. Используйте «Сохранить как», чтобы записать рабочую область под другим именем."),
		"localized refusal with the Save As hint: " + refusedText);

	// A repeated Save is refused again: the refusal itself never advances the base.
	QString secondRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &secondRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !secondRefusal.isEmpty(); }, "repeated Save is refused again");
	check(bytes("панель-1.xml") == external, "external bytes still untouched");

	// Save a Copy As to a fresh path succeeds and never refreshes the base:
	// the plain Save keeps refusing afterwards.
	driveFileDialog({}, true, "workspace copy during external protection", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QStringLiteral("копия-защиты"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	check(first.saveWorkspaceAs(true), "copy-as to a fresh path succeeds");
	check(bytes(QStringLiteral("копия-защиты.nppwsp")).contains("Local draft"), "copy carries the local draft");
	check(first.workspaceFilePath() == absolute("панель-1.xml"), "copy-as never switches the workspace");
	QString thirdRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &thirdRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !thirdRefusal.isEmpty(); }, "plain Save still refused after the copy — base not advanced");

	// Recovery through the real Reload command: the local draft is consciously
	// discarded, the external content loads and the base follows it.
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::Yes, nullptr}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).trigger();
	waitFor([&] { return first.tree()->root()->child(0)->text(0) == QStringLiteral("External change") && !first.isDirty(); },
		"Reload adopts the external content");
	renameProjectNode(first, QStringLiteral("Recovered"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	QApplication::processEvents();
	check(!first.isDirty() && bytes("панель-1.xml").contains("Recovered"), "save after the successful reload writes again");
	const QByteArray recovered = bytes("панель-1.xml");

	// The second panel never reloaded: its base is the pre-rewrite content, so
	// its save is refused even though the file is perfectly readable.
	renameProjectNode(second, QStringLiteral("Panel two draft"));
	QString otherPanelRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &otherPanelRefusal}}));
	menuAction(second, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !otherPanelRefusal.isEmpty(); }, "stale base of the second panel is refused");
	check(bytes("панель-1.xml") == recovered, "the recovered bytes survive the refused save of the other panel");

	// Workspace switching protection: the dirty-prompt Yes path hits the same
	// refusal and the switch never happens.
	QString switchRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{
		{{}, QMessageBox::Yes, nullptr},
		{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &switchRefusal}}));
	second.openWorkspace(absolute("панель-2.xml"));
	waitFor([&] { return !switchRefusal.isEmpty(); }, "refusal surfaced through the workspace switch prompt");
	check(second.workspaceFilePath() == absolute("панель-1.xml") && second.tree()->root()->child(0)->text(0) == QStringLiteral("Panel two draft"),
		"failed switch keeps the previous workspace and its draft");

	// Atomic replacement (write temp + rename over — how other editors save):
	// a different inode with different content is refused the same way.
	second.openWorkspace(absolute("панель-1.xml"), true);
	QByteArray atomicBytes;
	{
		QFile staging(QStringLiteral("панель-1.xml.tmp"));
		atomicBytes = "<NotepadPlus>\n    <Project name=\"Atomic replacement\">\n        <File name=\"atomic.rs\" />\n    </Project>\n</NotepadPlus>\n";
		check(staging.open(QIODevice::WriteOnly) && staging.write(atomicBytes) == atomicBytes.size(), "atomic staging written");
		staging.close();
		check(::rename("панель-1.xml.tmp", "панель-1.xml") == 0, "atomic replacement over the workspace");
	}
	renameProjectNode(second, QStringLiteral("After atomic"));
	QString atomicRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &atomicRefusal}}));
	menuAction(second, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !atomicRefusal.isEmpty(); }, "save over the atomically replaced workspace is refused");
	check(bytes("панель-1.xml") == atomicBytes, "the replacement bytes are never overwritten");

	// External deletion: nothing is recreated, the missing-variant message shows.
	second.openWorkspace(absolute("панель-1.xml"), true);
	check(QFile(QStringLiteral("панель-1.xml")).remove(), "external deletion");
	QString missingText;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &missingText}}));
	menuAction(second, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !missingText.isEmpty(); }, "save of the externally deleted workspace is refused");
	check(!QFileInfo::exists(QStringLiteral("панель-1.xml")), "nothing recreated after the external deletion");
	check(missingText == localized(
		"The workspace file was removed outside the editor. It was not recreated. Use Save As to save the workspace under a different name.",
		"Файл рабочей области был удалён вне редактора. Он не воссоздан. Используйте «Сохранить как», чтобы записать рабочую область под другим именем."),
		"localized missing-variant refusal: " + missingText);

	// Symlinks: saving through a link writes the target and keeps the link a
	// link; retargeting the link is a refusal that protects the new target.
	{
		QFile real(QStringLiteral("настоящая.xml"));
		check(real.open(QIODevice::WriteOnly) && real.write(original) == original.size(), "symlink target seeded");
	}
	check(QFile::link(QStringLiteral("настоящая.xml"), QStringLiteral("ссылка.xml")), "symlink created");
	check(first.openWorkspace(absolute("ссылка.xml"), true), "workspace opened through the symlink");
	renameProjectNode(first, QStringLiteral("Through link"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	QApplication::processEvents();
	check(!first.isDirty(), "save through the symlink succeeds");
	check(QFileInfo(QStringLiteral("ссылка.xml")).isSymLink(), "the symlink entry itself is preserved");
	check(bytes(QStringLiteral("настоящая.xml")).contains("Through link"), "the target received the save");
	{
		QFile foreign(QStringLiteral("чужая.xml"));
		check(foreign.open(QIODevice::WriteOnly) && foreign.write("foreign") == 7, "foreign target seeded");
	}
	check(QFile(QStringLiteral("ссылка.xml")).remove() && QFile::link(QStringLiteral("чужая.xml"), QStringLiteral("ссылка.xml")), "symlink retargeted externally");
	renameProjectNode(first, QStringLiteral("After retarget"));
	QString linkRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &linkRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !linkRefusal.isEmpty(); }, "save after symlink retargeting is refused");
	check(bytes(QStringLiteral("чужая.xml")) == "foreign", "the foreign new target is never written");
	check(QFileInfo(QStringLiteral("ссылка.xml")).isSymLink(), "the retargeted symlink itself is untouched");

	// A change made while the overwrite confirmation of Save a Copy As is
	// shown: the confirmed bytes are never overwritten — exact refusal.
	{
		QFile target(QStringLiteral("during.nppwsp"));
		check(target.open(QIODevice::WriteOnly) && target.write("confirmed-one") == 13, "overwrite target planted");
	}
	auto state = std::make_shared<std::pair<int, QString>>(0, QString());
	// The chooser is driven through the proven stable-prefill machinery; only
	// the confirmation/refusal pair is answered here. The interference is
	// written synchronously before the overwrite click — exactly while the
	// user would be reading the prompt.
	driveFileDialog({}, true, "during-confirmation copy chooser", [](QFileDialog &dialog, QLineEdit &edit) {
		dialog.selectNameFilter(NppUiLanguage::port("project.all-files-filter"));
		typeFileNameKeys(&edit, QStringLiteral("during"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	auto confirmed = std::make_shared<bool>(false);
	auto *driver = new QTimer(qApp);
	QObject::connect(driver, &QTimer::timeout, qApp, [state, confirmed, driver] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box)
			return;
		if (box->objectName() == QStringLiteral("workspaceOverwriteConfirm") && !*confirmed)
		{
			*confirmed = true;
			QFile target(QStringLiteral("during.nppwsp"));
			if (!target.open(QIODevice::WriteOnly) || target.write("changed-during-confirm") != 22)
				qFatal("interference write failed");
			target.close();
			for (auto *button : box->buttons())
				if (box->buttonRole(button) == QMessageBox::AcceptRole)
				{
					button->click();
					return;
				}
			qFatal("overwrite confirm misses the accept button");
		}
		if (box->objectName() == QStringLiteral("workspaceSaveRefused"))
		{
			state->second = box->text();
			box->button(QMessageBox::Ok)->click();
			driver->stop();
		}
	});
	driver->start(15);
	check(!first.saveWorkspaceAs(true), "copy-as refused: the target changed while the confirmation was shown");
	driver->stop();
	driver->deleteLater();
	check(state->second == localized(
		"The workspace file was changed or replaced outside the editor. It was left unchanged. Use Save As to save the workspace under a different name.",
		"Файл рабочей области был изменён или заменён вне редактора. Он оставлен без изменений. Используйте «Сохранить как», чтобы записать рабочую область под другим именем."),
		"during-confirmation refusal message");
	check(bytes(QStringLiteral("during.nppwsp")) == "changed-during-confirm", "the interference bytes are never overwritten");
	// The drafts proven to survive are consciously discarded for a clean exit.
	first.newWorkspace();
	second.newWorkspace();
	closeWindow(window);
}


// Stage 92a: the overwrite base must be the revision of exactly the parsed or
// written bytes — never of whatever happens to be at the path afterwards.
void exerciseWorkspaceRace(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();

	// 1. The file is replaced inside the synchronous rowsInserted of the tree
	// publication during Reload. The base must stay the revision of the parsed
	// bytes, so the following save is refused instead of adopting foreign content.
	check(first.openWorkspace(absolute("панель-1.xml"), true), "race fixture loaded");
	const QByteArray external = "<NotepadPlus>\n    <Project name=\"Inserted external\">\n        <File name=\"ext.rs\" />\n    </Project>\n</NotepadPlus>\n";
	auto fired = std::make_shared<bool>(false);
	const QMetaObject::Connection hook = QObject::connect(first.tree()->model(), &QAbstractItemModel::rowsInserted, qApp,
		[fired, external](const QModelIndex &, int, int) {
			if (*fired)
				return;
			*fired = true;
			QSaveFile victim(QStringLiteral("панель-1.xml"));
			if (!victim.open(QIODevice::WriteOnly) || victim.write(external) != external.size() || !victim.commit())
				qFatal("rowsInserted interference write failed");
		});
	check(menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).isEnabled(), "reload command present");
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).trigger();
	QApplication::processEvents();
	QObject::disconnect(hook);
	check(*fired, "the interference fired inside the tree publication");
	check(first.tree()->root()->child(0)->text(0) == QString::fromUtf8("Проект один"), "the tree shows the parsed bytes, not the replacement");
	check(bytes("панель-1.xml") == external, "the replacement is on disk");
	renameProjectNode(first, QStringLiteral("After insert race"));
	QString insertRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &insertRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !insertRefusal.isEmpty(); }, "save after the rowsInserted replacement is refused");
	check(bytes("панель-1.xml") == external, "the replacement bytes survive the refused save");

	// A failed open — here a truncation to broken XML — never destroys the
	// previous tree, the previous base or the workspace path.
	check(first.openWorkspace(absolute("панель-1.xml"), true), "reloaded for the broken-xml check");
	{
		QFile victim(QStringLiteral("панель-1.xml"));
		check(victim.open(QIODevice::WriteOnly | QIODevice::Truncate) && victim.write("<NotepadPlus><Project name=") > 0, "broken xml written");
	}
	QString brokenOpenError;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::Ok, &brokenOpenError}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).trigger();
	waitFor([&] { return !brokenOpenError.isEmpty(); }, "the broken-xml reload reports the open failure");
	check(brokenOpenError.contains(localized("The workspace could not be opened.", "Не удалось открыть рабочую область.")),
		"the broken file is an open failure, not a missing one: " + brokenOpenError);
	check(first.tree()->root()->child(0)->text(0) == QString::fromUtf8("Inserted external"), "the previous tree survives the failed reload");
	check(first.workspaceFilePath() == absolute("панель-1.xml"), "the path survives the failed reload");
	renameProjectNode(first, QStringLiteral("Tree intact"));
	QString brokenRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &brokenRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !brokenRefusal.isEmpty(); }, "save after the failed reload is refused — base not adopted from broken bytes");

	// 2. Save a Copy As onto the workspace file itself: exactly one overwrite
	// confirmation, the write succeeds, the base follows the written bytes —
	// the path is not switched and the dirty flag is not cleared.
	check(first.openWorkspace(absolute("собственная.nppwsp"), true), "own-file fixture loaded");
	renameProjectNode(first, QStringLiteral("Self copy"));
	driveFileDialog({}, true, "copy-as onto the workspace file itself", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QString::fromUtf8("собственная"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	int overwriteCount = 0;
	// The confirm uses custom AcceptRole buttons, not standard buttons — answer directly.
	auto *confirmDriver = new QTimer(qApp);
	QObject::connect(confirmDriver, &QTimer::timeout, qApp, [confirmDriver, &overwriteCount] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box || box->objectName() != QStringLiteral("workspaceOverwriteConfirm"))
			return;
		++overwriteCount;
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::AcceptRole)
			{
				button->click();
				confirmDriver->stop();
				confirmDriver->deleteLater();
				return;
			}
		qFatal("overwrite confirm misses the accept button");
	});
	confirmDriver->start(15);
	check(first.saveWorkspaceAs(true), "copy-as onto the own file succeeds");
	check(overwriteCount == 1, "exactly one overwrite confirmation for the own-file copy");
	check(first.isDirty(), "copy-as never clears the dirty flag");
	check(first.workspaceFilePath() == absolute("собственная.nppwsp"), "copy-as never switches the path");
	// The following plain save must succeed because the base was advanced:
	// any modal refusal here fails the waitFor timeout.
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	QTimer::singleShot(0, [] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			qFatal("unexpected refusal after own-file copy: %s", qPrintable(box->text()));
	});
	waitFor([&] { return !first.isDirty(); }, "plain save after the own-file copy succeeds");
	check(bytes("собственная.nppwsp").contains("Self copy"), "the written bytes are the panel content");

	// 3. The same write through a retargeted symlink must NOT advance the base:
	// the bytes land in a different file than the one this panel opened.
	{
		QFile seed(QStringLiteral("цель-копии.xml"));
		const QByteArray valid = "<NotepadPlus>\n    <Project name=\"Link target\">\n        <File name=\"x.rs\" />\n    </Project>\n</NotepadPlus>\n";
		check(seed.open(QIODevice::WriteOnly) && seed.write(valid) == valid.size(), "link target seeded");
	}
	{
		QFile other(QStringLiteral("другая-цель.xml"));
		const QByteArray valid = "<NotepadPlus>\n    <Project name=\"Other target\">\n        <File name=\"y.rs\" />\n    </Project>\n</NotepadPlus>\n";
		check(other.open(QIODevice::WriteOnly) && other.write(valid) == valid.size(), "other target seeded");
	}
	check(QFile::link(QStringLiteral("цель-копии.xml"), QStringLiteral("связь.nppwsp")), "copy symlink created");
	check(first.openWorkspace(absolute("связь.nppwsp"), true), "workspace opened through the copy symlink");
	check(QFile(QStringLiteral("связь.nppwsp")).remove() && QFile::link(QStringLiteral("другая-цель.xml"), QStringLiteral("связь.nppwsp")), "copy symlink retargeted");
	renameProjectNode(first, QStringLiteral("Link copy"));
	driveFileDialog({}, true, "copy-as onto the retargeted symlink", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QString::fromUtf8("связь"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	auto *linkConfirmDriver = new QTimer(qApp);
	QObject::connect(linkConfirmDriver, &QTimer::timeout, qApp, [linkConfirmDriver] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box || box->objectName() != QStringLiteral("workspaceOverwriteConfirm"))
			return;
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::AcceptRole)
			{
				button->click();
				linkConfirmDriver->stop();
				linkConfirmDriver->deleteLater();
				return;
			}
		qFatal("overwrite confirm misses the accept button");
	});
	linkConfirmDriver->start(15);
	check(first.saveWorkspaceAs(true), "copy-as onto the retargeted link still writes what the user confirmed");
	check(bytes("другая-цель.xml").contains("Link copy"), "the confirmed write landed in the new target");
	QString linkCopyRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &linkCopyRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !linkCopyRefusal.isEmpty(); }, "base not advanced through the retargeted link: plain save refused");

	// 4. Save As with switching: the base follows the new path and the next
	// plain save succeeds without any prompt.
	check(first.openWorkspace(absolute("панель-2.xml"), true), "second fixture loaded");
	renameProjectNode(first, QStringLiteral("Switch draft"));
	driveFileDialog({}, true, "save as with switching", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QString::fromUtf8("переход-новый"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	check(first.saveWorkspaceAs(false), "save as to a fresh path succeeds");
	check(first.workspaceFilePath() == absolute("переход-новый.nppwsp"), "save as switches the workspace path");
	check(!first.isDirty(), "save as clears the dirty flag");
	renameProjectNode(first, QStringLiteral("After switch"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	QTimer::singleShot(0, [] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			qFatal("unexpected refusal after save-as switch: %s", qPrintable(box->text()));
	});
	waitFor([&] { return !first.isDirty(); }, "plain save after the switch succeeds");
	check(bytes("переход-новый.nppwsp").contains("After switch"), "the new path carries the edit");

	// 5. A dangling symlink: the save is refused and nothing is created —
	// neither the missing target nor a regular file at the link.
	// Open through a valid link first, then break it.
	QFile::remove(QStringLiteral("висячая-цель.xml"));
	QFile::remove(QStringLiteral("висячая.xml"));
	{
		QFile seed(QStringLiteral("живая-цель.xml"));
		const QByteArray valid = "<NotepadPlus>\n    <Project name=\"Live target\">\n        <File name=\"z.rs\" />\n    </Project>\n</NotepadPlus>\n";
		check(seed.open(QIODevice::WriteOnly) && seed.write(valid) == valid.size(), "live target seeded");
	}
	QFile::remove(QStringLiteral("висячая.xml"));
	check(QFile::link(QStringLiteral("живая-цель.xml"), QStringLiteral("висячая.xml")), "live symlink created");
	check(first.openWorkspace(absolute("висячая.xml"), true), "workspace opened through the live link");
	check(QFile(QStringLiteral("висячая.xml")).remove() && QFile::link(QStringLiteral("висячая-цель.xml"), QStringLiteral("висячая.xml")),
		"link retargeted to a missing file");
	renameProjectNode(first, QStringLiteral("Dangling draft"));
	QString danglingRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &danglingRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !danglingRefusal.isEmpty(); }, "save through the dangling symlink is refused");
	check(!QFileInfo::exists(QStringLiteral("висячая-цель.xml")), "the missing target is not created");
	check(QFileInfo(QStringLiteral("висячая.xml")).isSymLink(), "the dangling symlink itself is untouched");

	// 7. The parse must reach EndDocument: trailing whitespace and comments
	// are fine, a second document or trailing text is corruption — the reload
	// fails with the open-failure message, never the "not found" one, and
	// neither the tree, the draft nor the base is sacrificed.
	{
		const QByteArray valid = "<NotepadPlus>\n    <Project name=\"Trailing ok\">\n        <File name=\"t.rs\" />\n    </Project>\n</NotepadPlus>\n<!-- осмысленный комментарий -->  \n  \n";
		QFile seed(QStringLiteral("хвост.xml"));
		check(seed.open(QIODevice::WriteOnly) && seed.write(valid) == valid.size(), "trailing-whitespace fixture");
	}
	check(first.openWorkspace(absolute("хвост.xml"), true), "trailing whitespace and a comment stay legitimate");
	check(first.tree()->root()->child(0)->text(0) == QStringLiteral("Trailing ok"), "legitimate trailing content parsed");
	const QByteArray secondDoc = "<NotepadPlus>\n    <Project name=\"First doc\">\n        <File name=\"a.rs\" />\n    </Project>\n</NotepadPlus>\n<NotepadPlus>\n    <Project name=\"Second doc\">\n    </Project>\n</NotepadPlus>\n";
	{
		QFile victim(QStringLiteral("хвост.xml"));
		check(victim.open(QIODevice::WriteOnly | QIODevice::Truncate) && victim.write(secondDoc) == secondDoc.size(), "second document written");
	}
	renameProjectNode(first, QStringLiteral("Draft before corrupt reload"));
	QString corruptError;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{
		{{}, QMessageBox::Yes, nullptr},
		{{}, QMessageBox::Ok, &corruptError}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).trigger();
	waitFor([&] { return !corruptError.isEmpty(); }, "reload of the two-document file reports the parse failure");
	check(corruptError.contains(localized("The workspace could not be opened.", "Не удалось открыть рабочую область.")),
		"the open-failure message, never the not-found one: " + corruptError);
	check(!corruptError.contains(localized("Cannot find the file to reload", "Не удается найти файл для перезагрузки")),
		"a corrupt file is never reported as missing");
	check(first.isDirty() && first.tree()->root()->child(0)->text(0) == QStringLiteral("Draft before corrupt reload"),
		"the draft and the tree survive the failed reload");
	check(bytes("хвост.xml") == secondDoc, "the corrupt file is untouched");
	QString corruptSaveRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &corruptSaveRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !corruptSaveRefusal.isEmpty(); }, "save after the failed corrupt reload is refused — base not adopted");
	check(bytes("хвост.xml") == secondDoc, "the corrupt bytes survive the refused save");
	// Trailing non-empty text is corruption exactly like a second document.
	{
		const QByteArray texty = "<NotepadPlus>\n    <Project name=\"Text tail\">\n    </Project>\n</NotepadPlus>\nпосторонний текст\n";
		QFile victim(QStringLiteral("хвост.xml"));
		check(victim.open(QIODevice::WriteOnly | QIODevice::Truncate) && victim.write(texty) == texty.size(), "trailing text written");
	}
	check(!first.openWorkspace(absolute("хвост.xml"), true), "trailing text is rejected");
	check(first.tree()->root()->child(0)->text(0) == QStringLiteral("Draft before corrupt reload"), "tree still intact after the text rejection");

	// 8. A FIFO is never read: the open fails fast instead of blocking the
	// panel on a writer that may never come.
	check(::mkfifo("труба.xml", 0600) == 0, "fifo created");
	{
		QElapsedTimer timer;
		timer.start();
		check(!first.openWorkspace(absolute("труба.xml"), true), "fifo is never opened as a workspace");
		check(timer.elapsed() < 2000, "fifo open fails fast, no blocking");
	}

	// 9. Save As onto a dangling symlink: refusal, the missing target is not
	// created and the link itself stays a link.
	QFile::remove(QStringLiteral("цель-saveas.xml"));
	QFile::remove(QStringLiteral("сломанная.nppwsp"));
	check(QFile::link(QStringLiteral("цель-saveas.xml"), QStringLiteral("сломанная.nppwsp")), "dangling save-as link created");
	driveFileDialog({}, true, "save as onto a dangling symlink", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QString::fromUtf8("сломанная"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	QString danglingSaveAsRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &danglingSaveAsRefusal}}));
	check(!first.saveWorkspaceAs(false), "save as onto the dangling symlink is refused");
	waitFor([&] { return !danglingSaveAsRefusal.isEmpty(); }, "dangling save-as refusal surfaced");
	check(!QFileInfo::exists(QStringLiteral("цель-saveas.xml")), "the dangling target is not created");
	check(QFileInfo(QStringLiteral("сломанная.nppwsp")).isSymLink(), "the dangling link itself is untouched");

	// 10. Two consecutive successful saves after the recovery: the base
	// follows each write, so the second save needs no confirmation either.
	check(first.openWorkspace(absolute("хвост.xml"), true) == false, "corrupt fixture still rejected");
	{
		const QByteArray valid = "<NotepadPlus>\n    <Project name=\"Recovered twice\">\n        <File name=\"r.rs\" />\n    </Project>\n</NotepadPlus>\n";
		QFile seed(QStringLiteral("хвост.xml"));
		check(seed.open(QIODevice::WriteOnly | QIODevice::Truncate) && seed.write(valid) == valid.size(), "recovery fixture reseeded");
	}
	check(first.openWorkspace(absolute("хвост.xml"), true), "recovery fixture loads");
	renameProjectNode(first, QStringLiteral("First write"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !first.isDirty(); }, "first consecutive save succeeds");
	check(bytes("хвост.xml").contains("First write"), "first write landed");
	renameProjectNode(first, QStringLiteral("Second write"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !first.isDirty(); }, "second consecutive save succeeds without any confirmation");
	check(bytes("хвост.xml").contains("Second write"), "second write landed");

	// 11. Identity alongside content: an atomic replacement carrying the very
	// same bytes is still a different file — foreign permissions, ownership
	// and hardlink relations the panel never approved — and the save is
	// refused. A plain chmod touches neither the inode nor the content and
	// must never become a false refusal.
	check(first.openWorkspace(absolute("тождество.xml"), true), "identity fixture loaded");
	const QByteArray identical = bytes("тождество.xml");
	{
		QFile staging(QStringLiteral("тождество.xml.tmp"));
		check(staging.open(QIODevice::WriteOnly) && staging.write(identical) == identical.size(), "identical staging written");
	}
	check(::rename("тождество.xml.tmp", "тождество.xml") == 0, "atomic same-bytes replacement over the workspace");
	renameProjectNode(first, QStringLiteral("Identity draft"));
	QString identityRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &identityRefusal}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !identityRefusal.isEmpty(); }, "save after the same-bytes atomic replacement is refused — foreign inode");
	check(bytes("тождество.xml") == identical, "the same-bytes replacement is never overwritten");
	// Recovery through Reload, then the chmod probe: ctime changes, the inode
	// and the content do not — the save must write.
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::Yes, nullptr}}));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_RELOADWS).trigger();
	waitFor([&] { return !first.isDirty(); }, "reload adopts the identical replacement");
	check(::chmod(QFile::encodeName(absolute("тождество.xml")).constData(), 0600) == 0, "chmod applied");
	renameProjectNode(first, QStringLiteral("After chmod"));
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !first.isDirty(); }, "save after a plain chmod succeeds — same inode, same content");
	check(bytes("тождество.xml").contains("After chmod"), "the chmod probe write landed");
	check(::chmod(QFile::encodeName(absolute("тождество.xml")).constData(), 0644) == 0, "chmod restored");

	// 12./13. CustomFileDialog.cpp:888-896 of the original: the folder visited
	// in the dialog lands in the remember-last memory right after the dialog
	// closes — a refused write never takes it back, and the memory carries the
	// folder, never the typed file name. Both Save As and Save a Copy As.
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	settings.setValue(QStringLiteral("DefaultDir/openSaveDir"), 1);
	settings.sync();
	check(QDir().mkpath(QStringLiteral("другая-папка")), "the other folder created");
	const auto visitMemoryProbe = [&](const QString &targetName, bool copy, const char *what) {
		const QByteArray planted = "<NotepadPlus>\n    <Project name=\"Planted\">\n    </Project>\n</NotepadPlus>\n";
		{
			QFile seed(QStringLiteral("другая-папка/") + targetName + QStringLiteral(".nppwsp"));
			check(seed.open(QIODevice::WriteOnly) && seed.write(planted) == planted.size(), "overwrite target planted in the other folder");
		}
		const auto navigated = std::make_shared<bool>(false);
		const auto typed = std::make_shared<bool>(false);
		driveFileDialog({}, true, what, [navigated, typed, targetName](QFileDialog &dialog, QLineEdit &edit) {
			if (!*navigated)
			{
				dialog.setDirectory(QDir::current().absoluteFilePath(QStringLiteral("другая-папка")));
				QApplication::processEvents();
				*navigated = true;
				return false;
			}
			if (dialog.directory().absolutePath() != QDir::current().absoluteFilePath(QStringLiteral("другая-папка")))
				return false; // the navigation has not landed yet
			if (!*typed)
			{
				dialog.selectNameFilter(NppUiLanguage::port("project.all-files-filter"));
				typeFileNameKeys(&edit, targetName);
				*typed = true;
				return false;
			}
			QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
			return true;
		});
		const auto confirmed = std::make_shared<bool>(false);
		const auto refusal = std::make_shared<QString>();
		auto *driver = new QTimer(qApp);
		QObject::connect(driver, &QTimer::timeout, qApp, [confirmed, refusal, driver, targetName] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box)
				return;
			if (box->objectName() == QStringLiteral("workspaceOverwriteConfirm") && !*confirmed)
			{
				*confirmed = true;
				QFile victim(QStringLiteral("другая-папка/") + targetName + QStringLiteral(".nppwsp"));
				if (!victim.open(QIODevice::WriteOnly) || victim.write("interference-during-confirm") != 27)
					qFatal("visit-memory interference write failed");
				victim.close();
				for (auto *button : box->buttons())
					if (box->buttonRole(button) == QMessageBox::AcceptRole)
					{
						button->click();
						return;
					}
				qFatal("overwrite confirm misses the accept button");
			}
			if (box->objectName() == QStringLiteral("workspaceSaveRefused"))
			{
				*refusal = box->text();
				box->button(QMessageBox::Ok)->click();
				driver->stop();
			}
		});
		driver->start(15);
		check(!first.saveWorkspaceAs(copy), copy ? "copy-as refused after the during-confirmation interference"
			: "save as refused after the during-confirmation interference");
		driver->stop();
		driver->deleteLater();
		check(!refusal->isEmpty(), "the refusal surfaced");
		settings.sync();
		check(QDir::cleanPath(settings.value(QStringLiteral("DefaultDir/lastUsedDir")).toString()) ==
			QDir::cleanPath(QDir::current().absoluteFilePath(QStringLiteral("другая-папка"))),
			"the visited folder is remembered despite the refused write — the folder, not the file path");
	};
	check(first.openWorkspace(absolute("панель-2.xml"), true), "visit-memory fixture loaded");
	renameProjectNode(first, QStringLiteral("Visit draft"));
	const auto beforeAs = first.workspaceFilePath();
	visitMemoryProbe(QStringLiteral("цель-as"), false, "save-as chooser visiting another folder");
	check(first.isDirty() && first.workspaceFilePath() == beforeAs, "the refused save as keeps the draft and the path");
	visitMemoryProbe(QStringLiteral("цель-копия"), true, "copy chooser visiting another folder");
	check(first.isDirty() && first.workspaceFilePath() == beforeAs, "the refused copy as keeps the draft and the path");

	// 14. Save a Copy As onto a hardlink alias of the workspace file: the
	// atomic write separates the alias into a fresh inode, the original keeps
	// its identity and bytes — the following plain save must not false-refuse.
	check(first.openWorkspace(absolute("жесткая.xml"), true), "hardlink fixture loaded");
	const QByteArray hardOriginal = bytes("жесткая.xml");
	QFile::remove(QStringLiteral("алиас-копия.nppwsp"));
	// QFile::link is a symbolic link on this Qt build — the hardlink this
	// scenario needs comes from the bare syscall.
	check(::link("жесткая.xml", "алиас-копия.nppwsp") == 0, "hardlink alias created");
	renameProjectNode(first, QStringLiteral("Hardlink draft"));
	driveFileDialog({}, true, "copy-as onto the hardlink alias", [](QFileDialog &dialog, QLineEdit &edit) {
		dialog.selectNameFilter(NppUiLanguage::port("project.all-files-filter"));
		typeFileNameKeys(&edit, QString::fromUtf8("алиас-копия"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	auto *hardConfirmDriver = new QTimer(qApp);
	QObject::connect(hardConfirmDriver, &QTimer::timeout, qApp, [hardConfirmDriver] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box || box->objectName() != QStringLiteral("workspaceOverwriteConfirm"))
			return;
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::AcceptRole)
			{
				button->click();
				hardConfirmDriver->stop();
				hardConfirmDriver->deleteLater();
				return;
			}
		qFatal("overwrite confirm misses the accept button");
	});
	hardConfirmDriver->start(15);
	check(first.saveWorkspaceAs(true), "copy-as onto the hardlink alias succeeds");
	check(bytes(QStringLiteral("алиас-копия.nppwsp")).contains("Hardlink draft"), "the alias carries the draft");
	check(bytes("жесткая.xml") == hardOriginal, "the original inode is untouched by the aliased copy");
	struct stat aliasStat {}, originalHardStat {};
	check(::stat("алиас-копия.nppwsp", &aliasStat) == 0 && ::stat(QFile::encodeName(absolute("жесткая.xml")).constData(), &originalHardStat) == 0 &&
		(aliasStat.st_dev != originalHardStat.st_dev || aliasStat.st_ino != originalHardStat.st_ino), "the write separated the hardlink into a fresh inode");
	menuAction(first, "projectWorkspaceMenu", IDM_PROJECT_SAVEWS).trigger();
	waitFor([&] { return !first.isDirty(); }, "plain save after the hardlink-alias copy succeeds — no false refusal");
	check(bytes("жесткая.xml").contains("Hardlink draft"), "the plain save landed in the original");

		// 6. Yes at the close prompt hits the same protection: the refused save
	// aborts the close and the window — with the draft — survives.
	check(first.openWorkspace(absolute("закрытие.xml"), true), "close fixture loaded");
	const QByteArray closeExternal = "<NotepadPlus>\n    <Project name=\"Close external\">\n        <File name=\"c.rs\" />\n    </Project>\n</NotepadPlus>\n";
	{
		QFile victim(QStringLiteral("закрытие.xml"));
		check(victim.open(QIODevice::WriteOnly | QIODevice::Truncate) && victim.write(closeExternal) == closeExternal.size(), "close external rewrite");
	}
	renameProjectNode(first, QStringLiteral("Close draft"));
	QString closeRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{
		{{}, QMessageBox::Yes, nullptr},
		{QStringLiteral("workspaceSaveRefused"), QMessageBox::Ok, &closeRefusal}}));
	check(!window.close(), "the close is aborted by the refused save");
	waitFor([&] { return !closeRefusal.isEmpty(); }, "refusal surfaced through the close prompt");
	check(bytes("закрытие.xml") == closeExternal, "close-prompt refusal never overwrites");
	check(first.isDirty() && first.tree()->root()->child(0)->text(0) == QStringLiteral("Close draft"), "the draft survives the aborted close");
	first.newWorkspace();
	closeWindow(window);
}

// Stage 94: the file-path relocalizer dialog reads its caption and buttons
// from the catalog at dialog time. Verified through the real QAction of the
// file menu and the true modal dialog: the localized strings, cancel keeping
// the XML/dirty/path untouched, accept changing the node, Enter/Esc behaviour
// and a cyrillic path round-trip through save and reload — the files on disk
// are never touched by the dialog.
void exerciseFileRelocalizer(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();
	check(first.openWorkspace(absolute("relocalize.xml"), true), "fixture workspace loaded");
	check(!first.isDirty(), "clean after loading");
	const QByteArray xmlBefore = bytes("relocalize.xml");
	const QByteArray sourceBefore = bytes("переезд.rs");
	check(!sourceBefore.isEmpty(), "source file seeded");
	auto *project = first.tree()->root()->child(0);
	check(project && project->childCount() > 0, "fixture has nodes");
	QTreeWidgetItem *fileNode = nullptr;
	for (int child = 0; child < project->childCount(); ++child)
		if (ProjectTree::kind(project->child(child)) == ProjectTree::File)
			fileNode = project->child(child);
	check(fileNode, "fixture has a file node");
	const QString originalPath = fileNode->data(0, ProjectTree::PathRole).toString();
	check(originalPath.contains(QStringLiteral("переезд.rs")), "file node carries the seeded path");
	first.tree()->setCurrentItem(fileNode);

	auto *fileMenu = first.findChild<QMenu *>(QStringLiteral("projectFileMenu"));
	check(fileMenu, "file menu exists");
	QAction *modify = nullptr;
	for (auto *action : fileMenu->actions())
		if (action->data().toInt() == IDM_PROJECT_MODIFYFILEPATH)
			modify = action;
	check(modify, "the modify-file-path QAction exists in the file menu");

	const auto title = localized("Modify File Path", "Изменить Путь Файла");
	const auto okText = localized("OK", "О&К"), cancelText = localized("Cancel", "&Отмена");
	const auto inspect = [&](QDialog &dialog, QPushButton *&ok, QPushButton *&cancel) {
		check(dialog.objectName() == QStringLiteral("projectFileRelocalizer"), "relocalizer object name");
		check(dialog.windowTitle() == title, "dialog caption is the localized menu caption of the command");
		QList<QPushButton *> buttons = dialog.findChildren<QPushButton *>();
		ok = cancel = nullptr;
		for (auto *button : buttons)
		{
			if (button->text() == okText)
				ok = button;
			if (button->text() == cancelText)
				cancel = button;
		}
		check(ok && cancel, "both buttons carry the localized common captions");
		check(buttons.size() == 2, "exactly the two buttons");
		check(ok->isDefault(), "OK stays the default button — Enter accepts");
	};

	// Cancel through a real Escape: the XML bytes, the dirty flag and the
	// node path are exactly as before, the dialog never touches the disk.
	bool cancelChecked = false;
	QTimer::singleShot(0, [&cancelChecked, &inspect] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "relocalizer modal appears for the cancel round");
		QPushButton *ok = nullptr, *cancel = nullptr;
		inspect(*dialog, ok, cancel);
		key(*dialog, Qt::Key_Escape);
		cancelChecked = true;
	});
	modify->trigger();
	QApplication::processEvents();
	waitFor([&] { return cancelChecked; }, "cancel round drove the dialog");
	check(fileNode->data(0, ProjectTree::PathRole).toString() == originalPath, "cancel keeps the node path");
	check(!first.isDirty(), "cancel keeps the dirty flag");
	check(bytes("relocalize.xml") == xmlBefore, "cancel keeps the XML byte for byte");

	// Accept through a real Return on the line edit: the node retargets to the
	// typed cyrillic path, the workspace goes dirty — and the disk files stay.
	bool acceptChecked = false;
	const QString target = absolute(QStringLiteral("перенесённый.rs"));
	QTimer::singleShot(0, [&acceptChecked, &inspect, target] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "relocalizer modal appears for the accept round");
		QPushButton *ok = nullptr, *cancel = nullptr;
		inspect(*dialog, ok, cancel);
		auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("projectFilePathEdit"));
		check(edit, "path edit exists");
		edit->setText(target);
		key(*edit, Qt::Key_Return);
		acceptChecked = true;
	});
	modify->trigger();
	QApplication::processEvents();
	waitFor([&] { return acceptChecked && fileNode->data(0, ProjectTree::PathRole).toString() == target; }, "accept retargets the node");
	check(fileNode->text(0) == QStringLiteral("перенесённый.rs"), "node text follows the file name of the new path");
	check(fileNode->toolTip(0) == target, "node tooltip follows the new path");
	check(first.isDirty(), "accept marks the workspace dirty");
	check(bytes("переезд.rs") == sourceBefore, "the original file is never touched");
	check(bytes("relocalize.xml") == xmlBefore, "the XML is not written before a save");

	// Save writes the cyrillic path, a reload reads it back.
	check(first.saveWorkspace(), "workspace saves after the retarget");
	const QByteArray saved = bytes("relocalize.xml");
	check(saved.contains(QStringLiteral("перенесённый.rs").toUtf8()), "the cyrillic path lands in the XML");
	check(!saved.contains("ProjectManager"), "no chrome leaks into the data");
	first.newWorkspace();
	check(first.openWorkspace(absolute("relocalize.xml"), true), "reload after the save");
	auto *projectAfter = first.tree()->root()->child(0);
	QTreeWidgetItem *fileAfter = nullptr;
	for (int child = 0; child < projectAfter->childCount(); ++child)
		if (ProjectTree::kind(projectAfter->child(child)) == ProjectTree::File)
			fileAfter = projectAfter->child(child);
	check(fileAfter && fileAfter->data(0, ProjectTree::PathRole).toString() == target, "the cyrillic path reads back after reload");
	check(fileAfter && fileAfter->text(0) == QStringLiteral("перенесённый.rs"), "the node name reads back");
	closeWindow(window);
}

// Stage 95: the tree commands of the project panel end to end through the
// real menu QActions — new workspace, add project, new folder, rename, add
// selected files, add from a directory (nested file, hidden directory, one
// link back to an ancestor), cancel, delete with refusal and confirmation,
// save and reopen. The recursive addition must not follow the ancestor link
// around in circles: the link is skipped whole, without a phantom node.
void completeInlineEdit(ProjectPanel &panel, const QString &name, QTreeWidgetItem *node, const char *what)
{
	waitFor([&] { return !panel.tree()->findChildren<QLineEdit *>().isEmpty(); }, what);
	auto editors = panel.tree()->findChildren<QLineEdit *>();
	editors.first()->setText(name);
	editors.first()->setFocus();
	QApplication::processEvents();
	QFocusEvent focusOut(QEvent::FocusOut, Qt::OtherFocusReason);
	QApplication::sendEvent(editors.first(), &focusOut);
	panel.tree()->setFocus();
	QApplication::processEvents();
	waitFor([&] { return node->text(0) == name; }, what);
}

QAction *projectCommand(ProjectPanel &panel, const char *menuName, int id)
{
	auto *menu = panel.findChild<QMenu *>(QString::fromLatin1(menuName));
	check(menu, QStringLiteral("menu %1 exists").arg(menuName));
	for (auto *action : menu->actions())
		if (action->data().toInt() == id)
			return action;
	check(false, QStringLiteral("command %1 in %2").arg(id).arg(menuName));
	return nullptr;
}

void exerciseProjectTree(QMainWindow &window)
{
	auto &first = panel(window, 1);
	command(window, IDM_VIEW_PROJECT_PANEL_1).trigger();
	QApplication::processEvents();

	// New workspace and a new project, all through the real actions. Both
	// creation commands open the inline rename right away — naming them here
	// is the rename coverage of the scenario.
	projectCommand(first, "projectWorkspaceMenu", IDM_PROJECT_NEWWS)->trigger();
	check(!first.isDirty() && first.workspaceFilePath().isEmpty(), "new workspace is clean and untitled");
	projectCommand(first, "projectWorkspaceMenu", IDM_PROJECT_NEWPROJECT)->trigger();
	auto *root = first.tree()->root();
	check(root && root->childCount() == 1, "project node created");
	auto *project = root->child(0);
	completeInlineEdit(first, QStringLiteral("Проект связи"), project, "project inline rename completes");
	check(first.isDirty(), "project creation marks dirty");

	// New folder inside the project, then an explicit rename through the
	// folder-menu RENAME action.
	first.tree()->setCurrentItem(project);
	projectCommand(first, "projectProjectMenu", IDM_PROJECT_NEWFOLDER)->trigger();
	check(project->childCount() == 1, "folder node created");
	auto *folder = project->child(0);
	completeInlineEdit(first, QStringLiteral("Черновик"), folder, "folder inline rename completes");
	first.tree()->setCurrentItem(folder);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_RENAME)->trigger();
	completeInlineEdit(first, QStringLiteral("Код"), folder, "explicit rename command completes");

	// Add a selected file through the real picker, then cancel the picker —
	// the cancel adds nothing.
	driveFileDialog(absolute(QStringLiteral("источник/верх.rs")), false, "add files picker");
	first.tree()->setCurrentItem(folder);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_ADDFILES)->trigger();
	QApplication::processEvents();
	waitFor([&] { return folder->childCount() == 1; }, "picked file added");
	check(ProjectTree::kind(folder->child(0)) == ProjectTree::File && folder->child(0)->text(0) == QStringLiteral("верх.rs"), "file node carries the picked name");
	const int beforeCancel = folder->childCount();
	driveFileDialog({}, false, "add files cancel picker");
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_ADDFILES)->trigger();
	QApplication::processEvents();
	waitFor([&] { return !QApplication::activeModalWidget(); }, "cancel picker closed");
	check(folder->childCount() == beforeCancel, "cancelled picker adds nothing");

	// Add from a directory: the fixture holds a nested file in a plain
	// subdirectory, a hidden directory and one symlink back to an ancestor of
	// the branch. The hidden directory stays out, the link is skipped whole —
	// no phantom cycle node, no duplicates circling around.
	driveFileDialog(absolute(QStringLiteral("источник/набор")), false, "add from directory picker");
	first.tree()->setCurrentItem(folder);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_ADDFILESRECUSIVELY)->trigger();
	QApplication::processEvents();
	waitFor([&] { return folder->childCount() == 5; }, "directory content added — exact composition, nothing more");
	const auto names = [&](QTreeWidgetItem *node) {
		QStringList list;
		for (int child = 0; child < node->childCount(); ++child)
			list << node->child(child)->text(0);
		return list;
	};
	// The exact composition of the stage-95a fixture: the picked file, the
	// nested file, the explicit symlink to a regular file — as a file node —
	// the plain subdirectory and the INDEPENDENT alias of that same
	// subdirectory, which is not a cycle and must appear. Never nodes: the
	// hidden directory, the kit self-loop, the relative ancestor link inside
	// the subdirectory, the broken link and the FIFO.
	const auto folderNames = names(folder);
	check(folderNames.contains(QStringLiteral("вложен.rs")) && folderNames.contains(QStringLiteral("файл-ссылка")), "nested file and file symlink added");
	check(folderNames.contains(QStringLiteral("подкаталог")) && folderNames.contains(QStringLiteral("алиас-подкаталога")), "subdirectory and its independent alias both present");
	for (const auto &banned : {QStringLiteral(".скрытый"), QStringLiteral("обратно"), QStringLiteral("наверх"), QStringLiteral("битая-ссылка"), QStringLiteral("канал")})
		check(!folderNames.contains(banned), "banned entry never becomes a node");
	QTreeWidgetItem *sub = nullptr, *alias = nullptr;
	for (int child = 0; child < folder->childCount(); ++child)
	{
		if (folder->child(child)->text(0) == QStringLiteral("подкаталог"))
			sub = folder->child(child);
		if (folder->child(child)->text(0) == QStringLiteral("алиас-подкаталога"))
			alias = folder->child(child);
	}
	check(sub && ProjectTree::kind(sub) == ProjectTree::Folder, "plain subdirectory added as a folder");
	check(sub && sub->childCount() == 1 && sub->child(0)->text(0) == QStringLiteral("внутри.rs"), "subdirectory recursion adds exactly its file — the relative ancestor link skipped");
	check(alias && ProjectTree::kind(alias) == ProjectTree::Folder && alias->childCount() == 1 && alias->child(0)->text(0) == QStringLiteral("внутри.rs"),
		"independent alias recurses the same directory again — no global suppression");
	// The exact paths of the file nodes.
	QTreeWidgetItem *nestedFile = nullptr, *linkFile = nullptr;
	for (int child = 0; child < folder->childCount(); ++child)
	{
		if (folder->child(child)->text(0) == QStringLiteral("вложен.rs"))
			nestedFile = folder->child(child);
		if (folder->child(child)->text(0) == QStringLiteral("файл-ссылка"))
			linkFile = folder->child(child);
	}
	check(nestedFile && nestedFile->data(0, ProjectTree::PathRole).toString().endsWith(QStringLiteral("набор/вложен.rs")), "nested file carries its exact path");
	check(linkFile && linkFile->data(0, ProjectTree::PathRole).toString().endsWith(QStringLiteral("набор/файл-ссылка")), "file symlink node carries the link path");
	check(sub->child(0)->data(0, ProjectTree::PathRole).toString().endsWith(QStringLiteral("подкаталог/внутри.rs")), "subdirectory file exact path");
	check(alias->child(0)->data(0, ProjectTree::PathRole).toString().endsWith(QStringLiteral("алиас-подкаталога/внутри.rs")), "alias file exact path through the link");

	// Delete the picked file: refusal keeps it, confirmation removes it —
	// with the localized prompt text in both languages.
	const auto fileAsk = localized("Are you sure you want to remove this file", "Вы действительно хотите удалить этот файл");
	QTreeWidgetItem *picked = nullptr;
	for (int child = 0; child < folder->childCount(); ++child)
		if (folder->child(child)->text(0) == QStringLiteral("верх.rs"))
			picked = folder->child(child);
	check(picked, "picked file node present");
	QString fileRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::No, &fileRefusal}}));
	first.tree()->setCurrentItem(picked);
	projectCommand(first, "projectFileMenu", IDM_PROJECT_DELETEFILE)->trigger();
	waitFor([&] { return !fileRefusal.isEmpty(); }, "file delete refusal answered");
	check(fileRefusal.contains(fileAsk), "localized file-remove prompt");
	check(names(folder).contains(QStringLiteral("верх.rs")), "refusal keeps the file node");
	QString fileConfirm;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::Yes, &fileConfirm}}));
	first.tree()->setCurrentItem(picked);
	projectCommand(first, "projectFileMenu", IDM_PROJECT_DELETEFILE)->trigger();
	waitFor([&] { return !fileConfirm.isEmpty() && !names(folder).contains(QStringLiteral("верх.rs")); }, "file delete confirmation removes");
	check(!names(folder).contains(QStringLiteral("верх.rs")), "confirmed delete removes the file node");

	// Delete the non-empty subdirectory: refusal keeps the whole subtree,
	// confirmation removes it — again with the localized prompt.
	const auto folderAsk = localized("All the sub-items will be removed", "Все подэлементы будут удалены");
	QString folderRefusal;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::No, &folderRefusal}}));
	first.tree()->setCurrentItem(sub);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_DELETEFOLDER)->trigger();
	waitFor([&] { return !folderRefusal.isEmpty(); }, "folder delete refusal answered");
	check(folderRefusal.contains(folderAsk), "localized folder-remove prompt");
	check(names(folder).contains(QStringLiteral("подкаталог")), "refusal keeps the non-empty folder");
	QString folderConfirm;
	answerSequence(std::make_shared<QVector<ModalStep>>(QVector<ModalStep>{{{}, QMessageBox::Yes, &folderConfirm}}));
	first.tree()->setCurrentItem(sub);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_DELETEFOLDER)->trigger();
	waitFor([&] { return !folderConfirm.isEmpty() && !names(folder).contains(QStringLiteral("подкаталог")); }, "folder delete confirmation removes");

	// Save the built tree and read it back: exactly the remaining structure —
	// no hidden directory, no cycle link, none of the deleted nodes.
	bool probed = false;
	// Untitled workspace: the save dialog suggests no file name at all, so the
	// driver must not wait for a prefill — the probe types the name itself.
	driveFileDialog({}, false, "tree save picker", [&probed](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QStringLiteral("дерево.xml"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		probed = true;
		return true;
	});
	check(first.saveWorkspaceAs(false), "save-as writes the built tree");
	check(probed, "save dialog driven");
	const QByteArray savedBytes = bytes(QStringLiteral("дерево.xml"));
	check(savedBytes.contains("<Project"), "tree workspace written");
	check(savedBytes.contains(QStringLiteral("Проект связи").toUtf8()) && savedBytes.contains(QStringLiteral("Код").toUtf8()), "project and folder names written");
	check(savedBytes.contains(QStringLiteral("вложен.rs").toUtf8()) && savedBytes.contains(QStringLiteral("файл-ссылка").toUtf8()), "remaining files written");
	// внутри.rs survives exactly once — through the independent alias: the
	// original subdirectory was deleted below, the alias content stays.
	const auto inside = QStringLiteral("внутри.rs").toUtf8();
	int insideCount = 0;
	for (int at = savedBytes.indexOf(inside); at >= 0; at = savedBytes.indexOf(inside, at + 1))
		++insideCount;
	check(insideCount == 1, "alias content written exactly once — independent branch, no duplication");
	check(savedBytes.contains(QStringLiteral("алиас-подкаталога").toUtf8()), "alias folder written");
	check(!savedBytes.contains("name=\"подкаталог\""), "deleted subdirectory never written — the alias name does not false-match");
	for (const auto &banned : {"обратно", "скрытый", "наверх", "битая", "канал"})
		check(!savedBytes.contains(banned), "no cycle, hidden, broken or special entry written");
	check(!savedBytes.contains(QStringLiteral("верх.rs").toUtf8()), "deleted file never written");

	first.newWorkspace();
	check(first.openWorkspace(absolute(QStringLiteral("дерево.xml")), true), "reopen the saved tree");
	auto *projectAfter = first.tree()->root()->child(0);
	check(projectAfter && projectAfter->text(0) == QStringLiteral("Проект связи"), "project reads back");
	check(projectAfter->childCount() == 1 && projectAfter->child(0)->text(0) == QStringLiteral("Код"), "folder reads back");
	auto *folderAfter = projectAfter->child(0);
	check(folderAfter->childCount() == 3, "exactly the remaining composition reads back");
	QStringList afterNames;
	QTreeWidgetItem *aliasAfter = nullptr;
	for (int child = 0; child < folderAfter->childCount(); ++child)
	{
		afterNames << folderAfter->child(child)->text(0);
		if (folderAfter->child(child)->text(0) == QStringLiteral("алиас-подкаталога"))
			aliasAfter = folderAfter->child(child);
	}
	check(afterNames.contains(QStringLiteral("вложен.rs")) && afterNames.contains(QStringLiteral("файл-ссылка")), "both files read back");
	check(aliasAfter && aliasAfter->childCount() == 1 && aliasAfter->child(0)->text(0) == QStringLiteral("внутри.rs"), "alias subtree reads back");
	check(aliasAfter->child(0)->data(0, ProjectTree::PathRole).toString().contains(QStringLiteral("внутри.rs")), "the file path survives the round trip");

	// Stage 95c — the dirty refusal of an inaccessible root through the REAL
	// picker: the driver probe deletes the empty test directory at the
	// acceptance of the dialog, before the path returns to the caller — the
	// exact window the entry re-verification covers.
	check(!first.isDirty(), "reopened tree is clean before the dirty probe");
	// The directory cannot be deleted before the accept: the picker validates
	// the typed path and simply stays open when it is gone. The deletion hooks
	// the accepted signal instead — the validation has passed by then, the
	// dialog closes, and the path is already gone when it returns to the
	// caller: exactly the window the entry re-verification covers.
	driveFileDialog({}, false, "stage-95c vanishing root picker", [](QFileDialog &dialog, QLineEdit &edit) {
		edit.setText(absolute(QStringLiteral("источник/пустой")));
		QApplication::processEvents();
		QObject::connect(&dialog, &QDialog::accepted, qApp, [] {
			if (::rmdir(QFile::encodeName(absolute(QStringLiteral("источник/пустой"))).constData()) != 0)
				qFatal("stage-95c probe removal failed");
		});
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	first.tree()->setCurrentItem(folderAfter);
	const int beforeVanish = folderAfter->childCount();
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_ADDFILESRECUSIVELY)->trigger();
	QApplication::processEvents();
	waitFor([&] { return !QApplication::activeModalWidget(); }, "stage-95c vanishing root picker closed");
	check(folderAfter->childCount() == beforeVanish, "inaccessible root adds nothing through the real picker");
	check(!first.isDirty(), "inaccessible root never sets dirty without addition");

	// Stage 95b/95c — deterministic proof of the entry re-verification, no
	// timers and no races. The hook is dataChanged of the tree model: setText
	// inside addNode emits it synchronously with the NAME already in place —
	// rowsInserted cannot serve, the text is empty while it fires. Each trap
	// link is swapped individually exactly when ITS node gets named — before
	// the recursion of its own entry and before the OTHER entry is even
	// stated for the first time, so the first stat of the neighbour always
	// sees the original target whatever the readdir order. подмена-смена is
	// re-pointed at a different real directory — same valid target kind,
	// other dev/ino — and подмена-исчез is simply unlinked.
	bool swappedChange = false, swappedGone = false;
	const auto swapHook = QObject::connect(first.tree()->model(), &QAbstractItemModel::dataChanged, qApp,
		[&](const QModelIndex &topLeft, const QModelIndex &, const QVector<int> &) {
			const auto label = topLeft.data().toString();
			if (label == QStringLiteral("подмена-смена") && !swappedChange)
			{
				swappedChange = true;
				const QByteArray link = QFile::encodeName(absolute(QStringLiteral("источник/второй/подмена-смена")));
				const QByteArray target = QFile::encodeName(absolute(QStringLiteral("источник/запас")));
				if (::unlink(link.constData()) != 0 || ::symlink(target.constData(), link.constData()) != 0)
					qFatal("stage-95c link retarget failed");
			}
			if (label == QStringLiteral("подмена-исчез") && !swappedGone)
			{
				swappedGone = true;
				const QByteArray link = QFile::encodeName(absolute(QStringLiteral("источник/второй/подмена-исчез")));
				if (::unlink(link.constData()) != 0)
					qFatal("stage-95c link removal failed");
			}
		});
	driveFileDialog(absolute(QStringLiteral("источник/второй")), false, "stage-95c recursive picker");
	first.tree()->setCurrentItem(folderAfter);
	projectCommand(first, "projectFolderMenu", IDM_PROJECT_ADDFILESRECUSIVELY)->trigger();
	QApplication::processEvents();
	waitFor([&] { return folderAfter->childCount() == beforeVanish + 1; }, "stage-95c addition settles — the plain file and nothing else");
	QObject::disconnect(swapHook);
	check(swappedChange && swappedGone, "each trap link swapped exactly when its node was named");
	QStringList swapNames;
	for (int child = 0; child < folderAfter->childCount(); ++child)
		swapNames << folderAfter->child(child)->text(0);
	check(swapNames.contains(QStringLiteral("plain.rs")), "the plain file of the second directory added");
	check(!swapNames.contains(QStringLiteral("подмена-смена")), "identity change refuses the descent — no phantom node");
	check(!swapNames.contains(QStringLiteral("подмена-исчез")), "disappearance refuses the descent — no phantom node");
	// The probe addition dirtying the workspace is part of the scenario, not
	// something to save — drop it before the clean close.
	first.newWorkspace();
	closeWindow(window);
}

void verify()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			window = main;
	check(window, "main window exists");
	const auto stage = qgetenv("NPP_SESSION_TEST_STAGE");
	if (stage == "project-panels")
		exercisePanels(*window);
	else if (stage == "project-open-workspace")
		verifyWorkspaceOpen(*window);
	else if (stage == "project-open-nested")
		verifyNestedWorkspaceOpen(*window);
	else if (stage == "project-restart")
		verifyRestart(*window);
	else if (stage == "project-nosession")
		verifyNoSession(*window);
	else if (stage == "wsave-invalid")
		exerciseWorkspaceSaveInvalid(*window);
	else if (stage == "wsave-overwrite")
		exerciseWorkspaceSaveOverwrite(*window);
	else if (stage == "wsave-unicode")
		exerciseWorkspaceSaveUnicode(*window);
	else if (stage == "wsdot-open")
		verifyExtensionlessOpen(*window);
	else if (stage == "wshidden-open")
		verifyRecognizedWorkspace(*window, QStringLiteral(".nppwsp"));
	else if (stage == "wsunicode-open")
		verifyRecognizedWorkspace(*window, QString::fromUtf8(asUtf8(u8"запуск.область")));
	else if (stage == "wsave-external")
		exerciseWorkspaceExternal(*window);
	else if (stage == "wsave-race")
		exerciseWorkspaceRace(*window);
	else if (stage == "wsrelocalize")
		exerciseFileRelocalizer(*window);
	else if (stage == "wstree")
		exerciseProjectTree(*window);
	else
		qFatal("unknown project panel stage %s", stage.constData());
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(0, verify);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
