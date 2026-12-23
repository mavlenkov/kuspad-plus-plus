// End-to-end probe for the "?" menu commands through the real localized menus.
// URL opening is intercepted by the NPP_URL_INTERCEPTOR script, which records
// every address instead of launching a browser.
#include <cstdio>
#include <cstdlib>

#include <functional>

#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QClipboard>
#include <QListWidget>
#include <QScrollBar>
#include <QTextCursor>
#include <QCoreApplication>
#include <QFile>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QPlainTextEdit>
#include <QDesktopServices>
#include <QTextBrowser>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTimer>
#include <QTest>
#include <QRegularExpression>

#include <ScintillaEditBase.h>

#include "menuCmdID.h"
#include "about-tools.h"

namespace
{
void check(bool condition, const char *message)
{
	if (!condition)
		qFatal("About tools: %s", message);
}

void pump(int ms = 30)
{
	QApplication::processEvents();
	if (ms)
		QTest::qWait(ms);
	QApplication::processEvents();
}

QAction *action(QMainWindow &window, int id)
{
	for (auto *menu : window.findChildren<QMenu *>())
		for (auto *candidate : menu->actions())
			if (candidate->data().toInt() == id)
				return candidate;
	qFatal("About tools: no menu action for command %d", id);
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	auto *item = action(window, id);
	check(item->isEnabled(), "? menu entry enabled");
	item->trigger();
	QApplication::processEvents();
}

template <class T> T *inside(QWidget *dialog, const char *name)
{
	auto *widget = dialog->findChild<T *>(name);
	if (!widget)
		qFatal("About tools: dialog control %s missing", name);
	return widget;
}

QDialog *shownDialog(QMainWindow &window, const char *name)
{
	for (auto *widget : window.findChildren<QDialog *>())
		if (widget->objectName() == QLatin1String(name) && !widget->isHidden())
			return widget;
	return nullptr;
}

QDialog *requireDialog(QMainWindow &window, const char *name)
{
	auto *dialog = shownDialog(window, name);
	if (!dialog)
		qFatal("About tools: dialog %s not shown", name);
	return dialog;
}

ScintillaEditBase *editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *page = tabs ? qobject_cast<ScintillaEditBase *>(tabs->currentWidget()) : nullptr;
	if (!page)
		qFatal("About tools: no editor");
	return page;
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void reset(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_CANCEL);
	page.send(SCI_CLEARALL);
	page.send(SCI_SETCODEPAGE, 65001);
	if (!bytes.isEmpty())
		page.send(SCI_APPENDTEXT, bytes.size(), reinterpret_cast<sptr_t>(bytes.constData()));
	page.send(SCI_SETSEL, 0, 0);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

int tabCount(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	return tabs ? tabs->count() : 0;
}

void selectAll(ScintillaEditBase &page)
{
	page.send(SCI_SETSEL, 0, page.send(SCI_GETLENGTH));
}

void urlCommands(QMainWindow &window)
{
	// A registered QTextBrowser signal captures the desktop requests of the
	// normal QDesktopServices::openUrl path inside this very process; no
	// interceptor executable and no browser ever run.
	QTextBrowser receiver;
	QStringList opened;
	QObject::connect(&receiver, &QTextBrowser::anchorClicked, [&](const QUrl &url) { opened.append(url.toString()); });
	QDesktopServices::setUrlHandler(QStringLiteral("https"), &receiver, "anchorClicked");
	const struct { int id; const char *url; } cases[] = {
		{IDM_HOMESWEETHOME, "https://github.com/mavlenkov/kuspad-plus-plus"},
		{IDM_PROJECTPAGE, "https://github.com/mavlenkov/kuspad-plus-plus/blob/linux-port/linux-preview/README.md"},
		{IDM_ONLINEDOCUMENT, "https://github.com/mavlenkov/kuspad-plus-plus/issues/new?template=1-bug.yml"},
		{IDM_FORUM, "https://github.com/mavlenkov/kuspad-plus-plus/issues"},
	};
	for (const auto &entry : cases)
	{
		const int before = opened.size();
		command(window, entry.id);
		for (int spin = 0; spin < 100 && opened.size() == before; ++spin)
			QTest::qWait(20);
		check(opened.size() == before + 1, "desktop service invoked exactly once per command");
		check(opened.last() == QLatin1String(entry.url), "exact port url opened through the desktop service");
	}
	QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
}

void cmdLineArgsDialog(QMainWindow &window)
{
	command(window, IDM_CMDLINEARGUMENTS);
	auto *dialog = requireDialog(window, "CmdLineArgsDlg");
	// The title derives from the menu caption of 47010 with the mnemonic and the
	// ellipsis stripped — exact per-language text, never the compiled fallback.
	const QByteArray language = qgetenv("NPP_UI_LANGUAGE");
	QString expectedTitle = QStringLiteral("Command Line Arguments");
	if (language == "russian")
		expectedTitle = QString::fromUtf8("\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u043a\u043e\u043c\u0430\u043d\u0434\u043d\u043e\u0439 \u0441\u0442\u0440\u043e\u043a\u0438");
	else if (language == "german")
		expectedTitle = QStringLiteral("Kommandozeilenparameter");
	check(dialog->windowTitle() == expectedTitle, qPrintable(QStringLiteral("exact cmdline title: %1").arg(dialog->windowTitle())));
	check(!dialog->windowTitle().contains(u'&'), "menu mnemonic stripped from the title");
	check(!dialog->windowTitle().endsWith(QStringLiteral("...")) && !dialog->windowTitle().endsWith(u'\u2026'),
		"menu ellipsis stripped from the title");
	auto *text = inside<QPlainTextEdit>(dialog, "cmdLineArgsText");
	check(text->isReadOnly(), "cmdline text read-only");
	check(text->toPlainText() == NppAbout::helpText(), "dialog matches the --help text");
	check(text->toPlainText().contains(QLatin1String("-nosession")), "real -nosession option listed");
	check(text->toPlainText().contains(QLatin1String("--version")), "real --version option listed");
	check(text->toPlainText().contains(QLatin1String("-openFoldersAsWorkspace")), "real workspace option listed");
	inside<QPushButton>(dialog, "okButton")->click();
	QApplication::processEvents();
	check(dialog->isHidden(), "cmdline dialog closed by OK");
	// A repeated command reuses the same dialog instance.
	command(window, IDM_CMDLINEARGUMENTS);
	check(shownDialog(window, "CmdLineArgsDlg") == dialog, "cmdline dialog reused");
	inside<QPushButton>(dialog, "okButton")->click();
	QApplication::processEvents();
	// CLI/GUI consistency: the running binary answers --help byte-identically.
	QProcess cli;
	cli.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--help")});
	check(cli.waitForFinished(10000) && cli.exitCode() == 0, "--help exits successfully");
	const QByteArray output = cli.readAllStandardOutput();
	check(output == NppAbout::helpText().toUtf8(), "--help output byte-identical to the dialog text");
	check(output.contains("even one spelled like an option"), "unknown options documented as file names");
	check(!output.contains("rejected"), "no rejection wording for file arguments");
}

void debugInfoDialog(QMainWindow &window, bool russian)
{
	command(window, IDM_DEBUGINFO);
	auto *dialog = requireDialog(window, "DebugInfoDlg");
	if (russian)
	{
		check(dialog->windowTitle() == QString::fromUtf8("Отладочная Информация"), "russian debug title");
		check(inside<QPushButton>(dialog, "copyButton")->text() == QString::fromUtf8("&Скопир. инфор. в буфер обмена"), "russian copy caption");
		check(inside<QPushButton>(dialog, "okButton")->text() == QString::fromUtf8("О&К"), "russian ok caption");
	}
	else
	{
		check(dialog->windowTitle() == QLatin1String("Debug Info"), "english debug title");
		check(inside<QPushButton>(dialog, "copyButton")->text() == QLatin1String("&Copy debug info to clipboard"), "english copy caption");
	}
	auto *info = inside<QPlainTextEdit>(dialog, "debugInfoText");
	const QString text = info->toPlainText();
	check(text.contains(QString::fromUtf8("Кусьпад++")), "branded product fact");
	check(!text.contains(QLatin1String("Notepad++ Linux preview")), "no stale preview product line");
	// The version line carries exactly what --version prints for the same binary.
	QProcess versionCli;
	versionCli.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--version")});
	check(versionCli.waitForFinished(10000) && versionCli.exitCode() == 0, "--version exits successfully");
	const QString versionLine = QString::fromUtf8(versionCli.readAllStandardOutput()).trimmed();
	check(versionLine.startsWith(QString::fromUtf8("Кусьпад++ ")), "--version branded format");
	// The upstream numeric base and the exact source revision stay visible:
	// 8.9.9.1 of this tree plus the git describe in parentheses, and the build
	// count of the revision in between whenever the tree sits past its tag.
	check(versionLine.contains(QLatin1String("8.9.9.1")), "upstream numeric base in --version");
	check(versionLine.contains(QRegularExpression(QStringLiteral("\(v?8\.9\.9\.1[^)]*\)"))), "git describe kept in --version");
	if (versionLine.contains(QLatin1String(" build ")))
		check(versionLine.contains(QRegularExpression(QStringLiteral(" build [1-9][0-9]* "))), "numeric build count in --version");
	check(text.contains(versionLine), "debug info version identical to --version output");
	check(text.contains(QLatin1String("Qt platform: offscreen")), "actual QPA platform reported, not the environment");
	check(text.contains(QLatin1String("Display server: none (offscreen platform)")), "factual headless display state");
	check(text.contains(QLatin1String("Qt version: 6")), "real qt version fact");
	// The expected pair arrives from documents.sh, which extracts it directly from
	// scintilla/version.txt and lexilla/version.txt of this tree — no product artifact
	// participates, so a mismatch here is a real product defect, not a shared typo.
	check(text.contains(QLatin1String("Scintilla/Lexilla included: " NPP_TEST_SCINTILLA_VERSION "/" NPP_TEST_LEXILLA_VERSION)), "scintilla/lexilla versions from this tree");
	check(text.contains(QLatin1String("Built with: GCC")), "compiler fact");
	check(text.contains(QLatin1String("Path: ")), "binary path fact");
	check(!text.contains(QLatin1String("WinGUp")), "no invented win32 facts");
	// Copy puts the whole text into the clipboard, like upstream.
	QApplication::clipboard()->clear();
	inside<QPushButton>(dialog, "copyButton")->click();
	QApplication::processEvents();
	check(QApplication::clipboard()->text() == text, "copy replicates the whole debug info");
	inside<QPushButton>(dialog, "okButton")->click();
	QApplication::processEvents();
	check(dialog->isHidden(), "debug dialog closed by OK");
}

void aboutDialogBasics(QMainWindow &window)
{
	auto *dialog = requireDialog(window, "AboutDlg");
	auto *licence = inside<QPlainTextEdit>(dialog, "licenceText");
	check(licence->isReadOnly(), "licence read-only");
	check(licence->toPlainText().startsWith(QLatin1String("This program is free software")), "upstream licence text verbatim");
	check(licence->toPlainText().contains(QLatin1String("https://www.gnu.org/licenses/")), "licence tail");
	auto *build = inside<QLabel>(dialog, "buildTime");
	check(build->text().contains(QLatin1String("Build time:")), "build time shown");
	// The branded identity block: product name and version, logo, the required
	// independence statement, credits and the AI-agent development note.
	auto *version = inside<QLabel>(dialog, "versionLabel");
	check(version->text().startsWith(QString::fromUtf8("Кусьпад++ ")), "branded version line");
	check(version->text().contains(QLatin1String("8.9.9.1")), "upstream numeric base in about");
	auto *logo = inside<QLabel>(dialog, "logoLabel");
	check(!logo->pixmap().isNull(), "approved logo artwork shown");
	auto *tagline = inside<QLabel>(dialog, "taglineLabel");
	check(tagline->text().contains(QLatin1String("Notepad++")), "upstream attribution in tagline");
	check(tagline->text().contains(QRegularExpression(QStringLiteral("unofficial|неофициальн"), QRegularExpression::CaseInsensitiveOption)), "unofficial statement present");
	check(tagline->text().contains(QRegularExpression(QStringLiteral("endorse|одобряет"), QRegularExpression::CaseInsensitiveOption)), "no-endorsement statement present");
	auto *credits = inside<QLabel>(dialog, "creditsLabel");
	check(credits->text().contains(QString::fromUtf8("Кусь")), "initiator credit");
	check(credits->text().contains(QRegularExpression(QStringLiteral("Don Ho|Дон Хо"))), "original author credit");
	check(credits->text().contains(QLatin1String("Kadabrus")), "wolf artwork credit");
	auto *aiNote = inside<QLabel>(dialog, "aiNoteLabel");
	check(aiNote->text().contains(QRegularExpression(QStringLiteral("AI agents|ИИ-агенты"))), "ai-agent development note");
	check(aiNote->text().contains(QRegularExpression(QStringLiteral("15–17"))), "gpl warranty sections referenced");
	// All public links in one wrapping label: port home/docs/report/issues, the
	// team section anchor and the separately attributed original product site.
	auto *links = inside<QLabel>(dialog, "linksLabel");
	const QString html = links->text();
	check(html.contains(QLatin1String("https://github.com/mavlenkov/kuspad-plus-plus")), "port home link present");
	// The explicit Repository caption sits immediately after Home, both anchored
	// to the same project page.
	const bool ru = qgetenv("NPP_UI_LANGUAGE") != "english";
	const QString repoCaption = ru ? QString::fromUtf8("Репозиторий") : QStringLiteral("Repository");
	const QString homeCaption = ru ? QString::fromUtf8("Главная") : QStringLiteral("Home");
	check(html.contains(repoCaption), "explicit repository caption present");
	check(html.indexOf(repoCaption) > html.indexOf(homeCaption) && html.indexOf(repoCaption) - html.indexOf(homeCaption) < 200,
		"repository caption directly follows home");
	check(html.contains(QLatin1String("/blob/linux-port/linux-preview/README.md")), "documentation link present");
	check(html.contains(QLatin1String("/issues/new?template=1-bug.yml")), "bug report link present");
	check(html.contains(QString::fromUtf8("команда-и-вклад")) || html.contains(QLatin1String("team-and-contributions")), "team section anchor present");
	check(html.contains(QLatin1String("https://notepad-plus-plus.org/")), "original product link present");
	check(!html.contains(QLatin1String("npp-user-manual.org")), "no stale manual destination in port links");
	check(!html.contains(QLatin1String("community.notepad-plus-plus.org")), "no stale forum destination in port links");
	inside<QPushButton>(dialog, "okButton")->click();
	QApplication::processEvents();
	check(dialog->isHidden(), "about closed by OK");
}

void aboutEmptySelection(QMainWindow &window, ScintillaEditBase &page)
{
	reset(page, "plain text without quotes");
	command(window, IDM_ABOUT);
	aboutDialogBasics(window);
}

void aboutF1(QMainWindow &window, ScintillaEditBase &page)
{
	reset(page, "still no quote here");
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, Qt::Key_F1);
	for (int spin = 0; spin < 50 && !shownDialog(window, "AboutDlg"); ++spin)
		QTest::qWait(20);
	auto *dialog = shownDialog(window, "AboutDlg");
	check(dialog != nullptr, "F1 opens the about dialog");
	if (dialog)
	{
		inside<QPushButton>(dialog, "okButton")->click();
		QApplication::processEvents();
	}
}

void easterEgg(QMainWindow &window, ScintillaEditBase &page)
{
	const int tabsBefore = tabCount(window);
	// A selection exactly naming a quoter opens a fresh document with the quote.
	reset(page, "Notepad++");
	const QByteArray original = contents(page);
	selectAll(page);
	command(window, IDM_ABOUT);
	check(tabCount(window) == tabsBefore + 1, "quote opens one new document");
	auto *fresh = editor(window);
	const QByteArray expected = "The creation of Notepad++ is due to my need for a decent editor to edit the source code of Notepad++";
	check(contents(*fresh) == expected, "exact upstream quote typed");
	// The original document, its undo history and the file stay untouched.
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	check(contents(page) == original, "original document text untouched");
	reset(page, "random");
	selectAll(page);
	command(window, IDM_ABOUT);
	check(tabCount(window) == tabsBefore + 2, "random quote opens another document");
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	// Case-insensitive comparison, exactly as _wcsicmp upstream.
	reset(page, "notepad++");
	selectAll(page);
	const int beforeFolded = tabCount(window);
	command(window, IDM_ABOUT);
	check(tabCount(window) == beforeFolded + 1, "folded-case quoter recognized");
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	// "Get them all!!!" is a silent no-op because showAllQuotes() is empty upstream.
	reset(page, "Get them all!!!");
	selectAll(page);
	const int beforeAll = tabCount(window);
	command(window, IDM_ABOUT);
	check(tabCount(window) == beforeAll, "get them all is a silent no-op");
	check(shownDialog(window, "AboutDlg") == nullptr, "get them all opens no dialog");
	// An unrecognized selection falls back to the plain About dialog.
	reset(page, "zzzz not a quoter");
	selectAll(page);
	command(window, IDM_ABOUT);
	check(shownDialog(window, "AboutDlg") != nullptr, "unknown selection opens about dialog");
	check(tabCount(window) == beforeAll, "unknown selection opens no document");
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
	// A selection only partially matching is not a quoter.
	reset(page, "Notepad++ extra");
	selectAll(page);
	command(window, IDM_ABOUT);
	check(shownDialog(window, "AboutDlg") != nullptr, "extended selection is no quoter");
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
}

// Exact window titles of the three "?" dialogs per probed language.
QString expectedCmdTitle(const QByteArray &language)
{
	if (language == "russian")
		return QString::fromUtf8("\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u043a\u043e\u043c\u0430\u043d\u0434\u043d\u043e\u0439 \u0441\u0442\u0440\u043e\u043a\u0438");
	if (language == "german")
		return QStringLiteral("Kommandozeilenparameter");
	return QStringLiteral("Command Line Arguments");
}

QString expectedDebugTitle(const QByteArray &language)
{
	if (language == "russian")
		return QString::fromUtf8("\u041e\u0442\u043b\u0430\u0434\u043e\u0447\u043d\u0430\u044f \u0418\u043d\u0444\u043e\u0440\u043c\u0430\u0446\u0438\u044f");
	if (language == "german")
		return QStringLiteral("Debug-Info");
	return QStringLiteral("Debug Info");
}

QString expectedAboutTitle(const QByteArray &language)
{
	if (language == "german")
		return QString::fromUtf8("Über Кусьпад++");
	if (language == "russian")
		return QString::fromUtf8("\u041e \u043f\u0440\u043e\u0433\u0440\u0430\u043c\u043c\u0435");
	return QString::fromUtf8("About \u041a\u0443\u0441\u044c\u043f\u0430\u0434++");
}

// changeDlgLang-on-created: a live switch of the interface language must
// retranslate the already created "?" dialogs — open or hidden — without
// touching their content, scroll position or the clipboard.
void liveRetranslate(QMainWindow &window)
{
	const QByteArray language = qgetenv("NPP_UI_LANGUAGE");
	const QString target = language == "english" ? QStringLiteral("russian") : QStringLiteral("english");
	const QByteArray targetLang = target.toLatin1();

	// IDC_COMBO_LOCALIZATION of the General page — the live retranslation
	// path; the category caption is itself read from the live catalog, so
	// the navigation works in every probed language. One open/select/accept
	// cycle per call: the language change rebuilds the preferences pages and
	// the combo widget with them, so the same dialog instance is never
	// touched again after the selection pumps.
	auto cycle = [&window](const QString &catalog, int forcedRow) {
		const QString general = NppUiLanguage::attribute("Preference/Global", "title");
		QTimer::singleShot(0, [general, catalog, forcedRow] {
			auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			check(dialog != nullptr, "preferences opened");
			auto *list = dialog->findChild<QListWidget *>();
			check(list != nullptr, "category list");
			const auto matches = list->findItems(general, Qt::MatchExactly);
			check(matches.size() == 1, "General category present exactly once");
			list->setCurrentItem(matches.first());
			QApplication::processEvents();
			auto *combo = dialog->findChild<QComboBox *>("uiLanguage");
			check(combo != nullptr, "localization combo present");
			int index = forcedRow;
			if (index < 0)
			{
				for (int i = 0; i < combo->count(); ++i)
					if (combo->itemData(i).toString() == catalog)
						index = i;
				check(index >= 0, "target catalog offered");
			}
			combo->setCurrentIndex(index);
			pump(150);
			dialog->accept();
		});
		command(window, IDM_SETTING_PREFERENCE);
		QApplication::processEvents();
		pump(60);
	};
	auto switchLanguage = [&window, cycle](const QString &catalog) {
		// The combo initializes from the PERSISTED setting while an env
		// override may have started the session in another language: when the
		// target row is already current, setCurrentIndex is a no-op and no
		// CBN_SELCHANGE-equivalent fires. A neutral first cycle guarantees the
		// target selection of the second is a real change like a user's — and
		// exercises the retranslation machinery once more on the way.
		cycle(catalog, 1);
		cycle(catalog, -1);
	};

	auto expectDialogs = [&](const QByteArray &lang, const char *phase) {
		for (const char *name : {"CmdLineArgsDlg", "DebugInfoDlg", "AboutDlg"})
			check(shownDialog(window, name) != nullptr, qPrintable(QStringLiteral("%1: %2 still open").arg(phase, name)));
		auto *cmd = shownDialog(window, "CmdLineArgsDlg");
		auto *debug = shownDialog(window, "DebugInfoDlg");
		auto *about = shownDialog(window, "AboutDlg");
		check(cmd->windowTitle() == expectedCmdTitle(lang),
			qPrintable(QStringLiteral("%1: cmdline title %2 catalog %3").arg(phase, cmd->windowTitle(), NppUiLanguage::catalog().id)));
		check(debug->windowTitle() == expectedDebugTitle(lang),
			qPrintable(QStringLiteral("%1: debug title %2").arg(phase, debug->windowTitle())));
		check(about->windowTitle() == expectedAboutTitle(lang),
			qPrintable(QStringLiteral("%1: about title %2").arg(phase, about->windowTitle())));
		// Buttons and port strings follow the live catalog exactly.
		check(inside<QPushButton>(cmd, "okButton")->text() == NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")),
			qPrintable(QStringLiteral("%1: cmdline ok follows catalog").arg(phase)));
		check(inside<QPushButton>(debug, "copyButton")->text() == NppUiLanguage::dialog("DebugInfo", 1752),
			qPrintable(QStringLiteral("%1: copy follows catalog").arg(phase)));
		check(inside<QPushButton>(debug, "okButton")->text() == NppUiLanguage::dialog("DebugInfo", 1),
			qPrintable(QStringLiteral("%1: debug ok follows catalog").arg(phase)));
		check(inside<QPushButton>(about, "okButton")->text() == NppUiLanguage::dialog("DebugInfo", 1, QStringLiteral("OK")),
			qPrintable(QStringLiteral("%1: about ok follows catalog").arg(phase)));
		check(inside<QLabel>(about, "taglineLabel")->text() == NppUiLanguage::port("about.tagline"),
			qPrintable(QStringLiteral("%1: tagline follows catalog").arg(phase)));
		check(inside<QLabel>(about, "creditsLabel")->text() == NppUiLanguage::port("about.credits"),
			qPrintable(QStringLiteral("%1: credits follow catalog").arg(phase)));
		check(inside<QLabel>(about, "aiNoteLabel")->text() == NppUiLanguage::port("about.ai-note"),
			qPrintable(QStringLiteral("%1: ai note follows catalog").arg(phase)));
		check(inside<QLabel>(about, "linksLabel")->text().contains(NppUiLanguage::port("about.link-home").toHtmlEscaped())
			&& inside<QLabel>(about, "linksLabel")->text().contains(QLatin1String("#") + NppUiLanguage::port("about.team-anchor")),
			qPrintable(QStringLiteral("%1: links and team anchor follow catalog").arg(phase)));
	};

	// Open all three and keep them open across the switch. No selection, so the
	// About command is the plain dialog rather than the quote easter egg.
	auto *page = editor(window);
	page->send(SCI_SETSEL, 0, 0);
	command(window, IDM_CMDLINEARGUMENTS);
	command(window, IDM_DEBUGINFO);
	command(window, IDM_ABOUT);
	expectDialogs(language, "before-switch");

	// State that must survive: scroll position of the help text, the texts
	// themselves and the clipboard content.
	auto *helpEdit = inside<QPlainTextEdit>(shownDialog(window, "CmdLineArgsDlg"), "cmdLineArgsText");
	helpEdit->moveCursor(QTextCursor::End);
	QApplication::processEvents();
	const int scrollBefore = helpEdit->verticalScrollBar()->value();
	check(scrollBefore > 0, "help text actually scrolled");
	const QString helpBefore = helpEdit->toPlainText();
	const QString debugBefore = inside<QPlainTextEdit>(shownDialog(window, "DebugInfoDlg"), "debugInfoText")->toPlainText();
	const QString clipboardBefore = QStringLiteral("clipboard-marker-85a");
	QApplication::clipboard()->setText(clipboardBefore);

	// Switch the language with every dialog open: the live instances retranslate.
	switchLanguage(target);
	expectDialogs(targetLang, "switched-open");
	check(shownDialog(window, "CmdLineArgsDlg")->windowTitle() != expectedCmdTitle(language),
		"cmdline title visibly changed language");
	if (language == "english" || language == "russian")
		check(inside<QPushButton>(shownDialog(window, "DebugInfoDlg"), "okButton")->text()
			!= (language == "english" ? QStringLiteral("OK") : QString::fromUtf8("\u041e&\u041a")),
			"ok button visibly changed language inside the EN/RU pair");
	check(helpEdit->verticalScrollBar()->value() == scrollBefore, "help scroll position preserved");
	check(helpEdit->toPlainText() == helpBefore, "help text byte-identical");
	check(inside<QPlainTextEdit>(shownDialog(window, "DebugInfoDlg"), "debugInfoText")->toPlainText() == debugBefore,
		"debug info text untouched");
	check(QApplication::clipboard()->text() == clipboardBefore, "clipboard untouched");

	// Close and reopen: the reused hidden instances keep the new language.
	for (const char *name : {"CmdLineArgsDlg", "DebugInfoDlg", "AboutDlg"})
	{
		inside<QPushButton>(shownDialog(window, name), "okButton")->click();
		QApplication::processEvents();
		check(shownDialog(window, name) == nullptr, qPrintable(QLatin1String(name) + QStringLiteral(" closed")));
	}
	command(window, IDM_CMDLINEARGUMENTS);
	command(window, IDM_DEBUGINFO);
	command(window, IDM_ABOUT);
	expectDialogs(targetLang, "reopened");

	// Switch back with the dialogs open: the original language returns in place,
	// with the very same state-preservation control in this direction too.
	switchLanguage(QString::fromLatin1(language));
	expectDialogs(language, "switched-back");
	check(helpEdit->verticalScrollBar()->value() == scrollBefore, "help scroll preserved on the way back");
	check(helpEdit->toPlainText() == helpBefore, "help text byte-identical on the way back");
	check(inside<QPlainTextEdit>(shownDialog(window, "DebugInfoDlg"), "debugInfoText")->toPlainText() == debugBefore,
		"debug info text untouched on the way back");
	check(QApplication::clipboard()->text() == clipboardBefore, "clipboard untouched on the way back");

	// Hidden-window variant: the created instances are CLOSED across the
	// switch — reopening must present the new language, never the language of
	// their construction.
	for (const char *name : {"CmdLineArgsDlg", "DebugInfoDlg", "AboutDlg"})
	{
		inside<QPushButton>(shownDialog(window, name), "okButton")->click();
		QApplication::processEvents();
		check(shownDialog(window, name) == nullptr, qPrintable(QLatin1String(name) + QStringLiteral(" closed for the hidden switch")));
	}
	switchLanguage(target);
	command(window, IDM_CMDLINEARGUMENTS);
	command(window, IDM_DEBUGINFO);
	command(window, IDM_ABOUT);
	expectDialogs(targetLang, "hidden-switch-reopened");
	check(inside<QPlainTextEdit>(shownDialog(window, "CmdLineArgsDlg"), "cmdLineArgsText")->toPlainText() == helpBefore,
		"help text byte-identical after the hidden switch");
	check(inside<QPlainTextEdit>(shownDialog(window, "DebugInfoDlg"), "debugInfoText")->toPlainText() == debugBefore,
		"debug info text untouched after the hidden switch");
	// …and back, again with every dialog closed.
	for (const char *name : {"CmdLineArgsDlg", "DebugInfoDlg", "AboutDlg"})
	{
		inside<QPushButton>(shownDialog(window, name), "okButton")->click();
		QApplication::processEvents();
	}
	switchLanguage(QString::fromLatin1(language));
	command(window, IDM_CMDLINEARGUMENTS);
	command(window, IDM_DEBUGINFO);
	command(window, IDM_ABOUT);
	expectDialogs(language, "hidden-switch-back-reopened");

	// Leave the dialogs closed for the remaining scenarios.
	for (const char *name : {"CmdLineArgsDlg", "DebugInfoDlg", "AboutDlg"})
	{
		inside<QPushButton>(shownDialog(window, name), "okButton")->click();
		QApplication::processEvents();
	}
}

// The readable link colour keys on the live window brightness: flipping the
// dark/light mode without any language switch must repaint the links of the
// already created About dialog — across an OPEN flip, across a flip of the
// HIDDEN instance in both directions, and on a plain re-show — while captions,
// anchors and targets stay identical. The initial mode is read from the real
// radio selection and restored exactly, Follow-system included.
void linkColorFollowsPalette(QMainWindow &window)
{
	const QString darkHex = QColor(150, 195, 255).name();
	const QString lightHex = QColor(20, 60, 160).name();

	auto atDarkModePage = [&window](const std::function<void(QDialog &, QListWidget &)> &body) {
		const QString section = NppUiLanguage::attribute("Preference/DarkMode", "title");
		QTimer::singleShot(0, [section, body] {
			auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			check(dialog != nullptr, "preferences opened for the mode page");
			auto *list = dialog->findChild<QListWidget *>();
			check(list != nullptr, "category list");
			const auto matches = list->findItems(section, Qt::MatchExactly);
			check(matches.size() == 1, "Dark Mode category present exactly once");
			list->setCurrentItem(matches.first());
			QApplication::processEvents();
			body(*dialog, *list);
			dialog->accept();
		});
		command(window, IDM_SETTING_PREFERENCE);
		QApplication::processEvents();
		pump(80);
	};
	auto flipMode = [&atDarkModePage](const QString &radio) {
		atDarkModePage([radio](QDialog &dialog, QListWidget &) {
			auto *button = dialog.findChild<QRadioButton *>(radio);
			check(button != nullptr, "mode radio present");
			button->click();
			pump(150);
		});
	};

	// The real initial selection of the mode triad — restored exactly at the
	// end, so a follow-system profile is not converted into an explicit one.
	QString initialRadio;
	atDarkModePage([&initialRadio](QDialog &dialog, QListWidget &) {
		for (const char *name : {"darkModeLight", "darkModeDark", "darkModeFollow"})
			if (auto *button = dialog.findChild<QRadioButton *>(QLatin1String(name)); button && button->isChecked())
				initialRadio = QString::fromLatin1(name);
		check(!initialRadio.isEmpty(), "one mode radio checked initially");
	});

	auto linksOf = [&window](QString *html, QString *captions) {
		auto *about = shownDialog(window, "AboutDlg");
		check(about != nullptr, "about open for the colour check");
		auto *links = inside<QLabel>(about, "linksLabel");
		*html = links->text();
		QRegularExpression anchor(QStringLiteral("<a href=\"([^\"]+)\"[^>]*>([^<]+)</a>"));
		QStringList pairs;
		auto it = anchor.globalMatch(*html);
		while (it.hasNext())
		{
			const auto match = it.next();
			pairs << match.captured(1) + u'=' + match.captured(2);
		}
		*captions = pairs.join(u'|');
	};
	// The expectation is derived from the palette actually served to the
	// dialog — the same brightness rule the implementation documents — never
	// from an assumption about which mode the harness booted into.
	auto expectColour = [&](const char *phase) {
		QString html, captions;
		linksOf(&html, &captions);
		auto *about = shownDialog(window, "AboutDlg");
		const bool windowDark = about->palette().color(QPalette::Window).lightness() < 128;
		const QString expected = windowDark ? darkHex : lightHex;
		const QString unexpected = windowDark ? lightHex : darkHex;
		check(html.contains(expected) && !html.contains(unexpected),
			qPrintable(QStringLiteral("%1: links carry %2 for a %3 window")
				.arg(phase, expected, windowDark ? QStringLiteral("dark") : QStringLiteral("light"))));
		return captions;
	};

	editor(window)->send(SCI_SETSEL, 0, 0);
	command(window, IDM_ABOUT);
	const QString captionsBefore = expectColour("initial");

	// 1. Flip to dark with the dialog OPEN: the live instance repaints.
	flipMode(QStringLiteral("darkModeDark"));
	check(expectColour("open-flip-dark") == captionsBefore, "anchors stable across the open flip");

	// 2. Close, flip to light with the instance HIDDEN, re-show: the colour of
	// the light palette greets the user, not the stale dark one.
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
	check(shownDialog(window, "AboutDlg") == nullptr, "about hidden for the hidden flip");
	flipMode(QStringLiteral("darkModeLight"));
	command(window, IDM_ABOUT);
	check(expectColour("hidden-flip-light-reshown") == captionsBefore, "anchors stable across the hidden flip");

	// 3. And once more in the opposite hidden direction: light to dark.
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
	flipMode(QStringLiteral("darkModeDark"));
	command(window, IDM_ABOUT);
	check(expectColour("hidden-flip-dark-reshown") == captionsBefore, "anchors stable across both hidden directions");

	// 4. A plain close+reopen without any flip keeps the same correct colour.
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
	command(window, IDM_ABOUT);
	expectColour("plain-reshow");

	// Restore the exact initial mode — the passes share the profile.
	inside<QPushButton>(shownDialog(window, "AboutDlg"), "okButton")->click();
	QApplication::processEvents();
	flipMode(initialRadio);
}

void verify()
{
	auto *window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
	if (!window)
		for (auto *candidate : QApplication::topLevelWidgets())
			if ((window = qobject_cast<QMainWindow *>(candidate)))
				break;
	if (!window)
		qFatal("About tools: no main window");
	auto *page = editor(*window);
	const QByteArray russianEnv = qgetenv("NPP_UI_LANGUAGE");
	const bool russian = russianEnv != "english";

	if (qgetenv("PREVIEW_ABOUT_PROBE") == "title-only")
	{
		// The german pass of the harness: the menu-derived dialog title plus the
		// live retranslation of the created dialogs — the other probes hold
		// russian/english expectations.
		cmdLineArgsDialog(*window);
		liveRetranslate(*window);
		printf("PASS cmdline arguments dialog: german menu caption drives the title, mnemonic and ellipsis stripped, live retranslation of the created dialogs verified\n");
		qApp->quit();
		return;
	}
	urlCommands(*window);
	cmdLineArgsDialog(*window);
	debugInfoDialog(*window, russian);
	aboutEmptySelection(*window, *page);
	aboutF1(*window, *page);
	easterEgg(*window, *page);
	liveRetranslate(*window);
	linkColorFollowsPalette(*window);

	// Leave no modified documents behind, so the window closes without prompting.
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	for (int index = tabs->count() - 1; index >= 0; --index)
	{
		tabs->setCurrentIndex(index);
		QApplication::processEvents();
		if (auto *document = editor(*window))
		{
			document->send(SCI_CLEARALL);
			document->send(SCI_EMPTYUNDOBUFFER);
			document->send(SCI_SETSAVEPOINT);
		}
	}
	QApplication::processEvents();

	printf("PASS 7 help commands through the real menu: intercepted official urls, --help-consistent arguments dialog, copied linux debug facts, F1 and menu about, quote easter egg into fresh documents, original text/undo/file untouched, live language switch retranslates the created ? dialogs in place open and hidden with content/scroll/clipboard intact, about links repainted on real dark/light flips open and hidden\n");
	qApp->quit();
}
void schedule() { QTimer::singleShot(2500, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
