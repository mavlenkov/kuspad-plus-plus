// Live checks of Preferences > Highlighting > Highlight Matching Tags: exact
// EN/RU captions, factory defaults, gating and persistence, and the real
// tag-matching highlight in Scintilla — positions, pairing directions,
// nesting, self-closing tags, attributes, html/xml case rules, php/asp zones,
// Unicode, independence and neutrality.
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
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
constexpr int TAGMATCH = SCE_UNIVERSAL_TAGMATCH;
constexpr int TAGATTR = SCE_UNIVERSAL_TAGATTR;

void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("TagMatch: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("TagMatch: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	check(item.isEnabled(), "menu command enabled");
	item.trigger();
	QApplication::processEvents();
}

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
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

void caret(ScintillaEditBase &page, sptr_t pos)
{
	page.send(SCI_SETSEL, pos, pos);
	settle(220);
}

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

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &group = control<QGroupBox>(dialog, "tagMatchGroup");
		check(group.title() == (russian ? QStringLiteral("Подсветка Парных Тегов") : QStringLiteral("Highlight Matching Tags")), "exact group caption 6329");
		auto &enable = control<QCheckBox>(dialog, "tagMatchEnable");
		auto &attrs = control<QCheckBox>(dialog, "tagMatchAttributes");
		auto &nonHtml = control<QCheckBox>(dialog, "tagMatchNonHtmlZone");
		check(enable.text() == (russian ? QStringLiteral("Разрешить") : QStringLiteral("Enable")), "exact enable caption 6327");
		check(attrs.text() == (russian ? QStringLiteral("Подсветка атрибутов тега") : QStringLiteral("Highlight tag attributes")), "exact attrs caption 6328");
		check(nonHtml.text() == (russian ? QStringLiteral("Подсветка comment/php/asp зон") : QStringLiteral("Highlight comment/php/asp zone")), "exact nonhtml caption 6330");
		// Factory values of NppGUI.
		check(enable.isChecked(), "factory enable on");
		check(attrs.isChecked(), "factory attributes on");
		check(!nonHtml.isChecked(), "factory non-html zone off");
		check(attrs.isEnabled() && nonHtml.isEnabled(), "children enabled at factory");
		// Ordering inside the page: smart highlighting, then tags, then token styles.
		auto *smart = dialog.findChild<QGroupBox *>("smartHighlightingGroup");
		check(smart, "smart group present on the same page");
		bool order = false;
		for (auto *other : dialog.findChildren<QGroupBox *>())
			if (other->title() == (russian ? QStringLiteral("Пометить все Совпадения") : QStringLiteral("Style All Occurrences of Token")))
				order = smart->mapTo(&dialog, QPoint()).y() < group.mapTo(&dialog, QPoint()).y()
					&& group.mapTo(&dialog, QPoint()).y() < other->mapTo(&dialog, QPoint()).y();
		check(order, "tag group between smart highlighting and token styles");
		// Gating.
		enable.setChecked(false);
		QApplication::processEvents();
		check(!attrs.isEnabled() && !nonHtml.isEnabled(), "children disabled while enable is off");
		enable.setChecked(true);
		QApplication::processEvents();
		check(attrs.isEnabled() && nonHtml.isEnabled(), "children re-enabled");
		// The dead-in-upstream zone checkbox still persists its state.
		nonHtml.setChecked(true);
		QApplication::processEvents();
	});
	Store store;
	check(store.value("TagMatch/Enable", true).toBool(), "enable effective true");
	check(store.value("TagMatch/Attributes", true).toBool(), "attributes effective true");
	check(store.value("TagMatch/NonHtmlZone", false).toBool(), "non-html zone persisted true after toggle");
	std::puts("PASS tag matching page composition, captions, defaults, gating and persistence");
}

// <html><body>text</body></html> positions are stable and byte-exact.
void stageBasic(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<html><body>text</body></html>\n";
	resetEditor(page, bytes);
	const auto openAt = bytes.indexOf("<body>");
	const auto closeAt = bytes.indexOf("</body>");
	// Caret inside the open tag name.
	caret(page, openAt + 3);
	auto got = ranges(page, TAGMATCH);
	// Open tag: "<body" plus the closing ">"; close tag: the whole "</body>".
	// The "<body" and ">" fills are contiguous, so the indicator reports one
	// merged open-tag range — exactly as the original renders it.
	QList<QPair<sptr_t, sptr_t>> want{{openAt, openAt + 6}, {closeAt, closeAt + 7}};
	std::sort(got.begin(), got.end());
	std::sort(want.begin(), want.end());
	check(got == want, qPrintable(QStringLiteral("exact tag ranges from the open tag: got %1").arg(got.size())));
	check(contents(page) == bytes, "bytes unchanged");
	check(!page.send(SCI_GETMODIFY), "document not modified");
	// Caret inside the close tag finds the same pair.
	caret(page, closeAt + 4);
	got = ranges(page, TAGMATCH);
	std::sort(got.begin(), got.end());
	check(got == want, "same pair reached from the close tag");
	// Caret in the text body: nothing.
	caret(page, openAt + 8);
	check(ranges(page, TAGMATCH).isEmpty(), "no highlight outside tags");
	// Caret inside the outer html tag.
	const auto htmlAt = bytes.indexOf("<html>");
	const auto htmlCloseAt = bytes.indexOf("</html>");
	caret(page, htmlAt + 2);
	got = ranges(page, TAGMATCH);
	QList<QPair<sptr_t, sptr_t>> wantHtml{{htmlAt, htmlAt + 6}, {htmlCloseAt, htmlCloseAt + 7}};
	std::sort(got.begin(), got.end());
	std::sort(wantHtml.begin(), wantHtml.end());
	check(got == wantHtml, "outer tag pair exact");
	// Undo and target neutrality.
	page.send(SCI_SETTARGETRANGE, 2, 9);
	const auto ts = page.send(SCI_GETTARGETSTART), te = page.send(SCI_GETTARGETEND);
	caret(page, openAt + 3);
	check(page.send(SCI_GETTARGETSTART) == ts && page.send(SCI_GETTARGETEND) == te, "search target preserved");
	check(page.send(SCI_CANUNDO) == 0, "no undo records created");
	std::puts("PASS exact ranges in both directions, positions and neutrality");
}

void stageNested(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div><div>x</div></div>\n";
	resetEditor(page, bytes);
	// Caret in the INNER open tag pairs with the inner close.
	caret(page, 7 + 2);
	auto got = ranges(page, TAGMATCH);
	const auto innerOpen = bytes.indexOf("<div>", 1);
	const auto innerClose = bytes.indexOf("</div>");
	QList<QPair<sptr_t, sptr_t>> wantInner{{innerOpen, innerOpen + 5}, {innerClose, innerClose + 6}};
	std::sort(got.begin(), got.end());
	std::sort(wantInner.begin(), wantInner.end());
	check(got == wantInner, "nested same-name tags pair correctly inward");
	// Caret in the OUTER close tag pairs with the outer open.
	const auto outerClose = bytes.indexOf("</div>", innerClose + 1);
	caret(page, outerClose + 3);
	got = ranges(page, TAGMATCH);
	QList<QPair<sptr_t, sptr_t>> wantOuter{{0, 5}, {outerClose, outerClose + 6}};
	std::sort(got.begin(), got.end());
	std::sort(wantOuter.begin(), wantOuter.end());
	check(got == wantOuter, "nested same-name tags pair correctly outward");
	std::puts("PASS nested same-name tags in both directions");
}

void stageSelfClosing(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div><br/><img src=\"x.png\"/></div>\n";
	resetEditor(page, bytes);
	const auto brAt = bytes.indexOf("<br/>");
	caret(page, brAt + 2);
	auto got = ranges(page, TAGMATCH);
	// Self-closing: "<br" plus the tail "/>" of length 2, no close tag.
	QList<QPair<sptr_t, sptr_t>> want{{brAt, brAt + 5}};
	std::sort(got.begin(), got.end());
	std::sort(want.begin(), want.end());
	check(got == want, "self-closing tag highlights itself with the two-character tail");
	std::puts("PASS self-closing tags");
}

void stageAttributes(QMainWindow &window)
{
	auto &page = editor(window);
	// The attribute value carries a quoted '>' that must not end the tag scan.
	const QByteArray bytes = "<div class=\"a>b\" id='x y'>t</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	const auto tags = ranges(page, TAGMATCH);
	check(tags.size() == 3, "quoted angle bracket inside an attribute does not break the scan");
	const auto attrs = ranges(page, TAGATTR);
	check(attrs.size() == 2, qPrintable(QStringLiteral("two attribute ranges: %1").arg(attrs.size())));
	// Attribute ranges cover key="value" and key='value' completely.
	const auto classAt = bytes.indexOf("class");
	const auto idAt = bytes.indexOf("id=");
	bool classOk = false, idOk = false;
	for (const auto &range : attrs)
	{
		const QByteArray text = contents(page).mid(range.first, range.second - range.first);
		if (range.first == classAt && text == "class=\"a>b\"")
			classOk = true;
		if (range.first == idAt && text == "id='x y'")
			idOk = true;
	}
	check(classOk, "double-quoted attribute range byte-exact");
	check(idOk, "single-quoted attribute range byte-exact");
	std::puts("PASS attribute ranges and quoted angle brackets");
}

void stageAttrsOff(QMainWindow &window)
{
	// Seeded TagMatch/Attributes=false: tags only, no attribute ranges.
	auto &page = editor(window);
	const QByteArray bytes = "<div class=\"c\">t</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 3, "tag ranges present");
	check(ranges(page, TAGATTR).isEmpty(), "no attribute ranges with the option off");
	std::puts("PASS attributes option off");
}

void stageCaseHtml(QMainWindow &window)
{
	// .html compares case-insensitively.
	auto &page = editor(window);
	const QByteArray bytes = "<DIV>x</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 2, "mixed-case pair matches in html");
	std::puts("PASS html case-insensitive pairing");
}

void stageCaseXml(QMainWindow &window)
{
	// .xml compares case-sensitively: <DIV> never pairs </div>.
	auto &page = editor(window);
	const QByteArray bytes = "<DIV>x</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).isEmpty(), "mixed-case pair rejected in xml");
	const QByteArray good = "<DIV>x</DIV>\n";
	resetEditor(page, good);
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 2, "exact-case pair matches in xml");
	std::puts("PASS xml case-sensitive pairing");
}

void stagePhp(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div><?php echo \"str\"; ?></div>\n";
	resetEditor(page, bytes);
	// Caret inside the php zone: no tag matching at all.
	const auto phpAt = bytes.indexOf("echo");
	caret(page, phpAt + 2);
	check(ranges(page, TAGMATCH).isEmpty(), "no matching inside the php code zone");
	// Caret in the real open tag still pairs.
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 2, "markup outside the php zone pairs");
	std::puts("PASS php zone exclusion");
}

void stageErrors(QMainWindow &window)
{
	auto &page = editor(window);
	// No close tag anywhere: nothing highlights.
	resetEditor(page, "<div><span>text\n");
	caret(page, 7 + 2);
	check(ranges(page, TAGMATCH).isEmpty(), "unclosed pair yields nothing");
	// Mismatched names never pair.
	resetEditor(page, "<div>x</span>\n");
	caret(page, 2);
	check(ranges(page, TAGMATCH).isEmpty(), "mismatched names never pair");
	// A tag-like string inside an attribute does not confuse the backward scan.
	const QByteArray tricky = "<div data=\"<span>\">x</div>\n";
	resetEditor(page, tricky);
	caret(page, tricky.indexOf("</div>") + 3);
	check(ranges(page, TAGMATCH).size() == 3, "tag-like attribute content is skipped");
	std::puts("PASS erroneous and unclosed structures");
}

void stageUnicode(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = QString::fromUtf8("<div>текст<h нп=\"ю\">ж</h></div>\n").toUtf8();
	resetEditor(page, bytes);
	const auto hAt = bytes.indexOf("<h ");
	caret(page, hAt + 2);
	auto got = ranges(page, TAGMATCH);
	const auto hClose = bytes.indexOf("</h>");
	check(got.size() == 3, "unicode content pairs byte-exactly");
	bool closeFound = false;
	for (const auto &range : got)
		if (range.first == hClose && range.second == hClose + 4)
			closeFound = true;
	check(closeFound, "close tag range byte-exact with multibyte content before it");
	std::puts("PASS unicode documents and byte-exact ranges");
}

void stageDisable(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div>x</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).isEmpty(), "disabled tag matching never scans");
	std::puts("PASS disabled mode scans nothing");
}

void stageNonMarkup(QMainWindow &window)
{
	// A plain-text document never matches even with perfect tag structure.
	auto &page = editor(window);
	const QByteArray bytes = "<div>x</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).isEmpty(), "plain text never matches");
	std::puts("PASS non-markup languages excluded");
}

void stageIndependence(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div>alpha alpha</div>\n";
	resetEditor(page, bytes);
	// Arm both the tag highlight and the smart highlight.
	const auto alphaAt = bytes.indexOf("alpha");
	page.send(SCI_SETSEL, alphaAt, alphaAt + 5);
	settle(250);
	const auto smart = ranges(page, SCE_UNIVERSAL_FOUND_STYLE_SMART);
	const auto tagsBefore = ranges(page, TAGMATCH);
	check(!smart.isEmpty(), "smart highlight armed alongside");
	check(tagsBefore.isEmpty(), "no tag ranges while selecting in the text body");
	// Moving into a tag clears smart and arms tags, bytes never change.
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 2, "tag highlight armed");
	check(contents(page) == bytes, "bytes unchanged throughout");
	check(!page.send(SCI_GETMODIFY), "document unmodified");
	// Style-1 marks survive tag scanning.
	const auto beta = bytes.indexOf("alpha");
	page.send(SCI_SETSEL, beta, beta + 5);
	command(window, IDM_SEARCH_MARKALLEXT1);
	settle(200);
	const auto marks = ranges(page, SCE_UNIVERSAL_FOUND_STYLE_EXT1);
	check(!marks.isEmpty(), "style marks present");
	caret(page, 2);
	check(ranges(page, SCE_UNIVERSAL_FOUND_STYLE_EXT1) == marks, "style marks untouched by tag scanning");
	std::puts("PASS independence of tag, smart, mark indicators and document state");
}

void stageTheme(QMainWindow &window)
{
	// Seeded stylers.xml colours: Tags match 0x112233, Tags attribute 0x445566.
	auto &page = editor(window);
	// BGR channel order of the upstream COLORREF pipeline.
	check(page.send(SCI_INDICGETFORE, TAGMATCH) == 0x332211, qPrintable(QStringLiteral("tag match colour: %1").arg(page.send(SCI_INDICGETFORE, TAGMATCH), 0, 16)));
	check(page.send(SCI_INDICGETFORE, TAGATTR) == 0x665544, "tag attribute colour");
	check(page.send(SCI_INDICGETSTYLE, TAGMATCH) == INDIC_ROUNDBOX && page.send(SCI_INDICGETSTYLE, TAGATTR) == INDIC_ROUNDBOX, "roundbox geometry");
	check(page.send(SCI_INDICGETALPHA, TAGMATCH) == 100 && page.send(SCI_INDICGETUNDER, TAGMATCH) == 1, "alpha and under");
	std::puts("PASS theme colours and indicator geometry");
}

void stageSeedAttrs(QMainWindow &window)
{
	// First run of the restart pair: switch attributes off through the real UI.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "tagMatchAttributes").setChecked(false);
		QApplication::processEvents();
	});
	Store store;
	check(!store.value("TagMatch/Attributes").toBool(), "attributes persisted off by the ui toggle");
	std::puts("PASS seed for the restart pair");
}

void stageRestart(QMainWindow &window)
{
	auto &page = editor(window);
	const QByteArray bytes = "<div class=\"c\">t</div>\n";
	resetEditor(page, bytes);
	caret(page, 2);
	check(ranges(page, TAGMATCH).size() == 3, "tags still match after restart");
	check(ranges(page, TAGATTR).isEmpty(), "persisted attributes-off active after restart");
	preferences(window, [&](QWidget &dialog) {
		check(!control<QCheckBox>(dialog, "tagMatchAttributes").isChecked(), "persisted checkbox state shown");
		check(control<QCheckBox>(dialog, "tagMatchEnable").isChecked(), "enable persisted on");
	});
	std::puts("PASS restart persistence");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_TAGMATCH_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "basic") stageBasic(window);
	else if (stage == "nested") stageNested(window);
	else if (stage == "selfclosing") stageSelfClosing(window);
	else if (stage == "attributes") stageAttributes(window);
	else if (stage == "attrs-off") stageAttrsOff(window);
	else if (stage == "case-html") stageCaseHtml(window);
	else if (stage == "case-xml") stageCaseXml(window);
	else if (stage == "php") stagePhp(window);
	else if (stage == "errors") stageErrors(window);
	else if (stage == "unicode") stageUnicode(window);
	else if (stage == "disable") stageDisable(window);
	else if (stage == "nonmarkup") stageNonMarkup(window);
	else if (stage == "independence") stageIndependence(window);
	else if (stage == "theme") stageTheme(window);
	else if (stage == "seed-attrs") stageSeedAttrs(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("TagMatch: unknown stage");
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
		qFatal("TagMatch: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
