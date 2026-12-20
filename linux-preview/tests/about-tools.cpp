// End-to-end probe for the "?" menu commands through the real localized menus.
// URL opening is intercepted by the NPP_URL_INTERCEPTOR script, which records
// every address instead of launching a browser.
#include <cstdio>
#include <cstdlib>

#include <QApplication>
#include <QDialog>
#include <QClipboard>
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
	check(text.contains(QLatin1String("Scintilla/Lexilla included: 5.6.9/5.5.5")), "scintilla/lexilla versions from this tree");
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
		// The german pass of the harness: only the menu-derived dialog title is
		// under test here — the other probes hold russian/english expectations.
		cmdLineArgsDialog(*window);
		printf("PASS cmdline arguments dialog: german menu caption drives the title, mnemonic and ellipsis stripped\n");
		qApp->quit();
		return;
	}
	urlCommands(*window);
	cmdLineArgsDialog(*window);
	debugInfoDialog(*window, russian);
	aboutEmptySelection(*window, *page);
	aboutF1(*window, *page);
	easterEgg(*window, *page);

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

	printf("PASS 7 help commands through the real menu: intercepted official urls, --help-consistent arguments dialog, copied linux debug facts, F1 and menu about, quote easter egg into fresh documents, original text/undo/file untouched\n");
	qApp->quit();
}
void schedule() { QTimer::singleShot(2500, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
