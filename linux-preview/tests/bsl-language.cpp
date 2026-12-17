// Behavioural probe of the port-added built-in 1C:Enterprise (BSL) language
// inside the real editor binary (stage 74, owner request): extension
// detection of .bsl/.os in any letter case on a factory profile — and never
// the 1C container formats — the exact "1С (BSL)" menu entry in English and
// Russian, manual selection on a new document with live styling of real
// BSL text, session save/restore of the manual choice and clone/map views
// sharing the document without disturbing it.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "port-languages.h"
#include "bsl-lexer.h"

#include <QApplication>
#include <QMainWindow>
#include <QMenu>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("BslLanguage: %s", what);
}

bool russian() { return qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian"; }
QString stage() { return qEnvironmentVariable("PREVIEW_BSL_STAGE"); }

QAction *commandAction(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id)
			return entry;
	return nullptr;
}

void command(QMainWindow &window, int id)
{
	auto *item = commandAction(window, id);
	check(item && item->isEnabled(), qPrintable(QStringLiteral("menu command %1 enabled").arg(id)));
	item->trigger();
	QApplication::processEvents();
}

QTabWidget *tabs(QMainWindow &window)
{
	auto *bar = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(bar, "main tab widget");
	return bar;
}

ScintillaEditBase *editor(QTabWidget *bar)
{
	return static_cast<ScintillaEditBase *>(bar->currentWidget());
}

QByteArray allText(ScintillaEditBase *edit)
{
	const auto length = edit->send(SCI_GETLENGTH);
	QByteArray bytes(int(length) + 1, '\0');
	edit->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(bytes.data()));
	bytes.resize(int(length));
	return bytes;
}

QByteArray wordCharsOf(ScintillaEditBase *view)
{
	const auto length = view->send(SCI_GETWORDCHARS, 0, 0);
	QByteArray bytes(int(length) + 1, '\0');
	view->send(SCI_GETWORDCHARS, 0, reinterpret_cast<sptr_t>(bytes.data()));
	bytes.resize(int(length));
	return bytes;
}

int styleAt(ScintillaEditBase *edit, const QByteArray &bytes, const QByteArray &token)
{
	edit->send(SCI_COLOURISE, 0, -1);
	const int pos = bytes.indexOf(token);
	check(pos >= 0, qPrintable(QStringLiteral("token %1 present").arg(QString::fromUtf8(token))));
	return static_cast<int>(edit->send(SCI_GETSTYLEINDEXAT, pos));
}

// The checked language-menu action reflects exactly the active document's
// language — the same consistency the status bar caption is driven by.
void checkLanguage(QMainWindow &window, int id, const char *what)
{
	auto *action = commandAction(window, id);
	check(action, qPrintable(QStringLiteral("language action %1 exists").arg(id)));
	check(action->isChecked(), what);
	for (int other : {IDM_LANG_TEXT, IDM_LANG_CPP, IDM_LANG_BSL})
		if (other != id)
			check(!commandAction(window, other)->isChecked(), qPrintable(QStringLiteral("language %1 not simultaneously checked").arg(other)));
}

void selectTab(QMainWindow &window, const QString &name)
{
	auto *bar = tabs(window);
	for (int i = 0; i < bar->count(); ++i)
		if (bar->tabText(i).contains(name))
		{
			bar->setCurrentIndex(i);
			QApplication::processEvents();
			return;
		}
	qFatal("BslLanguage: tab %s missing", qPrintable(name));
}

void stageDetect(QMainWindow &window)
{
	// The menu entry itself: exact caption in BOTH localizations, enabled and
	// loose (ungrouped) in the compact arrangement like the upstream XML/YAML.
	auto *bsl = commandAction(window, IDM_LANG_BSL);
	check(bsl, "BSL menu action registered");
	const QString caption = bsl->text().remove(u'&').split(u'\t').first();
	check(caption == QString::fromUtf8("1С (BSL)"), qPrintable(QStringLiteral("exact menu caption, got '%1'").arg(caption)));
	check(bsl->isEnabled(), "BSL menu entry enabled");

	const QByteArray keyword = "Если";
	selectTab(window, QString::fromUtf8("модуль"));
	checkLanguage(window, IDM_LANG_BSL, ".bsl auto-detected on a factory profile");
	auto *edit = editor(tabs(window));
	const QByteArray text = allText(edit);
	check(styleAt(edit, text, keyword) == NppBsl::SCE_BSL_KEYWORD, "cyrillic keyword actually styled in the real editor");

	selectTab(window, QStringLiteral("script"));
	checkLanguage(window, IDM_LANG_BSL, ".OS uppercase extension detected");

	// 1C containers are never script: not BSL, whatever else claims them.
	for (const QString container : {QStringLiteral("data"), QStringLiteral("notes")})
	{
		selectTab(window, container);
		check(!commandAction(window, IDM_LANG_BSL)->isChecked(),
			qPrintable(container + QStringLiteral(" container must never detect as BSL")));
	}
	std::printf("PASS %s detection: .bsl/.os any case, containers excluded, exact menu caption\n", russian() ? "russian" : "english");
	std::fflush(stdout);
	std::exit(0);
}

void stageManual(QMainWindow &window)
{
	// New empty document -> explicit menu choice -> live typing is styled.
	command(window, IDM_FILE_NEW);
	command(window, IDM_LANG_BSL);
	checkLanguage(window, IDM_LANG_BSL, "manual menu choice applies to the new document");
	auto *edit = editor(tabs(window));
	const QByteArray code = "Процедура Тест()\nЕсли Истина Тогда\nСообщить(\"ок\");\nКонецЕсли;\nКонецПроцедуры\n";
	edit->sends(SCI_SETTEXT, 0, code.constData());
	check(styleAt(edit, code, "Процедура") == NppBsl::SCE_BSL_KEYWORD, "typed keyword styled after manual selection");
	check(styleAt(edit, code, "Сообщить") == NppBsl::SCE_BSL_FUNCTION, "typed builtin styled after manual selection");
	check(styleAt(edit, code, "ок") == NppBsl::SCE_BSL_STRING, "typed string styled after manual selection");
	std::printf("PASS %s manual menu selection on a new document with live styling\n", russian() ? "russian" : "english");
	std::fflush(stdout);
	std::exit(0);
}

void stageSessionSave(QMainWindow &window)
{
	// draft.txt holds BSL text but carries no script extension: only the
	// MANUAL choice can follow it into the session.
	selectTab(window, QStringLiteral("draft"));
	command(window, IDM_LANG_BSL);
	checkLanguage(window, IDM_LANG_BSL, "manual choice before close");
	check(window.close(), "clean close for the session snapshot");
	QTimer::singleShot(1500, [] { std::exit(0); });
}

void stageSessionRestore(QMainWindow &window)
{
	selectTab(window, QStringLiteral("draft"));
	checkLanguage(window, IDM_LANG_BSL, "manual BSL choice restored from the session");
	auto *edit = editor(tabs(window));
	const QByteArray text = allText(edit);
	check(styleAt(edit, text, "Тогда") == NppBsl::SCE_BSL_KEYWORD, "restored document actually styled");
	selectTab(window, QString::fromUtf8("модуль"));
	checkLanguage(window, IDM_LANG_BSL, "detected .bsl language consistent across the session restore");
	std::printf("PASS session: manual choice and detection survive save/restore\n");
	std::fflush(stdout);
	std::exit(0);
}

void stageClone(QMainWindow &window)
{
	selectTab(window, QString::fromUtf8("модуль"));
	checkLanguage(window, IDM_LANG_BSL, "baseline detection");
	auto *first = editor(tabs(window));
	const QByteArray text = allText(first);
	// activateBuffer of the original re-applies the delimiter preference on
	// every activation, so raw SCI_SETWORDCHARS customisation is not a clone
	// invariant — the honest ones are the shared document itself: bytes,
	// selection and styling must come through clone and map undisturbed.
	first->send(SCI_SETSEL, 2, 8);

	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QApplication::processEvents();
	const auto bars = window.findChildren<QTabWidget *>();
	check(bars.size() >= 2, "two views after clone");
	ScintillaEditBase *second = nullptr;
	for (auto *bar : bars)
		if (bar != tabs(window) && bar->count() > 0)
			second = static_cast<ScintillaEditBase *>(bar->currentWidget());
	check(second, "clone editor in the second view");
	check(styleAt(second, text, "Если") == NppBsl::SCE_BSL_KEYWORD, "clone view styles the shared BSL document");

	command(window, IDM_VIEW_DOC_MAP);
	QApplication::processEvents();
	auto *map = window.findChild<ScintillaEditBase *>("documentMapView");
	check(map, "document map view exists");
	map->send(SCI_COLOURISE, 0, -1);
	const int pos = text.indexOf("Если");
	check(pos >= 0 && int(map->send(SCI_GETSTYLEINDEXAT, pos)) == NppBsl::SCE_BSL_KEYWORD, "map view styles the shared BSL document");

	check(allText(first) == text, "document bytes unchanged through clone and map");
	check(first->send(SCI_GETSELECTIONSTART) == 2 && first->send(SCI_GETSELECTIONEND) == 8, "selection intact through clone and map");
	check(styleAt(first, text, "Если") == NppBsl::SCE_BSL_KEYWORD, "primary view still styled after clone and map");
	command(window, IDM_VIEW_DOC_MAP);  // close the panel again
	std::printf("PASS clone and document map share the BSL lexer without touching the document\n");
	std::fflush(stdout);
	std::exit(0);
}

// Stage 74 rework (acceptance defect 1): the ACTUAL colours of the language
// in the real configured editor — read straight from the Scintilla style
// table after the window is shown, with no forced repaint and no colourise:
// upstream XML themes predate this port-only language, so the compile-time
// fallback rows must apply, in the light or dark variant chosen by the
// background of the active XML theme itself.
void stageColors(QMainWindow &window)
{
	const bool darkTheme = qEnvironmentVariable("PREVIEW_BSL_THEME") == "dark";
	// Windows COLORREF layout, the same rgb() of style-theme.h.
	const auto rgb = [](int red, int green, int blue) { return red | (green << 8) | (blue << 16); };
	const auto luminance = [](int colour) {
		const int r = colour & 0xff, g = (colour >> 8) & 0xff, b = (colour >> 16) & 0xff;
		return (r * 299 + g * 587 + b * 114) / 1000;
	};

	const auto checkView = [&](ScintillaEditBase *view, const char *what) {
		const int baseBack = int(view->send(SCI_STYLEGETBACK, STYLE_DEFAULT));
		const int keyword = int(view->send(SCI_STYLEGETFORE, NppBsl::SCE_BSL_KEYWORD));
		const int comment = int(view->send(SCI_STYLEGETFORE, NppBsl::SCE_BSL_COMMENT));
		const int string = int(view->send(SCI_STYLEGETFORE, NppBsl::SCE_BSL_STRING));
		const int number = int(view->send(SCI_STYLEGETFORE, NppBsl::SCE_BSL_NUMBER));
		const int function = int(view->send(SCI_STYLEGETFORE, NppBsl::SCE_BSL_FUNCTION));
		// The exact fallback values of the matching variant — not the uniform
		// black-on-white / ccdcdc-on-3f3f3f of the acceptance defect.
		const int expectedKeyword = darkTheme ? rgb(0x6a, 0x9f, 0xff) : rgb(0x00, 0x00, 0xff);
		const int expectedString = darkTheme ? rgb(0xce, 0x91, 0x78) : rgb(0xa3, 0x15, 0x15);
		check(keyword == expectedKeyword, qPrintable(QStringLiteral("%1: keyword fore 0x%2, expected the %1 fallback 0x%3")
			.arg(QLatin1String(what)).arg(keyword, 0, 16).arg(expectedKeyword, 0, 16)));
		check(string == expectedString, qPrintable(QStringLiteral("%1: string fore 0x%2 is not the %1 fallback").arg(QLatin1String(what)).arg(string, 0, 16)));
		check(comment != 0 && number != 0 && function != 0, qPrintable(QStringLiteral("%1: token colours stuck at black").arg(QLatin1String(what))));
		check(keyword != comment && keyword != string && keyword != number && comment != string,
			qPrintable(QStringLiteral("%1: token colours not distinct").arg(QLatin1String(what))));
		// Readability against the background actually configured, in either theme.
		const int lumGap = qAbs(luminance(keyword) - luminance(baseBack));
		check(lumGap > 60 || (luminance(baseBack) < 128 && luminance(keyword) > 120),
			qPrintable(QStringLiteral("%1: keyword unreadable on its background (fore 0x%2 back 0x%3)")
				.arg(QLatin1String(what)).arg(keyword, 0, 16).arg(baseBack, 0, 16)));
		// Sanity of the theme itself: light default theme is bright, dark XML is dark.
		if (darkTheme)
			check(luminance(baseBack) < 100, qPrintable(QStringLiteral("%1: dark theme background not dark").arg(QLatin1String(what))));
		else
			check(luminance(baseBack) > 200, qPrintable(QStringLiteral("%1: light theme background not bright").arg(QLatin1String(what))));
	};

	selectTab(window, QString::fromUtf8("модуль"));
	checkLanguage(window, IDM_LANG_BSL, "detection baseline for the colour stage");
	auto *first = editor(tabs(window));
	checkView(first, "primary");

	// The clone view and the document map share the lexer through the very
	// same application path — their style tables must carry the same colours.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QApplication::processEvents();
	const auto bars = window.findChildren<QTabWidget *>();
	ScintillaEditBase *second = nullptr;
	for (auto *bar : bars)
		if (bar != tabs(window) && bar->count() > 0)
			second = static_cast<ScintillaEditBase *>(bar->currentWidget());
	check(second, "clone view for the colour stage");
	checkView(second, "clone");

	command(window, IDM_VIEW_DOC_MAP);
	QApplication::processEvents();
	auto *map = window.findChild<ScintillaEditBase *>("documentMapView");
	check(map, "document map for the colour stage");
	checkView(map, "map");
	command(window, IDM_VIEW_DOC_MAP);

	std::printf("PASS %s theme colours: exact %s fallback in primary, clone and map, readable and distinct\n",
		darkTheme ? "dark" : "light", darkTheme ? "dark" : "light");
	std::fflush(stdout);
	std::exit(0);
}

void verify(QMainWindow &window)
{
	const QString s = stage();
	if (s == "detect") stageDetect(window);
	else if (s == "manual") stageManual(window);
	else if (s == "session-save") stageSessionSave(window);
	else if (s == "session-restore") stageSessionRestore(window);
	else if (s == "clone") stageClone(window);
	else if (s == "colors") stageColors(window);
	else qFatal("BslLanguage: unknown stage");
}

void schedule()
{
	QTimer::singleShot(2500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("BslLanguage: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
