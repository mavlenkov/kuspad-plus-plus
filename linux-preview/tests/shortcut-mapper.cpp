// Behavioural probe of the Shortcut Mapper inside the real editor binary.
// The harness seeds an isolated, trusted shortcuts.xml with macros, user
// commands and foreign XML; this probe drives the real modal dialogs in EN/RU,
// verifies live QAction/menu/Scintilla persistence and then a separate process
// verifies restart restoration. Nothing is simulated outside the real profile.
#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QImage>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QtTest/QTest>
#include <QtXml/QDomDocument>
#include <cstdio>
#include <functional>

namespace {

void check(bool passed, const char *message)
{
	if (!passed)
		qFatal("shortcut-mapper: %s", message);
}

void check(bool passed, const QString &message)
{
	if (!passed)
		qFatal("shortcut-mapper: %s", message.toUtf8().constData());
}

void pump(int ms = 30)
{
	QApplication::processEvents();
	if (ms)
		QTest::qWait(ms);
	QApplication::processEvents();
}

bool russian() { return qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian"; }
QString stage() { return qEnvironmentVariable("PREVIEW_SM_STAGE"); }

QString configDir()
{
	return qEnvironmentVariable("XDG_CONFIG_HOME") + QStringLiteral("/kuspad-plus-plus");
}

QString shortcutsPath() { return configDir() + QStringLiteral("/shortcuts.xml"); }

QByteArray shortcutsBytes()
{
	QFile file(shortcutsPath());
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return file.readAll();
}

QDomDocument shortcutsDom()
{
	QFile file(shortcutsPath());
	check(file.open(QIODevice::ReadOnly), "shortcuts.xml is readable");
	QDomDocument doc;
	const auto parsed = doc.setContent(&file);
	check(static_cast<bool>(parsed), "shortcuts.xml remains valid XML: " + parsed.errorMessage);
	return doc;
}

QDomElement childByAttribute(QDomElement parent, const QString &tag, const QString &attribute, const QString &value)
{
	for (auto node = parent.firstChildElement(tag); !node.isNull(); node = node.nextSiblingElement(tag))
		if (node.attribute(attribute) == value)
			return node;
	return {};
}

QDomElement xmlSection(const QString &name)
{
	return shortcutsDom().documentElement().firstChildElement(name);
}

void expectStroke(const QDomElement &node, bool ctrl, bool alt, bool shift, int key, const QString &what)
{
	check(!node.isNull(), what + " node exists");
	const auto yesNo = [](bool value) { return value ? QStringLiteral("yes") : QStringLiteral("no"); };
	check(node.attribute(QStringLiteral("Ctrl")) == yesNo(ctrl)
		&& node.attribute(QStringLiteral("Alt")) == yesNo(alt)
		&& node.attribute(QStringLiteral("Shift")) == yesNo(shift)
		&& node.attribute(QStringLiteral("Key")).toInt() == key,
		what + " stroke attributes are Ctrl=" + node.attribute(QStringLiteral("Ctrl"))
		+ " Alt=" + node.attribute(QStringLiteral("Alt")) + " Shift=" + node.attribute(QStringLiteral("Shift"))
		+ " Key=" + node.attribute(QStringLiteral("Key")));
}

void expectInternalStroke(bool ctrl, bool alt, bool shift, int key)
{
	const auto section = xmlSection(QStringLiteral("InternalCommands"));
	const auto node = childByAttribute(section, QStringLiteral("Shortcut"), QStringLiteral("id"), QString::number(IDM_EDIT_SELECTALL));
	expectStroke(node, ctrl, alt, shift, key, QStringLiteral("InternalCommands Select All"));
}

void expectMacro(const QString &name, bool present, bool ctrl = false, bool alt = false, bool shift = false, int key = 0)
{
	const auto node = childByAttribute(xmlSection(QStringLiteral("Macros")), QStringLiteral("Macro"), QStringLiteral("name"), name);
	check(node.isNull() != present, "macro XML presence of " + name);
	if (present)
	{
		expectStroke(node, ctrl, alt, shift, key, "macro " + name);
		check(node.attribute(QStringLiteral("custom")) == QStringLiteral("keep"), "custom macro attribute survives rewrite of " + name);
	}
}

void expectRun(const QString &name, bool present, bool ctrl = false, bool alt = false, bool shift = false, int key = 0)
{
	const auto node = childByAttribute(xmlSection(QStringLiteral("UserDefinedCommands")), QStringLiteral("Command"), QStringLiteral("name"), name);
	check(node.isNull() != present, "run XML presence of " + name);
	if (present)
	{
		expectStroke(node, ctrl, alt, shift, key, "run command " + name);
		check(node.attribute(QStringLiteral("custom")) == QStringLiteral("keep"), "custom run attribute survives rewrite of " + name);
		check(node.text() == QStringLiteral("/bin/echo fixture"), "run command text survives rewrite of " + name);
	}
}

void expectPlugin(bool ctrl, bool alt, bool shift, int key)
{
	const auto section = xmlSection(QStringLiteral("PluginCommands"));
	QDomElement node;
	for (auto candidate = section.firstChildElement(QStringLiteral("PluginCommand")); !candidate.isNull();
		candidate = candidate.nextSiblingElement(QStringLiteral("PluginCommand")))
		if (candidate.attribute(QStringLiteral("moduleName")).compare(QStringLiteral("xmltools"), Qt::CaseInsensitive) == 0
			&& candidate.attribute(QStringLiteral("internalID")).toInt() == 1)
			node = candidate;
	expectStroke(node, ctrl, alt, shift, key, QStringLiteral("XML Tools Pretty print"));
}

void expectScintilla(bool ctrl, bool alt, bool shift, int key)
{
	const auto section = xmlSection(QStringLiteral("ScintillaKeys"));
	QDomElement node;
	for (auto candidate = section.firstChildElement(QStringLiteral("ScintillaKey")); !candidate.isNull();
		candidate = candidate.nextSiblingElement(QStringLiteral("ScintillaKey")))
		if (candidate.attribute(QStringLiteral("ScintID")).toInt() == SCI_LINEDELETE
			&& candidate.attribute(QStringLiteral("menuCmdID")).toInt() == 0)
			node = candidate;
	expectStroke(node, ctrl, alt, shift, key, QStringLiteral("SCI_LINEDELETE"));
}

void expectForeignXml()
{
	const auto bytes = shortcutsBytes();
	check(bytes.contains("<!--root-comment-->"), "root comment survives shortcuts.xml rewrites");
	const auto doc = shortcutsDom();
	const auto root = doc.documentElement();
	check(root.attribute(QStringLiteral("foreignRoot")) == QStringLiteral("kept"), "foreign root attribute survives");
	const auto foreign = root.firstChildElement(QStringLiteral("ForeignSection"));
	check(!foreign.isNull() && foreign.attribute(QStringLiteral("keep")) == QStringLiteral("yes")
		&& foreign.firstChildElement(QStringLiteral("Nested")).attribute(QStringLiteral("answer")) == QStringLiteral("42"),
		"foreign section, nested node and attributes survive");
}

QMainWindow *mainWindow()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *window = qobject_cast<QMainWindow *>(widget))
			return window;
	return nullptr;
}

QAction *commandAction(QMainWindow &window, int id)
{
	for (auto *candidate : window.findChildren<QAction *>())
		if (candidate->data().toInt() == id && qobject_cast<QMenu *>(candidate->parent()))
			return candidate;
	return nullptr;
}

QAction *namedAction(QMainWindow &window, const QString &text)
{
	for (auto *candidate : window.findChildren<QAction *>())
		if (candidate->text() == text)
			return candidate;
	return nullptr;
}

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs && tabs->currentWidget(), "document editor exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

template <typename T> T *control(QWidget &parent, const char *name)
{
	auto *widget = parent.findChild<T *>(QString::fromLatin1(name));
	check(widget, QStringLiteral("control %1 exists").arg(QString::fromLatin1(name)));
	return widget;
}

QDialog *visibleDialog(const char *objectName)
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *dialog = qobject_cast<QDialog *>(widget))
			if (dialog->objectName() == QLatin1String(objectName) && dialog->isVisible())
				return dialog;
	return nullptr;
}

QTableWidget *tableAt(QDialog &mapper, int index)
{
	auto *tabs = control<QTabWidget>(mapper, "shortcutMapperTabs");
	check(index >= 0 && index < tabs->count(), "mapper tab index valid");
	auto *table = tabs->widget(index)->findChild<QTableWidget *>();
	check(table, "mapper tab table exists");
	return table;
}

void chooseTab(QDialog &mapper, int index)
{
	control<QTabWidget>(mapper, "shortcutMapperTabs")->setCurrentIndex(index);
	pump(10);
}

void setFilter(QDialog &mapper, const QString &text)
{
	control<QLineEdit>(mapper, "shortcutMapperFilter")->setText(text);
	pump(10);
}

int findExactRow(QTableWidget &table, const QString &text, int column)
{
	for (int row = 0; row < table.rowCount(); ++row)
		if (auto *item = table.item(row, column); item && item->text() == text)
			return row;
	return -1;
}

void selectExactRow(QDialog &mapper, int tab, const QString &text, int column = 0)
{
	auto *table = tableAt(mapper, tab);
	const int row = findExactRow(*table, text, column);
	check(row >= 0, QStringLiteral("row [%1] exists in tab %2").arg(text).arg(tab));
	table->setCurrentCell(row, column);
	table->selectRow(row);
	pump(10);
}

QPushButton *acceptButton(QDialog &dialog)
{
	auto *buttons = dialog.findChild<QDialogButtonBox *>();
	if (!buttons)
		return nullptr;
	for (auto *button : buttons->buttons())
		if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole)
			return qobject_cast<QPushButton *>(button);
	return nullptr;
}

void clickAccept(QDialog &dialog)
{
	auto *buttons = dialog.findChild<QDialogButtonBox *>();
	check(buttons, "sub-dialog button box exists");
	for (auto *button : buttons->buttons())
		if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole)
		{
			button->click();
			return;
		}
	qFatal("shortcut-mapper: no accept-role button");
}

void setStroke(QDialog &subdialog, bool ctrl, bool alt, bool shift, const QString &keyLabel, bool scintillaApply = false)
{
	control<QCheckBox>(subdialog, "shortcutEditCtrl")->setChecked(ctrl);
	control<QCheckBox>(subdialog, "shortcutEditAlt")->setChecked(alt);
	control<QCheckBox>(subdialog, "shortcutEditShift")->setChecked(shift);
	auto *keys = control<QComboBox>(subdialog, "shortcutEditKey");
	const int index = keys->findText(keyLabel);
	check(index >= 0, "key choice exists: " + keyLabel);
	keys->setCurrentIndex(index);
	pump(10);
	if (scintillaApply)
	{
		auto *apply = control<QPushButton>(subdialog, "shortcutEditApply");
		check(apply->isEnabled(), "Scintilla Apply is enabled for " + keyLabel);
		apply->click();
		pump(10);
	}
}

// Clicking Modify enters another nested exec(). A repeating watcher is therefore
// armed before the click; it fills and accepts the sub-dialog from inside that
// nested event loop, exactly like a user at the keyboard.
template <typename Fill>
void modifySelected(QDialog &mapper, Fill &&fill, bool expectRefusal = false)
{
	bool filled = false;
	bool warningSeen = false;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (filled)
			return;
		auto *subdialog = visibleDialog("shortcutEditDialog");
		if (!subdialog)
			return;
		filled = true;
		fill(*subdialog);
		clickAccept(*subdialog);
	});
	QTimer refusalWatcher;
	refusalWatcher.setInterval(10);
	if (expectRefusal)
	{
		QObject::connect(&refusalWatcher, &QTimer::timeout, [&] {
			if (warningSeen)
				return;
			if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			{
				warningSeen = true;
				box->accept();
			}
		});
		refusalWatcher.start();
	}
	watcher.start();
	control<QPushButton>(mapper, "shortcutMapperModify")->click();
	pump(120);
	watcher.stop();
	refusalWatcher.stop();
	check(filled, "Modify opened the shortcut sub-dialog");
	if (expectRefusal)
		check(warningSeen, "corrupt XML refusal warning was shown");
}

void deleteSelected(QDialog &mapper)
{
	bool answered = false;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (answered)
			return;
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			auto *yes = box->button(QMessageBox::Yes);
			check(yes, "delete confirmation has Yes");
			answered = true;
			yes->click();
		}
	});
	watcher.start();
	control<QPushButton>(mapper, "shortcutMapperDelete")->click();
	pump(120);
	watcher.stop();
	check(answered, "Delete opened its confirmation");
}

void closeMapper(QDialog &mapper)
{
	control<QPushButton>(mapper, "shortcutMapperClose")->click();
	pump(50);
}

template <typename Body>
void openMapper(QMainWindow &window, Body &&body)
{
	auto *item = commandAction(window, IDM_SETTING_SHORTCUT_MAPPER);
	check(item && item->isEnabled(), "Settings > Shortcut Mapper command exists and is enabled");
	bool ran = false;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (ran)
			return;
		auto *dialog = visibleDialog("shortcutMapperDialog");
		if (!dialog)
			return;
		ran = true;
		watcher.stop();
		body(*dialog);
	});
	watcher.start();
	item->trigger();
	pump(80);
	watcher.stop();
	check(ran, "Shortcut Mapper modal dialog opened");
	check(!visibleDialog("shortcutMapperDialog"), "Shortcut Mapper was closed at the end of its scenario");
}

QString localized(const char *english, const char *russianText)
{
	return russian() ? QString::fromUtf8(russianText) : QString::fromLatin1(english);
}

// IDC_EDIT_TOGGLEMACRORECORDING of resource.h (IDCMD+5): the non-menu command
// of the original accelerator table. Its hidden window action carries no menu
// parent, so commandAction() cannot find it — the numeric data id can.
constexpr int toggleMacroRecordingId = 50005;

QString toggleName()
{
	return russian() ? QString::fromUtf8("Запись Макроса  (старт/стоп)") : QStringLiteral("Toggle macro recording");
}

QAction *toggleAction(QMainWindow &window)
{
	for (auto *candidate : window.findChildren<QAction *>())
		if (candidate->data().toInt() == int(toggleMacroRecordingId) && !qobject_cast<QMenu *>(candidate->parent()))
			return candidate;
	return nullptr;
}

bool recordingActive(QMainWindow &window)
{
	auto *start = commandAction(window, IDM_MACRO_STARTRECORDINGMACRO);
	auto *stop = commandAction(window, IDM_MACRO_STOPRECORDINGMACRO);
	check(start && stop, "recording menu actions exist");
	return !start->isEnabled() && stop->isEnabled();
}

void pressToggleKey(QMainWindow &window, bool useF10)
{
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	pump(10);
	QTest::keyClick(&page, useF10 ? Qt::Key_F10 : Qt::Key_R,
		Qt::KeyboardModifiers(Qt::ControlModifier | Qt::ShiftModifier));
	pump(30);
}

void expectToggleStroke(bool ctrl, bool alt, bool shift, int key)
{
	const auto section = xmlSection(QStringLiteral("InternalCommands"));
	const auto node = childByAttribute(section, QStringLiteral("Shortcut"), QStringLiteral("id"), QString::number(int(toggleMacroRecordingId)));
	expectStroke(node, ctrl, alt, shift, key, QStringLiteral("InternalCommands Toggle macro recording"));
}

void expectCommandStroke(int id, bool ctrl, bool alt, bool shift, int key, const QString &what)
{
	const auto section = xmlSection(QStringLiteral("InternalCommands"));
	const auto node = childByAttribute(section, QStringLiteral("Shortcut"), QStringLiteral("id"), QString::number(id));
	expectStroke(node, ctrl, alt, shift, key, what);
}

// Every conflicted key of this probe is delivered through the window system —
// QTest::keyClick on the windowHandle enters the same QWindowSystemInterface
// pipeline as physical input (QWidgetWindow first, shortcut machinery, then
// the focus widget), which is exactly where the owner's acceptance run caught
// the eaten press. Direct widget injection bypasses that pipeline and must
// never be the delivery of a conflict assertion here.
void pressWindowKey(QMainWindow &window, Qt::Key key, Qt::KeyboardModifiers mods = {})
{
	window.activateWindow();
	pump(10);
	QTest::keyClick(window.windowHandle(), key, mods);
	pump(30);
}

void pressConflictKey(QMainWindow &window, Qt::Key key)
{
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	pump(10);
	QTest::keyClick(window.windowHandle(), key, Qt::KeyboardModifiers(Qt::ControlModifier | Qt::ShiftModifier));
	pump(30);
}

sptr_t selectionStart(QMainWindow &window) { return editor(window).send(SCI_GETSELECTIONSTART); }
sptr_t selectionEnd(QMainWindow &window) { return editor(window).send(SCI_GETSELECTIONEND); }

void resetDocument(QMainWindow &window, const QByteArray &content)
{
	auto &page = editor(window);
	page.send(SCI_SETUNDOCOLLECTION, 0);
	page.send(SCI_CLEARALL);
	page.sends(SCI_ADDTEXT, content.size(), content.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_SETUNDOCOLLECTION, 1);
	page.send(SCI_SETSEL, 0, 0);
}

// IDC_EDIT_TOGGLEMACRORECORDING reassigned to Ctrl+Shift+P in the seeded XML —
// the exact key of the default Playback binding. The original accelerator
// table orders the toggle (winKeyDefs 340) BEFORE the playback (343), so the
// first entry wins: every press toggles the recording and no playback runs.
void conflictAStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for conflict A");
	auto &page = editor(*window);
	// A recorded macro first: Playback is only then an active command at all.
	resetDocument(*window, "target\n");
	commandAction(*window, IDM_MACRO_STARTRECORDINGMACRO)->trigger();
	pump(20);
	page.setFocus();
	pump(10);
	QTest::keyClicks(&page, "x");
	pump(20);
	commandAction(*window, IDM_MACRO_STOPRECORDINGMACRO)->trigger();
	pump(20);
	check(commandAction(*window, IDM_MACRO_PLAYBACKRECORDEDMACRO)->isEnabled(), "playback enabled after the recording");
	check(!recordingActive(*window), "not recording before the conflicted press");

	resetDocument(*window, "");
	const sptr_t lengthBefore = page.send(SCI_GETLENGTH);
	pressConflictKey(*window, Qt::Key_P);
	check(recordingActive(*window), "conflict A: the earlier toggle wins over Playback — recording started");
	check(page.send(SCI_GETLENGTH) == lengthBefore, "conflict A: no playback insertion happened");
	pressConflictKey(*window, Qt::Key_P);
	check(!recordingActive(*window), "conflict A: the second press stops the recording again");
	check(page.send(SCI_GETLENGTH) == lengthBefore, "conflict A: still no playback insertion");

	// While a modal dialog owns the input neither command may fire.
	openMapper(*window, [&](QDialog &mapper) {
		auto &inside = editor(*window);
		QTest::keyClick(&inside, Qt::Key_P, Qt::KeyboardModifiers(Qt::ControlModifier | Qt::ShiftModifier));
		pump(30);
		check(!recordingActive(*window), "conflict A: modal dialog blocks the conflicted key entirely");
		check(page.send(SCI_GETLENGTH) == lengthBefore, "conflict A: modal dialog blocks the playback as well");
		closeMapper(mapper);
	});
	std::printf("PASS %s conflict resolution toggle-over-playback: deterministic winner, modal suppression\n",
		russian() ? "Russian" : "English");
	qApp->quit();
}

// IDM_EDIT_COPY reassigned to Ctrl+Shift+R in the seeded XML — the default key
// of the toggle. Copy sits at winKeyDefs 28, far before the toggle's 340, so
// copying wins: the clipboard receives the selection, the selection is
// untouched and no recording starts.
void conflictBStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for conflict B");
	resetDocument(*window, "aaa bbb\n");
	auto &page = editor(*window);
	page.send(SCI_SETSEL, 0, 3);
	QApplication::clipboard()->clear();
	pressConflictKey(*window, Qt::Key_R);
	check(QApplication::clipboard()->text() == QStringLiteral("aaa"),
		"conflict B: copy wins over the toggle — clipboard carries the selection: " + QApplication::clipboard()->text());
	check(selectionStart(*window) == 0 && selectionEnd(*window) == 3, "conflict B: selection untouched by the copy");
	check(!recordingActive(*window), "conflict B: the toggle never fires behind the earlier copy");
	std::printf("PASS %s conflict resolution copy-over-toggle on the toggle default key\n", russian() ? "Russian" : "English");
	qApp->quit();
}

// Two ordinary menu commands on one key: IDM_EDIT_COPY (winKeyDefs 28) and
// IDM_VIEW_WRAP (228) both reassigned to Ctrl+Shift+F12. Copy wins while the
// conflict stands; clearing the copy binding in the mapper lets wrap fire —
// the conflict resolution of the original live, without any restart.
void conflictCStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for conflict C");
	resetDocument(*window, "aaa bbb\n");
	auto &page = editor(*window);
	const sptr_t wrapBefore = page.send(SCI_GETWRAPMODE);
	page.send(SCI_SETSEL, 0, 3);
	QApplication::clipboard()->clear();
	pressConflictKey(*window, Qt::Key_F12);
	check(QApplication::clipboard()->text() == QStringLiteral("aaa"), "conflict C: copy wins over wrap while the conflict stands");
	check(page.send(SCI_GETWRAPMODE) == wrapBefore, "conflict C: wrap does not fire behind the earlier copy");
	check(selectionStart(*window) == 0 && selectionEnd(*window) == 3, "conflict C: selection untouched");

	// Lift the conflict exactly like the interactive user: clear the copy
	// binding inside the real mapper. Rows are in menu order — Edit before
	// View — so the first Ctrl+Shift+F12 row is Copy.
	openMapper(*window, [&](QDialog &mapper) {
		chooseTab(mapper, 0);
		setFilter(mapper, QStringLiteral("Ctrl+Shift+F12"));
		auto *table = tableAt(mapper, 0);
		check(table->rowCount() == 2, "conflict C: both conflicting rows are listed");
		const QString copyName = localized("Copy", "Копировать");
		check(table->item(0, 0) && table->item(0, 0)->text().contains(copyName),
			"conflict C: the first conflicting row is the Copy command: " + (table->item(0, 0) ? table->item(0, 0)->text() : QStringLiteral("<none>")));
		table->setCurrentCell(0, 0);
		table->selectRow(0);
		pump(10);
		control<QPushButton>(mapper, "shortcutMapperClear")->click();
		pump(80);
		closeMapper(mapper);
	});
	expectCommandStroke(IDM_EDIT_COPY, false, false, false, 0, QStringLiteral("InternalCommands Copy cleared"));
	expectCommandStroke(IDM_VIEW_WRAP, true, false, true, 123, QStringLiteral("InternalCommands Wrap intact"));
	// The conflict is gone: the same physical key now reaches wrap alone.
	QApplication::clipboard()->clear();
	pressConflictKey(*window, Qt::Key_F12);
	check(page.send(SCI_GETWRAPMODE) != wrapBefore, "conflict C: wrap fires once the copy binding is cleared");
	check(QApplication::clipboard()->text().isEmpty(), "conflict C: cleared copy no longer fires");
	std::printf("PASS %s conflict resolution two ordinary commands: copy-over-wrap deterministic, conflict lift live\n",
		russian() ? "Russian" : "English");
	qApp->quit();
}

void expectActionStroke(QMainWindow &window, int id, const QKeySequence &stroke, const QString &what)
{
	auto *action = commandAction(window, id);
	check(action, what + ": action exists");
	check(action->shortcuts().contains(stroke), what + ": action carries the contested stroke " + stroke.toString() +
		" — actual: " + (action->shortcuts().isEmpty() ? QStringLiteral("<none>") : action->shortcuts().first().toString()));
}

int tabCount(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	return tabs ? tabs->count() : -1;
}

QLineEdit *incrementalField(QMainWindow &window)
{
	auto *field = window.findChild<QLineEdit *>(QStringLiteral("incrementalField"));
	check(field, "incremental field exists");
	return field;
}

void openIncrementalBar(QMainWindow &window)
{
	commandAction(window, IDM_SEARCH_FINDINCREMENT)->trigger();
	pump(30);
	auto *bar = window.findChild<QWidget *>(QStringLiteral("incrementalFindBar"));
	check(bar && bar->isVisible(), "incremental bar visible");
}

// IDM_FILE_NEW reassigned to F3 in the seeded XML — colliding with the
// default Find Next binding. In the editor the upstream table order decides:
// New sits far before Find Next in winKeyDefs, so exactly one new document is
// created per press. Inside the incremental bar the dialog accelerator table
// of the original translates first (winmain isDlgsMsg order), so the same
// physical key advances the query and no document appears.
void focusNewStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for focus-new");
	resetDocument(*window, "alpha beta alpha beta alpha\n");
	auto &page = editor(*window);
	page.setFocus();
	pump(10);
	const int before = tabCount(*window);
	pressWindowKey(*window, Qt::Key_F3);
	check(tabCount(*window) == before + 1, "focus-new: exactly one new document for one press in the editor");
	pressWindowKey(*window, Qt::Key_F3);
	check(tabCount(*window) == before + 2, "focus-new: exactly one more document — no double firing, no eating");

	// Back in the first document: the incremental bar owns F3 while focused.
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	tabs->setCurrentIndex(0);
	pump(20);
	resetDocument(*window, "alpha beta alpha beta alpha\n");
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("alpha"));
	pump(30);
	field->setFocus();
	pump(10);
	const sptr_t firstStart = page.send(SCI_GETSELECTIONSTART);
	check(firstStart == 0, "focus-new: initial incremental match at position 0, got " + QString::number(firstStart));
	const int docsBefore = tabCount(*window);
	pressWindowKey(*window, Qt::Key_F3);
	check(tabCount(*window) == docsBefore, "focus-new: no document created with the focus in the incremental field");
	const sptr_t advanced = page.send(SCI_GETSELECTIONSTART);
	check(advanced == 11, "focus-new: F3 advanced the query to the second alpha, got " + QString::number(advanced));
	pressWindowKey(*window, Qt::Key_F3, Qt::KeyboardModifiers(Qt::ShiftModifier));
	check(tabCount(*window) == docsBefore, "focus-new: Shift+F3 creates no document either");
	check(page.send(SCI_GETSELECTIONSTART) == 0, "focus-new: Shift+F3 stepped the query back to the first alpha");
	check(field->hasFocus(), "focus-new: the field keeps the focus through the advances");
	std::printf("PASS %s focus priority: New-on-F3 conflict — editor creates exactly once, incremental field advances the query\n",
		russian() ? "Russian" : "English");
	qApp->quit();
}

void copyCutStage(bool cut)
{
	auto *window = mainWindow();
	check(window, "main window exists for focus copy/cut");
	resetDocument(*window, "zzzzzzzzzz\neditor text two\n");
	auto &page = editor(*window);
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("query-text"));
	pump(20);
	// The editor deliberately carries a selection the whole time: the
	// redirection of the original keys on FOCUS, never on the editor state.
	// Pinned AFTER the bar search settles, since the incremental query itself
	// moves the editor selection onto its matches.
	page.send(SCI_SETSEL, 0, 6);
	field->setSelection(0, 5);
	field->setFocus();
	pump(10);
	QApplication::clipboard()->clear();
	// The conflict must be real BEFORE the press — both the clipboard command
	// and Wrap carry the contested stroke, so the winner is decided by the
	// upstream table order, not by an accidentally unbound opponent.
	const QKeySequence contested(int(Qt::ControlModifier) + (cut ? Qt::Key_X : Qt::Key_C));
	expectActionStroke(*window, cut ? IDM_EDIT_CUT : IDM_EDIT_COPY, contested, cut ? QStringLiteral("focus-cut Cut") : QStringLiteral("focus-copy Copy"));
	expectActionStroke(*window, IDM_VIEW_WRAP, contested, QStringLiteral("focus conflict opponent Wrap"));
	const sptr_t wrapBefore = page.send(SCI_GETWRAPMODE);
	const sptr_t lengthBefore = page.send(SCI_GETLENGTH);
	pressWindowKey(*window, cut ? Qt::Key_X : Qt::Key_C, Qt::KeyboardModifiers(Qt::ControlModifier));
	check(QApplication::clipboard()->text() == QStringLiteral("query"),
		QString(cut ? "focus-cut: the field selection is cut into the clipboard, not the editor: " : "focus-copy: the field selection is copied, not the editor selection: ") + QApplication::clipboard()->text());
	if (cut)
		check(field->text() == QStringLiteral("-text"), "focus-cut: the field lost exactly its selection: " + field->text());
	else
		check(field->text() == QStringLiteral("query-text") && field->selectionStart() == 0,
			"focus-copy: copy leaves the field text and selection intact");
	check(page.send(SCI_GETLENGTH) == lengthBefore, "editor byte length untouched");
	check(selectionStart(*window) == 0 && selectionEnd(*window) == 6, "editor selection untouched");
	check(page.send(SCI_GETWRAPMODE) == wrapBefore, "the conflicted wrap never fired behind copy/cut");
	std::printf("PASS %s focus redirection: %s in the incremental field operates on the field selection, editor untouched despite its selection\n",
		russian() ? "Russian" : "English", cut ? "Ctrl+X cut" : "Ctrl+C copy");
	qApp->quit();
}

// IDM_EDIT_PASTE focus routing of NppCommands.cpp:639 — regression of stage
// 128b. The incremental field owns the focus and a selection, the document
// carries the query match selection, the clipboard is ABC. Whether the Paste
// arrives through the bare menu QAction or through a real Ctrl+V fighting a
// Wrap conflict, WM_PASTE of the original reaches the FOCUSED control: the
// field becomes "sABCnd" and the document stays byte-exact and clean. The
// editor paste itself must keep working through the very same paths.
void pasteStage(bool conflicted)
{
	auto *window = mainWindow();
	check(window, "main window exists for focus paste");
	resetDocument(*window, "xx second yy second zz\n");
	auto &page = editor(*window);
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("second"));
	pump(30);
	check(page.send(SCI_GETSELECTIONEMPTY) == 0, "paste: incremental match selected in the document");
	const auto docBytes = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	const QByteArray original = docBytes();
	check(!page.send(SCI_GETMODIFY), "paste: document starts clean");
	field->setSelection(1, 3);
	field->setFocus();
	pump(10);
	QApplication::clipboard()->setText(QStringLiteral("ABC"));
	pump(10);
	const QString tag = conflicted ? QStringLiteral("focus-paste") : QStringLiteral("paste-menu");
	if (conflicted)
	{
		// The conflict must be real BEFORE the press — Paste and Wrap both
		// carry Ctrl+V, so the winner is decided by the focus, not by an
		// accidentally unbound opponent.
		const QKeySequence contested(int(Qt::ControlModifier) + Qt::Key_V);
		expectActionStroke(*window, IDM_EDIT_PASTE, contested, QStringLiteral("focus-paste Paste"));
		expectActionStroke(*window, IDM_VIEW_WRAP, contested, QStringLiteral("focus-paste opponent Wrap"));
	}
	const sptr_t wrapBefore = page.send(SCI_GETWRAPMODE);
	if (conflicted)
		pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	else
		commandAction(*window, IDM_EDIT_PASTE)->trigger();
	pump(30);
	check(field->text() == QStringLiteral("sABCnd"),
		qPrintable(tag + ": the field selection is replaced by the paste, got '" + field->text() + "'"));
	check(docBytes() == original, qPrintable(tag + ": document byte-exact after the field paste"));
	check(!page.send(SCI_GETMODIFY), qPrintable(tag + ": document still clean after the field paste"));
	check(page.send(SCI_GETWRAPMODE) == wrapBefore, qPrintable(tag + ": the conflicted wrap never fired behind paste"));
	// Positive control: the very same path with the editor focused still
	// pastes into the document — the routing protects the field without
	// breaking the editing surface.
	page.setFocus();
	pump(10);
	page.send(SCI_SETSEL, 0, 0);
	pump(10);
	if (conflicted)
		pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	else
		commandAction(*window, IDM_EDIT_PASTE)->trigger();
	pump(30);
	const QByteArray pasted = docBytes();
	check(pasted != original && pasted.startsWith("ABC"), qPrintable(tag + ": editor paste still lands in the document"));
	check(page.send(SCI_GETMODIFY), qPrintable(tag + ": editor paste marks the document modified"));
	check(field->text() == QStringLiteral("sABCnd"), qPrintable(tag + ": the editor paste never touches the field"));
	// Leave nothing dirty behind: qApp::quit with a modified document opens
	// the save prompt of the exit flow and the probe would hang on the modal.
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == original, "positive-control paste undone byte-exact");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	std::printf("PASS %s focus redirection: %s replaces the field selection, document byte-exact and clean; editor paste intact\n",
		russian() ? "Russian" : "English", conflicted ? "conflicted Ctrl+V paste" : "menu Paste");
	std::fflush(stdout);
	qApp->quit();
}


// Regression stage of the empty-clipboard paste guard: a textless clipboard
// must paste NOTHING anywhere — no bytes, no selection loss, no dirty flag,
// no phantom undo step — through the physical keys, the menu action and the
// focused-field path alike, while meaningful content (whitespace, EOL-only)
// still pastes. The shapes mirror the user findings: clear(), a 1x1 image
// and the empty string all carry a live mimeData with empty text.
void emptyPasteStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for empty paste");
	auto &page = editor(*window);
	resetDocument(*window, "xx second yy second zz\n");
	const auto docBytes = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	const QByteArray original = docBytes();
	check(!page.send(SCI_GETMODIFY), "empty-paste: document starts clean");
	auto *clipboard = QApplication::clipboard();

	const QImage pixel(1, 1, QImage::Format_ARGB32);
	enum class Shape { Cleared, Image, EmptyString };
	auto expectNoOp = [&](Shape shape, const char *how, const std::function<void()> &act) {
		page.setFocus();
		pump(10);
		page.send(SCI_SETSEL, 0, 2);
		pump(10);
		switch (shape)
		{
			case Shape::Cleared: clipboard->clear(); break;
			case Shape::Image: clipboard->setImage(pixel); break;
			case Shape::EmptyString: clipboard->setText(QString()); break;
		}
		pump(10);
		const QByteArray beforeBytes = docBytes();
		const sptr_t anchorBefore = page.send(SCI_GETANCHOR);
		const sptr_t caretBefore = page.send(SCI_GETCURRENTPOS);
		check(anchorBefore != caretBefore, "empty-paste: selection armed");
		act();
		pump(30);
		const char *shapeName = shape == Shape::Cleared ? "clear()" : shape == Shape::Image ? "image" : "empty string";
		check(docBytes() == beforeBytes, qPrintable(QStringLiteral("empty-paste %1 %2: bytes untouched").arg(shapeName, how)));
		check(page.send(SCI_GETANCHOR) == anchorBefore && page.send(SCI_GETCURRENTPOS) == caretBefore,
			qPrintable(QStringLiteral("empty-paste %1 %2: selection preserved").arg(shapeName, how)));
		check(!page.send(SCI_GETMODIFY), qPrintable(QStringLiteral("empty-paste %1 %2: no dirty flag").arg(shapeName, how)));
		check(!page.send(SCI_CANUNDO), qPrintable(QStringLiteral("empty-paste %1 %2: no phantom undo step").arg(shapeName, how)));
	};

	// The physical Ctrl+V, the physical Shift+Insert and the bare menu action
	// — three distinct delivery paths into SCI_PASTE.
	for (Shape shape : {Shape::Cleared, Shape::Image, Shape::EmptyString})
	{
		expectNoOp(shape, "ctrl+v", [&] {
			pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
		});
		expectNoOp(shape, "shift+insert", [&] {
			pressWindowKey(*window, Qt::Key_Insert, Qt::KeyboardModifiers(Qt::ShiftModifier));
		});
		expectNoOp(shape, "menu", [&] {
			commandAction(*window, IDM_EDIT_PASTE)->trigger();
		});
	}

	// Multi-selection: both selections survive the empty paste untouched.
	page.setFocus();
	pump(10);
	clipboard->setImage(pixel);
	pump(10);
	page.send(SCI_SETMULTIPLESELECTION, 1);
	page.send(SCI_SETSELECTIONMODE, 0); // SC_SEL_STREAM
	page.send(SCI_SETSEL, 0, 2);
	page.send(SCI_ADDSELECTION, 12, 10);
	pump(10);
	check(page.send(SCI_GETSELECTIONS) == 2, "empty-paste multi: two selections armed");
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == original, "empty-paste multi: bytes untouched");
	check(page.send(SCI_GETSELECTIONS) == 2, "empty-paste multi: both selections preserved");
	check(page.send(SCI_GETSELECTIONNSTART, 1) == 10 && page.send(SCI_GETSELECTIONNEND, 1) == 12,
		"empty-paste multi: second selection range intact");
	check(!page.send(SCI_GETMODIFY) && !page.send(SCI_CANUNDO), "empty-paste multi: clean, no undo step");
	page.send(SCI_SETMULTIPLESELECTION, 0);

	// Positive controls: meaningful content still pastes through the very same
	// guard — plain text, whitespace-only and EOL-only clipboards included.
	for (const QByteArray payload : {QByteArray("ABC"), QByteArray(" \t"), QByteArray("\n")})
	{
		page.setFocus();
		pump(10);
		page.send(SCI_SETSEL, 0, 2);
		pump(10);
		clipboard->setText(QString::fromUtf8(payload));
		pump(10);
		pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
		pump(30);
		const QByteArray expected = payload + original.mid(2);
		check(docBytes() == expected, qPrintable(QStringLiteral("empty-paste positive [%1]: selection replaced by the payload").arg(QString::fromUtf8(payload.toHex()))));
		check(page.send(SCI_GETMODIFY), "empty-paste positive: paste marks modified");
		page.send(SCI_UNDO);
		pump(10);
		check(docBytes() == original, "empty-paste positive: undo restores byte-exact");
		page.send(SCI_EMPTYUNDOBUFFER);
		page.send(SCI_SETSAVEPOINT);
	}

	// The incremental field: a textless clipboard must not eat the field
	// selection either — the field accepts Ctrl+V in its own key handling.
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("second"));
	pump(30);
	field->setSelection(1, 3);
	field->setFocus();
	pump(10);
	clipboard->setImage(pixel);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(field->text() == QStringLiteral("second"), qPrintable("empty-paste field: text untouched, got '" + field->text() + "'"));
	check(field->selectionStart() == 1 && field->selectedText() == QStringLiteral("eco"),
		qPrintable("empty-paste field: selection preserved, start=" + QString::number(field->selectionStart())));
	// Same stroke with content still pastes into the field.
	clipboard->setText(QStringLiteral("XYZ"));
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(field->text() == QStringLiteral("sXYZnd"), qPrintable("empty-paste field positive: content pastes, got '" + field->text() + "'"));

	// Leave nothing dirty behind: a modified document on quit opens the save
	// prompt of the exit flow and the probe would hang on the modal.
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	std::printf("PASS %s empty clipboard paste: keys, menu and field are no-ops for clear/image/empty; selections, bytes, dirty and undo preserved; meaningful content still pastes\n",
		russian() ? "Russian" : "English");
	std::fflush(stdout);
	qApp->quit();
}


// A clipboard source whose text can be retrieved only a limited number of
// times — the shape of one-shot password-manager clipboards and of an owner
// that disappears mid-paste. Every retrieveData is counted.
class LimitedMime final : public QMimeData
{
public:
	QString payload;
	mutable int readsLeft = 0;
	mutable int reads = 0;

	bool hasFormat(const QString &mimeType) const override
	{
		return mimeType == QStringLiteral("text/plain");
	}
	QStringList formats() const override
	{
		return {QStringLiteral("text/plain")};
	}

protected:
	QVariant retrieveData(const QString &mimeType, QMetaType type) const override
	{
		Q_UNUSED(type);
		if (mimeType != QStringLiteral("text/plain"))
			return {};
		++reads;
		if (readsLeft-- > 0)
			return payload;
		return QString();
	}
};

// Regression stage of the single-snapshot paste: a read-limited source must
// paste its text exactly once and in full — the text that was read is the
// text that lands — and the exhausted source afterwards is the harmless
// no-op, never a selection deletion.
void oneshotPasteStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for oneshot paste");
	auto &page = editor(*window);
	resetDocument(*window, "xx second yy\n");
	const auto docBytes = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	const QByteArray original = docBytes();
	auto *clipboard = QApplication::clipboard();

	// Limit 1 — the harshest one-shot source: exactly one retrieval exists
	// for the whole paste action, and it must still land in full.
	auto *mime = new LimitedMime;
	mime->payload = QStringLiteral("TestPaste");
	mime->readsLeft = 1;
	clipboard->setMimeData(mime);
	pump(10);
	page.setFocus();
	pump(10);
	page.send(SCI_SETSEL, 0, 2);
	pump(10);
	commandAction(*window, IDM_EDIT_PASTE)->trigger();
	pump(30);
	check(docBytes() == "TestPaste second yy\n",
		qPrintable("oneshot limit-1: the single read pastes in full, got " + QString::fromUtf8(docBytes())));
	check(page.send(SCI_GETCURRENTPOS) == 9, qPrintable("oneshot limit-1: caret after the insertion, got " + QString::number(page.send(SCI_GETCURRENTPOS))));
	check(page.send(SCI_GETMODIFY), "oneshot limit-1: document modified by the real paste");
	const int readsAfterPaste = static_cast<const LimitedMime *>(clipboard->mimeData())->reads;
	check(readsAfterPaste <= 2, qPrintable("oneshot limit-1: at most one-two retrievals for the whole action, got " + QString::number(readsAfterPaste)));

	// The exhausted source: the same paste again must be the perfect no-op —
	// bytes, selection, no extra undo step.
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == original, "oneshot: undo of the real paste is byte-exact");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_SETSEL, 0, 2);
	pump(10);
	const QByteArray beforeSecond = docBytes();
	commandAction(*window, IDM_EDIT_PASTE)->trigger();
	pump(30);
	check(docBytes() == beforeSecond, "oneshot exhausted: bytes untouched");
	check(page.send(SCI_GETANCHOR) == 0 && page.send(SCI_GETCURRENTPOS) == 2, "oneshot exhausted: selection preserved");
	check(!page.send(SCI_GETMODIFY) && !page.send(SCI_CANUNDO), "oneshot exhausted: clean, no phantom undo");

	// The physical Ctrl+V keypress path with a fresh two-read source.
	auto *mime2 = new LimitedMime;
	mime2->payload = QStringLiteral("KeyPaste");
	mime2->readsLeft = 2;
	clipboard->setMimeData(mime2);
	pump(10);
	page.send(SCI_SETSEL, 0, 2);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == "KeyPaste second yy\n",
		qPrintable("oneshot key path: physical Ctrl+V pastes the snapshot, got " + QString::fromUtf8(docBytes())));
	page.send(SCI_UNDO);
	pump(10);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The multi-selection stream paste: full text at EVERY caret of the
	// read-limited source, single undo.
	auto *mime3 = new LimitedMime;
	mime3->payload = QStringLiteral("MM");
	mime3->readsLeft = 2;
	clipboard->setMimeData(mime3);
	pump(10);
	page.setFocus();
	pump(10);
	page.send(SCI_SETMULTIPLESELECTION, 1);
	page.send(SCI_SETSELECTIONMODE, 0);
	page.send(SCI_SETSEL, 0, 0);
	page.send(SCI_ADDSELECTION, 2, 2);
	pump(10);
	commandAction(*window, IDM_EDIT_PASTE)->trigger();
	pump(30);
	check(docBytes() == "MMxxMM second yy\n",
		qPrintable("oneshot multi: full text at every caret, got " + QString::fromUtf8(docBytes())));
	check(page.send(SCI_GETSELECTIONS) == 2, "oneshot multi: both carets survive");
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == original, "oneshot multi: single undo restores byte-exact");
	page.send(SCI_SETMULTIPLESELECTION, 0);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The incremental field: one-shot paste lands in the field exactly once,
	// the exhausted retry does not eat the field selection.
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("second"));
	pump(30);
	field->setSelection(1, 3);
	field->setFocus();
	pump(10);
	auto *mime4 = new LimitedMime;
	mime4->payload = QStringLiteral("FF");
	mime4->readsLeft = 1;
	clipboard->setMimeData(mime4);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(field->text() == QStringLiteral("sFFnd"), qPrintable("oneshot field: paste lands once, got " + field->text()));
	field->setSelection(1, 2);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(field->text() == QStringLiteral("sFFnd"), "oneshot field exhausted: field text untouched");
	check(field->selectionStart() == 1, "oneshot field exhausted: selection preserved");

	// A foreign document replacement while the clipboard waits must not
	// corrupt the waiting text: the snapshot already holds the bytes.
	resetDocument(*window, "zz yy\n");
	check(docBytes() == "zz yy\n", "oneshot: document replaced cleanly for the next profile");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	clipboard->clear();
	pump(10);

	std::printf("PASS %s oneshot paste: read-limited source pastes once in full in editor, keys, multi-caret and field; exhausted source is a no-op; single undo\n",
		russian() ? "Russian" : "English");
	std::fflush(stdout);
	qApp->quit();
}


// Regression stage of the reassigned-stroke pass-through: Undo seeded onto
// Shift+Insert must fire even with a textless clipboard — the empty-paste
// guard swallows only what would actually paste, never another command.
void reboundPasteStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for rebound paste");
	// The seeded XML gives Shift+Insert to Undo alone — Paste keeps only its
	// Ctrl+V row — so the reassigned command is the single unambiguous owner
	// of the stroke. The empty clipboard must never eat it.
	expectActionStroke(*window, IDM_EDIT_UNDO, QKeySequence(int(Qt::ShiftModifier) + Qt::Key_Insert),
		QStringLiteral("rebound Undo"));
	auto &page = editor(*window);
	resetDocument(*window, "base\n");
	const auto docBytes = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	page.setFocus();
	pump(10);
	page.send(SCI_SETSEL, 4, 4);
	QApplication::clipboard()->setText(QStringLiteral("seeded"));
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == "baseseeded\n", qPrintable("rebound: control paste landed, got " + QString::fromUtf8(docBytes())));
	// Populated clipboard first: the reassigned stroke is Undo business as
	// usual — never a paste, no matter what the clipboard carries.
	pressWindowKey(*window, Qt::Key_Insert, Qt::KeyboardModifiers(Qt::ShiftModifier));
	pump(30);
	check(docBytes() == "base\n",
		qPrintable("rebound: populated clipboard — reassigned Shift+Insert undoes, got " + QString::fromUtf8(docBytes())));
	page.send(SCI_REDO);
	pump(10);
	check(docBytes() == "baseseeded\n", "rebound: redo re-arms the undoable state");
	// The core requirement: a textless clipboard must not eat the reassigned
	// stroke — Undo fires exactly the same.
	QApplication::clipboard()->clear();
	pump(10);
	pressWindowKey(*window, Qt::Key_Insert, Qt::KeyboardModifiers(Qt::ShiftModifier));
	pump(30);
	check(docBytes() == "base\n",
		qPrintable("rebound: the reassigned Shift+Insert Undo fires past the empty clipboard, got " + QString::fromUtf8(docBytes())));
	// And the paste keys stay paste when nothing rebinds them: the empty
	// clipboard still deletes nothing.
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_SETSEL, 0, 2);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == "base\n" && page.send(SCI_GETANCHOR) == 0 && page.send(SCI_GETCURRENTPOS) == 2,
		"rebound: the plain paste key on the empty clipboard is still a strict no-op");
	check(!page.send(SCI_GETMODIFY) && !page.send(SCI_CANUNDO), "rebound: clean, no phantom undo anywhere");
	std::printf("PASS %s rebound paste: reassigned Shift+Insert fires Undo populated or empty; unbound paste keys stay safe no-ops\n",
		russian() ? "Russian" : "English");
	std::fflush(stdout);
	qApp->quit();
}

// Engine parity of the virtual space paste: Ctrl+V with the caret parked in
// the virtual void must realize the padding — spaces beyond the text, or the
// tab-aware indentation growth when the caret sits exactly on the line indent
// position — exactly as RealizeVirtualSpace of Editor.cxx does for the
// engine's own paste. The regression of the snapshot implementation pasted
// the text unpadded, landing it straight against the line end.
void virtualPasteStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for virtual paste");
	auto &page = editor(*window);
	const auto docBytes = [&page]() {
		const auto len = page.send(SCI_GETLENGTH);
		return QByteArray(reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, 0, len)), int(len));
	};
	page.setFocus();
	pump(10);

	// The exact reproduction: Cyrillic line end, 4 columns of virtual space,
	// a plain stream paste of ABC — the padding lands before the payload.
	resetDocument(*window, "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_GOTOPOS, 12);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 4);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, 4);
	pump(10);
	QApplication::clipboard()->setText(QStringLiteral("ABC"));
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	const QByteArray expectedA = QByteArray("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9    ABC\r\nsecond");
	check(docBytes() == expectedA,
		qPrintable("virtual: owner reproduction pads before pasting, got " + QString::fromUtf8(docBytes().toHex())));
	check(page.send(SCI_GETCURRENTPOS) == 19,
		qPrintable("virtual: caret past the payload at 19, got " + QString::number(page.send(SCI_GETCURRENTPOS))));
	check(page.send(SCI_GETSELECTIONNCARETVIRTUALSPACE, 0) == 0, "virtual: the caret carries no virtual space afterwards");
	// One undo step undoes padding and payload alike — the engine groups them.
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == QByteArray("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond"),
		"virtual: a single undo restores the original byte-exact");
	page.send(SCI_REDO);
	pump(10);
	check(docBytes() == expectedA, "virtual: redo re-applies the padded paste byte-exact");

	// Two carets in the virtual void of two lines: each line realizes its own
	// padding and the final carets track both insertions.
	resetDocument(*window, "ab\ncd\n");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_SETSELECTION, 2, 2);
	page.send(SCI_ADDSELECTION, 5, 5);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 2);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, 2);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 1, 1);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 1, 1);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("ab  ABC\ncd ABC\n"),
		qPrintable("virtual multi: both lines padded independently, got " + QString::fromUtf8(docBytes())));
	check(page.send(SCI_GETSELECTIONNCARET, 0) == 7 && page.send(SCI_GETSELECTIONNCARET, 1) == 14,
		qPrintable(QStringLiteral("virtual multi: carets %1/%2 past their payloads")
			.arg(page.send(SCI_GETSELECTIONNCARET, 0)).arg(page.send(SCI_GETSELECTIONNCARET, 1))));
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == QByteArray("ab\ncd\n"), "virtual multi: one undo restores everything byte-exact");

	// The indent-position realization: the caret exactly on the line indent
	// position grows the indentation tab-aware — tab width 4, tabs on, the
	// existing 4-column tab plus 3 virtual columns rewrites the indent as a
	// tab and three spaces rather than padding raw spaces into the void.
	resetDocument(*window, "\t\nx\n");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_SETTABWIDTH, 4);
	page.send(SCI_SETUSETABS, 1);
	check(page.send(SCI_GETLINEINDENTPOSITION, 0) == 1, "virtual indent: the tab line indents to position 1");
	page.send(SCI_GOTOPOS, 1);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 3);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, 3);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("\t   ABC\nx\n"),
		qPrintable("virtual indent: tab-aware indentation growth, got " + QString::fromUtf8(docBytes().toHex())));
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == QByteArray("\t\nx\n"), "virtual indent: undo restores byte-exact");

	// The shared path carries the read-only gate of its own — the editPaste
	// entry never passes through the checked caller, so a read-only document
	// must refuse the paste whichever entry performed it.
	resetDocument(*window, "locked\n");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_GOTOPOS, 3);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 2);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, 2);
	page.send(SCI_SETREADONLY, 1);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("locked\n") && !page.send(SCI_GETMODIFY),
		"virtual read-only: the direct paste refuses a read-only document");
	page.send(SCI_SETREADONLY, 0);

	// Regression one: a selection of REAL bytes pastes unpadded no matter how
	// much virtual space its caret carried — the engine's ClearSelection
	// collapses the range onto its start position and the caret's virtual
	// space dies with the deleted content.
	resetDocument(*window, "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_SETSELECTION, 12, 2);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 4);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	const QByteArray expectedR1 = QByteArray("\xD0\x9F\x41\x42\x43\r\nsecond");
	check(docBytes() == expectedR1,
		qPrintable("virtual sel-real: paste replaces unpadded, got " + QString::fromUtf8(docBytes().toHex())));
	check(page.send(SCI_GETCURRENTPOS) == 5,
		qPrintable("virtual sel-real: caret at 5, got " + QString::number(page.send(SCI_GETCURRENTPOS))));
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == QByteArray("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond"),
		"virtual sel-real: undo restores byte-exact");

	// Regression two: an all-virtual selection pastes at its NEARER edge —
	// anchor 2, caret 4 columns into the void means the two selected virtual
	// columns are replaced, so exactly two spaces precede the payload.
	resetDocument(*window, "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE | SCVS_RECTANGULARSELECTION);
	page.send(SCI_GOTOPOS, 12);
	page.send(SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, 4);
	page.send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, 2);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	const QByteArray expectedR2 = QByteArray("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9  ABC\r\nsecond");
	check(docBytes() == expectedR2,
		qPrintable("virtual sel-virtual: two spaces precede the payload, got " + QString::fromUtf8(docBytes().toHex())));
	check(page.send(SCI_GETCURRENTPOS) == 17,
		qPrintable("virtual sel-virtual: caret at 17, got " + QString::number(page.send(SCI_GETCURRENTPOS))));
	page.send(SCI_UNDO);
	pump(10);
	check(docBytes() == QByteArray("\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD1\x8B\xD0\xB9\r\nsecond"),
		"virtual sel-virtual: undo restores byte-exact");

	// Regression three: a protected range refuses the paste whole — the style
	// is protected when either not changeable OR not visible, matching
	// RangeContainsProtected of Editor.cxx.
	resetDocument(*window, "plain text\n");
	page.send(SCI_STYLESETCHANGEABLE, 0, 0);
	pump(10);
	page.send(SCI_SETSEL, 0, 10);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("plain text\n") && !page.send(SCI_GETMODIFY),
		qPrintable("virtual protected: unchangeable style refuses the paste, got " + QString::fromUtf8(docBytes())));
	page.send(SCI_STYLESETCHANGEABLE, 0, 1);
	page.send(SCI_SETSEL, 0, 10);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("ABC\n"),
		qPrintable("virtual protected positive: changeable again pastes, got " + QString::fromUtf8(docBytes())));
	// Invisible styles protect exactly alike.
	page.send(SCI_UNDO);
	pump(10);
	page.send(SCI_STYLESETVISIBLE, 0, 0);
	page.send(SCI_SETSEL, 0, 10);
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("plain text\n") && !page.send(SCI_GETMODIFY),
		"virtual protected-invisible: invisible style refuses the paste");
	page.send(SCI_STYLESETVISIBLE, 0, 1);
	pump(10);

	// Reentrancy: a clipboard owner whose retrieval moves the focus away —
	// the shape of the X11 round trip delivering events mid-read. The paste
	// must abort whole: nothing in the editor, nothing anywhere.
	resetDocument(*window, "reentrant\n");
	page.setFocus();
	pump(10);
	page.send(SCI_SETSEL, 0, 0);
	class FocusStealingMime final : public QMimeData
	{
	public:
		QWidget *thief = nullptr;
		bool hasFormat(const QString &mimeType) const override
		{
			return mimeType == QStringLiteral("text/plain");
		}
		QStringList formats() const override
		{
			return {QStringLiteral("text/plain")};
		}
	protected:
		QVariant retrieveData(const QString &mimeType, QMetaType type) const override
		{
			Q_UNUSED(type);
			if (mimeType != QStringLiteral("text/plain"))
				return {};
			if (thief)
				thief->setFocus();
			return QStringLiteral("STOLEN");
		}
	};
	auto *thiefField = new QLineEdit(window);
	thiefField->setText(QStringLiteral("thief"));
	thiefField->show();
	auto *stealingMime = new FocusStealingMime;
	stealingMime->thief = thiefField;
	QApplication::clipboard()->setMimeData(stealingMime);
	pump(10);
	page.setFocus();
	pump(10);
	pressWindowKey(*window, Qt::Key_V, Qt::KeyboardModifiers(Qt::ControlModifier));
	pump(30);
	check(docBytes() == QByteArray("reentrant\n"),
		qPrintable("reentrancy: focus stolen mid-read aborts the editor paste, got " + QString::fromUtf8(docBytes())));
	check(thiefField->text() == QStringLiteral("thief"),
		qPrintable("reentrancy: the new focus target receives nothing either, got '" + thiefField->text() + "'"));
	thiefField->deleteLater();
	pump(10);

	resetDocument(*window, "target\n");
	page.send(SCI_SETVIRTUALSPACEOPTIONS, 0);
	pump(10);
	std::printf("PASS %s virtual paste: engine RealizeVirtualSpace parity — owner reproduction, multi-caret, tab-aware indent, undo/redo, read-only, real-selection unpadded, virtual edge, protected, reentrancy\n",
		russian() ? "Russian" : "English");
	std::fflush(stdout);
	qApp->quit();
}

void focusPasteStage() { pasteStage(true); }
void pasteMenuStage() { pasteStage(false); }

void focusCopyStage() { copyCutStage(false); }
void focusCutStage() { copyCutStage(true); }

// IDM_FILE_NEW reassigned to Ctrl+Alt+I in the seeded XML — colliding with
// the default binding of IDM_SEARCH_FINDINCREMENT. Inside the incremental
// bar the dialog table translates first: the key must perform the ORIGINAL
// command's focusOrAdvance — the query advances to the next match and no
// document is created, even though New sits far earlier in winKeyDefs.
void focusIncFindStage(bool conflicted)
{
	auto *window = mainWindow();
	check(window, "main window exists for focus-incfind");
	const QKeySequence contested(int(Qt::ControlModifier | Qt::AltModifier) + Qt::Key_I);
	if (conflicted)
	{
		// Both contestants must hold the stroke before the press, or the
		// scenario proves nothing about the focus-table priority.
		expectActionStroke(*window, IDM_FILE_NEW, contested, QStringLiteral("incfind-conflict New"));
		expectActionStroke(*window, IDM_SEARCH_FINDINCREMENT, contested, QStringLiteral("incfind-conflict FindIncrement"));
	}
	resetDocument(*window, "xx second yy second zz\n");
	auto &page = editor(*window);
	openIncrementalBar(*window);
	auto *field = incrementalField(*window);
	field->setText(QStringLiteral("second"));
	pump(30);
	field->setFocus();
	pump(10);
	check(page.send(SCI_GETSELECTIONSTART) == 3, "incfind: initial match at 3, got " + QString::number(page.send(SCI_GETSELECTIONSTART)));
	const int docsBefore = tabCount(*window);
	pressWindowKey(*window, Qt::Key_I, Qt::KeyboardModifiers(Qt::ControlModifier | Qt::AltModifier));
	check(tabCount(*window) == docsBefore, "incfind: no new document inside the field");
	check(page.send(SCI_GETSELECTIONSTART) == 13, "incfind: advanced to the second match at 13, got " + QString::number(page.send(SCI_GETSELECTIONSTART)));
	if (!conflicted)
	{
		// The original dialog command with the focus OUTSIDE the edit field:
		// it returns the focus first and does not advance (FindReplaceDlg.cpp
		// IDM_SEARCH_FINDINCREMENT branch).
		if (auto *box = window->findChild<QCheckBox *>(QStringLiteral("incrementalMatchCase")))
		{
			box->setFocus();
			pump(10);
			pressWindowKey(*window, Qt::Key_I, Qt::KeyboardModifiers(Qt::ControlModifier | Qt::AltModifier));
			check(field->hasFocus(), "incfind: focus returns to the edit field first");
			check(page.send(SCI_GETSELECTIONSTART) == 13, "incfind: no advance while refocusing");
			check(tabCount(*window) == docsBefore, "incfind: still no new document");
		}
	}
	std::printf("PASS %s focus priority: Ctrl+Alt+I in the incremental bar performs focusOrAdvance with the live binding%s\n",
		russian() ? "Russian" : "English", conflicted ? " under the New conflict" : " on default bindings");
	qApp->quit();
}

void focusIncFindConflictStage() { focusIncFindStage(true); }
void focusIncFindDefaultStage() { focusIncFindStage(false); }

void verifyStaticUi(QDialog &mapper)
{
	check(mapper.isModal(), "mapper dialog is modal");
	check(mapper.windowTitle() == localized("Shortcut Mapper", "Управление Клавишами Быстрого Доступа"), "nativeLang dialog title");
	auto *tabs = control<QTabWidget>(mapper, "shortcutMapperTabs");
	const QStringList expectedTabs = russian()
		? QStringList{QStringLiteral("Основные"), QStringLiteral("Макросы"), QStringLiteral("Команды Запуска"), QStringLiteral("Плагины"), QStringLiteral("Scintilla")}
		: QStringList{QStringLiteral("Main menu"), QStringLiteral("Macros"), QStringLiteral("Run commands"), QStringLiteral("Plugin commands"), QStringLiteral("Scintilla commands")};
	check(tabs->count() == 5, "five mapper tabs");
	for (int i = 0; i < expectedTabs.size(); ++i)
		check(tabs->tabText(i) == expectedTabs[i], "nativeLang tab title " + tabs->tabText(i));
	check(control<QPushButton>(mapper, "shortcutMapperModify")->text() == localized("Modify", "Изменить"), "Modify button nativeLang text");
	check(control<QPushButton>(mapper, "shortcutMapperClear")->text() == localized("Clear", "Очистить"), "Clear button nativeLang text");
	check(control<QPushButton>(mapper, "shortcutMapperDelete")->text() == localized("Delete", "Удалить"), "Delete button nativeLang text");
	check(control<QPushButton>(mapper, "shortcutMapperClose")->text() == localized("Close", "За&крыть"), "Close button nativeLang text");
	check(control<QToolButton>(mapper, "shortcutMapperFilterClear")->text() == QStringLiteral("✕"), "filter clear button");
	const QStringList mainHeaders = russian()
		? QStringList{QStringLiteral("Имя"), QStringLiteral("Клавиши"), QStringLiteral("Категория")}
		: QStringList{QStringLiteral("Name"), QStringLiteral("Shortcut"), QStringLiteral("Category")};
	auto *mainTable = tableAt(mapper, 0);
	check(mainTable->columnCount() == 3, "main menu has a category column");
	for (int column = 0; column < 3; ++column)
		check(mainTable->horizontalHeaderItem(column)->text() == mainHeaders[column], "main column nativeLang title");
	auto *pluginTable = tableAt(mapper, 3);
	check(pluginTable->columnCount() == 3 && pluginTable->horizontalHeaderItem(2)->text() == localized("Plugin", "Плагины"), "plugin column nativeLang title");
	check(tableAt(mapper, 1)->columnCount() == 2 && tableAt(mapper, 2)->columnCount() == 2 && tableAt(mapper, 4)->columnCount() == 2,
		"macro/run/scintilla tabs have name+shortcut columns");
	check(mainTable->rowCount() > 300, "main menu rows are listed");
	check(tableAt(mapper, 1)->rowCount() == 3, "fixture macro rows are listed");
	check(tableAt(mapper, 2)->rowCount() == 3, "fixture run rows are listed");
	check(pluginTable->rowCount() >= 5, "plugin command rows are listed");
	check(tableAt(mapper, 4)->rowCount() > 80, "Scintilla rows are listed");
}

void verifyKeyTriggeredSelectAll(QMainWindow &window)
{
	auto &page = editor(window);
	const sptr_t length = page.send(SCI_GETLENGTH);
	check(length > 0, "mapper fixture document is non-empty");
	page.send(SCI_SETSEL, 0, 0);
	window.activateWindow();
	page.setFocus();
	pump(10);
	QTest::keyClick(&window, Qt::Key_F7, Qt::KeyboardModifiers(Qt::ControlModifier | Qt::ShiftModifier));
	pump(80);
	const sptr_t start = page.send(SCI_GETSELECTIONSTART);
	const sptr_t end = page.send(SCI_GETSELECTIONEND);
	check(start == 0 && end == length, "Ctrl+Shift+F7 live shortcut triggers Select All");
	page.send(SCI_SETSEL, 0, 0);
}

void verifyLiveStateAfterMainEdits(QMainWindow &window)
{
	auto *selectAll = commandAction(window, IDM_EDIT_SELECTALL);
	check(selectAll, "Select All menu action exists");
	check(selectAll->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F7"),
		"Select All QAction received the live custom shortcut: " + selectAll->shortcut().toString());
	verifyKeyTriggeredSelectAll(window);

	auto *macro = namedAction(window, QStringLiteral("Macro Renamed"));
	check(macro && macro->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F8"),
		"renamed macro is live in the Macro menu with its custom shortcut");
	auto *macroClear = namedAction(window, QStringLiteral("Macro Clear"));
	check(macroClear && macroClear->shortcut().isEmpty(), "cleared macro remains in the menu without a shortcut");
	check(!namedAction(window, QStringLiteral("Macro Delete")), "deleted macro disappeared from the menu");

	auto *run = namedAction(window, QStringLiteral("Run Renamed"));
	check(run && run->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F6"),
		"renamed run command is live in the Run menu with its custom shortcut");
	auto *runClear = namedAction(window, QStringLiteral("Run Clear"));
	check(runClear && runClear->shortcut().isEmpty(), "cleared run command remains in the menu without a shortcut");
	check(!namedAction(window, QStringLiteral("Run Delete")), "deleted run command disappeared from the menu");

	auto *pretty = namedAction(window, QStringLiteral("Pretty print"));
	check(pretty && pretty->shortcut().isEmpty(), "XML Tools Pretty print was cleared live after its modified state was proven");
}

void verifyXmlAfterMainEdits()
{
	expectInternalStroke(true, false, true, 0x76); // VK_F7
	expectMacro(QStringLiteral("Macro Renamed"), true, true, false, true, 0x77); // VK_F8
	expectMacro(QStringLiteral("Macro Clear"), true, false, false, false, 0);
	expectMacro(QStringLiteral("Macro Delete"), false);
	expectRun(QStringLiteral("Run Renamed"), true, true, false, true, 0x75); // VK_F6
	expectRun(QStringLiteral("Run Clear"), true, false, false, false, 0);
	expectRun(QStringLiteral("Run Delete"), false);
	expectPlugin(false, false, false, 0);
	expectScintilla(false, false, false, 0);
	expectForeignXml();
}

void editMacrosAndRunCommands(QDialog &mapper)
{
	chooseTab(mapper, 1);
	// The filter both narrows this tab and is remembered independently of the
	// other tabs; the ✕ button restores the complete fixture list.
	setFilter(mapper, QStringLiteral("Macro Edit"));
	check(tableAt(mapper, 1)->rowCount() == 1, "filter narrows macro rows");
	control<QToolButton>(mapper, "shortcutMapperFilterClear")->click();
	pump(10);
	check(tableAt(mapper, 1)->rowCount() == 3 && control<QLineEdit>(mapper, "shortcutMapperFilter")->text().isEmpty(),
		"✕ clears the filter and restores macro rows");
	setFilter(mapper, QStringLiteral("Macro Edit"));
	selectExactRow(mapper, 1, QStringLiteral("Macro Edit"));
	auto *nameCell = tableAt(mapper, 1)->item(0, 0);
	check(nameCell && nameCell->background().color() == QColor(255, 218, 218), "cross-tab conflicting macro row is highlighted");
	const QString okText = localized("No shortcut conflicts for this item.", "Конфликта клавиш — не обнаружено.");
	const QString info = control<QLabel>(mapper, "shortcutMapperInfo")->text();
	check(info != okText && info.contains(QStringLiteral("Pretty print")), "conflict info box names the cross-tab plugin conflict");
	modifySelected(mapper, [](QDialog &subdialog) {
		auto *conflict = control<QLabel>(subdialog, "shortcutEditConflict");
		const QString expected = russian() ? QStringLiteral("!!! НАЙДЕН КОНФЛИКТ !!!") : QStringLiteral("CONFLICT FOUND!");
		check(!conflict->isHidden() && conflict->text() == expected, "sub-dialog shows the localized live conflict warning");
		control<QLineEdit>(subdialog, "shortcutEditName")->setText(QStringLiteral("Macro Renamed"));
		setStroke(subdialog, true, false, true, QStringLiteral("F8"));
		check(conflict->isHidden(), "changing to Ctrl+Shift+F8 clears the live conflict warning");
	});
	expectMacro(QStringLiteral("Macro Renamed"), true, true, false, true, 0x77);

	setFilter(mapper, QStringLiteral("Macro Clear"));
	selectExactRow(mapper, 1, QStringLiteral("Macro Clear"));
	control<QPushButton>(mapper, "shortcutMapperClear")->click();
	pump(80);
	expectMacro(QStringLiteral("Macro Clear"), true, false, false, false, 0);

	setFilter(mapper, QStringLiteral("Macro Delete"));
	selectExactRow(mapper, 1, QStringLiteral("Macro Delete"));
	deleteSelected(mapper);
	expectMacro(QStringLiteral("Macro Delete"), false);

	chooseTab(mapper, 2);
	setFilter(mapper, QStringLiteral("Run Edit"));
	selectExactRow(mapper, 2, QStringLiteral("Run Edit"));
	modifySelected(mapper, [](QDialog &subdialog) {
		control<QLineEdit>(subdialog, "shortcutEditName")->setText(QStringLiteral("Run Renamed"));
		setStroke(subdialog, true, false, true, QStringLiteral("F6"));
	});
	expectRun(QStringLiteral("Run Renamed"), true, true, false, true, 0x75);

	setFilter(mapper, QStringLiteral("Run Clear"));
	selectExactRow(mapper, 2, QStringLiteral("Run Clear"));
	control<QPushButton>(mapper, "shortcutMapperClear")->click();
	pump(80);
	expectRun(QStringLiteral("Run Clear"), true, false, false, false, 0);

	setFilter(mapper, QStringLiteral("Run Delete"));
	selectExactRow(mapper, 2, QStringLiteral("Run Delete"));
	deleteSelected(mapper);
	expectRun(QStringLiteral("Run Delete"), false);
}

void editMainMenuCommand(QDialog &mapper)
{
	chooseTab(mapper, 0);
	setFilter(mapper, QStringLiteral("Ctrl+A"));
	selectExactRow(mapper, 0, QStringLiteral("Ctrl+A"), 1);
	modifySelected(mapper, [](QDialog &subdialog) {
		check(control<QLineEdit>(subdialog, "shortcutEditName")->isReadOnly(), "main-menu command name is read-only");
		setStroke(subdialog, true, false, true, QStringLiteral("F7"));
	});
	expectInternalStroke(true, false, true, 0x76);
}

void editPluginCommand(QDialog &mapper, QMainWindow &window)
{
	chooseTab(mapper, 3);
	setFilter(mapper, QStringLiteral("Pretty print"));
	selectExactRow(mapper, 3, QStringLiteral("Pretty print"));
	modifySelected(mapper, [](QDialog &subdialog) {
		setStroke(subdialog, true, true, true, QStringLiteral("F9"));
	});
	expectPlugin(true, true, true, 0x78);
	auto *pretty = namedAction(window, QStringLiteral("Pretty print"));
	check(pretty && pretty->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Alt+Shift+F9"),
		"XML Tools Pretty print QAction received its modified shortcut live");
	selectExactRow(mapper, 3, QStringLiteral("Pretty print"));
	control<QPushButton>(mapper, "shortcutMapperClear")->click();
	pump(80);
	expectPlugin(false, false, false, 0);
	check(pretty->shortcut().isEmpty(), "XML Tools Pretty print Clear removes the live QAction shortcut");
}

// STATE_SCINTILLA of the original never offers Clear: the button and the
// context-menu action stay disabled and the handler itself is a no-op, so no
// single action may erase the whole binding set of a scintilla command.
void verifyScintillaClearExclusion(QDialog &mapper)
{
	chooseTab(mapper, 4);
	setFilter(mapper, QStringLiteral("SCI_LINEDELETE"));
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	check(!control<QPushButton>(mapper, "shortcutMapperClear")->isEnabled(),
		"Clear button is disabled for a scintilla row with bindings");
	// Even a synthetic click on the disabled button must leave the XML intact.
	const QByteArray xmlBefore = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	control<QPushButton>(mapper, "shortcutMapperClear")->click();
	pump(80);
	const QByteArray xmlAfterClick = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	check(xmlAfterClick == xmlBefore, "clicking disabled Clear does not erase scintilla bindings");
	bool inspected = false;
	bool clearEnabled = true;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (inspected)
			return;
		auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
		if (!popup)
			return;
		inspected = true;
		const auto actions = popup->actions();
		check(actions.size() >= 3, "scintilla context menu lists its actions");
		clearEnabled = actions.at(2)->isEnabled();
		popup->close();
	});
	watcher.start();
	emit tableAt(mapper, 4)->customContextMenuRequested(QPoint(6, 6));
	watcher.stop();
	check(inspected, "scintilla context menu appeared");
	check(!clearEnabled, "context-menu Clear is disabled for scintilla");
	pump(40);
	std::printf("PASS scintilla clear exclusion: button and context action disabled, bindings intact\n");
}

void editScintillaCommand(QDialog &mapper)
{
	chooseTab(mapper, 4);
	setFilter(mapper, QStringLiteral("SCI_LINEDELETE"));
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	// The duplicate scan of the original covers the list INCLUDING the
	// current element: re-applying the unchanged stroke is never offered.
	modifySelected(mapper, [](QDialog &subdialog) {
		check(control<QListWidget>(subdialog, "shortcutEditKeyList")->count() == 1, "Scintilla sub-dialog lists its current key");
		check(!control<QPushButton>(subdialog, "shortcutEditApply")->isEnabled(),
			"Apply refuses the unchanged stroke as a duplicate of the current element");
		check(!control<QPushButton>(subdialog, "shortcutEditAdd")->isEnabled(),
			"Add refuses the unchanged stroke as a duplicate of the current element");
		// Abandon without modifications.
	}, /*expectRefusal*/ false);
	// The unchanged dialog produced no edit — XML must still hold the default.
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	modifySelected(mapper, [](QDialog &subdialog) {
		setStroke(subdialog, true, false, true, QStringLiteral("U"), true);
	});
	expectScintilla(true, false, true, int('U'));
	// ScintillaKeyMap of the original accepts OK unconditionally: apply a
	// valid stroke, then type a bare letter — Add/Apply turn off, OK stays
	// enabled and saves the APPLIED list without the invalid candidate.
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	modifySelected(mapper, [](QDialog &subdialog) {
		setStroke(subdialog, true, false, true, QStringLiteral("T"), true);
		auto *apply = control<QPushButton>(subdialog, "shortcutEditApply");
		check(!apply->isEnabled(), "after applying, Apply refuses the now-present stroke");
		setStroke(subdialog, false, false, false, QStringLiteral("A"));
		check(!control<QPushButton>(subdialog, "shortcutEditAdd")->isEnabled(), "bare letter refuses Add after a valid apply");
		check(!apply->isEnabled(), "bare letter refuses Apply after a valid apply");
		check(control<QListWidget>(subdialog, "shortcutEditKeyList")->count() == 1, "the applied list still holds exactly one key");
	});
	// OK saved the applied Ctrl+Shift+T and dropped the unapplied bare A.
	expectScintilla(true, false, true, int('T'));
	// The last key is disabled through Modify/None/Apply exactly as the
	// original prescribes — never through Clear.
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	modifySelected(mapper, [](QDialog &subdialog) {
		auto *keys = control<QComboBox>(subdialog, "shortcutEditKey");
		keys->setCurrentIndex(0);
		pump(10);
		auto *apply = control<QPushButton>(subdialog, "shortcutEditApply");
		check(apply->isEnabled(), "None keeps Apply enabled for the sole key");
		apply->click();
		pump(10);
	});
	expectScintilla(false, false, false, 0);
	std::printf("PASS scintilla list logic: duplicate-including-current refused, OK saves applied list past invalid candidate, None/Apply disables the last key\n");
}

// isValid() of the original applies inside every tab of the edit sub-dialog:
// a bare letter without Ctrl/Alt never enables OK/Apply, OK refuses to close
// the dialog and correction of the stroke re-enables acceptance live. Cancel
// afterwards leaves the recorded XML byte-identical.
void verifyInvalidStrokeRefusal(QDialog &mapper)
{
	chooseTab(mapper, 1);
	setFilter(mapper, QStringLiteral("Macro Renamed"));
	selectExactRow(mapper, 1, QStringLiteral("Macro Renamed"));
	// Macro Renamed already carries Ctrl+Shift+F8 from the edit scenario; the
	// refusal must not disturb that recorded stroke.
	const QByteArray xmlBefore = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	bool filled = false;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (filled)
			return;
		auto *subdialog = visibleDialog("shortcutEditDialog");
		if (!subdialog)
			return;
		filled = true;
		auto *ok = acceptButton(*subdialog);
		check(ok, "sub-dialog OK exists");
		setStroke(*subdialog, false, false, false, QStringLiteral("U"));
		check(!ok->isEnabled(), "bare letter refuses OK in the mapper sub-dialog");
		ok->click();
		pump(20);
		check(subdialog->isVisible(), "clicking OK while invalid does not close the sub-dialog");
		// Correction: Ctrl+Shift+U is valid again — acceptance becomes possible.
		control<QCheckBox>(*subdialog, "shortcutEditCtrl")->setChecked(true);
		control<QCheckBox>(*subdialog, "shortcutEditShift")->setChecked(true);
		pump(10);
		check(ok->isEnabled(), "correcting the stroke re-enables OK live");
		subdialog->reject();
	});
	watcher.start();
	control<QPushButton>(mapper, "shortcutMapperModify")->click();
	watcher.stop();
	check(filled, "invalid stroke sub-dialog was driven");
	pump(120);
	const QByteArray xmlAfter = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	check(xmlAfter == xmlBefore, "cancel after the invalid stroke leaves shortcuts.xml byte-identical");
	expectMacro(QStringLiteral("Macro Renamed"), true, true, false, true, 0x77); // still Ctrl+Shift+F8
	std::printf("PASS invalid stroke refusal: OK disabled, close refused, correction live, cancel byte-identical\n");
}

// The Scintilla multi-key editor refuses the same invalid stroke both for a
// freshly added key and for modifying the existing one, while clearing the
// key stays enabled.
void verifyScintillaInvalidRefusal(QDialog &mapper)
{
	chooseTab(mapper, 4);
	setFilter(mapper, QStringLiteral("SCI_LINEDELETE"));
	selectExactRow(mapper, 4, QStringLiteral("SCI_LINEDELETE"));
	const QByteArray xmlBefore = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	bool filled = false;
	QTimer watcher;
	watcher.setInterval(10);
	QObject::connect(&watcher, &QTimer::timeout, [&] {
		if (filled)
			return;
		auto *subdialog = visibleDialog("shortcutEditDialog");
		if (!subdialog)
			return;
		filled = true;
		setStroke(*subdialog, false, false, false, QStringLiteral("U"));
		auto *add = control<QPushButton>(*subdialog, "shortcutEditAdd");
		auto *apply = control<QPushButton>(*subdialog, "shortcutEditApply");
		check(!add->isEnabled(), "bare letter refuses Scintilla Add");
		check(!apply->isEnabled(), "bare letter refuses Scintilla Apply");
		auto *keys = control<QComboBox>(*subdialog, "shortcutEditKey");
		keys->setCurrentIndex(0); // empty stroke — clearing the one key stays possible
		pump(10);
		check(apply->isEnabled(), "clearing the sole Scintilla key keeps Apply enabled");
		subdialog->reject();
	});
	watcher.start();
	control<QPushButton>(mapper, "shortcutMapperModify")->click();
	watcher.stop();
	check(filled, "scintilla invalid stroke sub-dialog was driven");
	pump(120);
	const QByteArray xmlAfter = QCryptographicHash::hash(shortcutsBytes(), QCryptographicHash::Sha256).toHex();
	check(xmlAfter == xmlBefore, "cancel after the invalid scintilla stroke leaves shortcuts.xml byte-identical");
	std::printf("PASS scintilla invalid stroke refusal: add/apply disabled, clearing stays possible, cancel byte-identical\n");
}

// The non-menu toggle row of the Main menu tab: localized nativeLang name of
// id 50005, Macro category, the default Ctrl+Shift+R of Parameters.cpp:480 —
// and the row must be editable exactly like a menu command.
void verifyToggleRow(QDialog &mapper, const QString &expectedKeys)
{
	chooseTab(mapper, 0);
	setFilter(mapper, toggleName());
	auto *table = tableAt(mapper, 0);
	const int row = findExactRow(*table, toggleName(), 0);
	check(row >= 0, "toggle macro recording row exists in the main tab");
	auto *keysCell = table->item(row, 1);
	auto *categoryCell = table->item(row, 2);
	check(keysCell && keysCell->text() == expectedKeys,
		"toggle row shows its binding: " + (keysCell ? keysCell->text() : QStringLiteral("<none>")));
	check(categoryCell && categoryCell->text() == localized("Macro", "Макросы"),
		"toggle row carries the Macro category: " + (categoryCell ? categoryCell->text() : QStringLiteral("<none>")));
	setFilter(mapper, QString());
	pump(10);
}

void editToggleCommand(QDialog &mapper)
{
	verifyToggleRow(mapper, QStringLiteral("Ctrl+Shift+R"));
	chooseTab(mapper, 0);
	setFilter(mapper, toggleName());
	selectExactRow(mapper, 0, toggleName());
	check(!control<QPushButton>(mapper, "shortcutMapperDelete")->isEnabled(),
		"Delete stays disabled for the non-menu toggle row exactly like for menu commands");
	modifySelected(mapper, [](QDialog &subdialog) {
		check(control<QLineEdit>(subdialog, "shortcutEditName")->isReadOnly(), "toggle command name is read-only");
		// Ctrl+Shift+P is the default Playback binding of the same fixture
		// profile: the conflict warning of the original must name it live.
		setStroke(subdialog, true, false, true, QStringLiteral("P"));
		auto *conflict = control<QLabel>(subdialog, "shortcutEditConflict");
		const QString expected = russian() ? QStringLiteral("!!! НАЙДЕН КОНФЛИКТ !!!") : QStringLiteral("CONFLICT FOUND!");
		check(!conflict->isHidden() && conflict->text() == expected, "toggle row exposes the live conflict against Playback");
		setStroke(subdialog, true, false, true, QStringLiteral("F10"));
		check(conflict->isHidden(), "changing to Ctrl+Shift+F10 clears the toggle conflict warning");
	});
	expectToggleStroke(true, false, true, 0x79); // VK_F10
	std::printf("PASS toggle row: localized Macro-category row, conflict warning, reassignment in XML\n");
}

// The reassignment is live without any restart. These key events need the
// modal mapper closed — they run from the main stage body afterwards.
void verifyToggleLiveAfterReassign(QMainWindow &window)
{
	// Real key events with the focus inside the editor; the default stroke
	// is inert from the reassignment on.
	pressToggleKey(window, false);
	check(!recordingActive(window), "Ctrl+Shift+R no longer toggles after the reassignment");
	pressToggleKey(window, true);
	check(recordingActive(window), "Ctrl+Shift+F10 starts the recording live");
	pressToggleKey(window, true);
	check(!recordingActive(window), "Ctrl+Shift+F10 stops the recording live");
	auto *action = toggleAction(window);
	check(action && action->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F10"),
		"hidden toggle action carries the reassigned shortcut live");
	std::printf("PASS toggle reassignment live through real key events\n");
}

void mainStage()
{
	auto *window = mainWindow();
	check(window, "main window exists");
	check(namedAction(*window, QStringLiteral("Macro Edit")), "fixture macro loaded into the menu");
	check(namedAction(*window, QStringLiteral("Run Edit")), "fixture run command loaded into the menu");
	check(namedAction(*window, QStringLiteral("Pretty print")), "XML Tools plugin loaded");
	openMapper(*window, [&](QDialog &mapper) {
		verifyStaticUi(mapper);
		editMacrosAndRunCommands(mapper);
		editMainMenuCommand(mapper);
		editToggleCommand(mapper);
		editPluginCommand(mapper, *window);
		verifyInvalidStrokeRefusal(mapper);
		verifyScintillaInvalidRefusal(mapper);
		verifyScintillaClearExclusion(mapper);
		editScintillaCommand(mapper);
		closeMapper(mapper);
	});
	verifyLiveStateAfterMainEdits(*window);
	verifyToggleLiveAfterReassign(*window);
	verifyXmlAfterMainEdits();
	std::printf("PASS %s shortcut mapper main-stage UI, live bindings, XML persistence and foreign-node preservation\n",
		russian() ? "Russian" : "English");
	qApp->quit();
}

void restartStage()
{
	auto *window = mainWindow();
	check(window, "main window exists after restart");
	auto *selectAll = commandAction(*window, IDM_EDIT_SELECTALL);
	check(selectAll && selectAll->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F7"),
		"Select All custom shortcut was restored after the real process restart");
	verifyKeyTriggeredSelectAll(*window);
	check(namedAction(*window, QStringLiteral("Macro Renamed")), "renamed macro restored after restart");
	check(!namedAction(*window, QStringLiteral("Macro Delete")), "deleted macro stayed deleted after restart");
	check(namedAction(*window, QStringLiteral("Run Renamed")), "renamed run command restored after restart");
	check(!namedAction(*window, QStringLiteral("Run Delete")), "deleted run command stayed deleted after restart");

	openMapper(*window, [&](QDialog &mapper) {
		chooseTab(mapper, 0);
		setFilter(mapper, QStringLiteral("Ctrl+Shift+F7"));
		selectExactRow(mapper, 0, QStringLiteral("Ctrl+Shift+F7"), 1);
		control<QPushButton>(mapper, "shortcutMapperClear")->click();
		pump(80);
		closeMapper(mapper);
	});
	check(selectAll->shortcut().isEmpty(), "Clear on the restored main-menu binding removes the live QAction shortcut");
	expectInternalStroke(false, false, false, 0);

	// The reassigned non-menu toggle survived the real process restart.
	expectToggleStroke(true, false, true, 0x79);
	auto *action = toggleAction(*window);
	check(action && action->shortcut().toString(QKeySequence::PortableText) == QStringLiteral("Ctrl+Shift+F10"),
		"hidden toggle action restored its custom shortcut after restart");
	pressToggleKey(*window, false);
	check(!recordingActive(*window), "Ctrl+Shift+R stays inert after the restart");
	pressToggleKey(*window, true);
	check(recordingActive(*window), "Ctrl+Shift+F10 starts recording after the restart");
	pressToggleKey(*window, true);
	check(!recordingActive(*window), "Ctrl+Shift+F10 stops recording after the restart");

	// Clear on the restored row: the entry falls to Key=0, the live action
	// loses the binding and no stroke toggles any more.
	openMapper(*window, [&](QDialog &mapper) {
		chooseTab(mapper, 0);
		setFilter(mapper, toggleName());
		selectExactRow(mapper, 0, toggleName());
		control<QPushButton>(mapper, "shortcutMapperClear")->click();
		pump(80);
		closeMapper(mapper);
	});
	expectToggleStroke(false, false, false, 0);
	check(action->shortcut().isEmpty(), "Clear on the toggle row removes the live shortcut");
	pressToggleKey(*window, true);
	check(!recordingActive(*window), "cleared Ctrl+Shift+F10 no longer toggles");
	pressToggleKey(*window, false);
	check(!recordingActive(*window), "cleared Ctrl+Shift+R stays inert as well");
	std::printf("PASS %s shortcut mapper restart restoration, toggle persistence and Clear\n", russian() ? "Russian" : "English");
	qApp->quit();
}

// Third process on the same profile: the cleared non-menu binding must stay
// cleared — the Key=0 entry of shortcuts.xml is authoritative exactly like
// the original treats it, never a fallback to the default Ctrl+Shift+R.
void clearedStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for the cleared stage");
	expectToggleStroke(false, false, false, 0);
	auto *action = toggleAction(*window);
	check(action && action->shortcut().isEmpty(), "cleared toggle binding stays empty after the second restart");
	pressToggleKey(*window, true);
	check(!recordingActive(*window), "Ctrl+Shift+F10 stays inert after the cleared restart");
	pressToggleKey(*window, false);
	check(!recordingActive(*window), "Ctrl+Shift+R does not resurrect after the cleared restart");
	openMapper(*window, [&](QDialog &mapper) {
		verifyToggleRow(mapper, QString());
		closeMapper(mapper);
	});
	std::printf("PASS %s cleared toggle binding survives the restart, default not resurrected\n", russian() ? "Russian" : "English");
	qApp->quit();
}

void corruptStage()
{
	auto *window = mainWindow();
	check(window, "main window exists for corrupt XML stage");
	const QByteArray before = shortcutsBytes();
	check(before == "<<< broken xml not a document", "corrupt fixture is in place");
	openMapper(*window, [&](QDialog &mapper) {
		chooseTab(mapper, 0);
		setFilter(mapper, QStringLiteral("Ctrl+A"));
		selectExactRow(mapper, 0, QStringLiteral("Ctrl+A"), 1);
		modifySelected(mapper, [](QDialog &subdialog) {
			setStroke(subdialog, true, false, true, QStringLiteral("F7"));
		}, true);
		closeMapper(mapper);
	});
	check(shortcutsBytes() == before, "corrupt shortcuts.xml bytes remain byte-for-byte identical after the refused edit");
	std::printf("PASS %s shortcut mapper corrupt-file refusal without overwrite\n", russian() ? "Russian" : "English");
	qApp->quit();
}

void schedule()
{
	QTimer::singleShot(50, [] {
		pump(50);
		const QString mode = stage();
		if (mode == QStringLiteral("main"))
			mainStage();
		else if (mode == QStringLiteral("restart"))
			restartStage();
		else if (mode == QStringLiteral("conflict-a"))
			conflictAStage();
		else if (mode == QStringLiteral("conflict-b"))
			conflictBStage();
		else if (mode == QStringLiteral("conflict-c"))
			conflictCStage();
		else if (mode == QStringLiteral("focus-new"))
			focusNewStage();
		else if (mode == QStringLiteral("focus-copy"))
			focusCopyStage();
		else if (mode == QStringLiteral("focus-cut"))
			focusCutStage();
		else if (mode == QStringLiteral("focus-paste"))
			focusPasteStage();
		else if (mode == QStringLiteral("paste-menu"))
			pasteMenuStage();
		else if (mode == QStringLiteral("empty-paste"))
			emptyPasteStage();
		else if (mode == QStringLiteral("oneshot-paste"))
			oneshotPasteStage();
		else if (mode == QStringLiteral("rebound-paste"))
			reboundPasteStage();
		else if (mode == QStringLiteral("virtual-paste"))
			virtualPasteStage();
		else if (mode == QStringLiteral("focus-incfind"))
			focusIncFindConflictStage();
		else if (mode == QStringLiteral("focus-incfind-default"))
			focusIncFindDefaultStage();
		else if (mode == QStringLiteral("cleared"))
			clearedStage();
		else if (mode == QStringLiteral("corrupt"))
			corruptStage();
		else
			qFatal("shortcut-mapper: unknown PREVIEW_SM_STAGE [%s]", qPrintable(mode));
	});
}

} // namespace

Q_COREAPP_STARTUP_FUNCTION(schedule)
