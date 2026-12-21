#pragma once

#include <functional>
#include <sys/stat.h>
#include <sys/types.h>
#include <utility>

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QVector>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "../PowerEditor/src/WinControls/ProjectPanel/ProjectPanel_rc.h"
#include "file-status.h"
#include "find-file-paths.h"
#include "user-extension.h"
#include "ui-language.h"

// The workspace extension follows the exact same safety rule as the session
// one: the KFileWidget acceptance proved the same x/../wrong redirection and
// the lone-dot capture of extensionless names here.
inline QString normalizedWorkspaceExtension(const QString &configured)
{
	return NppUserExtension::normalized(configured);
}

class ProjectTree final : public QTreeWidget
{
public:
	enum Kind { Root = 0, Project = 1, Folder = 2, File = 3 };
	static constexpr int TypeRole = Qt::UserRole;
	static constexpr int PathRole = Qt::UserRole + 1;

	std::function<void()> moved;

	explicit ProjectTree(QWidget *parent = nullptr) : QTreeWidget(parent)
	{
		setHeaderHidden(true);
		setColumnCount(1);
		setUniformRowHeights(true);
		setExpandsOnDoubleClick(false);
		setEditTriggers(QAbstractItemView::NoEditTriggers);
		setSelectionMode(QAbstractItemView::SingleSelection);
		setDragDropMode(QAbstractItemView::InternalMove);
		setDefaultDropAction(Qt::MoveAction);
	}

	static int kind(const QTreeWidgetItem *item) { return item ? item->data(0, TypeRole).toInt() : -1; }
	static QString path(const QTreeWidgetItem *item) { return item ? item->data(0, PathRole).toString() : QString(); }

	QTreeWidgetItem *root() const { return topLevelItemCount() ? topLevelItem(0) : nullptr; }

	QTreeWidgetItem *addNode(Kind kind, const QString &name, QTreeWidgetItem *parent, const QString &path = {})
	{
		auto *item = new QTreeWidgetItem(parent);
		item->setText(0, name);
		item->setData(0, TypeRole, kind);
		item->setData(0, PathRole, path);
		item->setToolTip(0, kind == File ? path : QString());
		auto flags = item->flags() | Qt::ItemIsDropEnabled;
		if (kind != Root)
			flags |= Qt::ItemIsEditable | Qt::ItemIsDragEnabled;
		else
			flags &= ~Qt::ItemIsDragEnabled;
		if (kind == File)
			flags &= ~Qt::ItemIsDropEnabled;
		item->setFlags(flags);
		return item;
	}

	bool moveNode(QTreeWidgetItem *item, int direction)
	{
		if (!item || kind(item) == Root || !item->parent())
			return false;
		auto *parent = item->parent();
		const int index = parent->indexOfChild(item);
		const int target = index + direction;
		if (target < 0 || target >= parent->childCount())
			return false;
		item = parent->takeChild(index);
		parent->insertChild(target, item);
		setCurrentItem(item);
		return true;
	}

protected:
	void startDrag(Qt::DropActions supportedActions) override
	{
		if (kind(currentItem()) != Project)
			QTreeWidget::startDrag(supportedActions);
	}

	bool event(QEvent *event) override
	{
		if (event->type() == QEvent::ShortcutOverride)
		{
			const auto *key = static_cast<QKeyEvent *>(event);
			const auto code = key->key();
			const auto modifiers = key->modifiers() & ~Qt::KeypadModifier;
			if ((!modifiers && (code == Qt::Key_Return || code == Qt::Key_Enter || code == Qt::Key_Delete || code == Qt::Key_F2))
				|| (modifiers == Qt::ControlModifier && (code == Qt::Key_Up || code == Qt::Key_Down)))
			{
				event->accept();
				return true;
			}
		}
		return QTreeWidget::event(event);
	}

	void dropEvent(QDropEvent *event) override
	{
		auto *target = itemAt(event->position().toPoint());
		auto *dragged = currentItem();
		if (!target || !dragged || target == dragged || kind(target) == Root || kind(dragged) == Root || kind(dragged) == Project || kind(target) == File)
		{
			event->ignore();
			return;
		}
		// The native tree inserts a dragged folder or file inside the target container.
		auto *source = dragged->parent();
		if (!source || source == target)
		{
			event->ignore();
			return;
		}
		for (auto *parent = target; parent; parent = parent->parent())
			if (parent == dragged)
			{
				event->ignore();
				return;
			}
		const int index = source->indexOfChild(dragged);
		dragged = source->takeChild(index);
		target->addChild(dragged);
		setCurrentItem(target);
		event->accept();
		if (moved)
			moved();
	}
};

class ProjectPanel final : public QDockWidget
{
public:
	ProjectPanel(QWidget *parent, int index, std::function<void(const QString &)> openFile, std::function<void(int)> findProjects,
		std::function<QString()> workspaceExtension, std::function<QString()> initialDir = {}, std::function<void(const QString &)> visitedDir = {})
		: QDockWidget(NppUiLanguage::panel("ProjectManager", "PanelTitle") + u' ' + QString::number(index + 1), parent),
		_index(index), _openFile(std::move(openFile)), _findProjects(std::move(findProjects)), _workspaceExtension(std::move(workspaceExtension)),
		_initialDir(std::move(initialDir)), _visitedDir(std::move(visitedDir))
	{
		setObjectName(QStringLiteral("projectPanel%1").arg(index + 1));
		auto *body = new QWidget(this);
		auto *layout = new QVBoxLayout(body);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);
		auto *toolbar = new QToolBar(body);
		toolbar->setObjectName(objectName() + QStringLiteral("Toolbar"));
		toolbar->setMovable(false);
		toolbar->setFloatable(false);
		toolbar->setIconSize(QSize(16, 16));
		layout->addWidget(toolbar);
		_tree = new ProjectTree(body);
		_tree->setObjectName(objectName() + QStringLiteral("Tree"));
		layout->addWidget(_tree, 1);
		setWidget(body);
		setFocusProxy(_tree);

		_workspaceMenu = makeMenu(workspaceEntries(), QStringLiteral("projectWorkspaceMenu"));
		_projectMenu = makeMenu(editEntries(false), QStringLiteral("projectProjectMenu"));
		_folderMenu = makeMenu(editEntries(false), QStringLiteral("projectFolderMenu"));
		_fileMenu = makeMenu(editEntries(true), QStringLiteral("projectFileMenu"));
		_workspaceButton = menuButton(toolbar, menuEntry(0), QStringLiteral("projectWorkspaceButton"), _workspaceMenu);
		_editButton = menuButton(toolbar, menuEntry(1), QStringLiteral("projectEditButton"), nullptr);
		connect(_editButton, &QToolButton::clicked, this, [this] {
			if (auto *menu = editMenuFor(_tree->currentItem()))
				menu->popup(_editButton->mapToGlobal(QPoint(0, _editButton->height())));
		});
		for (auto *menu : {_workspaceMenu, _projectMenu, _folderMenu, _fileMenu})
			connect(menu, &QMenu::triggered, this, [this](QAction *action) { execute(action->data().toInt()); });

		connect(_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) { activate(item); });
		connect(_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) { updateIcon(item); });
		connect(_tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) { updateIcon(item); });
		connect(_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item) { finishRename(item); });
		_tree->moved = [this] { setDirty(true); };
		_tree->setContextMenuPolicy(Qt::CustomContextMenu);
		connect(_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
			auto *item = _tree->itemAt(pos);
			if (!item)
				return;
			_tree->setCurrentItem(item);
			if (auto *menu = menuFor(item))
				menu->popup(_tree->viewport()->mapToGlobal(pos));
		});
		_tree->installEventFilter(this);
		newWorkspace();
		refreshIcons();
	}

	ProjectTree *tree() const { return _tree; }
	QString workspaceFilePath() const { return _workspaceFilePath; }
	bool isDirty() const { return _dirty; }

	// Live language switch, a Linux-port extension: the two toolbar buttons
	// and every menu action re-read their captions in place — the data of the
	// panel never moves: the tree, the base, the dirty flag, the selection
	// and the undo chain of the editor are untouched, no file is written or
	// reloaded. Only the untitled root stub is chrome — a never-saved
	// workspace shows the localized placeholder — while the root of a loaded
	// workspace is its file name and every project/folder/file node stays
	// user data even when it coincides with the default text.
	void retranslate()
	{
		_workspaceButton->setText(menuEntry(0));
		_editButton->setText(menuEntry(1));
		for (auto *menu : {_workspaceMenu, _projectMenu, _folderMenu, _fileMenu})
			for (auto *action : menu->actions())
				if (const int id = action->data().toInt())
					action->setText(menuLabel(id));
		if (_workspaceFilePath.isEmpty())
			if (auto *root = _tree->root())
			{
				_updating = true;
				root->setText(0, attribute("WorkspaceRootName", QStringLiteral("Workspace")));
				_updating = false;
			}
	}

	void focusTree()
	{
		show();
		raise();
		window()->activateWindow();
		_tree->setFocus(Qt::ShortcutFocusReason);
	}

	bool openWorkspace(const QString &path, bool force = false)
	{
		if (path.isEmpty())
			return false;
		if (!force)
		{
			if (path == _workspaceFilePath)
				return true;
			if (!saveWorkspaceRequest())
				return true;
		}
		// Only a regular file is ever read: opening a FIFO would block the panel
		// on a writer that may never come, and a device could feed the reader
		// without end. O_NONBLOCK plus the S_ISREG check before any byte is read —
		// the same discipline as file-status.h.
		const int rawFd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (rawFd < 0)
			return false;
		QFile input;
		if (!input.open(rawFd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle))
		{
			::close(rawFd);
			return false;
		}
		// The candidate is read into memory exactly once: a streaming parse
		// could mix the bytes of an in-place rewrite happening mid-read, and
		// anything captured after the parse may describe another file entirely.
		// The open descriptor pins the inode, so identical stat stamps around
		// the read prove the snapshot is consistent.
		struct stat readBefore {}, readAfter {};
		if (::fstat(input.handle(), &readBefore) != 0 || !S_ISREG(readBefore.st_mode))
			return false;
		// The read is bounded by the size of the file actually opened — growth
		// during the read is caught by the stamp comparison right after.
		const QByteArray content = input.read(static_cast<qint64>(readBefore.st_size) + 1);
		if (input.error() != QFileDevice::NoError || ::fstat(input.handle(), &readAfter) != 0 ||
			readAfter.st_size != readBefore.st_size || content.size() != readBefore.st_size ||
			NppFileStatus::stampFromStat(readBefore) != NppFileStatus::stampFromStat(readAfter))
			return false;
		// The overwrite base is the revision of exactly these parsed bytes —
		// the digest is computed from the snapshot, never re-read afterwards.
		TargetState readBase;
		readBase.canonical = QFileInfo(path).canonicalFilePath();
		readBase.revision = NppFileStatus::stampWithDigest(NppFileStatus::stampFromStat(readAfter),
			QCryptographicHash::hash(content, QCryptographicHash::Sha256));
		QXmlStreamReader document(content);
		if (!document.readNextStartElement() || document.qualifiedName() != QLatin1String("NotepadPlus"))
			return false;
		ProjectTree scratch;
		QList<QTreeWidgetItem *> projects;
		const auto absolute = QFileInfo(path).absoluteFilePath();
		while (document.readNextStartElement())
		{
			if (document.qualifiedName() == QLatin1String("Project"))
			{
				auto *project = scratch.addNode(ProjectTree::Project, document.attributes().value("name").toString(), nullptr);
				projects.append(project);
				readProjectNodes(document, project, scratch, absolute);
			}
			else
				document.skipCurrentElement();
		}
		// The document must end with the root element: a second document or any
		// non-whitespace text after </NotepadPlus> is corruption the original
		// silently accepts — and the next save would destroy it. Trailing
		// whitespace and comments stay legitimate.
		while (!document.atEnd())
		{
			const auto token = document.readNext();
			if (token == QXmlStreamReader::StartElement)
				document.raiseError();
			else if (token == QXmlStreamReader::Characters && !document.text().trimmed().isEmpty())
				document.raiseError();
			if (document.hasError())
				break;
		}
		if (document.hasError() || projects.isEmpty())
		{
			qDeleteAll(projects);
			return false;
		}
		// Before anything is published the file at the path must still be
		// exactly the parsed bytes: a replacement, deletion or truncation that
		// raced the parse fails the open instead of letting a later save adopt
		// foreign content as the overwrite base. The previous tree and the
		// previous base survive a failed open untouched.
		auto disk = NppFileStatus::inspect(path);
		if (!NppFileStatus::matchesRevision(path, disk, readBase.revision))
		{
			qDeleteAll(projects);
			return false;
		}
		clearTree();
		_workspaceFilePath = absolute;
		auto *root = addRoot(QFileInfo(_workspaceFilePath).fileName());
		for (auto *project : projects)
			root->addChild(project);
		for (QTreeWidgetItemIterator it(_tree); *it; ++it)
			updateIcon(*it);
		setDirty(false);
		root->setExpanded(true);
		// The content revision of exactly what was read becomes the overwrite
		// base: a later save may replace only these proven bytes.
		_base = readBase;
		return true;
	}

	void newWorkspace()
	{
		clearTree();
		addRoot(attribute("WorkspaceRootName", QStringLiteral("Workspace")));
		_workspaceFilePath.clear();
		_base = {};
		setDirty(false);
	}

	bool saveWorkspace()
	{
		if (_workspaceFilePath.isEmpty())
			return saveWorkspaceAs(false);
		if (!writeWorkspace(_workspaceFilePath, true))
			return false;
		setDirty(false);
		return true;
	}

	QString workspaceFileExtension() const
	{
		return _workspaceExtension ? normalizedWorkspaceExtension(_workspaceExtension()) : QString();
	}
	QString workspaceFileFilter() const
	{
		QStringList filters;
		const auto extension = workspaceFileExtension();
		if (!extension.isEmpty())
			filters.append(NppUiLanguage::port("project.workspace-filter") + u" (*" + extension + u')');
		filters.append(NppUiLanguage::port("project.all-files-filter"));
		return filters.join(u";;");
	}

	bool saveWorkspaceAs(bool copy)
	{
		// ProjectPanel.cpp:1271 of the original: setFolder(getWorkSpaceFilePath)
		// has the priority; only an unsaved workspace falls back to the
		// Default Directory rules.
		QString directory = _workspaceFilePath;
		if (directory.isEmpty())
			directory = sharedDir();
		QFileDialog dialog(window(), menuLabel(IDM_PROJECT_SAVEASWS), directory, workspaceFileFilter());
		dialog.setAcceptMode(QFileDialog::AcceptSave);
		dialog.setFileMode(QFileDialog::AnyFile);
		// Native dialogs validate only the typed name, while the default extension is appended
		// after that check. On KDE typing a bare "existing" silently targets "existing.nppwsp".
		// Suppress the dialog confirmation and confirm the final path ourselves exactly once.
		dialog.setOption(QFileDialog::DontConfirmOverwrite, true);
		const auto extension = workspaceFileExtension();
		if (!extension.isEmpty())
			dialog.setDefaultSuffix(extension.mid(1));
		QString path;
		TargetState approved;
		for (;;)
		{
			if (dialog.exec() != QDialog::Accepted)
			{
				// OnFolderChanging of the original feeds the memory even
				// when the dialog is cancelled.
				visitDir(dialog.directory().absolutePath());
				return false;
			}
			const auto selected = dialog.selectedFiles();
			if (selected.isEmpty())
			{
				visitDir(dialog.directory().absolutePath());
				return false;
			}
			path = selected.constFirst();
			// The exact target state the user is about to approve: existing
			// bytes captured BEFORE the confirmation is shown, or the proven
			// absence. Capturing after the confirmation would silently approve
			// whatever changed while the user was reading it; instead the write
			// verifies this exact state twice and refuses any difference.
			approved = captureTarget(path);
			// The confirmation decision uses exactly this captured state —
			// not a separate racy exists() probe: a proven absence skips the
			// question, anything present or uncertain is confirmed exactly once.
			if (approved.revision == QLatin1String("missing") || confirmWorkspaceOverwrite(path))
				break;
			dialog.selectFile(path);
		}
		// CustomFileDialog.cpp:888-896 of the original: the visited folder lands
		// in the memory right after the dialog closes — a refused or failed
		// write never takes it back. The memory carries the visited folder,
		// not the typed target.
		visitDir(dialog.directory().absolutePath());
		if (!writeWorkspace(path, !copy, false, approved))
			return false;
		if (!copy)
		{
			_workspaceFilePath = QFileInfo(path).absoluteFilePath();
			setDirty(false);
		}
		return true;
	}

	bool checkIfNeedSave()
	{
		if (!_dirty)
			return true;
		const QString title = !_workspaceFilePath.isEmpty() ? QFileInfo(_workspaceFilePath).fileName() : windowTitle();
		const auto answer = ask("ProjectPanelChanged", title, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
		if (answer == QMessageBox::Cancel)
			return false;
		return answer != QMessageBox::Yes || saveWorkspace();
	}

	using FileEntry = QPair<QString, QString>;
	QList<FileEntry> fileEntries() const
	{
		QList<FileEntry> files;
		collectFiles(_tree->root(), files);
		return files;
	}
	QStringList filePaths() const
	{
		QStringList paths;
		for (const auto &entry : fileEntries())
			paths.append(entry.second);
		return paths;
	}

	bool matchesFiles(const QString &filters, QStringList &paths) const
	{
		const NppFindFiles::detail::Masks masks(filters);
		for (const auto &entry : fileEntries())
			if (masks.file(entry.first))
				paths.append(entry.second);
		return true;
	}

protected:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (object == _tree && event->type() == QEvent::KeyPress)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			const auto code = key->key();
			const auto modifiers = key->modifiers() & ~Qt::KeypadModifier;
			if ((code == Qt::Key_Menu && !modifiers) || (code == Qt::Key_F10 && key->modifiers() == Qt::ShiftModifier))
			{
				if (auto *item = _tree->currentItem())
					if (auto *menu = menuFor(item))
						menu->popup(_tree->viewport()->mapToGlobal(_tree->visualItemRect(item).center()));
				return true;
			}
			if (!modifiers && code == Qt::Key_Delete)
			{
				removeCurrent();
				return true;
			}
			if (!modifiers && code == Qt::Key_F2)
			{
				renameCurrent();
				return true;
			}
			if (!modifiers && (code == Qt::Key_Return || code == Qt::Key_Enter))
			{
				activate(_tree->currentItem());
				return true;
			}
			if (modifiers == Qt::ControlModifier && (code == Qt::Key_Up || code == Qt::Key_Down))
			{
				moveCurrent(code == Qt::Key_Up ? -1 : 1);
				return true;
			}
		}
		return QDockWidget::eventFilter(object, event);
	}

	void closeEvent(QCloseEvent *event) override
	{
		if (checkIfNeedSave())
			QDockWidget::closeEvent(event);
		else
			event->ignore();
	}

	void changeEvent(QEvent *event) override
	{
		QDockWidget::changeEvent(event);
		if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
			refreshIcons();
	}

private:
	// Data protection the original does not have (ProjectPanel.cpp writeWorkSpace
	// overwrites unconditionally): the panel may replace only the exact content it
	// read or wrote itself — or the exact bytes the user just confirmed in the
	// overwrite prompt. The base is the content revision of the file, never only
	// its size or mtime, so an in-place rewrite of the same length is caught too.
	struct TargetState
	{
		QString revision;
		QString canonical;
	};

	int _index;
	std::function<void(const QString &)> _openFile;
	std::function<void(int)> _findProjects;
	std::function<QString()> _workspaceExtension;
	ProjectTree *_tree;
	QMenu *_workspaceMenu, *_projectMenu, *_folderMenu, *_fileMenu;
	QToolButton *_workspaceButton, *_editButton;
	QString _workspaceFilePath, _lastDirectory;
	TargetState _base;
	std::function<QString()> _initialDir;
	std::function<void(const QString &)> _visitedDir;
	// The fallback folder of the original CustomFileDialog: the Default
	// Directory rules of the editor, with the panel-local memory only where
	// the original keeps no rule of its own.
	QString sharedDir() const
	{
		if (_initialDir)
			if (const auto dir = _initialDir(); !dir.isEmpty())
				return dir;
		return _lastDirectory;
	}
	void visitDir(const QString &path)
	{
		if (path.isEmpty())
			return;
		const auto dir = QFileInfo(path).isDir() ? QFileInfo(path).absoluteFilePath() : QFileInfo(path).absolutePath();
		_lastDirectory = dir;
		if (_visitedDir)
			_visitedDir(dir);
	}
	bool _dirty = false, _updating = false;
	QHash<QString, QIcon> _icons;

	static QString attribute(const char *key, const QString &fallback)
	{
		const auto text = NppUiLanguage::panel("ProjectManager", key);
		return text.isEmpty() ? fallback : text;
	}
	static QString menuEntry(int index)
	{
		const auto text = NppUiLanguage::panel("ProjectManager/Entries", QString::number(index).toUtf8().constData());
		return text;
	}
	static QString menuLabel(int id)
	{
		for (const char *group : {"WorkspaceMenu", "ProjectMenu", "FolderMenu", "FileMenu"})
		{
			const auto text = NppUiLanguage::panel((QStringLiteral("ProjectManager/") + group).toUtf8().constData(), QString::number(id).toUtf8().constData());
			if (!text.isEmpty())
				return text;
		}
		return QString::number(id);
	}

	static QList<int> workspaceEntries()
	{
		return {IDM_PROJECT_NEWWS, IDM_PROJECT_OPENWS, IDM_PROJECT_RELOADWS, IDM_PROJECT_SAVEWS,
			IDM_PROJECT_SAVEASWS, IDM_PROJECT_SAVEACOPYASWS, 0, IDM_PROJECT_NEWPROJECT, 0, IDM_PROJECT_FINDINPROJECTSWS};
	}
	static QList<int> editEntries(bool file)
	{
		if (file)
			return {IDM_PROJECT_MOVEUP, IDM_PROJECT_MOVEDOWN, 0, IDM_PROJECT_RENAME, IDM_PROJECT_DELETEFILE, IDM_PROJECT_MODIFYFILEPATH};
		return {IDM_PROJECT_MOVEUP, IDM_PROJECT_MOVEDOWN, 0, IDM_PROJECT_RENAME, IDM_PROJECT_NEWFOLDER,
			IDM_PROJECT_ADDFILES, IDM_PROJECT_ADDFILESRECUSIVELY, IDM_PROJECT_DELETEFOLDER};
	}

	QMenu *makeMenu(const QList<int> &ids, const QString &name)
	{
		auto *menu = new QMenu(this);
		menu->setObjectName(name);
		for (int id : ids)
		{
			if (!id)
			{
				menu->addSeparator();
				continue;
			}
			auto *action = menu->addAction(menuLabel(id));
			action->setData(id);
		}
		return menu;
	}
	QToolButton *menuButton(QToolBar *toolbar, const QString &text, const QString &name, QMenu *menu)
	{
		auto *button = new QToolButton(toolbar);
		button->setObjectName(name);
		button->setText(text);
		button->setAutoRaise(true);
		if (menu)
		{
			button->setMenu(menu);
			button->setPopupMode(QToolButton::InstantPopup);
		}
		toolbar->addWidget(button);
		return button;
	}

	void clearTree()
	{
		_updating = true;
		_tree->clear();
		_updating = false;
	}
	QTreeWidgetItem *addRoot(const QString &name)
	{
		_updating = true;
		auto *root = _tree->addNode(ProjectTree::Root, name, nullptr);
		_tree->addTopLevelItem(root);
		root->setToolTip(0, _workspaceFilePath);
		_updating = false;
		updateIcon(root);
		return root;
	}
	QTreeWidgetItem *addNode(ProjectTree::Kind kind, const QString &name, QTreeWidgetItem *parent, const QString &path = {})
	{
		_updating = true;
		auto *item = _tree->addNode(kind, name, parent, path);
		_updating = false;
		updateIcon(item);
		return item;
	}

	void refreshIcons()
	{
		const QString base = palette().color(QPalette::Base).lightness() < 128 ? QStringLiteral(":/project/dark/") : QStringLiteral(":/project/light/");
		for (const auto *name : {"panel", "root", "workspace", "workspace-dirty", "folder-open", "folder-closed", "file", "file-invalid"})
			_icons.insert(QString::fromLatin1(name), QIcon(base + QString::fromLatin1(name) + QStringLiteral(".ico")));
		for (QTreeWidgetItemIterator it(_tree); *it; ++it)
			updateIcon(*it);
		setWindowIcon(_icons.value(QStringLiteral("panel")));
	}
	void updateIcon(QTreeWidgetItem *item)
	{
		if (!item)
			return;
		QString key;
		switch (ProjectTree::kind(item))
		{
			case ProjectTree::Root: key = _dirty ? QStringLiteral("workspace-dirty") : QStringLiteral("workspace"); break;
			case ProjectTree::Project: key = QStringLiteral("root"); break;
			case ProjectTree::Folder: key = item->isExpanded() ? QStringLiteral("folder-open") : QStringLiteral("folder-closed"); break;
			case ProjectTree::File: key = QFileInfo(ProjectTree::path(item)).isFile() ? QStringLiteral("file") : QStringLiteral("file-invalid"); break;
		}
		item->setIcon(0, _icons.value(key));
	}
	void setDirty(bool dirty)
	{
		_dirty = dirty;
		updateIcon(_tree->root());
	}

	void readProjectNodes(QXmlStreamReader &xml, QTreeWidgetItem *parent, ProjectTree &nodes, const QString &workspace)
	{
		while (xml.readNextStartElement())
		{
			const auto name = xml.attributes().value("name").toString();
			if (xml.qualifiedName() == QLatin1String("Folder"))
			{
				auto *folder = nodes.addNode(ProjectTree::Folder, name, parent);
				readProjectNodes(xml, folder, nodes, workspace);
				if (!xml.isEndElement())
					xml.skipCurrentElement();
			}
			else if (xml.qualifiedName() == QLatin1String("File"))
			{
				QString localName = name;
				localName.replace('\\', '/');
				nodes.addNode(ProjectTree::File, QFileInfo(localName).fileName(), parent, absoluteFilePath(localName, workspace));
				xml.skipCurrentElement();
			}
			else
				xml.skipCurrentElement();
		}
	}
	static QString absoluteFilePath(QString name, const QString &workspace)
	{
		name.replace('\\', '/');
		if (QDir::isAbsolutePath(name))
			return QDir::cleanPath(name);
		const auto base = QFileInfo(workspace).absolutePath();
		return QDir::cleanPath(base + u'/' + name);
	}
	static QString writtenPath(QString path, const QString &workspace)
	{
		const auto base = QFileInfo(workspace).absolutePath();
		const QString prefix = base.endsWith('/') ? base : base + '/';
		if (path.startsWith(prefix))
			path = path.mid(prefix.size());
		path.replace('/', '\\');
		return path;
	}
	void writeNodes(QXmlStreamWriter &xml, QTreeWidgetItem *parent, const QString &target)
	{
		for (int i = 0; i < parent->childCount(); ++i)
		{
			auto *item = parent->child(i);
			switch (ProjectTree::kind(item))
			{
				case ProjectTree::Project:
					xml.writeStartElement(QStringLiteral("Project"));
					xml.writeAttribute(QStringLiteral("name"), item->text(0));
					writeNodes(xml, item, target);
					xml.writeEndElement();
					break;
				case ProjectTree::Folder:
					xml.writeStartElement(QStringLiteral("Folder"));
					xml.writeAttribute(QStringLiteral("name"), item->text(0));
					writeNodes(xml, item, target);
					xml.writeEndElement();
					break;
				case ProjectTree::File:
					xml.writeEmptyElement(QStringLiteral("File"));
					xml.writeAttribute(QStringLiteral("name"), writtenPath(ProjectTree::path(item), target));
					break;
			}
		}
	}
	bool confirmWorkspaceOverwrite(const QString &path)
	{
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::port("project.confirm-overwrite-title"),
			NppUiLanguage::port("project.confirm-overwrite-message").replace("%1", QFileInfo(path).fileName()),
			QMessageBox::NoButton, window());
		box.setObjectName(QStringLiteral("workspaceOverwriteConfirm"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
		box.setOption(QMessageBox::Option::DontUseNativeDialog);
#endif
		box.setTextFormat(Qt::PlainText);
		auto *overwrite = box.addButton(NppUiLanguage::port("project.confirm-overwrite-overwrite"), QMessageBox::AcceptRole);
		auto *cancel = box.addButton(NppUiLanguage::port("project.confirm-overwrite-cancel"), QMessageBox::RejectRole);
		box.setDefaultButton(cancel);
		box.setEscapeButton(cancel);
		box.exec();
		return box.clickedButton() == overwrite;
	}
	// Any external change, deletion, replacement or symlink retargeting is a safe
	// localized refusal that keeps the tree, the dirty flag and the path, and the
	// user can still Save As explicitly. The target is verified again right before
	// the atomic commit; the race window after that last check remains, as with
	// every QSaveFile writer.
	static TargetState captureTarget(const QString &path)
	{
		TargetState state;
		auto disk = NppFileStatus::inspect(path);
		state.revision = NppFileStatus::revision(path, disk);
		state.canonical = QFileInfo(path).canonicalFilePath();
		return state;
	}

	enum class TargetVerdict { Ok, Changed, Missing };

	static TargetVerdict verifyTarget(const QString &path, const TargetState &expected)
	{
		auto disk = NppFileStatus::inspect(path);
		const bool wasMissing = expected.revision == QLatin1String("missing");
		if (disk.state == NppFileStatus::State::Missing)
			return wasMissing ? TargetVerdict::Ok : TargetVerdict::Missing;
		// An external appearance, an unreadable target or a never captured base
		// is never overwritten without an explicit fresh confirmation.
		if (wasMissing || expected.revision.isEmpty() || disk.state != NppFileStatus::State::Present)
			return TargetVerdict::Changed;
		// A retargeted symlink must not redirect the write into a foreign file.
		if (QFileInfo(path).canonicalFilePath() != expected.canonical)
			return TargetVerdict::Changed;
		// Stricter than NppFileStatus::matchesRevision on purpose: the stamp
		// fast-path there trusts metadata alone, and a base without a digest
		// would pass a same-stamp state unchecked. Here a Present target is
		// proven by content hash every time, and a missing digest in either
		// the base or the fresh observation is uncertainty — a refusal.
		const QString knownDigest = expected.revision.section(':', 7);
		if (knownDigest.isEmpty())
			return TargetVerdict::Changed;
		const QString observed = NppFileStatus::revision(path, disk);
		if (observed.isEmpty() || observed.section(':', 7) != knownDigest)
			return TargetVerdict::Changed;
		// Identity matters as much as content: an atomic replacement carrying
		// the same bytes is still a different file — permissions, ownership
		// and hardlink relations this panel never approved. The dev/ino pair
		// of the base must match the fresh observation; a plain chmod touches
		// neither, so it never turns into a false refusal.
		if (observed.section(':', 0, 1) != expected.revision.section(':', 0, 1))
			return TargetVerdict::Changed;
		return TargetVerdict::Ok;
	}

	bool refuseSave(const QString &target, TargetVerdict verdict)
	{
		const QString text = verdict == TargetVerdict::Missing
			? NppUiLanguage::port("project.save-refused-missing")
			: NppUiLanguage::port("project.save-refused-changed");
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::port("project.save-refused-title"),
			text, QMessageBox::Ok, window());
		box.setObjectName(QStringLiteral("workspaceSaveRefused"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
		box.setOption(QMessageBox::Option::DontUseNativeDialog);
#endif
		box.setTextFormat(Qt::PlainText);
		box.setInformativeText(target);
		box.exec();
		return false;
	}

	bool writeWorkspace(const QString &target, bool updateRoot)
	{
		return writeWorkspace(target, updateRoot, true, {});
	}

	bool writeWorkspace(const QString &target, bool updateRoot, bool trackedBase, const TargetState &confirmed)
	{
		QByteArray data;
		QXmlStreamWriter xml(&data);
		xml.setAutoFormatting(true);
		xml.setAutoFormattingIndent(4);
		xml.writeStartElement(QStringLiteral("NotepadPlus"));
		if (auto *root = _tree->root())
			writeNodes(xml, root, target);
		xml.writeEndElement();
		if (xml.hasError())
			return false;
		// The base of a plain save is the revision this panel read or wrote;
		// the base of Save As/Save a Copy As is the exact state confirmed in
		// the overwrite prompt. A change made while the user was reading the
		// confirmation is never overwritten either.
		const TargetState expected = trackedBase && target == _workspaceFilePath ? _base : confirmed;
		const QString title = !_workspaceFilePath.isEmpty() ? QFileInfo(_workspaceFilePath).fileName() : windowTitle();
		const auto initialVerdict = verifyTarget(target, expected);
		if (initialVerdict != TargetVerdict::Ok)
			return refuseSave(target, initialVerdict);
		// Writing through the resolved target preserves the symlink entry
		// itself; a broken symlink is never silently replaced by a regular file.
		QString writePath = target;
		const QFileInfo targetInfo(target);
		if (targetInfo.isSymLink())
		{
			const QString canonical = targetInfo.canonicalFilePath();
			if (canonical.isEmpty())
				return refuseSave(target, TargetVerdict::Changed);
			writePath = canonical;
		}
		QSaveFile output(writePath);
		if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size())
		{
			showMessage("ProjectPanelSaveError", title, QMessageBox::Ok);
			return false;
		}
		// The last verification before the atomic commit: the bytes on disk
		// must still be exactly the approved ones.
		const auto verdict = verifyTarget(target, expected);
		if (verdict != TargetVerdict::Ok)
			return refuseSave(target, verdict);
		if (!output.commit())
		{
			showMessage("ProjectPanelSaveError", title, QMessageBox::Ok);
			return false;
		}
		// The commit is not the end of the proof: the file is re-read and its
		// content digest — never metadata alone — must be exactly the digest of
		// the written bytes, at exactly the approved canonical target. A
		// replacement, rename or deletion racing the commit, an unreadable
		// result or a missing digest is uncertainty, and uncertainty is a
		// refusal without advancing the base and without clearing the dirty
		// flag — never an adoption of foreign bytes as this panel's own version.
		const QString writtenDigest = QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
		TargetState written;
		{
			auto disk = NppFileStatus::inspect(writePath);
			const QString observed = NppFileStatus::revision(writePath, disk);
			if (observed.isEmpty() || observed == QLatin1String("missing") || observed.section(':', 7) != writtenDigest)
				return refuseSave(target, TargetVerdict::Changed);
			written.revision = observed;
			written.canonical = QFileInfo(target).canonicalFilePath();
			if (targetInfo.isSymLink() && written.canonical != writePath)
				return refuseSave(target, TargetVerdict::Changed);
		}
		if (updateRoot)
		{
			if (auto *root = _tree->root())
			{
				_updating = true;
				root->setText(0, QFileInfo(target).fileName());
				root->setToolTip(0, target);
				_updating = false;
			}
			// Only a successful save advances the base — neither a refusal nor
			// Save a Copy As to another path does. updateRoot is exactly the
			// case of the target being or becoming the workspace file.
			_base = written;
		}
		else if (!trackedBase && !written.canonical.isEmpty() && written.canonical == _base.canonical &&
			written.canonical == QFileInfo(_workspaceFilePath).canonicalFilePath())
		{
			// Save a Copy As onto the workspace file itself (the same path or
			// the same resolved target): the bytes on disk are now exactly the
			// proven written ones, so the base follows them — the path is not
			// switched and the dirty flag is not cleared. A retargeted symlink
			// is a different file than the one this panel opened: the base is
			// not advanced and the next plain save is refused.
			_base = written;
		}
		return true;
	}

	static void collectFiles(QTreeWidgetItem *item, QList<FileEntry> &files)
	{
		if (!item)
			return;
		if (ProjectTree::kind(item) == ProjectTree::File)
		{
			files.append({item->text(0), ProjectTree::path(item)});
			return;
		}
		for (int i = 0; i < item->childCount(); ++i)
			collectFiles(item->child(i), files);
	}

	QMessageBox::StandardButton ask(const char *id, const QString &title, QMessageBox::StandardButtons buttons,
		QMessageBox::StandardButton fallback)
	{
		QMessageBox box(QMessageBox::Question, NppUiLanguage::message(id, "title").replace("$STR_REPLACE$", title),
			NppUiLanguage::message(id, "message"), buttons, window());
		box.setTextFormat(Qt::PlainText);
		box.setDefaultButton(fallback);
		if (buttons & QMessageBox::Cancel)
			box.setEscapeButton(QMessageBox::Cancel);
		return static_cast<QMessageBox::StandardButton>(box.exec());
	}
	void showMessage(const char *id, const QString &title, QMessageBox::StandardButtons buttons)
	{
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::message(id, "title").replace("$STR_REPLACE$", title),
			NppUiLanguage::message(id, "message"), buttons, window());
		box.setTextFormat(Qt::PlainText);
		box.exec();
	}
	bool saveWorkspaceRequest()
	{
		if (!_dirty)
			return true;
		const auto answer = ask("ProjectPanelOpenDoSaveDirtyWsOrNot", {}, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
		if (answer == QMessageBox::Cancel)
			return false;
		return answer != QMessageBox::Yes || saveWorkspace();
	}

	QMenu *menuFor(QTreeWidgetItem *item) const
	{
		switch (ProjectTree::kind(item))
		{
			case ProjectTree::Root: return _workspaceMenu;
			case ProjectTree::Project: return _projectMenu;
			case ProjectTree::Folder: return _folderMenu;
			case ProjectTree::File: return _fileMenu;
		}
		return nullptr;
	}
	QMenu *editMenuFor(QTreeWidgetItem *item) const
	{
		const auto kind = ProjectTree::kind(item);
		return kind == ProjectTree::Project ? _projectMenu : kind == ProjectTree::Folder ? _folderMenu : kind == ProjectTree::File ? _fileMenu : nullptr;
	}
	void activate(QTreeWidgetItem *item)
	{
		if (!item)
			return;
		if (ProjectTree::kind(item) == ProjectTree::File)
		{
			const auto path = ProjectTree::path(item);
			updateIcon(item);
			if (QFileInfo(path).isFile())
				_openFile(path);
		}
		else
			item->setExpanded(!item->isExpanded());
	}
	void renameCurrent()
	{
		auto *item = _tree->currentItem();
		if (item && ProjectTree::kind(item) != ProjectTree::Root)
		{
			_editing = item;
			_oldName = item->text(0);
			_tree->editItem(item, 0);
		}
	}
	void finishRename(QTreeWidgetItem *item)
	{
		if (_updating || item != _editing)
			return;
		_editing = nullptr;
		if (ProjectTree::kind(item) == ProjectTree::File)
		{
			QString path = ProjectTree::path(item);
			const int at = path.lastIndexOf(_oldName);
			if (at >= 0)
				path.replace(at, _oldName.size(), item->text(0));
			else
				path = QFileInfo(path).absolutePath() + u'/' + item->text(0);
			item->setData(0, ProjectTree::PathRole, path);
			item->setToolTip(0, path);
		}
		setDirty(true);
		updateIcon(item);
	}
	void moveCurrent(int direction)
	{
		if (_tree->moveNode(_tree->currentItem(), direction))
			setDirty(true);
	}
	void removeCurrent()
	{
		auto *item = _tree->currentItem();
		if (!item)
			return;
		const auto kind = ProjectTree::kind(item);
		if (kind == ProjectTree::Project || kind == ProjectTree::Folder)
			execute(IDM_PROJECT_DELETEFOLDER);
		else if (kind == ProjectTree::File)
			execute(IDM_PROJECT_DELETEFILE);
	}

	void execute(int id)
	{
		auto *item = _tree->currentItem();
		switch (id)
		{
			case IDM_PROJECT_NEWWS:
			{
				if (_dirty)
				{
					const auto answer = ask("ProjectPanelNewDoSaveDirtyWsOrNot", {}, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
					if (answer == QMessageBox::Cancel || (answer == QMessageBox::Yes && !saveWorkspace()))
						return;
				}
				clearTree();
				newWorkspace();
				break;
			}
			case IDM_PROJECT_OPENWS:
			{
				if (!saveWorkspaceRequest())
					return;
				// No setFolder in the original: the shared Default Directory
				// fallback governs; the visited folder is remembered even on cancel.
				QFileDialog dialog(window(), menuLabel(id), sharedDir(), workspaceFileFilter());
				dialog.setAcceptMode(QFileDialog::AcceptOpen);
				dialog.setFileMode(QFileDialog::ExistingFile);
				QString path;
				if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
					path = dialog.selectedFiles().constFirst();
				visitDir(dialog.directory().absolutePath());
				if (!path.isEmpty() && !openWorkspace(path, true))
					showMessage("ProjectPanelOpenFailed", {}, QMessageBox::Ok);
				break;
			}
			case IDM_PROJECT_RELOADWS:
			{
				if (_dirty)
				{
					const auto answer = ask("ProjectPanelReloadDirty", {}, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
					if (answer != QMessageBox::Yes)
						return;
				}
				// ProjectPanelReloadError of the original is only "cannot find
				// the file" — a present but unreadable or corrupt workspace is
				// an open failure, whose message says exactly that.
				if (!_workspaceFilePath.isEmpty() && QFileInfo(_workspaceFilePath).isFile())
				{
					if (!openWorkspace(_workspaceFilePath, true))
						showMessage("ProjectPanelOpenFailed", {}, QMessageBox::Ok);
				}
				else
					showMessage("ProjectPanelReloadError", {}, QMessageBox::Ok);
				break;
			}
			case IDM_PROJECT_SAVEWS: saveWorkspace(); break;
			case IDM_PROJECT_SAVEASWS: saveWorkspaceAs(false); break;
			case IDM_PROJECT_SAVEACOPYASWS: saveWorkspaceAs(true); break;
			case IDM_PROJECT_FINDINPROJECTSWS: _findProjects(1 << _index); break;
			case IDM_PROJECT_NEWPROJECT:
			{
				auto *root = _tree->root();
				if (!root)
					return;
				auto *project = addNode(ProjectTree::Project, attribute("NewProjectName", QStringLiteral("Project Name")), root);
				root->setExpanded(true);
				setDirty(true);
				_tree->setCurrentItem(project);
				renameCurrent();
				break;
			}
			case IDM_PROJECT_RENAME: renameCurrent(); break;
			case IDM_PROJECT_NEWFOLDER:
				if (item && (ProjectTree::kind(item) == ProjectTree::Project || ProjectTree::kind(item) == ProjectTree::Folder))
				{
					auto *folder = addNode(ProjectTree::Folder, attribute("NewFolderName", QStringLiteral("Folder Name")), item);
					item->setExpanded(true);
					setDirty(true);
					_tree->setCurrentItem(folder);
					renameCurrent();
				}
				break;
			case IDM_PROJECT_MOVEUP: moveCurrent(-1); break;
			case IDM_PROJECT_MOVEDOWN: moveCurrent(1); break;
			case IDM_PROJECT_ADDFILES:
				if (item && (ProjectTree::kind(item) == ProjectTree::Project || ProjectTree::kind(item) == ProjectTree::Folder))
					addFiles(item);
				break;
			case IDM_PROJECT_ADDFILESRECUSIVELY:
				if (item && (ProjectTree::kind(item) == ProjectTree::Project || ProjectTree::kind(item) == ProjectTree::Folder))
					addFilesFromDirectory(item);
				break;
			case IDM_PROJECT_DELETEFOLDER:
				if (item && (ProjectTree::kind(item) == ProjectTree::Project || ProjectTree::kind(item) == ProjectTree::Folder))
				{
					bool remove = true;
					if (item->childCount())
						remove = ask("ProjectPanelRemoveFolderFromProject", {}, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes;
					if (remove)
					{
						auto *parent = item->parent();
						delete item;
						setDirty(true);
						updateIcon(parent);
					}
				}
				break;
			case IDM_PROJECT_DELETEFILE:
				if (item && ProjectTree::kind(item) == ProjectTree::File
					&& ask("ProjectPanelRemoveFileFromProject", {}, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes)
				{
					auto *parent = item->parent();
					delete item;
					setDirty(true);
					updateIcon(parent);
				}
				break;
			case IDM_PROJECT_MODIFYFILEPATH: modifyFilePath(item); break;
		}
	}
	void addFiles(QTreeWidgetItem *parent)
	{
		// Plain fallback in the original here as well.
		QFileDialog dialog(window(), menuLabel(IDM_PROJECT_ADDFILES), sharedDir(),
			NppUiLanguage::port("project.all-files-filter"));
		dialog.setAcceptMode(QFileDialog::AcceptOpen);
		dialog.setFileMode(QFileDialog::ExistingFiles);
		QStringList paths;
		if (dialog.exec() == QDialog::Accepted)
			paths = dialog.selectedFiles();
		visitDir(dialog.directory().absolutePath());
		if (paths.isEmpty())
			return;
		for (const auto &path : paths)
			addNode(ProjectTree::File, QFileInfo(path).fileName(), parent, QFileInfo(path).absoluteFilePath());
		parent->setExpanded(true);
		setDirty(true);
	}
	void addFilesFromDirectory(QTreeWidgetItem *parent)
	{
		QString initial = _lastDirectory;
		if (initial.isEmpty() && !_workspaceFilePath.isEmpty())
			initial = QFileInfo(_workspaceFilePath).absolutePath();
		const auto path = QFileDialog::getExistingDirectory(window(), menuLabel(IDM_PROJECT_ADDFILESRECUSIVELY), initial,
			QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
		if (path.isEmpty())
			return;
		_lastDirectory = QFileInfo(path).absoluteFilePath();
		if (!recursiveAddFiles(_lastDirectory, parent))
			return;  // an inaccessible root adds nothing — no dirty without addition
		parent->setExpanded(true);
		setDirty(true);
	}
	// The original recurses blindly — it simply never guards the descent on
	// any platform. On Linux symlinked directories are everyday objects, and
	// a link to an ancestor of the current branch would add the same tree
	// around in circles forever. The guard is the stat identity (device and
	// inode, symlinks followed) of the CURRENT branch only — canonical paths
	// would miss bind aliases of one directory, which share the inode, not
	// the path. A directory whose identity is already an ancestor is skipped
	// whole — no phantom cycle node — as is any directory that cannot be
	// stated reliably enough to enter; independent paths reaching the same
	// directory through different links stay untouched, as do plain
	// directories, explicit symlinks to files and the hidden-directory skip.
	struct DirIdentity { dev_t dev = 0; ino_t ino = 0; };
	static bool statDirectory(const QString &path, DirIdentity &identity)
	{
		struct stat st {};
		if (::stat(QFile::encodeName(path).constData(), &st) != 0 || !S_ISDIR(st.st_mode))
			return false;
		identity.dev = st.st_dev;
		identity.ino = st.st_ino;
		return true;
	}
public:
	// Entry point of the recursive addition — public so the regression probe
	// can verify the refusal contract directly; returns whether the descent
	// happened at all.
	bool recursiveAddFiles(const QString &path, QTreeWidgetItem *parent)
	{
		return recursiveAddFiles(path, parent, {}, {});
	}
private:
	// The entry re-stats the directory: between the first stat of a child and
	// the actual descent — node creation included — the path may have changed
	// identity or vanished. A failed stat or a mismatch against the selected
	// child refuses the descent without enumerating anything; the caller drops
	// the just-created node, so no phantom stays. This is still no atomic
	// snapshot of the tree — none exists — only a narrowing of the window.
	bool recursiveAddFiles(const QString &path, QTreeWidgetItem *parent, QVector<DirIdentity> branch, const DirIdentity &expected)
	{
		DirIdentity self;
		if (!statDirectory(path, self))
			return false;
		if (expected.ino && (self.dev != expected.dev || self.ino != expected.ino))
			return false;
		branch.append(self);
		QStringList files;
		const auto entries = QDir(path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Unsorted);
		for (const auto &entry : entries)
		{
			if (entry.isDir())
			{
				if (entry.isHidden())
					continue;
				DirIdentity target;
				if (!statDirectory(entry.absoluteFilePath(), target))
					continue;  // cannot enter reliably — no phantom node either
				bool ancestor = false;
				for (const auto &link : branch)
					if (link.dev == target.dev && link.ino == target.ino)
						ancestor = true;
				if (ancestor)
					continue;
				auto *folder = addNode(ProjectTree::Folder, entry.fileName(), parent);
				if (!recursiveAddFiles(entry.absoluteFilePath(), folder, branch, target))
					delete folder;  // the entry refused the descent — no phantom node
			}
			else if (entry.isFile())
				files.append(entry.absoluteFilePath());
		}
		for (const auto &file : files)
			addNode(ProjectTree::File, QFileInfo(file).fileName(), parent, file);
		return true;
	}
	void modifyFilePath(QTreeWidgetItem *item)
	{
		if (!item || ProjectTree::kind(item) != ProjectTree::File)
			return;
		QDialog dialog(window());
		dialog.setObjectName(QStringLiteral("projectFileRelocalizer"));
		// The dialog caption is the menu caption of its command, the buttons
		// the common catalog pair — all resolved at dialog time, so a language
		// switch after the panel's creation is picked up by the next opening.
		dialog.setWindowTitle(menuLabel(IDM_PROJECT_MODIFYFILEPATH));
		auto *layout = new QVBoxLayout(&dialog);
		auto *edit = new QLineEdit(ProjectTree::path(item), &dialog);
		edit->setObjectName(QStringLiteral("projectFilePathEdit"));
		layout->addWidget(edit);
		auto *buttons = new QHBoxLayout;
		buttons->addStretch(1);
		auto *ok = new QPushButton(NppUiLanguage::misc("common-ok", QStringLiteral("OK")), &dialog);
		auto *cancel = new QPushButton(NppUiLanguage::misc("common-cancel", QStringLiteral("Cancel")), &dialog);
		ok->setDefault(true);
		buttons->addWidget(ok);
		buttons->addWidget(cancel);
		layout->addLayout(buttons);
		connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
		connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
		if (dialog.exec() != QDialog::Accepted)
			return;
		const auto path = QDir::cleanPath(edit->text());
		if (path.isEmpty() || path == ProjectTree::path(item))
			return;
		_updating = true;
		item->setText(0, QFileInfo(path).fileName());
		_updating = false;
		item->setData(0, ProjectTree::PathRole, path);
		item->setToolTip(0, path);
		setDirty(true);
		updateIcon(item);
	}

	QTreeWidgetItem *_editing = nullptr;
	QString _oldName;
};
