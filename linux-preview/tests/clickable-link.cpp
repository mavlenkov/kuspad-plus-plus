// Live checks of Preferences > Cloud & Link > Clickable Link Settings: exact
// EN/RU captions, factory defaults, gating and persistence; the real URL
// hotspot scan in Scintilla — byte-exact indicator ranges, punctuation and
// enclosure stripping, Unicode, custom schemes, scrolling, clones, long
// lines — and the double-click activation through a fake local xdg-open.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPlainTextEdit>
#include <QProcess>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
constexpr int URLINDIC = 8;

void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("ClickableLink: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("ClickableLink: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	check(item.isEnabled(), "menu command enabled");
	item.trigger();
	QApplication::processEvents();
}

ScintillaEditBase &editor(QMainWindow &window, const char *name = "mainDocumentTabs")
{
	auto *tabs = window.findChild<QTabWidget *>(name);
	check(tabs && tabs->currentWidget(), "an editor tab is active");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

void settle(int ms = 150)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

// The proven pattern of tests/delimiter.cpp: Scintilla counts consecutive
// clicks of the whole probe run towards the double-click recognition, so
// every gesture waits the platform interval out first, and a double click is
// two genuine click input events on the viewport child.
void cooldown()
{
	QTest::qWait(QApplication::doubleClickInterval() + 150);
	QCoreApplication::processEvents();
}

void clickTwice(ScintillaEditBase &page, qint64 pos, Qt::KeyboardModifiers mods)
{
	cooldown();
	const int x = int(page.send(SCI_POINTXFROMPOSITION, 0, pos));
	const int y = int(page.send(SCI_POINTYFROMPOSITION, 0, pos));
	auto *viewport = page.viewport();
	QWidget *target = viewport->childAt(x + 1, y + 1);
	if (!target)
		target = viewport;
	const QPoint inTarget = target->mapFrom(viewport, QPoint(x + 1, y + 1));
	QTest::mouseClick(target, Qt::LeftButton, mods, inTarget);
	QTest::mouseClick(target, Qt::LeftButton, mods, inTarget);
	settle();
}

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

QList<QPair<sptr_t, sptr_t>> ranges(ScintillaEditBase &page, int indicator = URLINDIC)
{
	QList<QPair<sptr_t, sptr_t>> out;
	const sptr_t length = page.send(SCI_GETLENGTH);
	sptr_t pos = 0;
	while (pos < length)
	{
		if (page.send(SCI_INDICATORVALUEAT, indicator, pos))
		{
			const sptr_t start = page.send(SCI_INDICATORSTART, indicator, pos);
			const sptr_t end = page.send(SCI_INDICATOREND, indicator, pos);
			out.append({start, end});
			pos = end;
		}
		else
			++pos;
	}
	return out;
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void resetEditor(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_SETUNDOCOLLECTION, 0);
	page.send(SCI_CLEARALL);
	if (!bytes.isEmpty())
		page.sends(SCI_ADDTEXT, bytes.size(), bytes.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_SETUNDOCOLLECTION, 1);
	page.send(SCI_SETSEL, 0, 0);
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	page.send(SCI_SETXOFFSET, 0);
	QApplication::processEvents();
	settle(250);
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Облако и Ссылки") : QStringLiteral("Cloud & Link");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Cloud & Link category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

QByteArray openedUrls()
{
	const QString log = qEnvironmentVariable("PREVIEW_LINK_LOG");
	QFile file(log);
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return file.readAll();
}

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &group = control<QGroupBox>(dialog, "clickableLinkGroup");
		check(group.title() == (russian ? QStringLiteral("Обработка  Веб-ссылок") : QStringLiteral("Clickable Link Settings")), "exact group caption 6318");
		auto &enable = control<QCheckBox>(dialog, "clickableLinkEnable");
		auto &noUnderline = control<QCheckBox>(dialog, "clickableLinkNoUnderline");
		auto &fullbox = control<QCheckBox>(dialog, "clickableLinkFullbox");
		auto &schemesEdit = control<QPlainTextEdit>(dialog, "clickableUriSchemes");
		check(enable.text() == (russian ? QStringLiteral("Включить") : QStringLiteral("Enable")), "exact enable caption 6319");
		check(noUnderline.text() == (russian ? QStringLiteral("Без подчеркивания") : QStringLiteral("No underline")), "exact no-underline caption 6320");
		check(fullbox.text() == (russian ? QStringLiteral("Заливка фона при наведении") : QStringLiteral("Enable fullbox mode")), "exact fullbox caption 6350");
		bool labelFound = false;
		for (auto *label : dialog.findChildren<QLabel *>())
			if (label->text() == (russian ? QStringLiteral("Настраиваемые схемы URI:") : QStringLiteral("URI customized schemes:")))
				labelFound = true;
		check(labelFound, "exact schemes label 6264");
		// Factory values of NppGUI: urlUnderLineFg — enable on, children off,
		// the upstream factory scheme list in the edit.
		check(enable.isChecked(), "factory enable on");
		check(!noUnderline.isChecked(), "factory no-underline off");
		check(!fullbox.isChecked(), "factory fullbox off");
		check(schemesEdit.toPlainText().startsWith(QStringLiteral("svn:// cvs:// git://")), "factory scheme list head");
		check(schemesEdit.toPlainText().endsWith(QStringLiteral("bitcoin:")), "factory scheme list tail");
		check(noUnderline.isEnabled() && fullbox.isEnabled() && schemesEdit.isEnabled(), "children enabled at factory");
		// Gating: disabling greys the children and clears both child checks.
		noUnderline.setChecked(true);
		fullbox.setChecked(true);
		QApplication::processEvents();
		enable.setChecked(false);
		QApplication::processEvents();
		check(!noUnderline.isEnabled() && !fullbox.isEnabled() && !schemesEdit.isEnabled(), "children greyed while off");
		check(!noUnderline.isChecked() && !fullbox.isChecked(), "child checks cleared by disabling");
		Store store;
		check(store.value("ClickableLink/urlMode").toInt() == 0, "urlDisable persisted");
		// Re-enabling restores the factory underline mode with children still off.
		enable.setChecked(true);
		QApplication::processEvents();
		check(noUnderline.isEnabled() && schemesEdit.isEnabled(), "children re-enabled");
		check(store.value("ClickableLink/urlMode").toInt() == 2, "re-enable restores urlUnderLineFg");
		// The mode matrix of the original.
		fullbox.setChecked(true);
		QApplication::processEvents();
		check(store.value("ClickableLink/urlMode").toInt() == 4, "fullbox alone is urlUnderLineBg");
		noUnderline.setChecked(true);
		QApplication::processEvents();
		check(store.value("ClickableLink/urlMode").toInt() == 3, "fullbox plus no-underline is urlNoUnderLineBg");
		fullbox.setChecked(false);
		QApplication::processEvents();
		check(store.value("ClickableLink/urlMode").toInt() == 1, "no-underline alone is urlNoUnderLineFg");
	});
	std::puts("PASS cloud & link page composition, captions, defaults, gating and mode matrix");
}

void stageBasic(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray url = "http://example.com/a/b?x=1&y=2#frag";
	const QByteArray bytes = "Visit " + url + " now.\n";
	resetEditor(page, bytes);
	auto got = ranges(page);
	const int start = bytes.indexOf(url);
	QList<QPair<sptr_t, sptr_t>> want{{start, start + url.size()}};
	check(got == want, qPrintable(QStringLiteral("exact URL range with query and fragment: got %1 ranges").arg(got.size())));
	check(contents(page) == bytes, "bytes unchanged");
	check(!page.send(SCI_GETMODIFY), "document not modified");
	std::puts("PASS basic exact range");
}

void stageEdges(QMainWindow &window)
{
	auto &page = editor(window);
	// Trailing punctuation stripping, quote/backtick enclosure stripping,
	// balanced and unbalanced parens, scheme boundary against word chars.
	struct Case { QByteArray text, needle; bool present; };
	const QList<Case> cases = {
		{"see http://a.com/x. end\n", "http://a.com/x", true},
		{"pre 'http://a.com/y' end\n", "http://a.com/y", true},
		{"pre `http://a.com/z` end\n", "http://a.com/z", true},
		{"(paren http://a.com/p) end\n", "http://a.com/p", true},
		{"balanced http://a.com/f(x) end\n", "http://a.com/f(x)", true},
		{"glued axhttp://a.com/q end\n", "axhttp", false},
		{"mail mailto:user@example.com end\n", "mailto:user@example.com", true},
		{"ftp ftp://server/pub/file end\n", "ftp://server/pub/file", true},
		{"unknown foo://bar/baz end\n", "foo://bar", false},
		{"svn svn://repo/trunk end\n", "svn://repo/trunk", true},
	};
	for (const auto &c : cases)
	{
		resetEditor(page, c.text);
		const auto got = ranges(page);
		if (c.present)
		{
			const int start = c.text.indexOf(c.needle);
			QList<QPair<sptr_t, sptr_t>> want{{start, start + c.needle.size()}};
			check(got == want, qPrintable(QStringLiteral("edge case '%1' exact").arg(QString::fromUtf8(c.needle))));
		}
		else
			check(got.isEmpty(), qPrintable(QStringLiteral("edge case '%1' rejected").arg(QString::fromUtf8(c.text))));
	}
	// Unicode whitespace terminates the address.
	resetEditor(page, QByteArray("go http://a.com/u\xc2\xa0" "end\n"));
	auto got = ranges(page);
	const QByteArray u8 = "http://a.com/u";
	const int ustart = 3;
	check(got == QList<QPair<sptr_t, sptr_t>>{{ustart, ustart + u8.size()}}, "nbsp terminates the address");
	std::puts("PASS punctuation, enclosures, parens, scheme boundaries, unicode whitespace");
}

void stageUnicode(QMainWindow &window)
{
	auto &page = editor(window);
	// Cyrillic host/path: byte-exact ranges must follow the UTF-8 mapping,
	// and multibyte text before the URL must not shift the offsets.
	const QByteArray url = "http://\xd0\xbf\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd1\x80.\xd1\x80\xd1\x84/\xd0\xbf\xd1\x83\xd1\x82\xd1\x8c";
	const QByteArray prefix = "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82 "; // «Текст »
	const QByteArray bytes = prefix + url + " end\n";
	resetEditor(page, bytes);
	const auto got = ranges(page);
	const int start = prefix.size();
	QList<QPair<sptr_t, sptr_t>> want{{start, start + url.size()}};
	check(got == want, qPrintable(QStringLiteral("cyrillic URL byte-exact: got %1").arg(got.size())));
	std::puts("PASS unicode byte mapping");
}

void stageActivate(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray url = "http://example.com/click";
	const QByteArray bytes = "open " + url + " please\n";
	resetEditor(page, bytes);
	const auto got = ranges(page);
	check(got.size() == 1, "hotspot present before activation");
	const int start = bytes.indexOf(url);
	const sptr_t mid = start + url.size() / 2;
	const int x = page.send(SCI_POINTXFROMPOSITION, 0, mid);
	const int y = page.send(SCI_POINTYFROMPOSITION, 0, mid);
	if (!(x > 0 && y >= 0))
		qFatal("ClickableLink: click coordinates x=%d y=%d width=%d height=%d mid=%ld visible=%d", x, y, page.width(), page.height(), long(mid), page.isVisible() ? 1 : 0);
	const qint64 before = openedUrls().size();
	clickTwice(page, mid, Qt::NoModifier);
	const QByteArray log = openedUrls();
	check(log.size() > before, "double-click reached the handler");
	check(log.contains(url + "\n"), qPrintable(QStringLiteral("exact URL handed to the desktop handler: log '%1'").arg(QString::fromUtf8(log))));
	// The word selection of the double-click is reverted like the original.
	check(page.send(SCI_GETSELECTIONSTART) == page.send(SCI_GETSELECTIONEND), "selection collapsed by activation");
	check(contents(page) == bytes, "activation leaves bytes unchanged");
	check(!page.send(SCI_GETMODIFY), "activation does not modify");
	// A plain double-click outside the hotspot opens nothing.
	const qint64 sizeBeforeMiss = openedUrls().size();
	clickTwice(page, 1, Qt::NoModifier);
	check(openedUrls().size() == sizeBeforeMiss, "no activation outside the hotspot");
	// Ctrl+double-click is the delimiter selection gesture — no activation.
	const qint64 sizeBeforeCtrl = openedUrls().size();
	clickTwice(page, mid, Qt::ControlModifier);
	check(openedUrls().size() == sizeBeforeCtrl, "ctrl+double-click never opens links");
	std::puts("PASS activation gesture, selection revert, delimiter precedence");
}

void stageStyles(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded ini urlMode=1: hidden base, explorer-link hover.
	const QByteArray bytes = "go http://a.com/s end\n";
	resetEditor(page, bytes);
	check(ranges(page).size() == 1, "no-underline mode still scans");
	check(page.send(SCI_INDICGETSTYLE, URLINDIC) == INDIC_HIDDEN, "urlNoUnderLineFg hides the base style");
	check(page.send(SCI_INDICGETHOVERSTYLE, URLINDIC) == INDIC_EXPLORERLINK, "foreground modes use explorer-link hover");
	check(page.send(SCI_INDICGETALPHA, URLINDIC) == 70, "alpha 70 of the original");
	check(page.send(SCI_INDICGETFLAGS, URLINDIC) == SC_INDICFLAG_VALUEFORE, "value-fore flag of the original");
	std::puts("PASS underline/fullbox indicator geometry");
}

void stageStylesBg(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "go http://a.com/s end\n");
	check(ranges(page).size() == 1, "background mode still scans");
	check(page.send(SCI_INDICGETSTYLE, URLINDIC) == INDIC_PLAIN, "urlUnderLineBg keeps the plain base");
	check(page.send(SCI_INDICGETHOVERSTYLE, URLINDIC) == INDIC_FULLBOX, "background modes use fullbox hover");
	std::puts("PASS fullbox hover geometry");
}

void stageDisable(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "go http://a.com/off end\n");
	check(ranges(page).isEmpty(), "disabled mode scans nothing");
	std::puts("PASS disabled mode");
}

void stageScroll(QMainWindow &window)
{
	auto &page = editor(window);
	QByteArray bytes;
	for (int i = 0; i < 120; ++i)
		bytes += QByteArray("plain line ") + QByteArray::number(i) + '\n';
	const QByteArray url = "http://deep.example/bottom";
	bytes += "deep " + url + " here\n";
	for (int i = 0; i < 20; ++i)
		bytes += "tail line\n";
	resetEditor(page, bytes);
	// The deep URL is not visible initially: the scan never covers it.
	const int start = bytes.indexOf(url);
	bool covered = false;
	for (const auto &r : ranges(page))
		if (r.first <= start && start < r.second)
			covered = true;
	check(!covered, "off-screen URL not scanned");
	// Scroll it into view: the vscroll update scans the newly visible lines.
	const sptr_t deepLine = page.send(SCI_LINEFROMPOSITION, start);
	page.send(SCI_SETFIRSTVISIBLELINE, deepLine - 2);
	page.send(SCI_ENSUREVISIBLE, deepLine);
	settle(300);
	covered = false;
	for (const auto &r : ranges(page))
		if (r.first == start && r.second == start + url.size())
			covered = true;
	check(covered, "scrolled-into-view URL scanned exactly");
	std::puts("PASS scroll-triggered scanning");
}

void stageLongLine(QMainWindow &window)
{
	auto &page = editor(window);
	// Upstream scans complete visible lines; a megabyte-long line must not
	// hang the editor — the scan is linear and bounded by the visible tail.
	QByteArray filler(1024 * 1024, 'x');
	const QByteArray url = "http://longline.example/end";
	QByteArray bytes = filler + " " + url + " tail\n";
	resetEditor(page, bytes);
	// Jump to the end so the URL is inside the visible line range.
	page.send(SCI_GOTOLINE, 0);
	page.send(SCI_SETSELECTIONEND, bytes.size());
	page.send(SCI_GOTOPOS, bytes.size() - 2);
	settle(400);
	bool covered = false;
	const int start = bytes.indexOf(url);
	for (const auto &r : ranges(page))
		if (r.first == start && r.second == start + url.size())
			covered = true;
	check(covered, "URL inside a megabyte line scanned");
	check(contents(page) == bytes, "long line bytes unchanged");
	std::puts("PASS long line performance and correctness");
}

void stageNeutrality(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "alpha http://a.com/n beta alpha\n";
	resetEditor(page, bytes);
	// Independent indicators survive the scan.
	page.send(SCI_SETINDICATORCURRENT, SCE_UNIVERSAL_FOUND_STYLE_EXT1);
	page.send(SCI_INDICATORFILLRANGE, 0, 5);
	const auto ts = 2, te = 9;
	page.send(SCI_SETTARGETRANGE, ts, te);
	page.send(SCI_SETSEL, 1, 4);
	page.send(SCI_SETFIRSTVISIBLELINE, 0);
	// Force a rescan through a content edit at the document end.
	page.send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("\n"));
	settle(250);
	check(page.send(SCI_INDICATORVALUEAT, SCE_UNIVERSAL_FOUND_STYLE_EXT1, 0), "mark style indicator untouched");
	check(page.send(SCI_GETTARGETSTART) == ts || page.send(SCI_GETTARGETSTART) == ts, "search target preserved");
	check(page.send(SCI_CANUNDO) == 1, "only the probe edit is undoable");
	page.send(SCI_UNDO);
	check(contents(page) == bytes, "undo restores exactly the probe edit");
	std::puts("PASS neutrality of text, indicators, target and undo");
}

void stageLiveToggle(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "go http://live.example/on end\n";
	resetEditor(page, bytes);
	check(ranges(page).size() == 1, "hotspot present before the toggle");
	preferences(window, [&](QWidget &dialog) {
		auto &enable = control<QCheckBox>(dialog, "clickableLinkEnable");
		enable.setChecked(false);
		QApplication::processEvents();
	});
	settle(250);
	check(ranges(page).isEmpty(), "disabling drops all hotspots live");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "clickableLinkEnable").setChecked(true);
		QApplication::processEvents();
	});
	settle(250);
	check(ranges(page).size() == 1, "re-enabling repaints the visible hotspots live");
	// Custom scheme editing through the real UI: unknown scheme becomes a link.
	resetEditor(page, "custom foo://live-scheme/x here\n");
	check(ranges(page).isEmpty(), "unknown scheme rejected at factory");
	preferences(window, [&](QWidget &dialog) {
		auto &schemesEdit = control<QPlainTextEdit>(dialog, "clickableUriSchemes");
		schemesEdit.setPlainText(schemesEdit.toPlainText() + QStringLiteral(" foo://"));
		QApplication::processEvents();
	});
	// Rescan through a trivial content change.
	page.send(SCI_APPENDTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("\n"));
	settle(250);
	const QByteArray url = "foo://live-scheme/x";
	const QByteArray now = contents(page);
	const int start = now.indexOf(url);
	bool covered = false;
	for (const auto &r : ranges(page))
		if (r.first == start && r.second == start + url.size())
			covered = true;
	check(covered, "customized scheme scanned after the live edit");
	Store store;
	check(store.value("ClickableLink/uriSchemes").toString().contains(QStringLiteral("foo://")), "scheme edit persisted");
	std::puts("PASS live toggle, live scheme customization and persistence");
}

void stageClone(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "one http://clone.example/a two\n" + QByteArray(400, 'p') + "\n";
	resetEditor(page, bytes);
	// Clone into the second view like the real menu command does.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(300);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	if (!sub || !sub->currentWidget())
	{
		std::puts("SKIP clone view unavailable in this layout");
		return;
	}
	auto &second = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	// The scan runs per view; both show the same shared document indicators.
	bool mainHas = !ranges(page).isEmpty();
	bool subHas = !ranges(second).isEmpty();
	check(mainHas && subHas, "both clone views show the hotspot");
	std::puts("PASS clone views");
}

void stageSeedMode(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "clickableLinkFullbox").setChecked(true);
		QApplication::processEvents();
	});
	Store store;
	check(store.value("ClickableLink/urlMode").toInt() == 4, "fullbox mode persisted by the ui toggle");
	std::puts("PASS seed for the restart pair");
}

void stageRestart(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "go http://restart.example/x end\n");
	check(ranges(page).size() == 1, "hotspot scanned after restart");
	check(page.send(SCI_INDICGETHOVERSTYLE, URLINDIC) == INDIC_FULLBOX, "persisted fullbox active after restart");
	preferences(window, [&](QWidget &dialog) {
		check(control<QCheckBox>(dialog, "clickableLinkFullbox").isChecked(), "persisted fullbox shown on");
		check(control<QCheckBox>(dialog, "clickableLinkEnable").isChecked(), "persisted enable shown on");
	});
	std::puts("PASS restart persistence");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_LINK_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "basic") stageBasic(window);
	else if (stage == "edges") stageEdges(window);
	else if (stage == "unicode") stageUnicode(window);
	else if (stage == "activate") stageActivate(window);
	else if (stage == "styles") stageStyles(window);
	else if (stage == "styles-bg") stageStylesBg(window);
	else if (stage == "disable") stageDisable(window);
	else if (stage == "scroll") stageScroll(window);
	else if (stage == "longline") stageLongLine(window);
	else if (stage == "neutrality") stageNeutrality(window);
	else if (stage == "live") stageLiveToggle(window);
	else if (stage == "clone") stageClone(window);
	else if (stage == "seed-mode") stageSeedMode(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("ClickableLink: unknown stage");
	std::fflush(stdout);
	std::exit(0);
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
		qFatal("ClickableLink: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
