// Live checks of the Searching preference page and the behaviour behind it:
// fill-find-field gates and thresholds, in-selection auto-checking, the
// monospaced find field and the one-entry-per-found-line result merging.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QTreeView>
#include <cstdio>
#include <cstdlib>
#include <functional>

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
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("notepad-plus-plus"), QStringLiteral("linux-preview")) { sync(); }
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
			? QStringLiteral("Моноширинный шрифт в окне поиска (необходим перезапуск Notepad++)")
			: QStringLiteral("Use monospaced font in Find dialog (Need to restart Notepad++)")), "exact monospaced caption");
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
