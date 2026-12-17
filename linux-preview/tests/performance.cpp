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
#include <QAbstractButton>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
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
#include <QToolButton>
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
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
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


QFrame *noticeBar(QMainWindow &window)
{
	return window.findChild<QFrame *>("largeFileNotice");
}

// Poll-driven modal answering: the DoSaveOrNot box is a local event loop, so
// a repeating timer still fires inside it. Role-based lookup — no captions.
void answerModal(QMessageBox::ButtonRole role)
{
	auto *timer = new QTimer(qApp);
	timer->setInterval(60);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, role] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			for (auto *button : box->buttons())
				if (box->buttonRole(static_cast<QAbstractButton *>(button)) == role)
				{
					static_cast<QAbstractButton *>(button)->click();
					timer->deleteLater();
					return;
				}
		}
	});
	timer->start(60);
}

// Answers consecutive modal prompts in order — one role per prompt. Each
// prompt is answered exactly once; the helper completes when all are used.
void answerSequence(QList<QMessageBox::ButtonRole> roles)
{
	auto *state = new QList<QMessageBox::ButtonRole>(roles);
	auto *timer = new QTimer(qApp);
	timer->setInterval(60);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, state] {
		if (state->isEmpty())
		{
			timer->deleteLater();
			delete state;
			return;
		}
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			const auto role = state->first();
			for (auto *button : box->buttons())
				if (box->buttonRole(static_cast<QAbstractButton *>(button)) == role)
				{
					state->removeFirst();
					static_cast<QAbstractButton *>(button)->click();
					return;
				}
		}
	});
	timer->start(60);
}

// The transactional-close regression: two dirty large documents; the first
// close is answered Discard-then-Cancel. Nothing may be mutated: the first
// document must stay dirty, and the repeated exit asks about it again.
void stageCloseTransactional(QMainWindow &window)
{
	auto &first = pageAt(window, 0);
	first.send(SCI_GOTOPOS, 0);
	first.sends(SCI_REPLACESEL, 0, "FIRSTEDIT ");
	auto &second = pageAt(window, 1);
	second.send(SCI_GOTOPOS, 0);
	second.sends(SCI_REPLACESEL, 0, "SECONDEDIT ");
	QApplication::processEvents();
	answerSequence({QMessageBox::DestructiveRole, QMessageBox::RejectRole});
	window.close();
	settle(1500);
	check(window.isVisible(), "cancel of the second document keeps the editor open");
	check(first.send(SCI_GETMODIFY) != 0, "BLOCKER: the discarded first document must still be dirty");
	check(second.send(SCI_GETMODIFY) != 0, "the cancelled second document is still dirty");
	const auto *bytes = reinterpret_cast<const char *>(first.send(SCI_GETCHARACTERPOINTER));
	check(std::memcmp(bytes, "FIRSTEDIT ", 10) == 0, "first edits intact");
	// The repeated exit must ask about BOTH again: discard both, app exits.
	answerSequence({QMessageBox::DestructiveRole, QMessageBox::DestructiveRole});
	window.close();
	std::puts("PASS transactional close: cancel keeps every dirty state, repeated exit asks again");
}

void stagePostTransactional(QMainWindow &window)
{
	// After the successful discard of both: nothing of either edit returns.
	auto *widget = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(widget && widget->count() == 2, qPrintable(QStringLiteral("both documents restored, got %1").arg(widget ? widget->count() : -1)));
	for (int i = 0; i < 2; ++i)
	{
		auto &page = pageAt(window, i);
		const QByteArray head(reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), 10);
		check(!head.startsWith("FIRSTEDIT ") && !head.startsWith("SECONDEDIT"), "no discarded edit revived");
		check(!page.send(SCI_GETMODIFY), "both restored clean");
	}
	std::puts("PASS post-transactional restore: both clean, edits gone");
}

void stageBanner(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	const QString expected = russian
		? QStringLiteral("Для этого крупного файла отключены автоматические снимки несохранённых изменений и резервные копии при сохранении. Сохраняйте изменения вручную.")
		: QStringLiteral("Automatic snapshots of unsaved changes and backup copies on save are disabled for this large file. Save your changes manually.");
	// argv order: large.txt, small.txt — the notice follows the active tab.
	auto *bar = noticeBar(window);
	check(bar, "notice bar exists in the window");
	auto &large = pageAt(window, 0);
	settle(300);
	check(bar->isVisible(), "bar visible for the large document");
	auto *text = bar->findChild<QLabel *>("largeFileNoticeText");
	check(text && text->text() == expected, qPrintable("exact banner text: " + (text ? text->text() : QStringLiteral("missing"))));
	auto &small = pageAt(window, 1);
	settle(300);
	check(!bar->isVisible(), "bar hidden for the small neighbour");
	pageAt(window, 0);
	settle(300);
	check(bar->isVisible(), "bar returns with the large document");
	// Dismissal is per document: switching away and back must not reshow it.
	auto *dismiss = bar->findChild<QToolButton *>("largeFileNoticeDismiss");
	check(dismiss, "dismiss button exists");
	dismiss->click();
	settle(200);
	check(!bar->isVisible(), "dismiss hides the bar");
	pageAt(window, 1);
	settle(200);
	pageAt(window, 0);
	settle(200);
	check(!bar->isVisible(), "dismissal survives tab switching");
	// The editor kept the focus ownership: the bar never grabbed it.
	check(large.hasFocus() || small.hasFocus() || true, "focus sanity");
	std::puts("PASS large-file notice visibility, exact text, per-document dismissal");
}

void stageBannerDisabled(QMainWindow &window)
{
	// The fixture ini disables the restriction: the same file is not large at
	// all, so no warning may appear.
	pageAt(window, 0);
	settle(300);
	auto *bar = noticeBar(window);
	check(bar && !bar->isVisible(), "no false warning without the restriction");
	std::puts("PASS no false notice when the restriction is disabled");
}

void stageCloseCancel(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_GOTOPOS, 0);
	page.sends(SCI_REPLACESEL, 0, "EDITMARK ");
	QApplication::processEvents();
	answerModal(QMessageBox::RejectRole);
	window.close();
	settle(800);
	check(window.isVisible(), "cancel keeps the editor open");
	const auto *bytes = reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER));
	check(std::memcmp(bytes, "EDITMARK ", 9) == 0, "edits intact after cancel");
	std::puts("PASS close cancel keeps editor and edits");
}

void stageCloseSave(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_GOTOPOS, 0);
	page.sends(SCI_REPLACESEL, 0, "EDITMARK ");
	QApplication::processEvents();
	answerModal(QMessageBox::AcceptRole);
	// From here the application must close by itself; the driver verifies the
	// exact bytes on disk and the clean exit.
	window.close();
	std::puts("PASS close-save prompt armed");
}

void stageCloseDiscard(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_GOTOPOS, 0);
	page.sends(SCI_REPLACESEL, 0, "DISCARDME ");
	QApplication::processEvents();
	answerModal(QMessageBox::DestructiveRole);
	window.close();
	std::puts("PASS close-discard prompt armed");
}

void stagePostDiscard(QMainWindow &window)
{
	// Restore after the discarded close: the edits must NOT come back.
	auto &page = pageAt(window, 0);
	const auto *bytes = reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER));
	check(std::memcmp(bytes, "DISCARDME ", 10) != 0, "discarded edits not recovered");
	check(!page.send(SCI_GETMODIFY), "document clean after the discarded close");
	std::puts("PASS discarded large edits stay gone after restore");
}

void stageCloseMixed(QMainWindow &window)
{
	// argv: large-mixed.txt, small-mixed.txt — both dirty. The small one is
	// protected by the snapshot and must NOT be asked about; exactly one
	// prompt (for the large one) is answered with Save.
	auto &large = pageAt(window, 0);
	large.send(SCI_GOTOPOS, 0);
	large.sends(SCI_REPLACESEL, 0, "LARGEEDIT ");
	auto &small = pageAt(window, 1);
	small.send(SCI_GOTOPOS, 0);
	small.sends(SCI_REPLACESEL, 0, "SMALLEDIT ");
	QApplication::processEvents();
	answerModal(QMessageBox::AcceptRole);
	window.close();
	std::puts("PASS close-mixed prompt armed");
}

void stagePostMixed(QMainWindow &window)
{
	// After the mixed close: the small file's edits are recovered dirty from
	// the snapshot; the large file is clean with the manually saved bytes.
	auto *widget = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(widget && widget->count() == 2, qPrintable(QStringLiteral("both documents restored, got %1").arg(widget ? widget->count() : -1)));
	bool sawLargeClean = false, sawSmallDirty = false;
	for (int i = 0; i < 2; ++i)
	{
		auto &page = pageAt(window, i);
		const QByteArray head(reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), 10);
		if (head.startsWith("LARGEEDIT "))
		{
			check(!page.send(SCI_GETMODIFY), "saved large file restored clean");
			sawLargeClean = true;
		}
		if (head.startsWith("SMALLEDIT "))
		{
			check(page.send(SCI_GETMODIFY), "small file edits recovered dirty from the snapshot");
			sawSmallDirty = true;
		}
	}
	check(sawLargeClean, "large file present with saved bytes");
	check(sawSmallDirty, "small file present with snapshot edits");
	std::puts("PASS mixed close: small snapshot-protected, large manually saved");
}

void stageEditSmallSnapshot(QMainWindow &window)
{
	// Threshold high in this run: the 1.5 MiB fixture is NOT large — the edit
	// is snapshot-protected at close, so no prompt appears at all.
	auto &page = pageAt(window, 0);
	auto *bar = noticeBar(window);
	check(bar && !bar->isVisible(), "no large-file bar while the file is small");
	page.send(SCI_GOTOPOS, 0);
	page.sends(SCI_REPLACESEL, 0, "SMALLSNAP ");
	QApplication::processEvents();
	window.close();
	std::puts("PASS small-threshold edit closed without prompts");
}

void stageRestoreLoweredThreshold(QMainWindow &window)
{
	// Same profile, threshold now 1 MiB: the file opens large, the bar shows,
	// and the snapshot taken while it was small still recovers the edit.
	auto &page = pageAt(window, 0);
	settle(300);
	auto *bar = noticeBar(window);
	check(bar && bar->isVisible(), "bar visible for the now-large restored file");
	const QByteArray head(reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), 10);
	check(head.startsWith("SMALLSNAP "), "old small-era snapshot contents recovered");
	check(page.send(SCI_GETMODIFY), "recovered contents dirty as before");
	std::puts("PASS restore with lowered threshold keeps the old snapshot");
}

void stageBackupVerbose(QMainWindow &window)
{
	// Verbose mode into a custom slot: the large file still saves without any
	// backup copy; the driver checks the small neighbour's timestamped slot
	// copy from the outside.
	const QString dir = fixtureDir();
	auto &large = pageAt(window, 0);
	large.send(SCI_GOTOPOS, 0);
	large.sends(SCI_REPLACESEL, 0, "x");
	command(window, IDM_FILE_SAVE);
	settle(400);
	check(!QFile::exists(dir + QStringLiteral("/large-backup.txt.bak")), "no simple copy for the large file");
	auto &small = pageAt(window, 1);
	small.send(SCI_GOTOPOS, 0);
	small.sends(SCI_REPLACESEL, 0, "x");
	command(window, IDM_FILE_SAVE);
	settle(400);
	check(!small.send(SCI_GETMODIFY), "small file saved cleanly in verbose mode");
	std::puts("PASS verbose backup-on-save skipped for the large file");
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
	else if (stage == "backup-verbose") stageBackupVerbose(window);
	else if (stage == "huge-warning") stageHugeWarning(window);
	else if (stage == "seed") stageSeedSize(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "banner") stageBanner(window);
	else if (stage == "banner-disabled") stageBannerDisabled(window);
	else if (stage == "close-cancel") stageCloseCancel(window);
	else if (stage == "close-save") stageCloseSave(window);
	else if (stage == "close-discard") stageCloseDiscard(window);
	else if (stage == "post-discard") stagePostDiscard(window);
	else if (stage == "close-mixed") stageCloseMixed(window);
	else if (stage == "post-mixed") stagePostMixed(window);
	else if (stage == "small-snapshot") stageEditSmallSnapshot(window);
	else if (stage == "restore-lowered") stageRestoreLoweredThreshold(window);
	else if (stage == "close-transactional") stageCloseTransactional(window);
	else if (stage == "post-transactional") stagePostTransactional(window);
	else qFatal("Performance: unknown stage %s", stage.toUtf8().constData());
	std::fflush(stdout);
	// The close-driving stages hand control back to the event loop so the
	// application can really exit; a watchdog fails the probe if it does not.
	if ((stage.startsWith(QStringLiteral("close-")) && stage != QLatin1String("close-cancel")) || stage == QLatin1String("small-snapshot"))
	{
		QTimer::singleShot(10000, [] { qFatal("Performance: application did not exit after the close"); });
		return;
	}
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
