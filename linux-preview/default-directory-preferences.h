#pragma once

// IDD_PREFERENCE_SUB_DEFAULTDIRECTORY: the Default Open/Save file Directory
// group of the original — Follow current document / Remember last used
// directory / custom path with the browse button — plus the drop-folder
// checkbox. Values of NppGUI: dir_followCurrent is the factory default, the
// custom edit is enabled only in the custom mode, the raw text persists as
// typed and the environment variables expand at use, never through a shell.

#include "ui-language.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>
#include <QWidget>

namespace NppDefaultDir {

inline constexpr int dirFollowCurrent = 0;
inline constexpr int dirRememberLast = 1;
inline constexpr int dirUserDefined = 2;

inline constexpr char openSaveDirKey[] = "DefaultDir/openSaveDir";
inline constexpr char defaultDirKey[] = "DefaultDir/defaultDir";
inline constexpr char lastUsedDirKey[] = "DefaultDir/lastUsedDir";
inline constexpr char dropFolderKey[] = "File/isFolderDroppedOpenFiles";

// ExpandEnvironmentStrings of the original resolves %VAR% against the process
// environment and nothing else — no command ever runs. The port additionally
// accepts the native $VAR and ${VAR} forms. Unknown names stay as typed.
inline QString expandEnvVars(const QString &text)
{
	const auto env = QProcessEnvironment::systemEnvironment();
	QString out;
	out.reserve(text.size());
	for (int i = 0; i < text.size();)
	{
		if (text.at(i) == u'%')
		{
			const int close = text.indexOf(u'%', i + 1);
			if (close > i + 1)
			{
				const auto name = text.mid(i + 1, close - i - 1);
				if (env.contains(name))
				{
					out += env.value(name);
					i = close + 1;
					continue;
				}
			}
			out += text.at(i++);
		}
		else if (text.at(i) == u'$')
		{
			if (i + 1 < text.size() && text.at(i + 1) == u'{')
			{
				const int close = text.indexOf(u'}', i + 2);
				if (close > i + 2)
				{
					const auto name = text.mid(i + 2, close - i - 2);
					if (env.contains(name))
					{
						out += env.value(name);
						i = close + 1;
						continue;
					}
				}
				out += text.at(i++);
			}
			else
			{
				int end = i + 1;
				while (end < text.size() && (text.at(end).isLetterOrNumber() || text.at(end) == u'_'))
					++end;
				const auto name = text.mid(i + 1, end - i - 1);
				if (!name.isEmpty() && env.contains(name))
				{
					out += env.value(name);
					i = end;
				}
				else
					out += text.at(i++);
			}
		}
		else
			out += text.at(i++);
	}
	return out;
}

inline int openSaveDir(const QSettings &prefs)
{
	return qBound(dirFollowCurrent, prefs.value(QLatin1String(openSaveDirKey), dirFollowCurrent).toInt(), dirUserDefined);
}

inline QWidget *page(QWidget *parent, QSettings &prefs)
{
	auto *widget = new QWidget(parent);
	auto *layout = new QVBoxLayout(widget);
	auto *group = new QGroupBox(NppUiLanguage::dialog("Preference/DefaultDir", 6413), widget); // IDC_OPENSAVEDIR_GR_STATIC
	auto *groupLayout = new QVBoxLayout(group);

	auto *follow = new QRadioButton(NppUiLanguage::dialog("Preference/DefaultDir", 6414), group); // IDC_OPENSAVEDIR_FOLLOWCURRENT_RADIO
	follow->setObjectName(QStringLiteral("openSaveDirFollowCurrent"));
	auto *remember = new QRadioButton(NppUiLanguage::dialog("Preference/DefaultDir", 6415), group); // IDC_OPENSAVEDIR_REMEMBERLAST_RADIO
	remember->setObjectName(QStringLiteral("openSaveDirRememberLast"));
	// IDC_OPENSAVEDIR_ALWAYSON_RADIO carries no text in the rc template: the
	// edit right after it is the visible input of the custom choice.
	auto *custom = new QRadioButton(group);
	custom->setObjectName(QStringLiteral("openSaveDirCustom"));
	auto *edit = new QLineEdit(prefs.value(QLatin1String(defaultDirKey)).toString(), group);
	edit->setObjectName(QStringLiteral("defaultDirEdit"));
	auto *browse = new QPushButton(QStringLiteral("..."), group);
	browse->setObjectName(QStringLiteral("defaultDirBrowse"));
	browse->setFixedWidth(browse->sizeHint().width() + 8);

	auto *customRow = new QHBoxLayout;
	customRow->addWidget(custom);
	customRow->addWidget(edit, 1);
	customRow->addWidget(browse);
	groupLayout->addWidget(follow);
	groupLayout->addWidget(remember);
	groupLayout->addLayout(customRow);
	layout->addWidget(group);

	const int mode = openSaveDir(prefs);
	follow->setChecked(mode == dirFollowCurrent);
	remember->setChecked(mode == dirRememberLast);
	custom->setChecked(mode == dirUserDefined);
	edit->setEnabled(mode == dirUserDefined);
	browse->setEnabled(mode == dirUserDefined);

	const auto pick = [&prefs](int value) {
		prefs.setValue(QLatin1String(openSaveDirKey), value);
	};
	QObject::connect(follow, &QRadioButton::toggled, widget, [pick, edit, browse](bool checked) {
		if (checked)
		{
			pick(dirFollowCurrent);
			edit->setEnabled(false);
			browse->setEnabled(false);
		}
	});
	QObject::connect(remember, &QRadioButton::toggled, widget, [pick, edit, browse](bool checked) {
		if (checked)
		{
			pick(dirRememberLast);
			edit->setEnabled(false);
			browse->setEnabled(false);
		}
	});
	QObject::connect(custom, &QRadioButton::toggled, widget, [pick, edit, browse](bool checked) {
		if (checked)
		{
			pick(dirUserDefined);
			edit->setEnabled(true);
			browse->setEnabled(true);
		}
	});
	// EN_CHANGE of the original: the raw text persists as typed, variables
	// expand only when the directory is used.
	QObject::connect(edit, &QLineEdit::textChanged, widget, [&prefs](const QString &text) {
		prefs.setValue(QLatin1String(defaultDirKey), text);
	});
	QObject::connect(browse, &QPushButton::clicked, widget, [edit, widget] {
		const QString title = NppUiLanguage::misc("default-open-save-select-folder", QStringLiteral("Select a folder as default directory"));
		const QString chosen = QFileDialog::getExistingDirectory(widget, title, edit->text());
		if (!chosen.isEmpty())
			edit->setText(QDir::toNativeSeparators(chosen));
	});

	auto *openDropped = new QCheckBox(NppUiLanguage::dialog("Preference/DefaultDir", 6431), widget); // IDC_OPENSAVEDIR_CHECK_DROPFOLDEROPENFILES
	openDropped->setObjectName(QStringLiteral("dropFolderOpenFiles"));
	openDropped->setChecked(prefs.value(QLatin1String(dropFolderKey), false).toBool());
	QObject::connect(openDropped, &QCheckBox::toggled, widget, [&prefs](bool checked) {
		prefs.setValue(QLatin1String(dropFolderKey), checked);
	});
	layout->addWidget(openDropped);
	layout->addStretch();
	return widget;
}

}
