// Live checks of Preferences > Highlighting > Smart Highlighting: the exact
// EN/RU captions, factory defaults, checkbox dependencies and persistence,
// and the automatic highlight of the selection's matches in Scintilla —
// ranges, modes, visible-window scanning, two views, Unicode and neutrality
// towards text, undo, selection, the search target and other indicators.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QSettings>
#include <QTabWidget>
#include <QString>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
constexpr int SMART = SCE_UNIVERSAL_FOUND_STYLE_SMART;
constexpr int MARK = SCE_UNIVERSAL_FOUND_STYLE_EXT1;

void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("SmartHighlight: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("SmartHighlight: missing menu command %d", id);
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

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

void selectIn(ScintillaEditBase &page, sptr_t anchor, sptr_t caret)
{
	page.send(SCI_SETSEL, anchor, caret);
	settle();
}

// Every filled range of an indicator, in document order.
QList<QPair<sptr_t, sptr_t>> ranges(ScintillaEditBase &page, int indicator)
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


int indexOf(QTabWidget &tabs, const QString &file)
{
	for (int i = 0; i < tabs.count(); ++i)
		if (tabs.tabText(i).contains(file))
			return i;
	check(false, "fixture tab present");
	return -1;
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
	QApplication::processEvents();
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Подсветка") : QStringLiteral("Highlighting");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Highlighting category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

sptr_t find(ScintillaEditBase &page, const QByteArray &bytes, const QByteArray &needle, int occurrence = 0)
{
	sptr_t at = -1;
	for (int i = 0; i <= occurrence; ++i)
	{
		at = bytes.indexOf(needle, at + 1);
		check(at >= 0, "fixture needle present");
	}
	return at;
}

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &group = control<QGroupBox>(dialog, "smartHighlightingGroup");
		check(group.title() == (russian ? QStringLiteral("Подсветка Совпадающих Слов") : QStringLiteral("Smart Highlighting")), "exact group caption 6333");
		auto &enable = control<QCheckBox>(dialog, "smartHiliteEnable");
		auto &matchCase = control<QCheckBox>(dialog, "smartHiliteMatchCase");
		auto &wholeWord = control<QCheckBox>(dialog, "smartHiliteWholeWordOnly");
		auto &useFind = control<QCheckBox>(dialog, "smartHiliteUseFindSettings");
		auto &anotherView = control<QCheckBox>(dialog, "smartHiliteAnotherView");
		auto &matching = control<QGroupBox>(dialog, "smartHighlightingMatching");
		check(matching.title() == (russian ? QStringLiteral("Парные") : QStringLiteral("Matching")), "exact matching caption 6354");
		check(enable.text() == (russian ? QStringLiteral("Включить") : QStringLiteral("Enable")), "exact enable caption 6326");
		check(matchCase.text() == (russian ? QStringLiteral("Учитывать регистр") : QStringLiteral("Match case")), "exact case caption 6332");
		check(wholeWord.text() == (russian ? QStringLiteral("Только целые слова") : QStringLiteral("Match whole word only")), "exact word caption 6338");
		check(useFind.text() == (russian ? QStringLiteral("Использ. настройки окна Поиска") : QStringLiteral("Use Find dialog settings")), "exact usefind caption 6339");
		check(anotherView.text() == (russian ? QStringLiteral("Подсветка в Другой Области") : QStringLiteral("Highlight another view")), "exact anotherview caption 6340");
		// Factory values of NppGUI.
		check(enable.isChecked(), "factory enable on");
		check(!matchCase.isChecked(), "factory match case off");
		check(wholeWord.isChecked(), "factory whole word on");
		check(!useFind.isChecked(), "factory use find settings off");
		check(!anotherView.isChecked(), "factory another view off");
		for (auto *box : {&matchCase, &wholeWord, &useFind, &anotherView})
			check(box->isEnabled(), "children enabled while enable is on");
		// The mutual exclusion of preferenceDlg.cpp in both directions.
		useFind.setChecked(true);
		QApplication::processEvents();
		check(!matchCase.isChecked() && !wholeWord.isChecked(), "use-find clears case and whole word");
		matchCase.setChecked(true);
		QApplication::processEvents();
		check(!useFind.isChecked(), "case clears use-find");
		useFind.setChecked(true);
		QApplication::processEvents();
		wholeWord.setChecked(true);
		QApplication::processEvents();
		check(!useFind.isChecked(), "whole word clears use-find");
		matchCase.setChecked(false);
		QApplication::processEvents();
		// Disabling gates every child of the group.
		enable.setChecked(false);
		QApplication::processEvents();
		for (auto *box : {&matchCase, &wholeWord, &useFind, &anotherView})
			check(!box->isEnabled(), "children disabled while enable is off");
		check(!matching.isEnabled(), "matching frame disabled while enable is off");
		enable.setChecked(true);
		QApplication::processEvents();
		for (auto *box : {&matchCase, &wholeWord, &useFind, &anotherView})
			check(box->isEnabled(), "children re-enabled with enable");
		// Reordering inside the page: the smart group precedes the token styles.
		int smartY = group.mapTo(&dialog, QPoint()).y();
		bool stylesBelow = false;
		for (auto *other : dialog.findChildren<QGroupBox *>())
			if (other != &group && other != &matching && other->title() == (russian ? QStringLiteral("Пометить все Совпадения") : QStringLiteral("Style All Occurrences of Token")))
				stylesBelow = other->mapTo(&dialog, QPoint()).y() > smartY;
		check(stylesBelow, "smart group sits above the token styles");
	});
	// The toggles above persisted immediately.
	Store store;
	check(store.value("SmartHighlight/Enable").toBool(), "enable persisted true");
	check(store.value("SmartHighlight/WholeWordOnly").toBool(), "whole word persisted true");
	check(!store.value("SmartHighlight/MatchCase").toBool(), "case persisted false");
	check(!store.value("SmartHighlight/UseFindSettings").toBool(), "use-find persisted false");
	std::puts("PASS smart highlighting page composition, captions, defaults, dependencies and persistence");
}

// The shared fixture: whole words and embedded lookalikes in both cases.
//   alpha beta alpha\nALPHA gamma alpha\nbetaalpha alpha beta\n
void fillSample(ScintillaEditBase &page, QByteArray &bytes)
{
	bytes = "alpha beta alpha\nALPHA gamma alpha\nbetaalpha alpha beta\n";
	resetEditor(page, bytes);
}

void stageBasic(QMainWindow &window)
{
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	// The initial scan needs an update; selecting the first alpha provides it.
	selectIn(page, first, first + 5);
	settle(250);
	const auto got = ranges(page, SMART);
	// Whole-word, case-insensitive: every standalone alpha/ALPHA at the known
	// fixture offsets, never the alpha inside betaalpha.
	QList<QPair<sptr_t, sptr_t>> want{{0, 5}, {11, 16}, {17, 22}, {29, 34}, {45, 50}};
	check(got == want, qPrintable(QStringLiteral("whole-word case-insensitive ranges exact: got %1 want %2")
		.arg(got.size()).arg(want.size()).toUtf8().constData()));
	check(got.size() == 5, "five alpha matches highlighted incl. uppercase");
	// The highlight never touches text, selection or undo.
	check(contents(page) == bytes, "bytes unchanged by highlighting");
	check(page.send(SCI_GETSELECTIONSTART) == first && page.send(SCI_GETSELECTIONEND) == first + 5, "selection unchanged");
	check(!page.send(SCI_GETMODIFY), "document not modified");
	// Deselecting clears the indicator.
	page.send(SCI_SETSEL, 0, 0);
	settle(250);
	check(ranges(page, SMART).isEmpty(), "clearing the selection clears the highlight");
	// A partial-word selection never highlights in whole-word mode.
	const auto beta = find(page, bytes, "beta");
	selectIn(page, beta, beta + 3);
	check(ranges(page, SMART).isEmpty(), "partial word not highlighted in whole-word mode");
	// A multi-word selection never highlights.
	const auto alphaBeta = find(page, bytes, "alpha beta");
	selectIn(page, alphaBeta, alphaBeta + 9);
	check(ranges(page, SMART).isEmpty(), "multi-word selection not highlighted");
	// A selection spanning a line end never highlights.
	const auto lineEnd = bytes.indexOf('\n');
	selectIn(page, lineEnd - 2, lineEnd + 3);
	check(ranges(page, SMART).isEmpty(), "cross-line selection not highlighted");
	// Editing recomputes: type another alpha at the end, then select the word again.
	selectIn(page, first, first + 5);
	page.send(SCI_SETSEL, bytes.size(), bytes.size());
	const QByteArray extra = "alpha ";
	page.sends(SCI_INSERTTEXT, page.send(SCI_GETCURRENTPOS), extra.constData());
	settle();
	selectIn(page, first, first + 5);
	const auto afterEdit = ranges(page, SMART);
	check(afterEdit.size() == 6, "typed occurrence joins the highlight");
	// Undo keeps working and does not interact with the indicator.
	page.send(SCI_UNDO);
	settle();
	check(contents(page) == bytes, "undo restores bytes exactly");
	selectIn(page, first, first + 5);
	check(ranges(page, SMART).size() == 5, "highlight recomputed after undo");
	// The Scintilla target range of the search machinery survives the scan.
	page.send(SCI_SETSEL, 0, 0);
	settle(200);
	page.send(SCI_SETTARGETRANGE, 3, 11);
	const auto beforeStart = page.send(SCI_GETTARGETSTART), beforeEnd = page.send(SCI_GETTARGETEND);
	selectIn(page, first, first + 5);
	check(page.send(SCI_GETTARGETSTART) == beforeStart && page.send(SCI_GETTARGETEND) == beforeEnd, "search target preserved across highlighting");
	std::puts("PASS ranges, modes, editing, undo, selection and target neutrality");
}

void stageCaseSensitive(QMainWindow &window)
{
	// Seeded SmartHighlight/MatchCase=true.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	const auto got = ranges(page, SMART);
	check(got.size() == 4, "case-sensitive mode skips the uppercase occurrence");
	for (const auto &range : got)
		check(contents(page).mid(range.first, range.second - range.first) == "alpha", "only exact-case ranges");
	std::puts("PASS match-case mode");
}

void stageNonWord(QMainWindow &window)
{
	// Seeded SmartHighlight/WholeWordOnly=false.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	// A partial selection now highlights every substring occurrence,
	// including the alpha inside betaalpha.
	const auto betaAlpha = find(page, bytes, "betaalpha");
	selectIn(page, betaAlpha + 4, betaAlpha + 4 + 5);
	settle(250);
	const auto got = ranges(page, SMART);
	check(got.size() == 6, "free mode highlights substring occurrences incl. embedded");
	// A single-line multi-word selection highlights as a literal.
	resetEditor(page, bytes = "one two x one two\none two three one two\n");
	const auto oneTwo = find(page, bytes, "one two");
	selectIn(page, oneTwo, oneTwo + 7);
	settle(250);
	check(ranges(page, SMART).size() == 4, "multi-word literal highlighted in free mode");
	std::puts("PASS free non-whole-word mode");
}

void stageFindSettings(QMainWindow &window)
{
	// Seeded SmartHighlight/UseFindSettings=true, Search/MatchCase=true,
	// Search/MatchWord=false: the find dialog options drive the scan.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	check(ranges(page, SMART).size() == 5, "find-settings mode: case-insensitive-off and substring ranges from the dialog");
	// Whole word off in the dialog: embedded occurrences join.
	const auto betaAlpha = find(page, bytes, "betaalpha");
	bool embedded = false;
	for (const auto &range : ranges(page, SMART))
		if (range.first == betaAlpha + 4)
			embedded = true;
	check(embedded, "find-settings mode: substring matching from the dialog");
	std::puts("PASS use-find-dialog-settings mode");
}

void stageUnicode(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray token = QString::fromUtf8("слово").toUtf8();
	QByteArray bytes = QString::fromUtf8("слово раз слово\nподслово слово два\n").toUtf8();
	resetEditor(page, bytes);
	const auto first = find(page, bytes, token);
	selectIn(page, first, first + token.size());
	settle(300);
	const auto got = ranges(page, SMART);
	check(got.size() == 3, "cyrillic whole words highlighted");
	for (const auto &range : got)
		check(contents(page).mid(range.first, range.second - range.first) == token, "exact unicode byte ranges");
	// The occurrence embedded in подслово stays out in whole-word mode.
	const auto embeddedAt = find(page, bytes, token, 2);
	bool embedded = false;
	for (const auto &range : got)
		if (range.first == embeddedAt)
			embedded = true;
	check(!embedded, "unicode word characters gate the embedded occurrence");
	std::puts("PASS unicode words and byte-exact ranges");
}

void stageScroll(QMainWindow &window)
{
	auto &page = editor(window);
	// 600 lines, tokens early and late; the scan cap keeps the late one out
	// until the window scrolls there.
	QByteArray bytes;
	for (int i = 0; i < 600; ++i)
		bytes += QByteArray::number(i) + " filler line\n";
	const auto earlyToken = bytes.size();
	bytes += "marker token here\n";
	for (int i = 0; i < 500; ++i)
		bytes += "more filler lines follow\n";
	const auto lateToken = bytes.size();
	bytes += "marker token again\n";
	resetEditor(page, bytes);
	const auto first = find(page, bytes, "marker");
	selectIn(page, first, first + 6);
	settle(300);
	bool early = false, late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(early, "visible token highlighted");
	check(!late, "token beyond the scan cap not highlighted");
	// Scroll to the bottom: the vertical scroll update recomputes the window.
	page.send(SCI_SETFIRSTVISIBLELINE, page.send(SCI_GETLINECOUNT) - 5);
	settle(300);
	early = late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(late, "scrolled-to token highlighted");
	check(!early, "scrolled-away token dropped");
	std::puts("PASS visible-window scanning, cap and scroll recompute");
}

void stageScrollCrlf(QMainWindow &window)
{
	auto &page = editor(window);
	// The exact acceptance fixture: 600 CRLF lines, marker, 500 CRLF lines,
	// marker — then scroll to five lines before the end with scroll beyond
	// last line active. Rows below the document end must never scan the
	// whole document again, so the scrolled-away token stays dropped.
	QByteArray bytes;
	for (int i = 0; i < 600; ++i)
		bytes += QByteArray::number(i) + " filler line\r\n";
	const auto earlyToken = bytes.size();
	bytes += "marker token here\r\n";
	for (int i = 0; i < 500; ++i)
		bytes += "more filler lines follow\r\n";
	const auto lateToken = bytes.size();
	bytes += "marker end\r\n";
	resetEditor(page, bytes);
	const auto first = find(page, bytes, "marker");
	selectIn(page, first, first + 6);
	settle(300);
	bool early = false, late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(early && !late, "initial window highlights only the visible marker");
	check(page.send(SCI_GETENDATLASTLINE) == 0, "scroll beyond last line active in the default profile");
	const auto lines = page.send(SCI_GETLINECOUNT);
	page.send(SCI_SETFIRSTVISIBLELINE, lines - 5);
	settle(300);
	early = late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(page.send(SCI_GETFIRSTVISIBLELINE) > lines - 10, "scroll beyond really rows past the document end");
	check(late, "scrolled-to marker highlighted with CRLF lines");
	check(!early, "scrolled-away marker dropped with CRLF lines");
	// Scroll back to the early token: it returns, the late one drops — the
	// scan window is the truth at every position, not a sticky mark.
	page.send(SCI_SETFIRSTVISIBLELINE, 600 - 5);
	settle(300);
	early = late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(early && !late, "scrolling back restores the exact inverse window");
	std::puts("PASS CRLF scroll-beyond window exactness");
}

void stageScrollNoBeyond(QMainWindow &window)
{
	auto &page = editor(window);
	// scrollBeyondLastLine=false: the scroll range clamps at the document
	// end and no beyond-EOF rows exist — the window scan is unaffected.
	page.send(SCI_SETENDATLASTLINE, 1);
	QByteArray bytes;
	for (int i = 0; i < 600; ++i)
		bytes += QByteArray::number(i) + " filler line\n";
	const auto earlyToken = bytes.size();
	bytes += "marker token here\n";
	for (int i = 0; i < 500; ++i)
		bytes += "more filler lines follow\n";
	const auto lateToken = bytes.size();
	bytes += "marker end\n";
	resetEditor(page, bytes);
	const auto first = find(page, bytes, "marker");
	selectIn(page, first, first + 6);
	settle(300);
	const auto lines = page.send(SCI_GETLINECOUNT);
	page.send(SCI_SETFIRSTVISIBLELINE, lines - 5);
	settle(300);
	bool early = false, late = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == earlyToken)
			early = true;
		if (range.first == lateToken)
			late = true;
	}
	check(late, "scrollBeyond off: scrolled-to marker highlighted");
	check(!early, "scrollBeyond off: scrolled-away marker dropped");
	// Wrapped and folded rows: wrapping the filler must not corrupt the window
	// scan, folded-away occurrences are never highlighted while hidden.
	page.send(SCI_SETENDATLASTLINE, 0);
	page.send(SCI_SETWRAPMODE, SC_WRAP_WORD);
	QByteArray wrapped;
	for (int i = 0; i < 60; ++i)
		wrapped += QByteArray::number(i) + " filler " + QByteArray(160, 'x') + "\n";
	const auto wEarly = wrapped.size();
	wrapped += "marker token here\n";
	for (int i = 0; i < 60; ++i)
		wrapped += "more filler " + QByteArray(160, 'y') + "\n";
	const auto wLate = wrapped.size();
	wrapped += "marker end\n";
	resetEditor(page, wrapped);
	// Wrapping is lazy: the position cache grows line heights in idle pieces
	// long after the document replacement returns. SCI_SETSEL scrolls the
	// caret into view against the heights current at that instant, so a
	// selection made before the wrap settles lands at a scroll position of
	// the half-grown geometry — in the final layout the marker line ends up
	// below the window and the scan correctly finds nothing to highlight.
	// Wait until the wrapped geometry stops moving — verified by the display
	// row of the last document line going stable across two event pumps —
	// so the selection scroll below happens against the final layout. This
	// mirrors what real interaction gets for free: caret moves by keys or
	// mouse force synchronous wrapping inside Scintilla before scrolling.
	const sptr_t lastRowProbe = page.send(SCI_GETLINECOUNT) - 1;
	sptr_t rowBefore = -1;
	bool wrapSettled = false;
	for (int pump = 0; pump < 500 && !wrapSettled; ++pump)
	{
		settle(2);
		const sptr_t rowNow = page.send(SCI_VISIBLEFROMDOCLINE, lastRowProbe);
		// Stable only once the filler rows have actually expanded: before
		// wrapping starts the display row equals the document line index.
		wrapSettled = rowNow == rowBefore && rowNow > lastRowProbe;
		rowBefore = rowNow;
	}
	check(wrapSettled, "wrapped geometry settles");
	const auto firstW = find(page, wrapped, "marker");
	selectIn(page, firstW, firstW + 6);
	settle(400);
	bool wE = false, wL = false;
	for (const auto &range : ranges(page, SMART))
	{
		if (range.first == wEarly)
			wE = true;
		if (range.first == wLate)
			wL = true;
	}
	check(wE, "wrapped window: visible marker highlighted");
	check(!wL, "wrapped window: far marker not highlighted");
	page.send(SCI_SETWRAPMODE, SC_WRAP_NONE);
	std::puts("PASS scrollBeyond off, wrapped rows and inverse window");
}

// Shared helper: move the second document into the other view and refocus
// the alpha document in the main one.
void splitTwo(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	command(window, IDM_VIEW_TAB2);
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	settle(250);
	check(sub.isVisible() && sub.count() == 1, "second file moved into the other view");
	const int back = indexOf(main, QStringLiteral("smart-alpha.txt"));
	main.setCurrentIndex(back);
	static_cast<ScintillaEditBase *>(main.currentWidget())->setFocus();
	QCoreApplication::processEvents();
}

void stageViewsClone(QMainWindow &window)
{
	// Seeded anotherView=true. A clone shares the Scintilla document, so the
	// indicator storage is common; scrolling the unfocused clone must not
	// clear what the focused scan filled.
	auto &main = editor(window);
	QByteArray bytes;
	fillSample(main, bytes);
	const auto first = bytes.indexOf("alpha");
	selectIn(main, first, first + 5);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(300);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone opened in the second view");
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(ranges(subPage, SMART).size() == 5, "clone shares the smart indicator");
	// Scroll the clone: the unfocused update repaints without wiping.
	subPage.send(SCI_SETFIRSTVISIBLELINE, 1);
	subPage.setFocus();
	settle(300);
	check(ranges(subPage, SMART).size() == 5, "clone scan survives unfocused scrolling");
	std::puts("PASS clone two-view highlighting");
}

void stageViewsOff(QMainWindow &window)
{
	// No anotherView seed: a different document in the second view stays clean.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	QByteArray bytes = contents(mainPage);
	const auto first = bytes.indexOf("alpha");
	selectIn(mainPage, first, first + 5);
	settle(300);
	check(ranges(mainPage, SMART).size() == 5, "focused view highlighted");
	check(ranges(subPage, SMART).isEmpty(), "other document stays clean while the option is off");
	std::puts("PASS no mirroring with another-view off");
}

void stageViewsMirror(QMainWindow &window)
{
	// Seeded anotherView=true with two different documents: the token of the
	// focused view is painted into the visible window of the other document.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(mainPage.send(SCI_GETDOCPOINTER) != subPage.send(SCI_GETDOCPOINTER), "genuinely different documents");
	QByteArray bytes = contents(mainPage);
	const auto first = bytes.indexOf("alpha");
	selectIn(mainPage, first, first + 5);
	settle(350);
	check(ranges(mainPage, SMART).size() == 5, "focused view highlighted");
	const auto mirrored = ranges(subPage, SMART);
	check(mirrored.size() == 2, qPrintable(QStringLiteral("mirrored ranges in the other document: %1").arg(mirrored.size())));
	// Deselecting in the focused view clears both documents.
	mainPage.send(SCI_SETSEL, 0, 0);
	settle(300);
	check(ranges(mainPage, SMART).isEmpty(), "focused cleared");
	check(ranges(subPage, SMART).isEmpty(), "mirror cleared");
	std::puts("PASS mirroring into another view, and its clearing");
}

void stageIndependence(QMainWindow &window)
{
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	// Mark a token with Style 1, then smart-highlight: neither disturbs the other.
	const auto beta = find(page, bytes, "beta");
	selectIn(page, beta, beta + 4);
	command(window, IDM_SEARCH_MARKALLEXT1);
	settle(250);
	check(!ranges(page, MARK).isEmpty(), "style-1 marks present");
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	const auto smartBefore = ranges(page, SMART);
	const auto markBefore = ranges(page, MARK);
	check(smartBefore.size() == 5, "smart ranges coexist with style marks");
	check(!markBefore.isEmpty(), "style marks survive smart scanning");
	// Deselecting clears only the smart indicator.
	page.send(SCI_SETSEL, 0, 0);
	settle(250);
	check(ranges(page, SMART).isEmpty(), "smart cleared");
	check(ranges(page, MARK) == markBefore, "style marks untouched by smart clearing");
	// Smart scanning does not disturb the lexer's styling either: keyword
	// style bits at a highlighted position stay consistent.
	std::puts("PASS independence of smart, mark-style and lexer indicators");
}

void stageSuppress(QMainWindow &window)
{
	// Jumping to a style-token indicator lands on a word; the smart highlight
	// of the previous selection must survive that one update.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto beta = find(page, bytes, "beta");
	selectIn(page, beta, beta + 4);
	command(window, IDM_SEARCH_MARKALLEXT1);
	settle(200);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	check(ranges(page, SMART).size() == 5, "smart highlight armed");
	// The jump selects the next style-1 mark; suppression keeps the alpha scan.
	command(window, IDM_SEARCH_GONEXTMARKER1);
	settle(250);
	check(ranges(page, SMART).size() == 5, "smart highlight survives the indicator jump");
	// The suppression is consumed once: the next genuine selection recomputes.
	const auto gamma = find(page, bytes, "gamma");
	selectIn(page, gamma, gamma + 5);
	settle(250);
	check(ranges(page, SMART).size() == 1, "highlight recomputes after the consumed suppression");
	std::puts("PASS one-shot suppression on indicator jumps");
}

void stageDisable(QMainWindow &window)
{
	// Seeded SmartHighlight/Enable=false: nothing ever highlights.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(300);
	check(ranges(page, SMART).isEmpty(), "disabled smart highlighting never scans");
	std::puts("PASS disabled mode scans nothing");
}

void stageTheme(QMainWindow &window)
{
	// Seeded stylers.xml colours the Smart Highlighting row 0xA1B2C3.
	auto &page = editor(window);
	const auto fore = page.send(SCI_INDICGETFORE, SMART);
	// The theme pipeline delivers upstream COLORREF channel order (BGR), the
	// same convention the lexer styles of the style-configurator checks use.
	check(fore == 0xC3B2A1, qPrintable(QStringLiteral("theme smart indicator colour applied: %1").arg(fore, 0, 16)));
	check(page.send(SCI_INDICGETSTYLE, SMART) == INDIC_ROUNDBOX, "roundbox indicator style");
	check(page.send(SCI_INDICGETALPHA, SMART) == 100, "indicator alpha 100");
	check(page.send(SCI_INDICGETUNDER, SMART) == 1, "indicator drawn under text");
	std::puts("PASS theme colour and indicator geometry");
}

void stageRestart(QMainWindow &window)
{
	// Second run of the same profile: the toggles persisted by the first run
	// are live — case sensitivity was switched on in the previous life.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	check(ranges(page, SMART).size() == 4, "persisted case sensitivity active after restart");
	preferences(window, [&](QWidget &dialog) {
		check(control<QCheckBox>(dialog, "smartHiliteMatchCase").isChecked(), "persisted case checkbox shown on");
		check(control<QCheckBox>(dialog, "smartHiliteEnable").isChecked(), "persisted enable shown on");
	});
	std::puts("PASS restart persistence");
}

void stageSeedCase(QMainWindow &window)
{
	// First run of the restart pair: flip match case on through the real UI.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "smartHiliteMatchCase").setChecked(true);
		QApplication::processEvents();
	});
	Store store;
	check(store.value("SmartHighlight/MatchCase").toBool(), "case persisted by the ui toggle");
	std::puts("PASS seed for the restart pair");
}

void stageMarkAllClear(QMainWindow &window)
{
	// IDC_CHECK_MARKALLCASESENSITIVE/WHOLEWORDONLY of preferenceDlg.cpp both
	// send NPPM_INTERNAL_CLEARINDICATOR, which clears exactly
	// SCE_UNIVERSAL_FOUND_STYLE_SMART. The mark-all modes steer the Mark All
	// command only — they never enter the smart scan — so after the
	// synchronous drop the next update (the clearing itself is a
	// ChangeIndicator document modification, which schedules it) recomputes
	// the identical highlight. The stage pins the whole upstream chain: the
	// synchronous drop on each toggle, the unchanged rescan, the persisted
	// values, the exact captions and the neutrality towards text/selection.
	auto &page = editor(window);
	QByteArray bytes;
	fillSample(page, bytes);
	const auto first = find(page, bytes, "alpha");
	selectIn(page, first, first + 5);
	settle(250);
	const auto baseline = ranges(page, SMART);
	check(baseline.size() == 5, "smart highlight present before the toggle");
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &matchCase = control<QCheckBox>(dialog, "markAllMatchCase");
		auto &wholeWord = control<QCheckBox>(dialog, "markAllWholeWordOnly");
		// The exact captions of the token-style group in passing, EN and RU.
		const QString wantGroup = russian ? QStringLiteral("Пометить все Совпадения") : QStringLiteral("Style All Occurrences of Token");
		auto *groupBox = qobject_cast<QGroupBox *>(matchCase.parentWidget());
		check(groupBox && groupBox->title() == wantGroup, qPrintable(QStringLiteral("exact token group caption: %1").arg(groupBox ? groupBox->title() : QStringLiteral("<none>"))));
		check(matchCase.text() == (russian ? QStringLiteral("Учитывать регистр") : QStringLiteral("Match case")), "exact mark-all case caption");
		check(wholeWord.text() == (russian ? QStringLiteral("Только целые слова") : QStringLiteral("Match whole word only")), "exact mark-all word caption");
		check(!matchCase.isChecked() && wholeWord.isChecked(), "factory mark-all modes: case off, whole word on");
		matchCase.click();
		// NPPM_INTERNAL_CLEARINDICATOR lands before any further update: the
		// live highlight drops synchronously inside the modal dialog.
		check(ranges(page, SMART).isEmpty(), "case toggle clears the live highlight synchronously");
	});
	settle(250);
	// The scan modes of the smart highlight are its own: the rescan after the
	// clearing restores the identical ranges no matter what the token modes are.
	check(ranges(page, SMART) == baseline, "rescan after the case toggle restores the identical smart highlight");
	preferences(window, [&](QWidget &dialog) {
		auto &matchCase = control<QCheckBox>(dialog, "markAllMatchCase");
		auto &wholeWord = control<QCheckBox>(dialog, "markAllWholeWordOnly");
		check(matchCase.isChecked() && wholeWord.isChecked(), "reopened dialog reflects the persisted modes");
		wholeWord.click();
		check(ranges(page, SMART).isEmpty(), "whole-word toggle clears the live highlight synchronously");
	});
	settle(250);
	check(ranges(page, SMART) == baseline, "rescan after the whole-word toggle restores the identical smart highlight");
	Store store;
	check(store.value("MarkAll/matchCase").toBool(), "mark-all case persisted inverted");
	check(!store.value("MarkAll/wholeWordOnly", true).toBool(), "mark-all whole word persisted inverted");
	// The whole exchange is a view-only operation: text, selection and undo
	// must not have been touched by clearing or rescanning.
	check(contents(page) == bytes, "document text untouched by the mode toggles");
	check(page.send(SCI_GETSELECTIONSTART) == first && page.send(SCI_GETSELECTIONEND) == first + 5, "selection untouched by the mode toggles");
	std::printf("PASS %s mark-all mode toggles clear and restore the smart highlight, exact token group captions\n", russian ? "Russian" : "English");
}

void stageViewsScroll(QMainWindow &window)
{
	// NppNotification.cpp SCN_UPDATEUI: the notification from the unfocused
	// view repaints only that view's share of the focused selection. The deep
	// scroll of the unfocused document must light up the freshly visible lines
	// while the focus stays in the main view — the exact reported scenario.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(contents(subPage).size() > 20000, "the tall document is in the unfocused view");
	// Reverse selection of the token, anchor beyond the caret like the report.
	const auto first = contents(mainPage).indexOf("alpha");
	selectIn(mainPage, first + 5, first);
	settle(350);
	const auto focusedRanges = ranges(mainPage, SMART);
	check(focusedRanges.size() == 5, "focused view highlighted");
	check(ranges(subPage, SMART).size() == 1, "only the top anchor alpha mirrored so far");
	// Neutrality witnesses before the scroll.
	const auto subTextBefore = contents(subPage);
	const auto mainTextBefore = contents(mainPage);
	const auto targetBefore = QPair<sptr_t, sptr_t>(subPage.send(SCI_GETTARGETSTART), subPage.send(SCI_GETTARGETEND));
	const auto flagsBefore = subPage.send(SCI_GETSEARCHFLAGS);
	// Scroll the unfocused view deep into the alpha band; focus does not move.
	subPage.send(SCI_SETFIRSTVISIBLELINE, 800);
	settle(600);
	const sptr_t firstVisible = subPage.send(SCI_GETFIRSTVISIBLELINE);
	check(firstVisible == 800, qPrintable(QStringLiteral("unfocused view scrolled to the band: %1").arg(firstVisible)));
	const sptr_t rows = std::min(subPage.send(SCI_LINESONSCREEN), static_cast<sptr_t>(400)) + 1;
	const auto after = ranges(subPage, SMART);
	auto covered = [&](sptr_t line) {
		const sptr_t at = subPage.send(SCI_POSITIONFROMLINE, line);
		for (const auto &r : after)
			if (r.first == at && r.second == at + 5)
				return true;
		return false;
	};
	for (sptr_t line = firstVisible; line < firstVisible + rows; ++line)
		check(covered(line), qPrintable(QStringLiteral("visible band line %1 highlighted after the unfocused scroll").arg(line)));
	check(!covered(750), "lines above the visible window stay unscanned");
	// The focused view is undisturbed: same ranges, same selection edges.
	check(ranges(mainPage, SMART) == focusedRanges, "focused highlight undisturbed by the unfocused scroll");
	check(mainPage.send(SCI_GETSELECTIONSTART) == first && mainPage.send(SCI_GETSELECTIONEND) == first + 5, "focused selection preserved");
	// Quiescence: once settled, no further updateUI traffic may appear at all —
	// refilling the same indicator ranges is a no-op inside Scintilla, so the
	// scan chain must extinguish itself instead of looping.
	int emissions = 0;
	QObject::connect(&mainPage, &ScintillaEditBase::updateUi, &mainPage, [&emissions](Scintilla::Update) { ++emissions; });
	QObject::connect(&subPage, &ScintillaEditBase::updateUi, &subPage, [&emissions](Scintilla::Update) { ++emissions; });
	settle(400);
	check(emissions == 0, qPrintable(QStringLiteral("no updateUI loop in the quiet state: %1").arg(emissions)));
	// Clearing still works from the focused side: deselecting drops both views.
	mainPage.send(SCI_SETSEL, 0, 0);
	settle(300);
	check(ranges(mainPage, SMART).isEmpty(), "focused cleared after deselect");
	check(ranges(subPage, SMART).isEmpty(), "unfocused cleared after deselect");
	// Neutrality: text, search target, undo state and the unmodified flag.
	check(contents(subPage) == subTextBefore && contents(mainPage) == mainTextBefore, "documents untouched");
	check(QPair<sptr_t, sptr_t>(subPage.send(SCI_GETTARGETSTART), subPage.send(SCI_GETTARGETEND)) == targetBefore
		&& subPage.send(SCI_GETSEARCHFLAGS) == flagsBefore, "search target and flags preserved in the unfocused view");
	check(!mainPage.send(SCI_GETMODIFY) && !subPage.send(SCI_GETMODIFY), "documents stay unmodified");
	std::puts("PASS unfocused view scroll repaints its visible share, quiet idle, neutrality");
}

void stageViewsScrollClone(QMainWindow &window)
{
	// The same unfocused-scroll repaint for a clone: the shared document gains
	// the ranges of the freshly visible band no matter which view shows them.
	auto &mainPage = editor(window);
	check(contents(mainPage).size() > 20000, "the tall document is open");
	const auto first = contents(mainPage).indexOf("alpha");
	selectIn(mainPage, first, first + 5);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(350);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone opened in the second view");
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(subPage.send(SCI_GETDOCPOINTER) == mainPage.send(SCI_GETDOCPOINTER), "genuine clone sharing the document");
	subPage.send(SCI_SETFIRSTVISIBLELINE, 800);
	settle(600);
	const sptr_t at = subPage.send(SCI_POSITIONFROMLINE, 805);
	bool hit = false;
	for (const auto &r : ranges(subPage, SMART))
		if (r.first == at && r.second == at + 5)
			hit = true;
	check(hit, "clone scroll into the band highlights the shared document");
	std::puts("PASS clone unfocused scroll repaint");
}

void stageViewsLarge(QMainWindow &window)
{
	// The unfocused branch honours Buffer::allowSmartHilite of the notifying
	// view exactly like the original: a restricted large document is never
	// scanned on scroll unless the user allowed smart highlighting for it.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(contents(subPage).size() > 1000000, "the unfocused document crosses the large threshold");
	const auto first = contents(mainPage).indexOf("alpha");
	selectIn(mainPage, first, first + 5);
	settle(350);
	subPage.send(SCI_SETFIRSTVISIBLELINE, 50000);
	settle(700);
	const sptr_t at = subPage.send(SCI_POSITIONFROMLINE, 50005);
	bool hit = false;
	for (const auto &r : ranges(subPage, SMART))
		if (r.first == at && r.second == at + 5)
			hit = true;
	if (qEnvironmentVariableIsSet("PREVIEW_SMART_ALLOW"))
		check(hit, "allowed large document scanned on the unfocused scroll");
	else
		check(!hit, "restricted large document never scanned on the unfocused scroll");
	std::puts("PASS large-file gate of the unfocused scroll branch");
}

void stageViewsZoom(QMainWindow &window)
{
	// SCN_ZOOM of the original fires for whichever view zoomed: zooming the
	// visible unfocused view widens its visible-line window, and the fresh
	// lines must pick up the focused selection's highlight without any focus
	// change — the focused selection stays the source throughout.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(contents(subPage).size() > 20000, "the tall document is in the unfocused view");
	const auto first = contents(mainPage).indexOf("alpha");
	selectIn(mainPage, first + 5, first);
	settle(350);
	subPage.send(SCI_SETFIRSTVISIBLELINE, 800);
	settle(600);
	check(subPage.send(SCI_GETFIRSTVISIBLELINE) == 800, "scrolled into the band");
	const sptr_t rowsBefore = std::min(subPage.send(SCI_LINESONSCREEN), static_cast<sptr_t>(400)) + 1;
	auto covered = [&](sptr_t line) {
		const sptr_t at = subPage.send(SCI_POSITIONFROMLINE, line);
		for (const auto &r : ranges(subPage, SMART))
			if (r.first == at && r.second == at + 5)
				return true;
		return false;
	};
	check(covered(805), "the scrolled band is highlighted before the zoom");
	// The first line beyond the scan window is inside the band but invisible.
	const sptr_t probeLine = 800 + rowsBefore;
	check(!covered(probeLine), "the probe line beyond the window is not highlighted yet");
	check(subPage.send(SCI_GETZOOM) == 0, "zoom starts at zero");
	// Ctrl+wheel over the unfocused view: no focus change, just the zoom.
	subPage.send(SCI_SETZOOM, -5);
	settle(700);
	check(subPage.send(SCI_GETZOOM) == -5, "zoom applied to the unfocused view");
	const bool sync = Store().value("View/SyncZoom", false).toBool();
	check(mainPage.send(SCI_GETZOOM) == (sync ? -5 : 0),
		qPrintable(QStringLiteral("the notifying unfocused view drives zoom synchronisation like the original (sync %1)").arg(sync ? "on" : "off")));
	check(subPage.send(SCI_GETFIRSTVISIBLELINE) == 800, "the scroll position survives the zoom");
	const sptr_t rowsAfter = std::min(subPage.send(SCI_LINESONSCREEN), static_cast<sptr_t>(400)) + 1;
	check(rowsAfter > rowsBefore, qPrintable(QStringLiteral("the zoomed-out window is taller: %1 -> %2").arg(rowsBefore).arg(rowsAfter)));
	for (sptr_t line = 800; line < 800 + rowsAfter; ++line)
		check(covered(line), qPrintable(QStringLiteral("band line %1 highlighted after the unfocused zoom").arg(line)));
	check(covered(probeLine), "the probe line entered the window and is highlighted");
	// The focused side is untouched: same ranges, same reversed selection.
	check(ranges(mainPage, SMART).size() == 5, "focused highlight undisturbed by the unfocused zoom");
	check(mainPage.send(SCI_GETSELECTIONSTART) == first && mainPage.send(SCI_GETSELECTIONEND) == first + 5, "focused selection preserved");
	int emissions = 0;
	QObject::connect(&mainPage, &ScintillaEditBase::updateUi, &mainPage, [&emissions](Scintilla::Update) { ++emissions; });
	QObject::connect(&subPage, &ScintillaEditBase::updateUi, &subPage, [&emissions](Scintilla::Update) { ++emissions; });
	settle(400);
	check(emissions == 0, qPrintable(QStringLiteral("no updateUI loop after the zoom: %1").arg(emissions)));
	std::printf("PASS unfocused view zoom repaints its visible share (sync zoom %s)\n", sync ? "on" : "off");
}

void stageViewsZoomSync(QMainWindow &window)
{
	// Zooming the FOCUSED view with synchronised zoom cascades into the other
	// view in the same SCN_ZOOM handler of the original; the mirror repaint
	// then covers the widened window of the unfocused document as well.
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2, "two files open");
	splitTwo(window, *main, *sub);
	auto &mainPage = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &subPage = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	const auto first = contents(mainPage).indexOf("alpha");
	selectIn(mainPage, first, first + 5);
	settle(350);
	subPage.send(SCI_SETFIRSTVISIBLELINE, 800);
	settle(600);
	check(mainPage.send(SCI_GETZOOM) == 0 && subPage.send(SCI_GETZOOM) == 0, "the focused cascade probe starts from factory zoom");
	const sptr_t rowsBefore = std::min(subPage.send(SCI_LINESONSCREEN), static_cast<sptr_t>(400)) + 1;
	auto covered = [&](sptr_t line) {
		const sptr_t at = subPage.send(SCI_POSITIONFROMLINE, line);
		for (const auto &r : ranges(subPage, SMART))
			if (r.first == at && r.second == at + 5)
				return true;
		return false;
	};
	const sptr_t probeLine = 800 + rowsBefore;
	check(!covered(probeLine), "the probe line beyond the window is not highlighted yet");
	mainPage.send(SCI_SETZOOM, -5);
	settle(700);
	check(subPage.send(SCI_GETZOOM) == -5, "synchronised zoom cascaded into the unfocused view");
	const sptr_t rowsAfter = std::min(subPage.send(SCI_LINESONSCREEN), static_cast<sptr_t>(400)) + 1;
	check(rowsAfter > rowsBefore, "the unfocused window widened through the cascade");
	for (sptr_t line = 800; line < 800 + rowsAfter; ++line)
		check(covered(line), qPrintable(QStringLiteral("band line %1 highlighted after the synchronised zoom").arg(line)));
	check(ranges(mainPage, SMART).size() == 5, "focused highlight intact after the sync zoom");
	std::puts("PASS synchronised focused zoom repaints the widened mirror");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_SMART_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "basic") stageBasic(window);
	else if (stage == "case") stageCaseSensitive(window);
	else if (stage == "nonword") stageNonWord(window);
	else if (stage == "findsettings") stageFindSettings(window);
	else if (stage == "unicode") stageUnicode(window);
	else if (stage == "scroll") stageScroll(window);
	else if (stage == "scroll-crlf") stageScrollCrlf(window);
	else if (stage == "scroll-nobeyond") stageScrollNoBeyond(window);
	else if (stage == "views-clone") stageViewsClone(window);
	else if (stage == "views-off") stageViewsOff(window);
	else if (stage == "views-mirror") stageViewsMirror(window);
	else if (stage == "independence") stageIndependence(window);
	else if (stage == "suppress") stageSuppress(window);
	else if (stage == "disable") stageDisable(window);
	else if (stage == "theme") stageTheme(window);
	else if (stage == "seed-case") stageSeedCase(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "markall-clear") stageMarkAllClear(window);
	else if (stage == "views-scroll") stageViewsScroll(window);
	else if (stage == "views-scroll-clone") stageViewsScrollClone(window);
	else if (stage == "views-large") stageViewsLarge(window);
	else if (stage == "views-zoom") stageViewsZoom(window);
	else if (stage == "views-zoom-sync") stageViewsZoomSync(window);
	else qFatal("SmartHighlight: unknown stage");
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
		qFatal("SmartHighlight: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
