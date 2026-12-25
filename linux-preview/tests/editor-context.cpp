#include "ScintillaEditBase.h"
#include "context-menu.h"
#include "menuCmdID.h"
#include "ui-language.h"

#include <QApplication>
#include <QClipboard>
#include <QImage>
#include <QContextMenuEvent>
#include <QFile>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QProcess>
#include <QMessageBox>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QWindow>
#include <cstdio>

namespace
{
void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Editor context menu: %s", message);
}

QString plain(const QString &text)
{
	return NppUiLanguage::plainCaption(text.section(u'\t', 0, 0));
}

QAction *action(QObject &owner, int id)
{
	for (auto *item : owner.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return item;
	qFatal("Editor context menu: command %d missing", id);
}

QAction *mainCommand(QMainWindow &window, int id)
{
	for (auto *item : window.menuBar()->findChildren<QAction *>())
		if (item->data().toInt() == id)
			return item;
	qFatal("Editor context menu: main command %d missing", id);
}

QString mainLabel(QMainWindow &window, int id)
{
	return plain(mainCommand(window, id)->text());
}

void key(QWidget &widget, int code, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
	if (code == Qt::Key_Escape && qobject_cast<QMenu *>(&widget) && qEnvironmentVariableIsSet("NPP_CONTEXT_XDOTOOL"))
	{
		// A native popup owns the X11 keyboard grab; use the same real input
		// channel to close it instead of only posting a synthetic widget event.
		QProcess::execute(QStringLiteral("xdotool"), {QStringLiteral("key"), QStringLiteral("Escape")});
		for (int elapsed = 0; elapsed < 1000 && QApplication::activePopupWidget(); elapsed += 10)
		{
			QApplication::processEvents();
			QThread::msleep(10);
		}
		if (!QApplication::activePopupWidget())
			return;
	}
	QKeyEvent press(QEvent::KeyPress, code, mods);
	QKeyEvent release(QEvent::KeyRelease, code, mods);
	QApplication::sendEvent(&widget, &press);
	QApplication::sendEvent(&widget, &release);
}

QMenu &popup()
{
	auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
	check(menu && menu->isVisible() && menu->objectName() == "editorContextMenu", "text menu is visible");
	return *menu;
}

QMenu &at(ScintillaEditBase &editor, int pos)
{
	const qreal scale = editor.send(SCI_GETSCALETECHNIQUE) == SCALE_TECHNIQUE_PIXEL_ALIGNED ? editor.devicePixelRatioF() : 1;
	const QPoint pixel(editor.send(SCI_POINTXFROMPOSITION, 0, pos),
		editor.send(SCI_POINTYFROMPOSITION, 0, pos) + editor.send(SCI_TEXTHEIGHT, 0) / 2);
	const QPoint local = pixel / scale;
	const QPoint global = editor.viewport()->mapToGlobal(local);
	if (qEnvironmentVariableIsSet("NPP_CONTEXT_XDOTOOL"))
	{
		// On the private X11 desktop use the real XTest input path: the right
		// press reaches Scintilla before Qt synthesizes the context-menu event.
		QProcess::execute(QStringLiteral("xdotool"), {QStringLiteral("mousemove"), QStringLiteral("1"), QStringLiteral("1")});
		QThread::msleep(20);
		QProcess::execute(QStringLiteral("xdotool"), {QStringLiteral("mousemove"), QString::number(global.x()), QString::number(global.y())});
		QApplication::processEvents();
		QThread::msleep(50);
		QApplication::processEvents();
		QProcess::execute(QStringLiteral("xdotool"), {QStringLiteral("mousedown"), QStringLiteral("3")});
		QThread::msleep(80);
		QProcess::execute(QStringLiteral("xdotool"), {QStringLiteral("mouseup"), QStringLiteral("3")});
		for (int elapsed = 0; elapsed < 2000 && !QApplication::activePopupWidget(); elapsed += 10)
		{
			QApplication::processEvents();
			QThread::msleep(10);
		}
		return popup();
	}
	const QPointF localPoint(local), globalPoint(global);
	QMouseEvent press(QEvent::MouseButtonPress, localPoint, globalPoint, Qt::RightButton, Qt::RightButton, Qt::NoModifier);
	QMouseEvent release(QEvent::MouseButtonRelease, localPoint, globalPoint, Qt::RightButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(&editor, &press);
	QApplication::sendEvent(&editor, &release);
	QContextMenuEvent click(QContextMenuEvent::Mouse, local, global);
	QApplication::sendEvent(editor.viewport(), &click);
	return popup();
}

QMenu &keyboard(ScintillaEditBase &editor, bool shiftF10 = false)
{
	key(editor, shiftF10 ? Qt::Key_F10 : Qt::Key_Menu, shiftF10 ? Qt::ShiftModifier : Qt::NoModifier);
	return popup();
}

void choose(QMenu &menu, int id)
{
	auto *item = action(menu, id);
	check(item->isEnabled(), "chosen command is enabled");
	menu.setActiveAction(item);
	key(menu, Qt::Key_Return);
	check(!QApplication::activePopupWidget(), "Enter dismissed the menu");
}

QAction *findText(QObject &owner, const QString &text)
{
	for (auto *item : owner.findChildren<QAction *>())
		if (!item->isSeparator() && plain(item->text()) == text)
			return item;
	return nullptr;
}

QAction *findId(QObject &owner, int id)
{
	for (auto *item : owner.findChildren<QAction *>())
		if (!item->isSeparator() && item->data().toInt() == id)
			return item;
	return nullptr;
}

void triggerContext(QMenu &menu, QAction *item)
{
	check(item && item->isEnabled(), "nested context command exists and is enabled");
	item->trigger();
	QApplication::processEvents();
	if (QApplication::activePopupWidget() == &menu)
		key(menu, Qt::Key_Escape);
}

QByteArray bytes(ScintillaEditBase &editor)
{
	QByteArray text(editor.send(SCI_GETLENGTH) + 1, Qt::Uninitialized);
	editor.sends(SCI_GETTEXT, text.size(), text.data());
	text.chop(1);
	return text;
}

QString configPath()
{
	return qEnvironmentVariable("XDG_CONFIG_HOME") + QStringLiteral("/kuspad-plus-plus/contextMenu.xml");
}

QByteArray disk(const QString &path)
{
	QFile file(path);
	check(file.open(QIODevice::ReadOnly), "contextMenu.xml is readable");
	return file.readAll();
}

QStringList topLabels(QMenu &menu)
{
	QStringList labels;
	for (auto *item : menu.actions())
		if (!item->isSeparator())
			labels.append(plain(item->text()));
	return labels;
}

int separatorCount(QMenu &menu)
{
	int count = 0;
	for (auto *item : menu.actions())
		count += item->isSeparator();
	return count;
}

void verifyDefault(QMainWindow &window, bool ru)
{
	const QString path = configPath();
	check(QFile::exists(path), "startup creates the standard user contextMenu.xml");
	check(disk(path) == NppContextMenu::standardTemplate(), "standard template bytes match CONTEXTMENU_XML_CONTENT exactly");
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main && main->count() == 2, "two startup documents");
	auto &left = *static_cast<ScintillaEditBase *>(main->currentWidget());
	left.sends(SCI_SETTEXT, 0, "alpha beta");
	left.send(SCI_EMPTYUNDOBUFFER);
	left.send(SCI_SETSEL, 0, 0);
	auto &menu = at(left, 2);
	const auto labels = topLabels(menu);
	check(labels.size() > 12, "the standard template produces the full customized menu");
	check(labels.value(0) == mainLabel(window, IDM_EDIT_CUT)
		&& labels.value(1) == mainLabel(window, IDM_EDIT_COPY)
		&& labels.value(2) == mainLabel(window, IDM_EDIT_PASTE)
		&& labels.value(3) == mainLabel(window, IDM_EDIT_DELETE)
		&& labels.value(4) == mainLabel(window, IDM_EDIT_SELECTALL),
		"standard order starts with the upstream Edit commands");
	check(separatorCount(menu) >= 5, "standard separators are present");
	for (int id : {IDM_EDIT_UPPERCASE, IDM_EDIT_LOWERCASE, IDM_EDIT_BEGINENDSELECT, IDM_EDIT_BEGINENDSELECT_COLUMNMODE,
		IDM_EDIT_OPENSELECTEDFILETOEDIT, IDM_EDIT_SEARCHONINTERNET, IDM_EDIT_BLOCK_COMMENT, IDM_EDIT_STREAM_COMMENT, IDM_VIEW_HIDELINES})
		check(findText(menu, mainLabel(window, id)), "standard template resolves named menu entries recursively");
	check(!findId(menu, IDM_EDIT_BLOCK_UNCOMMENT), "the stale upstream Block Uncomment name remains unresolved exactly as upstream");
	for (int id : {IDM_SEARCH_MARKALLEXT1, IDM_SEARCH_MARKALLEXT2, IDM_SEARCH_MARKALLEXT3, IDM_SEARCH_MARKALLEXT4, IDM_SEARCH_MARKALLEXT5,
		IDM_SEARCH_MARKONEEXT1, IDM_SEARCH_MARKONEEXT2, IDM_SEARCH_MARKONEEXT3, IDM_SEARCH_MARKONEEXT4, IDM_SEARCH_MARKONEEXT5,
		IDM_SEARCH_UNMARKALLEXT1, IDM_SEARCH_UNMARKALLEXT2, IDM_SEARCH_UNMARKALLEXT3, IDM_SEARCH_UNMARKALLEXT4, IDM_SEARCH_UNMARKALLEXT5,
		IDM_SEARCH_CLEARALLMARKS})
		check(findId(menu, id), "standard template resolves every numeric token-style command");
	check(findText(menu, QStringLiteral("Base64 Encode")) && findText(menu, QStringLiteral("Base64 Decode"))
		&& findText(menu, QStringLiteral("Copy Text with Syntax Highlighting")), "standard plugin entries resolve with ItemNameAs");
	check(findText(menu, NppUiLanguage::misc("contextMenu-styleAlloccurrencesOfToken")), "translated Style all occurrences submenu exists");
	check(findText(menu, NppUiLanguage::misc("contextMenu-styleOneToken")), "translated Style one token submenu exists");
	check(findText(menu, NppUiLanguage::misc("contextMenu-clearStyle")), "translated Clear style submenu exists");
	check(findText(menu, NppUiLanguage::misc("contextMenu-PluginCommands")), "translated Plugin commands submenu exists");
	// enableCommand of the original: with the factory default of Editing 1
	// "Enable Copy/Cut Line without selection" (NppGUI
	// _lineCopyCutWithoutSelection=true) Cut and Copy are enabled even on an
	// empty selection — they then work on the whole line. Delete and the
	// other selection commands still follow the selection.
	check(action(menu, IDM_EDIT_CUT)->isEnabled() && action(menu, IDM_EDIT_COPY)->isEnabled()
		&& !action(menu, IDM_EDIT_DELETE)->isEnabled() && action(menu, IDM_EDIT_SELECTALL)->isEnabled(),
		"copy/cut enabled on an empty selection by the factory editing preference, delete is not");
	for (auto *item : menu.findChildren<QAction *>())
		check(item->shortcuts().isEmpty(), "context actions do not register duplicate shortcuts");
	key(menu, Qt::Key_Escape);
	left.send(SCI_SETSEL, 0, 5);
	auto &selected = at(left, 2);
	check(action(selected, IDM_EDIT_CUT)->isEnabled() && action(selected, IDM_EDIT_COPY)->isEnabled()
		&& action(selected, IDM_EDIT_DELETE)->isEnabled(), "selection enables standard edit commands");
	key(selected, Qt::Key_Escape);
	std::printf("PASS %s standard contextMenu.xml template, translated folders, order, separators and command state\n", ru ? "russian" : "english");
	qApp->quit();
}

void verifyCustom(QMainWindow &window, bool ru, bool restart)
{
	const auto before = disk(configPath());
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && main->count() == 2 && sub, "two startup documents");
	action(window, IDM_VIEW_GOTO_ANOTHER_VIEW)->trigger();
	QApplication::processEvents();
	check(sub->isVisible() && main->count() == 1 && sub->count() == 1, "two visible views");
	auto &left = *static_cast<ScintillaEditBase *>(main->currentWidget());
	auto &right = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	left.sends(SCI_SETTEXT, 0, "left pane");
	left.send(SCI_EMPTYUNDOBUFFER);
	const QByteArray xml = "<?xml version=\"1.0\"?><root><a>Кириллица</a></root>";
	right.sends(SCI_SETTEXT, 0, xml.constData());
	right.send(SCI_EMPTYUNDOBUFFER);
	right.send(SCI_SETSEL, xml.indexOf("<a>"), xml.size() - 7);
	right.setFocus();
	QApplication::processEvents();

	auto &menu = at(right, xml.indexOf("<a>") + 3);
	const auto labels = topLabels(menu);
	const QString paste = mainLabel(window, IDM_EDIT_PASTE);
	const QString cut = mainLabel(window, IDM_EDIT_CUT);
	const QString undo = mainLabel(window, IDM_EDIT_UNDO);
	const QString translatedFolder = NppUiLanguage::misc("contextMenu-styleAlloccurrencesOfToken");
	if (!restart)
	{
		check(labels.value(0) == paste && labels.value(1) == cut, "user order places Paste before Cut");
		check(labels.value(2) == QStringLiteral("Copy Alias"), "ItemNameAs renames a MenuEntryName/MenuItemName item");
		check(labels.value(3) == translatedFolder, "TranslateID localizes the first submenu");
		check(labels.value(4) == QStringLiteral("Операции QA"), "raw Cyrillic FolderName creates the second submenu");
		check(labels.value(5) == undo, "Undo follows the user separator");
		check(labels.value(6) == mainLabel(window, IDM_EDIT_REDO) && labels.value(7) == mainLabel(window, IDM_EDIT_SELECTALL),
			"remaining custom order is preserved");
	}
	else
	{
		check(labels.value(0) == undo && labels.value(1) == paste, "edited order is loaded only after restart");
		check(labels.contains(translatedFolder) && labels.contains(QStringLiteral("Операции QA")), "restart keeps both submenu forms");
	}
	check(separatorCount(menu) == 2 && (restart || menu.actions().value(2)->isSeparator()), "id=0 creates root separators");
	check(findText(menu, QStringLiteral("Mark Alias")), "numeric id item with ItemNameAs is in the translated submenu");
	check(findText(menu, QStringLiteral("Pretty Alias")), "XML Tools Pretty print plugin item with ItemNameAs is present");
	check(findText(menu, QStringLiteral("Delete Alias")), "MenuEntryName item in the raw FolderName submenu is present");
	check(right.send(SCI_GETCURRENTPOS) >= 6 && !right.send(SCI_GETSELECTIONEMPTY), "right-click in the second view keeps its selection");

	if (!restart)
	{
		choose(menu, IDM_EDIT_CUT);
		check(bytes(right) == "<?xml version=\"1.0\"?><root></root>" && bytes(left) == "left pane", "Cut executes only in the clicked second editor area");
		choose(keyboard(right), IDM_EDIT_UNDO);
		check(bytes(right) == xml, "Undo in the same second editor restores the Cut");
		right.send(SCI_SETEMPTYSELECTION, 0);
		auto &pluginMenu = keyboard(right);
		triggerContext(pluginMenu, findText(pluginMenu, QStringLiteral("Pretty Alias")));
		check(bytes(right) != xml && bytes(right).contains('\n'), "XML Tools Pretty print executes from the customized context menu");
		choose(keyboard(right), IDM_EDIT_UNDO);
		check(bytes(right) == xml && bytes(left) == "left pane", "one Undo restores the document after Pretty print");
		keyboard(right);
		key(*QApplication::activePopupWidget(), Qt::Key_Escape);

		// The Settings command shows the upstream warning, then reuses exactly one
		// ordinary writable tab for the user file.
		bool warningSeen = false;
		const QString expectedTitle = ru ? QStringLiteral("Редактирование contextMenu") : QStringLiteral("Editing contextMenu");
		const QString expectedMessage = ru
			? QStringLiteral("Редактирование contextMenu.xml позволяет настроить свое всплывающее контекстное меню в Кусьпад++.\nВы должны перезапустить Кусьпад++, чтобы изменения вступили в силу.")
			: QStringLiteral("Editing contextMenu.xml allows you to modify your Кусьпад++ popup context menu.\nYou have to restart your Кусьпад++ to take effect after modifying contextMenu.xml.");
		QTimer watcher;
		int warnings = 0;
		QObject::connect(&watcher, &QTimer::timeout, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box)
				return;
			++warnings;
			warningSeen = warningSeen || (box->windowTitle() == expectedTitle && box->text() == expectedMessage);
			box->accept();
		});
		watcher.start(10);
		const int tabCount = main->count() + sub->count();
		mainCommand(window, IDM_SETTING_EDITCONTEXTMENU)->trigger();
		mainCommand(window, IDM_SETTING_EDITCONTEXTMENU)->trigger();
		watcher.stop();
		QApplication::processEvents();
		check(warnings == 2 && warningSeen, "ContextMenuXmlEditWarning has the exact localized title and text");
		check(main->count() + sub->count() == tabCount + 1, "contextMenu.xml opens in one additional ordinary tab");
		check(main->count() + sub->count() == tabCount + 1, "the second command switches to the same contextMenu.xml tab");
		int named = 0;
		ScintillaEditBase *xmlEditor = nullptr;
		for (auto *tabs : {main, sub})
			for (int i = 0; i < tabs->count(); ++i)
				if (tabs->tabText(i) == QStringLiteral("contextMenu.xml"))
				{
					++named;
					if (i == tabs->currentIndex())
						xmlEditor = static_cast<ScintillaEditBase *>(tabs->widget(i));
				}
		check(named == 1 && xmlEditor, "exactly one writable contextMenu.xml editor tab is active");
		check(xmlEditor && !xmlEditor->send(SCI_GETREADONLY), "the XML tab is an ordinary writable editor");
		check(bytes(*xmlEditor) == before, "the editor shows the user's bytes rather than a regenerated template");

		// Edit it through the ordinary safe document-save path. The live popup must
		// remain the startup model; the reordered file is loaded by the restart stage.
		const QByteArray reordered = qgetenv("NPP_CONTEXT_REORDERED_B64");
		check(!reordered.isEmpty(), "reordered fixture supplied");
		const QByteArray replacement = QByteArray::fromBase64(reordered);
		xmlEditor->send(SCI_TARGETWHOLEDOCUMENT);
		xmlEditor->sends(SCI_REPLACETARGET, replacement.size(), replacement.constData());
		mainCommand(window, IDM_FILE_SAVE)->trigger();
		QApplication::processEvents();
		check(disk(configPath()) == replacement, "ordinary safe save writes the edited contextMenu.xml bytes");
		auto &stillOld = keyboard(right);
		check(topLabels(stillOld).value(0) == paste, "editing the XML does not reorder the menu before restart");
		key(stillOld, Qt::Key_Escape);
	}
	else
		check(disk(configPath()) == before, "restart leaves the edited user XML byte-identical");
	std::printf("PASS %s %s user order, submenus, aliases, numeric/plugin/named items, second-view actions, Undo and persistence\n",
		ru ? "russian" : "english", restart ? "restart" : "custom");
	qApp->quit();
}

void verifyBroken(QMainWindow &window, bool ru)
{
	const QString path = configPath();
	const QByteArray broken = disk(path);
	check(broken.startsWith("<NotepadPlus><ScintillaContextMenu>"), "broken XML fixture is present");
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main && main->count() == 2, "two startup documents");
	auto &left = *static_cast<ScintillaEditBase *>(main->currentWidget());
	left.sends(SCI_SETTEXT, 0, "safe text");
	left.send(SCI_EMPTYUNDOBUFFER);
	left.send(SCI_SETSEL, 0, 4);
	auto &menu = at(left, 1);
	const QList<int> expected{IDM_EDIT_UNDO, IDM_EDIT_REDO, 0, IDM_EDIT_CUT, IDM_EDIT_COPY,
		IDM_EDIT_PASTE, IDM_EDIT_DELETE, 0, IDM_EDIT_SELECTALL};
	check(menu.actions().size() == expected.size(), "invalid XML falls back to the exact native Scintilla menu size");
	const QStringList nativeLabels{"Undo", "Redo", {}, "Cut", "Copy", "Paste", "Delete", {}, "Select All"};
	for (int i = 0; i < expected.size(); ++i)
		check(menu.actions()[i]->isSeparator() || menu.actions()[i]->text() == nativeLabels[i],
			"invalid XML fallback keeps the hardcoded English Scintilla captions");
	for (int i = 0; i < expected.size(); ++i)
	{
		auto *item = menu.actions()[i];
		check(expected[i] ? (!item->isSeparator() && item->data().toInt() == expected[i])
			: item->isSeparator(), "invalid XML fallback keeps the deterministic native order");
	}
	choose(menu, IDM_EDIT_COPY);
	check(QApplication::clipboard()->text() == "safe", "the deterministic fallback Copy acts on the clicked editor, not malformed XML");
	QApplication::processEvents();
	// The fallback Paste bypasses the menu routing — it sends SCI_PASTE to the
	// editor directly, so it is the dangerous path for a textless clipboard:
	// bytes, selection and the clean state must all survive it untouched.
	const QImage pixel(1, 1, QImage::Format_ARGB32);
	QApplication::clipboard()->setImage(pixel);
	left.send(SCI_SETSEL, 0, 4);
	auto &menuEmpty = at(left, 1);
	choose(menuEmpty, IDM_EDIT_PASTE);
	QApplication::processEvents();
	check(bytes(left) == "safe text", "textless clipboard fallback paste leaves the bytes untouched");
	check(left.send(SCI_GETANCHOR) != left.send(SCI_GETCURRENTPOS), "textless clipboard fallback paste keeps the selection");
	check(!left.send(SCI_GETMODIFY), "textless clipboard fallback paste stays clean");
	// Positive control through the very same item: real content still pastes.
	QApplication::clipboard()->setText(QStringLiteral("XY"));
	auto &menuPaste = at(left, 1);
	choose(menuPaste, IDM_EDIT_PASTE);
	QApplication::processEvents();
	check(bytes(left) == "XY text", "fallback paste of real content replaces the selection");
	left.send(SCI_UNDO);
	QApplication::processEvents();
	check(bytes(left) == "safe text", "fallback positive paste undone byte-exact");
	left.send(SCI_EMPTYUNDOBUFFER);
	left.send(SCI_SETSAVEPOINT);
	QTimer watcher;
	QObject::connect(&watcher, &QTimer::timeout, &window, [] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			box->accept();
	});
	watcher.start(10);
	mainCommand(window, IDM_SETTING_EDITCONTEXTMENU)->trigger();
	watcher.stop();
	QApplication::processEvents();
	check(disk(path) == broken, "editing malformed XML never overwrites it with the template");
	ScintillaEditBase *xmlEditor = nullptr;
	for (int i = 0; i < main->count(); ++i)
		if (main->tabText(i) == QStringLiteral("contextMenu.xml") && i == main->currentIndex())
			xmlEditor = static_cast<ScintillaEditBase *>(main->widget(i));
	check(xmlEditor && !xmlEditor->send(SCI_GETREADONLY) && bytes(*xmlEditor) == broken,
		"the malformed user XML itself opens in one writable repair tab");
	std::printf("PASS %s broken XML keeps deterministic native fallback and original bytes for repair\n", ru ? "russian" : "english");
	qApp->quit();
}

void verify(QMainWindow &window)
{
	if (qEnvironmentVariableIsSet("NPP_CONTEXT_XDOTOOL"))
	{
		// XTest input must not be emitted before the native window is exposed;
		// unlike synthetic widget events it cannot be queued for a not-yet-mapped surface.
		for (int elapsed = 0; elapsed < 2000 && (!window.windowHandle() || !window.windowHandle()->isExposed()); elapsed += 10)
		{
			QApplication::processEvents();
			QThread::msleep(10);
		}
		check(window.windowHandle() && window.windowHandle()->isExposed(), "native window is exposed before real mouse input");
	}
	const bool ru = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	const auto stage = qgetenv("PREVIEW_CONTEXT_STAGE");
	if (stage == "default")
		verifyDefault(window, ru);
	else if (stage == "custom")
		verifyCustom(window, ru, false);
	else if (stage == "restart")
		verifyCustom(window, ru, true);
	else if (stage == "broken")
		verifyBroken(window, ru);
	else
		qFatal("Editor context menu: unknown stage %s", stage.constData());
}

void schedule()
{
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
			{
				verify(*window);
				return;
			}
		qFatal("Editor context menu: main window missing");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
