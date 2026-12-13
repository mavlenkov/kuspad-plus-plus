#pragma once

// Port of the Performance preference page (IDD_PREFERENCE_SUB_PERFORMANCE of
// PowerEditor/src/WinControls/Preference/preference.rc) and the Large File
// Restriction semantics behind it: the NppGUI defaults and ini clamping of
// Parameters.h/Parameters.cpp, the buffer gates of Buffer.cpp
// (allowBraceMach/allowAutoCompletion/allowSmartHilite/allowClickableLink) and
// the 2GB open warning logic of FileManager::loadFileData.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QVBoxLayout>
#include <functional>
#include <limits>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"
#include "ui-language.h"

namespace NppPerformance
{
// NPP_STYLING_FILESIZE_LIMIT_DEFAULT of NppConstants.h: 200 MiB.
inline constexpr qint64 defaultSizeMB = 200;
// The ini-load clamp of Parameters.cpp getRangeDefaultAttribute (1..4096).
inline constexpr qint64 minSizeMB = 1;
inline constexpr qint64 maxSizeMB = 4096;
// The edit ceiling of the dialog: (INT32_MAX - 1MiB) in MiB, displayed as "1 - 2046".
inline constexpr qint64 editMaxMB = (std::numeric_limits<int32_t>::max() - 1024LL * 1024) / 1024 / 1024;

inline constexpr auto enabledKey = "Performance/Enabled";
inline constexpr auto sizeMBKey = "Performance/FileSizeMB";
inline constexpr auto deactivateWordWrapKey = "Performance/DeactivateWordWrap";
inline constexpr auto allowBraceMatchKey = "Performance/AllowBraceMatch";
inline constexpr auto allowAutoCompletionKey = "Performance/AllowAutoCompletion";
inline constexpr auto allowSmartHiliteKey = "Performance/AllowSmartHilite";
inline constexpr auto allowClickableLinkKey = "Performance/AllowClickableLink";
inline constexpr auto suppress2GBWarningKey = "Performance/Suppress2GBWarning";

inline bool enabled(const QSettings &settings)
{
	return settings.value(enabledKey, true).toBool();
}

inline qint64 sizeMB(const QSettings &settings)
{
	// getRangeDefaultAttribute of Parameters.cpp: values outside 1..4096 fall
	// back to the factory default instead of being trusted.
	bool ok = false;
	const qint64 value = settings.value(sizeMBKey, defaultSizeMB).toLongLong(&ok);
	if (!ok || value < minSizeMB || value > maxSizeMB)
		return defaultSizeMB;
	return value;
}

inline qint64 thresholdBytes(const QSettings &settings)
{
	return sizeMB(settings) * 1024 * 1024;
}

// The size test of FileManager::loadBufferFromDocument/loadFile: strict
// >= against the byte threshold, only while the restriction is enabled.
inline bool isLargeFile(const QSettings &settings, qint64 diskSizeBytes)
{
	return enabled(settings) && diskSizeBytes >= thresholdBytes(settings);
}

// The per-feature buffer gates of Buffer.cpp, verbatim:
// (!_isLargeFile || allow) || !isEnabled.
inline bool allowed(const QSettings &settings, bool largeFile, const char *allowKey)
{
	return (!largeFile || settings.value(allowKey, false).toBool()) || !enabled(settings);
}

// The bufferSizeRequested computation of FileManager::loadFileData: the load
// crosses INT_MAX once fileSize + min(1MiB, fileSize/6) exceeds it — the exact
// predicate behind the x64 2GB warning.
inline bool needs2GBWarning(qint64 diskSizeBytes)
{
	const qint64 requested = diskSizeBytes + std::min<qint64>(1LL << 20, diskSizeBytes / 6);
	return requested > std::numeric_limits<int>::max();
}

inline bool suppress2GBWarning(const QSettings &settings)
{
	return settings.value(suppress2GBWarningKey, false).toBool();
}

inline QWidget *page(QWidget *parent, QSettings &settings, const std::function<void(bool enabledNow)> &restrictionToggled,
	const std::function<void(const char *allowKey, bool allowedNow)> &allowChanged)
{
	auto *page = new QWidget(parent);
	auto *layout = new QVBoxLayout(page);
	const auto text = [](int id) { return NppUiLanguage::dialog("Preference/Performance", id); };
	auto *group = new QGroupBox(text(IDC_GROUPSTATIC_PERFORMANCE_RESTRICTION), page);
	group->setObjectName("performanceRestrictionGroup");
	auto *options = new QVBoxLayout(group);

	// IDD_PERFORMANCE_TIP_QUESTION_BUTTON of the original: a real button
	// carrying the largeFileRestriction-tip of MiscStrings.
	auto *tip = new QPushButton(QStringLiteral("(?)"), group);
	tip->setObjectName("performanceTip");
	tip->setFlat(true);
	// The upstream tip plus the port-specific warning the user must not miss:
	// the restriction also switches off both write protections of large files.
	tip->setToolTip(NppUiLanguage::misc("largeFileRestriction-tip") + QStringLiteral("\n\n") + NppUiLanguage::port("large-file.prefs-note"));
	options->addWidget(tip, 0, Qt::AlignRight);

	auto *enable = new QCheckBox(text(IDC_CHECK_PERFORMANCE_ENABLE), group);
	enable->setObjectName("performanceEnable");
	enable->setChecked(enabled(settings));
	options->addWidget(enable);

	auto *sizeRow = new QHBoxLayout;
	auto *sizeLabel = new QLabel(text(IDC_STATIC_PERFORMANCE_FILESIZE), group);
	auto *sizeEdit = new QLineEdit(QString::number(sizeMB(settings)), group);
	sizeEdit->setObjectName("performanceFileSize");
	sizeEdit->setMaximumWidth(80);
	sizeLabel->setBuddy(sizeEdit);
	auto *mbLabel = new QLabel(text(IDC_STATIC_PERFORMANCE_MB), group);
	sizeRow->addStretch();
	sizeRow->addWidget(sizeLabel);
	sizeRow->addWidget(sizeEdit);
	sizeRow->addWidget(mbLabel);
	sizeRow->addStretch();
	options->addLayout(sizeRow);

	auto checkbox = [&](int id, const char *name, const char *key) {
		auto *box = new QCheckBox(text(id), group);
		box->setObjectName(name);
		box->setChecked(settings.value(key, id == IDC_CHECK_PERFORMANCE_DEACTIVATEWORDWRAP).toBool());
		options->addWidget(box);
		return box;
	};
	auto *wordWrap = checkbox(IDC_CHECK_PERFORMANCE_DEACTIVATEWORDWRAP, "performanceDeactivateWordWrap", deactivateWordWrapKey);
	auto *autoc = checkbox(IDC_CHECK_PERFORMANCE_ALLOWAUTOCOMPLETION, "performanceAllowAutoCompletion", allowAutoCompletionKey);
	auto *smart = checkbox(IDC_CHECK_PERFORMANCE_ALLOWSMARTHILITE, "performanceAllowSmartHilite", allowSmartHiliteKey);
	auto *brace = checkbox(IDC_CHECK_PERFORMANCE_ALLOWBRACEMATCH, "performanceAllowBraceMatch", allowBraceMatchKey);
	auto *link = checkbox(IDC_CHECK_PERFORMANCE_ALLOWCLICKABLELINK, "performanceAllowClickableLink", allowClickableLinkKey);
	// IDC_STATIC ordering of the rc file: wrap, autoc, smart, brace, link.
	auto *suppress = new QCheckBox(text(IDC_CHECK_PERFORMANCE_SUPPRESS2GBWARNING), group);
	suppress->setObjectName("performanceSuppress2GB");
	suppress->setChecked(suppress2GBWarning(settings));
	options->addWidget(suppress);

	const auto gate = [enable, sizeEdit, sizeLabel, mbLabel, wordWrap, autoc, smart, brace, link](bool on) {
		sizeEdit->setEnabled(on);
		sizeLabel->setEnabled(on);
		mbLabel->setEnabled(on);
		wordWrap->setEnabled(on);
		autoc->setEnabled(on);
		smart->setEnabled(on);
		brace->setEnabled(on);
		link->setEnabled(on);
	};
	gate(enable->isChecked());

	QObject::connect(enable, &QCheckBox::toggled, group, [&settings, gate, restrictionToggled](bool checked) {
		settings.setValue(enabledKey, checked);
		gate(checked);
		restrictionToggled(checked);
	});
	// EN_CHANGE of the original: empty input is ignored, values above the edit
	// ceiling clamp back into the field, the bytes persist immediately.
	QObject::connect(sizeEdit, &QLineEdit::textChanged, group, [&settings, sizeEdit](const QString &text) {
		if (text.isEmpty())
			return;
		bool ok = false;
		qint64 mb = text.toLongLong(&ok);
		if (!ok)
			return;
		if (mb > editMaxMB)
		{
			mb = editMaxMB;
			QSignalBlocker block(sizeEdit);
			sizeEdit->setText(QString::number(mb));
		}
		settings.setValue(sizeMBKey, mb);
	});
	// EN_KILLFOCUS of the original: empty or zero input resets to the factory default.
	QObject::connect(sizeEdit, &QLineEdit::editingFinished, group, [sizeEdit] {
		bool ok = false;
		const qint64 mb = sizeEdit->text().toLongLong(&ok);
		if (sizeEdit->text().isEmpty() || !ok || mb == 0)
			sizeEdit->setText(QString::number(defaultSizeMB));
	});

	auto store = [&settings](const char *key) {
		return [&settings, key](bool checked) { settings.setValue(key, checked); };
	};
	QObject::connect(wordWrap, &QCheckBox::toggled, group, store(deactivateWordWrapKey));
	QObject::connect(suppress, &QCheckBox::toggled, group, store(suppress2GBWarningKey));
	// The allow toggles of the original additionally refresh or clean the live
	// indicators: the window callback receives the key and the new value.
	auto storeAllow = [&settings, allowChanged, group](QCheckBox *box, const char *key) {
		QObject::connect(box, &QCheckBox::toggled, group, [&settings, key, allowChanged](bool checked) {
			settings.setValue(key, checked);
			allowChanged(key, checked);
		});
	};
	storeAllow(autoc, allowAutoCompletionKey);
	storeAllow(smart, allowSmartHiliteKey);
	storeAllow(brace, allowBraceMatchKey);
	storeAllow(link, allowClickableLinkKey);

	layout->addWidget(group);
	layout->addStretch();
	return page;
}
}
