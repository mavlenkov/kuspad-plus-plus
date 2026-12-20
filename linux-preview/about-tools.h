#pragma once

// Port of the "?" menu commands: the four official links, the command line
// arguments dialog, Debug Info and About with the quote easter egg, after
// PowerEditor/src/NppCommands.cpp, WinControls/AboutDlg/AboutDlg.cpp and the
// quotes table of PowerEditor/src/Notepad_plus.cpp in this tree.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QDialog>
#include <QFileInfo>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSysInfo>
#include <QRegularExpression>

#include "upstream-menu.h"
#include "ui-language.h"
#include "quotes-data.inc"
#include "about-licence.inc"
#include <help-text.inc>

#ifndef NPP_VERSION_TEXT
#define NPP_VERSION_TEXT "unknown"
#endif
#ifndef NPP_UPSTREAM_VERSION
#define NPP_UPSTREAM_VERSION "unknown"
#endif
#ifndef NPP_DESCRIBE_TEXT
#define NPP_DESCRIBE_TEXT "unknown"
#endif
#ifndef NPP_BUILD_COUNT
#define NPP_BUILD_COUNT ""
#endif
#ifndef NPP_SCINTILLA_TEXT
#define NPP_SCINTILLA_TEXT "unknown"
#endif
#ifndef NPP_LEXILLA_TEXT
#define NPP_LEXILLA_TEXT "unknown"
#endif

namespace NppAbout
{
// The single place naming the public addresses of the Кусьпад++ project.
// Discussions are disabled in the repository, so the community entry leads to
// the Issues section instead of a dead link. The original product site stays
// a separate, explicitly attributed link — never a target of the port entries.
inline constexpr const char *portHomeUrl = "https://github.com/mavlenkov/kuspad-plus-plus";
inline constexpr const char *portDocsUrl = "https://github.com/mavlenkov/kuspad-plus-plus/blob/linux-port/linux-preview/README.md";
inline constexpr const char *portReportUrl = "https://github.com/mavlenkov/kuspad-plus-plus/issues/new?template=1-bug.yml";
inline constexpr const char *portIssuesUrl = "https://github.com/mavlenkov/kuspad-plus-plus/issues";
inline constexpr const char *originalHomeUrl = "https://notepad-plus-plus.org/";
inline constexpr const char *originalProjectUrl = "https://github.com/notepad-plus-plus/notepad-plus-plus";

// Opens the address with the desktop service, like upstream ShellExecute "open".
inline void openUrl(const QString &url)
{
	QDesktopServices::openUrl(QUrl(url));
}

// The exact options the Linux binary accepts. The text lives in help-text.txt,
// which the Rust entry point prints for --help before Qt even starts; the build
// wraps the same file into help-text.inc for this dialog, so CLI and GUI agree
// by construction.
inline QString helpText()
{
	return QString::fromUtf8(nppHelpTextBytes);
}

inline QString bitness()
{
	return QSysInfo::buildCpuArchitecture().contains(QLatin1String("64")) ? QStringLiteral("64-bit") : QStringLiteral("32-bit");
}

// The exact line --version prints for this binary: the branded product name,
// the upstream numeric base, the build count of the exact source revision
// when the revision sits past its tag, and the full git describe. The Rust
// entry point composes the same string from the same generated constants.
inline QString versionLine()
{
	const QString upstream = QLatin1String(NPP_UPSTREAM_VERSION);
	const QString describe = QLatin1String(NPP_DESCRIBE_TEXT);
	const QString count = QLatin1String(NPP_BUILD_COUNT);
	if (count.isEmpty())
		return QStringLiteral("Кусьпад++ %1 (%2)").arg(upstream, describe);
	return QStringLiteral("Кусьпад++ %1 build %2 (%3)").arg(upstream, count, describe);
}

// Facts about the actually running Linux build, in the spirit of the upstream
// Debug Info dialog; Win32-only facts are replaced by their Linux counterparts.
inline QString debugInfoText()
{
	QString text;
	text += QStringLiteral("%1   (%2)\n").arg(versionLine(), bitness());
	text += QStringLiteral("Build time: %1 - %2\n").arg(QLatin1String(__DATE__), QLatin1String(__TIME__));
#if defined(__GNUC__)
	text += QStringLiteral("Built with: GCC %1\n").arg(QLatin1String(__VERSION__));
#endif
	text += QStringLiteral("Qt version: %1 (running %2)\n").arg(QLatin1String(QT_VERSION_STR), QLatin1String(qVersion()));
	text += QStringLiteral("Scintilla/Lexilla included: %1/%2\n").arg(QLatin1String(NPP_SCINTILLA_TEXT), QLatin1String(NPP_LEXILLA_TEXT));
	text += QStringLiteral("Path: %1\n").arg(QCoreApplication::applicationFilePath());
	text += QStringLiteral("Command Line: %1\n").arg(QCoreApplication::arguments().mid(1).join(u' '));
	// The platform actually selected by Qt, not the environment variable that
	// may have been overridden by -platform or absent during autodetection.
	const QString platform = QGuiApplication::platformName();
	text += QStringLiteral("Qt platform: %1\n").arg(platform);
	const QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
	text += QStringLiteral("Session type: %1\n").arg(sessionType.isEmpty() ? QStringLiteral("unknown") : sessionType);
	text += QStringLiteral("OS: %1 %2 (%3)\n").arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion(), QSysInfo::currentCpuArchitecture());
	text += QStringLiteral("CPU: %1\n").arg(QSysInfo::currentCpuArchitecture());
	// The display endpoint is reported for the backend actually in use: a stray
	// WAYLAND_DISPLAY next to a working xcb connection must not mislead diagnostics.
	QString server;
	if (platform == QLatin1String("xcb"))
	{
		const QString display = qEnvironmentVariable("DISPLAY");
		server = display.isEmpty() ? QStringLiteral("X11") : QStringLiteral("X11 (%1)").arg(display);
	}
	else if (platform == QLatin1String("wayland"))
	{
		const QString wayland = qEnvironmentVariable("WAYLAND_DISPLAY");
		server = wayland.isEmpty() ? QStringLiteral("Wayland") : QStringLiteral("Wayland (%1)").arg(wayland);
	}
	else if (platform == QLatin1String("offscreen") || platform == QLatin1String("minimal") || platform == QLatin1String("minimalegl"))
		server = QStringLiteral("none (%1 platform)").arg(platform);
	else
		server = QStringLiteral("unknown (%1 platform)").arg(platform);
	text += QStringLiteral("Display server: %1\n").arg(server);
	return text;
}

class AboutDialog : public QDialog
{
public:
	explicit AboutDialog(QWidget *parent, int aboutCommandId) : QDialog(parent), _commandId(aboutCommandId)
	{
		setObjectName(QStringLiteral("AboutDlg"));
		setWindowTitle(NppUiLanguage::commandCaption(aboutCommandId));
		auto *layout = new QVBoxLayout(this);

		// Header: the approved wolf logo next to the product name and version.
		auto *header = new QHBoxLayout;
		auto *logo = new QLabel(this);
		logo->setObjectName(QStringLiteral("logoLabel"));
		const QPixmap artwork(QStringLiteral(":/app/kuspad-logo.png"));
		if (!artwork.isNull())
			logo->setPixmap(artwork.scaledToWidth(128, Qt::SmoothTransformation));
		logo->setMaximumWidth(132);
		header->addWidget(logo, 0, Qt::AlignTop);
		auto *headRight = new QVBoxLayout;
		auto *version = new QLabel(QStringLiteral("%1   (%2)").arg(versionLine(), bitness()), this);
		version->setObjectName(QStringLiteral("versionLabel"));
		version->setTextInteractionFlags(Qt::TextSelectableByMouse);
		version->setWordWrap(true);
		headRight->addWidget(version);
		auto *buildTime = new QLabel(QStringLiteral("Build time: %1 - %2").arg(QLatin1String(__DATE__), QLatin1String(__TIME__)), this);
		buildTime->setObjectName(QStringLiteral("buildTime"));
		headRight->addWidget(buildTime);
		headRight->addStretch(1);
		header->addLayout(headRight, 1);
		layout->addLayout(header);

		auto textFlags = Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse;
		auto addText = [this, layout, textFlags](const char *key, const char *objectName) {
			auto *label = new QLabel(NppUiLanguage::port(key), this);
			label->setObjectName(QLatin1String(objectName));
			label->setWordWrap(true);
			label->setTextInteractionFlags(textFlags);
			layout->addWidget(label);
			return label;
		};
		// The required independence statement, the credits line and the AI-agent
		// development note — the exact wording lives in translations/*.json.
		addText("about.tagline", "taglineLabel");
		addText("about.credits", "creditsLabel");
		addText("about.ai-note", "aiNoteLabel");

		auto *links = new QLabel(linksHtml(), this);
		links->setObjectName(QStringLiteral("linksLabel"));
		links->setWordWrap(true);
		links->setTextInteractionFlags(textFlags);
		connect(links, &QLabel::linkActivated, this, [](const QString &link) { openUrl(link); });
		layout->addWidget(links);


		auto *licence = new QPlainTextEdit(aboutLicenceText, this);
		licence->setObjectName(QStringLiteral("licenceText"));
		licence->setReadOnly(true);
		layout->addWidget(licence, 1);
		auto *ok = new QPushButton(NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")), this);
		ok->setObjectName(QStringLiteral("okButton"));
		ok->setDefault(true);
		connect(ok, &QPushButton::clicked, this, &QDialog::accept);
		auto *buttons = new QHBoxLayout;
		buttons->addStretch(1);
		buttons->addWidget(ok);
		layout->addLayout(buttons);
		resize(560, 560);
	}

	// The readable link colour is computed inline in the HTML from the window
	// brightness, so a dark/light flip of the application palette reaches the
	// already created dialog only through this refresh — captions, anchors and
	// link targets are not otherwise touched.
	void changeEvent(QEvent *event) override
	{
		if (event->type() == QEvent::PaletteChange)
			if (auto *links = findChild<QLabel *>(QStringLiteral("linksLabel")))
				links->setText(linksHtml());
		QDialog::changeEvent(event);
	}

	// Live language switch, a Linux-port extension (upstream retranslates only
	// DebugInfo of these three): window title, the port-specific statement
	// lines, the link captions including the team anchor and the OK button are
	// the port's own strings — they follow the new catalog in place. The
	// licence text is upstream legal text, not a catalog string, and is never
	// rewritten.
	void retranslate()
	{
		setWindowTitle(NppUiLanguage::commandCaption(_commandId));
		if (auto *tagline = findChild<QLabel *>(QStringLiteral("taglineLabel")))
			tagline->setText(NppUiLanguage::port("about.tagline"));
		if (auto *credits = findChild<QLabel *>(QStringLiteral("creditsLabel")))
			credits->setText(NppUiLanguage::port("about.credits"));
		if (auto *note = findChild<QLabel *>(QStringLiteral("aiNoteLabel")))
			note->setText(NppUiLanguage::port("about.ai-note"));
		if (auto *links = findChild<QLabel *>(QStringLiteral("linksLabel")))
			links->setText(linksHtml());
		if (auto *ok = findChild<QPushButton *>(QStringLiteral("okButton")))
			ok->setText(NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")));
	}

private:
	// Every public link of the port plus the explicitly separate link to the
	// original product. Plain text with real anchors wraps inside one label,
	// so a narrow window never clips a URL; the palette link colours follow
	// the active dark or light theme by themselves.
	QString linksHtml() const
	{
		const QString teamAnchor = NppUiLanguage::port("about.team-anchor");
		const QString home = NppUiLanguage::port("about.link-home");
		const QString repo = NppUiLanguage::port("about.link-repo");
		const QString docs = NppUiLanguage::port("about.link-docs");
		const QString report = NppUiLanguage::port("about.link-report");
		const QString discussions = NppUiLanguage::port("about.link-discussions");
		const QString team = NppUiLanguage::port("about.link-team");
		const QString original = NppUiLanguage::port("about.link-original");
		// Link colour follows the window brightness, not the palette Link role:
		// a QLabel honors neither setPalette(Link) nor a document style sheet
		// (verified), and the stock link blue is unreadable on dark themes, so
		// the readable direction is chosen deterministically and embedded inline.
		const int windowLight = palette().color(QPalette::Window).lightness();
		const QColor linkColor = windowLight < 128 ? QColor(150, 195, 255) : QColor(20, 60, 160);
		const QString linkStyle = QStringLiteral(" style=\"color:%1\"").arg(linkColor.name());
		auto anchor = [&linkStyle](const QString &url, const QString &caption) {
			return QStringLiteral("<a href=\"%1\"%2>%3</a>").arg(url, linkStyle, caption.toHtmlEscaped());
		};
		const QString teamUrl = QLatin1String(portHomeUrl) + QStringLiteral("#") + teamAnchor;
		// "Repository" sits explicitly next to "Home" as required; both lead to
		// the same project page, which is the repository front page.
		return anchor(QLatin1String(portHomeUrl), home) + QStringLiteral(" · ")
			+ anchor(QLatin1String(portHomeUrl), repo) + QStringLiteral(" · ")
			+ anchor(QLatin1String(portDocsUrl), docs) + QStringLiteral(" · ")
			+ anchor(QLatin1String(portReportUrl), report) + QStringLiteral(" · ")
			+ anchor(QLatin1String(portIssuesUrl), discussions) + QStringLiteral(" · ")
			+ anchor(teamUrl, team) + QStringLiteral("<br/>")
			+ anchor(QLatin1String(originalHomeUrl), original);
	}

	int _commandId = 0;
};

class DebugInfoDialog : public QDialog
{
public:
	explicit DebugInfoDialog(QWidget *parent) : QDialog(parent)
	{
		setObjectName(QStringLiteral("DebugInfoDlg"));
		setWindowTitle(NppUiLanguage::attribute("DebugInfo", "title"));
		auto *layout = new QVBoxLayout(this);
		_info = new QPlainTextEdit(debugInfoText(), this);
		_info->setObjectName(QStringLiteral("debugInfoText"));
		_info->setReadOnly(true);
		layout->addWidget(_info, 1);
		auto *copy = new QPushButton(NppUiLanguage::dialog("DebugInfo", 1752), this);
		copy->setObjectName(QStringLiteral("copyButton"));
		connect(copy, &QPushButton::clicked, this, [this] {
			if (!_info->toPlainText().isEmpty())
				QApplication::clipboard()->setText(_info->toPlainText());
		});
		auto *ok = new QPushButton(NppUiLanguage::dialog("DebugInfo", 1), this);
		ok->setObjectName(QStringLiteral("okButton"));
		ok->setDefault(true);
		connect(ok, &QPushButton::clicked, this, &QDialog::accept);
		auto *buttons = new QHBoxLayout;
		buttons->addWidget(copy);
		buttons->addStretch(1);
		buttons->addWidget(ok);
		layout->addLayout(buttons);
		resize(560, 360);
	}

	// The live-switch retranslation of the original's changeDlgLang for
	// DebugInfo (Notepad_plus.cpp:7561): title and the two buttons follow the
	// catalog; the diagnostic text itself is facts about the running build,
	// not localized content, and stays exactly as copied.
	void retranslate()
	{
		setWindowTitle(NppUiLanguage::attribute("DebugInfo", "title"));
		if (auto *copy = findChild<QPushButton *>(QStringLiteral("copyButton")))
			copy->setText(NppUiLanguage::dialog("DebugInfo", 1752));
		if (auto *ok = findChild<QPushButton *>(QStringLiteral("okButton")))
			ok->setText(NppUiLanguage::dialog("DebugInfo", 1));
	}
private:
	QPlainTextEdit *_info = nullptr;
};

// A dedicated dialog/CommandLineArgs/@title wins the moment any catalog
// carries one; no upstream XML has it today, so the caption derives from
// the menu command itself — mnemonic and trailing ellipsis stripped by
// commandCaption — and every locale gets its own text.
inline QString cmdLineArgsCaption()
{
	auto title = NppUiLanguage::attribute("CommandLineArgs", "title");
	if (title.isEmpty())
		title = NppUiLanguage::commandCaption(IDM_CMDLINEARGUMENTS);
	if (title.isEmpty())
		title = QStringLiteral("Command Line Arguments");
	return title;
}

class CmdLineArgsDialog : public QDialog
{
public:
	explicit CmdLineArgsDialog(QWidget *parent) : QDialog(parent)
	{
		setObjectName(QStringLiteral("CmdLineArgsDlg"));
		setWindowTitle(cmdLineArgsCaption());
		auto *layout = new QVBoxLayout(this);
		auto *text = new QPlainTextEdit(helpText(), this);
		text->setObjectName(QStringLiteral("cmdLineArgsText"));
		text->setReadOnly(true);
		layout->addWidget(text, 1);
		auto *ok = new QPushButton(NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")), this);
		ok->setObjectName(QStringLiteral("okButton"));
		ok->setDefault(true);
		connect(ok, &QPushButton::clicked, this, &QDialog::accept);
		auto *buttons = new QHBoxLayout;
		buttons->addStretch(1);
		buttons->addWidget(ok);
		layout->addLayout(buttons);
		resize(620, 480);
	}

	// Linux-port extension in the spirit of the original's changeDlgLang of
	// Notepad_plus.cpp:7561 — upstream retranslates only DebugInfo among these
	// dialogs; the dialog itself exists upstream as CmdLineArgsDlg
	// (WinControls/AboutDlg/AboutDlg.cpp:751), the extension is the LIVE
	// retranslation of the created instance. The help text is
	// compiled syntax documentation, not a catalog string — deliberately not
	// rewritten, so the scroll position and selection survive untouched.
	void retranslate()
	{
		setWindowTitle(cmdLineArgsCaption());
		if (auto *ok = findChild<QPushButton *>(QStringLiteral("okButton")))
			ok->setText(NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")));
	}
};

// The quote easter egg of the upstream About handler: the current selection is
// compared case-insensitively with the quoter names. Returns the quote index,
// -2 for "Get them all!!!", or -1 when nothing matches (a plain About dialog).
inline int quoteIndexFromSelection(const QString &selection)
{
	const QString trimmed = selection;
	if (trimmed.compare(QLatin1String("Get them all!!!"), Qt::CaseInsensitive) == 0)
		return -2;
	static bool seeded = false;
	if (trimmed.compare(QLatin1String("random"), Qt::CaseInsensitive) == 0)
	{
		if (!seeded)
		{
			seeded = true;
			std::srand(static_cast<unsigned>(std::time(nullptr)));
		}
		return std::rand() % int(sizeof(quotes) / sizeof(quotes[0]));
	}
	for (int i = 0; i < int(sizeof(quotes) / sizeof(quotes[0])); ++i)
	{
		if (trimmed.compare(QLatin1String(quotes[i].quoter), Qt::CaseInsensitive) == 0)
			return i;
	}
	return -1;
}

inline const char *quoteText(int index)
{
	return quotes[index].quote;
}

// Upstream skips the easter egg when noEasterEggs.xml sits next to the binary.
inline bool easterEggsDisabled()
{
	return QFileInfo::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/noEasterEggs.xml"));
}
}
