// Live checks of Preferences > Performance / Large File Restriction: exact
// EN/RU captions, factory defaults, gating, edit validation and persistence;
// the real on-disk size threshold — one byte below, exactly at and above —
// syntax suppression, smart highlight, clickable links, brace navigation
// gating, backup-on-save skipping, reload behaviour, clone views, the 2GB
// warning predicate and its sparse-file dialog refusal.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"
#include "../performance-preferences.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QKeyEvent>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstring>
#include <functional>

namespace {
constexpr int URLINDIC = 8;
constexpr int SMART = SCE_UNIVERSAL_FOUND_STYLE_SMART;

void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Performance: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("Performance: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	item.trigger();
	QApplication::processEvents();
}

void settle(int ms)
{
	if (ms)
		QTest::qWait(ms);
	QCoreApplication::processEvents();
}

QTabWidget &tabs(QMainWindow &window, const char *name = "mainDocumentTabs")
{
	auto *widget = window.findChild<QTabWidget *>(name);
	check(widget, "document tabs exist");
	return *widget;
}

ScintillaEditBase &pageAt(QMainWindow &window, int index)
{
	auto &widget = tabs(window);
	check(index < widget.count(), "tab index exists");
	widget.setCurrentIndex(index);
	QApplication::processEvents();
	settle(0);
	return *static_cast<ScintillaEditBase *>(widget.widget(index));
}

void key(QWidget &widget, int code, const QString &text)
{
	QKeyEvent press(QEvent::KeyPress, code, Qt::NoModifier, text);
	QApplication::sendEvent(&widget, &press);
	QCoreApplication::processEvents();
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("notepad-plus-plus"), QStringLiteral("linux-preview")) { sync(); }
};

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Производительность") : QStringLiteral("Performance");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, qPrintable(QStringLiteral("Performance category present once, title '%1'").arg(title)));
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
	settle(150);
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

QString fixtureDir()
{
	return qEnvironmentVariable("PREVIEW_PERF_FIXTURES");
}

// The observable effect of the upstream SC_DOCUMENTOPTION_STYLES_NONE: syntax
// styling never lands on the text. Style 0 at the head keyword of the cpp
// fixtures means no lexer styling; SCE_C_WORD means the lexer ran.
bool styled(ScintillaEditBase &page)
{
	return page.send(SCI_GETSTYLEAT, 0) != 0;
}

// --- stages ---------------------------------------------------------------

void stageUnit(QMainWindow &)
{
	// The bufferSizeRequested predicate of FileManager::loadFileData, verbatim:
	// fileSize + min(1MiB, fileSize/6) > INT_MAX.
	check(!NppPerformance::needs2GBWarning(1024 * 1024), "1MiB is quiet");
	check(NppPerformance::needs2GBWarning(3LL << 30), "3GiB warns");
	qint64 crossing = 0;
	for (qint64 size = 1800LL * 1024 * 1024; size < 2100LL * 1024 * 1024; ++size)
	{
		if (NppPerformance::needs2GBWarning(size))
		{
			crossing = size;
			break;
		}
	}
	check(crossing > 0, "a byte-exact crossing exists");
	check(!NppPerformance::needs2GBWarning(crossing - 1), "one byte below the crossing is quiet");
	check(crossing + std::min<qint64>(1LL << 20, crossing / 6) == (qint64)INT_MAX + 1, "crossing matches the formula exactly");
	// The ini clamping of getRangeDefaultAttribute.
	QSettings ini(QStringLiteral("/tmp/nonexistent-perf-probe.ini"), QSettings::IniFormat);
	ini.setValue("Performance/FileSizeMB", 0);
	check(NppPerformance::sizeMB(ini) == 200, "zero ini size falls back to default");
	ini.setValue("Performance/FileSizeMB", 5000);
	check(NppPerformance::sizeMB(ini) == 200, "above-4096 ini size falls back to default");
	ini.setValue("Performance/FileSizeMB", 4096);
	check(NppPerformance::sizeMB(ini) == 4096, "4096 accepted");
	ini.setValue("Performance/FileSizeMB", 1);
	check(NppPerformance::sizeMB(ini) == 1, "1 accepted");
	std::puts("PASS 2GB warning predicate and ini clamp unit logic");
}

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &group = control<QGroupBox>(dialog, "performanceRestrictionGroup");
		check(group.title() == (russian ? QStringLiteral("Ограничения для Больших Файлов") : QStringLiteral("Large File Restriction")), qPrintable("exact group caption 7141: " + group.title()));
		auto &enable = control<QCheckBox>(dialog, "performanceEnable");
		auto &sizeEdit = control<QLineEdit>(dialog, "performanceFileSize");
		auto &wrap = control<QCheckBox>(dialog, "performanceDeactivateWordWrap");
		auto &autoc = control<QCheckBox>(dialog, "performanceAllowAutoCompletion");
		auto &smart = control<QCheckBox>(dialog, "performanceAllowSmartHilite");
		auto &brace = control<QCheckBox>(dialog, "performanceAllowBraceMatch");
		auto &link = control<QCheckBox>(dialog, "performanceAllowClickableLink");
		auto &suppress = control<QCheckBox>(dialog, "performanceSuppress2GB");
		check(enable.text() == (russian ? QStringLiteral("Включить ограничения  (подсветка синтаксисов недоступна)") : QStringLiteral("Enable Large File Restriction (no syntax highlighting)")), qPrintable("exact enable caption 7143: " + enable.text()));
		check(wrap.text() == (russian ? QStringLiteral("Выключить Перенос строк (глобально)") : QStringLiteral("Deactivate Word Wrap globally")), qPrintable("exact wrap caption 7150: " + wrap.text()));
		check(autoc.text() == (russian ? QStringLiteral("Разрешить Автозавершение Слов и Функций") : QStringLiteral("Allow Auto-Completion")), qPrintable("exact autoc caption 7148: " + autoc.text()));
		check(smart.text() == (russian ? QStringLiteral("Разрешить подсветку Совпадающих Слов") : QStringLiteral("Allow Smart Highlighting")), qPrintable("exact smart caption 7149: " + smart.text()));
		check(brace.text() == (russian ? QStringLiteral("Разрешить подсветку Парных Скобок") : QStringLiteral("Allow Brace Match")), qPrintable("exact brace caption 7147: " + brace.text()));
		check(link.text() == (russian ? QStringLiteral("Разрешить Обработку Веб-ссылок") : QStringLiteral("Allow URL Clickable Link")), qPrintable("exact link caption 7151: " + link.text()));
		check(suppress.text() == (russian ? QStringLiteral("Не показывать предупреждение о файле больше ≥2GB") : QStringLiteral("Suppress warning when opening ≥2GB files")), qPrintable("exact suppress caption 7152: " + suppress.text()));
		bool filesizeLabel = false, mbLabel = false;
		for (auto *label : dialog.findChildren<QLabel *>())
		{
			if (label->text() == (russian ? QStringLiteral("Размер большого файла:") : QStringLiteral("Define Large File Size:")))
				filesizeLabel = true;
			if (label->text() == (russian ? QStringLiteral("МБ   (1 - 2046)") : QStringLiteral("MB   (1 - 2046)")))
				mbLabel = true;
		}
		check(filesizeLabel, "exact size label 7144");
		check(mbLabel, "exact MB label 7146");
		// Factory NppGUI values: enable on, 200 MB, deactivate wrap on, the
		// allowances and the suppression off.
		check(enable.isChecked(), "factory enable on");
		check(sizeEdit.text() == QStringLiteral("200"), "factory 200 MB");
		check(wrap.isChecked(), "factory deactivate wrap on");
		check(!autoc.isChecked() && !smart.isChecked() && !brace.isChecked() && !link.isChecked() && !suppress.isChecked(), "factory allowances off");
		check(sizeEdit.isEnabled() && wrap.isEnabled() && autoc.isEnabled() && smart.isEnabled() && brace.isEnabled() && link.isEnabled(), "children enabled at factory");
		// Gating of the original: disabling greys the size edit and children.
		enable.setChecked(false);
		QApplication::processEvents();
		check(!sizeEdit.isEnabled() && !wrap.isEnabled() && !autoc.isEnabled() && !smart.isEnabled() && !brace.isEnabled() && !link.isEnabled(), "children greyed while off");
		Store store;
		check(!store.value("Performance/Enabled").toBool(), "disable persisted");
		enable.setChecked(true);
		QApplication::processEvents();
		check(sizeEdit.isEnabled(), "children re-enabled");
		// EN_CHANGE of the original: values above the edit ceiling clamp into
		// the field and persist immediately.
		sizeEdit.setText(QStringLiteral("9999"));
		QApplication::processEvents();
		check(sizeEdit.text() == QStringLiteral("2046"), qPrintable("edit ceiling clamps to 2046, got " + sizeEdit.text()));
		check(store.value("Performance/FileSizeMB").toLongLong() == 2046, "clamped value persisted");
		sizeEdit.setText(QStringLiteral("1"));
		QApplication::processEvents();
		check(store.value("Performance/FileSizeMB").toLongLong() == 1, "minimum persisted");
		// EN_KILLFOCUS of the original: empty or zero input restores the factory default.
		sizeEdit.setText(QString());
		emit sizeEdit.editingFinished();
		QApplication::processEvents();
		check(sizeEdit.text() == QStringLiteral("200"), "empty editing-finished restores 200");
		sizeEdit.setText(QStringLiteral("0"));
		emit sizeEdit.editingFinished();
		QApplication::processEvents();
		check(sizeEdit.text() == QStringLiteral("200"), "zero editing-finished restores 200");
	});
	std::puts("PASS performance page composition, captions, defaults, gating and validation");
}

void stageThreshold(QMainWindow &window)
{
	// argv order: below.cpp, exact.cpp, above.cpp with the ini threshold at
	// 1 MiB — one byte below, exactly at, one byte above. The visible effect
	// of the upstream SC_DOCUMENTOPTION_STYLES_NONE: styling never lands.
	auto &below = pageAt(window, 0);
	check(styled(below), "one byte below the threshold keeps syntax styling");
	auto &exact = pageAt(window, 1);
	check(!styled(exact), "exactly at the threshold is large: no syntax styling");
	auto &above = pageAt(window, 2);
	check(!styled(above), "one byte above the threshold is large");
	// The small neighbour is unaffected by the large tabs around it.
	auto &first = pageAt(window, 0);
	check(styled(first), "small neighbour unaffected");
	check(tabs(window).count() == 3, "all three opened");
	std::puts("PASS on-disk byte threshold: below/exact/above");
}

void stageDisabled(QMainWindow &window)
{
	// The restriction disabled in the fixture ini: the same sizes load fully.
	auto &exact = pageAt(window, 0);
	check(styled(exact), "disabled restriction keeps styling at any size");
	std::puts("PASS disabled restriction loads fully featured");
}

void stageGates(QMainWindow &window)
{
	// argv order: large.txt, small.txt — both carry the same first line with
	// 'target' twice, a URL and braces. The large one must suppress the smart
	// highlight, the clickable-link scan and the brace commands.
	auto &large = pageAt(window, 0);
	large.send(SCI_SETSEL, 0, 6); // select 'target'
	settle(400);
	// Smart highlight marks the OTHER occurrences; the selection itself is not an indicator.
	check(ranges(large, SMART).isEmpty(), "smart highlight suppressed in the large file");
	check(ranges(large, URLINDIC).isEmpty(), "clickable link scan suppressed in the large file");
	// The brace commands stay disabled at a brace position — caret after '('.
	const auto *bytes = reinterpret_cast<const char *>(large.send(SCI_GETCHARACTERPOINTER));
	const char *paren = static_cast<const char *>(memchr(bytes, '(', 200));
	check(paren, "fixture carries a paren");
	large.send(SCI_GOTOPOS, paren - bytes + 1);
	QApplication::processEvents();
	settle(300);
	check(!action(window, IDM_SEARCH_GOTOMATCHINGBRACE).isEnabled(), "go to matching brace disabled in large file");

	// Buffer::allowAutoCompletion of the original: typing in the large file
	// never pops the automatic word completion; the small neighbour pops it.
	large.send(SCI_CANCEL);
	large.send(SCI_GOTOPOS, large.send(SCI_GETLENGTH));
	key(large, Qt::Key_T, QStringLiteral("t"));
	key(large, Qt::Key_A, QStringLiteral("a"));
	QApplication::processEvents();
	check(large.send(SCI_AUTOCACTIVE) == 0, "automatic completion suppressed in the large file");
	large.send(SCI_UNDO);
	large.send(SCI_UNDO);

	auto &small = pageAt(window, 1);
	small.send(SCI_SETSEL, 0, 6);
	settle(400);
	check(!ranges(small, SMART).isEmpty(), "smart highlight active in the small neighbour");
	check(!ranges(small, URLINDIC).isEmpty(), "clickable link scan active in the small neighbour");
	small.send(SCI_GOTOPOS, paren - bytes + 1);
	QApplication::processEvents();
	settle(300);
	check(action(window, IDM_SEARCH_GOTOMATCHINGBRACE).isEnabled(), "go to matching brace enabled in small file");
	small.send(SCI_GOTOPOS, small.send(SCI_GETLENGTH));
	key(small, Qt::Key_T, QStringLiteral("t"));
	key(small, Qt::Key_A, QStringLiteral("a"));
	QApplication::processEvents();
	check(small.send(SCI_AUTOCACTIVE) != 0, "automatic completion pops in the small neighbour");
	small.send(SCI_CANCEL);
	std::puts("PASS smart/link/brace/autoc gates per document with an unaffected neighbour");
}

void stageLiveAllow(QMainWindow &window)
{
	// Allowances flipped live in the preferences apply to the already open
	// large document: the URL scan runs where permitted.
	auto &large = pageAt(window, 0);
	check(ranges(large, URLINDIC).isEmpty(), "no hotspots before the allowance");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "performanceAllowClickableLink").setChecked(true);
		QApplication::processEvents();
	});
	settle(400);
	check(!ranges(large, URLINDIC).isEmpty(), "hotspots appear after allowing clickable links live");
	// Withdrawing the allowance cleans the indicators again.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "performanceAllowClickableLink").setChecked(false);
		QApplication::processEvents();
	});
	settle(400);
	check(ranges(large, URLINDIC).isEmpty(), "hotspots cleaned after withdrawing the allowance");
	std::puts("PASS live allowance toggle updates the open large document");
}

void stageClone(QMainWindow &window)
{
	auto &large = pageAt(window, 0);
	check(!styled(large), "large file unstyled before cloning");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(400);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->currentWidget(), "clone view exists");
	auto &second = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(!styled(second), "clone in the second view stays unstyled");
	second.send(SCI_SETSEL, 0, 6);
	settle(400);
	check(ranges(second, SMART).isEmpty() && ranges(second, URLINDIC).isEmpty(), "gates apply in the clone view too");
	std::puts("PASS clone views keep the restriction");
}

void stageReload(QMainWindow &window)
{
	// The driver shrinks large-shrink.txt below the threshold between the two
	// stages; a reload must NOT lift the restriction — the flag is fixed at
	// buffer creation exactly like Buffer::_isLargeFile of the original.
	auto &page = pageAt(window, 0);
	check(!styled(page), "large before the shrink");
	const QString path = fixtureDir() + QStringLiteral("/large-shrink.txt");
	check(QFile::resize(path, 4096), "probe shrinks the fixture below the threshold");
	command(window, IDM_FILE_RELOAD);
	settle(400);
	// A changed-on-disk prompt is legitimate; answer it in the affirmative.
	for (int attempt = 0; attempt < 40 && !styled(page); ++attempt)
	{
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			box->done(QMessageBox::Yes);
		QApplication::processEvents();
		QTest::qWait(30);
		if (!QApplication::activeModalWidget())
			break;
	}
	check(!styled(page), "reload of the shrunk file keeps the restriction");
	std::puts("PASS reload keeps the creation-time large flag");
}

void stageBackup(QMainWindow &window)
{
	// Backup-on-save simple mode: the large file saves without any .bak copy;
	// the small neighbour still gets one.
	const QString dir = fixtureDir();
	auto &large = pageAt(window, 0);
	large.send(SCI_GOTOPOS, 0);
	large.sends(SCI_REPLACESEL, 0, "x");
	command(window, IDM_FILE_SAVE);
	settle(400);
	const QString largeBak = dir + QStringLiteral("/large-backup.txt.bak");
	const QString largeBakDir = dir + QStringLiteral("/nppBackup/large-backup.txt.bak");
	check(!QFile::exists(largeBak) && !QFile::exists(largeBakDir), "no backup copy written for the large file");
	auto &small = pageAt(window, 1);
	small.send(SCI_GOTOPOS, 0);
	small.sends(SCI_REPLACESEL, 0, "x");
	command(window, IDM_FILE_SAVE);
	settle(400);
	const QString smallBak = dir + QStringLiteral("/small-backup.txt.bak");
	const QString smallBakDir = dir + QStringLiteral("/nppBackup/small-backup.txt.bak");
	check(QFile::exists(smallBak) || QFile::exists(smallBakDir), qPrintable("backup copy written for the small file: " + smallBak));
	std::puts("PASS backup-on-save skipped for large files only");
}

void stageHugeWarning(QMainWindow &window)
{
	// The driver passed the 3GiB sparse file. The probe arms the refusal of the
	// warning box before the open arrives: the file must NOT load.
	QTimer::singleShot(0, [] {
		for (int attempt = 0; attempt < 200; ++attempt)
		{
			QApplication::processEvents();
			if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			{
				check(box->objectName() == QStringLiteral("hugeFileWarning"), "the warning box is the huge-file one");
				box->done(QMessageBox::No);
				return;
			}
			QTest::qWait(50);
		}
		qFatal("Performance: huge file warning never appeared");
	});
	// The sparse 3GiB file was passed in argv: the modal warning spins its own
	// event loop, so this probe timer fired while it was open and the armed
	// answer above has just refused it. Nothing may be loaded.
	settle(300);
	check(!QApplication::activeModalWidget(), "warning closed after the refusal");
	auto &page = pageAt(window, 0);
	check(page.send(SCI_GETLENGTH) < (1 << 20), "refused huge file did not load gigabytes");
	std::puts("PASS huge sparse-file warning answered with No: nothing loaded");
}

void stageSeedSize(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
		control<QLineEdit>(dialog, "performanceFileSize").setText(QStringLiteral("7"));
		QApplication::processEvents();
		control<QCheckBox>(dialog, "performanceAllowSmartHilite").setChecked(true);
		control<QCheckBox>(dialog, "performanceSuppress2GB").setChecked(true);
		QApplication::processEvents();
	});
	std::puts("PASS seed for the restart pair");
}

void stageRestart(QMainWindow &window)
{
	preferences(window, [&](QWidget &dialog) {
		check(control<QLineEdit>(dialog, "performanceFileSize").text() == QStringLiteral("7"), "size persisted across restart");
		check(control<QCheckBox>(dialog, "performanceAllowSmartHilite").isChecked(), "allow smart persisted");
		check(control<QCheckBox>(dialog, "performanceSuppress2GB").isChecked(), "suppress persisted");
		check(control<QCheckBox>(dialog, "performanceEnable").isChecked(), "enable persisted");
	});
	Store store;
	check(store.value("Performance/FileSizeMB").toLongLong() == 7, "ini carries the size");
	std::puts("PASS restart persistence");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_PERF_STAGE");
	if (stage == "unit") stageUnit(window);
	else if (stage == "ui") stageUi(window);
	else if (stage == "threshold") stageThreshold(window);
	else if (stage == "disabled") stageDisabled(window);
	else if (stage == "gates") stageGates(window);
	else if (stage == "live-allow") stageLiveAllow(window);
	else if (stage == "clone") stageClone(window);
	else if (stage == "reload") stageReload(window);
	else if (stage == "backup") stageBackup(window);
	else if (stage == "huge-warning") stageHugeWarning(window);
	else if (stage == "seed") stageSeedSize(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("Performance: unknown stage %s", stage.toUtf8().constData());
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
		qFatal("Performance: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
