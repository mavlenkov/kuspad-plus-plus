#pragma once

// Port of the Searching preference page (IDD_PREFERENCE_SUB_SEARCHING of
// PowerEditor/src/WinControls/Preference/preference.rc) and the behaviour of
// its settings: the fill-find-field gates and thresholds of
// FindReplaceDlg::setSearchTextWithSettings, the in-selection auto-checking
// threshold, the monospaced find field font and the one-entry-per-found-line
// merging of Finder::foundLine, with the NppGUI defaults of Parameters.h
// (_fillFindFieldWithSelected/_fillFindFieldSelectCaret true,
// _monospacedFontFindDlg/_findDlgAlwaysVisible/_fillDirFieldFromActiveDoc/
// _fif_ignoreunsavedChangesInOpenedFiles false, both thresholds 1024,
// _finderShowOnlyOneEntryPerFoundLine true). IDC_CHECK_CONFIRMREPLOPENDOCS
// 6904 and IDC_CHECK_REPLACEANDSTOP 6905 are commented out in the original
// preference_rc.h and do not exist on the page.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QIntValidator>
#include <QLineEdit>
#include <QSettings>
#include <QVBoxLayout>
#include <QWidget>

#include "ui-language.h"

namespace NppSearching
{
// FINDREPLACE_INSELECTION_THRESHOLD_DEFAULT / FILL_FINDWHAT_THRESHOLD_DEFAULT
// of NppConstants.h and FINDREPLACE_MAXLENGTH - 1 of FindReplaceDlg.h.
inline constexpr int inSelectionThresholdMax = 1024;
inline constexpr int fillFindWhatDefault = 1024;
inline constexpr int fillFindWhatMax = 16383;

inline constexpr char inSelectionThresholdKey[] = "Search/inSelectionAutocheckThreshold";
inline constexpr char fillFindWhatThresholdKey[] = "Search/fillFindWhatThreshold";
inline constexpr char fillFindFieldKey[] = "Search/fillFindFieldWithSelected";
inline constexpr char fillSelectCaretKey[] = "Search/fillFindFieldSelectCaret";
inline constexpr char monospacedFontKey[] = "Search/monospacedFontFindDlg";
inline constexpr char findDlgVisibleKey[] = "Search/findDlgAlwaysVisible";
inline constexpr char oneEntryPerLineKey[] = "Search/finderShowOnlyOneEntryPerFoundLine";
inline constexpr char fillDirFieldKey[] = "Search/fillDirFieldFromActiveDoc";
inline constexpr char fifPreferDiskKey[] = "Search/FiF_ignoreunsavedChangesInOpenedFiles";

inline QString caption(int id)
{
	return NppUiLanguage::dialog("Preference/Searching", id);
}

// The live-read accessors shared by the find dialog and the fill logic: the
// original keeps the values in the global NppGUI, written by the preference
// page the moment a control changes.
inline int inSelectionThreshold(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(inSelectionThresholdKey), inSelectionThresholdMax).toInt(), inSelectionThresholdMax);
}

inline int fillFindWhatThreshold(const QSettings &prefs)
{
	return qBound(1, prefs.value(QLatin1String(fillFindWhatThresholdKey), fillFindWhatDefault).toInt(), fillFindWhatMax);
}

// IDD_PREFERENCE_SUB_SEARCHING: the "When Find Dialog is Invoked" group with
// the in-selection threshold row, the directory/fill checkboxes and the
// max-characters row, then the four checkboxes below the group. The numeric
// edits reproduce the EN_CHANGE clamps of SearchingSubDlg::run_dlgProc: an
// emptied in-selection field restores the default 1024 at once and values
// above 1024 clamp down; the fill-find-what field clamps to 16383 above and
// to 1 at zero. Unchecking "Fill Find Field with Selected Text" disables the
// dependent row and unchecks "Select Word Under Caret" like the original.
inline QWidget *page(QWidget *parent, QSettings &prefs)
{
	auto *widget = new QWidget(parent);
	auto *layout = new QVBoxLayout(widget);

	auto *group = new QGroupBox(caption(6907), widget); // IDD_FILL_FIND_FIELD_GRP_STATIC
	group->setAlignment(Qt::AlignHCenter);
	auto *groupLayout = new QVBoxLayout(group);

	// --- Minimum Size for Auto-Checking "In selection" row ---
	auto *inSelRow = new QHBoxLayout;
	auto *inSelLabel = new QLabel(caption(6910), group); // IDC_INSELECTION_THRESHOLD_STATIC
	inSelLabel->setObjectName(QStringLiteral("inSelectionThresholdStatic"));
	inSelRow->addWidget(inSelLabel);
	auto *inSelEdit = new QLineEdit(QString::number(inSelectionThreshold(prefs)), group);
	inSelEdit->setObjectName(QStringLiteral("inSelectionThresholdEdit"));
	inSelEdit->setMaxLength(4); // stringSize 5 of the original, including the terminator
	inSelEdit->setValidator(new QIntValidator(0, 9999, inSelEdit)); // ES_NUMBER
	inSelEdit->setMaximumWidth(40);
	inSelEdit->setAlignment(Qt::AlignCenter);
	inSelLabel->setBuddy(inSelEdit);
	inSelRow->addWidget(inSelEdit);
	auto *inSelQuestion = new QLabel(QStringLiteral("(?)"), group);
	inSelQuestion->setObjectName(QStringLiteral("inSelectionThresholdQuestion"));
	inSelQuestion->setToolTip(QString(NppUiLanguage::misc("searchingInSelThresh-tip",
		QStringLiteral("Minimum number of selected characters in edit zone to automatically check the \"In selection\" checkbox when the Find dialog is activated. The maximum value is $INT_REPLACE$. Set the value to 0 to disable auto-checking.")))
		.replace(QStringLiteral("$INT_REPLACE$"), QString::number(inSelectionThresholdMax)));
	inSelRow->addWidget(inSelQuestion);
	inSelRow->addStretch();
	groupLayout->addLayout(inSelRow);

	// --- Fill Find in Files Directory Field Based On Active Document ---
	auto *fillDir = new QCheckBox(caption(6913), group);
	fillDir->setObjectName(QStringLiteral("fillDirFieldFromActiveDoc"));
	fillDir->setChecked(prefs.value(QLatin1String(fillDirFieldKey), false).toBool());
	groupLayout->addWidget(fillDir);

	// --- Fill Find Field with Selected Text ---
	auto *fillFind = new QCheckBox(caption(6908), group);
	fillFind->setObjectName(QStringLiteral("fillFindFieldWithSelected"));
	fillFind->setChecked(prefs.value(QLatin1String(fillFindFieldKey), true).toBool());
	groupLayout->addWidget(fillFind);

	// --- (?) edit : Max Characters to Auto-Fill Find Field from Selection ---
	auto *fillRow = new QHBoxLayout;
	fillRow->setContentsMargins(11, 0, 0, 0);
	auto *fillQuestion = new QLabel(QStringLiteral("(?)"), group);
	fillQuestion->setObjectName(QStringLiteral("fillFindWhatThresholdQuestion"));
	fillQuestion->setToolTip(QString(NppUiLanguage::misc("searchingFillFindWhat-tip",
		QStringLiteral("Maximum number of selected characters in edit zone to fill automatically the \"Find what\" field when the Ctrl-F is triggered. The maximum value is $INT_REPLACE$, which is the maximum size of \"Find what\" field, limited by the system.")))
		.replace(QStringLiteral("$INT_REPLACE$"), QString::number(fillFindWhatMax)));
	fillRow->addWidget(fillQuestion);
	auto *fillEdit = new QLineEdit(QString::number(fillFindWhatThreshold(prefs)), group);
	fillEdit->setObjectName(QStringLiteral("fillFindWhatThresholdEdit"));
	fillEdit->setMaxLength(5); // stringSize 6 of the original, including the terminator
	fillEdit->setValidator(new QIntValidator(0, 99999, fillEdit)); // ES_NUMBER
	fillEdit->setMaximumWidth(46);
	fillEdit->setAlignment(Qt::AlignCenter);
	fillRow->addWidget(fillEdit);
	auto *fillLabel = new QLabel(caption(6916), group); // IDC_FILLFINDWHAT_THRESHOLD_STATIC
	fillLabel->setObjectName(QStringLiteral("fillFindWhatThresholdStatic"));
	fillLabel->setBuddy(fillEdit);
	fillRow->addWidget(fillLabel);
	fillRow->addStretch();
	groupLayout->addLayout(fillRow);

	// --- Select Word Under Caret when Nothing Selected ---
	auto *selectCaret = new QCheckBox(caption(6909), group);
	selectCaret->setObjectName(QStringLiteral("fillFindFieldSelectCaret"));
	selectCaret->setChecked(prefs.value(QLatin1String(fillSelectCaretKey), true).toBool());
	groupLayout->addWidget(selectCaret);

	const auto enableFillRow = [fillFind, fillQuestion, fillEdit, fillLabel, selectCaret](bool enabled) {
		fillQuestion->setEnabled(enabled);
		fillEdit->setEnabled(enabled);
		fillLabel->setEnabled(enabled);
		selectCaret->setEnabled(enabled);
	};
	enableFillRow(fillFind->isChecked());

	layout->addWidget(group);

	// --- The four checkboxes below the group, in the rc order ---
	auto *monospaced = new QCheckBox(caption(6902), widget);
	monospaced->setObjectName(QStringLiteral("monospacedFontFindDlg"));
	monospaced->setChecked(prefs.value(QLatin1String(monospacedFontKey), false).toBool());
	layout->addWidget(monospaced);
	auto *alwaysVisible = new QCheckBox(caption(6903), widget);
	alwaysVisible->setObjectName(QStringLiteral("findDlgAlwaysVisible"));
	alwaysVisible->setChecked(prefs.value(QLatin1String(findDlgVisibleKey), false).toBool());
	layout->addWidget(alwaysVisible);
	auto *oneEntry = new QCheckBox(caption(6906), widget);
	oneEntry->setObjectName(QStringLiteral("showOnlyOneEntryPerFoundLine"));
	oneEntry->setChecked(prefs.value(QLatin1String(oneEntryPerLineKey), true).toBool());
	layout->addWidget(oneEntry);
	auto *preferDisk = new QCheckBox(caption(6917), widget);
	preferDisk->setObjectName(QStringLiteral("fifPreferOnDisk"));
	preferDisk->setChecked(prefs.value(QLatin1String(fifPreferDiskKey), false).toBool());
	layout->addWidget(preferDisk);
	layout->addStretch();

	// --- wiring: every change persists immediately like the NppGUI writes ---
	QObject::connect(inSelEdit, &QLineEdit::textChanged, inSelEdit, [&prefs, inSelEdit](const QString &text) {
		if (text.isEmpty())
		{
			prefs.setValue(QLatin1String(inSelectionThresholdKey), inSelectionThresholdMax);
			const QSignalBlocker block(inSelEdit);
			inSelEdit->setText(QString::number(inSelectionThresholdMax));
			return;
		}
		bool ok = false;
		int value = text.toInt(&ok);
		if (!ok)
			return;
		if (value > inSelectionThresholdMax)
		{
			value = inSelectionThresholdMax;
			const QSignalBlocker block(inSelEdit);
			inSelEdit->setText(QString::number(value));
		}
		prefs.setValue(QLatin1String(inSelectionThresholdKey), value);
	});
	QObject::connect(fillEdit, &QLineEdit::textChanged, fillEdit, [&prefs, fillEdit](const QString &text) {
		if (text.isEmpty())
		{
			prefs.setValue(QLatin1String(fillFindWhatThresholdKey), fillFindWhatDefault);
			const QSignalBlocker block(fillEdit);
			fillEdit->setText(QString::number(fillFindWhatDefault));
			return;
		}
		bool ok = false;
		int value = text.toInt(&ok);
		if (!ok)
			return;
		if (value >= fillFindWhatMax + 1)
			value = fillFindWhatMax;
		if (value < 1)
			value = 1;
		const int clamped = value;
		if (clamped != text.toInt())
		{
			const QSignalBlocker block(fillEdit);
			fillEdit->setText(QString::number(clamped));
		}
		prefs.setValue(QLatin1String(fillFindWhatThresholdKey), clamped);
	});
	QObject::connect(fillDir, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(fillDirFieldKey), checked);
	});
	QObject::connect(fillFind, &QCheckBox::toggled, widget, [&prefs, enableFillRow, selectCaret](bool checked) {
		prefs.setValue(QLatin1String(fillFindFieldKey), checked);
		enableFillRow(checked);
		if (!checked)
		{
			// Unchecking the master checkbox clears the word-under-caret
			// checkbox in the original; re-enabling does not bring it back.
			selectCaret->setChecked(false);
			prefs.setValue(QLatin1String(fillSelectCaretKey), false);
		}
	});
	QObject::connect(selectCaret, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(fillSelectCaretKey), checked);
	});
	QObject::connect(monospaced, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(monospacedFontKey), checked);
	});
	QObject::connect(alwaysVisible, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(findDlgVisibleKey), checked);
	});
	QObject::connect(oneEntry, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(oneEntryPerLineKey), checked);
	});
	QObject::connect(preferDisk, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(fifPreferDiskKey), checked);
	});
	return widget;
}
}
