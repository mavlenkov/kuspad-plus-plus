// Regression probe for the .432 acceptance data loss: in the Save As as-is
// warning a bare Enter — no mouse movement, no manual focusing — sometimes
// wrote the file because activation handed the initial focus to the write
// button and autoDefault made it the Enter target. Driven here through the
// real application menu with synthetic invalid-UTF-8 bytes produced by the
// real MIME Tools decode, under the platform theme the harness selects
// (native KDE KFileWidget in the kde mode, the standard Qt dialog otherwise).
// Every key is delivered by QTest exactly like the acceptance trials, and
// nothing in this probe ever focuses a widget of the warning by hand.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QtTest/QTest>
#include <QFocusEvent>
#include <cstdio>
#include <unistd.h>

namespace {
void line(const QString &message)
{
	std::fprintf(stdout, "%s\n", qPrintable(message));
	std::fflush(stdout);
}
void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("save-asis-focus: %s", message);
}

const QByteArray payload()
{
	return QByteArray::fromHex("feff0025504446000102ff1000746573742020");
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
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
	qFatal("save-asis-focus: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	if (!item.isEnabled())
		qFatal("save-asis-focus: disabled command %d", id);
	item.trigger();
	settle();
}

void mimeDecode(QMainWindow &window)
{
	for (QMenu *menu : window.menuBar()->findChildren<QMenu *>())
		if (menu->title().contains(QLatin1String("MIME")))
			for (auto *item : menu->actions())
				if (item->text().contains(QLatin1String("Base64 Decode")) && !item->text().contains(QLatin1String("strict")) && !item->text().contains(QLatin1String("line")))
				{
					item->trigger();
					settle();
					return;
				}
	qFatal("save-asis-focus: Base64 Decode action missing");
}

QString expectedWrite(const QByteArray &ui)
{
	return ui == "russian" ? QString::fromUtf8("Сохранить как есть") : QStringLiteral("Save as is");
}
QString expectedCancel(const QByteArray &ui)
{
	return ui == "russian" ? QString::fromUtf8("Отмена") : QStringLiteral("Cancel");
}

// Drives whatever Save As file dialog the platform theme shows — the native
// KDE KFileWidget shell or the standard Qt one — typing the name into the
// real filename field and clicking the real Save button, exactly like the
// workspace-save-dialog regression proves the native path.
class ShellDriver : public QObject
{
public:
	void begin(const QString &typed)
	{
		name = typed;
		state = FindShell;
		shell = nullptr;
		done = false;
		ticks = 0;
		watchedOnce = false;
		if (!timer)
		{
			timer = new QTimer(this);
			timer->setInterval(100);
			connect(timer, &QTimer::timeout, this, &ShellDriver::drive);
		}
		timer->start();
	}
	bool done = false;

private:
	enum State { FindShell, Type, SaveClick, Watch };

	QWidget *findShell()
	{
		for (auto *w : QApplication::topLevelWidgets())
		{
			if (!w->isVisible())
				continue;
			for (auto *p : w->findChildren<QWidget *>())
				if (p->inherits("KFileWidget"))
					return w;
		}
		for (auto *w : QApplication::topLevelWidgets())
			if (w->isVisible() && qobject_cast<QFileDialog *>(w) && !w->findChildren<QWidget *>().isEmpty())
				return w;
		return nullptr;
	}

	QLineEdit *filenameField(QWidget *shellWidget)
	{
		if (auto *edit = shellWidget->findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
			if (edit->isVisible())
				return edit;
		QLineEdit *fallback = nullptr;
		for (auto *p : shellWidget->findChildren<QLineEdit *>())
		{
			if (!p->isVisible())
				continue;
			bool insideFilter = false, insideUrl = false;
			for (auto *parent = p->parentWidget(); parent; parent = parent->parentWidget())
			{
				if (parent->inherits("KFileFilterCombo"))
					insideFilter = true;
				if (parent->inherits("KUrlComboBox"))
					insideUrl = true;
			}
			if (insideFilter)
				continue;
			if (insideUrl)
				return p;
			if (!fallback)
				fallback = p;
		}
		return fallback;
	}

	QPushButton *dialogButton(QWidget *shellWidget, const QStringList &captions)
	{
		for (auto *button : shellWidget->findChildren<QPushButton *>())
			if (button->isVisible() && captions.contains(button->text().remove('&').remove('_')))
				return button;
		return nullptr;
	}

	void drive()
	{
		if (++ticks > 200)
			qFatal("save-asis-focus: shell driver timeout");
		switch (state)
		{
			case FindShell:
				shell = findShell();
				if (shell)
				{
					line(QStringLiteral("shell=") + shell->metaObject()->className());
					state = Type;
				}
				return;
			// falls through intentionally nowhere
			case Type:
				if (shell)
					if (auto *field = filenameField(shell))
					{
						field->setFocus();
						field->selectAll();
						QTest::keyClicks(field, name);
						line(QStringLiteral("typed=") + field->text());
						state = SaveClick;
					}
				return;
			case SaveClick:
				if (shell)
					if (auto *save = dialogButton(shell, {QStringLiteral("Save"), QString::fromUtf8("Сохранить")}))
					{
						line("save-clicked");
						state = Watch;
						QTimer::singleShot(0, save, [save] { QTest::mouseClick(save, Qt::LeftButton); });
					}
				return;
			case Watch:
				if (shell && shell->isVisible() && !watchedOnce)
				{
					watchedOnce = true;
					line("driver: shell still visible after save click");
				}
				if (!shell || !shell->isVisible())
				{
					line("driver: shell gone");
					done = true;
					timer->stop();
				}
				return;
		}
	}

	QString name;
	QTimer *timer = nullptr;
	QWidget *shell = nullptr;
	int state = FindShell;
	int ticks = 0;
	bool watchedOnce = false;
};

// Records where the focus and the default button of the warning actually sit
// once it had time to settle — without ever focusing anything by hand — then
// delivers one real Return key to the focused widget, or first navigates with
// a real Tab key for the deliberate-consent trial.
struct KeyTrial
{
	bool saw = false;
	bool focusWasCancel = false;
	bool focusWasWrite = false;
	bool focusWasOther = false;
	bool cancelWasDefault = false;
	bool writeWasDefault = false;
	bool tabMovedToWrite = false;
	bool writeArmedByTab = false;
	bool acted = false;
	int extraWarnings = 0;
	int instances = 0;
	int instancesAtAct = 0;
};

// The .432 acceptance found the KDE platform theme showing a second
// parentless copy of this same warning; the count must stay exactly one on
// every platform — measured when the dialog settles and verified again
// immediately before the key or click is delivered.
static int countWarnings(const QByteArray &ui)
{
	int count = 0;
	for (auto *peer : QApplication::topLevelWidgets())
	{
		auto *peerBox = qobject_cast<QMessageBox *>(peer);
		if (!peerBox || !peerBox->isVisible())
			continue;
		bool hasWrite = false;
		bool hasCancel = false;
		for (auto *button : peerBox->buttons())
			if (auto *push = qobject_cast<QPushButton *>(button))
			{
				hasWrite = hasWrite || push->text() == expectedWrite(ui);
				hasCancel = hasCancel || push->text() == expectedCancel(ui);
			}
		if (hasWrite && hasCancel)
			++count;
	}
	return count;
}

// Repeating-timer watcher: every tick is non-blocking, so it composes with
// the arbitrarily nested event loops of the file dialog and the warning —
// a polling loop would end up stuck underneath the warning's own exec and
// never deliver the key (the first harness design deadlocked exactly there).
class KeyTrialWatcher : public QObject
{
public:
	enum Act { EnterOnly, TabThenEnter, MouseClickWrite };
	KeyTrialWatcher(const QByteArray &ui, KeyTrial &trial, Act act)
		: ui(ui), trial(&trial), act(act)
	{
		timer.setInterval(50);
		connect(&timer, &QTimer::timeout, this, &KeyTrialWatcher::tick);
		timer.start();
	}
	// The watcher's trial is over once the harness recorded it — without this
	// the still-ticking watcher of a finished trial would refuse the next
	// trial's warning as a phantom re-entry.
	void stop() { timer.stop(); }

private:
	void tick()
	{
		if (++ticks > 400)
		{
			timer.stop();
			return;
		}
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
				qFatal("save-asis-focus: unexpected two-button dialog in the trial");
			if (trial->acted)
			{
				// A second warning means the save flow re-entered: refuse it
				// explicitly so the trial can unwind, and count it as a defect.
				++trial->extraWarnings;
				line("watcher: extra warning instance refused");
				box->reject();
				continue;
			}
			if (++visibleSpins < 8)
				return;
			if (!trial->saw)
			{
				trial->saw = true;
				line("watcher: warning visible, measuring");
				trial->instances = countWarnings(ui);
				QWidget *focus = QApplication::focusWidget();
				trial->focusWasCancel = focus == cancel;
				trial->focusWasWrite = focus == write;
				trial->focusWasOther = focus != cancel && focus != write;
				trial->cancelWasDefault = cancel->isDefault();
				trial->writeWasDefault = write->isDefault();
			}
			if (visibleSpins < 10)
				return;
			trial->instancesAtAct = countWarnings(ui);
			if (act == MouseClickWrite)
			{
				line("watcher: mouse-clicking the write button");
				trial->acted = true;
				QTest::mouseClick(write, Qt::LeftButton);
				timer.start(150);
				return;
			}
			if (act == TabThenEnter)
			{
				QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
				QCoreApplication::processEvents();
				trial->tabMovedToWrite = QApplication::focusWidget() == write;
				trial->writeArmedByTab = write->isDefault();
			}
			auto *target = QApplication::focusWidget();
			if (!target)
				target = box;
			QString targetId;
			if (auto *button = qobject_cast<QAbstractButton *>(target))
				targetId = button->text().remove('&');
			line(QStringLiteral("watcher: sending Return to %1[%2] focus-write=%3 focus-cancel=%4")
				.arg(QString::fromLatin1(target->metaObject()->className()), targetId)
				.arg(target == write ? 1 : 0).arg(target == cancel ? 1 : 0));
			trial->acted = true;
			QTest::keyClick(target, Qt::Key_Return);
			timer.start(150);
			return;
		}
	}

	QByteArray ui;
	KeyTrial *trial;
	Act act;
	QTimer timer;
	int ticks = 0;
	int visibleSpins = 0;
};

ScintillaEditBase *freshEmptyTab(QMainWindow &window)
{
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

QByteArray diskBytes(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return file.readAll();
}

void saveAsThroughShell(QMainWindow &window, ShellDriver &driver, const QString &name)
{
	driver.begin(name);
	command(window, IDM_FILE_SAVEAS);
}

// The off-target neighbour of the proven KDE mangling: for a typed absolute
// .pdf the platform derives and appends its own extension (tabwrite.pdf.p) —
// the regression write went exactly there. Planting the decoy before the
// trial proves the recovered write never touches the foreign file even when
// the wrong mangled target exists on disk already.
void plantDecoy(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly))
		qFatal("save-asis-focus: cannot plant the decoy");
	file.write("FOREIGN-DECOY-BYTES");
	file.close();
}
void checkDecoy(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly) || file.readAll() != "FOREIGN-DECOY-BYTES")
		qFatal("save-asis-focus: foreign decoy overwritten — the write went OFF TARGET: %s", qPrintable(path));
}

void verify(QMainWindow &window)
{
	const QByteArray ui = qgetenv("NPP_UI_LANGUAGE");
	check(ui == "english" || ui == "russian", "interface language env missing");
	// QTest::keyClicks is ASCII-only and the project path is Cyrillic: the
	// harness hands over an ASCII target directory for the saved files.
	const QString area = QString::fromLocal8Bit(qgetenv("NPP_FOCUS_DIR"));
	check(!area.isEmpty() && QDir(area).exists(), "ASCII target dir env missing");

	// Ctrl+S of the untitled document — the acceptance flow opens Save As.
	command(window, IDM_FILE_NEW);
	settle();
	auto *keydoc = freshEmptyTab(window);
	check(keydoc, "new document tab");
	decodePayloadInto(window, *keydoc);

	ShellDriver driver;
	for (int iter = 0; iter < 4; ++iter)
	{
		const QString name = QStringLiteral("enter%1.pdf").arg(iter + 1);
		const QString target = QDir(area).filePath(name);
		KeyTrial trial;
		KeyTrialWatcher watcher(ui, trial, KeyTrialWatcher::EnterOnly);
		saveAsThroughShell(window, driver, target);
		for (int spin = 0; spin < 150 && !trial.acted; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
		line(QStringLiteral("RESULT iter=%1 saw=%2 focus-cancel=%3 focus-write=%4 focus-other=%5 cancel-default=%6 write-default=%7 acted=%8 wrote=%9 dirty=%10 intact=%11 extra=%12 instances=%13 acti=%14")
			.arg(iter + 1).arg(trial.saw ? 1 : 0).arg(trial.focusWasCancel ? 1 : 0).arg(trial.focusWasWrite ? 1 : 0)
			.arg(trial.focusWasOther ? 1 : 0).arg(trial.cancelWasDefault ? 1 : 0).arg(trial.writeWasDefault ? 1 : 0)
			.arg(trial.acted ? 1 : 0).arg(QFile::exists(target) ? 1 : 0)
			.arg(keydoc->send(SCI_GETMODIFY) ? 1 : 0).arg(contents(*keydoc) == payload() ? 1 : 0)
			.arg(trial.extraWarnings).arg(trial.instances).arg(trial.instancesAtAct));
		check(trial.saw && trial.acted, "keyboard trial never happened");
		check(!QFile::exists(target), "Enter without any focus movement wrote the file");
		check(keydoc->send(SCI_GETMODIFY), "tab lost its dirty state after the Enter cancel");
		check(contents(*keydoc) == payload(), "buffer bytes changed by the Enter cancel");
		watcher.stop();
	}

	// Deliberate navigation: a real Tab key moves focus to the write button,
	// arms it through autoDefault and Enter then writes the exact bytes.
	const QString tabName = QStringLiteral("tabwrite.pdf");
	const QString tabTarget = QDir(area).filePath(tabName);
	const QString tabDecoy = tabTarget + QStringLiteral(".p");
	plantDecoy(tabDecoy);
	KeyTrial tabbed;
	KeyTrialWatcher watcher(ui, tabbed, KeyTrialWatcher::TabThenEnter);
	saveAsThroughShell(window, driver, tabTarget);
	for (int spin = 0; spin < 150 && !tabbed.acted; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	line(QStringLiteral("RESULT iter=tab saw=%1 focus-cancel=%2 tab-write=%3 armed=%4 acted=%5 wrote=%6 exact=%7 clean=%8 instances=%9 acti=%10")
		.arg(tabbed.saw ? 1 : 0).arg(tabbed.focusWasCancel ? 1 : 0).arg(tabbed.tabMovedToWrite ? 1 : 0)
		.arg(tabbed.writeArmedByTab ? 1 : 0).arg(tabbed.acted ? 1 : 0).arg(QFile::exists(tabTarget) ? 1 : 0)
		.arg(diskBytes(tabTarget) == payload() ? 1 : 0).arg(!keydoc->send(SCI_GETMODIFY) ? 1 : 0).arg(tabbed.instances).arg(tabbed.instancesAtAct));
	check(tabbed.saw && tabbed.acted, "tab trial never happened");
	check(tabbed.extraWarnings == 0, "save flow re-entered during the tab trial");
	check(tabbed.tabMovedToWrite, "Tab did not move focus to the write button");
	check(tabbed.writeArmedByTab, "conscious navigation did not arm the write button");
	check(QFile::exists(tabTarget) && diskBytes(tabTarget) == payload(), "conscious keyboard write wrong");
	checkDecoy(tabDecoy);
	watcher.stop();

	// Explicit consent with the mouse: a real click on the write button writes
	// the exact bytes even though the keyboard default stays on cancel.
	const QString mouseName = QStringLiteral("mousewrite.pdf");
	const QString mouseTarget = QDir(area).filePath(mouseName);
	const QString mouseDecoy = mouseTarget + QStringLiteral(".p");
	plantDecoy(mouseDecoy);
	KeyTrial mouse;
	KeyTrialWatcher mouseWatcher(ui, mouse, KeyTrialWatcher::MouseClickWrite);
	saveAsThroughShell(window, driver, mouseTarget);
	for (int spin = 0; spin < 150 && !mouse.acted; ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	for (int spin = 0; spin < 150 && !QFile::exists(mouseTarget); ++spin) { QCoreApplication::processEvents(); usleep(20000); }
	line(QStringLiteral("RESULT iter=mouse saw=%1 acted=%2 wrote=%3 exact=%4 clean=%5 extra=%6 instances=%7 acti=%8")
		.arg(mouse.saw ? 1 : 0).arg(mouse.acted ? 1 : 0).arg(QFile::exists(mouseTarget) ? 1 : 0)
		.arg(diskBytes(mouseTarget) == payload() ? 1 : 0).arg(!keydoc->send(SCI_GETMODIFY) ? 1 : 0)
		.arg(mouse.extraWarnings).arg(mouse.instances).arg(mouse.instancesAtAct));
	check(mouse.saw && mouse.acted, "mouse trial never happened");
	check(mouse.extraWarnings == 0, "save flow re-entered during the mouse trial");
	check(QFile::exists(mouseTarget) && diskBytes(mouseTarget) == payload(), "explicit mouse write wrong");
	checkDecoy(mouseDecoy);
	mouseWatcher.stop();
	line("ALL-DONE");
	std::fflush(stdout);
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
	verify(*window);
}
void schedule()
{
	// The KDE platform theme spawns KIO workers inheriting the preload: the
	// probe is linked self-sufficiently so they load it without harm, but the
	// trials belong to the editor process only.
	if (!QCoreApplication::applicationFilePath().endsWith(QLatin1String("kuspad-plus-plus")))
		return;
	QTimer::singleShot(3000, run);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
