// Live checks of the Searching preference page and the behaviour behind it:
// fill-find-field gates and thresholds, in-selection auto-checking, the
// monospaced find field and the one-entry-per-found-line result merging.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "findall-error.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QFile>
#include <QDir>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QTreeView>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <algorithm>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Searching: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("Searching: missing menu command %d", id);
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

void settle(int ms = 120)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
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
	QApplication::processEvents();
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Поиск") : QStringLiteral("Searching");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Searching category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

QDialog &findDialog(QMainWindow &window)
{
	auto *dialog = window.findChild<QDialog *>("findDialog");
	check(dialog && dialog->isVisible(), "find dialog visible");
	return *dialog;
}

void openFind(QMainWindow &window)
{
	command(window, IDM_SEARCH_FIND);
	settle();
}

void closeFind(QMainWindow &window)
{
	auto *dialog = window.findChild<QDialog *>("findDialog");
	if (dialog && dialog->isVisible())
	{
		dialog->close();
		settle();
	}
}

QString findWhat(QDialog &dialog)
{
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	check(find, "findWhat combo present");
	return find->currentText();
}

void selectIn(ScintillaEditBase &page, sptr_t anchor, sptr_t caret)
{
	page.send(SCI_SETSEL, anchor, caret);
	QApplication::processEvents();
}

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		// Exact captions of english.xml/russian.xml for every control of the
		// rc template; 6904/6905 are commented out upstream and absent here.
		const QString groupTitle = russian ? QStringLiteral("При вызове Окна Поиска") : QStringLiteral("When Find Dialog is Invoked");
		bool groupFound = false;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			if (box->title() == groupTitle)
				groupFound = true;
		check(groupFound, "exact invoked group caption");
		auto &inSelEdit = control<QLineEdit>(dialog, "inSelectionThresholdEdit");
		auto &fillEdit = control<QLineEdit>(dialog, "fillFindWhatThresholdEdit");
		auto &fillFind = control<QCheckBox>(dialog, "fillFindFieldWithSelected");
		auto &selectCaret = control<QCheckBox>(dialog, "fillFindFieldSelectCaret");
		auto &mono = control<QCheckBox>(dialog, "monospacedFontFindDlg");
		auto &alwaysVisible = control<QCheckBox>(dialog, "findDlgAlwaysVisible");
		auto &oneEntry = control<QCheckBox>(dialog, "showOnlyOneEntryPerFoundLine");
		auto &fillDir = control<QCheckBox>(dialog, "fillDirFieldFromActiveDoc");
		auto &inSelQuestion = control<QLabel>(dialog, "inSelectionThresholdQuestion");
		auto &fillQuestion = control<QLabel>(dialog, "fillFindWhatThresholdQuestion");
		// Factory values of NppGUI.
		check(inSelEdit.text() == QStringLiteral("1024"), "factory in-selection threshold 1024");
		check(fillEdit.text() == QStringLiteral("1024"), "factory fill-find-what threshold 1024");
		check(fillFind.isChecked(), "factory fill find field on");
		check(selectCaret.isChecked() && selectCaret.isEnabled(), "factory select word under caret on");
		check(fillEdit.isEnabled() && fillQuestion.isEnabled(), "fill row enabled at factory");
		check(!mono.isChecked(), "factory monospaced font off");
		check(!alwaysVisible.isChecked(), "factory find dialog auto-close");
		check(oneEntry.isChecked(), "factory one entry per found line on");
		check(!fillDir.isChecked(), "factory fill directory off");
		check(control<QCheckBox>(dialog, "showOnlyOneEntryPerFoundLine").text() == (russian
			? QStringLiteral("Результаты поиска: все совпадения в строке отображать одной записью если это возможно")
			: QStringLiteral("Search Result window: show only one entry per found line if possible")), "exact one-entry caption");
		check(mono.text() == (russian
			? QStringLiteral("Моноширинный шрифт в окне поиска (необходим перезапуск Кусьпад++)")
			: QStringLiteral("Use monospaced font in Find dialog (Need to restart Кусьпад++)")), "exact monospaced caption");
		// The (?) tooltips carry the substituted maximums of the original.
		check(inSelQuestion.toolTip().contains(QStringLiteral("1024")), "in-selection tooltip carries the maximum");
		check(fillQuestion.toolTip().contains(QStringLiteral("16383")), "fill-find-what tooltip carries FINDREPLACE_MAXLENGTH - 1");
		// The absent commented-out controls of the original.
		for (auto *box : dialog.findChildren<QCheckBox *>())
		{
			check(!box->text().contains(QStringLiteral("6904")), "no confirm-replace checkbox of the commented rc id");
			check(box->text() != QStringLiteral("Замена: не переходить к следующему совпадению, только при повторном нажатии"), "no replace-stop checkbox of the commented rc id");
		}

		// The EN_CHANGE clamps of the original, driven through real typing.
		inSelEdit.clear();
		QApplication::processEvents();
		check(inSelEdit.text() == QStringLiteral("1024"), "emptied in-selection field restores the default at once");
		inSelEdit.setText(QStringLiteral("9999"));
		QApplication::processEvents();
		check(inSelEdit.text() == QStringLiteral("1024"), "in-selection value above 1024 clamps down");
		inSelEdit.setText(QStringLiteral("7"));
		QApplication::processEvents();
		check(inSelEdit.text() == QStringLiteral("7"), "small in-selection value accepted");
		Store ini;
		check(ini.value(QStringLiteral("Search/inSelectionAutocheckThreshold")).toInt() == 7, "in-selection threshold persisted");
		inSelEdit.setText(QStringLiteral("0"));
		QApplication::processEvents();
		ini.sync();
		check(ini.value(QStringLiteral("Search/inSelectionAutocheckThreshold")).toInt() == 0, "zero in-selection disables and persists");

		fillEdit.clear();
		QApplication::processEvents();
		check(fillEdit.text() == QStringLiteral("1024"), "emptied fill field restores the default at once");
		fillEdit.setText(QStringLiteral("99999"));
		QApplication::processEvents();
		check(fillEdit.text() == QStringLiteral("16383"), "fill value at/above FINDREPLACE_MAXLENGTH clamps to 16383");
		fillEdit.setText(QStringLiteral("0"));
		QApplication::processEvents();
		check(fillEdit.text() == QStringLiteral("1"), "zero fill value clamps to 1");
		fillEdit.setText(QStringLiteral("3"));
		QApplication::processEvents();
		ini.sync();
		check(ini.value(QStringLiteral("Search/fillFindWhatThreshold")).toInt() == 3, "fill-find-what threshold persisted");

		// The gating of Fill Find Field with Selected Text: unchecking
		// disables the dependent row and clears the word-under-caret checkbox;
		// re-enabling does not bring it back, exactly like the original.
		fillFind.click();
		QApplication::processEvents();
		check(!fillEdit.isEnabled() && !fillQuestion.isEnabled() && !selectCaret.isEnabled(), "disabled fill row");
		check(!selectCaret.isChecked(), "word under caret cleared with the master checkbox");
		ini.sync();
		check(!ini.value(QStringLiteral("Search/fillFindFieldSelectCaret")).toBool(), "cleared word-under-caret persisted");
		fillFind.click();
		QApplication::processEvents();
		check(fillEdit.isEnabled() && selectCaret.isEnabled(), "re-enabled fill row");
		check(!selectCaret.isChecked(), "word under caret stays cleared after re-enabling");
		selectCaret.click();
		QApplication::processEvents();
		ini.sync();
		check(ini.value(QStringLiteral("Search/fillFindFieldSelectCaret")).toBool(), "word-under-caret re-persisted");

		// The remaining checkboxes persist immediately.
		mono.click();
		alwaysVisible.click();
		fillDir.click();
		oneEntry.click();
		QApplication::processEvents();
		ini.sync();
		check(ini.value(QStringLiteral("Search/monospacedFontFindDlg")).toBool(), "monospaced persisted");
		check(ini.value(QStringLiteral("Search/findDlgAlwaysVisible")).toBool(), "always-visible persisted");
		check(ini.value(QStringLiteral("Search/fillDirFieldFromActiveDoc")).toBool(), "fill-dir persisted");
		check(!ini.value(QStringLiteral("Search/finderShowOnlyOneEntryPerFoundLine"), true).toBool(), "one-entry persisted off");
		// Restore factory-ish state for the next stages of this profile.
		mono.click();
		alwaysVisible.click();
		fillDir.click();
		oneEntry.click();
		inSelEdit.setText(QStringLiteral("1024"));
		fillEdit.setText(QStringLiteral("1024"));
		QApplication::processEvents();
	});
	std::puts("PASS searching page composition, exact labels, clamps, gating and persistence");
}

void stageFill(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: threshold 3 characters, word-under-caret on (factory).
	resetEditor(page, "abcdef");
	selectIn(page, 0, 3); // exactly the threshold: fills
	openFind(window);
	check(findWhat(findDialog(window)) == QStringLiteral("abc"), "selection of exactly the threshold fills the field");
	closeFind(window);

	selectIn(page, 0, 4); // one beyond: no fill, field keeps the previous text
	openFind(window);
	check(findWhat(findDialog(window)) == QStringLiteral("abc"), "selection beyond the threshold leaves the field");
	closeFind(window);

	// Multi-byte characters count as characters, not bytes: three cyrillic
	// letters are 6 UTF-8 bytes but exactly the 3-character threshold.
	resetEditor(page, QByteArray("абвгд"));
	selectIn(page, 0, 6);
	openFind(window);
	check(findWhat(findDialog(window)) == QString::fromUtf8("абв"), "cyrillic selection counts characters");
	closeFind(window);

	// An emoji is one character of the threshold even when it is a surrogate
	// pair of UTF-16 or 4 bytes of UTF-8.
	resetEditor(page, QByteArray("\xF0\x9F\x98\x80\xF0\x9F\x98\x80\xF0\x9F\x98\x80" "x"));
	selectIn(page, 0, 12); // three emoji = 12 bytes = 3 characters
	openFind(window);
	check(findWhat(findDialog(window)) == QString::fromUtf8("\xF0\x9F\x98\x80\xF0\x9F\x98\x80\xF0\x9F\x98\x80"), "emoji count as single characters");
	closeFind(window);

	// Nothing selected: the word under the caret expands into the field and
	// becomes the editor selection, like expandWordSelection of the original.
	resetEditor(page, "one two three");
	const sptr_t inside = 5; // inside "two"
	page.send(SCI_SETSEL, inside, inside);
	QApplication::processEvents();
	openFind(window);
	check(findWhat(findDialog(window)) == QStringLiteral("two"), "word under caret fills the field");
	check(page.send(SCI_GETSELECTIONEND) - page.send(SCI_GETSELECTIONSTART) == 3, "word expansion selects in the editor");
	closeFind(window);
	std::puts("PASS fill thresholds, multibyte counting and word-under-caret");
}

void stageFillGates(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: fillFindFieldSelectCaret=false — nothing selected means
	// no fill at all, and the field keeps its previous content and history.
	resetEditor(page, "alpha beta");
	page.send(SCI_SETSEL, 7, 7); // caret inside "beta", no selection
	QApplication::processEvents();
	openFind(window);
	check(findWhat(findDialog(window)) != QStringLiteral("beta"), "no word expansion with select-caret off");
	const QString kept = findWhat(findDialog(window));
	// A real selection still fills.
	selectIn(page, 0, 5);
	openFind(window);
	check(findWhat(findDialog(window)) == QStringLiteral("alpha"), "selection still fills with select-caret off");
	closeFind(window);

	// Reopening the dialog from a different selection refills the field.
	resetEditor(page, "gamma delta");
	selectIn(page, 6, 11);
	openFind(window);
	check(findWhat(findDialog(window)) == QStringLiteral("delta"), "reopening refills from the current selection");
	closeFind(window);
	std::printf("FACT kept-before='%s'\n", kept.toUtf8().constData());
	std::puts("PASS select-caret gate and reopening refill");
}

void stageFillDisabled(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: fillFindFieldWithSelected=false — the field never
	// autofills, selection or not; a stored history entry stays in place.
	resetEditor(page, "zeta eta");
	selectIn(page, 0, 4);
	openFind(window);
	auto *find = findDialog(window).findChild<QComboBox *>("findWhat");
	check(find->currentText() != QStringLiteral("zeta"), "no autofill while the master checkbox is off");
	closeFind(window);
	std::puts("PASS master fill checkbox disables autofill");
}

void stageInSelection(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: in-selection threshold 3.
	resetEditor(page, "0123456789");
	selectIn(page, 0, 3); // exactly the threshold: auto-checked
	openFind(window);
	auto &dialog = findDialog(window);
	auto *inSel = dialog.findChild<QCheckBox *>("inSelection");
	check(inSel && inSel->isEnabled() && inSel->isChecked(), "selection of exactly the threshold auto-checks");
	closeFind(window);

	selectIn(page, 0, 2); // below the threshold: not checked
	openFind(window);
	check(!inSel->isChecked(), "selection below the threshold does not check");
	closeFind(window);

	selectIn(page, 0, 4); // above: checked
	openFind(window);
	check(inSel->isChecked(), "selection above the threshold auto-checks");
	closeFind(window);

	// Unicode: three cyrillic letters are three characters of the threshold.
	resetEditor(page, QByteArray("абвгд"));
	selectIn(page, 0, 6);
	openFind(window);
	check(inSel->isChecked(), "multibyte selection counts characters for the threshold");
	closeFind(window);
	std::puts("PASS in-selection auto-checking boundaries");
}

void stageInSelectionZero(QMainWindow &window)
{
	auto &page = editor(window);
	// Seeded profile: threshold 0 disables the auto-checking entirely.
	resetEditor(page, "0123456789");
	selectIn(page, 0, 9);
	openFind(window);
	auto &dialog = findDialog(window);
	auto *inSel = dialog.findChild<QCheckBox *>("inSelection");
	check(inSel && !inSel->isChecked(), "zero threshold never auto-checks");
	closeFind(window);
	std::puts("PASS zero in-selection threshold disables auto-checking");
}

void stageMono(QMainWindow &window)
{
	// Seeded profile: monospacedFontFindDlg on.
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	check(find, "find combo present");
	const QFont font = find->lineEdit() ? find->lineEdit()->font() : find->font();
	std::printf("FACT font='%s'\n", font.family().toUtf8().constData());
	check(font.family().contains(QStringLiteral("Courier")), "monospaced font applied to the find field");
	// The replacement field keeps the dialog font like the original, which
	// only re-fonts the Find what combo.
	auto *replace = dialog.findChild<QComboBox *>("replaceWith");
	check(replace && !replace->font().family().contains(QStringLiteral("Courier")), "replacement field keeps the dialog font");
	closeFind(window);
	std::puts("PASS monospaced find field font");
}

void stageResults(QMainWindow &window, bool oneEntry)
{
	auto &page = editor(window);
	resetEditor(page, "xa ya za\nomega\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	find->setEditText(QStringLiteral("a"));
	QApplication::processEvents();
	auto *all = dialog.findChild<QPushButton *>("findAllCurrent");
	check(all && all->isEnabled(), "find all in current document enabled");
	all->click();
	settle(400);
	closeFind(window);

	auto *dock = window.findChild<QWidget *>("searchResults");
	check(dock && dock->isVisible(), "results dock visible");
	auto *tree = dock->findChild<QTreeView *>();
	check(tree, "results tree present");
	const auto model = tree->model();
	check(model && model->rowCount() >= 1, "one search group present");
	const auto group = model->index(0, 0);
	check(model->rowCount(group) == 1, "one file node present");
	const auto file = model->index(0, 0, group);
	const int rows = model->rowCount(file);
	std::printf("FACT rows=%d oneEntry=%d\n", rows, int(oneEntry));
	// The first line carries three occurrences of "a".
	if (oneEntry)
		check(rows == 2, "merged same-line occurrences show one entry per line");
	else
		check(rows == 4, "every occurrence is its own entry when merging is off");

	// Navigation reaches each occurrence of the merged line one by one.
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	settle();
	QList<sptr_t> positions;
	positions << page.send(SCI_GETSELECTIONSTART);
	for (int i = 0; i < 3; ++i)
	{
		command(window, IDM_SEARCH_GOTONEXTFOUND);
		settle();
		positions << page.send(SCI_GETSELECTIONSTART);
	}
	std::printf("FACT positions=%lld,%lld,%lld,%lld\n", qlonglong(positions[0]), qlonglong(positions[1]), qlonglong(positions[2]), qlonglong(positions[3]));
	if (oneEntry)
	{
		check(positions[0] == 1 && positions[1] == 4 && positions[2] == 7, "navigation steps the merged occurrences one by one");
		check(positions[3] == 13, "navigation continues to the next line after the merged row");
	}
	else
		check(positions[0] == 1 && positions[1] == 4 && positions[2] == 7 && positions[3] == 13, "navigation steps every entry");
	std::puts(oneEntry ? "PASS one-entry merging and per-occurrence navigation" : "PASS separate entries per occurrence");
}


// Real mouse double-clicks across a merged results row: the occurrence under
// the cursor must be the one selected, repeatably, with the keyboard paths
// and the horizontal scrolling intact.
void stageResultsClick(QMainWindow &window, bool merged)
{
	auto &page = editor(window);
	// The long tail keeps the excerpt wider than the results viewport so the
	// horizontal scrolling path is exercised; every occurrence still shares
	// the same excerpt window and the rows merge.
	resetEditor(page, "\xD0\x96 \xF0\x9F\x99\x82 needle + \xD0\xBA\xD0\xB8\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBB\xD0\xB8\xD1\x86\xD0\xB0 needle + x needle." + QByteArray(320, 'z') + ".\nsecond needle line\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	find->setEditText(QStringLiteral("needle"));
	QApplication::processEvents();
	auto *all = dialog.findChild<QPushButton *>("findAllCurrent");
	check(all && all->isEnabled(), "find all in current document enabled");
	all->click();
	settle(400);
	closeFind(window);

	auto *dock = window.findChild<QDockWidget *>("searchResults");
	check(dock && dock->isVisible(), "results dock visible");
	auto *tree = dock->findChild<QTreeView *>();
	check(tree, "results tree present");
	tree->expandAll();
	settle();
	const auto model = tree->model();
	const auto file = model->index(0, 0, model->index(0, 0));
	const int rows = model->rowCount(file);
	check(rows == (merged ? 2 : 4), merged ? "merged rows for the two lines" : "separate rows per occurrence");

	const QByteArray text = contents(page);
	QList<qintptr> needles;
	for (int at = 0; (at = text.indexOf("needle", at)) >= 0; at += 1)
		needles << at;
	check(needles.size() == 4, "four needle positions in the document");
	std::printf("FACT needles=%lld,%lld,%lld,%lld\n", qlonglong(needles[0]), qlonglong(needles[1]), qlonglong(needles[2]), qlonglong(needles[3]));

	const auto clickAt = [&](const QModelIndex &row, int x) {
		const QRect rect = tree->visualRect(row);
		QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(x, rect.center().y()));
		QCoreApplication::processEvents();
		return static_cast<qintptr>(page.send(SCI_GETSELECTIONSTART));
	};
	const auto scanRow = [&](const QModelIndex &row) {
		QVector<QPair<int, qintptr>> out;
		const QRect rect = tree->visualRect(row);
		const int right = std::min(rect.right(), tree->viewport()->width() - 2);
		for (int x = rect.left() + 1; x <= right; x += 2)
			out.append({x, clickAt(row, x)});
		return out;
	};
	const auto island = [](const QVector<QPair<int, qintptr>> &scan, qintptr target) {
		QList<int> xs;
		for (const auto &[x, sel] : scan)
			if (sel == target)
				xs << x;
		return xs;
	};

	if (!merged)
	{
		// Every entry row carries its single occurrence wherever it is hit.
		const auto second = model->index(1, 0, file);
		const auto scan = scanRow(second);
		check(!scan.isEmpty(), "separate row scanned");
		bool allSecond = true;
		for (const auto &[x, sel] : scan)
			if (sel != needles[1])
				allSecond = false;
		check(allSecond, "separate entry row leads to its own occurrence everywhere");
		std::puts("PASS separate rows pick their own occurrence at any x");
		return;
	}

	const auto row = model->index(0, 0, file);
	tree->scrollTo(row);
	const auto scan = scanRow(row);
	const auto xs2 = island(scan, needles[1]);
	const auto xs3 = island(scan, needles[2]);
	const auto xs1 = island(scan, needles[0]);
	std::printf("FACT islands p1=%d p2=%d p3=%d\n", int(xs1.size()), int(xs2.size()), int(xs3.size()));
	check(!xs2.isEmpty(), "an x band selecting the second occurrence exists");
	check(!xs3.isEmpty(), "an x band selecting the third occurrence exists");
	check(xs2.first() < xs3.first() && xs2.last() < xs3.first(), "the third band lies right of the second");
	// The painted bands are wide enough to be hit deliberately.
	check(xs2.size() >= 2 && xs3.size() >= 2, "occurrence bands span the needle glyphs");

	// Repeatability: clicking the same spot again yields the same occurrence.
	const int mid2 = xs2[xs2.size() / 2];
	check(clickAt(row, mid2) == needles[1], "second needle under the cursor selected");
	check(clickAt(row, mid2) == needles[1], "repeating the click keeps the second occurrence");
	const int mid3 = xs3[xs3.size() / 2];
	check(clickAt(row, mid3) == needles[2] && clickAt(row, mid3) == needles[2], "third needle repeatable");
	// The line prefix and the gaps between the occurrences fall back to the
	// first range — including repeated clicks on the first needle itself,
	// which must never advance to the following occurrences.
	const QRect rect = tree->visualRect(row);
	check(clickAt(row, rect.left() + 2) == needles[0], "prefix click leads to the first occurrence");
	check(!xs1.isEmpty(), "first occurrence band present");
	const int mid1 = xs1[xs1.size() / 2];
	check(clickAt(row, mid1) == needles[0] && clickAt(row, mid1) == needles[0], "first needle click never advances");

	// Keyboard navigation continues from the mouse-picked occurrence.
	clickAt(row, mid2);
	tree->setCurrentIndex(row);
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	settle();
	check(page.send(SCI_GETSELECTIONSTART) == needles[2], "F4 after the mouse jump reaches the next occurrence");
	command(window, IDM_SEARCH_GOTOPREVFOUND);
	settle();
	check(page.send(SCI_GETSELECTIONSTART) == needles[1], "Shift+F4 steps back to the mouse-picked occurrence");
	clickAt(row, mid2);
	tree->setFocus();
	QTest::keyClick(tree, Qt::Key_Return);
	settle();
	check(page.send(SCI_GETSELECTIONSTART) == needles[2], "Enter continues the merged occurrences after the mouse jump");
	tree->setFocus();
	QTest::keyClick(tree, Qt::Key_Return);
	settle();
	std::printf("FACT enter-wrap=%lld\n", qlonglong(page.send(SCI_GETSELECTIONSTART)));
	check(page.send(SCI_GETSELECTIONSTART) == needles[0], "Enter wraps around the merged occurrences");

	// Horizontal scrolling: narrow the dock until the excerpt overflows, then
	// the same bands must still select their occurrences at the shifted
	// viewport coordinates.
	// Natural horizontal access: the long excerpt must overflow the viewport
	// with no test interference in the header or the column widths, exactly
	// what a user gets in the installed panel.
	auto *scroll = tree->horizontalScrollBar();
	check(scroll, "horizontal scroll bar object present");
	std::printf("FACT natural scrollmax=%d viewport=%d\n", int(scroll->maximum()), tree->viewport()->width());
	check(scroll->maximum() > 0, "natural horizontal scroll of long result lines");
	scroll->setValue(std::min(60, scroll->maximum()));
	settle();
	const auto rescanned = scanRow(row);
	const auto rs2 = island(rescanned, needles[1]);
	const auto rs3 = island(rescanned, needles[2]);
	check(!rs2.isEmpty() && !rs3.isEmpty(), "occurrence bands survive horizontal scrolling");
	const int rm2 = rs2[rs2.size() / 2];
	check(clickAt(row, rm2) == needles[1] && clickAt(row, rm2) == needles[1], "scrolled clicks pick the occurrence under the cursor");
	const int rm3 = rs3[rs3.size() / 2];
	check(clickAt(row, rm3) == needles[2] && clickAt(row, rm3) == needles[2], "scrolled third occurrence repeatable");
	std::printf("FACT scrolled p2=%d p3=%d max=%d\n", int(rs2.size()), int(rs3.size()), int(scroll->maximum()));
	scroll->setValue(0);
	settle();

	// Resizing the window keeps the scrolling geometry consistent.
	const QSize before = window.size();
	window.resize(before.width() + 120, before.height());
	settle(200);
	std::printf("FACT resized scrollmax=%d viewport=%d\n", int(scroll->maximum()), tree->viewport()->width());
	check(scroll->maximum() >= 0 && tree->header()->sectionSize(0) >= tree->viewport()->width(), "column tracks viewport growth");
	window.resize(before);
	settle(200);

	// Clearing all results releases the wide content: the column returns to
	// the viewport and the scroll range collapses.
	bool cleared = false;
	for (auto *entry : tree->actions())
		if (entry->text().contains(QStringLiteral("clear"), Qt::CaseInsensitive) || entry->text().contains(QStringLiteral("Очист"), Qt::CaseInsensitive))
		{
			entry->trigger();
			cleared = true;
		}
	check(cleared, "clear-all action present");
	settle();
	std::printf("FACT afterclear scrollmax=%d rows=%d\n", int(scroll->maximum()), model->rowCount());
	check(model->rowCount() == 0, "results cleared");
	check(scroll->maximum() == 0, "scroll range collapses after clearing");
	std::puts("PASS merged row coordinate picking, repeatability, keyboard and scrolling");
}


// The acceptance scrolling scenario: the fourth occurrence starts beyond the
// right edge; after scrolling to it and activating it twice with a real
// pause the scroll position must survive the focus transfer, so the repeated
// click in the same spot selects the same occurrence again.
void stageResultsScroll(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "needle needle needle " + QByteArray(74, 'W') + "needle." + QByteArray(240, 'W') + "\nsecond needle line\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	find->setEditText(QStringLiteral("needle"));
	QApplication::processEvents();
	auto *all = dialog.findChild<QPushButton *>("findAllCurrent");
	check(all && all->isEnabled(), "find all in current document enabled");
	all->click();
	settle(400);
	closeFind(window);

	auto *dock = window.findChild<QDockWidget *>("searchResults");
	check(dock && dock->isVisible(), "results dock visible");
	auto *tree = dock->findChild<QTreeView *>();
	check(tree, "results tree present");
	tree->expandAll();
	const auto model = tree->model();
	const auto file = model->index(0, 0, model->index(0, 0));
	check(model->rowCount(file) == 2, "merged rows for the two lines");
	const auto row = model->index(0, 0, file);
	tree->scrollTo(row);
	settle();

	const QByteArray text = contents(page);
	QList<qintptr> needles;
	for (int at = 0; (at = text.indexOf("needle", at)) >= 0; at += 1)
		needles << at;
	check(needles.size() == 5, "five needle positions in the document");
	std::printf("FACT needles=%lld,%lld,%lld,%lld,%lld\n", qlonglong(needles[0]), qlonglong(needles[1]), qlonglong(needles[2]), qlonglong(needles[3]), qlonglong(needles[4]));

	auto *scroll = tree->horizontalScrollBar();
	check(scroll, "horizontal scroll bar object present");
	std::printf("FACT scrollmax=%d viewport=%d\n", int(scroll->maximum()), tree->viewport()->width());
	check(scroll->maximum() > 0, "natural horizontal scroll of the long line");

	const auto clickAt = [&](int x) {
		const QRect rect = tree->visualRect(row);
		QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(x, rect.center().y()));
		QCoreApplication::processEvents();
		return static_cast<qintptr>(page.send(SCI_GETSELECTIONSTART));
	};
	const auto scanRow = [&]() {
		QVector<QPair<int, qintptr>> out;
		const QRect rect = tree->visualRect(row);
		const int right = std::min(rect.right(), tree->viewport()->width() - 2);
		for (int x = rect.left() + 1; x <= right; x += 2)
			out.append({x, clickAt(x)});
		return out;
	};
	const auto island = [](const QVector<QPair<int, qintptr>> &scan, qintptr target) {
		QList<int> xs;
		for (const auto &[x, sel] : scan)
			if (sel == target)
				xs << x;
		return xs;
	};

	// Scanning activates every row hit it passes and would disturb the scroll
	// position under test, so the beyond-the-edge check comes first, before
	// any activation: the fourth needle must not be reachable at scroll zero.
	check(scroll->value() == 0, "scroll starts at the left edge");
	{
		const auto scan = scanRow();
		check(island(scan, needles[3]).isEmpty(), "fourth occurrence starts beyond the right edge");
		check(!island(scan, needles[0]).isEmpty(), "first occurrences reachable at the left edge");
	}

	// Scroll forward until the fourth occurrence becomes clickable.
	QList<int> xs4;
	int at = 0;
	for (at = scroll->maximum() / 4; at <= scroll->maximum(); at += scroll->maximum() / 4 + 1)
	{
		scroll->setValue(at);
		settle();
		xs4 = island(scanRow(), needles[3]);
		if (!xs4.isEmpty())
			break;
	}
	check(!xs4.isEmpty(), "fourth occurrence reachable after scrolling");
	const int x4 = xs4[xs4.size() / 2];
	const int position = scroll->value();
	std::printf("FACT scrollto=%d x4=%d\n", position, x4);

	// First activation picks the occurrence under the cursor — with the exact
	// press/release sequence of the acceptance probe, logging the scroll
	// position across every step.
	{
		const QRect rect = tree->visualRect(row);
		const QPoint point(x4, rect.center().y());
		QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, point);
		std::printf("FACT after-click scroll=%d\n", int(scroll->value()));
		QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, point);
		QCoreApplication::processEvents();
		std::printf("FACT after-dclick scroll=%d sel=%lld\n", int(scroll->value()), qlonglong(page.send(SCI_GETSELECTIONSTART)));
		QTest::mouseRelease(tree->viewport(), Qt::LeftButton, Qt::NoModifier, point);
		QCoreApplication::processEvents();
		std::printf("FACT after-release scroll=%d\n", int(scroll->value()));
	}
	check(page.send(SCI_GETSELECTIONSTART) == needles[3], "fourth occurrence selected under the cursor");
	// …and the scroll position survives the focus transfer of the activation.
	QTest::qWait(500);
	QCoreApplication::processEvents();
	std::printf("FACT after-wait scroll=%d\n", int(scroll->value()));
	check(scroll->value() == position, "horizontal scroll survives the activation");
	check(tree->visualRect(row).isValid(), "row still visible after the pause");
	// The repeated click in the very same spot selects the same occurrence.
	check(clickAt(x4) == needles[3], "repeated click in the same spot reselects the fourth occurrence");
	QTest::qWait(500);
	QCoreApplication::processEvents();
	check(scroll->value() == position, "horizontal scroll survives repeated activation");
	std::puts("PASS scroll persistence across mouse activations");
}

// finishFilesSearch/putFindResult of the original run even when the scan of
// Find All breaks on an invalid regular expression (Notepad_plus.cpp:2473-2484):
// the new zero-hit group still lands in the panel on top of the previous
// results, older groups stay intact and navigable and the status line reports
// the regex error rather than a generic zero count.
void stageResultsRegexError(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha one\nalpha two\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	find->setEditText(QStringLiteral("alpha"));
	QApplication::processEvents();
	auto *all = dialog.findChild<QPushButton *>("findAllCurrent");
	check(all && all->isEnabled(), "find all in current document enabled");
	all->click();
	settle(400);

	auto *dock = window.findChild<QWidget *>("searchResults");
	check(dock && dock->isVisible(), "results dock visible after the good search");
	auto *tree = dock->findChild<QTreeView *>();
	const auto model = tree->model();
	check(model && model->rowCount() == 1, "one group after the good search");
	const auto goodGroup = model->index(0, 0);
	check(model->rowCount(goodGroup) == 1, "the good search has its file node");
	const auto goodFile = model->index(0, 0, goodGroup);
	check(model->rowCount(goodFile) >= 1, "the good search has hit rows");
	const QString goodTitle = model->data(goodGroup).toString();
	check(goodTitle.contains(QStringLiteral("alpha")), "the good group carries the pattern");

	// The invalid regex scan: same dialog, regex mode, broken expression.
	auto *regex = dialog.findChild<QRadioButton *>("searchModeRegex");
	check(regex, "regex mode radio present");
	regex->setChecked(true);
	QApplication::processEvents();
	find->setEditText(QStringLiteral("["));
	QApplication::processEvents();
	all->click();
	settle(400);

	check(dock->isVisible(), "results dock stays visible after the error search");
	check(model->rowCount() == 2, "the error search prepends its own group instead of discarding it");
	const auto errorGroup = model->index(0, 0);
	const QString errorTitle = model->data(errorGroup).toString();
	std::printf("FACT errortitle=[%s]\n", errorTitle.toUtf8().constData());
	check(errorTitle.contains(QStringLiteral("[")), "the error group carries the broken pattern");
	check(errorTitle.contains(QStringLiteral("0")), "the error group reports zero hits");
	check(model->rowCount(errorGroup) == 0, "the error group has no file nodes");
	// The previous group survives with its hits and folding: the original
	// collapses the older searches (1st level) when the new one lands.
	const auto keptGroup = model->index(1, 0);
	check(model->data(keptGroup).toString() == goodTitle, "the previous group is kept under the new one");
	check(model->rowCount(keptGroup) == 1, "the previous group keeps its file node");
	check(!tree->isExpanded(keptGroup), "the previous group is folded like beginNewFilesSearch of the original");
	check(tree->isExpanded(errorGroup), "the new group is the expanded current one");

	// The status of the dialog is the regex error, not a generic zero count.
	auto *status = dialog.findChild<QLabel *>("findStatus");
	check(status, "dialog status label present");
	const auto text = status->text();
	std::printf("FACT status=[%s]\n", text.toUtf8().constData());
	check(!text.isEmpty(), "the regex-error status is visible");
	// english.xml find-status-invalid-re — the stage runs in the EN locale.
	check(text.contains(QStringLiteral("nvalid")), "the status is the invalid-regex error, not a plain zero count");
	closeFind(window);

	// Navigation still reaches the hits of the previous search.
	page.send(SCI_SETSEL, 0, 0);
	QApplication::processEvents();
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	settle();
	check(page.send(SCI_GETSELECTIONSTART) == 0, "navigation still reaches the first hit of the kept results");
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	settle();
	// "alpha one\n" is ten bytes: the second occurrence starts at 10.
	check(page.send(SCI_GETSELECTIONSTART) == 10, "navigation reaches the second hit of the kept results");
	std::puts("PASS invalid-regex Find All keeps the group, the previous results and the error status");
}


// Activates the main view document and clones it into the other view, leaving
// the dialog interaction to the caller.
inline void activateMainAndClone(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	auto *page = main.currentWidget();
	window.activateWindow();
	QApplication::processEvents();
	main.setCurrentWidget(page);
	page->setFocus();
	QApplication::processEvents();
	// Without the focus the activation is not real and the clone would follow
	// the wrong view — the regression must fail then, never pass coincidentally.
	check(page->hasFocus(), "the main view is really active for the clone");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	for (int i = 0; i < 30; ++i)
		QCoreApplication::processEvents();
}

// nbUniqueBuffers of the original (Notepad_plus.cpp:2441): the error header of
// Find All in opened documents counts every tab of the MAIN view upfront plus
// only the successfully scanned unique documents of the other view. With the
// second view active and the scan breaking on the first document, the header
// is "of 1" — the one tab of the main view — never the total document count.
void stageResultsRegexTwoView(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha one\nalpha two\n");
	// An independent second document moved into the other view.
	command(window, IDM_FILE_NEW);
	settle();
	auto &beta = editor(window);
	resetEditor(beta, "beta three\nbeta four\n");
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	settle(200);
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && sub, "both document views exist");
	check(sub->count() == 1, "the second document moved into the other view");
	check(main->count() >= 1, "the first document stays in the main view");
	// Activate the second view: the scan order of the port starts there, yet
	// the error counter must follow the original main-first arithmetic.
	auto *betaPage = sub->currentWidget();
	window.activateWindow();
	QApplication::processEvents();
	sub->setCurrentWidget(betaPage);
	betaPage->setFocus();
	QApplication::processEvents();

	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	auto *regex = dialog.findChild<QRadioButton *>("searchModeRegex");
	regex->setChecked(true);
	QApplication::processEvents();
	find->setEditText(QStringLiteral("["));
	QApplication::processEvents();
	auto *allOpen = dialog.findChild<QPushButton *>("findAllOpened");
	check(allOpen && allOpen->isEnabled(), "find all in opened documents enabled");
	allOpen->click();
	settle(400);

	auto *dock = window.findChild<QWidget *>("searchResults");
	check(dock && dock->isVisible(), "results dock visible after the error scan");
	auto *tree = dock->findChild<QTreeView *>();
	const auto model = tree->model();
	check(model && model->rowCount() == 1, "the error group landed");
	const QString title = model->data(model->index(0, 0)).toString();
	std::printf("FACT twoview-title=[%s]\n", title.toUtf8().constData());
	check(title.contains(QStringLiteral("of 1 searched")), "the error header counts the main view only — not both files");
	check(!title.contains(QStringLiteral("of 2 searched")), "the total document count never leaks into the error header");

	// A valid regex over the same two documents: both scanned, header of 2.
	find->setEditText(QStringLiteral("a"));
	QApplication::processEvents();
	auto *normal = dialog.findChild<QRadioButton *>("searchModeNormal");
	normal->setChecked(true);
	QApplication::processEvents();
	allOpen->click();
	settle(400);
	const QString okTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT twoview-oktitle=[%s]\n", okTitle.toUtf8().constData());
	check(okTitle.contains(QStringLiteral("of 2 searched")), "the successful scan counts every unique document");

	// A clone in the other view must not double the count: clone the alpha
	// document, scan again — still two unique documents in the header.
	activateMainAndClone(window, *main, *sub);
	find->setEditText(QStringLiteral("a"));
	QApplication::processEvents();
	allOpen->click();
	settle(400);
	const QString cloneTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT twoview-clonetitle=[%s]\n", cloneTitle.toUtf8().constData());
	check(cloneTitle.contains(QStringLiteral("of 2 searched")), "a clone never doubles the unique document count");
	closeFind(window);
	std::puts("PASS two-view error header, successful count and clone deduplication");
}

// The error-side decision logic of the production findAll, exercised through
// the exact shipped functions of findall-error.h — no fault injection exists
// inside the program itself.
void stageErrorDecisions(QMainWindow &)
{
	using NppFindAllError::keepsGroup;
	using NppFindAllError::ScanEntry;
	using NppFindAllError::openedFilesErrorCount;
	check(keepsGroup("find-status-invalid-re"), "the invalid regex keeps its results group");
	check(!keepsGroup("find-status-search-failed"), "an engine failure rolls the group back");
	check(!keepsGroup("search.result-read-failed"), "a read failure rolls the group back");
	check(!keepsGroup("find-status-cannot-find"), "a plain miss never lands in this branch");
	check(!keepsGroup(nullptr), "a null status is safe");

	// The reported asymmetric branch: one non-empty main document, one empty
	// document in the active second view — the original errors inside the main
	// scan before reaching anything else: of 1.
	check(openedFilesErrorCount(1, {{true, false}, {false, true}}) == 1,
		"non-empty main plus empty active other counts the main view only");
	// Asymmetric geometry: two main tabs, one empty document in the active
	// second view — still the main total, never plus the unreached empty one.
	check(openedFilesErrorCount(2, {{true, false}, {true, false}, {false, true}}) == 2,
		"two main tabs plus empty active other counts exactly the main tabs");
	// Every main document empty: the scan reaches the other view — empty
	// documents there count until the first non-empty one.
	check(openedFilesErrorCount(1, {{true, true}, {false, true}, {false, false}}) == 2,
		"empty main scans through, empty others count up to the erroring one");
	check(openedFilesErrorCount(1, {{true, true}, {false, false}, {false, true}}) == 1,
		"the first non-empty other document is never counted");
	// All-empty geometry never produces the error branch in practice, but the
	// arithmetic stays total for completeness.
	check(openedFilesErrorCount(2, {{true, true}, {false, true}}) == 3,
		"all-empty scans count every unique document");
	std::puts("PASS error-decision logic: group discrimination and the main-first error counter");
}


// Integration of the reported asymmetric geometry through the real dialog:
// two non-empty tabs in the main view, one empty document alone in the active
// second view — the invalid-regex scan errors inside the main scan of the
// original order, so the header counts exactly the two main tabs.
void stageResultsRegexAsym(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha one\nalpha two\n");
	command(window, IDM_FILE_NEW);
	settle();
	resetEditor(editor(window), "gamma five\ngamma six\n");
	// The second main tab stays in the main view; the empty new document moves.
	command(window, IDM_FILE_NEW);
	settle();
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	settle(200);
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && sub, "both document views exist");
	check(main->count() == 2, "two tabs in the main view");
	check(sub->count() == 1, "the empty document alone in the second view");
	auto *emptyPage = sub->currentWidget();
	check(emptyPage, "the empty page is current in the second view");
	window.activateWindow();
	QApplication::processEvents();
	sub->setCurrentWidget(emptyPage);
	emptyPage->setFocus();
	QApplication::processEvents();
	// The whole point of the reported geometry is the ACTIVE second view —
	// without the focus the scan order starts in the main view and the
	// regression would pass without exercising the asymmetric branch at all.
	check(emptyPage->hasFocus(), "the second view is really the active one");

	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	dialog.findChild<QRadioButton *>("searchModeRegex")->setChecked(true);
	QApplication::processEvents();
	find->setEditText(QStringLiteral("["));
	QApplication::processEvents();
	auto *allOpen = dialog.findChild<QPushButton *>("findAllOpened");
	allOpen->click();
	settle(400);
	auto *dock = window.findChild<QWidget *>("searchResults");
	const auto model = dock->findChild<QTreeView *>()->model();
	const QString title = model->data(model->index(0, 0)).toString();
	std::printf("FACT asym-title=[%s]\n", title.toUtf8().constData());
	check(title.contains(QStringLiteral("of 2 searched")), "asymmetric geometry: the error header counts exactly the main tabs");
	check(!title.contains(QStringLiteral("of 3 searched")), "the unreached empty document never enters the error count");

	// The clone regression on the same geometry: clone a main document into
	// the second view — the count still follows the main view alone. The
	// modeless dialog competes for the focus the view activation needs, so it
	// is closed for the rearrangement and reopened afterwards. loadBufferIntoView
	// of the original (Notepad_plus.cpp:4930-4946) replaces the single clean
	// untitled document of the target view, so the empty draft is consumed by
	// the incoming clone and the second view keeps one tab.
	closeFind(window);
	const auto clonedPointer = static_cast<ScintillaEditBase *>(main->currentWidget())->send(SCI_GETDOCPOINTER);
	activateMainAndClone(window, *main, *sub);
	std::printf("FACT asym-afterclone main=%d sub=%d\n", main->count(), sub->count());
	check(sub->count() == 1, "the clone replaces the empty draft of the second view");
	const auto peerPointer = static_cast<ScintillaEditBase *>(sub->currentWidget())->send(SCI_GETDOCPOINTER);
	check(peerPointer == clonedPointer && peerPointer != 0, "the second view holds the clone of the main document");
	openFind(window);
	settle();
	dialog.findChild<QRadioButton *>("searchModeRegex")->setChecked(true);
	QApplication::processEvents();
	find->setEditText(QStringLiteral("["));
	QApplication::processEvents();
	allOpen->click();
	settle(400);
	const QString cloneTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT asym-clonetitle=[%s]\n", cloneTitle.toUtf8().constData());
	check(cloneTitle.contains(QStringLiteral("of 2 searched")), "a clone never inflates the error count either");
	// The successful scan over the same geometry: the clone is deduplicated, so
	// the searched count is the two unique documents — never three.
	find->setEditText(QStringLiteral("alpha"));
	QApplication::processEvents();
	allOpen->click();
	settle(400);
	const QString okTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT asym-oktitle=[%s]\n", okTitle.toUtf8().constData());
	check(okTitle.contains(QStringLiteral("of 2 searched")) && !okTitle.contains(QStringLiteral("of 3 searched")),
		"the successful scan deduplicates the clone in the second view");
	closeFind(window);
	std::puts("PASS asymmetric two-view error header and clone regression");
}


// The outcome tone of the dialog status line (Notepad_plus.cpp:2480-2484/2554-2558,
// 1401/1418 and the file scans of findInFilelist/replaceInFilelist): an invalid
// regular expression is FSNotFound — the red of the interactive miss — while the
// count of a completed scan is FSMessage even when nothing matched. The decision
// keys on the untranslated status id of the engine, never on the localized text,
// so the very same regex error that Find Next reports red is red under Find All
// and Replace All in every scope. Light-mode fallback colours of Parameters.h:
// red for not-found, blue for message — the fresh profile has no theme rows.
void stageStatusTone(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha one\nalpha two\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	auto *replaceWith = dialog.findChild<QComboBox *>("replaceWith");
	auto *regex = dialog.findChild<QRadioButton *>("searchModeRegex");
	auto *normal = dialog.findChild<QRadioButton *>("searchModeNormal");
	auto *all = dialog.findChild<QPushButton *>("findAllCurrent");
	auto *allOpen = dialog.findChild<QPushButton *>("findAllOpened");
	auto *replaceOpen = dialog.findChild<QPushButton *>("replaceAllOpened");
	auto *status = dialog.findChild<QLabel *>("findStatus");
	check(find && replaceWith && regex && normal && all && allOpen && replaceOpen && status, "tone stage controls present");
	const QColor notFound(0xFF, 0, 0), message(0, 0, 0xFF);
	const auto colour = [status] { return status->palette().color(QPalette::WindowText); };
	const auto put = [find](const QString &text) {
		find->setEditText(text);
		QApplication::processEvents();
	};
	const auto checkTone = [&](const QColor &expected, const char *what) {
		const auto actual = colour();
		std::printf("FACT tone %s=[%d,%d,%d]\n", what, actual.red(), actual.green(), actual.blue());
		check(!status->text().isEmpty(), what);
		check(actual == expected, what);
	};
	// Invalid regex under Find All in the current document: the very same error
	// Find Next reports red — never the blue of a completed scan.
	regex->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("("));
	all->click();
	settle(400);
	checkTone(notFound, "regex-error Find All in the current document is not-found red");
	// The same scan over every open document.
	allOpen->click();
	settle(400);
	checkTone(notFound, "regex-error Find All in opened documents is not-found red");
	// A completed scan without a single hit is the blue message of the original —
	// zero is a result, not a failure.
	normal->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("zzz-absent-needle"));
	all->click();
	settle(400);
	checkTone(message, "zero-hit Find All is message blue");
	// The invalid regex under Replace All in opened documents: red again — and the
	// document is byte-identical, the scan never replaced anything.
	QTimer confirm;
	confirm.setInterval(60);
	QObject::connect(&confirm, &QTimer::timeout, [&] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			if (box->objectName() == QLatin1String("replaceInOpenDocsConfirm") || box->objectName() == QLatin1String("replaceInFilesConfirm"))
			{
				box->button(QMessageBox::Ok)->click();
				confirm.stop();
			}
	});
	const auto before = contents(page);
	regex->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("("));
	confirm.start();
	replaceOpen->click();
	settle(400);
	confirm.stop();
	checkTone(notFound, "regex-error Replace All in opened documents is not-found red");
	check(contents(page) == before, "the failed replacement leaves the document byte-identical");
	// A successful replacement is blue and really rewrites the document.
	normal->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("alpha"));
	replaceWith->setEditText(QStringLiteral("beta"));
	QApplication::processEvents();
	confirm.start();
	replaceOpen->click();
	settle(400);
	confirm.stop();
	checkTone(message, "successful Replace All in opened documents is message blue");
	check(contents(page) == "beta one\nbeta two\n", "the replacement rewrote every occurrence");
	// A completed replacement without a hit is blue as well — zero is a result.
	put(QStringLiteral("zzz-absent-needle"));
	confirm.start();
	replaceOpen->click();
	settle(400);
	confirm.stop();
	checkTone(message, "zero-hit Replace All in opened documents is message blue");
	check(contents(page) == "beta one\nbeta two\n", "the zero-hit replacement changes nothing");
	// The file scans of findInFilelist/replaceInFilelist of the original: the same
	// classification — the invalid regex ends red, the completed scan counts blue.
	// The isolated directory keeps the scan deterministic and the byte comparison exact.
	auto *dir = dialog.findChild<QComboBox *>("findDirectory");
	auto *filters = dialog.findChild<QComboBox *>("findFilters");
	auto *filesAll = dialog.findChild<QPushButton *>("findFilesAll");
	auto *filesReplace = dialog.findChild<QPushButton *>("replaceInFiles");
	check(dir && filters && filesAll && filesReplace, "file-search controls present");
	QDir().mkpath(QStringLiteral("tonescan"));
	const auto seedPath = QStringLiteral("tonescan/seed.txt");
	const auto writeSeed = [&seedPath](const QByteArray &bytes) {
		QFile seed(seedPath);
		check(seed.open(QIODevice::WriteOnly), "seed file writable");
		seed.write(bytes);
		seed.close();
	};
	const auto seedBytes = [&seedPath] {
		QFile seed(seedPath);
		check(seed.open(QIODevice::ReadOnly), "seed file readable");
		return seed.readAll();
	};
	writeSeed("alpha file\n");
	dir->setEditText(QStringLiteral("tonescan"));
	filters->setEditText(QStringLiteral("*.txt"));
	QApplication::processEvents();
	regex->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("("));
	filesAll->click();
	settle(400);
	checkTone(notFound, "regex-error Find in Files is not-found red");
	normal->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("zzz-absent-needle"));
	filesAll->click();
	settle(400);
	checkTone(message, "zero-hit Find in Files is message blue");
	// The replace scan with a broken regex writes nothing anywhere.
	regex->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("("));
	replaceWith->setEditText(QStringLiteral("gamma"));
	QApplication::processEvents();
	confirm.start();
	filesReplace->click();
	settle(400);
	confirm.stop();
	checkTone(notFound, "regex-error Replace in Files is not-found red");
	check(seedBytes() == "alpha file\n", "the failed file replacement preserves the bytes");
	// The completed replacement rewrites the file and reports blue; a zero-hit
	// completion is blue as well.
	normal->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("alpha"));
	confirm.start();
	filesReplace->click();
	settle(400);
	confirm.stop();
	checkTone(message, "successful Replace in Files is message blue");
	check(seedBytes() == "gamma file\n", "the file replacement rewrote the bytes on disk");
	put(QStringLiteral("zzz-absent-needle"));
	confirm.start();
	filesReplace->click();
	settle(400);
	confirm.stop();
	checkTone(message, "zero-hit Replace in Files is message blue");
	check(seedBytes() == "gamma file\n", "the zero-hit file replacement preserves the bytes");
	closeFind(window);
	std::puts("PASS status tone of Find All and Replace All follows the real outcome");
}


// findInFilelist of the original (Notepad_plus.cpp:2370-2391): the invalid regex of
// a file scan still runs finishFilesSearch/putFindResult — the zero-hit group lands
// in the panel on top of the previous results with the FULL planned file count,
// older groups stay navigable and the dialog is never hidden for the error. Only
// the invalid regex keeps the group; the rollback of every other failure stands.
void stageFilesRegexGroup(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha one\nalpha two\n");
	openFind(window);
	auto &dialog = findDialog(window);
	auto *find = dialog.findChild<QComboBox *>("findWhat");
	auto *regex = dialog.findChild<QRadioButton *>("searchModeRegex");
	auto *normal = dialog.findChild<QRadioButton *>("searchModeNormal");
	auto *dir = dialog.findChild<QComboBox *>("findDirectory");
	auto *filters = dialog.findChild<QComboBox *>("findFilters");
	auto *filesAll = dialog.findChild<QPushButton *>("findFilesAll");
	auto *status = dialog.findChild<QLabel *>("findStatus");
	check(find && regex && normal && dir && filters && filesAll && status, "file group stage controls present");
	QDir().mkpath(QStringLiteral("groupscan"));
	const auto writeSeed = [](const QString &path, const QByteArray &bytes) {
		QFile seed(path);
		check(seed.open(QIODevice::WriteOnly), "seed writable");
		seed.write(bytes);
		seed.close();
	};
	writeSeed(QStringLiteral("groupscan/one.txt"), "alpha file\n");
	writeSeed(QStringLiteral("groupscan/two.txt"), "second alpha\n");
	dir->setEditText(QStringLiteral("groupscan"));
	filters->setEditText(QStringLiteral("*.txt"));
	QApplication::processEvents();
	const auto put = [find](const QString &text) {
		find->setEditText(text);
		QApplication::processEvents();
	};
	auto *dock = window.findChild<QWidget *>("searchResults");
	check(dock, "results dock present");
	auto *tree = dock->findChild<QTreeView *>();
	check(tree, "results tree present");
	// The completed scan first: exactly one group whose header counts both planned files.
	put(QStringLiteral("alpha"));
	filesAll->click();
	settle(400);
	const auto model = tree->model();
	check(model && model->rowCount() == 1, "one group after the good file scan");
	const QString goodTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT goodtitle=[%s]\n", goodTitle.toUtf8().constData());
	check(goodTitle.contains(QStringLiteral("of 2 searched")), "the completed scan counts both planned files");
	// The invalid regex: a new zero-hit group lands ON TOP, the header carries the
	// full planned count — not the number of files reached before the error — the
	// previous group stays intact and the dialog is never hidden.
	// The completed scan hid the dialog like the original display(false) does —
	// bring it back so the error path proves it never hides it on its own.
	dialog.show();
	dialog.raise();
	settle(200);
	check(dialog.isVisible(), "the dialog is back before the error scan");
	regex->setChecked(true);
	QApplication::processEvents();
	put(QStringLiteral("("));
	filesAll->click();
	settle(400);
	check(model->rowCount() == 2, "the regex error prepends its own group instead of discarding it");
	const QString errorTitle = model->data(model->index(0, 0)).toString();
	std::printf("FACT errortitle=[%s]\n", errorTitle.toUtf8().constData());
	check(errorTitle.contains(QStringLiteral("(")), "the error group names the broken pattern");
	check(errorTitle.contains(QStringLiteral("0 hits")), "the error group admits the zero count");
	check(errorTitle.contains(QStringLiteral("of 2 searched")), "the error header carries the FULL planned file count");
	check(model->rowCount(model->index(0, 0)) == 0, "no file node under the zero-hit error group");
	const QString elderTitle = model->data(model->index(1, 0)).toString();
	check(elderTitle == goodTitle, "the previous results group survives the error scan intact");
	check(dialog.isVisible(), "the error never hides the find dialog");
	check(!status->text().isEmpty(), "the regex-error status is written");
	const auto tone = status->palette().color(QPalette::WindowText);
	std::printf("FACT filegroup-tone=[%d,%d,%d]\n", tone.red(), tone.green(), tone.blue());
	check(tone == QColor(0xFF, 0, 0), "the file-scan regex error is not-found red");
	// The seeds are byte-identical: a find scan never writes.
	QFile seed(QStringLiteral("groupscan/one.txt"));
	check(seed.open(QIODevice::ReadOnly) && seed.readAll() == "alpha file\n", "the scan preserves the file bytes");
	closeFind(window);
	std::puts("PASS file-scan regex error keeps the zero group, the planned count and the previous results");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);


	const auto stage = qEnvironmentVariable("PREVIEW_SEARCHING_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "fill") stageFill(window);
	else if (stage == "fill-gates") stageFillGates(window);
	else if (stage == "fill-disabled") stageFillDisabled(window);
	else if (stage == "insel") stageInSelection(window);
	else if (stage == "insel-zero") stageInSelectionZero(window);
	else if (stage == "mono") stageMono(window);
	else if (stage == "results-merge") stageResults(window, true);
	else if (stage == "results-split") stageResults(window, false);
	else if (stage == "results-click") stageResultsClick(window, true);
	else if (stage == "results-click-split") stageResultsClick(window, false);
	else if (stage == "results-scroll") stageResultsScroll(window);
	else if (stage == "results-regex-error") stageResultsRegexError(window);
	else if (stage == "status-tone") stageStatusTone(window);
	else if (stage == "files-regex-group") stageFilesRegexGroup(window);
	else if (stage == "results-regex-twoview") stageResultsRegexTwoView(window);
	else if (stage == "results-error-decisions") stageErrorDecisions(window);
	else if (stage == "results-regex-asym") stageResultsRegexAsym(window);
	else qFatal("Searching: unknown stage");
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
		qFatal("Searching: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
