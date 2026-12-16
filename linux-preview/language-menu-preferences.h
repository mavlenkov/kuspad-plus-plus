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
inline void restructure(QMenu *langMenu, const std::function<QAction *(int)> &actionFor, bool compactMode, const QSet<int> &excludedIds)
{
	if (!langMenu)
		return;
	auto *text = actionFor(IDM_LANG_TEXT);
	if (!text)
		return;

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

	// Detach every language action and every letter submenu currently sitting
	// in the section, keeping the submenu objects for reuse in compact mode.
	QHash<char, QMenu *> letterMenus;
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
			for (auto *child : sub->actions())
				sub->removeAction(child);
			langMenu->removeAction(action);
			const QString title = sub->title();
			if (title.size() == 1 && title.at(0).isLetter())
				letterMenus.insert(title.at(0).toUpper().toLatin1(), sub);
			else
				delete sub; // not a letter group — never happens for the stock layout
			continue;
		}
		langMenu->removeAction(action);
	}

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
		QHash<char, QMenu *> used;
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
			QMenu *group = used.value(entry.letter);
			if (!group)
			{
				group = letterMenus.take(entry.letter);
				if (!group)
					group = new QMenu(QString(QChar(entry.letter)), langMenu);
				group->setTitle(QString(QChar(entry.letter)));
				langMenu->insertMenu(tailSep, group);
				used.insert(entry.letter, group);
			}
			group->addAction(action);
		}
		// Excluded last members of a letter group leave it empty — the original
		// destroys such submenus; groups never inserted are simply dropped here.
		for (auto *stale : letterMenus)
			delete stale;
	}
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
		QString name = action->text();
		if (const int tab = name.indexOf(u'\t'); tab >= 0)
			name.truncate(tab);
		result.append({id, name});
	}
	std::stable_sort(result.begin(), result.end(), lessThan);
	return result;
}
}

namespace NppLanguageMenu
{
// The dialog page of IDD_PREFERENCE_SUB_LANGUAGE. actionFor resolves the menu
// action of a language command (the original reads the names straight off the
// menu, so localization is inherited the same way); applyMenu re-runs the
// restructure of the live menu bar after every move, and applySql rebroadcasts
// the sql.backslash.escapes property to the open SQL documents like
// NPPM_INTERNAL_SQLBACKSLASHESCAPE.
inline QWidget *page(QWidget *parent, QSettings &prefs,
	const std::function<QAction *(int)> &actionFor,
	const std::function<void()> &applyMenu,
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
			QString name = text->text();
			if (const int tab = name.indexOf(u'\t'); tab >= 0)
				name.truncate(tab);
			list.append({IDM_LANG_TEXT, name});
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

	const auto move = [&prefs, available, disabled, remove, restore, applyMenu](QListWidget *from, QListWidget *to, QPushButton *enable, QPushButton *disable) {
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
		applyMenu();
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
