#pragma once

#include <algorithm>
#include <functional>
#include <utility>

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QLockFile>
#include <QSettings>

#include "upstream-menu.h"
#include "recent-files-preferences.h"

class RecentFiles final : public QObject
{
public:
	RecentFiles(UpstreamMenu &menus, QSettings &settings, std::function<void(const QStringList &)> open) :
		QObject(&menus), _settings(settings), _open(std::move(open)),
		_restore(menus.activate(IDM_FILE_RESTORELASTCLOSEDFILE)),
		_openAll(menus.activate(IDM_OPEN_ALL_RECENT_FILE)), _clear(menus.activate(IDM_CLEAN_RECENT_FILE_LIST)),
		_menu(qobject_cast<QMenu *>(_restore->parent()))
	{
		// The upstream layout: the static template separator after Print Now
		// stays ahead of the first recent entry, the command group gets its own
		// separator before it and one more before Exit — inserted exactly once
		// here at construction, so nothing ever stacks.
		_beforeCommands = _menu->insertSeparator(_restore);
		_afterCommands = _menu->insertSeparator(menus.command(IDM_FILE_EXIT));
		connect(_restore, &QAction::triggered, this, [this] {
			refresh();
			if (!_paths.isEmpty())
				_open({_paths.first()});
		});
		connect(_openAll, &QAction::triggered, this, [this] {
			refresh();
			// Opening a path removes it. Iterate a snapshot from oldest to newest.
			auto paths = _paths;
			std::reverse(paths.begin(), paths.end());
			_open(paths);
		});
		connect(_clear, &QAction::triggered, this, [this] { change(Change::Clear, {}); });
		connect(_menu, &QMenu::aboutToShow, this, &RecentFiles::refresh);
		connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
			if (!_pending.isEmpty())
				refresh();
		});
		// The submenu mode of the original: a single "Recent Files" entry in
		// the File menu carrying the entries and the three commands inside.
		_submenu = new QMenu(NppUiLanguage::plainCaption(NppUiLanguage::menu("SubEntries", QStringLiteral("file-recentFiles"), QStringLiteral("&Recent Files"))), _menu);
		_submenu->setObjectName(QStringLiteral("recentFilesSubmenu"));
		// The static menu template of the original has no Recent Files popup:
		// the action stays out of the File menu until the submenu mode is on,
		// so the menu tree matches the resource row for row.
		_submenuAction = _submenu->menuAction();
		_submenuAction->setObjectName(QStringLiteral("recentFilesSubmenuAction"));
		_subSeparator = new QAction(_submenu);
		_subSeparator->setSeparator(true);
		_menu->parentWidget()->window()->installEventFilter(this);
		// Notepad_plus startup: unless the check is disabled, entries whose
		// file is missing never enter the list — once per process, never a
		// continuous re-validation of possibly removable drives.
		if (NppRecentFiles::checkAtLaunch(_settings))
		{
			auto paths = stored();
			paths.erase(std::remove_if(paths.begin(), paths.end(), [](const QString &path) {
				return !QFileInfo::exists(path);
			}), paths.end());
			if (paths != stored())
			{
				_settings.setValue(historyKey, paths);
				_settings.sync();
			}
		}
		refresh();
	}

	void closed(const QString &path)
	{
		if (!path.isEmpty() && QFileInfo(path).isFile())
			change(Change::Add, QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
	}

	void opened(const QString &path)
	{
		if (!path.isEmpty())
			change(Change::Remove, QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
	}

	// Immediate re-read of the settings-backed list: the live wiring of the
	// original preference page messages.
	void refreshNow() { refresh(); }

private:
	enum class Change { Add, Remove, Clear };
	struct Edit { Change operation; QString path; };
	static constexpr auto historyKey = "History/Files";
	QSettings &_settings;
	std::function<void(const QStringList &)> _open;
	QAction *_restore, *_openAll, *_clear;
	QMenu *_menu;
	QMenu *_submenu = nullptr;
	QAction *_submenuAction = nullptr;
	QAction *_subSeparator = nullptr;
	QAction *_beforeCommands, *_afterCommands;
	bool _inSubMenu = false;
	QList<QAction *> _rows;
	QStringList _paths;
	QList<Edit> _pending;

	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() == QEvent::WindowActivate)
			refresh();
		return QObject::eventFilter(object, event);
	}

	int limit() const { return NppRecentFiles::nbMaxFile(_settings); }

	QStringList stored() const
	{
		auto paths = _settings.value(historyKey).toStringList();
		paths.removeAll(QString());
		paths.removeDuplicates();
		return paths.mid(0, limit());
	}

	void refresh()
	{
		if (_pending.isEmpty())
		{
			_settings.sync();
			render(stored());
			return;
		}
		// Multiple editor processes share a settings file. Protect the complete read/modify/write.
		const QFileInfo config(_settings.fileName());
		QLockFile lock(config.absoluteFilePath() + ".history.lock");
		const bool locked = QDir().mkpath(config.absolutePath()) && lock.tryLock(250);
		if (locked)
			_settings.sync();
		auto paths = stored();
		for (const auto &edit : _pending)
			apply(paths, edit);
		if (locked)
		{
			if (paths != _settings.value(historyKey).toStringList())
			{
				_settings.setValue(historyKey, paths);
				_settings.sync();
			}
			if (_settings.status() == QSettings::NoError)
				_pending.clear();
		}
		// Pending changes remain usable locally and are merged when the lock becomes available.
		render(paths);
	}

	void change(Change operation, const QString &path)
	{
		_pending.append({operation, path});
		refresh();
	}

	void apply(QStringList &paths, const Edit &edit) const
	{
		if (edit.operation == Change::Clear)
			paths.clear();
		else
		{
			const auto canonical = QFileInfo(edit.path).canonicalFilePath();
			paths.removeIf([&](const QString &entry) {
				return entry == edit.path || (!canonical.isEmpty() && QFileInfo(entry).canonicalFilePath() == canonical);
			});
			if (edit.operation == Change::Add && limit() > 0)
			{
				paths.prepend(edit.path);
				paths = paths.mid(0, limit());
			}
		}
	}

	// BuildMenuFileName of the original: the ordinal accelerator prefix, then
	// the full path for a negative custom length, only the file name for zero
	// and the middle-compacted path for a positive maximum length. The two
	// ends survive names of at least MAX_PATH UTF-16 units in every mode.
	// QString is UTF-16: an astral character is two code units and a plain
	// left/right cut can land inside a surrogate pair. Pull the cut off the
	// lead/trail half so no broken character ever reaches the menu.
	static QString safeLeft(const QString &text, int count)
	{
		auto cut = text.left(count);
		if (!cut.isEmpty() && cut.back().isHighSurrogate())
			cut.chop(1);
		return cut;
	}

	static QString safeRight(const QString &text, int count)
	{
		auto cut = text.right(count);
		if (!cut.isEmpty() && cut.front().isLowSurrogate())
			cut.remove(0, 1);
		return cut;
	}

	static QString compacted(QString path, int length)
	{
		if (length > 0)
		{
			if (path.size() <= length)
				return path;
			if (length <= 3)
			{
				// No room for a meaningful ellipsis inside the budget:
				// PathCompactPathEx truncates rather than overflow.
				return safeLeft(path, length);
			}
			// PathCompactPathEx keeps the head and the tail around an
			// ellipsis inside the length budget; the port splits the budget
			// in halves because it cannot split on Windows path components.
			const int keep = length - 3;
			const int head = keep / 2;
			return safeLeft(path, head) + QStringLiteral("...") + safeRight(path, keep - head);
		}
		if (length == 0)
			path = path.section(u'/', -1);
		if (path.size() >= 260)
			path = safeLeft(path, 127) + QStringLiteral("...") + safeRight(path, 130);
		return path;
	}

	static QString label(int row, const QString &path, int length)
	{
		auto number = QString::number(row + 1);
		number.insert(number.size() - 1, '&');
		auto text = compacted(path, length);
		text.replace('&', "&&").replace('\t', "\\t").replace('\r', "\\r").replace('\n', "\\n");
		return number + ": " + text;
	}

	void render(const QStringList &paths)
	{
		_paths = paths;
		const bool sub = NppRecentFiles::inSubMenu(_settings);
		if (sub != _inSubMenu)
		{
			// The NPPM_INTERNAL_RECENTFILELIST_SWITCH of the original: the
			// entries and the command group move between the File menu and
			// the Recent Files submenu of the running editor.
			_inSubMenu = sub;
			relayout();
		}
		while (_rows.size() < paths.size())
		{
			const int row = static_cast<int>(_rows.size());
			auto *item = new QAction(_menu);
			item->setData(IDM_FILEMENU_LASTONE + 1 + row);
			_rows.append(item);
			connect(item, &QAction::triggered, this, [this, row] {
				if (row < _paths.size())
					_open({_paths.at(row)});
			});
			placeRow(item);
		}
		const int length = NppRecentFiles::customLength(_settings);
		for (int row = 0; row < _rows.size(); ++row)
		{
			auto *item = _rows.at(row);
			if (row < paths.size())
			{
				item->setText(label(row, paths.at(row), length));
				item->setToolTip(paths.at(row));
			}
			item->setVisible(row < paths.size());
		}
		// Like updateMenu of the original an empty list removes everything in
		// both modes; adjacent hidden separators collapse on their own.
		const bool any = !paths.isEmpty();
		for (auto *action : {_beforeCommands, _restore, _openAll, _clear, _afterCommands})
			action->setVisible(any);
		_submenuAction->setVisible(any && _inSubMenu);
		_subSeparator->setVisible(any);
	}

	// The entry rows live in the File menu before the command separators in
	// the direct mode and inside the submenu ahead of its command separator
	// in the submenu mode.
	void placeRow(QAction *item)
	{
		// QAction can belong to several widgets at once: inserting into the
		// other menu never detaches it, so the move is explicit.
		_menu->removeAction(item);
		_submenu->removeAction(item);
		if (_inSubMenu)
			_submenu->insertAction(_subSeparator, item);
		else
			_menu->insertAction(_beforeCommands, item);
	}

	void relayout()
	{
		for (auto *row : _rows)
			placeRow(row);
		if (_inSubMenu)
		{
			// The popup takes the place of the direct entries, ahead of the
			// command separator; the commands keep their order below the
			// entries inside it.
			_menu->insertAction(_beforeCommands, _submenuAction);
			for (auto *action : {_restore, _openAll, _clear})
			{
				_menu->removeAction(action);
				_submenu->removeAction(action);
			}
			for (auto *action : {_subSeparator, _restore, _openAll, _clear})
				_submenu->addAction(action);
		}
		else
		{
			// Switching off removes the dynamic popup row entirely.
			_menu->removeAction(_submenuAction);
			for (auto *action : {_restore, _openAll, _clear})
			{
				_menu->removeAction(action);
				_submenu->removeAction(action);
				_menu->insertAction(_afterCommands, action);
			}
		}
	}
};
