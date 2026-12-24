#pragma once

#include <QAction>
#include <QHash>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QSet>

#include "../PowerEditor/src/menuCmdID.h"
#include "ui-language.h"
// The generated menu-data.inc below names the port-only language command
// IDM_LANG_BSL among the upstream ids — the header must stay self-sufficient
// for every compilation unit that only ever wanted the upstream menu model.
#include "port-languages.h"

class UpstreamMenu : public QObject
{
public:
	explicit UpstreamMenu(QMenuBar *bar);
	QAction *command(int id) const { return _commands.value(id); }
	QAction *activate(int id);
	QMenu *windowMenu() const { return _windowMenu; }
	QMenu *pluginsMenu() const { return _pluginsMenu; }
	QMenu *documentListMenu() const { return _documentListMenu; }
	QMenu *macroMenu() const { return _macroMenu; }

	struct CommandInfo
	{
		int id = 0;
		QString name;
		QString category;
		QList<QKeySequence> defaultBindings;
		QList<QKeySequence> bindings;
	};
	QVector<CommandInfo> commandInfos() const;
	int commandByMenuEntryItemName(const QString &menuEntryName, const QString &menuItemName) const;
	QString englishCommandName(int id) const { return _englishLabels.value(id); }
	QList<QKeySequence> defaultBindings(int id) const { return _bindings.value(id); }
	bool hasShortcutOverride(int id) const { return _shortcutOverrides.contains(id); }
	void retranslate();
	void setShortcutOverride(int id, const QList<QKeySequence> &bindings);
	void clearShortcutOverride(int id);

private:
	static QString purge(QString text)
	{
		return NppUiLanguage::plainCaption(text.section(u'\t', 0, 0));
	}
	void applyShortcut(int id);
	QMenuBar *_bar = nullptr;
	QHash<int, QAction *> _commands;
	QHash<int, QList<QKeySequence>> _bindings;
	QHash<int, QList<QKeySequence>> _shortcutOverrides;
	QHash<int, QString> _baseLabels;
	QHash<int, QString> _defaultLegends;
	QHash<int, QString> _categories;
	QHash<int, QString> _englishLabels;
	QHash<QString, int> _englishCommandIds;
	QVector<int> _commandOrder;
	// Live retranslation state: the raw upstream English labels (mnemonics and
	// ellipses intact) are the compiled-in fallback of every lookup, folder
	// titles are re-read through their Entries/SubEntries key, and only the
	// commands already activated get their shortcuts re-applied — re-applying
	// bindings to inactive entries would reserve them in the editor, which the
	// construction path deliberately avoids.
	QHash<int, QString> _rawEnglishLabels;
	QHash<int, QString> _categoryKeys;
	QHash<int, QString> _categoryEnglish;
	QSet<int> _activated;
	struct Folder
	{
		QPointer<QMenu> menu;
		QString key;
		QString english;
		int depth = 0;
	};
	QVector<Folder> _folders;
	QMenu *_windowMenu = nullptr;
	QMenu *_pluginsMenu = nullptr;
	QMenu *_documentListMenu = nullptr;
	QMenu *_macroMenu = nullptr;
};

inline UpstreamMenu::UpstreamMenu(QMenuBar *bar) : QObject(bar), _bar(bar)
{
	enum class Kind { Menu, Window, DropList, Command, RecentCommand, QuickCommand, Separator };
	struct Entry
	{
		int depth;
		Kind kind;
		int id;
		const char *label;
		const char *folderKey;
		const char *keyLabel;
		const char *keys;
	};
	static constexpr Entry entries[]{
#include "menu-data.inc"
	};

	bar->setNativeMenuBar(false);
	auto *right = new QMenuBar(bar);
	right->setNativeMenuBar(false);
	bar->setCornerWidget(right, Qt::TopRightCorner);
	QList<QMenu *> parents;
	QStringList menuLabels, englishLabels, folderKeys;
	for (const auto &entry : entries)
	{
		parents.resize(entry.depth);
		menuLabels.resize(entry.depth);
		englishLabels.resize(entry.depth);
		folderKeys.resize(entry.depth);
		const auto englishLabel = QString::fromUtf8(entry.label);
		auto label = englishLabel;
		if (entry.kind == Kind::Command || entry.kind == Kind::RecentCommand)
			label = NppUiLanguage::menu("Commands", QString::number(entry.id), label);
		else if (*entry.folderKey)
			label = NppUiLanguage::menu(entry.depth ? "SubEntries" : "Entries", QString::fromLatin1(entry.folderKey), label);
		auto *parent = parents.isEmpty() ? nullptr : parents.last();
		switch (entry.kind)
		{
			case Kind::Menu:
			case Kind::Window:
			case Kind::DropList:
			{
				auto *menubar = entry.kind == Kind::DropList ? right : bar;
				auto *menu = parent ? parent->addMenu(label) : menubar->addMenu(label);
				menu->setSeparatorsCollapsible(false);
				parents.append(menu);
				menuLabels.append(label);
				englishLabels.append(englishLabel);
				folderKeys.append(QString::fromLatin1(entry.folderKey));
				if (*entry.folderKey)
					_folders.append({menu, QString::fromLatin1(entry.folderKey), englishLabel, entry.depth});
				if (entry.kind == Kind::Window)
					_windowMenu = menu;
				if (entry.depth == 0 && std::string_view(entry.folderKey) == "Plugins")
					_pluginsMenu = menu;
				if (entry.depth == 0 && std::string_view(entry.folderKey) == "macro")
					_macroMenu = menu;
				if (entry.kind == Kind::DropList)
					_documentListMenu = menu;
				break;
			}
			case Kind::Separator:
				parent->addSeparator();
				break;
			case Kind::Command:
			case Kind::RecentCommand:
			{
				auto *action = parent->addAction(label);
				action->setEnabled(false);
				if (entry.kind == Kind::RecentCommand)
					action->setVisible(false);
				action->setData(entry.id);
				if (!_commands.contains(entry.id))
					_commandOrder.append(entry.id);
				_commands.insert(entry.id, action);
				_baseLabels.insert(entry.id, label);
				_englishLabels.insert(entry.id, purge(englishLabel));
				_rawEnglishLabels.insert(entry.id, englishLabel);
				_categories.insert(entry.id, menuLabels.isEmpty() ? QString() : NppUiLanguage::plainCaption(menuLabels.first()));
				_categoryKeys.insert(entry.id, folderKeys.isEmpty() ? QString() : folderKeys.first());
				_categoryEnglish.insert(entry.id, englishLabels.isEmpty() ? QString() : englishLabels.first());
				if (!englishLabels.isEmpty())
				{
					const QString key = purge(englishLabels.first()).toCaseFolded() + u'\n' + purge(englishLabel).toCaseFolded();
					if (!_englishCommandIds.contains(key))
						_englishCommandIds.insert(key, entry.id);
				}
				if (*entry.keys)
				{
					// Show unavailable bindings in the menu without reserving them in the editor.
					action->setText(label + '\t' + QString::fromUtf8(entry.keyLabel));
					_defaultLegends.insert(entry.id, QString::fromUtf8(entry.keyLabel));
					_bindings.insert(entry.id, QKeySequence::listFromString(
						QString::fromLatin1(entry.keys), QKeySequence::PortableText));
				}
				break;
			}
			case Kind::QuickCommand:
			{
				auto *source = command(entry.id);
				auto *quick = right->addAction(label);
				quick->setEnabled(source->isEnabled());
				connect(source, &QAction::changed, quick, [quick, source] { quick->setEnabled(source->isEnabled()); });
				connect(quick, &QAction::triggered, source, &QAction::trigger);
				break;
			}
		}
	}
}

inline int UpstreamMenu::commandByMenuEntryItemName(const QString &menuEntryName, const QString &menuItemName) const
{
	return _englishCommandIds.value(purge(menuEntryName).toCaseFolded() + u'\n' + purge(menuItemName).toCaseFolded(), -1);
}

inline QVector<UpstreamMenu::CommandInfo> UpstreamMenu::commandInfos() const
{
	QVector<CommandInfo> result;
	for (const int id : _commandOrder)
	{
		auto *action = _commands.value(id);
		if (!action)
			continue;
		CommandInfo info;
		info.id = id;
		info.name = NppUiLanguage::plainCaption(_baseLabels.value(id));
		info.category = _categories.value(id);
		info.defaultBindings = _bindings.value(id);
		info.bindings = _shortcutOverrides.contains(id) ? _shortcutOverrides.value(id) : info.defaultBindings;
		result.append(info);
	}
	return result;
}

inline void UpstreamMenu::setShortcutOverride(int id, const QList<QKeySequence> &bindings)
{
	if (!_commands.contains(id))
		return;
	_shortcutOverrides.insert(id, bindings);
	applyShortcut(id);
}

inline void UpstreamMenu::clearShortcutOverride(int id)
{
	if (!_commands.contains(id))
		return;
	_shortcutOverrides.remove(id);
	applyShortcut(id);
}

inline void UpstreamMenu::applyShortcut(int id)
{
	auto *action = command(id);
	if (!action)
		return;
	action->setShortcuts(_shortcutOverrides.contains(id) ? _shortcutOverrides.value(id) : _bindings.value(id));
	QString label = _baseLabels.value(id, action->text().section('\t', 0, 0));
	if (!_shortcutOverrides.contains(id))
	{
		// Qt displays its primary binding automatically. Preserve the upstream
		// legend when it spells the key differently or lists multiple bindings.
		// RTL Qt translations may wrap the key name in invisible bidirectional
		// control characters (qtbase_fa wraps F1 in LRE/PDF): formatting marks
		// do not change the legend, so the redundancy comparison strips them.
		const QString legend = _defaultLegends.value(id);
		QString nativeShortcut;
		for (const QChar ch : action->shortcut().toString(QKeySequence::NativeText))
			if (ch.category() != QChar::Other_Format)
				nativeShortcut += ch;
		if (!legend.isEmpty() && legend != nativeShortcut)
			label += '\t' + legend;
	}
	action->setText(label);
}

inline QAction *UpstreamMenu::activate(int id)
{
	auto *action = command(id);
	if (action)
	{
		_activated.insert(id);
		applyShortcut(id);
		// Menu-owned shortcuts alone do not reach the shortcut map reliably
		// (and never while the menu bar is hidden in fullscreen/post-it):
		// the action must belong to the window widget itself. The object is
		// shared with the menu, so nothing is duplicated or ambiguous.
		if (_bar && _bar->parentWidget())
			_bar->parentWidget()->addAction(action);
		action->setEnabled(true);
	}
	return action;
}

// changeMenuLang of the original: every menu and command caption is re-read
// from the freshly loaded catalog. Actions, shortcuts, check states, slots
// and the menu objects themselves are untouched — only the texts move — so a
// repeated switch cannot multiply connections and no binding is ever lost.
inline void UpstreamMenu::retranslate()
{
	for (const auto &folder : std::as_const(_folders))
		if (folder.menu)
			folder.menu->setTitle(NppUiLanguage::menu(folder.depth ? "SubEntries" : "Entries", folder.key, folder.english));
	for (const int id : _commandOrder)
	{
		auto *action = _commands.value(id);
		if (!action)
			continue;
		const QString rawEnglish = _rawEnglishLabels.value(id);
		const QString label = NppUiLanguage::menu("Commands", QString::number(id), rawEnglish);
		_baseLabels.insert(id, label);
		const QString topKey = _categoryKeys.value(id);
		if (!topKey.isEmpty())
			_categories.insert(id, NppUiLanguage::plainCaption(NppUiLanguage::menu("Entries", topKey, _categoryEnglish.value(id))));
		if (_activated.contains(id))
			applyShortcut(id);
		else
		{
			const QString legend = _defaultLegends.value(id);
			action->setText(legend.isEmpty() ? label : label + '\t' + legend);
		}
	}
}
