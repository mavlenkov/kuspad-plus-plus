#pragma once

// Port of the Recent Files History preference page
// (IDD_PREFERENCE_SUB_RECENTFILESHISTORY of
// PowerEditor/src/WinControls/Preference/preference.rc) and the behavior of
// its settings: the launch-time existence check of Notepad_plus.cpp, the
// nbMaxFile limit with the live history trimming of
// NPPM_INTERNAL_SETTING_HISTORY_SIZE, the submenu switch of
// NPPM_INTERNAL_RECENTFILELIST_SWITCH and the display modes of
// BuildMenuFileName. Defaults of Parameters.h/NppConstants.h: nbMaxFile 10
// (clamped 0..NB_MAX_LRF_FILE 30), inSubMenu false, customLength
// RECENTFILES_SHOWFULLPATH -1 (0 is RECENTFILES_SHOWONLYFILENAME),
// checkHistoryFiles false (Parameters.h:750). The custom length edit accepts
// 1..NB_MAX_LRF_CUSTOMLENGTH 259 with NB_DEFAULT_LRF_CUSTOMLENGTH 100 at a
// zero input, exactly the EN_KILLFOCUS handling of
// RecentFilesHistorySubDlg::run_dlgProc.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QIntValidator>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <QStringList>

#include "ui-language.h"

namespace NppRecentFiles
{
// NB_MAX_LRF_FILE / NB_DEFAULT_LRF_CUSTOMLENGTH / NB_MAX_LRF_CUSTOMLENGTH and
// RECENTFILES_SHOWFULLPATH / RECENTFILES_SHOWONLYFILENAME of NppConstants.h.
inline constexpr int maxEntries = 30;
inline constexpr int defaultEntries = 10;
inline constexpr int defaultCustomLength = 100;
inline constexpr int maxCustomLength = 259;
inline constexpr int showFullPath = -1;
inline constexpr int showOnlyFileName = 0;

inline constexpr char nbMaxFileKey[] = "History/nbMaxFile";
inline constexpr char inSubMenuKey[] = "History/inSubMenu";
inline constexpr char customLengthKey[] = "History/customLength";
inline constexpr char checkHistoryKey[] = "History/checkHistoryFiles";

inline QString caption(int id)
{
	return NppUiLanguage::dialog("Preference/RecentFilesHistory", id);
}

// The live-read accessors shared by the recent files menu, written by the
// page the moment a control changes like the global parameters of the
// original.
inline int nbMaxFile(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(nbMaxFileKey), defaultEntries).toInt(), maxEntries);
}

inline bool inSubMenu(const QSettings &prefs)
{
	return prefs.value(QLatin1String(inSubMenuKey), false).toBool();
}

inline int customLength(const QSettings &prefs)
{
	return qMin(prefs.value(QLatin1String(customLengthKey), showFullPath).toInt(), maxCustomLength);
}

inline bool checkAtLaunch(const QSettings &prefs)
{
	// NppGUI of Parameters.h:750: _checkHistoryFiles defaults to false —
	// a launch never drops entries of temporarily unavailable files unless
	// the user explicitly turned the check on.
	return prefs.value(QLatin1String(checkHistoryKey), false).toBool();
}

// IDD_PREFERENCE_SUB_RECENTFILESHISTORY: the centered Recent Files History
// group with the launch-check checkbox and the max-entries row, then the
// centered Display group with In Submenu, the three radios and the custom
// length row. The edits reproduce the EN_KILLFOCUS handling of the original:
// an emptied field restores the stored value, the entries field clamps to 30
// above, the length field turns 0 into 100 and clamps to 259 above. The
// length edit is enabled exactly by the Customize radio, and picking it with
// a non-positive stored length proposes the default 100.
inline QWidget *page(QWidget *parent, QSettings &prefs, const std::function<void()> &changed = {})
{
	auto *widget = new QWidget(parent);
	auto *layout = new QVBoxLayout(widget);

	auto *group = new QGroupBox(caption(6304), widget); // IDC_HISTORY_GB_STATIC
	group->setAlignment(Qt::AlignHCenter);
	auto *groupLayout = new QVBoxLayout(group);

	auto *dontCheck = new QCheckBox(caption(6305), group); // IDC_CHECK_DONTCHECKHISTORY
	dontCheck->setObjectName(QStringLiteral("dontCheckHistoryAtLaunch"));
	dontCheck->setChecked(!checkAtLaunch(prefs));
	groupLayout->addWidget(dontCheck);

	auto *entriesRow = new QHBoxLayout;
	auto *entriesLabel = new QLabel(caption(6306), group); // IDC_MAXNBFILE_STATIC
	entriesLabel->setObjectName(QStringLiteral("maxNbFileStatic"));
	entriesRow->addWidget(entriesLabel);
	auto *entriesEdit = new QLineEdit(QString::number(nbMaxFile(prefs)), group);
	entriesEdit->setObjectName(QStringLiteral("maxNbFileEdit"));
	entriesEdit->setMaxLength(2); // stringSize 3 of the original, including the terminator
	entriesEdit->setValidator(new QIntValidator(0, 99, entriesEdit)); // ES_NUMBER
	entriesEdit->setMaximumWidth(34);
	entriesEdit->setAlignment(Qt::AlignCenter);
	entriesLabel->setBuddy(entriesEdit);
	entriesRow->addWidget(entriesEdit);
	auto *entriesRange = new QLabel(QStringLiteral("(0 – 30)"), group); // IDC_MAXNBFILE_RANGE_STATIC
	entriesRange->setObjectName(QStringLiteral("maxNbFileRange"));
	entriesRow->addWidget(entriesRange);
	entriesRow->addStretch();
	groupLayout->addLayout(entriesRow);

	layout->addWidget(group);

	auto *display = new QGroupBox(caption(6429), widget); // IDC_DISPLAY_STATIC
	display->setAlignment(Qt::AlignHCenter);
	auto *displayLayout = new QVBoxLayout(display);

	auto *inSub = new QCheckBox(caption(6424), display); // IDC_CHECK_INSUBMENU
	inSub->setObjectName(QStringLiteral("recentFilesInSubMenu"));
	inSub->setChecked(inSubMenu(prefs));
	displayLayout->addWidget(inSub);

	auto *onlyName = new QRadioButton(caption(6425), display); // IDC_RADIO_ONLYFILENAME
	onlyName->setObjectName(QStringLiteral("recentFilesOnlyFileName"));
	auto *fullPath = new QRadioButton(caption(6426), display); // IDC_RADIO_FULLFILENAMEPATH
	fullPath->setObjectName(QStringLiteral("recentFilesFullPath"));
	auto *customize = new QRadioButton(caption(6427), display); // IDC_RADIO_CUSTOMIZELENTH
	customize->setObjectName(QStringLiteral("recentFilesCustomizeLength"));
	displayLayout->addWidget(onlyName);
	displayLayout->addWidget(fullPath);

	auto *customRow = new QHBoxLayout;
	customRow->addWidget(customize);
	auto *lengthEdit = new QLineEdit(display);
	lengthEdit->setObjectName(QStringLiteral("customLengthEdit"));
	lengthEdit->setMaxLength(3); // stringSize 4 of the original, including the terminator
	lengthEdit->setValidator(new QIntValidator(0, 999, lengthEdit)); // ES_NUMBER
	lengthEdit->setMaximumWidth(40);
	lengthEdit->setAlignment(Qt::AlignCenter);
	customRow->addWidget(lengthEdit);
	auto *lengthRange = new QLabel(QStringLiteral("(1 – 259)"), display); // IDC_CUSTOMIZELENGTH_RANGE_STATIC
	lengthRange->setObjectName(QStringLiteral("customLengthRange"));
	customRow->addWidget(lengthRange);
	customRow->addStretch();
	displayLayout->addLayout(customRow);

	layout->addWidget(display);
	layout->addStretch();

	// The initial state of WM_INITDIALOG: the radio follows the stored
	// length, the edit carries it only for the customized mode.
	const int stored = customLength(prefs);
	if (stored == showOnlyFileName)
		onlyName->setChecked(true);
	else if (stored > 0)
		customize->setChecked(true);
	else
		fullPath->setChecked(true);
	lengthEdit->setText(stored > 0 ? QString::number(stored) : QStringLiteral("0"));
	lengthEdit->setEnabled(stored > 0);

	// --- wiring: every change persists immediately like the original ---
	QObject::connect(dontCheck, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(checkHistoryKey), !checked);
	});
	QObject::connect(inSub, &QCheckBox::toggled, widget, [&prefs, changed](bool checked) {
		prefs.setValue(QLatin1String(inSubMenuKey), checked);
		// NPPM_INTERNAL_RECENTFILELIST_SWITCH of the original, live.
		if (changed)
			changed();
	});
	QObject::connect(entriesEdit, &QLineEdit::editingFinished, widget, [&prefs, entriesEdit, changed] {
		const QString text = entriesEdit->text();
		if (text.isEmpty())
		{
			// EN_KILLFOCUS of the original restores the stored value.
			entriesEdit->setText(QString::number(nbMaxFile(prefs)));
			return;
		}
		bool ok = false;
		int value = text.toInt(&ok);
		if (!ok)
			return;
		if (value == nbMaxFile(prefs))
			return;
		if (value > maxEntries)
		{
			value = maxEntries;
			entriesEdit->setText(QString::number(value));
		}
		prefs.setValue(QLatin1String(nbMaxFileKey), value);
		// setUserMaxNbLRF of the original pops the oldest entries for good:
		// regrowing the limit later never resurrects them.
		if (auto files = prefs.value(QStringLiteral("History/Files")).toStringList(); files.size() > value)
		{
			files = files.mid(0, value);
			prefs.setValue(QStringLiteral("History/Files"), files);
		}
		if (changed)
			changed();
	});
	const auto pickLength = [&prefs, lengthEdit, changed](int value) {
		prefs.setValue(QLatin1String(customLengthKey), value);
		if (changed)
			changed();
		// setCustomLen(0) of the radios: the edit shows 0 and disables.
		lengthEdit->setText(QStringLiteral("0"));
		lengthEdit->setEnabled(false);
	};
	QObject::connect(onlyName, &QRadioButton::toggled, widget, [pickLength](bool checked) {
		if (checked)
			pickLength(showOnlyFileName);
	});
	QObject::connect(fullPath, &QRadioButton::toggled, widget, [pickLength](bool checked) {
		if (checked)
			pickLength(showFullPath);
	});
	QObject::connect(customize, &QRadioButton::toggled, widget, [&prefs, lengthEdit, changed](bool checked) {
		if (!checked)
			return;
		int len = customLength(prefs);
		if (len <= 0)
		{
			len = defaultCustomLength;
			prefs.setValue(QLatin1String(customLengthKey), len);
		}
		lengthEdit->setText(QString::number(len));
		lengthEdit->setEnabled(true);
		if (changed)
			changed();
	});
	QObject::connect(lengthEdit, &QLineEdit::editingFinished, widget, [&prefs, lengthEdit, customize, changed] {
		if (!customize->isChecked())
			return;
		const QString text = lengthEdit->text();
		if (text.isEmpty())
		{
			lengthEdit->setText(QString::number(customLength(prefs)));
			return;
		}
		bool ok = false;
		int value = text.toInt(&ok);
		if (!ok)
			return;
		if (value == customLength(prefs))
			return;
		if (value == 0)
			value = defaultCustomLength;
		else if (value > maxCustomLength)
			value = maxCustomLength;
		lengthEdit->setText(QString::number(value));
		prefs.setValue(QLatin1String(customLengthKey), value);
		if (changed)
			changed();
	});

	return widget;
}
}
