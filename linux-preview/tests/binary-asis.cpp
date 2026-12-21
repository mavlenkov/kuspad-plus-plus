#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMainWindow>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QtTest/QTest>
#include <cstdio>
#include <functional>
#include <unistd.h>

// The refined first-release policy: a Save As (including Ctrl+S of an untitled
// document) is no dead end for invalid UTF-8 bytes — after an explicit warning
// the exact current bytes may be written as they are. The regular save of a
// named file, Save a Copy and the automatic backup keep the plain refusal.
// Everything here uses synthetic data produced by the real MIME Tools decode.
namespace {
void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("binary-asis: %s", message);
}

const QByteArray payload()
{
	return QByteArray::fromHex("feff0025504446000102ff1000746573742020");
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

QByteArray diskBytes(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return file.readAll();
}

void settle(int ms = 30)
{
	for (int spin = 0; spin < ms; ++spin)
	{
		QCoreApplication::processEvents();
		usleep(10000);
	}
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return *item;
	qFatal("binary-asis: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	if (!item.isEnabled())
		qFatal("binary-asis: disabled command %d", id);
	item.trigger();
	settle();
}

QMenu *mimeMenu(QMainWindow &window)
{
	for (QMenu *menu : window.menuBar()->findChildren<QMenu *>())
		if (menu->title().contains(QLatin1String("MIME")))
			return menu;
	return nullptr;
}

void mimeDecode(QMainWindow &window)
{
	auto *menu = mimeMenu(window);
	check(menu, "MIME Tools menu missing");
	for (auto *item : menu->actions())
		if (item->text().contains(QLatin1String("Base64 Decode")) && !item->text().contains(QLatin1String("strict")) && !item->text().contains(QLatin1String("line")))
		{
			item->trigger();
			settle();
			return;
		}
	check(false, "Base64 Decode action missing");
}

// Auto-accepts the single-button error boxes that follow a refused write and
// records every accepted text — the scenarios assert the exact refusal reason
// reached the user instead of trusting the absence of the file alone.
QTimer *autoAcceptErrors(QMainWindow &window, QStringList &accepted)
{
	auto *timer = new QTimer(&window);
	QObject::connect(timer, &QTimer::timeout, [&accepted] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget))
				if (box->isModal() && box->isVisible() && box->buttons().size() == 1)
				{
					accepted << box->text();
					box->buttons().first()->click();
				}
	});
	timer->start(40);
	return timer;
}

void drainModals(int spins)
{
	for (int spin = 0; spin < spins; ++spin)
	{
		QCoreApplication::processEvents();
		usleep(20000);
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget))
				if (box->isModal() && box->isVisible())
				{
					box->accept();
				}
	}
}

// Answers the next modal message box by clicking the button whose caption
// matches, or by rejecting the dialog when the caption is empty (the Escape
// and window-close path — cancel is the default). Returns what happened.
struct Answer
{
	explicit Answer(QString caption) : wanted(std::move(caption)) {}
	QString wanted;
	bool saw = false;
	QStringList captions;
	QString text;
	QString title;
};
void answerNextDialog(QMainWindow &window, Answer &answer)
{
	QTimer::singleShot(150, [&window, &answer] {
		for (int spin = 0; spin < 100 && !answer.saw; ++spin)
		{
			QCoreApplication::processEvents();
			usleep(20000);
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(widget))
					if (box->isModal() && box->isVisible())
					{
						answer.saw = true;
						answer.text = box->text();
						answer.title = box->windowTitle();
						for (auto *button : box->buttons())
							answer.captions << button->text();
						if (answer.wanted.isEmpty())
							box->reject();
						else
						{
							bool clicked = false;
							for (auto *button : box->buttons())
								if (button->text() == answer.wanted)
								{
									button->click();
									clicked = true;
									break;
								}
							if (!clicked)
								qFatal("binary-asis: wanted button missing, have %s", qPrintable(answer.captions.join('|')));
						}
						break;
					}
		}
	});
}

// Polls for the warning dialog, runs the interference exactly once while it is
// open, and only afterwards clicks the write button — the write then provably
// happens after the interference.
void interfereThenClick(QMainWindow &window, const QString &writeCaption, const std::function<void()> &interfere, bool *saw)
{
	QTimer::singleShot(150, [&window, writeCaption, interfere, saw] {
		bool disturbed = false;
		for (int spin = 0; spin < 140; ++spin)
		{
			QCoreApplication::processEvents();
			usleep(20000);
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(widget))
					if (box->isModal() && box->isVisible())
					{
						*saw = true;
						if (!disturbed)
						{
							disturbed = true;
								interfere();
							break;
						}
							for (auto *button : box->buttons())
							if (button->text() == writeCaption)
							{
								button->click();
								return;
							}
						qFatal("binary-asis: write button missing in the interference dialog");
					}
		}
	});
}

void saveAsTo(QMainWindow &window, const QString &name)
{
	QTimer::singleShot(0, [name] {
		// Type the name into the file-name line edit exactly like a user:
		// selectFile races the dialog's initial seed restore on save dialogs,
		// while the line edit is what accept() actually reads. The directory is
		// the seeded initial one — the case working directory here.
		for (int spin = 0; spin < 100; ++spin)
		{
			QCoreApplication::processEvents();
			usleep(20000);
			auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
			if (!dialog)
				continue;
			auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
			if (!edit)
			{
				const auto edits = dialog->findChildren<QLineEdit *>();
				if (!edits.isEmpty())
					edit = edits.first();
			}
			if (!edit)
				continue;
			if (!edit->isVisible())
				continue;
			edit->setFocus();
			edit->selectAll();
			edit->setText(name);
			QCoreApplication::processEvents();
			usleep(20000);
			QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
			return;
		}
		qFatal("binary-asis: save-as dialog did not appear");
	});
	command(window, IDM_FILE_SAVEAS);
}

ScintillaEditBase *freshEmptyTab(QMainWindow &window)
{
	// After a clone exists the new tab may land in either view: find the empty
	// editor across all tab widgets instead of trusting one widget's current.
	for (auto *view : window.findChildren<QTabWidget *>())
		for (int i = 0; i < view->count(); ++i)
			if (auto *peer = qobject_cast<ScintillaEditBase *>(view->widget(i)))
				if (peer->send(SCI_GETLENGTH) == 0)
					return peer;
	return nullptr;
}

void decodePayloadInto(QMainWindow &window, ScintillaEditBase &page)
{
	page.send(SCI_SETREADONLY, 0);
	page.send(SCI_SETTARGETSTART, 0);
	page.send(SCI_SETTARGETEND, page.send(SCI_GETLENGTH));
	const QByteArray encoded = "/v8AJVBERgABAv8QAHRlc3QgIA==";
	page.send(SCI_REPLACETARGET, static_cast<uptr_t>(encoded.size()), reinterpret_cast<sptr_t>(encoded.constData()));
	page.send(SCI_SETSEL, 0, page.send(SCI_GETLENGTH));
	mimeDecode(window);
	check(contents(page) == payload(), "MIME Tools decode did not produce the exact synthetic payload");
	check(contents(page).contains('\xFE'), "payload carries invalid UTF-8 bytes");
	check(contents(page).contains('\0'), "payload carries NUL bytes");
}

QString expectedWrite(const QByteArray &ui)
{
	return ui == "russian" ? QString::fromUtf8("Сохранить как есть") : QStringLiteral("Save as is");
}
QString expectedCancel(const QByteArray &ui)
{
	return ui == "russian" ? QString::fromUtf8("Отмена") : QStringLiteral("Cancel");
}

QString expectedChanged(const QByteArray &ui)
{
	return ui == "russian" ? QString::fromUtf8("Документ изменился, пока был открыт вопрос")
		: QStringLiteral("The document changed while the question was open");
}

// Drives the warning with real key events from inside the nested event loops:
// the Save As chain runs synchronously inside the menu trigger, so the linear
// probe regains control only after the dialog closes — exactly why the keys
// must be delivered by a pre-scheduled watcher. The watcher records where the
// focus and the default actually sit once the dialog had time to settle (like
// a user reading it), without ever focusing anything by hand.
struct KeyTrial
{
	bool saw = false;
	bool focusWasCancel = false;
	bool focusWasWrite = false;
	bool cancelWasDefault = false;
	bool writeWasDefault = false;
	bool tabMovedToWrite = false;
	bool writeArmedByTab = false;
	bool acted = false;
};
// Repeating-timer keyboard watcher, exactly the shape the save-asis-focus
// probe proved: the one-shot linear poll it replaces could exhaust its spin
// budget before the nested warning even appeared and then stop forever —
// every tick here is non-blocking, so the watcher keeps scanning however
// late the dialog shows up, acts exactly once, and fails loudly at a finite
// deadline instead of falling silent (the outer trial checks never see a
// watcher that simply gave up).
class KeyTrialWatcher : public QObject
{
public:
	KeyTrialWatcher(const QByteArray &ui, KeyTrial &trial, bool tabFirst)
		: ui(ui), trial(&trial), tabFirst(tabFirst)
	{
		timer.setInterval(50);
		connect(&timer, &QTimer::timeout, this, &KeyTrialWatcher::tick);
		timer.start();
	}

private:
	void tick()
	{
		// Finite deadline: 15 s at 50 ms ticks covers even a loaded full-suite
		// machine; missing it is a product or harness defect, not a slow dialog.
		if (++ticks > 300)
			qFatal("binary-asis: keyboard trial deadline — the warning never appeared or the key was never delivered");
		for (auto *widget : QApplication::topLevelWidgets())
		{
			auto *box = qobject_cast<QMessageBox *>(widget);
			if (!box || !box->isModal() || !box->isVisible() || box->buttons().size() != 2)
				continue;
			QPushButton *write = nullptr;
			QPushButton *cancel = nullptr;
			for (auto *button : box->buttons())
				if (auto *push = qobject_cast<QPushButton *>(button))
				{
					if (push->text() == expectedWrite(ui))
						write = push;
					if (push->text() == expectedCancel(ui))
						cancel = push;
				}
			if (!write || !cancel)
			{
				QStringList have;
				for (auto *button : box->buttons())
					have << button->text();
				qFatal("binary-asis: unexpected two-button dialog during the keyboard trial: %s | %s | %s",
					qPrintable(box->windowTitle()), qPrintable(box->text().left(80)), qPrintable(have.join('|')));
			}
			if (++visibleSpins < 8)
				return;
			if (!trial->saw)
			{
				trial->saw = true;
				QWidget *focus = QApplication::focusWidget();
				trial->focusWasCancel = focus == cancel;
				trial->focusWasWrite = focus == write;
				trial->cancelWasDefault = cancel->isDefault();
				trial->writeWasDefault = write->isDefault();
			}
			if (visibleSpins < 10 || trial->acted)
				return;
			if (tabFirst)
			{
				QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
				for (int spin = 0; spin < 20; ++spin) { QCoreApplication::processEvents(); usleep(10000); }
				trial->tabMovedToWrite = QApplication::focusWidget() == write;
				trial->writeArmedByTab = write->isDefault();
				QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
			}
			else
				QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
			trial->acted = true;
			timer.stop();
			return;
		}
	}

	QByteArray ui;
	KeyTrial *trial;
	bool tabFirst;
	QTimer timer;
	int ticks = 0;
	int visibleSpins = 0;
};

void verify(QMainWindow &window, QTabWidget &tabs)
{
	const QByteArray ui = qgetenv("NPP_UI_LANGUAGE");
	check(ui == "english" || ui == "russian", "interface language env missing");
	auto *page = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(page, "fixture tab open");

	// --- Scenario 1: new document, MIME Tools binary, cancel keeps everything.
	command(window, IDM_FILE_NEW);
	settle();
	auto *binary = freshEmptyTab(window);
	check(binary && binary != page, "new document tab");
	decodePayloadInto(window, *binary);
	const QString target = QDir::current().filePath("decoded.pdf");
	const QByteArray undoProbeBefore = contents(*binary);

	const QString untitledCaption = tabs.tabText(tabs.currentIndex());
	// In one interface language the cancel coverage is the explicit button, in
	// the other the reject path shared by Escape and the window close.
	Answer cancel{ui == "russian" ? QString() : expectedCancel(ui)};
	answerNextDialog(window, cancel);
	saveAsTo(window, "decoded.pdf");
	for (int spin = 0; spin < 60 && !cancel.saw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(cancel.saw, "warning shown for the invalid Save As bytes");
	check(cancel.text.contains("UTF-8"), "warning text names UTF-8");
	check(cancel.text.length() > 60, "warning explains the outcome");
	check(cancel.captions.contains(expectedWrite(ui)), "write-as-is button caption localized");
	check(cancel.captions.contains(expectedCancel(ui)), "cancel button caption localized");
	check(cancel.captions.size() == 2, "exactly the two explicit choice buttons");
	check(!QFile::exists(target), "cancel wrote nothing");
	check(binary->send(SCI_GETMODIFY), "tab still dirty after cancel");
	check(contents(*binary) == undoProbeBefore, "buffer bytes intact after cancel");
	check(tabs.tabText(tabs.currentIndex()) == untitledCaption, "untitled path unchanged after cancel");

	// --- Scenario 5: regular save of a named file and Save a Copy never ask.
	// The named fixture tab holds valid text; add the binary payload, then
	// Ctrl+S must show the plain refusal — no as-is choice.
	tabs.setCurrentIndex(0);
	settle();
	auto *named = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(named && contents(*named).contains("plain fixture"), "named fixture tab");
	named->send(SCI_GOTOPOS, named->send(SCI_GETLENGTH));
	named->send(SCI_SETSEL, named->send(SCI_GETLENGTH), named->send(SCI_GETLENGTH));
	const QByteArray encoded = "/v8AJVBERgABAv8QAHRlc3QgIA==";
	named->sends(SCI_REPLACESEL, 0, encoded.constData());
	named->send(SCI_SETSEL, named->send(SCI_GETLENGTH) - encoded.size(), named->send(SCI_GETLENGTH));
	mimeDecode(window);
	check(contents(*named).contains('\xFE'), "named fixture carries invalid bytes");
	const QString namedPath = QDir::current().filePath("plain.txt");
	const QByteArray namedBefore = diskBytes(namedPath);
	Answer refusal{QString()};
	// Whatever appears: it must be the one-button refusal, not the two-button choice.
	answerNextDialog(window, refusal);
	command(window, IDM_FILE_SAVE);
	for (int spin = 0; spin < 80 && !refusal.saw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(refusal.saw, "regular save of a named file shows the refusal");
	check(!refusal.captions.contains(expectedWrite(ui)), "regular save wrongly offers the as-is bypass");
	check(refusal.captions.size() == 1, "refusal is a single acknowledgment, not a choice");
	check(diskBytes(namedPath) == namedBefore, "named file bytes intact after the refusal");
	check(named->send(SCI_GETMODIFY), "named tab keeps its changes after the refusal");
	std::puts("PASS regular save of a named file keeps the plain refusal");
	std::fflush(stdout);

	// Save a Copy: same refusal, never the question.
	Answer copyRefusal{QString()};
	answerNextDialog(window, copyRefusal);
	QTimer::singleShot(0, [] {
		for (int spin = 0; spin < 100; ++spin)
		{
			QCoreApplication::processEvents();
			usleep(20000);
			if (auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget()))
			{
				if (auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
				{
					edit->setText("copy.bin");
					QCoreApplication::processEvents();
					QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
					return;
				}
			}
		}
		qFatal("binary-asis: copy dialog did not appear");
	});
	command(window, IDM_FILE_SAVECOPYAS);
	for (int spin = 0; spin < 100 && !copyRefusal.saw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(copyRefusal.saw, "save a copy shows the refusal");
	check(!copyRefusal.captions.contains(expectedWrite(ui)), "save a copy wrongly offers the as-is bypass");
	check(!QFile::exists(QDir::current().filePath("copy.bin")), "refused copy wrote bytes");
	std::puts("PASS save a copy keeps the plain refusal");
	std::fflush(stdout);

	// --- Scenario 6: valid text Save As never asks.
	command(window, IDM_FILE_NEW);
	settle();
	auto *valid = freshEmptyTab(window);
	check(valid, "valid tab");
	const QByteArray plainText = "ordinary valid UTF-8 text \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82\n";
	valid->sends(SCI_ADDTEXT, static_cast<uptr_t>(plainText.size()), plainText.constData());
	bool unexpectedQuestion = false;
	QTimer::singleShot(150, [&unexpectedQuestion] {
		for (int spin = 0; spin < 40; ++spin)
		{
			QCoreApplication::processEvents();
			usleep(20000);
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(widget))
					if (box->isModal() && box->isVisible())
					{
						unexpectedQuestion = true;
						box->reject();
					}
		}
	});
	saveAsTo(window, "valid.txt");
	settle(80);
	check(!unexpectedQuestion, "valid text Save As showed the warning");
	check(diskBytes(QDir::current().filePath("valid.txt")) == plainText, "valid text saved incorrectly");
	std::puts("PASS valid text Save As never asks and writes normally");
	std::fflush(stdout);

	// --- Scenario 2: accept writes the exact bytes through the real dialog.
	// The document is cloned into the other view first: the Save As semantics
	// is the shared one — the path switch and the clean state reach the clone.
	int binaryIndex = -1;
	for (int i = 0; i < tabs.count(); ++i)
		if (tabs.widget(i) == binary) { binaryIndex = i; break; }
	check(binaryIndex >= 0, "binary tab still present in the main view");
	tabs.setCurrentIndex(binaryIndex);
	settle();
	for (auto *candidate : window.findChildren<QAction *>())
		if (candidate->data().toInt() == IDM_VIEW_CLONE_TO_ANOTHER_VIEW) { candidate->trigger(); break; }
	settle();
	int cloneCount = 0;
	for (auto *view : window.findChildren<QTabWidget *>())
		for (int i = 0; i < view->count(); ++i)
			if (auto *peer = qobject_cast<ScintillaEditBase *>(view->widget(i)))
				if (contents(*peer) == payload())
					++cloneCount;
	check(cloneCount == 2, "clone of the binary document missing in the second view");
	Answer write{expectedWrite(ui)};
	answerNextDialog(window, write);
	saveAsTo(window, "decoded.pdf");
	for (int spin = 0; spin < 80 && !write.saw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(write.saw, "warning shown again on the second Save As — explicit choice every time");
	settle(60);
	if (!QFile::exists(target))
	{
		QString stuck;
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget))
				if (box->isVisible())
					stuck = box->windowTitle() + " / " + box->text() + " / " + box->informativeText();
		QStringList listing;
		for (const auto &entry : QDir::current().entryInfoList(QDir::Files))
			listing << entry.fileName() + "=" + QByteArray::number(entry.size());
		qFatal("binary-asis: accepted as-is write did not create the target; stuck dialog: %s; cwd files: %s",
			qPrintable(stuck), qPrintable(listing.join(',')));
	}
	const QByteArray written = diskBytes(target);
	check(written == payload(), "written bytes differ from the exact Scintilla buffer");
	check(written.size() == payload().size(), "written length exact — no trimming or truncation");
	check(written.endsWith("  "), "trailing spaces preserved");
	check(!written.startsWith("\xEF\xBB\xBF"), "no BOM prepended to the raw bytes");
	check(!binary->send(SCI_GETMODIFY), "tab clean after the successful write");
	check(tabs.tabText(tabs.currentIndex()).contains("decoded.pdf"), "tab took the saved path");
	check(contents(*binary) == payload(), "no transcoding or re-reading after the write");
	// The clone shares the clean saved state: same path, no dirty peer.
	int cleanPeers = 0;
	for (auto *view : window.findChildren<QTabWidget *>())
		for (int i = 0; i < view->count(); ++i)
			if (auto *peer = qobject_cast<ScintillaEditBase *>(view->widget(i)))
				if (contents(*peer) == payload() && !peer->send(SCI_GETMODIFY) && view->tabText(i).contains("decoded.pdf"))
					++cleanPeers;
	check(cleanPeers == 2, "clone did not share the clean saved path state");
	// Undo survives the save: the decode itself is undoable afterwards.
	binary->send(SCI_UNDO);
	check(contents(*binary) != payload(), "undo after the as-is save reverts the decode");
	binary->send(SCI_REDO);
	check(contents(*binary) == payload(), "redo restores the payload");
	// A successful save makes the document dirty only through the redo above;
	// save again without questions? No — the redo dirtied it, so leave it.
	std::puts("PASS as-is write: cancel then accept, exact bytes, undo survives");
	std::fflush(stdout);

	QStringList acceptedErrors;
	auto *autoErrors = autoAcceptErrors(window, acceptedErrors);
	// --- Scenario 3: target appears while the warning is open — never overwritten.
	command(window, IDM_FILE_NEW);
	settle();
	auto *race = freshEmptyTab(window);
	check(race, "race tab");
	decodePayloadInto(window, *race);
	const QString raceTarget = QDir::current().filePath("race.bin");
	const QByteArray foreign("foreign bytes written during the warning");
	bool raceSaw = false;
	interfereThenClick(window, expectedWrite(ui), [&raceTarget, &foreign] {
		// The warning is already modal: an outside writer claims the target.
		QFile out(raceTarget);
		if (out.open(QIODevice::WriteOnly))
		{
			out.write(foreign);
			out.close();
		}
	}, &raceSaw);
	saveAsTo(window, "race.bin");
	for (int spin = 0; spin < 100 && !raceSaw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(raceSaw, "race warning shown");
	// The failure error box may follow; drain any modal dialog.
	drainModals(80);
	check(diskBytes(raceTarget) == foreign, "target created during the warning was overwritten");
	check(race->send(SCI_GETMODIFY), "race tab keeps its changes after the refused overwrite");
	check(contents(*race) == payload(), "buffer bytes changed by the refused overwrite");
	std::puts("PASS target appearing during the warning is never overwritten");
	std::fflush(stdout);

	// --- Scenario 4: content change during the warning aborts the write.
	auto *shift = race;
	const QString shiftTarget = QDir::current().filePath("shift.bin");
	bool shiftSaw = false;
	interfereThenClick(window, expectedWrite(ui), [shift] {
		shift->send(SCI_GOTOPOS, shift->send(SCI_GETLENGTH));
		shift->sends(SCI_ADDTEXT, 1, "x");
	}, &shiftSaw);
	saveAsTo(window, "shift.bin");
	for (int spin = 0; spin < 100 && !shiftSaw; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(shiftSaw, "shift warning shown");
	drainModals(80);
	check(!QFile::exists(shiftTarget), "content change during the warning still wrote the file");
	// The exact edited bytes survive untouched: payload plus the one byte added
	// while the question was open, still dirty, and the edit stays undoable.
	const QByteArray shifted = payload() + "x";
	check(contents(*shift) == shifted, "exact edited bytes differ after the aborted write");
	check(shift->send(SCI_GETMODIFY), "shift tab lost its dirty state after the aborted write");
	shift->send(SCI_UNDO);
	check(contents(*shift) == payload(), "undo after the aborted write does not revert the edit");
	shift->send(SCI_REDO);
	check(contents(*shift) == shifted, "redo after the aborted write does not restore the edit");
	autoErrors->stop();
	autoErrors->deleteLater();
	// The refusal is not silent: the exact localized save-asis.changed reason
	// reached the user in the error box that followed the click.
	bool sawChanged = false;
	for (const auto &text : acceptedErrors)
		if (text.contains(expectedChanged(ui)))
			sawChanged = true;
	check(sawChanged, "save-asis.changed message never reached the user");
	std::puts("PASS content change during the warning aborts the write — exact bytes, dirty, undo, message");
	std::fflush(stdout);

	// --- Scenario 7: the .432 acceptance hazard — Enter without any manual
	// focusing must cancel, never write. One throwaway document survives every
	// iteration because cancel changes nothing, so the save-as question is
	// asked afresh each time exactly like the repeated acceptance trials.
	command(window, IDM_FILE_NEW);
	settle();
	auto *keydoc = freshEmptyTab(window);
	check(keydoc, "keyboard regression tab");
	decodePayloadInto(window, *keydoc);
	const QString keyTarget = QDir::current().filePath("enter.pdf");
	for (int iter = 0; iter < 4; ++iter)
	{
		KeyTrial trial;
		KeyTrialWatcher watcher(ui, trial, false);
		saveAsTo(window, "enter.pdf");
		for (int spin = 0; spin < 950 && !trial.acted; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
		check(trial.saw, "keyboard warning shown");
		check(trial.acted, "keyboard watcher never delivered Enter");
		check(trial.focusWasCancel, "initial keyboard focus is not the cancel button");
		check(!trial.focusWasWrite, "initial keyboard focus wrongly on the write button");
		check(trial.cancelWasDefault, "cancel is not the default button");
		check(!trial.writeWasDefault, "write button wrongly the default");
		check(!QFile::exists(keyTarget), "Enter without any focus movement wrote the file");
		check(keydoc->send(SCI_GETMODIFY), "tab lost its dirty state after the Enter cancel");
		check(contents(*keydoc) == payload(), "buffer bytes changed by the Enter cancel");
	}
	std::puts("PASS Enter without focus movement cancels — repeated trials");
	std::fflush(stdout);

	// --- Scenario 8: deliberate keyboard navigation still reaches the write
	// button — Tab arms it through the standard autoDefault mechanism and
	// Enter then writes the exact bytes as the conscious choice.
	KeyTrial tabbed;
	KeyTrialWatcher watcher(ui, tabbed, true);
	saveAsTo(window, "enter.pdf");
	for (int spin = 0; spin < 950 && !tabbed.acted; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	check(tabbed.saw, "tab-write warning shown");
	check(tabbed.acted, "tab-write watcher never acted");
	check(tabbed.focusWasCancel, "tab-write initial focus is not cancel");
	check(tabbed.tabMovedToWrite, "Tab did not move focus to the write button");
	check(tabbed.writeArmedByTab, "conscious navigation did not arm the write button");
	check(QFile::exists(keyTarget), "conscious Tab+Enter write produced no file");
	check(diskBytes(keyTarget) == payload(), "conscious keyboard write bytes differ");
	check(!keydoc->send(SCI_GETMODIFY), "tab dirty after the conscious keyboard write");
	check(contents(*keydoc) == payload(), "conscious keyboard write altered the buffer");
	std::puts("PASS deliberate Tab navigation arms and Enter writes the exact bytes");
	std::fflush(stdout);

	std::puts("PASS binary-asis: all scenarios");
	std::fflush(stdout);
	std::fflush(stderr);
	QTimer::singleShot(0, qApp, &QCoreApplication::quit);
	QTimer::singleShot(4000, [] { ::_exit(0); });
}

void run()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			window = main;
	check(window, "real preview window");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() >= 1, "fixture document open");
	verify(*window, *tabs);
}
void schedule() { QTimer::singleShot(3000, run); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
