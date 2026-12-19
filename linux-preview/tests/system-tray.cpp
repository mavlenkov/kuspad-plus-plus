// Behavioural probe of the system tray MISC preference — the four positions
// of IDC_COMBO_SYSTRAY_ACTION_CHOICE (6307) with the IDC_SYSTRAY_STATIC
// (6308) caption, NppGUI::_isMinimizedToTray / GUIConfig TrayIcon of the
// original (0 none, 1 minimize, 2 close, 3 both), the WM_SYSCOMMAND
// interception of NppBigSwitch.cpp:3163 and IDR_SYSTRAYPOPUP_MENU of
// Notepad_plus.rc. The probe registers its own minimal StatusNotifierWatcher
// on the private session bus of the harness — a virtual D-Bus object, no moc
// — and drives the tray through the real org.kde.StatusNotifierItem methods
// exactly like a tray host would.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"
#include "system-tray.h"
#include "ui-language.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusVirtualObject>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QVariantMap>
#include <QXmlStreamReader>
#include <QPushButton>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStackedWidget>
#include <QSystemTrayIcon>
#include <QTest>
#include <QTabWidget>
#include <QTimer>
#include <QWindow>
#include <xcb/xcb.h>
#include <cstdio>

namespace {

const int Activate = 43101, NewDoc = 43102, NewPaste = 43103, OpenFile = 43104, FindFiles = 43013, CloseTray = 43105;

void check(bool passed, const char *message)
{
	if (!passed)
		qFatal("System tray: %s", message);
}

void pass(const char *message)
{
	std::printf("PASS %s\n", message);
	std::fflush(stdout);
	std::exit(0);
}

void settle(int ms = 150)
{
	QTimer::singleShot(ms, qApp, [] { });
	QCoreApplication::processEvents(QEventLoop::AllEvents, ms);
	QCoreApplication::processEvents();
}

void pump(int ms)
{
	// QTest::qWait of the sibling probes: a real wait that keeps processing
	// events — plain processEvents returns the moment the queue is empty,
	// so bus round trips and the forwarded launch would race the probe.
	QTest::qWait(ms);
}

// org.kde.StatusNotifierWatcher as a virtual object — no moc. Beyond the
// plain happy path of stage 77 this watcher implements the properties the
// client's verification reads and the failure shapes of the real world:
// a registration refused with an error, a host that never exists, a hung
// implementation that accepts the name yet never answers, foreign-only
// item lists and the different service/path normalization forms.
// The mode comes from the probe environment — the shipped editor carries
// no test switches; this watcher lives entirely inside the probe.
static QString watcherMode()
{
	return QString::fromUtf8(qgetenv("PREVIEW_TRAYWATCHER_MODE"));
}

class TestWatcher final : public QDBusVirtualObject
{
public:
	QStringList items;      // activation targets: the service tokens of every registration
	QStringList itemForms;  // the full normalized RegisteredStatusNotifierItems entries
	QStringList senders;    // the sender unique names parallel to items
	bool hostAlive = true;  // the host half of the watcher can die on its own
	bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
	{
		const auto member = message.member();
		const auto iface = message.interface();
		if (iface == QLatin1String("org.freedesktop.DBus.Properties"))
		{
			if (member == QLatin1String("GetAll"))
			{
				if (watcherMode() == QLatin1String("hung"))
					return true; // accepted and never answered — the hung watcher shape
				if (watcherMode() == QLatin1String("brokenprops"))
				{
					// The real-world nonconformant implementation: registrations
					// are accepted and items accumulate, yet the properties of
					// the interface itself are answered with ServiceUnknown.
					connection.send(message.createErrorReply(QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown"),
						QStringLiteral("no such service in this broken watcher")));
					return true;
				}
				QVariantMap values;
				values.insert(QStringLiteral("IsStatusNotifierHostRegistered"),
					hostAlive && watcherMode() != QLatin1String("hostless"));
				values.insert(QStringLiteral("ProtocolVersion"), 0);
				if (watcherMode() == QLatin1String("foreign"))
					values.insert(QStringLiteral("RegisteredStatusNotifierItems"),
						QStringList{QStringLiteral("org.kde.StatusNotifierItem-1-1/StatusNotifierItem")});
				else
					values.insert(QStringLiteral("RegisteredStatusNotifierItems"), itemForms);
				connection.send(message.createReply(QVariant::fromValue(values)));
				return true;
			}
			if (member == QLatin1String("Get"))
			{
				if (watcherMode() == QLatin1String("brokenprops"))
				{
					connection.send(message.createErrorReply(QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown"),
						QStringLiteral("no such service in this broken watcher")));
					return true;
				}
				const auto args = message.arguments();
				if (args.size() == 2)
				{
					const auto property = args.at(1).toString();
					if (property == QLatin1String("IsStatusNotifierHostRegistered"))
					{
						connection.send(message.createReply(QVariant::fromValue(
							QDBusVariant(QVariant(hostAlive && watcherMode() != QLatin1String("hostless"))))));
						return true;
					}
					if (property == QLatin1String("RegisteredStatusNotifierItems"))
					{
						connection.send(message.createReply(QVariant::fromValue(QDBusVariant(
							watcherMode() == QLatin1String("foreign")
								? QVariant(QStringList{QStringLiteral("org.kde.StatusNotifierItem-1-1/StatusNotifierItem")})
								: QVariant(itemForms)))));
						return true;
					}
				}
			}
			return false;
		}
		if (member == QLatin1String("RegisterStatusNotifierItem") || member == QLatin1String("RegisterStatusNotifierHost"))
		{
			if (watcherMode() == QLatin1String("hung"))
				return true; // the call is never answered — exactly the frozen implementation
			if (watcherMode() == QLatin1String("regerror") && member == QLatin1String("RegisterStatusNotifierItem"))
			{
				connection.send(message.createErrorReply(QStringLiteral("org.kde.StatusNotifierWatcher.Refused"),
					QStringLiteral("registration refused by the test watcher")));
				return true;
			}
			const auto args = message.arguments();
			if (!args.isEmpty() && member == QLatin1String("RegisterStatusNotifierItem"))
			{
				// The argument may be a service or an object path; the sender
				// completes a bare path exactly like the real watchers do.
				const QString argument = args.first().toString();
				QString service = argument, path = QStringLiteral("/StatusNotifierItem");
				if (argument.startsWith(QLatin1Char('/')))
					service = message.service();
				else if (argument.contains(QLatin1Char('/')))
				{
					service = argument.section(QLatin1Char('/'), 0, 0);
					path = QLatin1Char('/') + argument.section(QLatin1Char('/'), 1);
				}
				if (service.isEmpty())
					service = message.service();
				items.append(service);
				senders.append(message.service());
				// The normalization form of the items property is a watcher
				// implementation detail — KDE writes service/path, smaller
				// watchers keep the bare service.
				if (watcherMode() == QLatin1String("forms-bare"))
					itemForms.append(service);
				else
					itemForms.append(service + path);
				std::fprintf(stderr, "watcher: registered %s\n", qPrintable(items.last()));
			}
			connection.send(message.createReply());
			return true;
		}
		return false;
	}
	QString introspect(const QString &) const override
	{
		return QStringLiteral(
			"<interface name=\"org.kde.StatusNotifierWatcher\">"
			"<method name=\"RegisterStatusNotifierItem\"><arg type=\"s\" direction=\"in\"/></method>"
			"<method name=\"RegisterStatusNotifierHost\"><arg type=\"s\" direction=\"in\"/></method>"
			"<property name=\"IsStatusNotifierHostRegistered\" type=\"b\" access=\"read\"/>"
			"<property name=\"ProtocolVersion\" type=\"i\" access=\"read\"/>"
			"<property name=\"RegisteredStatusNotifierItems\" type=\"as\" access=\"read\"/>"
			"<signal name=\"StatusNotifierItemRegistered\"><arg type=\"s\"/></signal>"
			"<signal name=\"StatusNotifierItemUnregistered\"><arg type=\"s\"/></signal>"
			"<signal name=\"StatusNotifierHostUnregistered\"/>"
			"</interface>");
	}
};

// Emit one watcher signal exactly like the real implementation would — a
// plain signal message on the bus, no object ownership needed.
void emitWatcherSignal(const QString &name, const QString &argument = QString())
{
	auto signal = QDBusMessage::createSignal(QStringLiteral("/StatusNotifierWatcher"),
		QStringLiteral("org.kde.StatusNotifierWatcher"), name);
	if (!argument.isEmpty())
		signal << argument;
	QDBusConnection::sessionBus().send(signal);
}

TestWatcher &watcher()
{
	static TestWatcher instance;
	return instance;
}

bool watcherUp()
{
	auto bus = QDBusConnection::sessionBus();
	if (!bus.isConnected())
		qFatal("System tray: no session bus in the harness");
	if (!bus.registerVirtualObject(QStringLiteral("/StatusNotifierWatcher"), &watcher(), QDBusConnection::SubPath))
		qFatal("System tray: cannot export the test watcher object");
	if (!bus.registerService(QStringLiteral("org.kde.StatusNotifierWatcher")))
		qFatal("System tray: cannot own the watcher name");
	return true;
}

void watcherDown()
{
	auto bus = QDBusConnection::sessionBus();
	bus.unregisterService(QStringLiteral("org.kde.StatusNotifierWatcher"));
	// A name that lingered in the object tree would still answer; remove both.
	bus.unregisterObject(QStringLiteral("/StatusNotifierWatcher"), QDBusConnection::UnregisterTree);
}

// Call one org.kde.StatusNotifierItem method of the registered client exactly
// like the host would — asynchronously, since probe and client share the
// process and a blocking call would deadlock the bus.
void callTrayMethod(const QString &name)
{
	check(!watcher().items.isEmpty(), "no StatusNotifierItem ever registered with the test watcher");
	std::fprintf(stderr, "probe: items=%s target=%s\n", qPrintable(watcher().items.join(",")), qPrintable(watcher().items.last()));
	auto message = QDBusMessage::createMethodCall(watcher().items.last(), QStringLiteral("/StatusNotifierItem"),
		QStringLiteral("org.kde.StatusNotifierItem"), name);
	message << 0 << 0;
	QDBusConnection::sessionBus().asyncCall(message);
}

QMainWindow &window()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return *main;
	qFatal("System tray: no main window");
}

QAction &action(QObject &scope, int id)
{
	for (auto *a : scope.findChildren<QAction *>())
		if (a->data().toInt() == id)
			return *a;
	qFatal("System tray: missing command %d", id);
}

QTabWidget *mainTabs(QMainWindow &window)
{
	return window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
}

QSystemTrayIcon *trayIcon(QMainWindow &window)
{
	return window.findChild<QSystemTrayIcon *>(QStringLiteral("systemTrayIcon"));
}

// Wait until the predicate holds or die trying — every hidden/visible
// transition crosses the bus and the window system asynchronously.
template <typename F>
void waitFor(F &&predicate, const char *what, int rounds = 100)
{
	for (int i = 0; i < rounds; ++i)
	{
		pump(60);
		if (predicate())
			return;
	}
	qFatal("System tray: %s", what);
}

// The preferences dialog is modal exec(): everything past the trigger must
// run inside its nested event loop, exactly like the preferences-language
// probe — the body is scheduled BEFORE the action fires.
void openPreferencesMisc(QMainWindow &window, std::function<void(QDialog &)> body)
{
	QTimer::singleShot(0, &window, [body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if (!dialog)
			qFatal("System tray: preferences did not open");
		auto *list = dialog->findChild<QListWidget *>();
		if (!list)
			qFatal("System tray: preferences categories exist");
		bool found = false;
		for (int row = 0; row < list->count(); ++row)
			if (list->item(row)->text() == NppUiLanguage::attribute("Preference/MISC", "title"))
			{
				list->setCurrentRow(row);
				found = true;
				break;
			}
		if (!found)
			qFatal("System tray: no MISC category");
		QCoreApplication::processEvents();
		body(*dialog);
	});
	action(window, IDM_SETTING_PREFERENCE).trigger();
}

void closePreferences()
{
	if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
	{
		for (auto *button : dialog->findChildren<QPushButton *>())
			if (button->isVisible() && button->text() == NppUiLanguage::dialog("Preference", 6001))
			{
				button->click();
				pump(150);
				return;
			}
		dialog->close();
		pump(150);
	}
}

// A spontaneous close exactly like the title bar button or Alt+F4: the real
// WM_DELETE_WINDOW client message on the X11 connection of the application,
// not the programmatic close() of the Exit command. The xcb platform turns
// it into the spontaneous QCloseEvent the original means by SC_CLOSE.
void injectSystemClose(QMainWindow &window)
{
	auto *x11app = qApp->nativeInterface<QNativeInterface::QX11Application>();
	if (!x11app)
		qFatal("System tray: the probe needs the xcb platform of the x11 harness");
	auto *connection = static_cast<xcb_connection_t *>(x11app->connection());
	auto intern = [connection](const char *name) {
		const auto cookie = xcb_intern_atom(connection, 0, static_cast<uint16_t>(strlen(name)), name);
		auto *reply = xcb_intern_atom_reply(connection, cookie, nullptr);
		const xcb_atom_t atom = reply ? reply->atom : XCB_ATOM_NONE;
		free(reply);
		return atom;
	};
	const xcb_atom_t protocols = intern("WM_PROTOCOLS");
	const xcb_atom_t deleteWindow = intern("WM_DELETE_WINDOW");
	check(protocols != XCB_ATOM_NONE && deleteWindow != XCB_ATOM_NONE, "WM atoms exist");
	xcb_client_message_event_t message{};
	message.response_type = XCB_CLIENT_MESSAGE;
	message.format = 32;
	message.window = static_cast<xcb_window_t>(window.winId());
	message.type = protocols;
	message.data.data32[0] = deleteWindow;
	message.data.data32[1] = XCB_CURRENT_TIME;
	xcb_send_event(connection, 0, static_cast<xcb_window_t>(window.winId()), XCB_EVENT_MASK_NO_EVENT, reinterpret_cast<const char *>(&message));
	xcb_flush(connection);
	pump(200);
}

bool anyModal();
void cancelModal();
// The dirty-document save prompt is a nested exec(): once it opens, control
// never returns to the injecting probe code until the dialog closes. Every
// assertion about it must therefore ride a timer scheduled BEFORE the close
// or exit trigger — the timer then fires inside the nested loop itself.
void expectModalCancel(int delay, std::function<void()> continuation)
{
	QTimer::singleShot(delay, qApp, [continuation] {
		if (!anyModal())
			qFatal("System tray: expected modal prompt");
		cancelModal();
		if (continuation)
			QTimer::singleShot(200, qApp, [continuation] { continuation(); });
	});
}

void minimizeToTrayAndVerify(QMainWindow &);
void activateAndVerify(QMainWindow &);
void openPreferencesMisc(QMainWindow &, std::function<void(QDialog &)>);

void stageUnit()
{
	check(NppSystemTray::mode(QSettings()) == NppSystemTray::None, "default is sta_none");
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	for (int value = 0; value <= 3; ++value)
	{
		settings.setValue(NppSystemTray::key, value);
		settings.sync();
		QSettings reloaded(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		check(NppSystemTray::mode(reloaded) == value, "numeric positions round-trip");
	}
	settings.setValue(NppSystemTray::key, QStringLiteral("garbage"));
	settings.sync();
	{
		QSettings reloaded(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		check(NppSystemTray::mode(reloaded) == NppSystemTray::None, "corrupted content falls back to sta_none");
		settings.setValue(NppSystemTray::key, 7);
		settings.sync();
		QSettings outOfRange(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		check(NppSystemTray::mode(outOfRange) == NppSystemTray::None, "out-of-range clamps to sta_none");
	}
	check(!NppSystemTray::minimizeToTray(0) && NppSystemTray::minimizeToTray(1) && !NppSystemTray::minimizeToTray(2) && NppSystemTray::minimizeToTray(3), "minimize bits");
	check(!NppSystemTray::closeToTray(0) && !NppSystemTray::closeToTray(1) && NppSystemTray::closeToTray(2) && NppSystemTray::closeToTray(3), "close bits");
	settings.remove(NppSystemTray::key);
	settings.sync();
	pass("unit: four positions round-trip, corruption and out-of-range fall back to sta_none, interception bits exact");
}

void stageUi()
{
	auto &win = window();
	openPreferencesMisc(win, [](QDialog &dialog) {
	auto *choice = dialog.findChild<QComboBox *>(QStringLiteral("trayMode"));
	check(choice && choice->isVisible(), "tray mode combo visible on MISC");
	check(choice->count() == 4, "exactly four positions");
	// The exact original order sta_none/sta_minimize/sta_close/sta_minimize_close,
	// captions straight out of the active catalog — identical computation on
	// both sides, so this pins the wiring rather than a copy of the text.
	for (int i = 0; i < 4; ++i)
	{
		check(!choice->itemText(i).isEmpty(), "non-empty localized position");
		check(choice->itemText(i) == NppUiLanguage::combo("Preference/MISC", 6307, i), "position caption matches the catalog");
		check(choice->itemData(i).toInt() == i, "position data is the sta index");
	}
	bool labelFound = false;
	for (auto *label : dialog.findChildren<QLabel *>())
		if (label->isVisible() && label->text() == NppUiLanguage::dialog("Preference/MISC", 6308))
			labelFound = true;
	check(labelFound, "system tray static caption present");
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	const QString seeded = qEnvironmentVariable("PREVIEW_TRAY_SEEDED");
	if (seeded.isEmpty())
		check(choice->currentIndex() == 0, "fresh profile selects No action");
	else if (seeded == QLatin1String("garbage"))
		check(choice->currentIndex() == 0, "corrupted key shows No action");
	else
		check(choice->currentIndex() == seeded.toInt(), "seeded key preselects its position");
	// Live write like CBN_SELCHANGE of preferenceDlg.cpp: every selection
	// persists at once in the flat ini key.
	choice->setCurrentIndex(2);
	pump(80);
	settings.sync();
	check(settings.value(NppSystemTray::key).toInt() == 2, "selection persists to the ini key at once");
	choice->setCurrentIndex(seeded.isEmpty() || seeded == QLatin1String("garbage") ? 0 : seeded.toInt());
	pump(80);
	closePreferences();
	pass("ui: four positions in original order, localized captions, static, default/seeded/corrupt selection, live persistence");
	});
}

// The independent expectation of the Menu/TrayIcon captions: read straight
// out of the original nativeLang XML of the active language, never through
// the application's own catalog pipeline — exactly the reference style of
// the preferences-language probe.
QString xmlTrayCaption(const QString &language, int id, const char *fallback)
{
	// The compile-time absolute source path anchors the lookup exactly like
	// the preferences-language probe — the runtime working directory of the
	// harness is an isolated case dir that knows nothing about the tree.
	const QDir tests = QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir();
	for (const QString &candidate : {language, QStringLiteral("english")})
	{
		QFile file(tests.filePath(QStringLiteral("../../PowerEditor/installer/nativeLang/") + candidate + QStringLiteral(".xml")));
		if (!file.open(QIODevice::ReadOnly))
			continue;
		QXmlStreamReader xml(&file);
		bool inside = false;
		while (!xml.atEnd())
		{
			xml.readNext();
			// Only the items of the TrayIcon menu section itself — the
			// command ids exist nowhere else, but the pin must name its tree.
			if (xml.isStartElement() && xml.name() == u"TrayIcon")
				inside = true;
			else if (xml.isEndElement() && xml.name() == u"TrayIcon")
				inside = false;
			else if (inside && xml.isStartElement() && xml.name() == u"Item" && xml.attributes().value("id").toString().toInt() == id)
			{
				const auto name = xml.attributes().value("name").toString();
				if (!name.isEmpty())
					return name;
			}
		}
	}
	return QString::fromLatin1(fallback);
}

// The tray menu of IDR_SYSTRAYPOPUP_MENU: exact order, exact objects, exact
// localized captions of Menu/TrayIcon.
void checkMenu(QMainWindow &win)
{
	auto *menu = win.findChild<QMenu *>(QStringLiteral("systemTrayMenu"));
	check(menu, "tray menu exists");
	QStringList names;
	for (auto *entry : menu->actions())
		if (!entry->isSeparator())
			names.append(entry->objectName());
	const QStringList want = {QStringLiteral("trayActivate"), QStringLiteral("trayNew"), QStringLiteral("trayNewPaste"),
		QStringLiteral("trayOpen"), QStringLiteral("trayFindFiles"), QStringLiteral("trayClose")};
	if (names != want)
		qFatal("System tray: menu order %s", qPrintable(names.join(',')));
	const int ids[] = {Activate, NewDoc, NewPaste, OpenFile, FindFiles, CloseTray};
	const char *fallbacks[] = {"Activate", "New", "New and Paste", "Open...", "Find in Files...", "Close Tray Icon"};
	const QString language = QString::fromUtf8(qgetenv("NPP_UI_LANGUAGE"));
	int index = 0;
	for (auto *entry : menu->actions())
	{
		if (entry->isSeparator())
			continue;
		// The runtime catalog substitutes the application self-name exactly
		// like every other menu: apply the same rule to the reference.
		const QString want = xmlTrayCaption(language, ids[index], fallbacks[index])
			.replace(QLatin1String("Notepad++"), QString::fromUtf8("Кусьпад++"));
		if (entry->text() != want)
			qFatal("System tray: menu caption %d got [%s] want [%s]", index, qPrintable(entry->text()), qPrintable(want));
		++index;
	}
}

ScintillaEditBase &editorOf(QMainWindow &win)
{
	auto *tabs = mainTabs(win);
	check(tabs && tabs->currentWidget(), "a current document exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

void appendText(QMainWindow &win, const char *text)
{
	auto &editor = editorOf(win);
	const auto end = editor.send(SCI_GETLENGTH);
	editor.send(SCI_INSERTTEXT, end, reinterpret_cast<sptr_t>(text));
}

bool anyModal()
{
	return QApplication::activeModalWidget() != nullptr;
}

void cancelModal()
{
	auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
	check(dialog, "a modal prompt is up");
	if (auto *box = qobject_cast<QMessageBox *>(dialog))
	{
		if (auto *cancel = box->button(QMessageBox::Cancel))
		{
			cancel->click();
			pump(120);
			return;
		}
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::RejectRole)
			{
				button->click();
				pump(120);
				return;
			}
	}
	qFatal("System tray: no cancel button in the modal prompt");
}

void stageNone()
{
	watcherUp();
	auto &win = window();
	check(NppSystemTray::mode(QSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus")) == 0, "fresh profile is sta_none");
	// Plain minimization of the original: the window minimizes and stays
	// exactly there — no icon object is ever created without a tray mode.
	win.showMinimized();
	pump(400);
	check(win.isMinimized() && win.isVisible(), "none mode: minimized stays minimized and visible");
	check(!trayIcon(win), "none mode: no tray icon object exists");
	win.showNormal();
	pump(200);
	check(!win.isMinimized() && win.isVisible(), "restored from the plain minimization");
	// System close in sta_none is the real close path: a dirty document
	// brings up the save prompt instead of any hiding.
	appendText(win, "x");
	pump(80);
	expectModalCancel(700, [&win] {
		check(win.isVisible(), "cancelled close keeps the window up");
		// Live mode transitions through the preference control itself, the
		// CBN_SELCHANGE path of the original: a mode selected while the editor
		// runs governs the very next minimize, and switching back restores
		// the plain behaviour without any restart.
		openPreferencesMisc(win, [&win](QDialog &dialog) {
			auto *choice = dialog.findChild<QComboBox *>(QStringLiteral("trayMode"));
			check(choice, "tray combo present for the transition");
			choice->setCurrentIndex(1);
			pump(120);
			closePreferences();
			pump(150);
			win.showMinimized();
			waitFor([&win] { return !win.isVisible(); }, "live switch to sta_minimize did not hide into the tray");
			check(trayIcon(win), "tray icon exists after the live switch");
			activateAndVerify(win);
			openPreferencesMisc(win, [&win](QDialog &again) {
				auto *choice2 = again.findChild<QComboBox *>(QStringLiteral("trayMode"));
				check(choice2 && choice2->currentIndex() == 1, "the live selection persists into the reopened dialog");
				choice2->setCurrentIndex(0);
				pump(120);
				closePreferences();
				pump(150);
				win.showMinimized();
				pump(400);
				check(win.isMinimized() && win.isVisible(), "switching back to sta_none restores the plain minimize at once");
				check(!trayIcon(win), "no tray object after switching back");
				win.showNormal();
				pump(150);
				pass("none: minimize and system close keep their plain behaviour, no tray object, dirty prompt intact, live mode transitions both ways");
			});
		});
	});
	injectSystemClose(win);
}

void minimizeToTrayAndVerify(QMainWindow &win)
{
	std::fprintf(stderr, "trace: minimizing\n");
	win.showMinimized();
	waitFor([&win] { return !win.isVisible(); }, "window did not hide into the tray on minimize");
	check(win.isMinimized() || !win.isVisible(), "hidden state consistent");
	auto *tray = trayIcon(win);
	check(tray, "tray icon object exists after hiding");
	waitFor([tray] { return tray->isVisible(); }, "tray icon never became visible");
	std::fprintf(stderr, "trace: hidden and tray visible\n");
	check(!watcher().items.isEmpty(), "the client registered with the test watcher");
}

void activateAndVerify(QMainWindow &win)
{
	std::fprintf(stderr, "trace: activating\n");
	callTrayMethod(QStringLiteral("Activate"));
	for (int i = 0; i < 100; ++i)
	{
		pump(60);
		if (win.isVisible() && !win.isMinimized())
			break;
		if (i == 99)
			qFatal("System tray: window did not restore on Activate — visible=%d minimized=%d maximized=%d state=%x",
				win.isVisible(), win.isMinimized(), win.isMaximized(), static_cast<unsigned>(win.windowState()));
	}
	// doTrayIcon(REMOVE) of the original destroys the notification icon
	// outright — the Qt object must follow it out of the object tree rather
	// than merely hiding. The lookup re-runs inside the poll: holding the
	// pointer across the destruction would be a use-after-free of the probe.
	waitFor([&win] { return trayIcon(win) == nullptr; }, "tray icon was not removed on restoration");
	std::fprintf(stderr, "trace: restored\n");
}

void stageMinimize()
{
	watcherUp();
	auto &win = window();
	// Undo survival across the hide: type, hide, restore, undo.
	appendText(win, "undo-probe");
	pump(80);
	minimizeToTrayAndVerify(win);
	// The menu object is created lazily with the first hiding, exactly like
	// the icon itself — its order and captions pin down here.
	checkMenu(win);
	activateAndVerify(win);
	// The restoration is only real when the editor takes the keyboard back.
	// isActiveWindow alone cannot prove it — on a bare Xvfb without any
	// window manager activation semantics are vestigial — so the evidence
	// here is the input path itself: the focus widget is the editor and
	// typed text lands in the document.
	auto *tabs = mainTabs(win);
	auto &editor = editorOf(win);
	waitFor([&editor] { return QApplication::focusWidget() == &editor; }, "editor is not the focus widget after restoration");
	{
		const auto lengthBeforeKeys = editor.send(SCI_GETLENGTH);
		QTest::keyClicks(QApplication::focusWidget(), QStringLiteral("qf"));
		pump(120);
		check(editor.send(SCI_GETLENGTH) == lengthBeforeKeys + 2, "typed characters reach the document after restoration");
		// Scintilla may coalesce adjacent typing into one undo action or keep
		// the two characters apart — undo until the probe text is gone.
		for (int undo = 0; undo < 4 && editor.send(SCI_GETLENGTH) != lengthBeforeKeys; ++undo)
		{
			editor.send(SCI_UNDO);
			pump(40);
		}
		check(editor.send(SCI_GETLENGTH) == lengthBeforeKeys, "focus probe text undone");
	}
	// Undo reaches back across the whole hide/restore round trip.
	const auto before = editor.send(SCI_GETLENGTH);
	editor.send(SCI_UNDO);
	pump(80);
	check(editor.send(SCI_GETLENGTH) < before, "undo still reaches across the tray round trip");

	std::fprintf(stderr, "trace: maximized section\n");
	// The backend teardown of the removed icon is an asynchronous bus round
	// trip — re-hiding must wait for the dust of the restoration to settle,
	// exactly like the desktop reality of a user not clicking within the
	// same millisecond.
	waitFor([] { return true; }, "unreachable", 1);
	pump(1200);
	// Maximized restoration of the popup commands of the original.
	win.showMaximized();
	pump(150);
	minimizeToTrayAndVerify(win);
	activateAndVerify(win);
	pump(150);
	check((win.windowState() & Qt::WindowMaximized) != 0, "maximized window restores maximized");
	win.showNormal();
	pump(120);

	std::fprintf(stderr, "trace: middle-click section\n");
	// The middle button is New and Paste of the original: clipboard text in
	// a fresh untitled document.
	QApplication::clipboard()->setText(QStringLiteral("tray-paste-probe"));
	pump(100);
	const int tabsBefore = tabs->count();
	minimizeToTrayAndVerify(win);
	callTrayMethod(QStringLiteral("SecondaryActivate"));
	waitFor([&win] { return win.isVisible(); }, "window did not restore on the middle click");
	waitFor([tabs, tabsBefore] { return tabs->count() == tabsBefore + 1; }, "middle click did not create the new document");
	auto &pasted = editorOf(win);
	{
		const auto length = pasted.send(SCI_GETLENGTH);
		QByteArray content(length + 1, 0);
		pasted.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
		check(content.startsWith("tray-paste-probe"), "clipboard content landed in the new document");
	}

	std::fprintf(stderr, "trace: dialog section\n");
	// Modeless dialogs minimize with the window and come back with it.
	action(win, IDM_SEARCH_FIND).trigger();
	pump(250);
	QDialog *findDialog = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *dialog = qobject_cast<QDialog *>(widget); dialog && dialog->isVisible() && !qobject_cast<QMainWindow *>(dialog))
			findDialog = dialog;
	check(findDialog, "modeless find dialog visible before hiding");
	minimizeToTrayAndVerify(win);
	check(!findDialog->isVisible(), "modeless dialog hides with the window");
	activateAndVerify(win);
	waitFor([findDialog] { return findDialog->isVisible(); }, "modeless dialog did not come back");
	findDialog->close();
	pump(120);
	pass("minimize: hide/activate round trip, keyboard input restored, maximized restore, middle-click New and Paste, undo survival, modeless dialog follows");
}

void stageClose()
{
	watcherUp();
	auto &win = window();
	// sta_close: the system close hides, no prompt — the dirty document is
	// simply still there afterwards, exactly like the original.
	appendText(win, "close-probe");
	pump(80);
	injectSystemClose(win);
	waitFor([&win] { return !win.isVisible(); }, "system close did not hide into the tray in sta_close");
	check(!anyModal(), "no save prompt on the tray close — the document is never in question");
	auto *tray = trayIcon(win);
	check(tray && tray->isVisible(), "tray icon visible after the close hiding");
	activateAndVerify(win);
	// Undo/ dirty state intact after the round trip.
	auto *tabs = mainTabs(win);
	auto &dirtyEditor = editorOf(win);
	check(dirtyEditor.send(SCI_GETMODIFY) != 0, "dirty document survives the tray round trip dirty");
	// The explicit Exit command must NOT re-enter the tray: the real close
	// path asks the save question for the dirty document.
	expectModalCancel(700, [&win] {
		check(win.isVisible(), "explicit Exit never hides the window");
		// Close Tray Icon of the menu means a REAL exit as well: restore
		// first, then the ordinary close logic — cancelling it leaves the
		// editor visible, never hidden.
		injectSystemClose(win);
		waitFor([&win] { return !win.isVisible(); }, "second close hides again");
		auto *menu = win.findChild<QMenu *>(QStringLiteral("systemTrayMenu"));
		check(menu, "tray menu exists after the round trips");
		expectModalCancel(800, [&win] {
			check(win.isVisible(), "Close Tray Icon restores before the real close");
			auto *tray2 = trayIcon(win);
			check(!tray2 || !tray2->isVisible(), "cancelled exit drops the tray icon");
			pass("close: system close hides without prompting, explicit Exit stays real, Close Tray Icon exits really, cancel safe");
		});
		for (auto *entry : menu->actions())
			if (entry->objectName() == QLatin1String("trayClose"))
			{
				entry->trigger();
				break;
			}
	});
	action(win, IDM_FILE_EXIT).trigger();
}

void stageServiceLoss()
{
	watcherUp();
	auto &win = window();
	minimizeToTrayAndVerify(win);
	// The watcher service dying under a hidden window is the invisible-window
	// trap: the editor must come back on its own, immediately.
	watcherDown();
	waitFor([&win] { return win.isVisible(); }, "window did not come back when the tray service vanished");
	pass("service loss: the hidden window restores itself when the watcher vanishes");
}

void stageUnavailable()
{
	// No watcher anywhere on the bus: the tray can never take the window, so
	// minimize stays a plain minimize and the system close is the real close.
	auto &win = window();
	win.showMinimized();
	pump(500);
	check(win.isMinimized() && win.isVisible(), "no tray service: minimize stays plainly minimized");
	check(!trayIcon(win) || !trayIcon(win)->isVisible(), "no tray service: nothing hides");
	win.showNormal();
	pump(150);
	appendText(win, "unavailable-probe");
	pump(80);
	expectModalCancel(700, [&win] {
		check(win.isVisible(), "cancelled close keeps the window up");
		pass("unavailable: without a watcher nothing ever hides, close falls back to the real close");
	});
	injectSystemClose(win);
}

void stageForward()
{
	watcherUp();
	auto &win = window();
	minimizeToTrayAndVerify(win);
	// The mono-instance handoff of the original: a second launch with a file
	// forwards it into this hidden instance — NPPM_INTERNAL_RESTOREFROMMINIMIZED
	// reactivates the window and the document opens.
	const QString probeFile = QDir::current().filePath(QStringLiteral("forwarded-document.txt"));
	// The forwarder is an ordinary user launch, not a probe carrier: its
	// environment sheds the preload and the stage marker, or the startup
	// hook would schedule the probe inside the short-lived forwarder too.
	auto environment = QProcessEnvironment::systemEnvironment();
	environment.remove(QStringLiteral("LD_PRELOAD"));
	environment.remove(QStringLiteral("PREVIEW_SYSTEMTRAY_STAGE"));
	auto *forwarder = new QProcess(qApp);
	forwarder->setProcessEnvironment(environment);
	forwarder->setProcessChannelMode(QProcess::MergedChannels);
	forwarder->start(QCoreApplication::applicationFilePath(), {probeFile});
	if (!forwarder->waitForStarted(5000))
		qFatal("System tray: the forwarded launch never started");
	QTimer::singleShot(4500, qApp, [forwarder] {
		if (forwarder->state() == QProcess::NotRunning)
			std::fprintf(stderr, "probe: forwarder rc=%d out=[%s]\n", forwarder->exitCode(), qPrintable(QString::fromUtf8(forwarder->readAll())));
		else
			std::fprintf(stderr, "probe: forwarder still running out=[%s]\n", qPrintable(QString::fromUtf8(forwarder->readAll())));
	});
	waitFor([&win] { return win.isVisible(); }, "forwarded launch did not restore the hidden window");
	auto *tabs = mainTabs(win);
	waitFor([tabs] {
		for (int i = 0; i < tabs->count(); ++i)
			if (tabs->tabText(i).contains(QLatin1String("forwarded-document")))
				return true;
		return false;
	}, "forwarded document did not open");
	pass("forward: the mono-instance file handoff restores the hidden window and opens the document");
}

// The shared shape of the registration-failure stages: the window hides
// into what it believes is a working tray, and the bounded verification
// must bring it back on its own — no activation, no user anywhere — with
// every unsaved byte intact. The wait itself running to completion is the
// proof the GUI thread never blocked on the broken watcher.
void hideAndExpectSelfRestore(QMainWindow &win, const char *what)
{
	appendText(win, "selfrestore-probe");
	pump(80);
	win.showMinimized();
	waitFor([&win] { return !win.isVisible(); }, "window did not hide into the tray");
	// Hiding began — the tray may even look requested-visible application-side.
	waitFor([&win] { return win.isVisible() && !win.isMinimized(); }, what);
	auto &editor = editorOf(win);
	const auto length = editor.send(SCI_GETLENGTH);
	QByteArray content(length + 1, 0);
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
	check(content.contains("selfrestore-probe"), "unsaved text survives the failed-tray round trip");
}

void stageRegError()
{
	watcherUp();
	auto &win = window();
	hideAndExpectSelfRestore(win, "registration refused: window stayed hidden without any usable icon");
	pass("regerror: refused registration restores the window, edits preserved, GUI never blocked");
}

void stageHostless()
{
	watcherUp();
	auto &win = window();
	hideAndExpectSelfRestore(win, "watcher without host: window stayed hidden without any displayed icon");
	pass("hostless: IsStatusNotifierHostRegistered=false restores the window, edits preserved");
}

void stageHung()
{
	watcherUp();
	auto &win = window();
	hideAndExpectSelfRestore(win, "hung watcher: window stayed hidden past the bounded verification");
	pass("hung: an unanswering watcher restores the window within the bound, GUI responsive");
}

void stageForeign()
{
	watcherUp();
	auto &win = window();
	hideAndExpectSelfRestore(win, "foreign-only items: window stayed hidden counting someone else's icon as ours");
	pass("foreign: foreign registrations never count as our icon, window restored");
}

void stageUnregistered()
{
	watcherUp();
	auto &win = window();
	appendText(win, "unregistered-probe");
	pump(80);
	minimizeToTrayAndVerify(win);
	// Negative control first: across one full verification cycle the normal
	// registration must hold — the window stays hidden, no false positive.
	pump(2600);
	check(!win.isVisible(), "healthy registration must not restore the window");
	// The host drops exactly our item: the entry leaves the registered list
	// and the signal fires, like the real StatusNotifierItemUnregistered.
	const QString ours = watcher().items.last();
	for (int i = watcher().itemForms.size() - 1; i >= 0; --i)
		if (watcher().itemForms[i].startsWith(ours))
			watcher().itemForms.removeAt(i);
	emitWatcherSignal(QStringLiteral("StatusNotifierItemUnregistered"), ours + QStringLiteral("/StatusNotifierItem"));
	waitFor([&win] { return win.isVisible(); }, "losing our item underneath the hidden window did not restore it");
	auto &editor = editorOf(win);
	const auto length = editor.send(SCI_GETLENGTH);
	QByteArray content(length + 1, 0);
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
	check(content.contains("unregistered-probe"), "unsaved text survives the item-loss restoration");
	pass("unregistered: losing our own registration restores the window, healthy cycles never fire falsely");
}

void stageHostUnreg()
{
	watcherUp();
	auto &win = window();
	minimizeToTrayAndVerify(win);
	pump(2600);
	check(!win.isVisible(), "healthy registration must not restore the window");
	// The watcher itself survives but its host is gone — nothing visualizes
	// the icon anymore.
	watcher().hostAlive = false;
	emitWatcherSignal(QStringLiteral("StatusNotifierHostUnregistered"));
	waitFor([&win] { return win.isVisible(); }, "losing the host underneath the hidden window did not restore it");
	pass("hostunreg: host loss underneath the hidden window restores it");
}

void stageForms()
{
	watcherUp();
	auto &win = window();
	// Bare-service entries: the verification cannot use the service/path
	// shape and must still recognize its own icon through the pid resolution.
	minimizeToTrayAndVerify(win);
	// The positive branch proof: the client's registration is a bare unique
	// bus name, so neither the well-known fast path nor any literal match
	// could confirm it — only GetConnectionUnixProcessID of the real daemon.
	check(!watcher().items.isEmpty() && watcher().items.last().startsWith(QLatin1Char(':')),
		"the registration under test is a unique-name entry");
	pump(2600);
	check(!win.isVisible(), "bare-service form: healthy registration restored falsely");
	activateAndVerify(win);
	// A quick re-hiding right after the restoration: the verification of the
	// new generation must confirm the fresh registration exactly the same
	// way, undisturbed by the answers and the teardown of the previous one.
	pump(600);
	minimizeToTrayAndVerify(win);
	pump(2400);
	check(!win.isVisible(), "quick re-hide: fresh generation restored falsely");
	activateAndVerify(win);
	pass("forms: bare unique-name entries verify through the daemon pid lookup, activate and quick re-hide intact");
}

void stageBrokenProps()
{
	watcherUp();
	auto &win = window();
	hideAndExpectSelfRestore(win, "watcher answering ServiceUnknown to its own properties: window stayed hidden forever");
	pass("brokenprops: a present-but-nonconformant watcher restores the window from the first polls");
}

void stageVanish()
{
	watcherUp();
	auto &win = window();
	appendText(win, "vanish-probe");
	pump(80);
	win.showMinimized();
	waitFor([&win] { return !win.isVisible(); }, "window did not hide into the tray");
	// The service dies in the race window between the show and the first
	// verification — and there is no XEmbed host on this display to fall
	// back to, so nothing displays the icon anymore.
	watcherDown();
	waitFor([&win] { return win.isVisible() && !win.isMinimized(); }, "watcher lost before the first verification: window stayed hidden");
	auto &editor = editorOf(win);
	const auto length = editor.send(SCI_GETLENGTH);
	QByteArray content(length + 1, 0);
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
	check(content.contains("vanish-probe"), "unsaved text survives the early service loss");
	pass("vanish: service loss between the show and the first verification restores the window");
}

// The legacy XEmbed regression of the release blocker: a REAL xcb selection
// owner on the test display — no SNI watcher anywhere. Qt sees the owner and
// hides through the XEmbed path, which leaves no registry footprint at all.
// While the owner lives the window must stay hidden; the death of the owner
// window or its replacement by another one must bring the editor back.
void stageLegacy()
{
	auto *x11app = qApp->nativeInterface<QNativeInterface::QX11Application>();
	if (!x11app)
		qFatal("System tray: the legacy stage needs the xcb platform");
	auto *connection = static_cast<xcb_connection_t *>(x11app->connection());
	const auto intern = [connection](const char *name) {
		const auto cookie = xcb_intern_atom(connection, 0, static_cast<uint16_t>(strlen(name)), name);
		auto *reply = xcb_intern_atom_reply(connection, cookie, nullptr);
		const xcb_atom_t atom = reply ? reply->atom : XCB_ATOM_NONE;
		free(reply);
		return atom;
	};
	auto &win = window();
	// The selection name follows the screen of the window itself — exactly
	// like the shipped implementation, never a hardcoded S0.
	xcb_window_t root = XCB_WINDOW_NONE;
	if (auto *tree = xcb_query_tree_reply(connection, xcb_query_tree(connection, static_cast<xcb_window_t>(win.winId())), nullptr))
	{
		root = tree->root;
		free(tree);
	}
	check(root != XCB_WINDOW_NONE, "the root of the probe window is readable");
	int screen = -1, index = 0;
	xcb_screen_t *screenData = nullptr;
	for (auto it = xcb_setup_roots_iterator(xcb_get_setup(connection)); it.rem; xcb_screen_next(&it), ++index)
		if (it.data->root == root)
		{
			screen = index;
			screenData = it.data;
			break;
		}
	check(screen >= 0 && screenData, "the screen of the probe window resolved");
	const xcb_atom_t selection = intern(qPrintable(QStringLiteral("_NET_SYSTEM_TRAY_S%1").arg(screen)));
	check(selection != XCB_ATOM_NONE, "tray selection atom interned");
	std::fprintf(stderr, "probe: legacy screen=%d\n", screen);

	const auto makeOwner = [connection, screenData]() {
		const xcb_window_t owner = xcb_generate_id(connection);
		xcb_create_window(connection, XCB_COPY_FROM_PARENT, owner, screenData->root,
			0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, screenData->root_visual, 0, nullptr);
		return owner;
	};
	const auto ownerOf = [connection, selection]() {
		xcb_window_t owner = XCB_WINDOW_NONE;
		if (auto *reply = xcb_get_selection_owner_reply(connection, xcb_get_selection_owner(connection, selection), nullptr))
		{
			owner = reply->owner;
			free(reply);
		}
		return owner;
	};
	const xcb_window_t firstOwner = makeOwner();
	xcb_set_selection_owner(connection, firstOwner, selection, XCB_CURRENT_TIME);
	xcb_flush(connection);
	check(ownerOf() == firstOwner, "the probe really owns the tray selection");

	appendText(win, "legacy-probe");
	pump(80);
	win.showMinimized();
	waitFor([&win] { return !win.isVisible(); }, "window did not hide with a live legacy selection owner");
	// The negative control: with the owner alive and unchanged the hidden
	// state must survive several verification cycles — the availability of
	// the legacy tray is real and must not degrade into a plain minimize.
	pump(6000);
	check(!win.isVisible(), "live legacy owner: the window must stay hidden across poll cycles");
	// The host dies — its owner window is destroyed exactly like the real
	// XCloseDisplay of the blocking report.
	xcb_destroy_window(connection, firstOwner);
	xcb_flush(connection);
	waitFor([&win] { return win.isVisible() && !win.isMinimized(); }, "legacy owner died: window stayed hidden forever");
	{
		auto &editor = editorOf(win);
		const auto length = editor.send(SCI_GETLENGTH);
		QByteArray content(length + 1, 0);
		editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
		check(content.contains("legacy-probe"), "unsaved text survives the legacy owner loss");
	}
	// Second shape: the owner window is REPLACED — another window takes the
	// selection while the first one still exists. Re-embedding by a new host
	// is not knowable, so the safe answer is the same: the editor comes back.
	const xcb_window_t secondOwner = makeOwner();
	xcb_set_selection_owner(connection, secondOwner, selection, XCB_CURRENT_TIME);
	xcb_flush(connection);
	check(ownerOf() == secondOwner, "the probe re-owns the tray selection");
	win.showMinimized();
	waitFor([&win] { return !win.isVisible(); }, "window did not re-hide with the renewed legacy owner");
	pump(4000); // let the first verification record the owner of this generation
	check(!win.isVisible(), "renewed legacy owner: the window must stay hidden before the replacement");
	const xcb_window_t replacement = makeOwner();
	xcb_set_selection_owner(connection, replacement, selection, XCB_CURRENT_TIME);
	xcb_flush(connection);
	check(ownerOf() == replacement && replacement != secondOwner, "the selection owner really changed hands");
	waitFor([&win] { return win.isVisible() && !win.isMinimized(); }, "legacy owner replaced: window stayed hidden forever");
	xcb_destroy_window(connection, secondOwner);
	xcb_destroy_window(connection, replacement);
	xcb_flush(connection);
	pass("legacy: real xcb owner keeps the tray hidden, owner death and owner replacement both restore the window");
}

void stageMenuLeak()
{
	watcherUp();
	auto &win = window();
	const auto countMenus = [&win] {
		int menus = 0, actions = 0;
		for (auto *menu : win.findChildren<QMenu *>(QStringLiteral("systemTrayMenu")))
		{
			++menus;
			actions += static_cast<int>(menu->actions().size());
		}
		return qMakePair(menus, actions);
	};
	minimizeToTrayAndVerify(win);
	activateAndVerify(win);
	const auto first = countMenus();
	for (int cycle = 0; cycle < 3; ++cycle)
	{
		pump(1000);
		minimizeToTrayAndVerify(win);
		activateAndVerify(win);
	}
	const auto after = countMenus();
	check(first.first == 1, "exactly one tray menu object exists");
	check(after.first == 1, "tray menu objects do not accumulate across the cycles");
	check(after.second == first.second, "tray menu actions do not accumulate across the cycles");
	pass("menuleak: one persistent menu, no accumulation across repeated cycles");
}

void schedule()
{
	QTimer::singleShot(2500, [] {
		const QByteArray stage = qgetenv("PREVIEW_SYSTEMTRAY_STAGE");
		if (stage == "unit")
			stageUnit();
		else if (stage == "ui")
			stageUi();
		else if (stage == "none")
			stageNone();
		else if (stage == "minimize")
			stageMinimize();
		else if (stage == "close")
			stageClose();
		else if (stage == "serviceloss")
			stageServiceLoss();
		else if (stage == "unavailable")
			stageUnavailable();
		else if (stage == "forward")
			stageForward();
		else if (stage == "regerror")
			stageRegError();
		else if (stage == "hostless")
			stageHostless();
		else if (stage == "hung")
			stageHung();
		else if (stage == "foreign")
			stageForeign();
		else if (stage == "unregistered")
			stageUnregistered();
		else if (stage == "hostunreg")
			stageHostUnreg();
		else if (stage == "forms")
			stageForms();
		else if (stage == "brokenprops")
			stageBrokenProps();
		else if (stage == "vanish")
			stageVanish();
		else if (stage == "menuleak")
			stageMenuLeak();
		else if (stage == "legacy")
			stageLegacy();
		else
			qFatal("System tray: unknown stage %s", stage.constData());
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
