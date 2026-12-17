#pragma once

// IDD_PREFERENCE_SUB_LANGUAGE of the original preference.rc: the Language Menu
// group with the Available/Disabled pair of list boxes, the -> / <- move
// buttons (double-click moves too), the Make-language-menu-compact checkbox
// with its next-launch warning and the SQL backslash-escape checkbox. The two
// static menu layouts of the Win32 resource — flat and letter-grouped — are
// independent hand-ordered lists, so restructuring replays the exact upstream
// order captured in language-menu-order.inc instead of re-sorting. Exclusion
// is purely a menu-visibility matter exactly like the original DeleteMenu:
// extension detection, open documents, user-defined languages, indentation,
// shortcuts and session restore never consult it.

#include <functional>

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QSet>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>
#include <QWidget>

#include "ui-language.h"
#include "port-languages.h"
#include "../PowerEditor/src/menuCmdID.h"
#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"

namespace NppLanguageMenu
{
#include "language-menu-order.inc"

inline constexpr char compactKey[] = "LanguageMenu/compact";
inline constexpr char excludedKey[] = "LanguageMenu/excluded";
inline constexpr char sqlBackslashKey[] = "LanguageMenu/sqlBackslashEscape";

inline bool compact(const QSettings &prefs)
{
	return prefs.value(QLatin1String(compactKey), true).toBool();
}

inline bool sqlBackslashEscape(const QSettings &prefs)
{
	return prefs.value(QLatin1String(sqlBackslashKey), true).toBool();
}

inline QSet<int> excluded(const QSettings &prefs)
{
	QSet<int> result;
	for (const QString &text : prefs.value(QLatin1String(excludedKey)).toStringList())
	{
		bool ok = false;
		const int id = text.toInt(&ok);
		if (ok)
			result.insert(id);
	}
	return result;
}

inline void setExcluded(QSettings &prefs, const QSet<int> &ids)
{
	QStringList out;
	for (int id : ids)
		out.append(QString::number(id));
	std::sort(out.begin(), out.end());
	prefs.setValue(QLatin1String(excludedKey), out);
}

// Every command of either static layout, in the flat layout's order.
inline QList<int> allCommands()
{
	QList<int> result;
	for (int id : languageMenuFlatOrder)
		result.append(id);
	return result;
}

// Rebuilds the language section of the menu exactly as the upstream pair of
// static layouts produces it once the excluded commands are deleted: the flat
// list or the first-letter groups in the exact resource order, empty letter
// groups simply never appearing. Actions are shared with the rest of the
// application and never destroyed — only their placement moves, mirroring
// DeleteMenu/InsertMenu of the original.
//
// Ownership, unlike the first iteration of this port: QMenu::addAction(text)
// parents every generated QAction to the menu it first lands in, so the
// stock compact layout makes the letter submenus the owners of their language
// actions. Deleting an emptied submenu — even a re-created lookalike — would
// destroy those actions with it and leave dangling entries in the command
// table. Therefore restructure() reparents every language action to the
// top-level language menu once, and letter submenus are never deleted at all:
// emptied groups are only unlinked from the menu and kept in the caller-owned
// pool (bounded by the alphabet, destroyed together with the menu that owns
// them as children).
inline void reparentActions(QMenu *langMenu, const std::function<QAction *(int)> &actionFor)
{
	for (int id : languageMenuFlatOrder)
		if (auto *action = actionFor(id))
			action->setParent(langMenu);
	if (auto *text = actionFor(IDM_LANG_TEXT))
		text->setParent(langMenu);
}

// Case-sensitive ordering of lstrcmp used by the original restore scan.
inline bool lessCs(const QString &a, const QString &b)
{
	return QString::compare(a, b, Qt::CaseSensitive) < 0;
}

// getNameStrFromCmd of the original strips every '&' mnemonic and truncates
// the tabbed shortcut legend — the list boxes show plain language names even
// when a localization decorates the menu entry with an accelerator.
inline QString itemName(QAction *action)
{
	QString name = action ? action->text() : QString();
	if (const int tab = name.indexOf(u'\t'); tab >= 0)
		name.truncate(tab);
	return NppUiLanguage::plainCaption(name);
}

// The first separator of the language menu — the one right below
// "None (Normal Text)" in the stock layout, which survives every move.
inline int headSeparator(const QList<QAction *> &actions)
{
	for (int i = 0; i < actions.size(); ++i)
		if (actions.at(i)->isSeparator())
			return i;
	return -1;
}

inline QString entryName(QAction *action)
{
	if (auto *sub = action->menu())
		return sub->title();
	return itemName(action);
}

inline void restructure(QMenu *langMenu, const std::function<QAction *(int)> &actionFor, bool compactMode, const QSet<int> &excludedIds,
	QHash<char, QMenu *> &pool)
{
	if (!langMenu)
		return;
	auto *text = actionFor(IDM_LANG_TEXT);
	if (!text)
		return;
	reparentActions(langMenu, actionFor);

	// Locate the section: the separator right after "None (Normal Text)" up to
	// the next separator (the tail before the user-defined-language entries).
	QAction *headSep = nullptr, *tailSep = nullptr;
	bool seenText = false;
	for (auto *action : langMenu->actions())
	{
		if (action == text)
		{
			seenText = true;
			continue;
		}
		if (!seenText)
			continue;
		if (action->isSeparator())
		{
			if (!headSep)
				headSep = action;
			else
			{
				tailSep = action;
				break;
			}
		}
	}
	if (!headSep || !tailSep)
		return;

	// Detach every language action and unlink every letter submenu currently
	// sitting in the section; the submenu objects themselves are harvested
	// into the pool for reuse instead of being destroyed.
	const auto current = langMenu->actions();
	bool inside = false;
	for (auto *action : current)
	{
		if (action == headSep)
		{
			inside = true;
			continue;
		}
		if (action == tailSep)
			break;
		if (!inside)
			continue;
		if (auto *sub = action->menu())
		{
			// Every member leaves the group: an excluded command must not
			// survive the rebuild inside it, and the replay below re-inserts
			// the live ones in exact resource order. The actions themselves
			// are already parented to the language menu, so detaching is safe.
			for (auto *child : sub->actions())
				sub->removeAction(child);
			langMenu->removeAction(action);
			const QString title = sub->title();
			if (title.size() == 1 && title.at(0).isLetter())
			{
				if (!sub->parent())
					sub->setParent(langMenu);
				pool.insert(title.at(0).toUpper().toLatin1(), sub);
			}
			continue;
		}
		langMenu->removeAction(action);
	}

	// "None (Normal Text)" is part of the exclusion pool of the original:
	// excluded means deleted from the menu outright, not hidden.
	if (excludedIds.contains(IDM_LANG_TEXT))
		langMenu->removeAction(text);
	else if (!langMenu->actions().contains(text))
		langMenu->insertAction(headSep, text);

	if (!compactMode)
	{
		for (int id : languageMenuFlatOrder)
		{
			if (excludedIds.contains(id))
				continue;
			if (auto *action = actionFor(id))
				langMenu->insertAction(tailSep, action);
		}
	}
	else
	{
		for (const auto &entry : languageMenuCompactOrder)
		{
			if (excludedIds.contains(entry.command))
				continue;
			auto *action = actionFor(entry.command);
			if (!action)
				continue;
			if (!entry.letter)
			{
				langMenu->insertAction(tailSep, action);
				continue;
			}
			QMenu *group = pool.value(entry.letter);
			const bool fresh = !group || !langMenu->actions().contains(group->menuAction());
			if (!group)
			{
				group = new QMenu(QString(QChar(entry.letter)), langMenu);
				pool.insert(entry.letter, group);
			}
			group->addAction(action);
			if (fresh)
			{
				// First member of this letter in resource order: the group
				// itself takes the position, later members join it in place.
				langMenu->insertMenu(tailSep, group);
			}
		}
	}
}

// The live DeleteMenu half of the original move logic: the command disappears
// from wherever it currently sits; in the compact arrangement a letter group
// left empty by the removal is unlinked from the menu exactly like the
// RemoveMenu/DestroyMenu scan of the original — except that the submenu object
// itself survives in the pool, because Qt unlike Win32 makes it the owner of
// the actions created inside it.
inline void detachLanguage(QMenu *langMenu, QAction *action, bool compactMode, QHash<char, QMenu *> &pool)
{
	if (!langMenu || !action)
		return;
	if (langMenu->actions().contains(action))
		langMenu->removeAction(action);
	else
		for (auto *group : pool)
			if (group->actions().contains(action))
			{
				group->removeAction(action);
				break;
			}
	if (!compactMode)
		return;
	for (auto *entry : langMenu->actions())
	{
		auto *sub = entry->menu();
		if (!sub || sub->title().size() != 1 || !sub->title().at(0).isLetter())
			continue;
		if (sub->actions().isEmpty())
		{
			pool.insert(sub->title().at(0).toUpper().toLatin1(), sub);
			langMenu->removeAction(entry);
			break;
		}
	}
}

// The live InsertMenu half, preferenceDlg.cpp IDC_BUTTON_RESTORE: starting
// after the first separator the scan walks the existing entries and stops at
// the next separator or at the first entry sorting after the restored name
// (case-sensitive lstrcmp). In the compact arrangement a letter submenu whose
// caption starts with the same first letter is entered instead, and when no
// such group exists a fresh one is created at the scanned position — which is
// how the loose XML/YAML/KIX entries of the static layout come back as real
// X/Y/K letter groups. Where the original's scan inside a letter group is
// derailed by an upstream indexing slip (it keeps reading the outer menu and
// effectively lands at position 0/1), the port follows the documented intent
// "Search in it instead" and inserts alphabetically inside the group.
inline void insertRestored(QMenu *langMenu, QAction *action, const QString &name, bool compactMode, QHash<char, QMenu *> &pool)
{
	if (!langMenu || !action)
		return;
	const auto actions = langMenu->actions();
	const int head = headSeparator(actions);
	if (head < 0)
		return;
	const QChar firstLetter = name.isEmpty() ? QChar() : name.at(0).toUpper();

	const auto insertInside = [](QMenu *group, QAction *act, const QString &inserted) {
		const auto children = group->actions();
		for (auto *child : children)
		{
			if (child->isSeparator())
				break;
			if (lessCs(inserted, itemName(child)))
			{
				group->insertAction(child, act);
				return;
			}
		}
		group->addAction(act);
	};

	int stop = actions.size();
	for (int x = head + 1; x < actions.size(); ++x)
	{
		auto *entry = actions.at(x);
		const QString text = entryName(entry);
		if (auto *sub = entry->menu(); sub && !text.isEmpty() && text.at(0).toUpper() == firstLetter)
		{
			insertInside(sub, action, name);
			return;
		}
		if (entry->isSeparator() || lessCs(name, text))
		{
			stop = x;
			break;
		}
	}
	QAction *before = stop < actions.size() ? actions.at(stop) : nullptr;
	if (!compactMode)
	{
		langMenu->insertAction(before, action);
		return;
	}
	// No letter group was entered: create or revive one at the scanned
	// position and seed it with the restored entry as its first member.
	const char letter = firstLetter.toUpper().toLatin1();
	QMenu *group = pool.value(letter);
	if (!group)
	{
		group = new QMenu(QString(firstLetter.toUpper()), langMenu);
		pool.insert(letter, group);
	}
	group->setTitle(QString(firstLetter.toUpper()));
	if (!langMenu->actions().contains(group->menuAction()))
		langMenu->insertMenu(before, group);
	if (!group->actions().contains(action))
		insertInside(group, action, name);
}

struct Item
{
	int command;
	QString name;
};

// The case-insensitive ordering of LangMenuItem::operator< of the original.
inline bool lessThan(const Item &a, const Item &b)
{
	return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
}

inline QList<Item> sortedItems(const std::function<QAction *(int)> &actionFor, const QSet<int> &excludedIds, bool wantExcluded)
{
	QList<Item> result;
	for (int id : languageMenuFlatOrder)
	{
		if (excludedIds.contains(id) != wantExcluded)
			continue;
		auto *action = actionFor(id);
		if (!action)
			continue;
		result.append({id, itemName(action)});
	}
	std::stable_sort(result.begin(), result.end(), lessThan);
	return result;
}
}

namespace NppLanguageMenu
{
// The dialog page of IDD_PREFERENCE_SUB_LANGUAGE. actionFor resolves the menu
// action of a language command (the original reads the names straight off the
// menu, so localization is inherited the same way); applyMove performs the
// live DeleteMenu/InsertMenu of the moved command on the menu bar exactly like
// the original button handler, and applySql rebroadcasts
// the sql.backslash.escapes property to the open SQL documents like
// NPPM_INTERNAL_SQLBACKSLASHESCAPE.
inline QWidget *page(QWidget *parent, QSettings &prefs,
	const std::function<QAction *(int)> &actionFor,
	const std::function<void(int, bool)> &applyMove,
	const std::function<void(bool)> &applySql)
{
	const auto label = [](int id) { return NppUiLanguage::dialog("Preference/Language", id); };
	auto *page = new QWidget(parent);
	auto *layout = new QVBoxLayout(page);
	auto *group = new QGroupBox(label(IDC_CHECK_LANGMENU_GR_STATIC), page);
	auto *groupLayout = new QVBoxLayout(group);
	auto *compactBox = new QCheckBox(label(IDC_CHECK_LANGMENUCOMPACT), group);
	compactBox->setObjectName(QStringLiteral("langMenuCompact"));
	compactBox->setChecked(compact(prefs));
	groupLayout->addWidget(compactBox);

	auto *row = new QHBoxLayout;
	auto *availableColumn = new QVBoxLayout;
	auto *availableLabel = new QLabel(label(IDC_ENABLEDITEMS_STATIC), group);
	availableLabel->setAlignment(Qt::AlignHCenter);
	auto *available = new QListWidget(group);
	available->setObjectName(QStringLiteral("langMenuAvailableList"));
	availableLabel->setBuddy(available);
	availableColumn->addWidget(availableLabel);
	availableColumn->addWidget(available);
	row->addLayout(availableColumn);

	auto *buttonsColumn = new QVBoxLayout;
	auto *remove = new QPushButton(NppUiLanguage::dialog("Preference/Language", IDC_BUTTON_REMOVE, QStringLiteral("->")), group);
	remove->setObjectName(QStringLiteral("langMenuRemoveButton"));
	auto *restore = new QPushButton(NppUiLanguage::dialog("Preference/Language", IDC_BUTTON_RESTORE, QStringLiteral("<-")), group);
	restore->setObjectName(QStringLiteral("langMenuRestoreButton"));
	buttonsColumn->addStretch(1);
	buttonsColumn->addWidget(remove);
	buttonsColumn->addWidget(restore);
	buttonsColumn->addStretch(1);
	row->addLayout(buttonsColumn);

	auto *disabledColumn = new QVBoxLayout;
	auto *disabledLabel = new QLabel(label(IDC_DISABLEDITEMS_STATIC), group);
	disabledLabel->setAlignment(Qt::AlignHCenter);
	auto *disabled = new QListWidget(group);
	disabled->setObjectName(QStringLiteral("langMenuDisabledList"));
	disabledLabel->setBuddy(disabled);
	disabledColumn->addWidget(disabledLabel);
	disabledColumn->addWidget(disabled);
	row->addLayout(disabledColumn);
	groupLayout->addLayout(row);
	layout->addWidget(group);

	auto *sqlBox = new QCheckBox(label(IDC_CHECK_BACKSLASHISESCAPECHARACTERFORSQL), page);
	sqlBox->setObjectName(QStringLiteral("langMenuSqlBackslash"));
	sqlBox->setChecked(sqlBackslashEscape(prefs));
	layout->addWidget(sqlBox);
	layout->addStretch(1);

	// The pool of the original covers IDM_LANG_TEXT too — "None (Normal Text)"
	// can be moved to the disabled side like any other language.
	const auto items = [&actionFor](const QSet<int> &excludedIds, bool wantExcluded) {
		auto list = sortedItems(actionFor, excludedIds, wantExcluded);
		if (auto *text = actionFor(IDM_LANG_TEXT); text && excludedIds.contains(IDM_LANG_TEXT) == wantExcluded)
		{
			list.append({IDM_LANG_TEXT, itemName(text)});
			std::stable_sort(list.begin(), list.end(), lessThan);
		}
		return list;
	};

	const auto fill = [available, disabled, &items](const QSet<int> &excludedIds) {
		// The initial fill of the original is sorted; items moved later are
		// appended at the end of the destination box exactly like LB_ADDSTRING.
		available->clear();
		disabled->clear();
		for (const auto &item : items(excludedIds, false))
		{
			auto *row = new QListWidgetItem(item.name, available);
			row->setData(Qt::UserRole, item.command);
		}
		for (const auto &item : items(excludedIds, true))
		{
			auto *row = new QListWidgetItem(item.name, disabled);
			row->setData(Qt::UserRole, item.command);
		}
	};
	fill(excluded(prefs));
	remove->setEnabled(false);
	restore->setEnabled(false);

	// LBN_SELCHANGE of the original: selecting in one box clears the other
	// selection and only the matching direction button wakes up.
	const auto syncButtons = [available, disabled, remove, restore](QListWidget *source) {
		if (!source->currentItem())
			return;
		if (source == available)
		{
			disabled->setCurrentItem(nullptr);
			remove->setEnabled(true);
			restore->setEnabled(false);
		}
		else
		{
			available->setCurrentItem(nullptr);
			restore->setEnabled(true);
			remove->setEnabled(false);
		}
	};
	QObject::connect(available, &QListWidget::itemSelectionChanged, available, [syncButtons, available] { syncButtons(available); });
	QObject::connect(disabled, &QListWidget::itemSelectionChanged, disabled, [syncButtons, disabled] { syncButtons(disabled); });

	const auto move = [&prefs, available, disabled, remove, restore, applyMove](QListWidget *from, QListWidget *to, QPushButton *enable, QPushButton *disable) {
		auto *row = from->currentItem();
		if (!row)
			return;
		const int command = row->data(Qt::UserRole).toInt();
		// LB_ADDSTRING appends: the moved item lands at the end of the
		// destination box instead of re-sorting into place.
		auto *moved = new QListWidgetItem(row->text(), to);
		moved->setData(Qt::UserRole, command);
		delete row;
		auto ids = excluded(prefs);
		if (from == available)
			ids.insert(command);
		else
			ids.remove(command);
		setExcluded(prefs, ids);
		to->setCurrentItem(moved);
		from->setCurrentItem(nullptr);
		enable->setEnabled(true);
		disable->setEnabled(false);
		applyMove(command, from == available);
	};
	QObject::connect(remove, &QPushButton::clicked, page, [move, available, disabled, restore, remove] {
		move(available, disabled, restore, remove);
	});
	QObject::connect(restore, &QPushButton::clicked, page, [move, available, disabled, restore, remove] {
		move(disabled, available, remove, restore);
	});
	// LBN_DBLCLK of the original fires the button belonging to the clicked box.
	QObject::connect(available, &QListWidget::itemDoubleClicked, page, [move, available, disabled, restore, remove](QListWidgetItem *) {
		move(available, disabled, restore, remove);
	});
	QObject::connect(disabled, &QListWidget::itemDoubleClicked, page, [move, available, disabled, restore, remove](QListWidgetItem *) {
		move(disabled, available, remove, restore);
	});

	// IDC_CHECK_LANGMENUCOMPACT: the value flips immediately, the warning is
	// shown on every toggle and the layout itself only changes on the next
	// launch — the running session keeps its current menu arrangement.
	QObject::connect(compactBox, &QCheckBox::toggled, page, [&prefs](bool on) {
		prefs.setValue(QLatin1String(compactKey), on);
	});
	QObject::connect(compactBox, &QCheckBox::clicked, page, [page] {
		const QString message = NppUiLanguage::message("LanguageMenuCompactWarning", "message",
			QWidget::tr("This option will be changed on the next launch."));
		const QString title = NppUiLanguage::message("LanguageMenuCompactWarning", "title",
			QWidget::tr("Compact Language Menu"));
		QMessageBox::information(page, title, message);
	});

	QObject::connect(sqlBox, &QCheckBox::toggled, page, [&prefs, applySql](bool on) {
		prefs.setValue(QLatin1String(sqlBackslashKey), on);
		applySql(on);
	});
	return page;
}
}
