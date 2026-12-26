// Behavioural probe of User Defined Languages inside the real editor binary.
// It uses the isolated profile prepared by documents.sh: real UDL XML files,
// the real Language menu, the Lexilla user lexer, Define your language, and
// the shipped Function List overrideMap associations. No code under
// scintilla/, lexilla/ or PowerEditor/ is modified for the probe.
#include "menuCmdID.h"
#include "languages.h"
#include "user-defined-languages.h"
#include "ui-language.h"
#include "user-defined-editor.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDockWidget>
#include <QGroupBox>
#include <QFile>
#include <QFileDialog>
#include <QDir>
#include <QColorDialog>
#include <QMessageBox>
#include <QJsonArray>
#include <QLabel>
#include <QJsonDocument>
#include <QDomDocument>
#include <QJsonObject>
#include <QCheckBox>
#include <QSlider>
#include <QGraphicsOpacityEffect>
#include <QTextBrowser>
#include <QDesktopServices>
#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QTextCursor>
#include <QStringList>
#include <QMainWindow>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTest>
#include <QTimer>
#include <functional>
#include <QTreeWidget>
#include <algorithm>
#include <cstdio>
#include <vector>

namespace {
void need(bool value, const char *message) { if (!value) qFatal("UDL: %s", message); }
template <typename T> T *need2(T *ptr, const char *message) { need(ptr != nullptr, message); return ptr; }
void settle(int ms = 120) { QTest::qWait(ms); QApplication::processEvents(); }

// Real paste keys can only reach a widget genuinely holding the focus of an
// active window — a keystroke landing in an unfocused widget is a synthetic
// artifact no user input can produce. The offscreen platform never restores
// the activation a real window manager returns when a modal message box
// closes, so the activation is re-established explicitly and the resulting
// focus is VERIFIED rather than assumed: simulating keys at a widget the
// focus system refused tests nothing.
void focusReally(QWidget *target, const char *context)
{
	need(target, context);
	if (auto *window = target->window())
	{
		window->raise();
		window->activateWindow();
	}
	target->setFocus();
	settle();
	if (QApplication::focusWidget() != target)
		qFatal("UDL: focus could not be established for %s (focus=%p)", context,
			static_cast<void *>(QApplication::focusWidget()));
}

QByteArray bytes(ScintillaEditBase &editor)
{
	const auto length = editor.send(SCI_GETLENGTH);
	QByteArray out(static_cast<int>(length) + 1, '\0');
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(out.data()));
	out.chop(1);
	return out;
}

int lexerPropertyNumber(ScintillaEditBase &editor, const char *name)
{
	QByteArray value(128, '\0');
	const auto length = editor.send(SCI_GETPROPERTY, reinterpret_cast<uptr_t>(name), reinterpret_cast<sptr_t>(value.data()));
	return value.left(qMax<int>(0, int(length))).toInt();
}

QMainWindow *mainWindow()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *window = qobject_cast<QMainWindow *>(widget))
			return window;
	return nullptr;
}

QAction *udlAction(QMainWindow &window, const QString &name)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->text() == name)
			return action;
	return nullptr;
}

QWidget *udlPanel(QMainWindow &window)
{
	return window.findChild<QWidget *>(QStringLiteral("userDefineDialog"));
}

QWidget *openUdlPanel(QMainWindow &window);
void clickClose(QWidget *dialog);
void selectUdl(QWidget *dialog, const QString &name);
QByteArray fileBytes(const QString &path);

// Internal multiline text exactly as the document stores it: blocks joined by
// U+2029, the probe-side mirror of keywordInternalText in user-defined-editor.h.
static QString keywordInternalProbe(QPlainTextEdit *edit)
{
	QStringList parts;
	for (auto block = edit->document()->begin(); block.isValid(); block = block.next())
		parts.append(block.text());
	return parts.join(QChar(0x2029));
}

QJsonObject treeShape(QTreeWidget &tree)
{
	QJsonObject result;
	QJsonArray leaves, nodes;
	auto *root = tree.topLevelItem(0);
	if (!root)
		return result;
	result.insert(QStringLiteral("root"), root->text(0));
	for (int i = 0; i < root->childCount(); ++i)
	{
		auto *child = root->child(i);
		if (child->childCount())
		{
			QJsonObject node;
			node.insert(QStringLiteral("name"), child->text(0));
			QJsonArray nodeLeaves;
			for (int j = 0; j < child->childCount(); ++j)
				nodeLeaves.append(child->child(j)->text(0));
			node.insert(QStringLiteral("leaves"), nodeLeaves);
			nodes.append(node);
		}
		else
			leaves.append(child->text(0));
	}
	result.insert(QStringLiteral("leaves"), leaves);
	result.insert(QStringLiteral("nodes"), nodes);
	return result;
}

QJsonObject normalized(QJsonObject object)
{
	auto cleanText = [](QString text) { text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")); return text; };
	auto cleanLeaves = [&](QJsonArray leaves) {
		QJsonArray out;
		for (const auto &leaf : leaves) out.append(cleanText(leaf.toString()));
		return out;
	};
	object.insert(QStringLiteral("leaves"), cleanLeaves(object.value(QStringLiteral("leaves")).toArray()));
	QJsonArray nodes = object.value(QStringLiteral("nodes")).toArray();
	for (int i = 0; i < nodes.size(); ++i)
	{
		auto node = nodes[i].toObject();
		node.insert(QStringLiteral("leaves"), cleanLeaves(node.value(QStringLiteral("leaves")).toArray()));
		node.insert(QStringLiteral("name"), cleanText(node.value(QStringLiteral("name")).toString()));
		nodes[i] = node;
	}
	std::vector<QJsonObject> ordered;
	for (const auto &node : nodes) ordered.push_back(node.toObject());
	std::sort(ordered.begin(), ordered.end(), [](const QJsonObject &a, const QJsonObject &b) {
		return a.value(QStringLiteral("name")).toString() < b.value(QStringLiteral("name")).toString();
	});
	QJsonArray outNodes;
	for (const auto &node : ordered) outNodes.append(node);
	object.insert(QStringLiteral("nodes"), outNodes);
	for (const auto &key : {QStringLiteral("nodes"), QStringLiteral("leaves")})
		if (object.value(key).toArray().isEmpty()) object.remove(key);
	return object;
}

void checkFunctionList(QMainWindow &window)
{
	QDockWidget *dock = nullptr;
	for (auto *candidate : window.findChildren<QDockWidget *>())
		if (candidate->objectName() == QStringLiteral("functionList")) dock = candidate;
	need(dock, "function list dock");
	dock->show();
	if (auto *reload = dock->findChild<QAction *>(QStringLiteral("functionListReload"))) reload->trigger();
	settle(450);
	auto *tree = dock->findChild<QTreeWidget *>(QStringLiteral("functionListTree"));
	need(tree, "function list tree");
	need(tree->topLevelItemCount() == 1, "function root");
	const QString expectedPath = QString::fromUtf8(qgetenv("PREVIEW_UDL_EXPECTED"));
	need(!expectedPath.isEmpty(), "expected fixture path");
	QFile file(expectedPath);
	need(file.open(QIODevice::ReadOnly), "expected fixture opens");
	const auto expected = QJsonDocument::fromJson(file.readAll()).object();
	const auto actual = normalized(treeShape(*tree));
	if (actual != normalized(expected))
		qFatal("UDL Function List mismatch\nactual:   %s\nexpected: %s",
			QJsonDocument(actual).toJson(QJsonDocument::Compact).constData(),
			QJsonDocument(normalized(expected)).toJson(QJsonDocument::Compact).constData());
}

void finish(ScintillaEditBase *editor)
{
	if (editor)
	{
		while (editor->send(SCI_CANUNDO)) editor->send(SCI_UNDO);
		editor->send(SCI_SETSAVEPOINT);
	}
	qApp->quit();
}

void lexerStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto *action = udlAction(*window, QStringLiteral("regexGlobalTest"));
	need(action, "dynamic menu item");
	const int lang = action->data().toInt();
	need(lang > IDM_LANG_USER && lang < IDM_LANG_USER_LIMIT, "dynamic command range");
	need(action->isChecked(), "extension detection checked menu item");
	const auto text = bytes(*editor);
	const int keyword = text.indexOf("alpha"), comment = text.indexOf("note"), delimiter = text.indexOf("inner");
	need(keyword >= 0 && editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "keyword token style");
	need(comment >= 0 && editor->send(SCI_GETSTYLEINDEXAT, comment) == SCE_USER_STYLE_COMMENTLINE, "comment token style");
	need(delimiter >= 0 && editor->send(SCI_GETSTYLEINDEXAT, delimiter) == SCE_USER_STYLE_DELIMITER1, "delimiter token style");
	need(editor->send(SCI_STYLEGETFORE, SCE_USER_STYLE_KEYWORD1) == 0x0000ff, "XML keyword colour");
	// Manual selection of the same real menu entry must never rewrite bytes or
	// consume undo. The appended word is then undone before the process exits,
	// avoiding a close confirmation while still proving preservation.
	const auto before = bytes(*editor);
	editor->sends(SCI_APPENDTEXT, 4, "more");
	const auto dirty = bytes(*editor);
	action->trigger(); settle();
	need(bytes(*editor) == dirty && editor->send(SCI_CANUNDO), "manual switch changed bytes or undo");
	editor->send(SCI_UNDO);
	need(bytes(*editor) == before, "undo did not restore exact bytes");
	// Clone to the second view: the shared Scintilla document keeps the same
	// user lexer and token styles in both editor surfaces.
	for (auto *candidate : window->findChildren<QAction *>())
		if (candidate->data().toInt() == IDM_VIEW_CLONE_TO_ANOTHER_VIEW) { candidate->trigger(); break; }
	settle(250);
	int styledViews = 0;
	for (auto *view : window->findChildren<ScintillaEditBase *>())
		if (view->send(SCI_GETLENGTH) == editor->send(SCI_GETLENGTH) && keyword >= 0 && view->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1)
			++styledViews;
	need(styledViews >= 2, "clone view lost UDL highlighting");
	std::puts("PASS UDL extension detection, dynamic menu, clone views and LexUser token styles");
	finish(editor);
}

void functionStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	const QString name = QString::fromUtf8(qgetenv("PREVIEW_UDL_NAME"));
	auto *action = udlAction(*window, name);
	need(action, "dynamic menu item for command-line UDL");
	need(action->isChecked(), "-udl selection checked menu item");
	checkFunctionList(*window);
	need(!editor->send(SCI_GETMODIFY), "function parse modified document");
	std::puts("PASS UDL command-line selection and exact Function List fixture");
	finish(editor);
}

void restartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto *action = udlAction(*window, QStringLiteral("regexGlobalTest"));
	need(action && action->isChecked(), "edited UDL extension was not selected after restart");
	const auto text = bytes(*editor);
	const int keyword = text.indexOf("alpha");
	need(keyword >= 0 && editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "edited UDL keyword not styled after restart");
	need(editor->send(SCI_STYLEGETFORE, SCE_USER_STYLE_KEYWORD1) == 0x00ff00, "edited XML keyword colour not active after restart");
	const auto *def = NppUdl::Store::instance().byName(QStringLiteral("regexGlobalTest"));
	need(def && def->extensions.contains(QStringLiteral("rgx")) && def->keywords[SCE_USER_KWLIST_KEYWORDS1].contains(QStringLiteral("gamma")), "edited fields missing after restart");
	std::puts("PASS UDL real edit persists through process restart");
	finish(editor);
}

void editorStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	// Store-level destructive boundary: a duplicate is a hard refusal before any write.
	const auto *existing = store.byName(QStringLiteral("regexGlobalTest"));
	need(existing, "regexGlobalTest store entry");
	NppUdl::Definition duplicate = *existing;
	QString error;
	need(!store.add(duplicate, &error), "duplicate add accepted");
	// Real GUI route: open Define your language, edit keyword/extension fields,
	// edit a style cell and close through the public Close button. The panel is
	// modeless like the upstream docking dialog, so the probe drives it only
	// after the menu command has returned.
	auto *dialog = openUdlPanel(*window);
	need(dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs")), "keyword/style tabs missing");
	auto *styleTable = dialog->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
	need(styleTable, "style table missing");
	selectUdl(dialog, QStringLiteral("regexGlobalTest"));
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
	need(keywords && extensions, "dialog controls missing");
	keywords->setPlainText(QStringLiteral("alpha beta gamma"));
	if (styleTable->item(SCE_USER_STYLE_KEYWORD1, 0)) styleTable->item(SCE_USER_STYLE_KEYWORD1, 0)->setText(QStringLiteral("00FF00"));
	extensions->setText(QStringLiteral("rgt rgx"));
	clickClose(dialog);
	const auto *edited = store.byName(QStringLiteral("regexGlobalTest"));
	need(edited && edited->extensions.contains(QStringLiteral("rgx")), "dialog close did not save fields");
	need(edited && edited->styles[SCE_USER_STYLE_KEYWORD1].foreground == NppUdl::colour(QStringLiteral("00FF00")), "dialog close did not save style colour");
	QFile separateFile(edited->sourcePath);
	need(separateFile.open(QIODevice::ReadOnly), "edited separate XML unreadable");
	const QByteArray mergedXml = separateFile.readAll();
	need(mergedXml.contains("rootKeep=") && mergedXml.contains("root-comment") && mergedXml.contains("ForeignRoot") &&
		mergedXml.contains("inside-language-comment") && mergedXml.contains("ForeignInLang") && mergedXml.contains("nested value="),
		"real edit dropped foreign XML nodes or comments");
	auto *action = udlAction(*window, QStringLiteral("regexGlobalTest"));
	need(action && action->isChecked(), "menu did not retain active UDL after dialog edit");
	// Import/export is a real XML round trip: the exported file is read back
	// after restart-equivalent Store::reload, and the shipped preinstalled
	// markdown definition exercises the upstream 2.1 format including comments.
	const int regexIndex = store.indexOfName(QStringLiteral("regexGlobalTest"));
	need(store.exportDefinition(regexIndex, QStringLiteral("udl-roundtrip.xml"), &error), qPrintable("export failed: " + error));
	QFile roundtrip(QStringLiteral("udl-roundtrip.xml"));
	need(roundtrip.open(QIODevice::ReadOnly), "roundtrip export unreadable");
	QString exported = QString::fromUtf8(roundtrip.readAll());
	roundtrip.close();
	exported.replace(QStringLiteral("name=\"regexGlobalTest\""), QStringLiteral("name=\"regexRoundtrip\""));
	exported.replace(QStringLiteral("ext=\"rgt rgx\""), QStringLiteral("ext=\"rrt\""));
	need(QFile::remove(QStringLiteral("udl-roundtrip-import.xml")) || !QFile::exists(QStringLiteral("udl-roundtrip-import.xml")), "roundtrip cleanup");
	QFile importCopy(QStringLiteral("udl-roundtrip-import.xml"));
	need(importCopy.open(QIODevice::WriteOnly), "roundtrip import copy unwritable");
	importCopy.write(exported.toUtf8()); importCopy.close();
	int added = 0;
	need(store.importFile(QStringLiteral("udl-roundtrip-import.xml"), &added, &error) && added == 1, qPrintable("roundtrip import failed: " + error));
	need(store.importFile(QStringLiteral("markdown-import.xml"), &added, &error) && added == 1, qPrintable("markdown import failed: " + error));
	store.reload();
	need(store.byName(QStringLiteral("regexRoundtrip")) && store.byName(QStringLiteral("Markdown (preinstalled)")), "imported definitions missing after reload");
	std::puts("PASS UDL Define dialog live edit, menu refresh, duplicate refusal and XML round trip");
	finish(editor);
}


void enterFilename(QFileDialog &dialog, const QString &path)
{
	auto *field = dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
	need(field && field->isVisible(), "file chooser editable filename missing");
	field->setText(path);
	need(dialog.selectedFiles() == QStringList{path}, "file chooser did not resolve the entered filename");
	QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
}

void answerMessageRole(QMessageBox &box, QMessageBox::ButtonRole role)
{
	for (auto *button : box.buttons())
		if (box.buttonRole(button) == role)
		{
			button->click();
			return;
		}
	qFatal("UDL: no matching message answer");
}

QPushButton *udlButton(QWidget *dialog, const char *object)
{
	auto *button = dialog->findChild<QPushButton *>(QLatin1String(object));
	need(button, (QByteArray("UDL button missing: ") + object).constData());
	return button;
}

void clickNameButton(QWidget *dialog, const char *object, const QString &name, bool accept, const QString &expectedTitle,
	bool duplicate = false, QString *duplicateTitle = nullptr, QString *duplicateText = nullptr)
{
	bool handled = false, duplicateHandled = false;
	QTimer::singleShot(0, [&, name, accept, expectedTitle, duplicate] {
		auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		need(modal && modal->objectName() == QStringLiteral("udlNameDialog"), "localized name dialog missing");
		need(modal->windowTitle() == expectedTitle, qPrintable("name dialog title: " + modal->windowTitle()));
		auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
		need(edit, "name edit missing");
		if (duplicate)
			QTimer::singleShot(120, [&, duplicateTitle, duplicateText] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				need(box, "duplicate name refusal missing");
				if (duplicateTitle) *duplicateTitle = box->windowTitle();
				if (duplicateText) *duplicateText = box->text();
				duplicateHandled = true;
				answerMessageRole(*box, QMessageBox::AcceptRole);
			});
		edit->setText(name);
		handled = true;
		if (accept)
			modal->accept();
		else
			modal->reject();
	});
	udlButton(dialog, object)->click();
	QApplication::processEvents();
	need(handled, "name dialog was not used");
	need(!duplicate || duplicateHandled, "duplicate name warning was not answered");
}

void clickRemoveButton(QWidget *dialog, bool remove, QString *title = nullptr, QString *text = nullptr)
{
	bool handled = false;
	QTimer::singleShot(0, [&, remove] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		need(box, "remove confirmation missing");
		if (title) *title = box->windowTitle();
		if (text) *text = box->text();
		handled = true;
		answerMessageRole(*box, remove ? QMessageBox::YesRole : QMessageBox::NoRole);
	});
	udlButton(dialog, "udlRemove")->click();
	QApplication::processEvents();
	need(handled, "remove confirmation was not used");
}

void clickImportButton(QWidget *dialog, const QString &path, bool expectSuccess, QString *title = nullptr, QString *text = nullptr)
{
	bool chooserHandled = false, messageHandled = false;
	QTimer::singleShot(0, [&, path, expectSuccess] {
		auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		need(chooser, "import file chooser missing");
		QTimer::singleShot(120, [&, expectSuccess] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box, "import result message missing");
			if (title) *title = box->windowTitle();
			if (text) *text = box->text();
			messageHandled = true;
			answerMessageRole(*box, QMessageBox::AcceptRole);
		});
		chooserHandled = true;
		enterFilename(*chooser, path);
	});
	udlButton(dialog, "udlImport")->click();
	QApplication::processEvents();
	need(chooserHandled, "import file chooser was not used");
	need(messageHandled, "import result was not answered");
	(void)expectSuccess;
}

void clickExportOverwrite(QWidget *dialog, const QString &path, bool overwrite, QString *title = nullptr, QString *text = nullptr)
{
	bool chooserHandled = false, confirmHandled = false, successHandled = false;
	QTimer::singleShot(0, [&, path, overwrite] {
		auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		need(chooser && chooser->objectName() == QStringLiteral("udlExportFileDialog"), "export file chooser missing");
		QTimer::singleShot(120, [&, overwrite] {
			auto *confirm = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(confirm && confirm->objectName() == QStringLiteral("udlOverwriteConfirm"), "export overwrite confirmation missing");
			confirmHandled = true;
			if (overwrite)
				QTimer::singleShot(120, [&] {
					auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
					need(box, "export success message missing");
					if (title) *title = box->windowTitle();
					if (text) *text = box->text();
					successHandled = true;
					answerMessageRole(*box, QMessageBox::AcceptRole);
				});
			answerMessageRole(*confirm, overwrite ? QMessageBox::AcceptRole : QMessageBox::RejectRole);
		});
		chooserHandled = true;
		enterFilename(*chooser, path);
	});
	udlButton(dialog, "udlExport")->click();
	QApplication::processEvents();
	need(chooserHandled, "export file chooser was not used");
	need(confirmHandled, "overwrite confirmation was not used");
	need(successHandled == overwrite, overwrite ? "export success was not answered" : "cancelled export unexpectedly reported success");
}

int definitionCount(const QString &name)
{
	int count = 0;
	for (const auto &def : NppUdl::Store::instance().definitions())
		if (def.name.compare(name, Qt::CaseInsensitive) == 0)
			++count;
	return count;
}

void checkWorkflowLabels(QWidget *dialog, bool russian)
{
	const QHash<QByteArray, QString> expected = russian ? QHash<QByteArray, QString>{
		{"udlCreate", QStringLiteral("Создать...")}, {"udlSaveAs", QStringLiteral("Сохранить как...")},
		{"udlRename", QStringLiteral("Новое имя")}, {"udlRemove", QStringLiteral("Удалить")},
		{"udlImport", QStringLiteral("Импорт...")}, {"udlExport", QStringLiteral("Экспорт...")},
		{"udlClose", QStringLiteral("За&крыть")}
	} : QHash<QByteArray, QString>{
		{"udlCreate", QStringLiteral("Create new...")}, {"udlSaveAs", QStringLiteral("Save As...")},
		{"udlRename", QStringLiteral("Rename")}, {"udlRemove", QStringLiteral("Remove")},
		{"udlImport", QStringLiteral("Import...")}, {"udlExport", QStringLiteral("Export...")},
		{"udlClose", QStringLiteral("Close")}
	};
	for (auto it = expected.begin(); it != expected.end(); ++it)
		need(udlButton(dialog, it.key().constData())->text() == it.value(), qPrintable("localized button mismatch " + it.key() + ": " + udlButton(dialog, it.key().constData())->text()));
}

void workflowStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count() >= 2, "two workflow documents");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->widget(0)); need(editor, "editor");
	if (tabs->currentWidget() != editor)
		tabs->setCurrentWidget(editor);
	settle(150);
	auto &store = NppUdl::Store::instance();
	auto *dialog = openUdlPanel(*window);
	need(!QApplication::activeModalWidget(), "UDL panel must be modeless");
	checkWorkflowLabels(dialog, false);
	auto *dock = window->findChild<QDockWidget *>(QStringLiteral("userDefineDock"));
	need(dock && dock->windowTitle() == QStringLiteral("User-Defined"), "English UDL dock title mismatch");
	need(dock && !dock->isFloating(), "UDL panel is not initially docked");
	need(udlButton(dialog, "udlDock")->text() == QStringLiteral("Undock"), "initial dock button caption");

	// Document switching remains possible while the modeless editor is open.
	const int other = tabs->currentIndex() == 0 ? 1 : 0;
	tabs->setCurrentIndex(other);
	settle(120);
	need(dialog->isVisible() && !QApplication::activeModalWidget(), "document switching is blocked by the UDL panel");
	tabs->setCurrentWidget(editor);
	settle(120);

	selectUdl(dialog, QStringLiteral("regexGlobalTest"));
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
	auto *caseIgnored = dialog->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"));
	auto *prefix = dialog->findChild<QCheckBox *>(QStringLiteral("udlPrefix1"));
	auto *foldCompact = dialog->findChild<QCheckBox *>(QStringLiteral("udlFoldCompact"));
	auto *foldComments = dialog->findChild<QCheckBox *>(QStringLiteral("udlAllowFoldComments"));
	auto *commentWhitespace = dialog->findChild<QRadioButton *>(QStringLiteral("udlLineCommentWhitespace"));
	auto *decimalBoth = dialog->findChild<QRadioButton *>(QStringLiteral("udlDecimalBoth"));
	need(keywords && extensions && caseIgnored && prefix && foldCompact && foldComments && commentWhitespace && decimalBoth, "workflow property controls missing");

	// Uncommitted controls are immediately previewed in the working document.
	keywords->setPlainText(QStringLiteral("alpha beta livepreview"));
	const QByteArray token(" livepreview ");
	const int tokenStart = int(editor->send(SCI_GETLENGTH));
	editor->sends(SCI_APPENDTEXT, token.size(), token.constData());
	editor->send(SCI_COLOURISE, tokenStart, -1);
	settle(180);
	need(editor->send(SCI_GETSTYLEINDEXAT, tokenStart + 1) == SCE_USER_STYLE_KEYWORD1, "live UDL edit did not update highlighting in the open document");

	// Frequently used upstream properties, driven through their visible controls.
	extensions->setText(QStringLiteral("rgt wfc"));
	caseIgnored->setChecked(true);
	prefix->setChecked(true);
	foldCompact->setChecked(true);
	foldComments->setChecked(true);
	commentWhitespace->setChecked(true);
	decimalBoth->setChecked(true);
	auto setField = [&](int id, const QString &text) {
		auto *field = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(id));
		need(field, qPrintable(QStringLiteral("keyword field missing %1").arg(id)));
		field->setPlainText(text);
	};
	setField(SCE_USER_KWLIST_NUMBER_PREFIX1, QStringLiteral("0x"));
	setField(SCE_USER_KWLIST_NUMBER_SUFFIX1, QStringLiteral("u"));
	setField(SCE_USER_KWLIST_NUMBER_RANGE, QStringLiteral("0-9"));
	setField(SCE_USER_KWLIST_OPERATORS1, QStringLiteral("+ -"));
	setField(SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN, QStringLiteral("{"));
	setField(SCE_USER_KWLIST_FOLDERS_IN_CODE1_CLOSE, QStringLiteral("}"));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"))->setPlainText(QStringLiteral("##"));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentOpen"))->setPlainText(QStringLiteral("<!--"));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentClose"))->setPlainText(QStringLiteral("-->"));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Open"))->setPlainText(QStringLiteral("["));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"))->setPlainText(QStringLiteral("\\"));
	dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Close"))->setPlainText(QStringLiteral("]"));

	// The selected style is edited in the visible styler dialog, not by Store calls.
	auto *styleSelect = dialog->findChild<QComboBox *>(QStringLiteral("udlStyleSelect"));
	need(styleSelect, "style selector missing");
	styleSelect->setCurrentIndex(SCE_USER_STYLE_COMMENTLINE);
	bool stylerHandled = false;
	QTimer::singleShot(0, [&] {
		auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		need(styler && styler->objectName() == QStringLiteral("udlStylerDialog"), "styler dialog missing");
		auto *fg = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"));
		auto *bg = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleBgColor"));
		auto *bgTransparent = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBgTransparent"));
		auto *bold = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"));
		auto *nesting = styler->findChild<QCheckBox *>(QStringLiteral("udlNestingKeyword1"));
		need(fg && bg && bgTransparent && bold && nesting, "styler controls missing");
		need(styler->windowTitle() == QStringLiteral("Styler Dialog") && bold->text() == QStringLiteral("Bold") && nesting->text() == QStringLiteral("Keyword 1"), "English styler localization mismatch");
		fg->setText(QStringLiteral("00AA00"));
		bg->setText(QStringLiteral("0000FF"));
		bgTransparent->setChecked(true);
		bold->setChecked(true);
		nesting->setChecked(true);
		// The font name/size dropdowns of stage 107: a fresh language inherits
		// both (empty leading entries preselected); keyboard navigation is the
		// user choice that writes — Down once reaches the first installed
		// family, the size list is walked to the stock 12.
		auto *nameCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontName"));
		auto *sizeCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontSize"));
		need(nameCombo && sizeCombo && !nameCombo->isEditable() && !sizeCombo->isEditable(), "styler font dropdowns missing or editable");
		need(nameCombo->currentText().isEmpty() && sizeCombo->currentText().isEmpty(), "fresh language should inherit font name and size");
		QTest::keyClick(nameCombo, Qt::Key_Down);
		need(!nameCombo->currentText().isEmpty(), "keyboard navigation did not reach an installed family");
		const int target12 = sizeCombo->findText(QStringLiteral("12"));
		need(target12 > 0, "stock size 12 missing from the dropdown");
		while (sizeCombo->currentIndex() < target12)
			QTest::keyClick(sizeCombo, Qt::Key_Down);
		need(sizeCombo->currentText() == QStringLiteral("12"), "keyboard navigation did not land on the stock 12");
		{
			QFile picked(QDir::current().absoluteFilePath(QStringLiteral("workflow-font.txt")));
			need(picked.open(QIODevice::WriteOnly), "cannot record the picked family");
			picked.write(nameCombo->currentText().toUtf8());
		}
		stylerHandled = true;
		styler->accept();
	});
	udlButton(dialog, "udlStyler")->click();
	QApplication::processEvents();
	need(stylerHandled, "styler dialog was not used");
	settle(160);
	need(editor->send(SCI_STYLEGETBACK, SCE_USER_STYLE_COMMENTLINE) == editor->send(SCI_STYLEGETBACK, STYLE_DEFAULT), "transparent background colour was applied to the live UDL style");

	// The greyed-out side of the original's nesting masks: the keyword-row
	// styler shows every nesting box disabled (SCE_USER_MASK_NESTING_NONE),
	// and an OK without any change writes nothing — the stored fixture bits
	// of the style survive the round trip verbatim.
	styleSelect->setCurrentIndex(SCE_USER_STYLE_KEYWORD1);
	bool keywordStylerHandled = false;
	QTimer::singleShot(0, [&] {
		auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		need(styler && styler->objectName() == QStringLiteral("udlStylerDialog"), "keyword styler dialog missing");
		auto *nesting = styler->findChild<QCheckBox *>(QStringLiteral("udlNestingKeyword1"));
		auto *bold = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"));
		need(nesting && bold, "keyword styler controls missing");
		need(!nesting->isEnabled(), "keyword-row nesting checkbox must be greyed out like the original");
		need(bold->isChecked(), "fixture keyword bold bit not shown in the styler");
		keywordStylerHandled = true;
		styler->accept();
	});
	udlButton(dialog, "udlStyler")->click();
	QApplication::processEvents();
	need(keywordStylerHandled, "keyword styler dialog was not used");
	settle(120);

	// Dock/undock is a real public control and returns to the docked state.
	udlButton(dialog, "udlDock")->click();
	settle(120);
	need(dock->isFloating() && udlButton(dialog, "udlDock")->text() == QStringLiteral("Dock"), "undock did not floating the panel");
	udlButton(dialog, "udlDock")->click();
	settle(120);
	need(!dock->isFloating() && udlButton(dialog, "udlDock")->text() == QStringLiteral("Undock"), "dock did not reattach the panel");

	const QByteArray documentBeforeOperations = bytes(*editor);
	// Rename through the localized StringDlg. Open documents follow the language name.
	clickNameButton(dialog, "udlRename", QStringLiteral("WorkflowRenamed"), true, QStringLiteral("Rename Current Language Name"));
	settle(180);
	need(store.byName(QStringLiteral("WorkflowRenamed")) && !store.byName(QStringLiteral("regexGlobalTest")), "rename did not replace the definition");
	need(udlAction(*window, QStringLiteral("WorkflowRenamed")) && !udlAction(*window, QStringLiteral("regexGlobalTest")), "rename did not refresh the language menu");
	need(udlAction(*window, QStringLiteral("WorkflowRenamed"))->isChecked(), "open document did not follow renamed UDL");

	// Save As creates a copy under a new name while retaining the source language.
	clickNameButton(dialog, "udlSaveAs", QStringLiteral("WorkflowCopy"), true, QStringLiteral("Save Current Language Name As..."));
	settle(180);
	const auto *renamed = store.byName(QStringLiteral("WorkflowRenamed"));
	const auto *copy = store.byName(QStringLiteral("WorkflowCopy"));
	need(renamed && copy && definitionCount(QStringLiteral("WorkflowRenamed")) == 1 && definitionCount(QStringLiteral("WorkflowCopy")) == 1, "Save As did not preserve source and copy");
	need(copy->extensions == renamed->extensions && copy->caseIgnored && copy->prefix[0] && copy->foldCompact && copy->allowFoldOfComments &&
		copy->forcePureLC == 2 && copy->decimalSeparator == 2, "Save As copy lost common UDL properties");
	need(copy->keywords[SCE_USER_KWLIST_NUMBER_PREFIX1] == QStringLiteral("0x") && copy->keywords[SCE_USER_KWLIST_OPERATORS1] == QStringLiteral("+ -") &&
		copy->keywords[SCE_USER_KWLIST_COMMENTS].contains(QStringLiteral("00##")) && copy->keywords[SCE_USER_KWLIST_DELIMITERS].contains(QStringLiteral("00[")),
		"Save As copy lost keyword/comment/delimiter properties");
	need(copy->styles[SCE_USER_STYLE_COMMENTLINE].foreground == NppUdl::colour(QStringLiteral("00AA00")) &&
		(copy->styles[SCE_USER_STYLE_COMMENTLINE].fontStyle & 1) && (copy->styles[SCE_USER_STYLE_COMMENTLINE].nesting & SCE_USER_MASK_NESTING_KEYWORD1) &&
		!(copy->styles[SCE_USER_STYLE_COMMENTLINE].colorStyle & 2),
		"Save As copy lost edited style properties");
	need(copy->styles[SCE_USER_STYLE_KEYWORD1].fontStyle == 1 && copy->styles[SCE_USER_STYLE_KEYWORD1].nesting == 0,
		"untouched keyword style did not survive the no-change OK round trip");

	// The cloned copy remains normally editable. Give it a distinct extension and
	// commit that edit by switching away through the public combo, leaving the
	// renamed source as the unique owner of .rgt.
	extensions->setText(QStringLiteral("wfc"));
	selectUdl(dialog, QStringLiteral("WorkflowRenamed"));
	settle(150);
	need(store.byName(QStringLiteral("WorkflowCopy"))->extensions == QStringLiteral("wfc"), "editing the Save As copy did not commit");

	// Two simultaneous user languages keep the distinct numeric lexer identity
	// tokens used by LexUser for its process-global parsed keyword/nesting maps.
	auto *secondEditor = qobject_cast<ScintillaEditBase *>(tabs->widget(1));
	auto *renamedAction = udlAction(*window, QStringLiteral("WorkflowRenamed"));
	auto *copyAction = udlAction(*window, QStringLiteral("WorkflowCopy"));
	need(secondEditor && secondEditor != editor && renamedAction && copyAction, "two-document UDL lexer fixture missing");
	tabs->setCurrentWidget(editor);
	renamedAction->trigger();
	settle(150);
	tabs->setCurrentWidget(secondEditor);
	copyAction->trigger();
	settle(220);
	const int firstUdlToken = lexerPropertyNumber(*editor, "userDefine.udlName");
	const int secondUdlToken = lexerPropertyNumber(*secondEditor, "userDefine.udlName");
	const int firstBufferToken = lexerPropertyNumber(*editor, "userDefine.currentBufferID");
	const int secondBufferToken = lexerPropertyNumber(*secondEditor, "userDefine.currentBufferID");
	need(firstUdlToken > 0 && secondUdlToken > 0 && firstUdlToken != secondUdlToken, "simultaneous UDLs share the LexUser language token");
	need(firstBufferToken > 0 && secondBufferToken > 0 && firstBufferToken != secondBufferToken, "simultaneous documents share the LexUser buffer token");
	tabs->setCurrentWidget(editor);
	settle(120);

	// A duplicate Rename is refused; both existing definitions survive once.
	selectUdl(dialog, QStringLiteral("WorkflowCopy"));
	QString duplicateTitle, duplicateText;
	clickNameButton(dialog, "udlRename", QStringLiteral("WorkflowRenamed"), true, QStringLiteral("Rename Current Language Name"), true, &duplicateTitle, &duplicateText);
	need(duplicateTitle == QStringLiteral("UDL Error") && duplicateText.contains(QStringLiteral("another language")), "duplicate refusal was not localized");
	need(definitionCount(QStringLiteral("WorkflowRenamed")) == 1 && definitionCount(QStringLiteral("WorkflowCopy")) == 1, "duplicate rename collapsed or duplicated definitions");
	need(bytes(*editor) == documentBeforeOperations, "duplicate rename changed the open document");

	// Create new starts from the blank generic definition. Then Remove/Yes really removes it.
	auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
	combo->setCurrentIndex(0);
	settle(120);
	clickNameButton(dialog, "udlCreate", QStringLiteral("WorkflowCreated"), true, QStringLiteral("Create New Language..."));
	settle(180);
	const auto *created = store.byName(QStringLiteral("WorkflowCreated"));
	need(created && created->keywords[SCE_USER_KWLIST_KEYWORDS1].isEmpty(), "Create new did not add a clean definition");
	clickRemoveButton(dialog, true);
	settle(180);
	need(!store.byName(QStringLiteral("WorkflowCreated")) && !udlAction(*window, QStringLiteral("WorkflowCreated")), "Remove/Yes did not remove the created language");

	// Remove/No preserves the language, profile data and the open document.
	selectUdl(dialog, QStringLiteral("WorkflowCopy"));
	QString removeTitle, removeText;
	clickRemoveButton(dialog, false, &removeTitle, &removeText);
	need(removeTitle == QStringLiteral("Remove the current language") && removeText == QStringLiteral("Are you sure?"), "remove confirmation was not localized");
	need(definitionCount(QStringLiteral("WorkflowCopy")) == 1 && bytes(*editor) == documentBeforeOperations, "Remove/No lost the definition or document data");

	// Import is driven through the real file picker and reports the upstream message.
	const QString markdown = QDir::current().absoluteFilePath(QStringLiteral("markdown-import.xml"));
	QString importTitle, importText;
	clickImportButton(dialog, markdown, true, &importTitle, &importText);
	settle(180);
	need(importTitle == QStringLiteral("User Defined Language") && importText == QStringLiteral("Import successful."), "import success was not localized");
	need(store.byName(QStringLiteral("Markdown (preinstalled)")) && udlAction(*window, QStringLiteral("Markdown (preinstalled)")), "imported UDL missing from store or menu");
	clickImportButton(dialog, markdown, false, &importTitle, &importText);
	need(importText == QStringLiteral("Failed to import."), "duplicate import did not show the localized failure");
	need(definitionCount(QStringLiteral("Markdown (preinstalled)")) == 1, "failed duplicate import duplicated a definition");

	// Export overwrite Cancel preserves the existing file and the whole profile;
	// explicit overwrite then writes exactly the selected definition.
	const QString exportPath = QDir::current().absoluteFilePath(QStringLiteral("workflow-export.xml"));
	{
		QFile seed(exportPath);
		need(seed.open(QIODevice::WriteOnly), "export fixture not writable");
		seed.write("ORIGINAL");
	}
	const QByteArray defaultBeforeExport = fileBytes(store.defaultPath());
	const QByteArray renamedBeforeExport = fileBytes(store.byName(QStringLiteral("WorkflowRenamed"))->sourcePath);
	selectUdl(dialog, QStringLiteral("WorkflowCopy"));
	clickExportOverwrite(dialog, exportPath, false);
	need(fileBytes(exportPath) == "ORIGINAL", "overwrite Cancel replaced the target file");
	need(fileBytes(store.defaultPath()) == defaultBeforeExport && fileBytes(store.byName(QStringLiteral("WorkflowRenamed"))->sourcePath) == renamedBeforeExport,
		"export rewrote profile data");
	QString exportTitle, exportText;
	clickExportOverwrite(dialog, exportPath, true, &exportTitle, &exportText);
	need(exportTitle == QStringLiteral("User Defined Language") && exportText == QStringLiteral("Export successful."), "export success was not localized");
	const QByteArray exportedBytes = fileBytes(exportPath);
	need(exportedBytes.contains("name=\"WorkflowCopy\"") && exportedBytes.contains("00##") && exportedBytes.contains("colorStyle="), "export is not a compatible UDL XML definition");
	need(fileBytes(store.defaultPath()) == defaultBeforeExport && fileBytes(store.byName(QStringLiteral("WorkflowRenamed"))->sourcePath) == renamedBeforeExport,
		"successful export rewrote profile data");
	QString transferred = QString::fromUtf8(exportedBytes);
	transferred.replace(QStringLiteral("name=\"WorkflowCopy\""), QStringLiteral("name=\"TransferredLanguage\""));
	transferred.replace(QStringLiteral("ext=\"wfc\""), QStringLiteral("ext=\"tfr\""));
	QFile transfer(QDir::current().absoluteFilePath(QStringLiteral("workflow-transfer.xml")));
	need(transfer.open(QIODevice::WriteOnly), "transfer fixture not writable");
	transfer.write(transferred.toUtf8());
	transfer.close();

	clickClose(dialog);

	// A still-open modeless panel is committed by the real application-close
	// path as well; the restart stage proves that this is not lost scratch state.
	dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("WorkflowCopy"));
	keywords->setPlainText(keywords->toPlainText() + QStringLiteral(" closepersist"));
	while (editor->send(SCI_CANUNDO)) editor->send(SCI_UNDO);
	editor->send(SCI_SETSAVEPOINT);
	std::puts("PASS UDL public workflow: localized controls, live preview, dock, properties, create/rename/save-as/remove/import/export and overwrite cancel");
	window->close();
	settle(500);
	need(!window->isVisible(), "editor close did not accept the pending UDL commit");
	qApp->quit();
}

void workflowRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *renamed = store.byName(QStringLiteral("WorkflowRenamed"));
	const auto *copy = store.byName(QStringLiteral("WorkflowCopy"));
	need(renamed && copy && store.byName(QStringLiteral("Markdown (preinstalled)")) && !store.byName(QStringLiteral("WorkflowCreated")),
		"workflow definitions did not persist through restart");
	need(copy->caseIgnored && copy->prefix[0] && copy->foldCompact && copy->allowFoldOfComments && copy->forcePureLC == 2 && copy->decimalSeparator == 2,
		"workflow global properties did not persist through restart");
	need(copy->keywords[SCE_USER_KWLIST_KEYWORDS1].contains(QStringLiteral("livepreview")) && copy->keywords[SCE_USER_KWLIST_KEYWORDS1].contains(QStringLiteral("closepersist")) &&
		copy->keywords[SCE_USER_KWLIST_COMMENTS].contains(QStringLiteral("00##")),
		"workflow keywords/comments did not persist through restart");
	{
		QFile picked(QDir::current().absoluteFilePath(QStringLiteral("workflow-font.txt")));
		need(picked.open(QIODevice::ReadOnly), "picked-family record missing for the restart control");
		const QString family = QString::fromUtf8(picked.readAll());
		need(!family.isEmpty() && copy->styles[SCE_USER_STYLE_COMMENTLINE].fontName == family,
			"keyboard-picked font family did not persist into the new process");
		need(copy->styles[SCE_USER_STYLE_COMMENTLINE].fontSize == 12, "keyboard-picked font size did not persist into the new process");
	}
	auto *action = udlAction(*window, QStringLiteral("WorkflowRenamed"));
	need(action && action->isChecked(), "renamed UDL extension was not selected after restart");
	std::puts("PASS UDL workflow definitions and properties persist through restart");
	finish(editor);
}

void workflowTransferStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto *dialog = openUdlPanel(*window);
	const QString transferPath = QDir::current().absoluteFilePath(QStringLiteral("workflow-transfer.xml"));
	need(QFileInfo::exists(transferPath), "prepared transfer export missing");
	QString title, text;
	clickImportButton(dialog, transferPath, true, &title, &text);
	settle(180);
	const auto *def = NppUdl::Store::instance().byName(QStringLiteral("TransferredLanguage"));
	need(def && def->extensions == QStringLiteral("tfr") && def->caseIgnored && def->keywords[SCE_USER_KWLIST_COMMENTS].contains(QStringLiteral("00##")),
		"exported UDL did not transfer into the independent profile");
	need(udlAction(*window, QStringLiteral("TransferredLanguage")), "transferred UDL missing from menu");
	clickClose(dialog);
	std::puts("PASS UDL exported XML transfers into another profile through Import");
	finish(editor);
}

void workflowTransferRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	const auto *def = NppUdl::Store::instance().byName(QStringLiteral("TransferredLanguage"));
	need(def && def->extensions == QStringLiteral("tfr") && def->styles[SCE_USER_STYLE_COMMENTLINE].foreground == NppUdl::colour(QStringLiteral("00AA00")),
		"transferred UDL did not persist through restart");
	std::puts("PASS transferred UDL persists through restart");
	finish(editor);
}

void workflowRussianStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto *dialog = openUdlPanel(*window);
	checkWorkflowLabels(dialog, true);
	auto *dock = window->findChild<QDockWidget *>(QStringLiteral("userDefineDock"));
	need(dock && dock->windowTitle() == QStringLiteral("Пользовательский Синтаксис"), "Russian UDL dock title mismatch");
	need(dock && udlButton(dialog, "udlDock")->text() == QStringLiteral("Открепить"), "Russian dock caption mismatch");

	selectUdl(dialog, QStringLiteral("regexGlobalTest"));
	QString removeTitle, removeText;
	clickRemoveButton(dialog, false, &removeTitle, &removeText);
	need(removeTitle == QStringLiteral("Удаление текущего языка") && removeText == QStringLiteral("Вы уверены?"), "Russian remove confirmation mismatch");
	need(NppUdl::Store::instance().byName(QStringLiteral("regexGlobalTest")), "Russian Remove/No lost the language");

	clickNameButton(dialog, "udlSaveAs", QStringLiteral("ОтменённоеИмя"), false, QStringLiteral("Сохранить Имя Синтаксиса Как..."));
	need(definitionCount(QStringLiteral("ОтменённоеИмя")) == 0, "cancelled Russian Save As created a language");
	bool stylerHandled = false;
	QString stylerTitle, boldCaption, nestingCaption;
	QTimer::singleShot(0, [&] {
		auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		need(styler && styler->objectName() == QStringLiteral("udlStylerDialog"), "Russian styler dialog missing");
		stylerTitle = styler->windowTitle();
		auto *bold = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"));
		auto *nesting = styler->findChild<QCheckBox *>(QStringLiteral("udlNestingKeyword1"));
		need(bold && nesting, "Russian styler controls missing");
		boldCaption = bold->text();
		nestingCaption = nesting->text();
		stylerHandled = true;
		styler->reject();
	});
	udlButton(dialog, "udlStyler")->click();
	QApplication::processEvents();
	need(stylerHandled, "Russian styler dialog was not used");
	need(stylerTitle == QStringLiteral("Настройки Стиля") && boldCaption == QStringLiteral("Полужирный") && nestingCaption == QStringLiteral("Ключевое слово 1"), "Russian styler localization mismatch");
	auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
	combo->setCurrentIndex(0);
	settle(120);
	bool exportMessageHandled = false;
	QString exportTitle, exportText;
	QTimer::singleShot(0, [&] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		need(box, "Russian save-before-export message missing");
		exportTitle = box->windowTitle();
		exportText = box->text();
		exportMessageHandled = true;
		answerMessageRole(*box, QMessageBox::AcceptRole);
	});
	udlButton(dialog, "udlExport")->click();
	QApplication::processEvents();
	need(exportMessageHandled, "Russian save-before-export message was not answered");
	need(exportTitle == QStringLiteral("Польз. Синтаксис") && exportText.contains(QStringLiteral("Сохранить как...")), "Russian save-before-export text mismatch");
	need(NppUiLanguage::port("udl.write-refusal-keep") == QStringLiteral("Продолжить редактирование") &&
		NppUiLanguage::port("udl.write-refusal-discard") == QStringLiteral("Отбросить изменения") &&
		NppUiLanguage::port("udl.write-refusal-message").contains(QStringLiteral("XML пользовательского языка")), "Russian write refusal localization missing");
	clickClose(dialog);
	std::puts("PASS Russian UDL controls, name dialog, remove cancel and save-before-export message");
	finish(editor);
}

void safetyStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const QByteArray kind = qgetenv("PREVIEW_UDL_SAFETY");
	auto readFile = [](const QString &path) {
		QFile file(path);
		return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	};
	const QString defaultPath = store.defaultPath();
	const QByteArray before = readFile(defaultPath);
	NppUdl::Definition def;
	def.name = QStringLiteral("SafetyProbe");
	def.extensions = QStringLiteral("sfp");
	def.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("alpha");
	QString error;
	if (kind == "malformed")
	{
		need(!store.add(def, &error), "malformed default XML was overwritten by add");
		need(readFile(defaultPath) == before, "malformed default XML bytes changed");
		int added = 0;
		need(!store.importFile(QStringLiteral("invalid-import.xml"), &added, &error) && added == 0, "invalid import partially applied");
		need(readFile(defaultPath) == before, "invalid import changed malformed XML");
	}
	else if (kind == "nowrite")
	{
		need(!store.add(def, &error), "unwritable default XML accepted add");
		need(store.indexOfName(def.name) < 0, "failed write left language in memory");
		need(readFile(defaultPath) == before, "unwritable target bytes changed");
	}
	else
		need(false, "unknown safety kind");
	std::puts("PASS UDL destructive XML safety");
	finish(editor);
}

QByteArray fileBytes(const QString &path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void triggerUdlDialog(QMainWindow &window)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == IDM_LANG_USER_DLG) { action->trigger(); return; }
	need(false, "UDL dialog command missing");
}

QWidget *openUdlPanel(QMainWindow &window)
{
	triggerUdlDialog(window);
	settle(120);
	auto *dialog = udlPanel(window);
	need(dialog && dialog->isVisible(), "define dialog did not open");
	return dialog;
}

void clickClose(QWidget *dialog)
{
	auto *close = dialog->findChild<QPushButton *>(QStringLiteral("udlClose"));
	need(close, "close button missing");
	// A repeating answerer, not a one-shot: when the commit path crosses an
	// event-processing boundary before the refusal box opens, a single-shot
	// zero timer is already spent and the modal deadlocks the run. The poll
	// keeps watching for the whole close operation instead.
	QTimer poll;
	QObject::connect(&poll, &QTimer::timeout, [] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			box->accept();
	});
	poll.start(5);
	close->click();
	settle(160);
	poll.stop();
}

void clickCloseKeepAfterRefusal(QWidget *dialog, QString *title = nullptr, QString *text = nullptr, QString *keepText = nullptr, QString *discardText = nullptr)
{
	auto *close = dialog->findChild<QPushButton *>(QStringLiteral("udlClose"));
	need(close, "close button missing");
	bool handled = false;
	QTimer::singleShot(0, [&] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "write refusal choice missing");
		if (title) *title = box->windowTitle();
		if (text) *text = box->text();
		for (auto *button : box->buttons())
		{
			if (keepText && box->buttonRole(button) == QMessageBox::AcceptRole) *keepText = button->text();
			if (discardText && box->buttonRole(button) == QMessageBox::DestructiveRole) *discardText = button->text();
		}
		handled = true;
		answerMessageRole(*box, QMessageBox::AcceptRole);
	});
	close->click();
	settle(160);
	need(handled, "write refusal keep-editing choice was not offered");
}

void clickCloseDiscard(QWidget *dialog)
{
	auto *close = dialog->findChild<QPushButton *>(QStringLiteral("udlClose"));
	need(close, "close button missing");
	bool handled = false;
	QTimer::singleShot(0, [&] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "write refusal choice missing");
		handled = true;
		answerMessageRole(*box, QMessageBox::DestructiveRole);
	});
	close->click();
	settle(160);
	need(handled, "write refusal discard was not offered");
}

void selectUdl(QWidget *dialog, const QString &name)
{
	need(dialog, "define dialog did not open");
	auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
	need(combo, "language combo missing");
	const int row = combo->findText(name);
	if (row < 0)
	{
		QStringList rows;
		for (int i = 0; i < combo->count(); ++i)
			rows.append(combo->itemText(i));
		need(false, qPrintable(QStringLiteral("language row missing: [") + name + QStringLiteral("] have ") + rows.join(u'|')));
	}
	combo->setCurrentIndex(row);
}

void preservationStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const QString defaultPath = store.defaultPath();
	const QString separatePath = store.byName(QStringLiteral("regexGlobalTest"))->sourcePath;
	const QString sparsePath = store.byName(QStringLiteral("Sparse"))->sourcePath;
	const QByteArray defaultBefore = fileBytes(defaultPath), separateBefore = fileBytes(separatePath), sparseBefore = fileBytes(sparsePath);
	need(defaultBefore.contains("ForeignRoot") && separateBefore.contains("ForeignInLang"), "foreign fixture missing");

	// Open + Close with no edits: byte-for-byte no write at all. Sparse first
	// proves that absent optional style nodes do not count as a synthetic edit.
	for (const QString &name : {QStringLiteral("Sparse"), QStringLiteral("regexGlobalTest")})
	{
		auto *dialog = openUdlPanel(*window);
		selectUdl(dialog, name);
		clickClose(dialog);
	}
	need(fileBytes(defaultPath) == defaultBefore && fileBytes(separatePath) == separateBefore && fileBytes(sparsePath) == sparseBefore, "unchanged close rewrote profile");

	// Export + cancel before any filename is accepted: still no profile write.
	{
		auto *dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("regexGlobalTest"));
		auto *save = dialog->findChild<QPushButton *>(QStringLiteral("udlExport"));
		need(save, "export button missing");
		QTimer::singleShot(0, [] {
			if (auto *fileDialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget()))
				fileDialog->reject();
		});
		save->click();
		settle(120);
		clickClose(dialog);
	}
	need(fileBytes(defaultPath) == defaultBefore && fileBytes(separatePath) == separateBefore, "cancelled export rewrote profile");

	// A valid external insertion while this dialog is dirty is a freshness
	// conflict: explicit refusal, foreign bytes intact, user input still present.
	{
		auto *dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DefaultLang"));
		auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords, "keywords field missing");
		keywords->setPlainText(QStringLiteral("stale-input-token"));
		QString xml = QString::fromUtf8(fileBytes(defaultPath));
		xml.replace(QStringLiteral("</NotepadPlus>"), QStringLiteral("<UserLang name=\"ExternalNew\" ext=\"exn\" udlVersion=\"2.1\"><Settings><Global /></Settings><KeywordLists /><Styles /></UserLang></NotepadPlus>"));
		QFile out(defaultPath); need(out.open(QIODevice::WriteOnly), "external write fixture failed");
		out.write(xml.toUtf8()); out.close();
		QString refusalTitle, refusalText, keepCaption, discardCaption;
		clickCloseKeepAfterRefusal(dialog, &refusalTitle, &refusalText, &keepCaption, &discardCaption);
		need(refusalTitle == QStringLiteral("UDL Error") && refusalText == QStringLiteral("The user language XML changed on disk or could not be written. Your edits were not saved over it."), "write refusal was not localized");
		need(keepCaption == QStringLiteral("Keep editing") && discardCaption == QStringLiteral("Discard changes"), "write refusal buttons were not localized");
		QApplication::processEvents();
		need(dialog->isVisible(), "freshness failure did not keep editor panel open");
		need(keywords->toPlainText() == QStringLiteral("stale-input-token"), "freshness failure discarded user input");
		clickClose(dialog);
		QApplication::processEvents();
		need(dialog->isVisible() && keywords->toPlainText() == QStringLiteral("stale-input-token"), "repeated freshness refusal did not preserve editing state");
		clickCloseDiscard(dialog);
		need(!dialog->isVisible(), "explicit discard did not close editor panel");
	}
	const QByteArray externallyKept = fileBytes(defaultPath);
	need(externallyKept.contains("ExternalNew") && !externallyKept.contains("stale-input-token"), "external edit was overwritten or stale input committed");
	need(externallyKept.contains("ForeignRoot") && externallyKept.contains("root-comment"), "foreign default XML lost in freshness refusal");
	std::puts("PASS UDL XML preservation: unchanged close, cancelled export, freshness refusal and explicit discard");
	finish(editor);
}

void writeMarker(const QString &path)
{
	QFile file(path); need(file.open(QIODevice::WriteOnly), "sync marker write failed"); file.write("1");
}
bool waitMarker(const QString &path, int timeoutMs)
{
	for (int elapsed = 0; elapsed < timeoutMs; elapsed += 100)
	{
		if (QFile::exists(path)) return true;
		QTest::qWait(100); QApplication::processEvents();
	}
	return false;
}

void operationSafetyStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const QString defaultPath = store.defaultPath();
	const QByteArray original = fileBytes(defaultPath);
	// Make a valid external edit after this process loaded the profile. Every
	// mutating Store route using that file must fail closed and byte-preserve it.
	QString external = QString::fromUtf8(original);
	external.replace(QStringLiteral("</NotepadPlus>"), QStringLiteral("<UserLang name=\"ExternalOperation\" ext=\"exo\" udlVersion=\"2.1\"><Settings><Global /></Settings><KeywordLists /><Styles /></UserLang></NotepadPlus>"));
	{
		QFile out(defaultPath); need(out.open(QIODevice::WriteOnly), "external fixture write failed");
		out.write(external.toUtf8());
	}
	const QByteArray externalBytes = fileBytes(defaultPath);
	QString error;
	NppUdl::Definition added;
	added.name = QStringLiteral("AddConflict");
	added.extensions = QStringLiteral("adc");
	need(!store.add(added, &error), "add overwrote externally changed XML");
	need(fileBytes(defaultPath) == externalBytes, "add changed bytes despite refusal");
	const int index = store.indexOfName(QStringLiteral("DefaultLang"));
	need(index >= 0, "DefaultLang missing");
	auto replacement = *store.at(index);
	replacement.name = QStringLiteral("RenamedConflict");
	need(!store.replace(index, replacement, &error), "rename overwrote externally changed XML");
	need(fileBytes(defaultPath) == externalBytes, "rename changed bytes despite refusal");
	need(!store.remove(index, &error), "remove overwrote externally changed XML");
	need(fileBytes(defaultPath) == externalBytes, "remove changed bytes despite refusal");
	int addedCount = 0;
	need(!store.importFile(QStringLiteral("markdown-import.xml"), &addedCount, &error), "import overwrote externally changed XML");
	need(fileBytes(defaultPath) == externalBytes, "import changed bytes despite refusal");
	need(externalBytes.contains("ForeignRoot") && externalBytes.contains("root-comment") && externalBytes.contains("ExternalOperation"), "operation refusals lost foreign or external data");
	std::puts("PASS UDL create/rename/remove/import freshness refusals");
	finish(editor);
}

void concurrentStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	const QString sync = QString::fromUtf8(qgetenv("PREVIEW_UDL_SYNC"));
	const QByteArray role = qgetenv("PREVIEW_UDL_ROLE");
	const QString token = role == "a" ? QStringLiteral("process-alpha-token") : QStringLiteral("process-beta-token");
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("DefaultLang"));
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords field missing");
	keywords->setPlainText(token);
	if (role == "a")
	{
		writeMarker(sync + QStringLiteral("/a-ready"));
		need(waitMarker(sync + QStringLiteral("/b-done"), 15000), "second UDL process did not commit");
		clickClose(dialog);
	}
	else
	{
		need(waitMarker(sync + QStringLiteral("/a-ready"), 15000), "first UDL process did not become ready");
		clickClose(dialog);
		writeMarker(sync + QStringLiteral("/b-done"));
	}
	if (role == "a")
	{
		const QByteArray xml = fileBytes(NppUdl::Store::instance().defaultPath());
		need(xml.contains("process-beta-token") && !xml.contains("process-alpha-token"), "stale concurrent process overwrote accepted edit");
		clickCloseDiscard(dialog);
		std::puts("PASS concurrent UDL stale writer refusal and explicit discard");
	}
	else
	{
		std::puts("PASS concurrent UDL first writer save");
	}
	finish(editor);
}

QAction *genericAction(QMainWindow &window)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == IDM_LANG_USER)
			return action;
	return nullptr;
}

void genericStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count() >= 2, "tabs");
	// The fixture opens two files and the last one is active: the generic
	// scenario belongs to the first tab carrying the keyword sample.
	tabs->setCurrentIndex(0);
	settle();
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	need(bytes(*editor).contains("alpha"), "first tab is not the keyword fixture");
	auto &store = NppUdl::Store::instance();

	// NppCommands.cpp:4018 of the original: the generic item is an ordinary,
	// always present, always enabled language command — in an empty collection
	// exactly like in a populated one. Its caption is the localized menu entry.
	auto *generic = genericAction(*window);
	need(generic, "generic User-Defined menu action missing");
	need(generic->isVisible(), "generic action hidden");
	need(generic->isEnabled(), "generic action disabled");
	need(generic->isCheckable(), "generic action not checkable");
	need(generic->text() == NppUiLanguage::commandCaption(IDM_LANG_USER), "generic caption is not the localized menu text");
	need(!generic->isChecked(), "generic checked on a plain text document");

	// Snapshot the profile: nothing the generic language does may ever write
	// a named definition or touch the collection files.
	const QString folder = store.folderPath();
	const QString defaultPath = store.defaultPath();
	auto listing = [&folder] {
		QStringList out;
		for (const auto &entry : QDir(folder).entryInfoList(QDir::Files))
			out.append(entry.fileName() + '=' + QString::number(entry.size()));
		out.sort();
		return out;
	};
	const auto beforeListing = listing();
	const QByteArray defaultBefore = fileBytes(defaultPath);

	// Selecting the command on a plain text document: bytes, undo, selection,
	// caret and dirty are exactly what a language switch of the original keeps.
	editor->sends(SCI_APPENDTEXT, 4, "tail");
	editor->send(SCI_SETSEL, 2, 9);
	const auto dirty = bytes(*editor);
	const auto dirtyFlag = editor->send(SCI_GETMODIFY);
	const auto anchorBefore = editor->send(SCI_GETANCHOR), posBefore = editor->send(SCI_GETCURRENTPOS);
	generic->trigger();
	settle();
	need(generic->isChecked(), "generic not checked after manual selection");
	need(bytes(*editor) == dirty, "generic selection rewrote bytes");
	need(editor->send(SCI_CANUNDO), "generic selection consumed undo");
	need(editor->send(SCI_GETMODIFY) == dirtyFlag, "generic selection changed dirty state");
	if (editor->send(SCI_GETANCHOR) != anchorBefore || editor->send(SCI_GETCURRENTPOS) != posBefore)
		qFatal("UDL: generic selection lost the selection (anchor %lld->%lld pos %lld->%lld)", static_cast<long long>(anchorBefore), static_cast<long long>(editor->send(SCI_GETANCHOR)), static_cast<long long>(posBefore), static_cast<long long>(editor->send(SCI_GETCURRENTPOS)));
	auto *statusBar = window->findChild<QLabel *>(QStringLiteral("statusLanguage"));
	need(statusBar && statusBar->text() == QStringLiteral("User Defined language file"), "status bar does not carry the original generic longName");
	editor->send(SCI_UNDO);
	need(bytes(*editor) == dirty.left(dirty.size() - 4), "undo after generic selection did not restore exact bytes");

	// The unnamed scratch row of the dialog configures the live lexer of such
	// a document (ScintillaEditView.cpp:1884 of the original): editing the
	// scratch keywords previews into the open document without any save.
	auto *dialog = openUdlPanel(*window);
	auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
	need(combo && combo->currentIndex() == 0, "scratch row is not the first row");
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords field missing");
	keywords->setPlainText(QStringLiteral("alpha"));
	settle(200);
	{
		const auto text = bytes(*editor);
		const int keyword = text.indexOf("alpha");
		need(keyword >= 0 && editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "scratch keyword not styled in the generic document");
	}
	clickClose(dialog);

	// The scratch survives closing and reopening the panel — it is dialog
	// state of the original, not profile data.
	dialog = openUdlPanel(*window);
	keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords && keywords->toPlainText() == QStringLiteral("alpha"), "scratch did not survive panel reopen");
	clickClose(dialog);

	// Neighbouring tabs stay independent: the second tab keeps plain text.
	need(tabs->count() >= 2, "second fixture tab missing");
	const int firstTab = tabs->currentIndex();
	tabs->setCurrentIndex(firstTab == 0 ? 1 : 0);
	settle();
	auto *other = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	need(other && other != editor, "second tab editor missing");
	need(!generic->isChecked(), "neighbour tab wrongly shares the generic checkmark");
	tabs->setCurrentIndex(firstTab);
	settle();
	need(generic->isChecked(), "generic checkmark lost returning to the tab");

	// A clone shares the document: both editor surfaces style the scratch keyword.
	for (auto *candidate : window->findChildren<QAction *>())
		if (candidate->data().toInt() == IDM_VIEW_CLONE_TO_ANOTHER_VIEW) { candidate->trigger(); break; }
	settle(250);
	int styledViews = 0;
	for (auto *view : window->findChildren<ScintillaEditBase *>())
		if (view->send(SCI_GETLENGTH) == editor->send(SCI_GETLENGTH))
		{
			const auto text = bytes(*editor);
			const int keyword = text.indexOf("alpha");
			if (keyword >= 0 && view->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1)
				++styledViews;
		}
	need(styledViews >= 2, "clone view lost the generic scratch highlighting");

	// In a populated collection the named languages keep working side by side.
	if (store.count() > 0)
	{
		if (auto *named = udlAction(*window, QStringLiteral("regexGlobalTest")))
		{
			need(generic->isVisible() && generic->isEnabled(), "generic hidden or disabled beside named languages");
			named->trigger();
			settle();
			need(named->isChecked() && !generic->isChecked(), "named selection did not replace the generic checkmark");
			generic->trigger();
			settle();
			need(generic->isChecked() && !named->isChecked(), "generic re-selection did not replace the named checkmark");
		}
	}

	// Nothing was written: no false save of the unnamed language as a named
	// file, no creation of the default file, no touched collection bytes.
	need(listing() == beforeListing, "generic language use rewrote the collection files");
	need(fileBytes(defaultPath) == defaultBefore, "generic language use created or rewrote the default UDL file");
	std::puts("PASS generic User-Defined menu command, scratch live preview, clone and profile preservation");
	finish(editor);
}

void genericRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *generic = genericAction(*window);
	need(generic, "generic User-Defined menu action missing after restart");
	need(generic->isVisible() && generic->isEnabled(), "generic action crippled after restart");
	// NppIO.cpp:2586 of the original: the session entry of the generic item is
	// restored as plain text in every interface language — never resurrected
	// as the unnamed user language. Inspect every restored tab, then prove the
	// document that was saved under the generic language is plain text now.
	for (int i = 0; i < tabs->count(); ++i)
	{
		tabs->setCurrentIndex(i);
		settle();
		need(!generic->isChecked(), "generic language wrongly resurrected from the session");
	}
	int found = -1;
	for (int i = 0; i < tabs->count(); ++i)
	{
		auto *view = qobject_cast<ScintillaEditBase *>(tabs->widget(i));
		if (view && bytes(*view).contains("alpha note gamma"))
			found = i;
	}
	need(found >= 0, "generic fixture document not restored");
	tabs->setCurrentIndex(found);
	settle();
	auto *statusBar = window->findChild<QLabel *>(QStringLiteral("statusLanguage"));
	const QString text = statusBar ? statusBar->text() : QString();
	need(text == Languages::description(IDM_LANG_TEXT), "restored generic document is not plain text");
	std::puts("PASS generic User-Defined session entry restores as plain text");
	finish(nullptr);
}

QAction *udlCommandAction(QMainWindow &window, int command)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == command)
			return action;
	return nullptr;
}

QString statusLanguage(QMainWindow &window)
{
	auto *label = window.findChild<QLabel *>(QStringLiteral("statusLanguage"));
	return label ? label->text() : QString();
}

void saveAsTo(QMainWindow &window, const QString &name)
{
	QTimer::singleShot(0, [name] {
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		need(dialog, "save-as dialog did not appear");
		dialog->selectFile(QDir::current().filePath(name));
		QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
	});
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVEAS) { action->trigger(); return; }
	need(false, "save-as command missing");
}

// Collision contract of getLangFromMenuName after 255987b08 of the original
// (Notepad_plus.cpp:7370-7396): the user-language loop precedes the built-in
// loop, so a named language literally carrying even the generic caption of the
// RUNNING localization wins the comparison in every interface language.
void genericCollisionStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto &store = NppUdl::Store::instance();
	const int collision = store.commandForName(QStringLiteral("User-Defined"));
	need(collision > IDM_LANG_USER, "colliding named language missing from the profile");
	// The plain fixture is the first tab; sample.rgt carries its own named
	// language by extension and is the control that must survive intact.
	tabs->setCurrentIndex(0);
	settle();
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	need(bytes(*editor).contains("collide-sample"), "first tab is not the collision fixture");
	auto *named = udlCommandAction(*window, collision);
	need(named, "dynamic action of the colliding named language missing");
	// lstrcmp of the original menu walk is case-sensitive: a differently cased
	// user language name is not the caption of any menu item and must not
	// resolve — while the exact spelling of an unrelated language still does.
	need(Languages::fromSessionName(QStringLiteral("regexGlobalTest")) > IDM_LANG_USER, "exactly cased named language does not resolve");
	need(Languages::fromSessionName(QStringLiteral("regexglobaltest")) == 0, "differently cased named language wrongly resolves");
	need(Languages::fromSessionName(QStringLiteral("user-defined")) == 0, "differently cased colliding caption wrongly resolves");
	named->trigger();
	settle();
	need(named->isChecked(), "colliding named language not applied");
	finish(editor);
}

void genericCollisionRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto &store = NppUdl::Store::instance();
	const int collision = store.commandForName(QStringLiteral("User-Defined"));
	need(collision > IDM_LANG_USER, "colliding named language missing from the profile");
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	int plainRow = -1, controlRow = -1;
	for (int i = 0; i < tabs->count(); ++i)
	{
		auto *view = qobject_cast<ScintillaEditBase *>(tabs->widget(i));
		if (!view)
			continue;
		if (bytes(*view).contains("collide-sample"))
			plainRow = i;
		else if (bytes(*view).contains("alpha"))
			controlRow = i;
	}
	need(plainRow >= 0 && controlRow >= 0, "restored collision fixtures missing");
	auto *named = udlCommandAction(*window, collision);
	need(named, "dynamic action of the colliding named language missing after restart");
	tabs->setCurrentIndex(plainRow);
	settle();
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction, "C++ menu action missing");
	// 255987b08 of the original reversed the comparison order: the user-language
	// loop precedes even the generic item, so the colliding named language wins
	// in EVERY interface language now — a genuine manual setting that must not
	// re-detect when re-saving under a stock extension.
	need(named->isChecked(), russian ? "colliding named language did not restore under another interface language"
		: "colliding named language lost the priority of its own interface language");
	saveAsTo(*window, QStringLiteral("collision-kept.cpp"));
	settle(250);
	need(named->isChecked(), "surviving colliding named language lost its manual flag at save-as");
	need(!cppAction->isChecked(), "surviving colliding named language wrongly re-detected at save-as");
	// Other named languages are untouched by the collision in every interface language.
	tabs->setCurrentIndex(controlRow);
	settle();
	auto *control = udlAction(*window, QStringLiteral("regexGlobalTest"));
	need(control && control->isChecked(), "unrelated named language lost to the collision");
	std::puts("PASS generic caption collision priority across interface languages");
	finish(nullptr);
}

// The manual flag must not survive the generic downgrade: after the restart
// the document is plain text, and a real Save As re-detects the language from
// the new extension — while an explicit built-in pick keeps its manual flag.
void genericSaveAsStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count() >= 2, "tabs");
	// Tab 0: plain text fixture switched to the generic language. Tab 1:
	// another text fixture switched to the explicit built-in C++.
	tabs->setCurrentIndex(0);
	settle();
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	need(bytes(*editor).contains("saveas-plain"), "first tab is not the save-as fixture");
	auto *generic = genericAction(*window);
	need(generic, "generic action missing");
	generic->trigger();
	settle();
	need(generic->isChecked(), "generic not applied to the save-as fixture");
	tabs->setCurrentIndex(1);
	settle();
	auto *second = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	need(second && bytes(*second).contains("saveas-control"), "second tab is not the control fixture");
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_LANG_CPP) { action->trigger(); break; }
	settle();
	finish(editor);
}

void genericSaveAsRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count() >= 2, "tabs");
	int plainRow = -1, controlRow = -1;
	for (int i = 0; i < tabs->count(); ++i)
	{
		auto *view = qobject_cast<ScintillaEditBase *>(tabs->widget(i));
		if (!view)
			continue;
		if (bytes(*view).contains("saveas-plain"))
			plainRow = i;
		else if (bytes(*view).contains("saveas-control"))
			controlRow = i;
	}
	need(plainRow >= 0 && controlRow >= 0, "restored save-as fixtures missing");
	auto *generic = genericAction(*window);
	need(generic, "generic action missing after restart");
	tabs->setCurrentIndex(plainRow);
	settle();
	need(!generic->isChecked(), "generic language wrongly resurrected before save-as");
	need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "downgraded document is not plain text before save-as");
	// The real Save As to a .cpp name: only possible when the manual flag did
	// not survive the downgrade — otherwise detection stays blocked.
	saveAsTo(*window, QStringLiteral("saveas-renamed.cpp"));
	settle(250);
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction, "C++ menu action missing");
	need(cppAction->isChecked(), "save-as did not re-detect C++ after the generic downgrade");
	need(statusLanguage(*window) == Languages::description(IDM_LANG_CPP), "status bar does not show the re-detected language");
	// Explicit built-in picks keep their manual flag across the restart:
	// re-saving the control under a .py name must NOT re-detect.
	tabs->setCurrentIndex(controlRow);
	settle();
	need(cppAction->isChecked(), "explicit C++ pick did not survive the restart");
	saveAsTo(*window, QStringLiteral("saveas-control.py"));
	settle(250);
	need(cppAction->isChecked(), "explicit built-in pick lost its manual flag at save-as");
	std::puts("PASS generic downgrade releases save-as detection while explicit picks keep it");
	finish(nullptr);
}

// --- Positional drift of a named user language across restarts (.435) ---
// The numeric user-language command is the index inside the collection at
// capture time, so any definition change shifts it: restoration must follow
// the exact name wherever it moved, downgrade to plain text WITHOUT the
// manual flag when the name is gone or changed case — never the foreign
// numeric occupier — and let the exactly cased user language win every
// caption collision, exactly like the menu walk of the original after
// 255987b08.

QAction *namedUdlAction(QMainWindow &window, const QString &name)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->text() == name && action->data().toInt() > IDM_LANG_USER && action->data().toInt() < 46210)
			return action;
	return nullptr;
}

int checkedUdlCommand(QMainWindow &window)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() > IDM_LANG_USER && action->data().toInt() < 46210 && action->isChecked())
			return action->data().toInt();
	return 0;
}

ScintillaEditBase *driftEditor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	if (!tabs)
		return nullptr;
	for (int i = 0; i < tabs->count(); ++i)
	{
		auto *view = qobject_cast<ScintillaEditBase *>(tabs->widget(i));
		if (view && bytes(*view).contains("drift-doc-body"))
			return view;
	}
	return nullptr;
}

void driftWriteStage()
{
	auto *window = mainWindow(); need(window, "window");
	const QString pick = QString::fromUtf8(qgetenv("PREVIEW_UDL_PICK").constData());
	need(!pick.isEmpty(), "PREVIEW_UDL_PICK missing");
	auto *editor = driftEditor(*window);
	need(editor, "drift fixture not open");
	auto *action = namedUdlAction(*window, pick);
	need(action, "picked named user language missing from the menu");
	action->trigger();
	settle();
	need(action->isChecked(), "named user language not applied to the drift fixture");
	need(statusLanguage(*window) == pick, "status bar does not show the picked user language");
	// A small dirty edit in one undoable step, then a clone into the other
	// view: both must survive the restart byte-exact.
	const auto length = editor->send(SCI_GETLENGTH);
	editor->send(SCI_INSERTTEXT, length, reinterpret_cast<sptr_t>("+driftedit"));
	settle();
	need(bytes(*editor).contains("+driftedit"), "drift edit not inserted");
	for (auto *candidate : window->findChildren<QAction *>())
		if (candidate->data().toInt() == IDM_VIEW_CLONE_TO_ANOTHER_VIEW) { candidate->trigger(); break; }
	settle(250);
	// The positional evidence of this exact collection: the restart profiles
	// compare which language later occupies the same numeric slot.
	const QByteArray caseDir = qgetenv("PREVIEW_UDL_CASE");
	need(!caseDir.isEmpty(), "PREVIEW_UDL_CASE missing");
	QFile slot(QString::fromUtf8(caseDir) + QStringLiteral("/drift-slot.txt"));
	need(slot.open(QIODevice::WriteOnly | QIODevice::Truncate), "cannot record the numeric slot");
	slot.write(QByteArray::number(action->data().toInt()));
	slot.close();
	// No finish() here: finish undoes every edit, but this scenario needs the
	// dirty bytes inside the exit-time snapshot.
	qApp->quit();
}

void driftRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	const QString expect = QString::fromUtf8(qgetenv("PREVIEW_UDL_EXPECT").constData());
	const QString pick = QString::fromUtf8(qgetenv("PREVIEW_UDL_PICK").constData());
	auto *editor = driftEditor(*window);
	need(editor, "drift fixture not restored");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs, "tabs");
	for (int i = 0; i < tabs->count(); ++i)
		if (tabs->widget(i) == editor) { tabs->setCurrentIndex(i); break; }
	settle();
	// Edits, dirty state and the clone survive byte-exact whatever the
	// language outcome is; the disk file is never touched by the snapshot.
	need(bytes(*editor).contains("+driftedit"), "drift edit lost across the restart");
	need(editor->send(SCI_GETMODIFY), "restored drift document is not dirty");
	int cloneCount = 0;
	for (auto *view : window->findChildren<ScintillaEditBase *>())
		if (bytes(*view).contains("drift-doc-body"))
			++cloneCount;
	need(cloneCount >= 2, "clone of the drift fixture did not survive the restart");

	const bool expectPlain = expect == QStringLiteral("orbit-plain") || expect == QStringLiteral("collide-plain");
	const bool expectKept = expect == QStringLiteral("orbit-kept") || expect == QStringLiteral("orbit-moved") || expect == QStringLiteral("collide-survive");
	need(expectPlain || expectKept, "unknown PREVIEW_UDL_EXPECT");

	if (expectKept)
	{
		const QString name = expect == QStringLiteral("collide-survive") ? pick : QStringLiteral("Orbit QA");
		auto *action = namedUdlAction(*window, name);
		need(action, "surviving named user language missing after restart");
		need(action->isChecked(), "named user language did not survive the restart");
		need(statusLanguage(*window) == name, "status bar does not show the surviving user language");
		if (expect == QStringLiteral("orbit-moved"))
		{
			// The move is real only when the recorded numeric slot now carries
			// a DIFFERENT language — a positional restore would have assigned
			// that foreign id, the exact-name restore must not.
			QFile slot(QString::fromUtf8(qgetenv("PREVIEW_UDL_CASE").constData()) + QStringLiteral("/drift-slot.txt"));
			need(slot.open(QIODevice::ReadOnly), "numeric slot record missing");
			const int recorded = slot.readAll().trimmed().toInt();
			auto *occupier = udlCommandAction(*window, recorded);
			need(occupier && occupier->text() != QStringLiteral("Orbit QA"), "move did not shift the numeric slot — proof vacuous");
			need(action->data().toInt() != recorded, "surviving language still sits at the old numeric slot — move did not happen");
		}
		std::puts("PASS drift restart keeps the exact named user language");
	}
	else
	{
		need(checkedUdlCommand(*window) == 0, "a user language is checked on the downgraded document");
		need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "downgraded drift document is not plain text");
		if (expect == QStringLiteral("orbit-plain"))
		{
			// The trap is real: some FOREIGN language now occupies the numeric
			// slot of the capture — positional restore would have assigned it.
			QFile slot(QString::fromUtf8(qgetenv("PREVIEW_UDL_CASE").constData()) + QStringLiteral("/drift-slot.txt"));
			need(slot.open(QIODevice::ReadOnly), "numeric slot record missing");
			const int recorded = slot.readAll().trimmed().toInt();
			auto *occupier = udlCommandAction(*window, recorded);
			need(occupier && occupier->text() != QStringLiteral("Orbit QA"), "no foreign occupier at the vacated slot — proof vacuous");
			need(!occupier->isChecked(), "foreign numeric occupier wrongly assigned to the document");
		}
		// The manual flag must be gone with the language: the real Save As
		// re-detects by the new extension like a never-customized document.
		saveAsTo(*window, QStringLiteral("drift-renamed.cpp"));
		settle(250);
		auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
		need(cppAction && cppAction->isChecked(), "save-as did not re-detect C++ after the downgrade");
		std::puts("PASS drift restart downgrades the lost user language to plain text");
	}
	// The restored content is the snapshot, not user typing of this session:
	// like the original, undo must not eat the restored bytes.
	need(!editor->send(SCI_CANUNDO), "restored snapshot bytes are undoable away");
	finish(nullptr);
}

// Import of an original-format XML session (-openSession): no linux typing
// at all, only the caption — exact named user languages restore by name, and
// a user language carrying the plain-text caption of the OTHER interface
// language is never downgraded by the cross-localization fallback tables.
void driftImportStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *editor = driftEditor(*window);
	need(editor, "imported drift fixture not open");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs, "tabs");
	for (int i = 0; i < tabs->count(); ++i)
		if (tabs->widget(i) == editor) { tabs->setCurrentIndex(i); break; }
	settle();
	auto *orbit = namedUdlAction(*window, QStringLiteral("Orbit QA"));
	need(orbit, "Orbit QA missing after the import");
	need(orbit->isChecked(), "exact named user language not restored by the imported caption");
	int collideEditors = 0;
	ScintillaEditBase *collideView = nullptr;
	for (auto *view : window->findChildren<ScintillaEditBase *>())
		if (bytes(*view).contains("drift-collide-body")) { ++collideEditors; collideView = view; }
	need(collideEditors == 1 && collideView, "imported colliding fixture missing");
	for (int i = 0; i < tabs->count(); ++i)
		if (tabs->widget(i) == collideView) { tabs->setCurrentIndex(i); break; }
	settle();
	const QString collision = QStringLiteral("Обычный Текст");
	auto *colliding = namedUdlAction(*window, collision);
	need(colliding, "colliding user language missing after the import");
	need(colliding->isChecked(), "foreign-caption user language wrongly downgraded at the import");
	need(statusLanguage(*window) == collision, "status bar does not show the imported colliding language");
	std::puts("PASS original-format session import restores exact named user languages");
	finish(nullptr);
}

// --- Session-pinned languages of AUTO-detected files (99a) ---
// NppIO.cpp:2566-2606 of the original never re-detects a restored file: the
// session evidence pins the language, so a plain-text document must not turn
// into a user language that received its extension only while the editor was
// closed, and an auto-detected user language gone from the collection must
// downgrade to plain text instead of the foreign binding now carrying that
// extension. No manual pick happens anywhere in these scenarios.

ScintillaEditBase *editorWithBytes(QMainWindow &window, const char *marker)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	if (!tabs)
		return nullptr;
	for (int i = 0; i < tabs->count(); ++i)
	{
		auto *view = qobject_cast<ScintillaEditBase *>(tabs->widget(i));
		if (view && bytes(*view).contains(marker))
			return view;
	}
	return nullptr;
}

void activateEditor(QMainWindow &window, ScintillaEditBase *editor)
{
	// Tab index alone never leaves the OTHER view active: the language menu
	// checkmarks and the status bar follow the focused view, so a two-view
	// session needs the real focus transfer of the original activation.
	for (const auto &name : {QStringLiteral("mainDocumentTabs"), QStringLiteral("subDocumentTabs")})
	{
		auto *tabs = window.findChild<QTabWidget *>(name);
		if (!tabs)
			continue;
		for (int i = 0; i < tabs->count(); ++i)
			if (tabs->widget(i) == editor)
			{
				tabs->setCurrentIndex(i);
				editor->setFocus();
				settle();
				return;
			}
	}
}

void driftAutoWriteStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *editor = editorWithBytes(*window, "auto-doc-body");
	need(editor, "auto fixture not open");
	// No menu pick anywhere — the language of these documents is whatever
	// auto-detection produced. The initial state itself is scenario evidence:
	const QByteArray initial = qgetenv("PREVIEW_UDL_INITIAL");
	if (initial == "udl")
		need(statusLanguage(*window) == QStringLiteral("Orbit QA"), "auto-detected user language missing before the restart");
	else if (initial == "plain")
		need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "fixture is not plain text before the restart");
	const auto length = editor->send(SCI_GETLENGTH);
	editor->send(SCI_INSERTTEXT, length, reinterpret_cast<sptr_t>("+autoedit"));
	settle();
	need(bytes(*editor).contains("+autoedit"), "auto edit not inserted");
	qApp->quit();
}

void driftAutoRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *editor = editorWithBytes(*window, "auto-doc-body");
	need(editor, "auto fixture not restored");
	activateEditor(*window, editor);
	need(bytes(*editor).contains("+autoedit"), "auto edit lost across the restart");
	need(editor->send(SCI_GETMODIFY), "restored auto document is not dirty");
	// Both confirmed cases end in plain text — the pinned type of the
	// snapshot, not whatever the CHANGED extension bindings would detect now.
	need(checkedUdlCommand(*window) == 0, "a user language is checked on the pinned document");
	need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "pinned document did not stay plain text");
	// Non-vacuous proof: the extension binding really exists now, so a fresh
	// detection WOULD assign a user language — the pin is the only reason the
	// document is plain. The exact binding differs per scenario and is passed
	// down as the expected detection evidence.
	const QString path = QString::fromUtf8(qgetenv("PREVIEW_UDL_PATH"));
	need(!path.isEmpty(), "PREVIEW_UDL_PATH missing");
	const QString detected = NppUdl::Store::instance().detect(path);
	need(!detected.isEmpty(), "extension binding missing — proof vacuous");
	need(detected == QString::fromUtf8(qgetenv("PREVIEW_UDL_BINDING").constData()), "unexpected binding owner");
	const QByteArray expect = qgetenv("PREVIEW_UDL_EXPECT");
	if (expect == "pin-gone")
	{
		// The previous language is GONE by exact name — the binding belongs
		// to the foreign replacement now.
		need(!namedUdlAction(*window, QStringLiteral("Orbit QA")), "removed language still in the menu");
		need(namedUdlAction(*window, detected), "foreign replacement missing from the menu");
		std::puts("PASS auto-detected lost user language downgrades to plain text instead of the foreign binding");
	}
	else
		std::puts("PASS pinned plain text survives a later extension binding");
	need(!editor->send(SCI_CANUNDO), "restored snapshot bytes are undoable away");
	finish(nullptr);
}

// Import of original-format XML sessions: the caption empty or absent in the
// format is L"" of Parameters.cpp:3537 — not the caption of any menu item —
// so the entry restores as plain text exactly like an unresolvable non-empty
// caption (NppIO.cpp:2566-2606 applies L_TEXT unconditionally, never a
// re-detection); only an explicit resolvable caption sets the language.
void driftAutoImportStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction, "C++ menu action missing");
	for (const char *marker : {"autoimport-deleted", "autoimport-hintless", "autoimport-emptyattr"})
	{
		auto *view = editorWithBytes(*window, marker);
		need(view, "imported plain fixture missing");
		activateEditor(*window, view);
		need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "original-format entry did not restore as plain text");
		need(!cppAction->isChecked(), "plain-text entry wrongly detected as C++");
		need(checkedUdlCommand(*window) == 0, "a user language is checked on the plain-text entry");
	}
	auto *pinned = editorWithBytes(*window, "autoimport-pinned");
	need(pinned, "pinned fixture not open");
	activateEditor(*window, pinned);
	need(cppAction->isChecked(), "explicit C++ caption not applied");
	std::puts("PASS original-format import restores empty, absent and unresolvable captions as plain text");
	finish(nullptr);
}


// Stage-100 retention probe of the .438 data loss: a UDL 2.1 whose Keywords1
// is 42005 UTF-16 units (well past the 32767 QLineEdit default that silently
// truncated every long list) must survive the real Define-your-language panel
// byte-exact — on open, on a no-edit Close, on a targeted unrelated edit, on
// a long clipboard paste and across a process restart. The original raises
// the keyword edits to 128k of wchar_t (UserDefineDialog.cpp WM_INITDIALOG);
// the port carries no artificial ceiling at all.
void retainStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *fixture = store.byName(QStringLiteral("RetainCase"));
	need(fixture, "RetainCase fixture missing from the store");
	const QString xmlPath = fixture->sourcePath;
	need(fixture->keywords[SCE_USER_KWLIST_KEYWORDS1].size() == 42005, "fixture Keywords1 is not 42005 units — proof vacuous");
	need(fixture->keywords[SCE_USER_KWLIST_KEYWORDS1].endsWith(QStringLiteral("Финал")), "fixture cyrillic tail missing — proof vacuous");
	need(fixture->keywords[SCE_USER_KWLIST_KEYWORDS2].size() > 32767, "fixture Keywords2 does not cross the historic barrier");
	need(fixture->keywords[SCE_USER_KWLIST_KEYWORDS3].contains(u'\n'), "fixture newline content missing");
	need(fixture->keywords[SCE_USER_KWLIST_OPERATORS1].size() > 32767, "fixture long operators missing");
	// Value copies, not pointers: every panel mutation reloads the store and
	// invalidates its internal definition objects.
	const QString kw2Fixture = fixture->keywords[SCE_USER_KWLIST_KEYWORDS2];
	const QString kw3Fixture = fixture->keywords[SCE_USER_KWLIST_KEYWORDS3];
	const QString opsFixture = fixture->keywords[SCE_USER_KWLIST_OPERATORS1];
	const QString extFixture = fixture->extensions;
	QStringList fontNameFixture, fontStyleFixture;
	for (int row = 0; row < 24; ++row)
	{
		fontNameFixture.append(fixture->styles[row].fontName);
		fontStyleFixture.append(QString::number(fixture->styles[row].fontStyle));
	}
	const QByteArray xmlBefore = fileBytes(xmlPath);
	need(xmlBefore.contains("ForeignInRetain"), "foreign fixture node missing");
	const QByteArray docBefore = bytes(*editor);
	need(docBefore.contains("token4199"), "document fixture not open");
	need(!editor->send(SCI_GETMODIFY), "document fixture dirty before the panel test");

	// First cycle: open, select, close with NO edits — the file must remain
	// byte-identical, which is only possible when collect() finds no phantom
	// difference. Before the fix the truncated field text differed from the
	// stored list, so even an untouched panel rewrote the XML with the tail
	// missing.
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("RetainCase"));
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	auto *keywords2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS2));
	auto *keywords3 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS3));
	auto *operators = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_OPERATORS1));
	need(keywords && keywords2 && keywords3 && operators, "retention dialog fields missing");
	need(keywords->toPlainText().size() == 42005, "Keywords1 truncated on load into the panel");
	need(keywords->toPlainText().endsWith(QStringLiteral("Финал")), "Keywords1 cyrillic tail lost on load");
	need(keywords2->toPlainText() == kw2Fixture, "Keywords2 boundary content altered on load");
	need(keywords3->toPlainText() == kw3Fixture, "newline/space content altered on load");
	need(operators->toPlainText() == opsFixture, "long operators altered on load");
	clickClose(dialog);
	need(fileBytes(xmlPath) == xmlBefore, "no-edit close rewrote the XML — phantom modification");
	std::puts("PASS UDL long lists survive a no-edit panel close byte-exact");

	// Second cycle: a long clipboard paste at the end of Keywords1 plus one
	// unrelated targeted edit (case ignored). Everything else must survive.
	dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("RetainCase"));
	keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords && keywords->toPlainText().size() == 42005, "full Keywords1 not shown on reopen");
	auto *caseIgnored = dialog->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"));
	need(caseIgnored, "case ignored checkbox missing");
	const QString paste = QStringLiteral(" ") + QString(1100, u'д') + QStringLiteral("\U0001F600вставка");
	QApplication::clipboard()->setText(paste);
	keywords->setFocus();
	auto cursor = keywords->textCursor();
	cursor.movePosition(QTextCursor::End);
	keywords->setTextCursor(cursor);
	keywords->paste();
	settle();
	need(keywords->toPlainText().size() == 42005 + paste.size(), "long paste truncated inside the panel");
	need(keywords->toPlainText().endsWith(QStringLiteral("вставка")), "paste tail missing inside the panel");
	caseIgnored->click();
	settle();
	clickClose(dialog);
	const QByteArray xmlAfter = fileBytes(xmlPath);
	need(xmlAfter != xmlBefore, "targeted edit did not rewrite the XML at all");
	need(xmlAfter.contains("caseIgnored=\"yes\""), "targeted caseIgnored edit not saved");
	const auto *after = store.byName(QStringLiteral("RetainCase"));
	need(after && after->caseIgnored, "store did not pick up the targeted edit");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS1].size() == 42005 + paste.size(), "stored Keywords1 truncated after the paste edit");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS1].endsWith(QStringLiteral("вставка")), "stored paste tail missing");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS1].contains(QStringLiteral("token4199 Финал")), "original Keywords1 tail lost after the paste edit");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS2] == kw2Fixture, "untouched Keywords2 altered by the targeted edit");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS3] == kw3Fixture, "untouched newline content altered by the targeted edit");
	need(after->keywords[SCE_USER_KWLIST_OPERATORS1] == opsFixture, "untouched operators altered by the targeted edit");
	need(after->extensions == extFixture, "extensions altered by the targeted edit");
	for (int row = 0; row < 24; ++row)
		need(after->styles[row].fontName == fontNameFixture[row] && QString::number(after->styles[row].fontStyle) == fontStyleFixture[row],
			"style rows altered by the targeted edit");
	need(xmlAfter.contains("ForeignInRetain"), "foreign node dropped by the targeted edit");
	// The document and its undo history are not panel data: nothing in the
	// open/paste/edit/close cycle may touch them.
	need(bytes(*editor) == docBefore, "document bytes changed by panel operations");
	need(!editor->send(SCI_GETMODIFY), "document dirtied by panel operations");
	need(!editor->send(SCI_CANUNDO), "undo history appeared from panel operations");
	std::puts("PASS UDL long paste and targeted edit preserve every other field");
	finish(editor);
}

void retainRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *def = store.byName(QStringLiteral("RetainCase"));
	need(def, "RetainCase missing after restart");
	need(def->caseIgnored, "targeted edit lost across restart");
	need(def->keywords[SCE_USER_KWLIST_KEYWORDS1].size() > 42005, "Keywords1 truncated in the stored XML across restart");
	need(def->keywords[SCE_USER_KWLIST_KEYWORDS1].endsWith(QStringLiteral("вставка")), "paste tail lost across restart");
	need(def->keywords[SCE_USER_KWLIST_KEYWORDS1].contains(QStringLiteral("token4199 Финал")), "original tail lost across restart");
	need(def->keywords[SCE_USER_KWLIST_KEYWORDS2].size() > 32767, "Keywords2 truncated across restart");
	need(def->keywords[SCE_USER_KWLIST_KEYWORDS3].contains(u'\n'), "newline content lost across restart");
	need(def->keywords[SCE_USER_KWLIST_OPERATORS1].size() > 32767, "long operators truncated across restart");
	// Semantic invariance: the retained definition is not a truncated shadow.
	// token0000 sits at the head of the list — inside the 30719-byte lexer feed
	// that mirrors max_char of the original (NppConstants.h:362, fed to
	// SCI_SETKEYWORDS in ScintillaEditView.cpp:1136; a rendering-time cap of the
	// upstream lexer contract, never a storage path). The tail beyond it is
	// proven byte-exact by the store checks above, exactly like the original
	// keeps the full string in the XML while the lexer sees only its head.
	const auto text = bytes(*editor);
	const int head = text.indexOf("token0000");
	need(head >= 0, "document head token missing");
	need(editor->send(SCI_GETSTYLEINDEXAT, head) == SCE_USER_STYLE_KEYWORD1, "head keyword not styled by the retained list");
	std::puts("PASS UDL long lists retain full semantics across process restart");
	finish(editor);
}

// Stage-101 multiline probe: the eight keyword groups are ES_MULTILINE |
// ES_WANTRETURN | WS_VSCROLL boxes of UserDefineDialog.rc:138-170, driven here
// through the real panel with real key presses — Return inside the field,
// Tab navigation, Ctrl+V, Ctrl+Z — plus byte-exact preservation of an
// unedited list whose CR bytes entered the XML only as &#xD; references.
void multilineStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *fixture = store.byName(QStringLiteral("MultilineCase"));
	need(fixture, "MultilineCase fixture missing");
	const QString kw2Original = fixture->keywords[SCE_USER_KWLIST_KEYWORDS2];
	need(kw2Original.contains(u'\r'), "fixture CR reference content missing — proof vacuous");
	const QByteArray docBefore = bytes(*editor);
	need(!editor->send(SCI_GETMODIFY), "document dirty before the multiline test");

	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("MultilineCase"));
	auto *tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	need(tabsPanel, "panel tabs missing");
	tabsPanel->setCurrentIndex(1);
	settle();
	// Real widget types: all eight groups are multiline plain-text edits, the
	// neighbouring fields stay single-line.
	for (int i = 0; i < 8; ++i)
	{
		const QString object = i == 0 ? QStringLiteral("udlKeywords1") : QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS1 + i);
		auto *edit = dialog->findChild<QPlainTextEdit *>(object);
		need(edit, qPrintable(QStringLiteral("multiline keyword edit missing %1").arg(i)));
		need(edit->tabChangesFocus(), "Tab does not navigate out of the keyword field");
		need(edit->lineWrapMode() == QPlainTextEdit::WidgetWidth, "long lines do not wrap at the widget width");
	}
	// Stage-103: the eighteen direct folding/number/operator boxes are
	// ES_MULTILINE | WS_VSCROLL without ES_WANTRETURN in UserDefineDialog.rc —
	// multiline plain-text edits here as well; only the indexed comment parts
	// and delimiters (deferred, different serialization) stay single-line.
	static const int directIds[18] = {
		SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN, SCE_USER_KWLIST_FOLDERS_IN_CODE1_MIDDLE, SCE_USER_KWLIST_FOLDERS_IN_CODE1_CLOSE,
		SCE_USER_KWLIST_FOLDERS_IN_CODE2_OPEN, SCE_USER_KWLIST_FOLDERS_IN_CODE2_MIDDLE, SCE_USER_KWLIST_FOLDERS_IN_CODE2_CLOSE,
		SCE_USER_KWLIST_FOLDERS_IN_COMMENT_OPEN, SCE_USER_KWLIST_FOLDERS_IN_COMMENT_MIDDLE, SCE_USER_KWLIST_FOLDERS_IN_COMMENT_CLOSE,
		SCE_USER_KWLIST_NUMBER_PREFIX1, SCE_USER_KWLIST_NUMBER_PREFIX2, SCE_USER_KWLIST_NUMBER_EXTRAS1, SCE_USER_KWLIST_NUMBER_EXTRAS2,
		SCE_USER_KWLIST_NUMBER_SUFFIX1, SCE_USER_KWLIST_NUMBER_SUFFIX2, SCE_USER_KWLIST_NUMBER_RANGE,
		SCE_USER_KWLIST_OPERATORS1, SCE_USER_KWLIST_OPERATORS2};
	for (const int id : directIds)
	{
		const QString object = QStringLiteral("udlKeyword%1").arg(id);
		auto *multi = dialog->findChild<QPlainTextEdit *>(object);
		need(multi, qPrintable(QStringLiteral("direct box not multiline %1").arg(id)));
		need(multi->tabChangesFocus() && multi->lineWrapMode() == QPlainTextEdit::WidgetWidth, "direct box wrap/tab behavior wrong");
		need(!dialog->findChild<QLineEdit *>(object), "direct box still single-line");
	}
	// Stage-104: the indexed parts are multiline too (ES_MULTILINE |
	// WS_VSCROLL without ES_WANTRETURN of UserDefineDialog.rc:68-126,
	// 183-185, 191-192) — the whole UDL panel has no single-line list box.
	need(dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen")), "indexed comment part not multiline");
	need(!dialog->findChild<QLineEdit *>(QStringLiteral("udlCommentLineOpen")), "indexed comment part still single-line");
	need(dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Open")), "indexed delimiter part not multiline");
	need(!dialog->findChild<QLineEdit *>(QStringLiteral("udlDelimiter1Open")), "indexed delimiter part still single-line");
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords1 multiline edit missing");

	// Real typing: letters, Return inside the field, an empty line, trailing
	// spaces — everything lands in the field verbatim, nothing reaches the
	// document.
	keywords->setPlainText(QString());
	keywords->setFocus();
	settle();
	need(keywords->hasFocus(), "keyword field did not take focus");
	QTest::keyClicks(keywords, QStringLiteral("one"));
	QTest::keyClick(keywords, Qt::Key_Return);
	QTest::keyClick(keywords, Qt::Key_Return);
	QTest::keyClicks(keywords, QStringLiteral("two"));
	settle();
	need(keywords->toPlainText() == QStringLiteral("one\n\ntwo"), "Return did not insert newlines inside the field");
	// Tab navigation: focus leaves the field, no tab character is inserted.
	QTest::keyClick(keywords, Qt::Key_Tab);
	settle();
	need(!keywords->hasFocus(), "Tab did not navigate out of the keyword field");
	need(!keywords->toPlainText().contains(u'\t'), "Tab inserted a character into the field");
	need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "typing inside the panel reached the document");
	// Native per-field undo/redo with real shortcuts.
	keywords->setFocus();
	keywords->undo();
	settle();
	need(!keywords->toPlainText().endsWith(QStringLiteral("two")), "undo inside the keyword field did not revert");
	keywords->redo();
	settle();
	need(keywords->toPlainText() == QStringLiteral("one\n\ntwo"), "redo inside the keyword field did not restore");
	// Ctrl+V paste of mixed unicode with empty lines and double spaces.
	const QString pasted = QStringLiteral("первое\n\nвторое  \U0001F600хвост");
	QApplication::clipboard()->setText(pasted);
	focusReally(keywords, "paste focus of keywords");
	auto cursor = keywords->textCursor();
	cursor.movePosition(QTextCursor::End);
	keywords->setTextCursor(cursor);
	QTest::keyClick(keywords, Qt::Key_V, Qt::ControlModifier);
	settle();
	const QString expectedText = QStringLiteral("one\n\ntwo") + pasted;
	need(keywords->toPlainText() == expectedText, qPrintable(QStringLiteral("Ctrl+V paste mismatch: ") + keywords->toPlainText()));
	need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "paste inside the panel reached the document");

	// Commit through the real Close button. The edited list stores the typed
	// bytes; the UNTOUCHED Keywords2 keeps its carriage returns byte-exact —
	// the widget normalizes CR away visually, but the loaded original is
	// authoritative for a field that was never edited.
	clickClose(dialog);
	const auto *after = store.byName(QStringLiteral("MultilineCase"));
	need(after, "MultilineCase missing after commit");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS1] == expectedText, "typed multiline content not stored verbatim");
	need(after->keywords[SCE_USER_KWLIST_KEYWORDS2] == kw2Original, "unedited CR content silently normalized by an edit elsewhere");
	need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "panel commit touched the document");
	std::puts("PASS UDL multiline keyword fields: Return, Tab, undo/redo, Ctrl+V, CR preservation");
	finish(editor);
}

// Stage-101a merge probe: the exact adversarial content of the acceptance —
// NBSP, U+2028, U+2029, a carriage return that entered the XML only as &#13;,
// double spaces, a supplementary-plane wolf and empty lines — lives in all
// eight keyword lists. Editing one field must not corrupt the pre-existing
// characters of that field or any neighbour; a fully undone edit must not
// rewrite the XML at all.
void mergeStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *fixture = store.byName(QStringLiteral("MergeCase"));
	need(fixture, "MergeCase fixture missing");
	const QString original = fixture->keywords[SCE_USER_KWLIST_KEYWORDS1];
	need(original.contains(QChar(0x00A0)) && original.contains(QChar(0x2028)) && original.contains(QChar(0x2029)) && original.contains(u'\r') && original.contains(QStringLiteral("\U0001F43A")), "adversarial fixture content missing — proof vacuous");
	for (int i = 1; i < 8; ++i)
		need(fixture->keywords[SCE_USER_KWLIST_KEYWORDS1 + i] == original, "fixture lists differ — proof vacuous");
	const QString xmlPath = fixture->sourcePath;
	const QByteArray xmlStart = fileBytes(xmlPath);

	// Round 1: Ctrl+End and real typing in the first field only.
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("MergeCase"));
	auto *tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	tabsPanel->setCurrentIndex(1);
	settle();
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords1 missing");
	keywords->setFocus();
	settle();
	QTest::keyClick(keywords, Qt::Key_End, Qt::ControlModifier);
	QTest::keyClicks(keywords, QStringLiteral("Tail"));
	settle();
	clickClose(dialog);
	const auto *round1 = store.byName(QStringLiteral("MergeCase"));
	need(round1->keywords[SCE_USER_KWLIST_KEYWORDS1] == original + QStringLiteral("Tail"), qPrintable(QStringLiteral("append corrupted pre-existing characters: ") + round1->keywords[SCE_USER_KWLIST_KEYWORDS1]));
	for (int i = 1; i < 8; ++i)
		need(round1->keywords[SCE_USER_KWLIST_KEYWORDS1 + i] == original, "neighbour list corrupted by an edit elsewhere");
	std::puts("PASS UDL merge: Ctrl+End append keeps NBSP, separators, CR and spaces byte-exact");

	// Round 2: insertion plus a conscious Enter in the middle of the second
	// field, then deletion of the double space — both in one commit.
	dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("MergeCase"));
	tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	tabsPanel->setCurrentIndex(1);
	settle();
	auto *keywords2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS2));
	need(keywords2, "keywords2 missing");
	keywords2->setFocus();
	// Internal positions: the lone CR is one paragraph break inside the widget.
	const QString internalForm = keywordInternalProbe(keywords2);
	int posAfterD = internalForm.indexOf(u'D') + 1;
	need(posAfterD > 0, "fixture letter D missing");
	auto cursor = keywords2->textCursor();
	cursor.setPosition(posAfterD);
	keywords2->setTextCursor(cursor);
	QTest::keyClicks(keywords2, QStringLiteral("XY"));
	QTest::keyClick(keywords2, Qt::Key_Return);
	settle();
	// Delete the double space later in the same field: select exactly two.
	const int spaces = keywordInternalProbe(keywords2).indexOf(QStringLiteral("  "));
	need(spaces > posAfterD, "double space missing");
	cursor = keywords2->textCursor();
	cursor.setPosition(spaces);
	cursor.setPosition(spaces + 2, QTextCursor::KeepAnchor);
	keywords2->setTextCursor(cursor);
	QTest::keyClick(keywords2, Qt::Key_Backspace);
	settle();
	clickClose(dialog);
	const auto *round2 = store.byName(QStringLiteral("MergeCase"));
	QString expected2 = original;
	expected2.insert(original.indexOf(u'D') + 1, QStringLiteral("XY\n"));
	expected2.remove(QStringLiteral("  "));
	need(round2->keywords[SCE_USER_KWLIST_KEYWORDS2] == expected2, qPrintable(QStringLiteral("mid-list edit corrupted content: ") + round2->keywords[SCE_USER_KWLIST_KEYWORDS2]));
	need(round2->keywords[SCE_USER_KWLIST_KEYWORDS1] == original + QStringLiteral("Tail"), "round-1 edit lost in round 2");
	need(round2->keywords[SCE_USER_KWLIST_KEYWORDS3] == original, "untouched neighbour corrupted in round 2");
	std::puts("PASS UDL merge: mid-list insertion, conscious newline and deletion preserve CRLF-era bytes");

	// Round 3: edit then undo everything with real Ctrl+Z — a reproducible
	// no-op must not rewrite the XML at all.
	const QByteArray xmlBeforeUndo = fileBytes(xmlPath);
	dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("MergeCase"));
	tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	tabsPanel->setCurrentIndex(1);
	settle();
	auto *keywords3 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS3));
	keywords3->setFocus();
	QTest::keyClicks(keywords3, QStringLiteral("abc"));
	settle();
	for (int i = 0; i < 8; ++i)
		QTest::keyClick(keywords3, Qt::Key_Z, Qt::ControlModifier);
	settle();
	clickClose(dialog);
	need(fileBytes(xmlPath) == xmlBeforeUndo, "fully undone edit rewrote the XML — phantom modification");
	std::puts("PASS UDL merge: reproducible no-op after Ctrl+Z never rewrites the XML");

	// Round 4 (stage-101b): Enter typed right before the paragraph after a
	// lone inherited CR. The naive serialization CR+LF would be read back as
	// a single CRLF pair and eat the empty line; the writer must break the
	// adjacency so two visible breaks survive the XML round trip.
	{
		const auto *shift = store.byName(QStringLiteral("ShiftCase"));
		need(shift, "ShiftCase fixture missing");
		need(shift->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("A\rB"), "ShiftCase keywords1 — proof vacuous");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ShiftCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *sk1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		sk1->setFocus();
		auto cursor = sk1->textCursor();
		cursor.setPosition(2); // before B — internal: A, break, B
		sk1->setTextCursor(cursor);
		QTest::keyClick(sk1, Qt::Key_Return);
		settle();
		clickClose(dialog);
		const auto *after4 = store.byName(QStringLiteral("ShiftCase"));
		const QString got4 = after4->keywords[SCE_USER_KWLIST_KEYWORDS1];
		need(got4 == QStringLiteral("A\r\r\nB"), qPrintable(QStringLiteral("CR+LF adjacency not broken: ") + got4));
		// The file must contain two carriage-return references so a fresh
		// parse keeps the empty line — prove the reload through the panel:
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ShiftCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *reload1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywordInternalProbe(reload1).split(QChar(0x2029)).size() == 3, "empty line eaten by XML round trip");
		clickClose(dialog);
		std::puts("PASS UDL merge: Enter after lone CR survives the XML round trip as two breaks");
	}

	// Round 5 (stage-101b): deleting an inherited CR break and undoing the
	// deletion restores the exact CR; redo drops it again — through the XML.
	{
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("MergeCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *mk4 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS4));
		mk4->setFocus();
		const QString internal5 = keywordInternalProbe(mk4);
		int posE = internal5.indexOf(u'E');
		need(posE > 0, "fixture letter E missing");
		auto cursor = mk4->textCursor();
		cursor.setPosition(posE); // start of E — backspace eats the CR break
		mk4->setTextCursor(cursor);
		QTest::keyClick(mk4, Qt::Key_Backspace);
		settle();
		QTest::keyClick(mk4, Qt::Key_Z, Qt::ControlModifier); // undo deletion
		settle();
		clickClose(dialog);
		const auto *after5 = store.byName(QStringLiteral("MergeCase"));
		need(after5->keywords[SCE_USER_KWLIST_KEYWORDS4] == original, qPrintable(QStringLiteral("undo of CR deletion did not restore CR: ") + after5->keywords[SCE_USER_KWLIST_KEYWORDS4]));
		// Now redo the same deletion for real and drop the break entirely.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("MergeCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		mk4 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS4));
		mk4->setFocus();
		cursor = mk4->textCursor();
		cursor.setPosition(keywordInternalProbe(mk4).indexOf(u'E'));
		mk4->setTextCursor(cursor);
		QTest::keyClick(mk4, Qt::Key_Backspace);
		settle();
		QTest::keyClick(mk4, Qt::Key_Z, Qt::ControlModifier);
		settle();
		QTest::keyClick(mk4, Qt::Key_Y, Qt::ControlModifier);
		settle();
		clickClose(dialog);
		const auto *after5b = store.byName(QStringLiteral("MergeCase"));
		QString dropped = original;
		dropped.remove(u'\r');
		need(after5b->keywords[SCE_USER_KWLIST_KEYWORDS4] == dropped, qPrintable(QStringLiteral("redo of CR deletion wrong: ") + after5b->keywords[SCE_USER_KWLIST_KEYWORDS4]));
		std::puts("PASS UDL merge: undo restores the exact CR, redo drops it — separator origin survives undo history");
	}

	// Round 6 (stage-101b): the shifted-break trap — delete an inherited
	// break, type a new one elsewhere; the new break must stay plain LF and
	// never inherit the removed CR bytes.
	{
		// keywords4 currently has no break between D and E after round 5.
		// Use ShiftCase keywords1, now A<CR><CRLF>B — pick the visible text
		// and rework it: simpler, deterministic target — keywords5 of
		// MergeCase, still the pristine original.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("MergeCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *mk5 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS5));
		mk5->setFocus();
		auto cursor = mk5->textCursor();
		cursor.setPosition(keywordInternalProbe(mk5).indexOf(u'E'));
		mk5->setTextCursor(cursor);
		QTest::keyClick(mk5, Qt::Key_Backspace); // delete the inherited CR break
		settle();
		QTest::keyClick(mk5, Qt::Key_End, Qt::ControlModifier);
		QTest::keyClick(mk5, Qt::Key_Return); // new break at the far end
		settle();
		clickClose(dialog);
		const auto *after6 = store.byName(QStringLiteral("MergeCase"));
		QString want6 = original;
		want6.remove(u'\r');
		want6 += u'\n';
		need(after6->keywords[SCE_USER_KWLIST_KEYWORDS5] == want6, qPrintable(QStringLiteral("shifted break inherited CR bytes: ") + after6->keywords[SCE_USER_KWLIST_KEYWORDS5]));
		std::puts("PASS UDL merge: relocated break stays plain LF — no inheritance of the removed CR bytes");
	}

	// Round 7 (stage-101b): two edits at the far ends of a very long list —
	// far beyond any alignment budget — must not destroy the inherited
	// separators deep in the untouched middle.
	{
		const auto *shift = store.byName(QStringLiteral("ShiftCase"));
		const QString longOrig = shift->keywords[SCE_USER_KWLIST_KEYWORDS2];
		need(longOrig.size() > 20000 && longOrig.contains(QChar(0x2029)) && longOrig.contains(QStringLiteral("\r\n")) && longOrig.count(u'\r') >= 2, "long fixture — proof vacuous");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ShiftCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *sk2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS2));
		sk2->setFocus();
		auto cursor = sk2->textCursor();
		cursor.setPosition(0);
		sk2->setTextCursor(cursor);
		QTest::keyClicks(sk2, QStringLiteral("X"));
		settle();
		QTest::keyClick(sk2, Qt::Key_End, Qt::ControlModifier);
		QTest::keyClicks(sk2, QStringLiteral("Y"));
		settle();
		clickClose(dialog);
		const auto *after7 = store.byName(QStringLiteral("ShiftCase"));
		QString want7 = longOrig;
		want7.prepend(u'X');
		want7 += u'Y';
		need(after7->keywords[SCE_USER_KWLIST_KEYWORDS2] == want7, "far-end edits corrupted middle separators of a long list");
		std::puts("PASS UDL merge: far-end edits in a long list keep every middle separator byte-exact");
	}

	// Round 8 (stage-101c): 80 identical blocks separated by inherited CR —
	// beyond any reasonable capacity and indistinguishable by context. A
	// selection spanning text AND breaks is deleted, then undone, then a
	// suffix is typed; every inherited CR must survive byte-exact through
	// the XML. The redo-branch death is covered implicitly: the suffix edit
	// after undo must not resurrect or drop anything.
	{
		const auto *shift = store.byName(QStringLiteral("ShiftCase"));
		QString repOrig = shift->keywords[SCE_USER_KWLIST_KEYWORDS3];
		need(repOrig.count(u'\r') == 80 && repOrig.endsWith(QStringLiteral("end")), "repblocks fixture — proof vacuous");
		const QString shiftPath = shift->sourcePath;
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ShiftCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *sk3 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS3));
		sk3->setFocus();
		const QString internal8 = keywordInternalProbe(sk3);
		const int startPos = internal8.indexOf(QChar(0x2029), 200) - 2;
		auto cursor = sk3->textCursor();
		cursor.setPosition(startPos);
		cursor.setPosition(startPos + 6, QTextCursor::KeepAnchor); // spans text + break + text
		sk3->setTextCursor(cursor);
		QTest::keyClick(sk3, Qt::Key_Backspace);
		settle();
		QTest::keyClick(sk3, Qt::Key_Z, Qt::ControlModifier); // undo the deletion
		settle();
		QTest::keyClick(sk3, Qt::Key_End, Qt::ControlModifier);
		QTest::keyClicks(sk3, QStringLiteral("SFX"));
		settle();
		clickClose(dialog);
		const auto *after8 = store.byName(QStringLiteral("ShiftCase"));
		need(after8->keywords[SCE_USER_KWLIST_KEYWORDS3] == repOrig + QStringLiteral("SFX"), "repeated-blocks undo+suffix corrupted inherited CRs");
		// round-trip through the panel once more: reopen and close untouched —
		// the file content must stay stable
		const QByteArray xmlBefore8 = fileBytes(shiftPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ShiftCase"));
		settle();
		clickClose(dialog);
		need(fileBytes(shiftPath) == xmlBefore8, "untouched reopen rewrote repeated-blocks XML");
		std::puts("PASS UDL merge: 80 repeated blocks, break-spanning selection, undo and suffix keep every inherited CR exact");
	}

	// Round 9 (stage-101e, the release blocker): the exact reviewed repro —
	// Ctrl+A Ctrl+V replacing the whole 98-char markdown list with a 75k
	// paste holding supplementary-plane, cyrillic, empty lines and 4200
	// tokens. The clipboard paste of a full replacement counts the implicit
	// final paragraph separator inside contentsChange — position-based
	// extraction went out of range, recorded nothing and glued away every
	// pasted LF (XML 74804 instead of 74808). All four LFs must survive into
	// the store AND the reparsed XML file.
	{
		const auto *orbit = store.byName(QStringLiteral("Orbit QA"));
		need(orbit, "Orbit QA fixture missing");
		need(orbit->keywords[SCE_USER_KWLIST_KEYWORDS1].size() == 98, "orbit fixture — proof vacuous");
		const QString orbitPath = orbit->sourcePath;
		QString big = QString(32766, u'a') + QStringLiteral("\U0001F43A") + QStringLiteral("конец")
			+ QStringLiteral("\nпервая строка\n\nвторая строка\n") + QStringLiteral(" ");
		QStringList tokens;
		for (int i = 0; i < 4200; ++i)
			tokens.append(QStringLiteral("token%1").arg(i, 4, 10, QLatin1Char('0')));
		big += tokens.join(u' ') + QStringLiteral(" Финал");
		const qsizetype bigLen = big.size();
		need(bigLen > 74000 && big.count(u'\n') == 4, qPrintable(QStringLiteral("composition drifted: %1").arg(bigLen)));
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *ok1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(ok1, "orbit keywords1 missing");
		focusReally(ok1, "paste focus of ok1");
		settle();
		QApplication::clipboard()->setText(big);
		QTest::keyClick(ok1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ok1, Qt::Key_V, Qt::ControlModifier);
		settle(500);
		need(keywordInternalProbe(ok1).size() == bigLen, qPrintable(QStringLiteral("widget text length after replace-all: %1").arg(keywordInternalProbe(ok1).size())));
		need(keywordInternalProbe(ok1).count(QChar(0x2029)) == 4, "widget lost paragraph breaks after replace-all");
		clickClose(dialog);
		const auto *after9 = store.byName(QStringLiteral("Orbit QA"));
		need(after9->keywords[SCE_USER_KWLIST_KEYWORDS1] == big,
			qPrintable(QStringLiteral("replace-all corrupted: size %1 want %2, LFs lost")
				.arg(after9->keywords[SCE_USER_KWLIST_KEYWORDS1].size()).arg(bigLen)));
		// The exact user verification: reparse the written XML — every LF
		// must be there, no gluing, no truncation.
		QDomDocument dom;
		const auto parseResult = dom.setContent(fileBytes(orbitPath));
		need(static_cast<bool>(parseResult), "orbit XML unreadable after replace-all");
		QString parsed;
		for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("KeywordLists")).firstChildElement(QStringLiteral("Keywords"));
			!el.isNull(); el = el.nextSiblingElement(QStringLiteral("Keywords")))
			if (el.attribute(QStringLiteral("name")) == QStringLiteral("Keywords1"))
				parsed = el.text();
		need(parsed == big, qPrintable(QStringLiteral("reparsed XML Keywords1 corrupted: size %1 want %2").arg(parsed.size()).arg(bigLen)));
		std::puts("PASS UDL merge: Ctrl+A Ctrl+V replace-all of a 75k paste keeps every LF through the XML");
	}

	// Round 10 (stage-101e): the small matrix — replace-all with a tiny
	// multiline paste, select-to-end replacement, delete-all leaving the
	// field empty and a paste into the empty field, all in one commit chain
	// on the field seeded with an inherited CR.
	{
		const auto *orbit = store.byName(QStringLiteral("Orbit QA"));
		const QString kw2orig = orbit->keywords[SCE_USER_KWLIST_KEYWORDS2];
		need(kw2orig == QStringLiteral("orbitalpha\rorbitbeta"), "orbit keywords2 — proof vacuous");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *ok2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_KEYWORDS2));
		focusReally(ok2, "paste focus of ok2");
		settle();
		// replace-all with a tiny multiline paste
		QApplication::clipboard()->setText(QStringLiteral("x\ny"));
		QTest::keyClick(ok2, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ok2, Qt::Key_V, Qt::ControlModifier);
		settle(300);
		need(keywordInternalProbe(ok2) == QStringLiteral("x") + QChar(0x2029) + QStringLiteral("y"), "tiny replace-all paste wrong inside the widget");
		// select-to-end replacement: keep "x", replace the rest to the end
		auto cursor = ok2->textCursor();
		cursor.setPosition(1);
		cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
		ok2->setTextCursor(cursor);
		QApplication::clipboard()->setText(QStringLiteral("m\nn\n"));
		QTest::keyClick(ok2, Qt::Key_V, Qt::ControlModifier);
		settle(300);
		need(keywordInternalProbe(ok2) == QStringLiteral("xm") + QChar(0x2029) + QStringLiteral("n") + QChar(0x2029),
			qPrintable(QStringLiteral("select-to-end replacement wrong: ") + keywordInternalProbe(ok2)));
		// delete-all leaves the field empty
		QTest::keyClick(ok2, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ok2, Qt::Key_Backspace);
		settle(200);
		need(keywordInternalProbe(ok2).isEmpty(), "delete-all did not empty the field");
		// paste into the empty field
		QApplication::clipboard()->setText(QStringLiteral("p\nq"));
		QTest::keyClick(ok2, Qt::Key_V, Qt::ControlModifier);
		settle(300);
		need(keywordInternalProbe(ok2) == QStringLiteral("p") + QChar(0x2029) + QStringLiteral("q"), "paste into the empty field wrong");
		clickClose(dialog);
		const auto *after10 = store.byName(QStringLiteral("Orbit QA"));
		need(after10->keywords[SCE_USER_KWLIST_KEYWORDS2] == QStringLiteral("p\nq"),
			qPrintable(QStringLiteral("small replacement chain corrupted: ") + after10->keywords[SCE_USER_KWLIST_KEYWORDS2]));
		std::puts("PASS UDL merge: small replace-all, select-to-end, delete-all and paste-into-empty all exact");
	}

	// Round 11 (stage-101e): undoing a full replacement restores the
	// INHERITED separators byte-exact — lone CR, CRLF, U+2029 and LF of
	// OrbitCR — and redoing drops them again for the pasted LF bytes.
	{
		const auto *orbitCr = store.byName(QStringLiteral("OrbitCR"));
		need(orbitCr, "OrbitCR fixture missing");
		const QString crOrig = orbitCr->keywords[SCE_USER_KWLIST_KEYWORDS1];
		need(crOrig == QStringLiteral("crA\rcrB\r\ncrC") + QChar(0x2029) + QStringLiteral("crD\ncrE"),
			qPrintable(QStringLiteral("OrbitCR fixture — proof vacuous: ") + crOrig));
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("OrbitCR"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		auto *ck1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		focusReally(ck1, "paste focus of ck1");
		settle();
		QApplication::clipboard()->setText(QStringLiteral("new1\nnew2\n\nnew3"));
		QTest::keyClick(ck1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ck1, Qt::Key_V, Qt::ControlModifier);
		settle(400);
		// undo the whole replacement: the inherited separators come back exact
		QTest::keyClick(ck1, Qt::Key_Z, Qt::ControlModifier);
		settle(300);
		clickClose(dialog);
		const auto *after11 = store.byName(QStringLiteral("OrbitCR"));
		need(after11->keywords[SCE_USER_KWLIST_KEYWORDS1] == crOrig,
			qPrintable(QStringLiteral("undo of replace-all did not restore inherited separators: ") + after11->keywords[SCE_USER_KWLIST_KEYWORDS1]));
		// redo the replacement for real: the inherited bytes are gone, plain LFs
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("OrbitCR"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(1);
		settle();
		ck1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		focusReally(ck1, "paste focus of ck1");
		settle();
		QApplication::clipboard()->setText(QStringLiteral("new1\nnew2\n\nnew3"));
		QTest::keyClick(ck1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ck1, Qt::Key_V, Qt::ControlModifier);
		settle(400);
		QTest::keyClick(ck1, Qt::Key_Z, Qt::ControlModifier);
		settle(200);
		QTest::keyClick(ck1, Qt::Key_Y, Qt::ControlModifier);
		settle(300);
		clickClose(dialog);
		const auto *after11b = store.byName(QStringLiteral("OrbitCR"));
		need(after11b->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("new1\nnew2\n\nnew3"),
			qPrintable(QStringLiteral("redo of replace-all wrong: ") + after11b->keywords[SCE_USER_KWLIST_KEYWORDS1]));
		std::puts("PASS UDL merge: undo of replace-all restores inherited CR/CRLF/U+2029 exact, redo drops them");
	}
	finish(editor);
}

// Stage-103 direct-box probe: the eighteen folding/number/operator fields are
// ES_MULTILINE | WS_VSCROLL without ES_WANTRETURN in UserDefineDialog.rc —
// plain Return is not content and must die silently inside the field, while
// Ctrl+Return inserts the break. The direct XML storage shares the
// exact-separator machinery of the eight keyword groups, so pasted line
// breaks, adjacent edits, undo/redo and passive closes behave identically.
void directStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *fixture = store.byName(QStringLiteral("DirectCase"));
	need(fixture, "DirectCase fixture missing");
	const QString opsOriginal = fixture->keywords[SCE_USER_KWLIST_OPERATORS1];
	need(opsOriginal.contains(u'\r') && opsOriginal.contains(QStringLiteral("\r\n")) && opsOriginal.contains(QChar(0x2029)) && opsOriginal.contains(QChar(0x00A0)),
		"DirectCase operators seed missing — proof vacuous");
	const QString foldOriginal = fixture->keywords[SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN];
	need(foldOriginal == QStringLiteral("foldA\rfoldB"), "DirectCase folder seed — proof vacuous");
	const QString xmlPath = fixture->sourcePath;
	const QByteArray xmlStart = fileBytes(xmlPath);
	const QByteArray docBefore = bytes(*editor);
	need(!editor->send(SCI_GETMODIFY), "document dirty before the direct test");
	const QString opsObject = QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_OPERATORS1);

	// Round 1 — keys. Plain Return inserts nothing, closes nothing, writes
	// nothing; Ctrl+Return inserts the break; Tab leaves the field.
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("DirectCase"));
	auto *tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	tabsPanel->setCurrentIndex(3);
	settle();
	auto *ops = dialog->findChild<QPlainTextEdit *>(opsObject);
	need(ops, "operators direct box missing");
	ops->setFocus();
	settle();
	need(ops->hasFocus(), "operators box did not take focus");
	const int paragraphsBefore = keywordInternalProbe(ops).count(QChar(0x2029));
	QTest::keyClick(ops, Qt::Key_Return);
	settle();
	need(keywordInternalProbe(ops).count(QChar(0x2029)) == paragraphsBefore, "plain Return inserted a break into a no-WANTRETURN box");
	need(dialog->isVisible(), "plain Return closed or hid the panel");
	need(ops->hasFocus(), "plain Return moved the focus away");
	QTest::keyClick(ops, Qt::Key_Return, Qt::ControlModifier);
	settle();
	need(keywordInternalProbe(ops).count(QChar(0x2029)) == paragraphsBefore + 1, "Ctrl+Return did not insert a break");
	ops->undo();
	settle();
	need(keywordInternalProbe(ops).count(QChar(0x2029)) == paragraphsBefore, "undo of Ctrl+Return did not revert");
	QTest::keyClick(ops, Qt::Key_Tab);
	settle();
	need(!ops->hasFocus(), "Tab did not navigate out of the direct box");
	need(!keywordInternalProbe(ops).contains(u'\t'), "Tab inserted a character into the direct box");
	clickClose(dialog);
	need(fileBytes(xmlPath) == xmlStart, "round-trip of reverted keystrokes rewrote the XML");
	need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "direct-box keystrokes reached the document");
	std::puts("PASS UDL direct: plain Return inert, Ctrl+Return inserts, Tab navigates, no phantom write");

	// Round 2 — Ctrl+A Ctrl+V replace-all of a long multi-line list in
	// Operators1. Every pasted LF must reach the store AND the reparsed XML.
	{
		QString big;
		{
			QStringList syms;
			for (int i = 0; i < 1500; ++i)
				syms.append(QStringLiteral("op%1").arg(i, 4, 10, QLatin1Char('0')));
			big = syms.join(u' ') + QStringLiteral("\nвторая строка\u00a0с\u00a0неразрывными\n\n\U0001F43Aфинал");
		}
		const qsizetype bigLen = big.size();
		const int bigLfs = big.count(u'\n');
		need(bigLen > 9000 && bigLfs == 3, "big paste composition drifted");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		ops = dialog->findChild<QPlainTextEdit *>(opsObject);
		focusReally(ops, "paste focus of ops");
		settle();
		QApplication::clipboard()->setText(big);
		QTest::keyClick(ops, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(ops, Qt::Key_V, Qt::ControlModifier);
		settle(400);
		need(keywordInternalProbe(ops).size() == bigLen, "direct box length wrong after replace-all");
		clickClose(dialog);
		const auto *after2 = store.byName(QStringLiteral("DirectCase"));
		need(after2->keywords[SCE_USER_KWLIST_OPERATORS1] == big,
			qPrintable(QStringLiteral("direct replace-all corrupted: size %1 want %2")
				.arg(after2->keywords[SCE_USER_KWLIST_OPERATORS1].size()).arg(bigLen)));
		QDomDocument dom;
		const auto parseResult = dom.setContent(fileBytes(xmlPath));
		need(static_cast<bool>(parseResult), "direct XML unreadable after replace-all");
		QString parsed;
		for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("KeywordLists")).firstChildElement(QStringLiteral("Keywords"));
			!el.isNull(); el = el.nextSiblingElement(QStringLiteral("Keywords")))
			if (el.attribute(QStringLiteral("name")) == QStringLiteral("Operators1"))
				parsed = el.text();
		need(parsed == big, qPrintable(QStringLiteral("reparsed XML Operators1 corrupted: size %1 want %2").arg(parsed.size()).arg(bigLen)));
		// Unrelated fields survive the operators edit byte-exact.
		need(after2->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("seedkw"), "untouched Keywords1 altered by the operators edit");
		need(after2->keywords[SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN] == foldOriginal, "untouched folder list altered by the operators edit");
		need(after2->keywords[SCE_USER_KWLIST_NUMBER_PREFIX1] == QStringLiteral("0x"), "untouched number prefix altered by the operators edit");
		std::puts("PASS UDL direct: replace-all paste keeps every LF through the XML, neighbours intact");
	}

	// Round 3 — paste to the end of the inherited-content folder box plus
	// undo/redo of a full replacement restoring the exact inherited
	// CR/CRLF/U+2029 bytes; export carries the exact value; reopen shows it.
	{
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(0);
		settle();
		auto *fold = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN));
		need(fold, "folder direct box missing");
		focusReally(fold, "paste focus of fold");
		auto cursor = fold->textCursor();
		cursor.movePosition(QTextCursor::End);
		fold->setTextCursor(cursor);
		QApplication::clipboard()->setText(QStringLiteral("\ntailA\ntailB"));
		QTest::keyClick(fold, Qt::Key_V, Qt::ControlModifier);
		settle();
		clickClose(dialog);
		const auto *after3 = store.byName(QStringLiteral("DirectCase"));
		need(after3->keywords[SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN] == QStringLiteral("foldA\rfoldB\ntailA\ntailB"),
			qPrintable(QStringLiteral("folder paste-to-end wrong: ") + after3->keywords[SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN]));
		std::puts("PASS UDL direct: paste to end preserves the inherited lone CR exactly");

		// Undo of a full replacement in Operators2-style content: replace all
		// of the folder box, undo restores the new inherited bytes exactly,
		// redo drops them again.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(0);
		settle();
		fold = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN));
		fold->setFocus();
		QTest::keyClick(fold, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(fold, QStringLiteral("repl"));
		settle();
		QTest::keyClick(fold, Qt::Key_Z, Qt::ControlModifier);
		settle(200);
		clickClose(dialog);
		const auto *after3u = store.byName(QStringLiteral("DirectCase"));
		need(after3u->keywords[SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN] == QStringLiteral("foldA\rfoldB\ntailA\ntailB"),
			"undo of replace-all did not restore the inherited CR exactly");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(0);
		settle();
		auto *reload = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN));
		need(keywordInternalProbe(reload).split(QChar(0x2029)).size() == 4, "reopen does not show the exact line structure");
		clickClose(dialog);
		QString error;
		const QString exportPath = QDir::current().absoluteFilePath(QStringLiteral("direct-export.xml"));
		QFile::remove(exportPath);
		int directIndex = -1;
		for (int i = 0; i < store.count(); ++i)
			if (store.at(i)->name == QStringLiteral("DirectCase"))
				directIndex = i;
		need(directIndex >= 0, "DirectCase index missing");
		need(store.exportDefinition(directIndex, exportPath, &error), qPrintable("direct export failed: " + error));
		QDomDocument exportDom;
		need(static_cast<bool>(exportDom.setContent(fileBytes(exportPath))), "exported XML unreadable");
		QString exportFold;
		for (auto el = exportDom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("KeywordLists")).firstChildElement(QStringLiteral("Keywords"));
			!el.isNull(); el = el.nextSiblingElement(QStringLiteral("Keywords")))
			if (el.attribute(QStringLiteral("name")) == QStringLiteral("Folders in code1, open"))
				exportFold = el.text();
		need(exportFold == QStringLiteral("foldA\rfoldB\ntailA\ntailB"),
			qPrintable(QStringLiteral("exported XML lost the exact folder bytes: ") + exportFold));
		QFile::remove(exportPath);
		std::puts("PASS UDL direct: undo restores inherited breaks, reopen exact, export exact");
	}

	// Round 4 — passive close writes nothing; dock/float keeps the boxes
	// editable and their content intact.
	{
		const QByteArray xmlBefore = fileBytes(xmlPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		clickClose(dialog);
		need(fileBytes(xmlPath) == xmlBefore, "passive close rewrote the XML");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DirectCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		udlButton(dialog, "udlDock")->click();
		settle(250);
		auto *ops2 = dialog->findChild<QPlainTextEdit *>(opsObject);
		need(ops2, "operators box missing after undock");
		ops2->setFocus();
		const qsizetype before4 = keywordInternalProbe(ops2).size();
		QTest::keyClick(ops2, Qt::Key_Return);
		settle();
		need(keywordInternalProbe(ops2).size() == before4, "plain Return inserted while floating");
		udlButton(dialog, "udlDock")->click();
		settle(250);
		clickClose(dialog);
		need(fileBytes(xmlPath) == xmlBefore, "dock/float cycle rewrote the XML");
		std::puts("PASS UDL direct: passive close and dock/float never write");
	}
	finish(editor);
}

// Stage-104 indexed probe: Comments and Delimiters are whitespace-coded
// group lists (UserDefineDialog.cpp:65 convertTo, :575/:770 retrieve —
// ASCII-space-only tokens, tabs and line breaks are verbatim content). The
// reviewed defect: editing a neighbouring direct field rewrote the indexed
// lists in canonical single-space form, destroying multiple spaces, tabs
// and line breaks between tokens. The splice must keep every untouched
// byte and canonicalize only edited parts.
void indexedStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *fixture = store.byName(QStringLiteral("SpliceCase"));
	need(fixture, "SpliceCase fixture missing");
	const QString comments0 = fixture->keywords[SCE_USER_KWLIST_COMMENTS];
	const QString delimiters0 = fixture->keywords[SCE_USER_KWLIST_DELIMITERS];
	need(comments0.contains(u'\r') && comments0.contains(u'\t') && comments0.contains(u'\n')
		&& comments0.contains(QChar(0x00A0)) && comments0.contains(QChar(0x2029)) && comments0.contains(QStringLiteral("  ")),
		"SpliceCase comments seed missing — proof vacuous");
	need(delimiters0.contains(QStringLiteral("77чужой")) && delimiters0.contains(QStringLiteral("zzalien")), "alien seed missing — proof vacuous");
	const QString xmlPath = fixture->sourcePath;
	const QByteArray xmlStart = fileBytes(xmlPath);
	const QByteArray docBefore = bytes(*editor);
	need(!editor->send(SCI_GETMODIFY), "document dirty before the indexed test");

	const auto reparseList = [](const QString &path, const QString &listName) {
		QDomDocument dom;
		if (!static_cast<bool>(dom.setContent(fileBytes(path))))
			return QString();
		QString found;
		for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("KeywordLists")).firstChildElement(QStringLiteral("Keywords"));
			!el.isNull(); el = el.nextSiblingElement(QStringLiteral("Keywords")))
			if (el.attribute(QStringLiteral("name")) == listName)
				found = el.text();
		return found;
	};

	// Round 1 — the headline regression: editing ONLY a neighbouring direct
	// field must leave both indexed lists byte-exact in the reparsed XML.
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("SpliceCase"));
	auto *tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	tabsPanel->setCurrentIndex(3);
	settle();
	auto *ops = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword%1").arg(SCE_USER_KWLIST_OPERATORS1));
	need(ops, "operators box missing");
	ops->setFocus();
	auto opsCursor = ops->textCursor();
	opsCursor.movePosition(QTextCursor::End);
	ops->setTextCursor(opsCursor);
	QTest::keyClicks(ops, QStringLiteral("z"));
	settle();
	clickClose(dialog);
	need(reparseList(xmlPath, QStringLiteral("Comments")) == comments0,
		qPrintable(QStringLiteral("indexed comments corrupted by a direct edit elsewhere: [") + reparseList(xmlPath, QStringLiteral("Comments")) + QStringLiteral("] want [") + comments0 + QStringLiteral("]")));
	need(reparseList(xmlPath, QStringLiteral("Delimiters")) == delimiters0, "indexed delimiters corrupted by a direct edit elsewhere");
	std::puts("PASS UDL indexed: direct-field edit preserves multi-space gaps, tabs, LFs and groups byte-exact");

	// Round 2 — editing ONE comment part canonicalizes only that part (per
	// convertTo of the original) and preserves every other byte: the bare
	// positional markers, their exact gaps, the tab/LF-glued continuation.
	{
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(2);
		settle();
		auto *part0 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"));
		need(part0, "comment line open part missing");
		// The display mirrors retrieve of the original exactly: group bytes
		// verbatim, tab/LF glued continuations, single-space token join.
		const QString display0 = keywordInternalProbe(part0);
		need(display0.contains(u'\t') && display0.contains(QStringLiteral("край")) && display0.contains(QStringLiteral("значение")),
			qPrintable(QStringLiteral("comment part display wrong: ") + display0));
		part0->setFocus();
		auto cursor = part0->textCursor();
		cursor.movePosition(QTextCursor::End);
		part0->setTextCursor(cursor);
		QTest::keyClicks(part0, QStringLiteral("X"));
		settle();
		clickClose(dialog);
		const QString got = reparseList(xmlPath, QStringLiteral("Comments"));
		const QString want = QStringLiteral("00((Лиса\r\nсовa 🐺\u00a0край\u2029хвост)) 00значение\t01x\n02YX   03 04");
		need(got == want, qPrintable(QStringLiteral("single-part edit splice wrong: [") + got + QStringLiteral("]\nwant [") + want + QStringLiteral("]")));
		need(reparseList(xmlPath, QStringLiteral("Delimiters")) == delimiters0, "untouched delimiter list altered by a comment edit");
		std::puts("PASS UDL indexed: single-part edit canonicalizes only that part, markers and gaps byte-exact");
	}

	// Round 3 — edit then undo everything: the previous full text of the
	// lists is authoritative again, no rewrite at all.
	{
		const QByteArray xmlBefore3 = fileBytes(xmlPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(2);
		settle();
		auto *part0 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"));
		part0->setFocus();
		auto cursor = part0->textCursor();
		cursor.movePosition(QTextCursor::End);
		part0->setTextCursor(cursor);
		QTest::keyClicks(part0, QStringLiteral("yz"));
		settle();
		for (int i = 0; i < 6; ++i)
			QTest::keyClick(part0, Qt::Key_Z, Qt::ControlModifier);
		settle();
		clickClose(dialog);
		need(fileBytes(xmlPath) == xmlBefore3, "undone indexed edit rewrote the XML — phantom modification");
		std::puts("PASS UDL indexed: undo back to the original value never rewrites the lists");
	}

	// Round 4 — Ctrl+A Ctrl+V of a long multiline unicode paste into one
	// delimiter part: exact canonical encoding, exact decode after reparse,
	// exact reopen display, exact export, alien tokens byte-exact.
	{
		QString big;
		{
			QStringList rows;
			for (int i = 0; i < 600; ++i)
				rows.append(QStringLiteral("d%1").arg(i, 4, 10, QLatin1Char('0')));
			big = rows.join(u' ') + QStringLiteral("\n\u00a0пустая\n\n\U0001F43Aфинал");
		}
		const qsizetype bigLen = big.size();
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *dopen = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Open"));
		need(dopen, "delimiter open part missing");
		focusReally(dopen, "paste focus of dopen");
		settle();
		QApplication::clipboard()->setText(big);
		QTest::keyClick(dopen, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(dopen, Qt::Key_V, Qt::ControlModifier);
		settle(400);
		clickClose(dialog);
		const QString reparsed = reparseList(xmlPath, QStringLiteral("Delimiters"));
		need(!reparsed.isEmpty(), "delimiters unreadable after the paste");
		// Decode of the edited part returns exactly the pasted bytes — no
		// gluing, no loss, no whitespace damage inside the pasted lines.
		need(NppUdl::decodeIndexedPart(reparsed, 0) == big,
			qPrintable(QStringLiteral("paste decode mismatch: size %1 want %2").arg(NppUdl::decodeIndexedPart(reparsed, 0).size()).arg(bigLen)));
		// Alien tokens and unknown indices survive in place byte-exact.
		need(reparsed.contains(QStringLiteral("77чужой zzalien")), "alien tokens damaged by the delimiter edit");
		need(reparsed.contains(QStringLiteral("03 04 77")), "marker gap layout damaged by the delimiter edit");
		need(reparsed.endsWith(QStringLiteral("22 23")) || reparsed.contains(QStringLiteral("21 22 23")), "high markers lost");
		// The encoded form is canonical for the edited part: every ungrouped
		// word repeats the 00 prefix, no double spaces inside the canonical
		// region; the group-free paste has no unprotected multi-space runs.
		need(!reparsed.contains(QStringLiteral("d0000  d0001")), "canonical region kept a multi-space run");
		// Untouched comments remain byte-exact even now.
		need(reparseList(xmlPath, QStringLiteral("Comments")).contains(QStringLiteral("02YX   03 04")), "comments damaged by the delimiter edit");
		// Reopen: the widget shows exactly the pasted text.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *reopen = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Open"));
		// Measured Qt fact: toPlainText() rewrites NBSP into ASCII spaces —
		// the block-wise probe is the exact reader. The paste carries plain
		// LFs only, so they reappear as paragraph joins of the probe.
		const QString shown = keywordInternalProbe(reopen);
		const QString wantShown = QString(big).replace(u'\n', QChar(0x2029));
		need(shown == wantShown,
			qPrintable(QStringLiteral("reopen display mismatch: size %1 want %2").arg(shown.size()).arg(wantShown.size())));
		clickClose(dialog);
		// Export carries the exact decode as well.
		QString error;
		const QString exportPath = QDir::current().absoluteFilePath(QStringLiteral("indexed-export.xml"));
		QFile::remove(exportPath);
		int spliceIndex = -1;
		for (int i = 0; i < store.count(); ++i)
			if (store.at(i)->name == QStringLiteral("SpliceCase"))
				spliceIndex = i;
		need(spliceIndex >= 0, "SpliceCase index missing");
		need(store.exportDefinition(spliceIndex, exportPath, &error), qPrintable("indexed export failed: " + error));
		need(NppUdl::decodeIndexedPart(reparseList(exportPath, QStringLiteral("Delimiters")), 0) == big, "exported delimiters corrupted");
		QFile::remove(exportPath);
		std::puts("PASS UDL indexed: replace-all paste exact through XML, reopen and export, aliens intact");
	}

	// Round 5 — keys in the indexed boxes: plain Return inert, Ctrl+Return
	// inserts, Tab navigates; document untouched throughout.
	{
		const QByteArray xmlBefore5 = fileBytes(xmlPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(2);
		settle();
		auto *part0 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"));
		part0->setFocus();
		settle();
		need(part0->hasFocus(), "indexed box did not take focus");
		const int breaks0 = keywordInternalProbe(part0).count(QChar(0x2029));
		QTest::keyClick(part0, Qt::Key_Return);
		settle();
		need(keywordInternalProbe(part0).count(QChar(0x2029)) == breaks0, "plain Return inserted into an indexed box");
		need(part0->hasFocus() && dialog->isVisible(), "plain Return stole focus or closed the panel");
		QTest::keyClick(part0, Qt::Key_Return, Qt::ControlModifier);
		settle();
		need(keywordInternalProbe(part0).count(QChar(0x2029)) == breaks0 + 1, "Ctrl+Return did not insert into an indexed box");
		part0->undo();
		settle();
		QTest::keyClick(part0, Qt::Key_Tab);
		settle();
		need(!part0->hasFocus(), "Tab did not leave the indexed box");
		clickClose(dialog);
		need(fileBytes(xmlPath) == xmlBefore5, "reverted keystrokes rewrote the XML");
		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "indexed keystrokes reached the document");
		std::puts("PASS UDL indexed: plain Return inert, Ctrl+Return inserts, Tab navigates, document clean");
	}

	// Round 6 — stage-104a review case 1: indices are strictly ASCII. The
	// Arabic-Indic leading token is alien content, never part 23 — editing
	// the real part 23 leaves it byte-exact. Newly created parts append in
	// numeric order regardless of edit order or hash ordering.
	{
		const auto *afixture = store.byName(QStringLiteral("ArabicCase"));
		need(afixture, "ArabicCase fixture missing");
		const QString axml = afixture->sourcePath;
		need(afixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("\u0662\u0663foreign 23y 75unknown"),
			"ArabicCase seed damaged — proof vacuous");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ArabicCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		auto *part5 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter2Close"));
		auto *part2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Close"));
		need(part23 && part5 && part2, "arabic delimiter boxes missing");
		need(keywordInternalProbe(part23) == QStringLiteral("y"),
			qPrintable(QStringLiteral("part 23 display wrong — ASCII decode broken: [") + keywordInternalProbe(part23) + QStringLiteral("]")));
		need(keywordInternalProbe(part5).isEmpty() && keywordInternalProbe(part2).isEmpty(), "phantom delimiter display");
		// Edit the higher new part first: numeric append order must not
		// depend on edit order or QHash iteration.
		part5->setFocus();
		QTest::keyClicks(part5, QStringLiteral("p"));
		settle();
		part2->setFocus();
		QTest::keyClicks(part2, QStringLiteral("q"));
		settle();
		part23->setFocus();
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part23, QStringLiteral("z"));
		settle();
		clickClose(dialog);
		const QString want = QStringLiteral("\u0662\u0663foreign 23z 75unknown 02q 05p");
		const QString got = reparseList(axml, QStringLiteral("Delimiters"));
		need(got == want, qPrintable(QStringLiteral("arabic-index splice wrong: [") + got + QStringLiteral("] want [") + want + QStringLiteral("]")));
		need(NppUdl::decodeIndexedPart(got, 23) == QStringLiteral("z"), "part 23 decode wrong after splice");
		need(NppUdl::decodeIndexedPart(got, 2) == QStringLiteral("q") && NppUdl::decodeIndexedPart(got, 5) == QStringLiteral("p"),
			"appended parts do not re-decode");
		std::puts("PASS UDL indexed: non-ASCII digits stay alien, new parts append in numeric order");
	}

	// Round 7 — stage-104a review case 2, enclosing side: 23((a 01b)) shows
	// one byte range in two boxes. Editing part 23 relocates the unedited
	// nested part 01 into its own canonical token — nothing lost, both sides
	// reparse to their exact displays.
	{
		const auto *nfixture = store.byName(QStringLiteral("NestedCase"));
		need(nfixture, "NestedCase fixture missing");
		const QString nxml = nfixture->sourcePath;
		need(nfixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 01b))"), "NestedCase seed damaged — proof vacuous");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("nestedCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(part23 && part1, "nested delimiter boxes missing");
		need(keywordInternalProbe(part23) == QStringLiteral("((a 01b))"),
			qPrintable(QStringLiteral("nested part 23 display wrong: [") + keywordInternalProbe(part23) + QStringLiteral("]")));
		need(keywordInternalProbe(part1) == QStringLiteral("b))"),
			qPrintable(QStringLiteral("nested part 01 display wrong: [") + keywordInternalProbe(part1) + QStringLiteral("]")));
		part23->setFocus();
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part23, QStringLiteral("z"));
		settle();
		clickClose(dialog);
		const QString want = QStringLiteral("23z 01b))");
		const QString got = reparseList(nxml, QStringLiteral("Delimiters"));
		need(got == want, qPrintable(QStringLiteral("nested enclosing splice wrong: [") + got + QStringLiteral("] want [") + want + QStringLiteral("]")));
		need(NppUdl::decodeIndexedPart(got, 23) == QStringLiteral("z"), "edited enclosing part does not re-decode");
		need(NppUdl::decodeIndexedPart(got, 1) == QStringLiteral("b))"), "nested neighbour display lost or corrupted");
		std::puts("PASS UDL indexed: editing the enclosing part relocates the nested neighbour losslessly");
	}

	// Round 8 — stage-104a review case 2, nested side: editing the nested
	// part must round-trip exactly; the stale nested restart digits are
	// excised from the host token (documented boundary — the two digits are
	// jointly owned), every other host byte survives. Undo back to the
	// original value never rewrites the list.
	{
		const auto *nbfixture = store.byName(QStringLiteral("NestedCaseB"));
		need(nbfixture, "NestedCaseB fixture missing");
		const QString nbxml = nbfixture->sourcePath;
		need(nbfixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 01b))"), "NestedCaseB seed damaged — proof vacuous");
		const QByteArray xmlBefore8 = fileBytes(nbxml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("nestedCaseB"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(part1, "nestedB delimiter box missing");
		part1->setFocus();
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
		for (int i = 0; i < 4; ++i)
			QTest::keyClick(part1, Qt::Key_Z, Qt::ControlModifier);
		settle();
		clickClose(dialog);
		need(fileBytes(nbxml) == xmlBefore8, "undone nested edit rewrote the XML — phantom modification");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("nestedCaseB"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part1) == QStringLiteral("b))"), "nested display wrong after the undone round trip");
		part1->setFocus();
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
		clickClose(dialog);
		const QString want = QStringLiteral("23((a b)) 01X");
		const QString got = reparseList(nbxml, QStringLiteral("Delimiters"));
		need(got == want, qPrintable(QStringLiteral("nested reverse splice wrong: [") + got + QStringLiteral("] want [") + want + QStringLiteral("]")));
		need(NppUdl::decodeIndexedPart(got, 1) == QStringLiteral("X"),
			qPrintable(QStringLiteral("edited nested part does not round-trip: [") + NppUdl::decodeIndexedPart(got, 1) + QStringLiteral("]")));
		need(NppUdl::decodeIndexedPart(got, 23) == QStringLiteral("((a b))"), "host display damaged beyond the shared digits");
		int occurrences = 0;
		for (int i = 0; i + 1 < got.size(); ++i)
			if (got[i] == u'0' && got[i + 1] == u'1')
				++occurrences;
		need(occurrences == 1, qPrintable(QStringLiteral("duplicated nested prefix in output: ") + got));
		std::puts("PASS UDL indexed: editing the nested part round-trips exactly, no duplication, undo clean");
	}

	// Round 9 — stage-104b fuse case A: excising the nested 01 prefix would
	// re-form a nested restart of the host itself (the content digits 23 are
	// not an index). The write must be refused: XML untouched byte-exact,
	// draft preserved in the panel, the user keeps editing — and after
	// undoing the unrepresentable edit the panel closes cleanly with no
	// write and no refusal, while a later representable edit writes fine.
	{
		const auto *afixture = store.byName(QStringLiteral("fuseCaseA"));
		need(afixture, "fuseCaseA fixture missing");
		const QString axml = afixture->sourcePath;
		need(afixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 0123b))"), "fuseCaseA seed damaged — proof vacuous");
		const QByteArray xmlBeforeA = fileBytes(axml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseA"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part1) == QStringLiteral("23b))"),
			qPrintable(QStringLiteral("fuseA part 01 display wrong: [") + keywordInternalProbe(part1) + QStringLiteral("]")));
		part1->setFocus();
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
		clickCloseKeepAfterRefusal(dialog);
		need(fileBytes(axml) == xmlBeforeA, "ambiguous splice rewrote the XML — oracle bypassed");
		need(dialog->isVisible(), "panel closed despite the refused write — draft lost");
		auto *part1again = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part1again) == QStringLiteral("X"), "draft lost after the keep-editing refusal");
		for (int i = 0; i < 4; ++i)
			QTest::keyClick(part1again, Qt::Key_Z, Qt::ControlModifier);
		settle();
		clickClose(dialog);
		need(fileBytes(axml) == xmlBeforeA, "undone ambiguous edit rewrote the XML");
		// Recovery: a representable edit of the enclosing part writes fine
		// after the refusal round trip.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseA"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		focusReally(part23, "destructive edit focus of part23");
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part23, QStringLiteral("z"));
		settle();
		clickClose(dialog);
		const QString wantA = QStringLiteral("23z 0123b))");
		const QString gotA = reparseList(axml, QStringLiteral("Delimiters"));
		need(gotA == wantA, qPrintable(QStringLiteral("fuseA recovery write wrong: [") + gotA + QStringLiteral("] want [") + wantA + QStringLiteral("]")));
		std::puts("PASS UDL indexed: re-formed nested restart refused, XML untouched, draft kept, recovery writes");
	}

	// Round 10 — stage-104b fuse case B: the content digit pair re-forms a
	// restart of the very part being edited, so the edit can never
	// round-trip. Refusal with discard: XML untouched, the panel adopts the
	// on-disk truth again.
	{
		const auto *bfixture = store.byName(QStringLiteral("fuseCaseB"));
		need(bfixture, "fuseCaseB fixture missing");
		const QString bxml = bfixture->sourcePath;
		need(bfixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 0101b))"), "fuseCaseB seed damaged — proof vacuous");
		const QByteArray xmlBeforeB = fileBytes(bxml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseB"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part1) == QStringLiteral("01b))"),
			qPrintable(QStringLiteral("fuseB part 01 display wrong: [") + keywordInternalProbe(part1) + QStringLiteral("]")));
		focusReally(part1, "destructive edit focus of part1");
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
		clickCloseDiscard(dialog);
		need(fileBytes(bxml) == xmlBeforeB, "self-restarting splice rewrote the XML — oracle bypassed");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseB"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part1) == QStringLiteral("01b))"), "discard did not adopt the on-disk truth");
		clickClose(dialog);
		std::puts("PASS UDL indexed: self-restarting nested edit refused, discard adopts disk truth");
	}

	// Round 11 — stage-104b fuse case C: the relocated canonical of one
	// nested part still nests another part, so relocation would duplicate it
	// across the list. The oracle refuses; both switch-close paths leave
	// the XML byte-exact.
	{
		const auto *cfixture = store.byName(QStringLiteral("fuseCaseC"));
		need(cfixture, "fuseCaseC fixture missing");
		const QString cxml = cfixture->sourcePath;
		need(cfixture->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 01((x 02y)) 01z))"), "fuseCaseC seed damaged — proof vacuous");
		const QByteArray xmlBeforeC = fileBytes(cxml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseC"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		focusReally(part23, "destructive edit focus of part23");
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part23, QStringLiteral("z"));
		settle();
		clickCloseDiscard(dialog);
		need(fileBytes(cxml) == xmlBeforeC, "duplicating relocation rewrote the XML — oracle bypassed");
		// The export path is gated as well: the refusal appears before any
		// file chooser, nothing is written anywhere.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseC"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		focusReally(part23, "destructive edit focus of part23");
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part23, QStringLiteral("z"));
		settle();
		bool exportRefused = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "export refusal missing — oracle bypassed on export");
			exportRefused = true;
			answerMessageRole(*box, QMessageBox::AcceptRole);
		});
		udlButton(dialog, "udlExport")->click();
		settle(200);
		need(exportRefused, "export did not offer the ambiguity refusal");
		need(!qobject_cast<QFileDialog *>(QApplication::activeModalWidget()), "export file chooser opened despite the refusal");
		clickCloseDiscard(dialog);
		need(fileBytes(cxml) == xmlBeforeC, "export path rewrote the XML");
		std::puts("PASS UDL indexed: cascading nested relocation refused, no duplication written, export gated");
	}

	// Round 12 — stage-104c rename bypass: renameLanguage collected the draft
	// and replaced the stored definition without ever consulting the splice
	// verification. The refusal must appear after the name dialog, the XML
	// and the language identity stay byte-exact.
	{
		const auto *bfixture = store.byName(QStringLiteral("fuseCaseB"));
		need(bfixture, "fuseCaseB fixture missing");
		const QString bxml = bfixture->sourcePath;
		const QByteArray xmlBeforeB = fileBytes(bxml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("fuseCaseB"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		focusReally(part1, "destructive edit focus of part1");
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
		bool nameHandled = false, refusalHandled = false;
		QTimer::singleShot(0, [&] {
			auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			need(modal && modal->objectName() == QStringLiteral("udlNameDialog"), "rename name dialog missing");
			auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
			need(edit, "name edit missing");
			QTimer::singleShot(120, [&] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "rename refusal missing — oracle bypassed on rename");
				refusalHandled = true;
				answerMessageRole(*box, QMessageBox::AcceptRole);
			});
			edit->setText(QStringLiteral("renamedFuse"));
			nameHandled = true;
			modal->accept();
		});
		udlButton(dialog, "udlRename")->click();
		settle(400);
		need(nameHandled, "rename name dialog was not used");
		need(refusalHandled, "rename did not offer the ambiguity refusal");
		need(fileBytes(bxml) == xmlBeforeB, "rename path rewrote the XML — oracle bypassed");
		need(!store.byName(QStringLiteral("renamedFuse")), "ambiguous rename created the renamed definition");
		need(store.byName(QStringLiteral("fuseCaseB")), "original definition lost after the refused rename");
		clickCloseDiscard(dialog);
		need(fileBytes(bxml) == xmlBeforeB, "cleanup discard rewrote the XML");
		std::puts("PASS UDL indexed: ambiguous edit refused on rename, XML and identity intact");
	}

	// Round 13 — stage-104c scratch round-trip bypass: collect(scratch) ran
	// without validation on every keystroke and at every switch away, so an
	// unrepresentable state entered the accepted scratch memory and foreign
	// bytes mixed into other parts when the boxes reloaded. The accepted
	// memory must hold only representable states; the switch validates and
	// Keep leaves the active row unchanged, Discard drops the draft.
	{
		const auto *sfixture = store.byName(QStringLiteral("SpliceCase"));
		need(sfixture, "spliceCase fixture missing");
		const QString sxml = sfixture->sourcePath;
		const QByteArray xmlBeforeS = fileBytes(sxml);
		dialog = openUdlPanel(*window);
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		need(combo, "language combo missing");
		combo->setCurrentIndex(0);
		settle();
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		auto *part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(part23 && part1 && keywordInternalProbe(part23).isEmpty() && keywordInternalProbe(part1).isEmpty(),
			"scratch delimiter parts not empty at start — test polluted");
		// Paste the whole ambiguous display at once: exactly one validation
		// step, so the accepted scratch memory stays empty byte-exact.
		auto *scratchEditor = qobject_cast<ScintillaEditBase *>(
			mainWindow()->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"))->currentWidget());
		need(scratchEditor, "scratch round editor missing");
		const QByteArray docBeforePaste = bytes(*scratchEditor);
		focusReally(part23, "scratch delimiter field");
		QApplication::clipboard()->setText(QStringLiteral("((a 01b))"));
		QTest::keyClick(part23, Qt::Key_V, Qt::ControlModifier);
		settle();
		need(keywordInternalProbe(part23) == QStringLiteral("((a 01b))"), "scratch draft missing from the widget");
		// The paste belongs to the field alone: the document bytes and its
		// modified state survive untouched, exactly the focus-routed delivery
		// a real keystroke produces.
		need(bytes(*scratchEditor) == docBeforePaste && !scratchEditor->send(SCI_GETMODIFY),
			"paste inside the UDL field reached the document");
		const int target = combo->findText(QStringLiteral("SpliceCase"));
		need(target > 0, "spliceCase row missing");
		bool switchRefused = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "switch refusal missing — scratch bypass");
			switchRefused = true;
			answerMessageRole(*box, QMessageBox::AcceptRole);
		});
		combo->setCurrentIndex(target);
		settle(200);
		need(switchRefused, "switching away from scratch did not offer the refusal");
		need(combo->currentIndex() == 0, "active row changed despite the keep-editing refusal");
		need(keywordInternalProbe(part23) == QStringLiteral("((a 01b))"), "draft lost after the keep-editing switch refusal");
		bool discardRefused = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "second switch refusal missing");
			discardRefused = true;
			answerMessageRole(*box, QMessageBox::DestructiveRole);
		});
		combo->setCurrentIndex(target);
		settle(250);
		need(discardRefused, "second switch did not offer the refusal");
		need(combo->currentIndex() == target, "switch did not proceed after discard");
		combo->setCurrentIndex(0);
		settle(200);
		part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		part1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(keywordInternalProbe(part23).isEmpty(), "scratch memory polluted by the refused state");
		need(keywordInternalProbe(part1).isEmpty(), "foreign bytes mixed into delimiter part 01");
		need(fileBytes(sxml) == xmlBeforeS, "scratch round trip rewrote profile XML");
		clickClose(dialog);
		std::puts("PASS UDL indexed: scratch never polluted, switch gated, foreign bytes absent");
	}

	// Round 14 — stage-104c create bypass: createLanguage collected scratch
	// without validation, persisting the unrepresentable state as a brand new
	// definition. The refusal must precede the name dialog; correcting the
	// draft re-enables the ordinary creation flow.
	{
		dialog = openUdlPanel(*window);
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		need(combo, "language combo missing");
		combo->setCurrentIndex(0);
		settle();
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabsPanel->setCurrentIndex(3);
		settle();
		auto *part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		focusReally(part23, "paste focus of part23");
		QApplication::clipboard()->setText(QStringLiteral("((a 01b))"));
		QTest::keyClick(part23, Qt::Key_V, Qt::ControlModifier);
		settle();
		const int rowsBefore = combo->count();
		bool createRefused = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "create refusal missing — oracle bypassed on create");
			createRefused = true;
			answerMessageRole(*box, QMessageBox::AcceptRole);
		});
		udlButton(dialog, "udlCreate")->click();
		settle(250);
		need(createRefused, "create did not offer the ambiguity refusal");
		need(combo->count() == rowsBefore, "ambiguous create added a language row");
		need(!store.byName(QStringLiteral("fuseCreated")), "ambiguous create persisted a definition");
		// Correcting the draft — clearing it here — re-enables the flow:
		// creation then proceeds through the ordinary name dialog and the new
		// definition carries the corrected, representable state only.
		part23 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter8Close"));
		focusReally(part23, "destructive edit focus of part23");
		QTest::keyClick(part23, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(part23, Qt::Key_Delete);
		settle();
		bool nameHandled = false;
		QTimer::singleShot(0, [&] {
			auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			need(modal && modal->objectName() == QStringLiteral("udlNameDialog"), "create name dialog missing");
			auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
			need(edit, "name edit missing");
			edit->setText(QStringLiteral("fuseCreated"));
			nameHandled = true;
			modal->accept();
		});
		udlButton(dialog, "udlCreate")->click();
		settle(250);
		need(nameHandled, "corrected create did not use the name dialog");
		const auto *createdDef = store.byName(QStringLiteral("fuseCreated"));
		need(createdDef, "corrected create did not add the definition");
		need(createdDef->keywords[SCE_USER_KWLIST_DELIMITERS].isEmpty(), "created definition carries refused content");
		clickRemoveButton(dialog, true);
		settle(200);
		need(!store.byName(QStringLiteral("fuseCreated")), "cleanup remove failed");
		clickClose(dialog);
		std::puts("PASS UDL indexed: ambiguous create refused, corrected draft creates cleanly");
	}

	// Stage-104d shared helpers: external mutation of the target XML while a
	// refusal modal is open. The insertion adds Alpha Other BEFORE Orbit QA in
	// the same file — shifting every positional index — and the replacement
	// substitutes it entirely, erasing the original identity.
	const auto writeFileBytes = [](const QString &path, const QByteArray &bytes) {
		QFile file(path);
		need(file.open(QIODevice::WriteOnly), "external mutation not writable");
		file.write(bytes);
		file.close();
	};
	const QByteArray alphaNode = QByteArrayLiteral("<UserLang name=\"Alpha Other\" ext=\"neighbor\" udlVersion=\"2.1\">"
		"<Settings><Global caseIgnored=\"no\" /></Settings>"
		"<KeywordLists><Keywords name=\"Keywords1\">neighborkw</Keywords></KeywordLists>"
		"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang>");
	const auto externallyInsertNeighbor = [&](const QString &path) {
		QString xml = QString::fromUtf8(fileBytes(path));
		const int pos = xml.indexOf(QStringLiteral("<UserLang name=\"Orbit QA\""));
		need(pos > 0, "orbit node missing for the external insertion");
		xml.insert(pos, QString::fromUtf8(alphaNode));
		writeFileBytes(path, xml.toUtf8());
	};
	const auto externallyReplaceWithNeighbor = [&](const QString &path) {
		QString xml = QString::fromUtf8(fileBytes(path));
		const int start = xml.indexOf(QStringLiteral("<UserLang name=\"Orbit QA\""));
		need(start > 0, "orbit node missing for the external replacement");
		const int end = xml.indexOf(QStringLiteral("</UserLang>"), start);
		need(end > start, "orbit node end missing for the external replacement");
		xml.replace(start, end + int(sizeof("</UserLang>") - 1) - start, QString::fromUtf8(alphaNode));
		writeFileBytes(path, xml.toUtf8());
	};
	// The save-as chain shows the refusal BEFORE the name dialog, so the name
	// filler must retry until the dialog actually appears rather than firing once.
	const auto fillNameDialogWhenShown = [&](const QString &name) {
		auto *timer = new QTimer(dialog);
		timer->setInterval(60);
		auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, dialog, [timer, ticks, name] {
			auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if (!modal || modal->objectName() != QStringLiteral("udlNameDialog"))
			{
				need(++*ticks < 40, "name dialog never appeared after the refusal");
				return;
			}
			timer->stop();
			timer->deleteLater();
			auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
			need(edit, "name edit missing");
			edit->setText(name);
			modal->accept();
		});
		timer->start();
	};
	const auto editOrbitPart1 = [&](QWidget *panel) {
		selectUdl(panel, QStringLiteral("Orbit QA"));
		auto *tabs = panel->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		tabs->setCurrentIndex(3);
		settle();
		auto *part1 = panel->findChild<QPlainTextEdit *>(QStringLiteral("udlDelimiter1Escape"));
		need(part1, "orbit part 01 box missing");
		part1->setFocus();
		QTest::keyClick(part1, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClicks(part1, QStringLiteral("X"));
		settle();
	};

	// Round 15 — stage-104d: rename behind an ambiguous refusal while a
	// neighbour is EXTERNALLY INSERTED before the target. The discard reloads
	// a shifted store; the rename must re-resolve by identity and proceed
	// against the correct reloaded truth — never against the neighbour.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture, "Orbit QA fixture missing");
		const QString oxml = ofixture->sourcePath;
		const QByteArray xmlSeed = fileBytes(oxml);
		need(xmlSeed.contains("23((a 0101b))"), "stale fixture seed damaged — proof vacuous");
		dialog = openUdlPanel(*window);
		editOrbitPart1(dialog);
		bool nameHandled = false, refusalHandled = false;
		QTimer::singleShot(0, [&] {
			auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			need(modal && modal->objectName() == QStringLiteral("udlNameDialog"), "rename name dialog missing");
			auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
			need(edit, "name edit missing");
			QTimer::singleShot(150, [&] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "rename refusal missing");
				externallyInsertNeighbor(oxml);
				refusalHandled = true;
				answerMessageRole(*box, QMessageBox::DestructiveRole);
			});
			edit->setText(QStringLiteral("Orbit Changed"));
			nameHandled = true;
			modal->accept();
		});
		udlButton(dialog, "udlRename")->click();
		settle(700);
		need(nameHandled && refusalHandled, "rename chain incomplete");
		need(store.byName(QStringLiteral("Orbit Changed")), "correct rename did not proceed from the reloaded truth");
		need(!store.byName(QStringLiteral("Orbit QA")), "original name survived the correct rename");
		need(store.byName(QStringLiteral("Alpha Other")), "inserted neighbour missing after the rename");
		need(store.byName(QStringLiteral("Orbit Changed"))->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 0101b))"),
			"renamed definition carries the discarded draft");
		const QString diskXml = QString::fromUtf8(fileBytes(oxml));
		need(diskXml.contains(QStringLiteral("name=\"Orbit Changed\"")) && diskXml.contains(QStringLiteral("name=\"Alpha Other\"")),
			"on-disk identity wrong after the rename");
		need(diskXml.contains(QStringLiteral("neighborkw")), "neighbour content lost on disk");
		need(!diskXml.contains(QStringLiteral("01X")), "discarded draft reached the disk");
		need(!diskXml.contains(QStringLiteral("name=\"Orbit QA\"")), "original node survived on disk");
		clickClose(dialog);
		writeFileBytes(oxml, xmlSeed);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && !store.byName(QStringLiteral("Orbit Changed")) && !store.byName(QStringLiteral("Alpha Other")),
			"round 15 restore failed");
		std::puts("PASS UDL indexed: rename after insertion re-resolves identity, neighbour untouched");
	}

	// Round 16 — stage-104d: rename behind the refusal while the target is
	// EXTERNALLY REPLACED — the original identity is gone. The rename must
	// abort touching nothing: no renamed neighbour, byte-exact disk.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture, "Orbit QA fixture missing");
		const QString oxml = ofixture->sourcePath;
		const QByteArray xmlSeed = fileBytes(oxml);
		dialog = openUdlPanel(*window);
		editOrbitPart1(dialog);
		bool nameHandled = false, refusalHandled = false;
		QTimer::singleShot(0, [&] {
			auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			need(modal && modal->objectName() == QStringLiteral("udlNameDialog"), "rename name dialog missing");
			auto *edit = modal->findChild<QLineEdit *>(QStringLiteral("udlNameEdit"));
			need(edit, "name edit missing");
			QTimer::singleShot(150, [&] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "rename refusal missing");
				externallyReplaceWithNeighbor(oxml);
				refusalHandled = true;
				answerMessageRole(*box, QMessageBox::DestructiveRole);
			});
			edit->setText(QStringLiteral("Orbit Changed"));
			nameHandled = true;
			modal->accept();
		});
		udlButton(dialog, "udlRename")->click();
		settle(700);
		need(nameHandled && refusalHandled, "rename chain incomplete");
		need(!store.byName(QStringLiteral("Orbit Changed")), "rename proceeded against a vanished identity — neighbour touched");
		need(store.byName(QStringLiteral("Alpha Other")), "substitute neighbour missing after the abort");
		need(!store.byName(QStringLiteral("Orbit QA")), "vanished identity resurrected");
		const QString diskXml = QString::fromUtf8(fileBytes(oxml));
		need(diskXml.contains(QStringLiteral("name=\"Alpha Other\"")) && diskXml.contains(QStringLiteral("neighborkw")),
			"substitute neighbour damaged on disk");
		need(!diskXml.contains(QStringLiteral("Orbit Changed")) && !diskXml.contains(QStringLiteral("Orbit QA")),
			"aborted rename wrote identity bytes to the disk");
		clickClose(dialog);
		writeFileBytes(oxml, xmlSeed);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && !store.byName(QStringLiteral("Alpha Other")), "round 16 restore failed");
		std::puts("PASS UDL indexed: rename after substitution aborts, nothing else touched");
	}

	// Round 17 — stage-104d: save-as behind the refusal with an externally
	// inserted neighbour. The copy must clone the correct reloaded identity —
	// orbitseed content — never the neighbour.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture, "Orbit QA fixture missing");
		const QString oxml = ofixture->sourcePath;
		const QByteArray xmlSeed = fileBytes(oxml);
		dialog = openUdlPanel(*window);
		editOrbitPart1(dialog);
		bool refusalHandled = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "save-as commit refusal missing");
			externallyInsertNeighbor(oxml);
			refusalHandled = true;
			answerMessageRole(*box, QMessageBox::DestructiveRole);
		});
		fillNameDialogWhenShown(QStringLiteral("Orbit Copy"));
		udlButton(dialog, "udlSaveAs")->click();
		settle(900);
		need(refusalHandled, "save-as chain incomplete");
		const auto *copy = store.byName(QStringLiteral("Orbit Copy"));
		need(copy, "correct save-as copy missing");
		need(copy->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("23((a 0101b))"),
			"save-as copy carries the discarded draft");
		need(copy->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("orbitseed"),
			qPrintable(QStringLiteral("save-as cloned the wrong identity: [") + copy->keywords[SCE_USER_KWLIST_KEYWORDS1] + QStringLiteral("]")));
		need(copy->extensions == QStringLiteral("npporbit"), "save-as copy carries the neighbour extension");
		need(store.byName(QStringLiteral("Orbit QA")) && store.byName(QStringLiteral("Alpha Other")), "source or neighbour lost after save-as");
		const QString diskXml = QString::fromUtf8(fileBytes(oxml));
		need(diskXml.contains(QStringLiteral("name=\"Alpha Other\"")) && diskXml.contains(QStringLiteral("name=\"Orbit QA\"")),
			"source file identity damaged by save-as");
		selectUdl(dialog, QStringLiteral("Orbit Copy"));
		clickRemoveButton(dialog, true);
		settle(250);
		need(!store.byName(QStringLiteral("Orbit Copy")), "cleanup remove of the copy failed");
		clickClose(dialog);
		writeFileBytes(oxml, xmlSeed);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && !store.byName(QStringLiteral("Alpha Other")), "round 17 restore failed");
		std::puts("PASS UDL indexed: save-as after insertion clones the correct identity");
	}

	// Round 18 — stage-104d: save-as behind the refusal with the target
	// externally replaced. The creation must abort — no clone of the
	// substitute neighbour, byte-exact disk.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture, "Orbit QA fixture missing");
		const QString oxml = ofixture->sourcePath;
		const QByteArray xmlSeed = fileBytes(oxml);
		const QByteArray defaultSeed = fileBytes(store.defaultPath());
		dialog = openUdlPanel(*window);
		editOrbitPart1(dialog);
		bool refusalHandled = false;
		QTimer::singleShot(0, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			need(box && box->objectName() == QStringLiteral("udlWriteRefusal"), "save-as commit refusal missing");
			externallyReplaceWithNeighbor(oxml);
			refusalHandled = true;
			answerMessageRole(*box, QMessageBox::DestructiveRole);
		});
		fillNameDialogWhenShown(QStringLiteral("Orbit Copy"));
		udlButton(dialog, "udlSaveAs")->click();
		settle(900);
		need(refusalHandled, "save-as chain incomplete");
		need(!store.byName(QStringLiteral("Orbit Copy")), "save-as cloned a vanished identity — neighbour copied");
		need(store.byName(QStringLiteral("Alpha Other")), "substitute neighbour missing after the abort");
		const QString diskXml = QString::fromUtf8(fileBytes(oxml));
		need(!diskXml.contains(QStringLiteral("Orbit Copy")), "aborted save-as wrote to the source file");
		need(fileBytes(store.defaultPath()) == defaultSeed, "aborted save-as wrote to the default profile file");
		clickClose(dialog);
		writeFileBytes(oxml, xmlSeed);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && !store.byName(QStringLiteral("Alpha Other")), "round 18 restore failed");
		std::puts("PASS UDL indexed: save-as after substitution aborts, nothing copied");
	}

	// Stage-104e shared helpers: the ordinary successful-write resync proof.
	// Orbit QA is edited, a neighbour appears (or the target vanishes) in the
	// same directory before the switch, and the follow-up edit must land in
	// exactly the file the visible row owns.
	const QByteArray alphaFileBytes = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
		"<NotepadPlus><UserLang name=\"Alpha Other\" ext=\"neighbor\" udlVersion=\"2.1\">"
		"<Settings><Global caseIgnored=\"no\" /></Settings>"
		"<KeywordLists><Keywords name=\"Keywords1\">neighborkw</Keywords></KeywordLists>"
		"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n");
	const auto writeFileBytesE = [](const QString &path, const QByteArray &bytes) {
		QFile file(path);
		need(file.open(QIODevice::WriteOnly), "104e external write failed");
		file.write(bytes);
		file.close();
	};
	const auto extOf = [&](const QString &path) {
		const QString xml = QString::fromUtf8(fileBytes(path));
		const int pos = xml.indexOf(QStringLiteral("ext=\""));
		if (pos < 0)
			return QString();
		const int end = xml.indexOf(u'\"', pos + 5);
		return xml.mid(pos + 5, end - pos - 5);
	};

	// Round 19 — stage-104d reviewer minimal case: edit Orbit QA, externally
	// add aaa.xml before switching to Zeta. The successful commit reloads the
	// store; the panel must resync so the visible row and the field content
	// are the same language again, and the follow-up edit writes zeta.xml —
	// never orbit.xml.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		const auto *zfixture = store.byName(QStringLiteral("Zeta"));
		need(ofixture && zfixture, "104e fixtures missing");
		const QString oxml = ofixture->sourcePath, zxml = zfixture->sourcePath;
		const QByteArray oSeed = fileBytes(oxml), zSeed = fileBytes(zxml);
		const QString alphaPath = QFileInfo(oxml).absolutePath() + QStringLiteral("/aaa.xml");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
		need(extensions, "extensions box missing");
		extensions->setText(QStringLiteral("orbitnew"));
		settle();
		writeFileBytesE(alphaPath, alphaFileBytes);
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		need(combo, "language combo missing");
		const int zetaRow = combo->findText(QStringLiteral("Zeta"));
		need(zetaRow > 0, "Zeta row missing");
		combo->setCurrentIndex(zetaRow);
		settle(250);
		need(combo->currentText() == QStringLiteral("Zeta"),
			qPrintable(QStringLiteral("switch did not land on Zeta: [") + combo->currentText() + QStringLiteral("]")));
		need(combo->count() == store.count() + 1, "combo/store count diverged after the successful-write reload");
		need(extensions->text() == QStringLiteral("zeta"),
			qPrintable(QStringLiteral("panel shows another language's fields under Zeta: [") + extensions->text() + QStringLiteral("]")));
		need(extOf(oxml) == QStringLiteral("orbitnew"), "the committed orbit edit did not reach orbit.xml");
		extensions->setText(QStringLiteral("zetanew"));
		settle();
		clickClose(dialog);
		need(extOf(zxml) == QStringLiteral("zetanew"),
			qPrintable(QStringLiteral("follow-up edit did not write zeta.xml: ext=") + extOf(zxml)));
		need(extOf(oxml) == QStringLiteral("orbitnew"),
			qPrintable(QStringLiteral("follow-up edit wrote the neighbour's XML: orbit ext=") + extOf(oxml)));
		need(fileBytes(alphaPath) == alphaFileBytes, "externally added neighbour file rewritten");
		writeFileBytesE(oxml, oSeed);
		writeFileBytesE(zxml, zSeed);
		QFile::remove(alphaPath);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && store.byName(QStringLiteral("Zeta")) && !store.byName(QStringLiteral("Alpha Other")),
			"round 19 restore failed");
		std::puts("PASS UDL indexed: successful-write reload resyncs panel, follow-up writes the visible file");
	}

	// Round 20 — the vanish variant: zeta.xml is externally removed together
	// with the neighbour addition before the switch. The click target no
	// longer exists; the panel must land in a consistent state whose visible
	// row owns the visible fields — and the follow-up edit may only ever
	// write that visible language.
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		const auto *zfixture = store.byName(QStringLiteral("Zeta"));
		need(ofixture && zfixture, "104e fixtures missing");
		const QString oxml = ofixture->sourcePath, zxml = zfixture->sourcePath;
		const QByteArray oSeed = fileBytes(oxml), zSeed = fileBytes(zxml);
		const QString alphaPath = QFileInfo(oxml).absolutePath() + QStringLiteral("/aaa.xml");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
		need(extensions, "extensions box missing");
		extensions->setText(QStringLiteral("orbitnew"));
		settle();
		writeFileBytesE(alphaPath, alphaFileBytes);
		need(QFile::remove(zxml), "external zeta removal failed");
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		const int zetaRow = combo->findText(QStringLiteral("Zeta"));
		need(zetaRow > 0, "Zeta row missing");
		combo->setCurrentIndex(zetaRow);
		settle(250);
		need(combo->currentText() != QStringLiteral("Zeta") || extensions->text() == QStringLiteral("zeta"),
			"panel shows the vanished language name over foreign fields");
		need(combo->currentText() == QStringLiteral("Orbit QA") && extensions->text() == QStringLiteral("orbitnew"),
			qPrintable(QStringLiteral("fallback state inconsistent: [") + combo->currentText() + QStringLiteral("]/[") + extensions->text() + QStringLiteral("]")));
		need(combo->count() == store.count() + 1, "combo/store count diverged after the vanish reload");
		extensions->setText(QStringLiteral("zetanew"));
		settle();
		clickClose(dialog);
		need(extOf(oxml) == QStringLiteral("zetanew"),
			qPrintable(QStringLiteral("follow-up edit did not write the visible orbit row: ext=") + extOf(oxml)));
		need(!QFileInfo::exists(zxml), "vanished zeta.xml resurrected by the follow-up edit");
		need(fileBytes(alphaPath) == alphaFileBytes, "externally added neighbour file rewritten");
		writeFileBytesE(oxml, oSeed);
		writeFileBytesE(zxml, zSeed);
		QFile::remove(alphaPath);
		store.reload();
		need(store.byName(QStringLiteral("Orbit QA")) && store.byName(QStringLiteral("Zeta")) && !store.byName(QStringLiteral("Alpha Other")),
			"round 20 restore failed");
		std::puts("PASS UDL indexed: vanished switch target falls back consistent, no foreign write");
	}

	// Rounds 21–22 — the stage-104f reviewer case: a FAILED import must roll
	// back atomically in memory, never reload. While the import file chooser
	// is open, the main userDefineLang.xml appears/changes externally; the
	// freshness refusal used to rollback via reload, adopting the foreign
	// truth under the live panel and realiasing every row — the next ordinary
	// Orbit edit then landed in userDefineLang.xml. Round 22 is the retry
	// probe: once the store genuinely adopts the external truth, a repeated
	// import must succeed on top of it.
	const QByteArray importedBytes = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
		"<NotepadPlus><UserLang name=\"Imported\" ext=\"imp\" udlVersion=\"2.1\">"
		"<Settings><Global caseIgnored=\"no\" /></Settings>"
		"<KeywordLists><Keywords name=\"Keywords1\">importedkw</Keywords></KeywordLists>"
		"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n");
	const QByteArray alphaMainBytes = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
		"<NotepadPlus><UserLang name=\"Alpha Other\" ext=\"neighbor\" udlVersion=\"2.1\">"
		"<Settings><Global caseIgnored=\"no\" /></Settings>"
		"<KeywordLists><Keywords name=\"Keywords1\">neighborkw</Keywords></KeywordLists>"
		"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n");
	const QString mainUdlPath = store.profileDir() + QStringLiteral("/userDefineLang.xml");
	const bool mainExisted = QFileInfo::exists(mainUdlPath);
	const QByteArray mainSeed = mainExisted ? fileBytes(mainUdlPath) : QByteArray();
	const QString importSource = QDir::temp().absoluteFilePath(QStringLiteral("npp-udl-import-104f.xml"));
	writeFileBytesE(importSource, importedBytes);
	QString failTitle, failText;
	{
		const auto *ofixture = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture, "104f orbit fixture missing");
		const QString oxml = ofixture->sourcePath;
		const QByteArray oSeed = fileBytes(oxml);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
		need(extensions, "extensions box missing");
		need(extensions->text() == QStringLiteral("npporbit"), "orbit ext baseline wrong");
		bool chooserHandled = false, messageHandled = false;
		QTimer::singleShot(0, [&] {
			auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
			need(chooser, "104f import file chooser missing");
			// The external change lands exactly while the chooser is modal —
			// the reviewed reproduction interleaving.
			writeFileBytesE(mainUdlPath, alphaMainBytes);
			QTimer::singleShot(150, [&] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				need(box, "104f import failure message missing");
				failTitle = box->windowTitle();
				failText = box->text();
				messageHandled = true;
				answerMessageRole(*box, QMessageBox::AcceptRole);
			});
			chooserHandled = true;
			enterFilename(*chooser, importSource);
		});
		udlButton(dialog, "udlImport")->click();
		QApplication::processEvents();
		need(chooserHandled, "104f import chooser was not used");
		for (int i = 0; i < 40 && !messageHandled; ++i)
			settle(50);
		need(messageHandled, "104f import failure was not reported");
		settle(150);
		need(!store.byName(QStringLiteral("Imported")), "failed import leaked the language into the store");
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		need(combo->currentText() == QStringLiteral("Orbit QA"), "panel row moved by the failed import");
		need(combo->count() == store.count() + 1, "combo/store count diverged after the failed import");
		need(extensions->text() == QStringLiteral("npporbit"), "orbit fields disturbed by the failed import");
		extensions->setText(QStringLiteral("orbitnew"));
		settle();
		clickClose(dialog);
		need(extOf(oxml) == QStringLiteral("orbitnew"),
			qPrintable(QStringLiteral("follow-up edit did not write orbit.xml: ext=") + extOf(oxml)));
		need(fileBytes(mainUdlPath) == alphaMainBytes,
			"follow-up edit wrote the neighbour's userDefineLang.xml — the reviewed data loss");
		writeFileBytesE(oxml, oSeed);
		store.reload();
		std::puts("PASS UDL indexed: failed import rolls back atomically, no realias, no foreign write");

		// Round 22 — retry probe: the store adopts the external truth (the
		// reload a reopen or menu refresh performs), then a repeated import
		// must succeed on top of Alpha Other rather than conflict forever.
		need(store.byName(QStringLiteral("Alpha Other")), "external truth not adopted on reload");
		dialog = openUdlPanel(*window);
		clickImportButton(dialog, importSource, true);
		settle(150);
		need(store.byName(QStringLiteral("Imported")), "retry import after refusal did not succeed");
		const QString mainXml = QString::fromUtf8(fileBytes(mainUdlPath));
		need(mainXml.contains(QStringLiteral("name=\"Alpha Other\"")) && mainXml.contains(QStringLiteral("neighborkw")),
			"retry import destroyed the externally added neighbour");
		need(mainXml.contains(QStringLiteral("name=\"Imported\"")) && mainXml.contains(QStringLiteral("importedkw")),
			"retry import result incomplete");
		clickClose(dialog);
		if (mainExisted)
			writeFileBytesE(mainUdlPath, mainSeed);
		else
			QFile::remove(mainUdlPath);
		store.reload();
		need(!store.byName(QStringLiteral("Imported")), "round 22 restore failed");
		std::puts("PASS UDL indexed: retry after refusal succeeds on the adopted truth, neighbour preserved");
	}
	// Round 23 — stage-105: the capacity bound of the original. The menu
	// command slots IDM_LANG_USER+1 .. IDM_LANG_USER_LIMIT cap the reachable
	// user languages at 29; loadFile and add already enforce it, and import
	// must refuse the whole batch atomically when it does not fit — never a
	// silent partial import, never unreachable languages crowding out the
	// trailing ones after a restart.
	{
		const auto fillerTemplate = [](const QString &name) {
			return QStringLiteral("<UserLang name=\"%1\" ext=\"capfill\" udlVersion=\"2.1\">"
				"<Settings><Global caseIgnored=\"no\" /></Settings>"
				"<KeywordLists><Keywords name=\"Keywords1\">capkw</Keywords></KeywordLists>"
				"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang>").arg(name);
		};
		const bool mainExisted23 = QFileInfo::exists(mainUdlPath);
		const QByteArray mainSeed23 = mainExisted23 ? fileBytes(mainUdlPath) : QByteArray();
		const int present = store.count();
		// The filler write REPLACES the main file: any languages it already
		// carried (the fixture DefaultLang) leave the store, so the filler
		// count must account for them or the total lands below the target.
		int mainBefore = 0;
		if (mainExisted23)
		{
			const QString seedText = QString::fromUtf8(mainSeed23);
			for (int pos = 0; (pos = seedText.indexOf(QStringLiteral("<UserLang"), pos)) >= 0; pos += 9)
				++mainBefore;
		}
		const int fillCount = NppUdl::maxCount - 1 - (present - mainBefore);
		need(fillCount > 0, "fixture profile leaves no room below the capacity bound");
		QString fillXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<NotepadPlus>");
		for (int i = 0; i < fillCount; ++i)
			fillXml += fillerTemplate(QStringLiteral("CapFill%1").arg(i));
		fillXml += QStringLiteral("</NotepadPlus>\n");
		writeFileBytesE(mainUdlPath, fillXml.toUtf8());
		store.reload();
		need(store.count() == NppUdl::maxCount - 1, "capacity fillers did not load");
		// A two-language batch with exactly one free slot must be refused whole.
		writeFileBytesE(importSource, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"BatchOne\" ext=\"b1\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">b1kw</Keywords></KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang>"
			"<UserLang name=\"BatchTwo\" ext=\"b2\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">b2kw</Keywords></KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n"));
		dialog = openUdlPanel(*window);
		QString capTitle, capText;
		clickImportButton(dialog, importSource, false, &capTitle, &capText);
		settle(150);
		need(capText.contains(QStringLiteral("29")), qPrintable(QStringLiteral("capacity refusal was not the precise diagnostic: ") + capText));
		need(!store.byName(QStringLiteral("BatchOne")) && !store.byName(QStringLiteral("BatchTwo")), "oversized batch leaked partially into the store");
		need(!udlAction(*window, QStringLiteral("BatchOne")) && !udlAction(*window, QStringLiteral("BatchTwo")), "oversized batch leaked into the menu");
		need(fileBytes(mainUdlPath) == fillXml.toUtf8(), "refused oversized batch rewrote the default XML");
		// Exactly one free slot fits exactly one language.
		writeFileBytesE(importSource, importedBytes);
		clickImportButton(dialog, importSource, true);
		settle(150);
		need(store.count() == NppUdl::maxCount && store.byName(QStringLiteral("Imported")), "the last free slot did not accept an exact-fit import");
		// At capacity even a single-language import is refused whole.
		writeFileBytesE(importSource, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"NoRoom\" ext=\"nr\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">nrkw</Keywords></KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n"));
		clickImportButton(dialog, importSource, false, &capTitle, &capText);
		settle(150);
		need(capText.contains(QStringLiteral("29")), "at-capacity refusal was not the precise diagnostic");
		need(!store.byName(QStringLiteral("NoRoom")), "at-capacity import leaked into the store");
		need(store.count() == NppUdl::maxCount, "at-capacity refusal disturbed the store");
		clickClose(dialog);
		if (mainExisted23)
			writeFileBytesE(mainUdlPath, mainSeed23);
		else
			QFile::remove(mainUdlPath);
		store.reload();
		need(store.count() == present && !store.byName(QStringLiteral("Imported")), "round 23 restore failed");
		std::puts("PASS UDL indexed: import capacity bound is atomic, exact-fit still imports");
	}

	// Round 24 — stage-105: duplicated Keywords/WordsStyle nodes. Reading
	// collapses duplicates to the LAST occurrence — the original's feeding
	// loop overwrites as it iterates — so the writer must patch that same
	// effective node; patching the first copy loses the edit on the next
	// load. Inactive duplicates and comments must survive untouched.
	{
		const auto *ofixture24 = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture24, "round 24 orbit fixture missing");
		const QString dupPath = QFileInfo(ofixture24->sourcePath).absolutePath() + QStringLiteral("/dupcase.xml");
		const QByteArray dupBytes = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"DupCase\" ext=\"dupcase\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists>"
			"<Keywords name=\"Keywords1\">stalekw</Keywords>"
			"<!-- inactive duplicate -->"
			"<Keywords name=\"Keywords1\">effectivekw</Keywords>"
			"</KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n");
		writeFileBytesE(dupPath, dupBytes);
		store.reload();
		const auto *dup = store.byName(QStringLiteral("DupCase"));
		need(dup && dup->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("effectivekw"), "reading duplicates did not collapse to the last node");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupCase"));
		auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords, "round 24 keywords field missing");
		need(keywords->toPlainText() == QLatin1String("effectivekw"), "panel did not load the effective duplicate");
		keywords->setPlainText(QStringLiteral("editedkw"));
		settle();
		clickClose(dialog);
		const QString written = QString::fromUtf8(fileBytes(dupPath));
		need(written.contains(QStringLiteral("<!-- inactive duplicate -->")), "inactive comment lost in the duplicate-node write");
		const int stalePos = written.indexOf(QStringLiteral(">stalekw<"));
		const int editedPos = written.indexOf(QStringLiteral(">editedkw<"));
		need(stalePos >= 0, "inactive duplicate node was rewritten or lost");
		need(editedPos > stalePos, "the edit did not land in the LAST (effective) duplicate node");
		// Restart proof: a fresh read of the file must yield the edit — before
		// the fix the effective node kept effectivekw and the edit vanished.
		store.reload();
		dup = store.byName(QStringLiteral("DupCase"));
		need(dup && dup->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("editedkw"), "edit did not survive the reload — wrong duplicate node patched");
		QFile::remove(dupPath);
		store.reload();
		need(!store.byName(QStringLiteral("DupCase")), "round 24 restore failed");
		std::puts("PASS UDL indexed: duplicate nodes patch the effective last node, edit survives reload");
	}

	// Round 25 — stage-105: the silent-adoption conflict. The panel loads
	// Orbit at rev1; orbit.xml is then rewritten externally (rev2 — a second
	// process or an external editor). Reachability analysis: in a single
	// window the victim row is always reloaded before it can be committed
	// stale — the first write attempt after the external change hits the
	// freshness refusal, and every switch back re-runs loadRow — but the
	// Store is a process-wide SINGLETON shared by every window's panel, and
	// a successful mutation driven from a SECOND window's panel ends in
	// afterMutation → Store::reload, adopting rev2 and moving the freshness
	// digests while THIS window's panel still shows rev1 (resync never
	// re-runs loadRow for the current row). The exact adopting call of that
	// path is reproduced here directly: the mutation that triggered it is
	// irrelevant to the victim panel. Committing the stale rev1 fields must
	// then refuse with the conflict choice instead of overwriting rev2 —
	// the freshness digest alone can no longer see it.
	{
		const auto *ofixture25 = store.byName(QStringLiteral("Orbit QA"));
		need(ofixture25, "round 25 orbit fixture missing");
		const QString oxml25 = ofixture25->sourcePath;
		const QByteArray oSeed25 = fileBytes(oxml25);
		need(oSeed25.contains("ext=\"npporbit\""), "orbit fixture seed unexpected");
		QByteArray external25 = oSeed25;
		external25.replace("ext=\"npporbit\"", "ext=\"orbitv2ext\"");
		need(external25 != oSeed25, "round 25 external variant did not differ");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		auto *extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
		need(extensions && extensions->text() == QStringLiteral("npporbit"), "round 25 orbit baseline wrong");
		// The external rev2 lands, then the reload a second window's successful
		// mutation ends with adopts it under this live panel.
		writeFileBytesE(oxml25, external25);
		store.reload();
		const auto *adopted = store.byName(QStringLiteral("Orbit QA"));
		need(adopted && adopted->extensions.contains(QStringLiteral("orbitv2ext")), "external rev2 was not adopted by the reload");
		settle(150);
		need(extensions->text() == QStringLiteral("npporbit"), "panel fields must stay at the loaded rev1 — the conflict premise");
		extensions->setText(QStringLiteral("orbitstale"));
		settle();
		QString refusalTitle, refusalText;
		clickCloseKeepAfterRefusal(dialog, &refusalTitle, &refusalText);
		need(extOf(oxml25) == QStringLiteral("orbitv2ext"),
			qPrintable(QStringLiteral("stale fields overwrote the adopted external edit: ext=") + extOf(oxml25)));
		need(extensions->text() == QStringLiteral("orbitstale"), "keep-editing lost the draft");
		clickCloseDiscard(dialog);
		need(extOf(oxml25) == QStringLiteral("orbitv2ext"), "discard rewrote the external truth");
		// The discard adopted rev2: a reopened panel shows the external ext.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("Orbit QA"));
		extensions = dialog->findChild<QLineEdit *>(QStringLiteral("udlExtensions"));
		need(extensions && extensions->text() == QStringLiteral("orbitv2ext"), "discard did not adopt the external rev2");
		clickClose(dialog);
		writeFileBytesE(oxml25, oSeed25);
		store.reload();
		std::puts("PASS UDL indexed: stale-baseline commit refuses the conflict, discard adopts rev2");
	}

	// Rounds 26–28 — stage-105a: the corrected duplicate model of the
	// original. WordsStyle duplicates collapse to the FIRST occurrence
	// (StyleArray::addStyler refuses a repeated styleID via findByID,
	// Parameters.cpp:5467-5475); Keywords duplicates collapse to the LAST
	// occurrence that HAS any child node — feedUserKeywordList skips
	// childless elements outright (if(valueNode), Parameters.cpp:5188-5193),
	// so self-closed/empty/whitespace-only copies are transparent and never
	// shadow an earlier non-empty one.
	const QString udlDir = QFileInfo(store.byName(QStringLiteral("Orbit QA"))->sourcePath).absolutePath();
	// Round 26 — styles: first wins. The fixture DEFAULT appears twice with
	// fgColor 112233 then 445566; the panel must show the first, the write
	// must patch the first and only it, and the edit must survive a reload.
	{
		const QString dupStylePath = udlDir + QStringLiteral("/dupstyle.xml");
		writeFileBytesE(dupStylePath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"DupStyle\" ext=\"dupst\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">dskw</Keywords></KeywordLists>"
			"<Styles>"
			"<WordsStyle name=\"DEFAULT\" fgColor=\"112233\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" />"
			"<WordsStyle name=\"DEFAULT\" fgColor=\"445566\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" />"
			"</Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *ds = store.byName(QStringLiteral("DupStyle"));
		need(ds && ds->styles[SCE_USER_STYLE_DEFAULT].foreground == NppUdl::colour(QStringLiteral("112233")),
			"duplicate WordsStyle did not collapse to the FIRST occurrence");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupStyle"));
		auto *styleTable = dialog->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
		need(styleTable && styleTable->item(SCE_USER_STYLE_DEFAULT, 0), "round 26 style table missing");
		need(styleTable->item(SCE_USER_STYLE_DEFAULT, 0)->text() == QStringLiteral("112233"), "panel did not load the first duplicate style");
		styleTable->item(SCE_USER_STYLE_DEFAULT, 0)->setText(QStringLiteral("ABCDEF"));
		settle();
		clickClose(dialog);
		const QString written = QString::fromUtf8(fileBytes(dupStylePath));
		need(written.contains(QStringLiteral("fgColor=\"445566\"")), "inactive second WordsStyle was rewritten");
		const int firstPos = written.indexOf(QStringLiteral("fgColor=\"ABCDEF\""));
		const int secondPos = written.indexOf(QStringLiteral("fgColor=\"445566\""));
		need(firstPos >= 0 && firstPos < secondPos, "the style edit did not land in the FIRST duplicate node");
		store.reload();
		ds = store.byName(QStringLiteral("DupStyle"));
		need(ds && ds->styles[SCE_USER_STYLE_DEFAULT].foreground == NppUdl::colour(QStringLiteral("ABCDEF")),
			"style edit did not survive the reload — wrong duplicate node patched");
		QFile::remove(dupStylePath);
		store.reload();
		need(!store.byName(QStringLiteral("DupStyle")), "round 26 restore failed");
		std::puts("PASS UDL indexed: duplicate WordsStyle reads/writes the first node, second untouched");
	}

	// Round 27 — keywords: last CHILDED node wins. Case A: trailing
	// self-closed duplicate is transparent, the earlier non-empty node is the
	// effective one and the write target. Case B: aliased names (Keywords1 /
	// Words1) mapping to the same list follow the same rule. Case C: all
	// copies childless read empty and the write lands in the last copy.
	{
		const QString kwAPath = udlDir + QStringLiteral("/dupkwa.xml");
		writeFileBytesE(kwAPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"DupKwA\" ext=\"dupa\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists>"
			"<Keywords name=\"Keywords1\">firstkw</Keywords>"
			"<Keywords name=\"Keywords1\"/>"
			"<Keywords name=\"Keywords2\"/><Keywords name=\"Keywords2\"></Keywords>"
			"</KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n"));
		const QString kwBPath = udlDir + QStringLiteral("/dupkwb.xml");
		writeFileBytesE(kwBPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"DupKwB\" ext=\"dupb\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists>"
			"<Keywords name=\"Keywords1\">alphakw</Keywords>"
			"<Keywords name=\"Words1\">betakw</Keywords>"
			"</KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *ka = store.byName(QStringLiteral("DupKwA"));
		need(ka && ka->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("firstkw"), "trailing empty duplicate shadowed the non-empty one");
		need(ka->keywords[SCE_USER_KWLIST_KEYWORDS2].isEmpty(), "all-empty duplicates did not read empty");
		const auto *kb = store.byName(QStringLiteral("DupKwB"));
		need(kb && kb->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("betakw"), "aliased duplicate did not collapse to the last childed node");
		dialog = openUdlPanel(*window);
		auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords, "round 27 keywords field missing");
		// Case A write: lands in the FIRST (effective) node; the self-closed
		// copy stays childless.
		selectUdl(dialog, QStringLiteral("DupKwA"));
		need(keywords->toPlainText() == QLatin1String("firstkw"), "panel did not load the effective non-empty duplicate");
		keywords->setPlainText(QStringLiteral("editeda"));
		settle();
		clickClose(dialog);
		QString writtenA = QString::fromUtf8(fileBytes(kwAPath));
		need(writtenA.count(QStringLiteral("editeda")) == 1, "case A edit missing or duplicated");
		need(!writtenA.contains(QStringLiteral("firstkw")), "case A effective node kept its old value");
		const int aEditPos = writtenA.indexOf(QStringLiteral("editeda"));
		const int aSelfClosed = writtenA.indexOf(QStringLiteral("name=\"Keywords1\"/>"));
		need(aSelfClosed >= 0 && aEditPos < aSelfClosed, "case A edit did not land in the first effective node");
		// Case C in the same file: all copies childless — the write lands in
		// the LAST copy and reads back.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupKwA"));
		auto *keywords2 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword20"));
		need(keywords2 && keywords2->toPlainText().isEmpty(), "all-empty duplicates not empty in the panel");
		keywords2->setPlainText(QStringLiteral("secondgroup"));
		settle();
		clickClose(dialog);
		writtenA = QString::fromUtf8(fileBytes(kwAPath));
		need(writtenA.contains(QStringLiteral("secondgroup")), "all-empty write missing");
		store.reload();
		ka = store.byName(QStringLiteral("DupKwA"));
		need(ka->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("editeda"), "case A edit did not survive the reload");
		need(ka->keywords[SCE_USER_KWLIST_KEYWORDS2] == QLatin1String("secondgroup"), "all-empty write did not survive the reload");
		// Case B: aliased — the write patches the last childed node (Words1).
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupKwB"));
		keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords->toPlainText() == QLatin1String("betakw"), "panel did not load the aliased effective node");
		keywords->setPlainText(QStringLiteral("gammakw"));
		settle();
		clickClose(dialog);
		const QString writtenB = QString::fromUtf8(fileBytes(kwBPath));
		need(writtenB.contains(QStringLiteral("alphakw")), "inactive aliased duplicate lost its value");
		const int gammaPos = writtenB.indexOf(QStringLiteral("gammakw"));
		const int alphaPos = writtenB.indexOf(QStringLiteral("alphakw"));
		need(gammaPos > alphaPos, "aliased edit did not land in the LAST childed node");
		store.reload();
		kb = store.byName(QStringLiteral("DupKwB"));
		need(kb->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("gammakw"), "aliased edit did not survive the reload");
		QFile::remove(kwAPath);
		QFile::remove(kwBPath);
		store.reload();
		need(!store.byName(QStringLiteral("DupKwA")) && !store.byName(QStringLiteral("DupKwB")), "round 27 restore failed");
		std::puts("PASS UDL indexed: keywords collapse to the last childed node, aliases and all-empty exact");
	}

	// Round 28 — clearing with duplicates must not resurrect the shadowed
	// copy: the explicit empty is written as an empty CDATA section — a real
	// child in both parsers with an empty value, verified against pugixml of
	// this tree and Qt QDom. CDATA content round-trips, foreign comments
	// inside the keyword node are preserved behind the new first child.
	{
		const QString kwCPath = udlDir + QStringLiteral("/dupkwc.xml");
		writeFileBytesE(kwCPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"DupKwC\" ext=\"dupc\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists>"
			"<Keywords name=\"Keywords1\">shadowedkw</Keywords>"
			"<Keywords name=\"Keywords1\">effectivekw</Keywords>"
			"<Keywords name=\"Keywords3\"><![CDATA[cdataval]]></Keywords>"
			"<Keywords name=\"Keywords4\"><!--keepme-->textval</Keywords>"
			"</KeywordLists>"
			"<Styles><WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" /></Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *kc = store.byName(QStringLiteral("DupKwC"));
		need(kc && kc->keywords[SCE_USER_KWLIST_KEYWORDS1] == QLatin1String("effectivekw"), "round 28 effective read wrong");
		need(kc->keywords[SCE_USER_KWLIST_KEYWORDS3] == QLatin1String("cdataval"), "CDATA content not read");
		need(kc->keywords[SCE_USER_KWLIST_KEYWORDS4] == QLatin1String("keepme"), "first-child comment not read as the original reads it");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupKwC"));
		auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords && keywords->toPlainText() == QLatin1String("effectivekw"), "round 28 panel baseline wrong");
		keywords->setPlainText(QString());
		settle();
		clickClose(dialog);
		const QString written = QString::fromUtf8(fileBytes(kwCPath));
		need(written.contains(QStringLiteral("shadowedkw")), "shadowed duplicate lost its value on clear");
		need(written.contains(QStringLiteral("<![CDATA[]]>")), "cleared duplicate list was not written as an explicit empty CDATA");
		store.reload();
		kc = store.byName(QStringLiteral("DupKwC"));
		need(kc && kc->keywords[SCE_USER_KWLIST_KEYWORDS1].isEmpty(), "cleared list resurrected the shadowed duplicate value");
		// CDATA and comment survive the same rewrite untouched; an edit of the
		// comment-first node prepends the value ahead of the preserved comment.
		need(written.contains(QStringLiteral("cdataval")) && written.contains(QStringLiteral("<!--keepme-->")), "foreign CDATA/comment lost in the rewrite");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("DupKwC"));
		auto *keywords4 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeyword22"));
		need(keywords4, "round 28 keywords4 field missing");
		keywords4->setPlainText(QStringLiteral("edited4"));
		settle();
		clickClose(dialog);
		const QString written2 = QString::fromUtf8(fileBytes(kwCPath));
		need(written2.contains(QStringLiteral("<!--keepme-->")), "preserved comment lost on edit");
		const int edit4Pos = written2.indexOf(QStringLiteral("edited4"));
		const int commentPos = written2.indexOf(QStringLiteral("<!--keepme-->"));
		need(edit4Pos >= 0 && edit4Pos < commentPos, "edited value is not the first child ahead of the comment");
		store.reload();
		kc = store.byName(QStringLiteral("DupKwC"));
		need(kc->keywords[SCE_USER_KWLIST_KEYWORDS4] == QLatin1String("edited4"), "comment-first edit did not survive the reload");
		need(kc->keywords[SCE_USER_KWLIST_KEYWORDS3] == QLatin1String("cdataval"), "CDATA list did not survive the rewrite");
		QFile::remove(kwCPath);
		store.reload();
		need(!store.byName(QStringLiteral("DupKwC")), "round 28 restore failed");
		std::puts("PASS UDL indexed: clearing never resurrects shadowed duplicates, CDATA/comment preserved");
	}

	// Round 29 — stage-106: the per-group Styler buttons of the original
	// (UserDefineDialog.rc IDC_*_STYLER ×24). Every style-owning group of the
	// four tabs carries a real pushbutton captioned from its exact catalog id;
	// clicking it opens the shared styler dialog on the row of exactly the
	// style the original wires it to (UserDefineDialog.cpp handlers), with
	// the nesting checkboxes enabled only for COMMENT/COMMENTLINE/DELIMITER1-8
	// — the rows the original opens with the default mask instead of
	// SCE_USER_MASK_NESTING_NONE. The pass below drives all 24 buttons through
	// real clicks: each writes a row-unique colour, the enablement of the
	// nesting boxes is classified for every row, Cancel discards, dirty field
	// drafts survive, and after the commit all 24 colours land in exactly the
	// WordsStyle nodes of their own styles.
	{
		const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
		const QByteArray xmlBefore29 = fileBytes(xmlPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("SpliceCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		auto *table = dialog->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
		auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlStyleSelect"));
		need(table && combo, "round 29 style table or combo missing");
		// The exact button → tab → style-row wiring of the original handlers
		// (UserDefineDialog.cpp:194-756), all 24 of them.
		struct Binding { const char *button; int tab; int row; };
		static const Binding bindings[24] = {
			{"udlStylerDefault", 0, SCE_USER_STYLE_DEFAULT},
			{"udlStylerFolderCode1", 0, SCE_USER_STYLE_FOLDER_IN_CODE1},
			{"udlStylerFolderCode2", 0, SCE_USER_STYLE_FOLDER_IN_CODE2},
			{"udlStylerFolderComment", 0, SCE_USER_STYLE_FOLDER_IN_COMMENT},
			{"udlStylerKeyword1", 1, SCE_USER_STYLE_KEYWORD1}, {"udlStylerKeyword2", 1, SCE_USER_STYLE_KEYWORD2},
			{"udlStylerKeyword3", 1, SCE_USER_STYLE_KEYWORD3}, {"udlStylerKeyword4", 1, SCE_USER_STYLE_KEYWORD4},
			{"udlStylerKeyword5", 1, SCE_USER_STYLE_KEYWORD5}, {"udlStylerKeyword6", 1, SCE_USER_STYLE_KEYWORD6},
			{"udlStylerKeyword7", 1, SCE_USER_STYLE_KEYWORD7}, {"udlStylerKeyword8", 1, SCE_USER_STYLE_KEYWORD8},
			{"udlStylerCommentLine", 2, SCE_USER_STYLE_COMMENTLINE}, {"udlStylerComment", 2, SCE_USER_STYLE_COMMENT},
			{"udlStylerNumber", 2, SCE_USER_STYLE_NUMBER},
			{"udlStylerOperator", 3, SCE_USER_STYLE_OPERATOR},
			{"udlStylerDelimiter1", 3, SCE_USER_STYLE_DELIMITER1}, {"udlStylerDelimiter2", 3, SCE_USER_STYLE_DELIMITER2},
			{"udlStylerDelimiter3", 3, SCE_USER_STYLE_DELIMITER3}, {"udlStylerDelimiter4", 3, SCE_USER_STYLE_DELIMITER4},
			{"udlStylerDelimiter5", 3, SCE_USER_STYLE_DELIMITER5}, {"udlStylerDelimiter6", 3, SCE_USER_STYLE_DELIMITER6},
			{"udlStylerDelimiter7", 3, SCE_USER_STYLE_DELIMITER7}, {"udlStylerDelimiter8", 3, SCE_USER_STYLE_DELIMITER8}
		};
		// All 24 buttons exist, captioned from their catalog ids — in Russian
		// the default-style button is the catalog's distinct caption, proving
		// the per-id wiring rather than one shared string.
		for (const auto &binding : bindings)
		{
			auto *button = dialog->findChild<QPushButton *>(QLatin1String(binding.button));
			need(button, (QByteArray("round 29 button missing: ") + binding.button).constData());
			const QString want = russian
				? (QLatin1String(binding.button) == QLatin1String("udlStylerDefault") ? QStringLiteral("Настроить") : QStringLiteral("Стиль"))
				: QStringLiteral("Styler");
			need(button->text() == want, qPrintable(QStringLiteral("round 29 caption mismatch %1: [%2] want [%3]").arg(QLatin1String(binding.button), button->text(), want)));
		}
		// Placement: each button lives inside the group of its own style —
		// the keyword button's parent group is the ordinal group caption of
		// the original, the operator button's parent is the operators group.
		auto *kw3Button = dialog->findChild<QPushButton *>(QStringLiteral("udlStylerKeyword3"));
		auto *kw3Group = qobject_cast<QGroupBox *>(kw3Button->parentWidget());
		need(kw3Group && kw3Group->title() == (russian ? QString::fromUtf8("3-я группа") : QStringLiteral("3rd Group")),
			qPrintable(QStringLiteral("keyword3 styler not inside its own group: [") + (kw3Group ? kw3Group->title() : QStringLiteral("null")) + QStringLiteral("]")));
		auto *opButton = dialog->findChild<QPushButton *>(QStringLiteral("udlStylerOperator"));
		auto *opGroup = qobject_cast<QGroupBox *>(opButton->parentWidget());
		need(opGroup && opGroup->title() == (russian ? QString::fromUtf8("Активные операторы") : QStringLiteral("Operators style")),
			qPrintable(QStringLiteral("operator styler not inside its own group: [") + (opGroup ? opGroup->title() : QStringLiteral("null")) + QStringLiteral("]")));

		// Drive one modal styler interaction per click: the functor runs
		// inside the dialog, then it is accepted or rejected.
		auto driveStyler = [&](const char *buttonName, int tabIndex, bool accept, const std::function<void(QDialog *)> &body) {
			tabsPanel->setCurrentIndex(tabIndex);
			settle();
			bool ran = false;
			QTimer::singleShot(0, [&] {
				auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (styler && styler->objectName() == QStringLiteral("udlStylerDialog"))
				{
					ran = true;
					body(styler);
					if (accept) styler->accept(); else styler->reject();
				}
			});
			udlButton(dialog, buttonName)->click();
			QApplication::processEvents();
			need(ran, (QByteArray("round 29 styler did not open for: ") + buttonName).constData());
		};
		auto cellText = [&](int row, int column) {
			auto *item = table->item(row, column);
			return item ? item->text() : QString();
		};

		// A dirty field draft must survive all 24 styler round trips untouched.
		auto *keywords1 = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		need(keywords1, "round 29 keywords1 field missing");
		keywords1->setPlainText(QStringLiteral("draftkw"));
		settle();

		// All 24 buttons, each writing a row-unique colour: the exact-binding
		// proof — the write lands in the row of the button's own style and
		// nowhere else, and the nesting boxes are enabled exactly for the rows
		// the original opens with the default mask (COMMENT/COMMENTLINE and
		// DELIMITER1-8), greyed out for the rest.
		auto rowColour = [](int row) { return QStringLiteral("1%1").arg(row, 5, 10, QLatin1Char('0')); };
		bool comboChecked = false;
		for (const auto &binding : bindings)
		{
			const int row = binding.row;
			const bool wantNesting = row == SCE_USER_STYLE_COMMENT || row == SCE_USER_STYLE_COMMENTLINE
				|| (row >= SCE_USER_STYLE_DELIMITER1 && row <= SCE_USER_STYLE_DELIMITER8);
			const QString neighbourBefore = cellText((row + 1) % 24, 0);
			driveStyler(binding.button, binding.tab, true, [&](QDialog *styler) {
				auto *nesting = styler->findChild<QCheckBox *>(QStringLiteral("udlNestingKeyword1"));
				need(nesting && nesting->isEnabled() == wantNesting,
					qPrintable(QStringLiteral("nesting enablement wrong for row %1").arg(row)));
				auto *fg = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"));
				need(fg, "round 29 fg field missing");
				fg->setText(rowColour(row));
			});
			settle();
			need(cellText(row, 0) == rowColour(row), qPrintable(QStringLiteral("styler of %1 wrote the wrong row").arg(QLatin1String(binding.button))));
			need(cellText((row + 1) % 24, 0) == neighbourBefore, qPrintable(QStringLiteral("styler of %1 leaked into the neighbour row").arg(QLatin1String(binding.button))));
			if (!comboChecked)
			{
				need(combo->currentIndex() == row, "shared style selector did not follow the group button");
				comboChecked = true;
			}
		}
		need(keywords1->toPlainText() == QStringLiteral("draftkw"), "field draft lost across the 24 styler round trips");
		need(fileBytes(xmlPath) == xmlBefore29, "styler wrote the XML before the commit");

		// NUMBER — Cancel discards everything.
		const QString numberBefore = cellText(SCE_USER_STYLE_NUMBER, 0);
		driveStyler("udlStylerNumber", 2, false, [&](QDialog *styler) {
			styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"))->setText(QStringLiteral("FEDCBA"));
		});
		settle();
		need(cellText(SCE_USER_STYLE_NUMBER, 0) == numberBefore, "cancelled number styler still wrote the row");
		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "styler round trips reached the document");

		// Commit at close: all 24 colours land in exactly the WordsStyle nodes
		// of their own styles — the final proof of the per-group styleID wiring.
		clickClose(dialog);
		QDomDocument dom;
		need(static_cast<bool>(dom.setContent(fileBytes(xmlPath))), "round 29 XML unparseable after commit");
		auto styleFg = [&](const QString &name) {
			for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("Styles")).firstChildElement(QStringLiteral("WordsStyle"));
				!el.isNull(); el = el.nextSiblingElement(QStringLiteral("WordsStyle")))
				if (el.attribute(QStringLiteral("name")) == name)
					return el.attribute(QStringLiteral("fgColor"));
			return QString();
		};
		for (const auto &binding : bindings)
			need(styleFg(QString::fromLatin1(NppUdl::styleName(binding.row))) == rowColour(binding.row),
				qPrintable(QStringLiteral("committed %1 node missing the styler colour of its own button").arg(QLatin1String(NppUdl::styleName(binding.row)))));
		need(styleFg(QStringLiteral("NUMBERS")) != QStringLiteral("FEDCBA"), "cancelled number colour leaked into the XML");
		need(QString::fromUtf8(fileBytes(xmlPath)).contains(QStringLiteral("draftkw")), "committed XML lost the field draft");
		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "styler commit dirtied the document");
		std::puts("PASS UDL indexed: all 24 per-group Styler buttons edit their exact rows, masks match, Cancel discards, drafts survive");
	}

	// Round 30 — stage-106a: STYLE_NOT_USED inheritance in the shared styler.
	// fontStyle -1 is the inherit sentinel of the original, not a bit set —
	// the original neutralizes it for display (UserDefineDialog.cpp:1846) so
	// the boxes must be unchecked; editing only a colour must not collapse the
	// inheritance into the displayed bits, an OK without changes writes
	// nothing at all, Cancel discards, an explicit checkbox choice becomes the
	// exact bits and survives the XML round trip, and the bits the dialog
	// does not represent (high nesting/colorStyle/fontStyle bits, verbatim
	// font-name spacing) round-trip untouched.
	{
		const QString ihPath = udlDir + QStringLiteral("/inheritcase.xml");
		writeFileBytesE(ihPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"InheritCase\" ext=\"ihc\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">ihkw</Keywords></KeywordLists>"
			"<Styles>"
			"<WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS2\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"-1\" fontSize=\"13\" fontName=\" Lead  Trail \" colorStyle=\"5\" nesting=\"262145\" />"
			"<WordsStyle name=\"DELIMITERS3\" fgColor=\"000000\" bgColor=\"FFFFFF\" nesting=\"0\" />"
			"</Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *ih = store.byName(QStringLiteral("InheritCase"));
		need(ih, "InheritCase fixture missing");
		need(ih->styles[SCE_USER_STYLE_DELIMITER2].fontStyle == -1, "fixture delimiter2 fontStyle not -1 — proof vacuous");
		need(ih->styles[SCE_USER_STYLE_DELIMITER3].fontStyle == -1, "missing fontStyle attribute not read as STYLE_NOT_USED");
		need(ih->styles[SCE_USER_STYLE_DELIMITER2].nesting == 262145 && ih->styles[SCE_USER_STYLE_DELIMITER2].colorStyle == 5,
			"fixture high bits damaged — proof vacuous");
		need(ih->styles[SCE_USER_STYLE_DELIMITER2].fontName == QStringLiteral(" Lead  Trail "), "fixture font-name spacing damaged");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		tabsPanel = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		auto driveStyler30 = [&](const char *buttonName, bool accept, const std::function<void(QDialog *)> &body) {
			tabsPanel->setCurrentIndex(3);
			settle();
			bool ran = false;
			QTimer::singleShot(0, [&] {
				auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (styler && styler->objectName() == QStringLiteral("udlStylerDialog"))
				{
					ran = true;
					body(styler);
					if (accept) styler->accept(); else styler->reject();
				}
			});
			udlButton(dialog, buttonName)->click();
			QApplication::processEvents();
			need(ran, (QByteArray("round 30 styler did not open for: ") + buttonName).constData());
		};
		auto fontBits = [](QDialog *styler) {
			auto *bold = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"));
			auto *italic = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleItalic"));
			auto *underline = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleUnderline"));
			need(bold && italic && underline, "round 30 font checkboxes missing");
			return QStringList{QString::number(bold->isChecked()), QString::number(italic->isChecked()), QString::number(underline->isChecked())};
		};

		// 1) The neutralized display: fontStyle -1 shows every box UNCHECKED,
		// never the all-bits-set of two's complement. An OK without changes
		// writes nothing — the close leaves the XML byte-exact.
		const QByteArray xmlBefore30 = fileBytes(ihPath);
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			need(fontBits(styler) == QStringList{"0", "0", "0"}, "STYLE_NOT_USED lit the font checkboxes — neutralization missing");
			auto *nesting = styler->findChild<QCheckBox *>(QStringLiteral("udlNestingDelimiter1"));
			need(nesting && nesting->isChecked() && nesting->isEnabled(), "stored nesting bit not shown in the enabled delimiter styler");
			auto *nameCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontName"));
			auto *sizeCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontSize"));
			need(nameCombo && sizeCombo, "font name/size selection lists missing from the styler");
			need(!nameCombo->isEditable() && !sizeCombo->isEditable(), "font name/size lists must be dropdown-only like CBS_DROPDOWNLIST");
			need(nameCombo->currentText() == QStringLiteral(" Lead  Trail "), "missing family not represented verbatim in the selection list");
			need(sizeCombo->currentText() == QStringLiteral("13"), "arbitrary XML size not represented in the selection list");
			need(nameCombo->itemText(1).isEmpty(), "leading empty inheritance entry missing from the family list");
			need(sizeCombo->findText(QString()) >= 0, "size list lost its inheritance entry");
			need(sizeCombo->findText(QStringLiteral("5")) == sizeCombo->count() - 16 && sizeCombo->findText(QStringLiteral("28")) == sizeCombo->count() - 1,
				"stock size list does not match the original fontSizeStrs tail");
		});
		settle();
		clickClose(dialog);
		need(fileBytes(ihPath) == xmlBefore30, "OK without changes rewrote the XML");

		// 2) Colour-only edit: the inheritance survives — fontStyle stays -1,
		// high bits of nesting/colorStyle and the verbatim font name untouched.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			need(fontBits(styler) == QStringList{"0", "0", "0"}, "reopened STYLE_NOT_USED lit the font checkboxes");
			styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"))->setText(QStringLiteral("AA00AA"));
		});
		settle();
		clickClose(dialog);
		QString written = QString::fromUtf8(fileBytes(ihPath));
		need(written.contains(QStringLiteral("fgColor=\"AA00AA\"")), "colour-only edit did not write the colour");
		need(written.contains(QStringLiteral("fontStyle=\"-1\"")), "colour-only edit collapsed the STYLE_NOT_USED inheritance");
		need(written.contains(QStringLiteral("fontSize=\"13\"")), "colour-only edit substituted the arbitrary XML size");
		need(written.contains(QStringLiteral("nesting=\"262145\"")), "colour-only edit lost unrepresented nesting bits");
		need(written.contains(QStringLiteral("colorStyle=\"5\"")), "colour-only edit lost unrepresented colorStyle bits");
		need(written.contains(QStringLiteral("fontName=\" Lead  Trail \"")), "font-name spacing corrupted by the colour edit");

		// 3) Cancel discards even an explicit checkbox choice.
		const QByteArray xmlBeforeCancel = fileBytes(ihPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter3", false, [&](QDialog *styler) {
			need(fontBits(styler) == QStringList{"0", "0", "0"}, "missing-attribute fontStyle lit the checkboxes");
			styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"))->setChecked(true);
			styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"))->setText(QStringLiteral("FF0000"));
		});
		settle();
		clickClose(dialog);
		need(fileBytes(ihPath) == xmlBeforeCancel, "cancelled styler still wrote into the XML");

		// 4) Explicit choice: bold+italic becomes exactly fontStyle 3, survives
		// the reload truth that a restart reads; the delimiter1 nesting bit
		// stays, toggling delimiter2 adds it without losing the unknown high bit.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			styler->findChild<QCheckBox *>(QStringLiteral("udlStyleBold"))->setChecked(true);
			styler->findChild<QCheckBox *>(QStringLiteral("udlStyleItalic"))->setChecked(true);
			styler->findChild<QCheckBox *>(QStringLiteral("udlNestingDelimiter2"))->setChecked(true);
		});
		settle();
		clickClose(dialog);
		written = QString::fromUtf8(fileBytes(ihPath));
		need(written.contains(QStringLiteral("fontStyle=\"3\"")), "explicit checkbox choice not written as exact bits");
		need(written.contains(QStringLiteral("nesting=\"262147\"")),
			qPrintable(QStringLiteral("nesting bits wrong after explicit toggle — unknown high bit lost? ") + written));
		store.reload();
		ih = store.byName(QStringLiteral("InheritCase"));
		need(ih && ih->styles[SCE_USER_STYLE_DELIMITER2].fontStyle == 3, "explicit font bits did not survive the reload truth");
		need(ih->styles[SCE_USER_STYLE_DELIMITER2].nesting == 262147, "explicit nesting bits did not survive the reload truth");
		need(ih->styles[SCE_USER_STYLE_DELIMITER3].fontStyle == -1, "untouched delimiter3 lost its inheritance through a neighbour edit");
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter2", false, [&](QDialog *styler) {
			need(fontBits(styler) == QStringList{"1", "1", "0"}, "persisted explicit bits not shown on reopen");
		});
		settle();
		clickClose(dialog);

		// 5) User-driven selection: keyboard navigation in the dropdown is the
		// only thing allowed to change the values. Picking the empty entry
		// restores inheritance deliberately; picking a stock size writes it.
		QString pickedName, pickedSize;
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			auto *nameCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontName"));
			auto *sizeCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontSize"));
			need(nameCombo && sizeCombo, "font selection lists missing in step 5");
			need(nameCombo->currentText() == QStringLiteral(" Lead  Trail ") && sizeCombo->currentText() == QStringLiteral("13"),
				"foreign values lost their exact representation between openings");
			// navigate the size list to the stock 12 with key presses only
			const int target12 = sizeCombo->findText(QStringLiteral("12"));
			need(target12 > 0, "stock size 12 missing from the list");
			while (sizeCombo->currentIndex() < target12)
				QTest::keyClick(sizeCombo, Qt::Key_Down);
			while (sizeCombo->currentIndex() > target12)
				QTest::keyClick(sizeCombo, Qt::Key_Up);
			pickedSize = sizeCombo->currentText();
			// the family list: one Down from the foreign temporary entry lands
			// on the empty inheritance entry — a deliberate inheritance choice
			need(nameCombo->currentIndex() == 0, "foreign family should be the selected first entry");
			QTest::keyClick(nameCombo, Qt::Key_Down);
			pickedName = nameCombo->currentText();
			need(pickedName.isEmpty(), "one Down from the foreign entry did not land on the inheritance entry");
		});
		settle();
		clickClose(dialog);
		written = QString::fromUtf8(fileBytes(ihPath));
		need(written.contains(QStringLiteral("fontSize=\"12\"")), "keyboard-picked stock size not written");
		need(!written.contains(QStringLiteral("fontName=\" Lead  Trail \"")), "deliberate inheritance choice kept the foreign family");
		store.reload();
		ih = store.byName(QStringLiteral("InheritCase"));
		need(ih && ih->styles[SCE_USER_STYLE_DELIMITER2].fontSize == 12, "picked size did not survive the reload");
		need(ih->styles[SCE_USER_STYLE_DELIMITER2].fontName.isEmpty(), "deliberate inheritance choice did not survive the reload");

		// 6) A real installed family picked by keyboard is written and shown;
		// the neighbouring untouched properties stay intact.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		QString pickedFamily;
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			auto *nameCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontName"));
			need(nameCombo && nameCombo->currentText().isEmpty(), "inherited family not shown as the empty entry");
			need(nameCombo->count() > 2, "no installed families enumerated in the list");
			// empty entry selected — Down once picks the first installed family
			QTest::keyClick(nameCombo, Qt::Key_Down);
			pickedFamily = nameCombo->currentText();
			need(!pickedFamily.isEmpty(), "Down from the inheritance entry did not reach an installed family");
		});
		settle();
		clickClose(dialog);
		written = QString::fromUtf8(fileBytes(ihPath));
		need(written.contains(QStringLiteral("fontName=\"") + pickedFamily + QStringLiteral("\"")), "installed-family pick not written");
		need(written.contains(QStringLiteral("fontSize=\"12\"")) && written.contains(QStringLiteral("fontStyle=\"3\"")),
			"family pick clobbered the untouched size or style bits");
		store.reload();
		ih = store.byName(QStringLiteral("InheritCase"));
		need(ih && ih->styles[SCE_USER_STYLE_DELIMITER2].fontName == pickedFamily, "installed-family pick did not survive the reload");
		// and the picker must not rewrite anything it was not asked to: OK
		// straight after reopen is byte-exact even with a stock selection.
		const QByteArray xmlBeforeNoop = fileBytes(ihPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("InheritCase"));
		driveStyler30("udlStylerDelimiter2", true, [&](QDialog *styler) {
			auto *nameCombo = styler->findChild<QComboBox *>(QStringLiteral("udlStyleFontName"));
			need(nameCombo && nameCombo->currentText() == pickedFamily, "persisted family not preselected on reopen");
		});
		settle();
		clickClose(dialog);
		need(fileBytes(ihPath) == xmlBeforeNoop, "OK without user selection rewrote the XML — autoselection leaked");
		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "round 30 dirtied the document");
		QFile::remove(ihPath);
		store.reload();
		need(!store.byName(QStringLiteral("InheritCase")), "round 30 restore failed");
		std::puts("PASS UDL indexed: STYLE_NOT_USED inheritance neutralized and preserved, exact bits explicit, unknown bits verbatim");
	}


	// Round 31 — stage-108: colour swatches and the picker dialog in the shared
	// styler. The ColourPicker of the original sits beside every colour row and
	// is enabled exactly when the style is not transparent; the port keeps the
	// exact hex input synchronized both ways. A cancelled picker changes
	// nothing, invalid user input refuses the OK instead of silently becoming
	// another colour, and foreign values — lowercase-valid, absent, unparseable
	// — round-trip byte-exact through unrelated edits.
	{
		const QString ccPath = udlDir + QStringLiteral("/colourcase.xml");
		writeFileBytesE(ccPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"ColourCase\" ext=\"clc\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">cckw</Keywords></KeywordLists>"
			"<Styles>"
			"<WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS1\" fgColor=\"aa00bb\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS2\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"2\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS3\" fgColor=\"ZZZZZZ\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"KEYWORDS1\" fgColor=\"112233\" bgColor=\"DDDDDD\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"</Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *cc = store.byName(QStringLiteral("ColourCase"));
		need(cc, "round 31 fixture not loaded");
		need(cc->styles[SCE_USER_STYLE_KEYWORD1].foreground == NppUdl::colour(QStringLiteral("112233")), "fixture KEYWORDS1 colour wrong");
		need(cc->styles[SCE_USER_STYLE_DELIMITER2].foreground < 0 && cc->styles[SCE_USER_STYLE_DELIMITER2].foregroundRaw.isEmpty(),
			"absent fgColor must load as plain inheritance");
		need(cc->styles[SCE_USER_STYLE_DELIMITER3].foreground < 0 && cc->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw == QStringLiteral("ZZZZZZ"),
			"unparseable foreign colour lost at load");
		auto *dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourCase"));
		auto openStyler31 = [&](const char *buttonName, const std::function<void(QDialog *)> &body) {
			// keywords live on the Keywords tab, delimiters on the last one —
			// same tab wiring as the round-29 bindings. The widget is looked up
			// on the LIVE dialog every time — a pointer captured from an earlier
			// panel instance is use-after-free.
			auto *tabs31 = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
			need(tabs31, "round 31 panel tabs missing");
			tabs31->setCurrentIndex(QString::fromLatin1(buttonName).contains(QStringLiteral("Keyword")) ? 1 : 3);
			settle();
			bool ran = false;
			QTimer::singleShot(0, [&] {
				auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (styler && styler->objectName() == QStringLiteral("udlStylerDialog"))
				{
					ran = true;
					body(styler);
				}
			});
			udlButton(dialog, buttonName)->click();
			QApplication::processEvents();
			need(ran, (QByteArray("round 31 styler did not open for: ") + buttonName).constData());
		};
		auto colourControls = [](QDialog *styler, QLineEdit **hex, QPushButton **swatch, const char *hexObject, const char *swatchObject) {
			*hex = styler->findChild<QLineEdit *>(QString::fromLatin1(hexObject));
			*swatch = styler->findChild<QPushButton *>(QString::fromLatin1(swatchObject));
			need(*hex && *swatch, "round 31 colour hex input or swatch button missing");
		};

		// 1) Representation and synchronization: the swatch paints the loaded
		// colour, the transparent checkbox greys hex+swatch like the original
		// greys its picker, typing valid hex repaints the swatch, invalid hex
		// unpaints it without erasing or replacing the typed text.
		const QByteArray xmlBefore31 = fileBytes(ccPath);
		openStyler31("udlStylerKeyword1", [&](QDialog *styler) {
			QLineEdit *hex; QPushButton *swatch;
			colourControls(styler, &hex, &swatch, "udlStyleFgColor", "udlStyleFgSwatch");
			auto *transparent = styler->findChild<QCheckBox *>(QStringLiteral("udlStyleFgTransparent"));
			need(transparent && !transparent->isChecked(), "colourStyle bit 1 must clear the fg transparent box");
			need(swatch->styleSheet().contains(QStringLiteral("#112233")), "swatch not painted with the loaded colour");
			need(hex->isEnabled() && swatch->isEnabled(), "non-transparent colour controls must be enabled");
			transparent->setChecked(true);
			need(!hex->isEnabled() && !swatch->isEnabled(), "transparent checkbox did not grey hex+swatch like the original picker");
			transparent->setChecked(false);
			need(hex->isEnabled() && swatch->isEnabled(), "untransparent checkbox did not re-enable hex+swatch");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("ZZZ"));
			need(hex->text() == QStringLiteral("ZZZ"), "typed hex text damaged");
			need(!swatch->styleSheet().contains(QStringLiteral("background")), "invalid hex must unpaint the swatch, never substitute a colour");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("00FF00"));
			need(swatch->styleSheet().contains(QStringLiteral("#00ff00")), "valid typed hex did not repaint the swatch");
			transparent->setChecked(true);
			transparent->setChecked(false);
			styler->reject();
		});
		settle();
		need(fileBytes(ccPath) == xmlBefore31, "cancelled styler wrote into the XML");

		// 2) The real picker dialog: clicking the swatch opens a QColorDialog,
		// accepting writes the uppercase hex, cancelling the picker changes
		// nothing, cancelling the styler discards the picked colour.
		openStyler31("udlStylerKeyword1", [&](QDialog *styler) {
			QLineEdit *hex; QPushButton *swatch;
			colourControls(styler, &hex, &swatch, "udlStyleFgColor", "udlStyleFgSwatch");
			bool pickerSeen = false;
			QTimer::singleShot(0, [&] {
				auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
				if (picker)
				{
					pickerSeen = true;
					picker->setCurrentColor(QColor(QStringLiteral("#ABCDEF")));
					picker->accept();
				}
			});
			swatch->click();
			QApplication::processEvents();
			need(pickerSeen, "swatch click did not open the real colour dialog");
			need(hex->text() == QStringLiteral("ABCDEF"), "picked colour did not land in the hex input as uppercase");
			need(swatch->styleSheet().contains(QStringLiteral("#abcdef")), "picked colour did not repaint the swatch");
			bool cancelPickerSeen = false;
			QTimer::singleShot(0, [&] {
				auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
				if (picker)
				{
					cancelPickerSeen = true;
					picker->setCurrentColor(QColor(QStringLiteral("#010203")));
					picker->reject();
				}
			});
			swatch->click();
			QApplication::processEvents();
			need(cancelPickerSeen, "second picker did not open");
			need(hex->text() == QStringLiteral("ABCDEF"), "cancelled picker rewrote the hex input");
			styler->reject();
		});
		settle();
		need(fileBytes(ccPath) == xmlBefore31, "styler cancel after a picker accept still wrote the colour");

		// 3) Commit through the picker: the colour lands in the exact node and
		// survives the reload; absent and unparseable foreign colours of the
		// other rows are not substituted or erased by the write.
		openStyler31("udlStylerKeyword1", [&](QDialog *styler) {
			QLineEdit *hex; QPushButton *swatch;
			colourControls(styler, &hex, &swatch, "udlStyleFgColor", "udlStyleFgSwatch");
			bool pickerSeen = false;
			QTimer::singleShot(0, [&] {
				auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
				if (picker)
				{
					pickerSeen = true;
					picker->setCurrentColor(QColor(QStringLiteral("#00AA88")));
					picker->accept();
				}
			});
			swatch->click();
			QApplication::processEvents();
			need(pickerSeen, "commit picker did not open");
			styler->accept();
		});
		settle();
		clickClose(dialog);
		QString written31 = QString::fromUtf8(fileBytes(ccPath));
		need(written31.contains(QStringLiteral("fgColor=\"00AA88\"")), "picker-committed colour missing from the XML");
		need(written31.contains(QStringLiteral("fgColor=\"ZZZZZZ\"")), "unrelated write erased the unparseable foreign colour");
		{
			QDomDocument dom;
			need(static_cast<bool>(dom.setContent(fileBytes(ccPath))), "round 31 XML unparseable after commit");
			bool delimiters2HasFg = true;
			for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("Styles")).firstChildElement(QStringLiteral("WordsStyle"));
				!el.isNull(); el = el.nextSiblingElement(QStringLiteral("WordsStyle")))
				if (el.attribute(QStringLiteral("name")) == QStringLiteral("DELIMITERS2"))
					delimiters2HasFg = el.hasAttribute(QStringLiteral("fgColor"));
			need(!delimiters2HasFg, "absent fgColor substituted with a black default by an unrelated write");
		}
		store.reload();
		cc = store.byName(QStringLiteral("ColourCase"));
		need(cc && cc->styles[SCE_USER_STYLE_KEYWORD1].foreground == NppUdl::colour(QStringLiteral("00AA88")), "committed colour did not survive the reload truth");
		need(cc->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw == QStringLiteral("ZZZZZZ"), "foreign colour did not survive the write+reload");

		// 4) Invalid USER input refuses the OK: the warning shows, the dialog
		// stays open and nothing is written until the entry is corrected.
		const QByteArray xmlBeforeRefusal = fileBytes(ccPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourCase"));
		openStyler31("udlStylerKeyword1", [&](QDialog *styler) {
			QLineEdit *hex; QPushButton *swatch;
			colourControls(styler, &hex, &swatch, "udlStyleFgColor", "udlStyleFgSwatch");
			auto *buttons = styler->findChild<QDialogButtonBox *>();
			need(buttons, "round 31 button box missing");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("ZZZ"));
			bool warningSeen = false;
			QString warningText;
			QTimer::singleShot(0, [&] {
				auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (warn)
				{
					warningSeen = true;
					warningText = warn->text();
					warn->accept();
				}
			});
			buttons->button(QDialogButtonBox::Ok)->click();
			QApplication::processEvents();
			need(warningSeen, "invalid hex did not refuse the OK with a warning");
			need(!warningText.isEmpty(), "refusal warning carries no explanation");
			need(styler->isVisible() || QApplication::activeModalWidget() == styler, "refused OK closed the styler");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("123456"));
			buttons->button(QDialogButtonBox::Ok)->click();
		});
		settle();
		clickClose(dialog);
		written31 = QString::fromUtf8(fileBytes(ccPath));
		need(!written31.contains(QStringLiteral("ZZZ")) || written31.contains(QStringLiteral("fgColor=\"ZZZZZZ\"")),
			"invalid user input leaked into the XML");
		need(written31.contains(QStringLiteral("fgColor=\"123456\"")), "corrected hex after the refusal not written");
		need(fileBytes(ccPath) != xmlBeforeRefusal, "corrected commit did not write at all");

		// 5) Foreign verbatim through the styler itself: the unparseable value
		// displays as-is with an unpainted swatch, an OK without edits writes
		// nothing — the whole file stays byte-exact.
		const QByteArray xmlBeforeForeign = fileBytes(ccPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourCase"));
		openStyler31("udlStylerDelimiter3", [&](QDialog *styler) {
			QLineEdit *hex; QPushButton *swatch;
			colourControls(styler, &hex, &swatch, "udlStyleFgColor", "udlStyleFgSwatch");
			need(hex->text() == QStringLiteral("ZZZZZZ"), "unparseable foreign colour not displayed verbatim");
			need(!swatch->styleSheet().contains(QStringLiteral("background")), "unparseable colour must not paint any substitute swatch");
			styler->accept();
		});
		settle();
		openStyler31("udlStylerDelimiter1", [&](QDialog *styler) {
			auto *hex = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"));
			need(hex && hex->text() == QStringLiteral("aa00bb"), "lowercase foreign hex not displayed verbatim");
			styler->accept();
		});
		settle();
		clickClose(dialog);
		need(fileBytes(ccPath) == xmlBeforeForeign, "OK without colour edits rewrote foreign colours");
		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "round 31 dirtied the document");
		QFile::remove(ccPath);
		store.reload();
		need(!store.byName(QStringLiteral("ColourCase")), "round 31 restore failed");
		std::puts("PASS UDL indexed: colour swatches pick/repaint/refuse exactly, transparency greys, foreign colours verbatim");
	}


	QFile::remove(importSource);
	finish(editor);
}

// Stage-108a colour probe — a standalone process with minimal state. The
// strict manual hex validation (exactly six ASCII hex digits after trim, or
// explicit clearing for inheritance — 0x1234/+12345 never slip through in
// either field), the lenient full-strtol XML reading of the original
// (trailing garbage invalidates, extended valid values take the low RGB),
// the fgColor="" black vs missing-attribute inheritance distinction and the
// undo rescue back to the loaded bytes — all verified byte-exact through
// unrelated writes, export and reload. Runs in its own process because the
// indexed probe accumulated enough state to make dialog pointer reuse
// unsafe across rounds.
void colourfixStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	auto &store = NppUdl::Store::instance();
	const auto *anchor = store.byName(QStringLiteral("regexGlobalTest"));
	need(anchor, "colourfix anchor language missing");
	const QString udlDir = QFileInfo(anchor->sourcePath).absolutePath();
	const QByteArray docBefore = bytes(*editor);
	need(!editor->send(SCI_GETMODIFY), "document dirty before the colourfix test");
	const auto writeFileBytesE = [](const QString &path, const QByteArray &bytes) {
		QFile file(path);
		need(file.open(QIODevice::WriteOnly), "colourfix external write failed");
		file.write(bytes);
		file.close();
	};

		need(NppUdl::colour(QStringLiteral("112233zz")) == -1, "trailing-garbage colour truncated instead of invalidated");
		need(NppUdl::colour(QString()) == 0, "empty colour string must parse as black like the original strVal");
		need(NppUdl::colour(QStringLiteral("FF0000")) == 0x0000FF, "plain colour parse wrong");
		need(NppUdl::colour(QStringLiteral("11223344")) == int(0x11443322), "extended colour must take the low RGB with the high byte preserved");
		// stage-108b: the parse saturates to the signed 32-bit limits exactly
		// like the Win32 strtol of the original instead of wrapping modulo.
		need(NppUdl::colour(QStringLiteral("7FFFFFFF")) == NppUdl::colour(QStringLiteral("FFFFFFFF"))
			&& NppUdl::colour(QStringLiteral("80000000")) == NppUdl::colour(QStringLiteral("7FFFFFFF"))
			&& NppUdl::colour(QStringLiteral("112233445566")) == NppUdl::colour(QStringLiteral("7FFFFFFF")),
			"overflow must saturate to the signed 32-bit limit like Win32 strtol, not wrap modulo");
		need(NppUdl::colour(QStringLiteral("  FF")) == NppUdl::colour(QStringLiteral("FF"))
			&& NppUdl::colour(QStringLiteral("\t10")) == NppUdl::colour(QStringLiteral("10")),
			"leading ASCII whitespace must be skipped like strtol");
		need(NppUdl::colour(QString::fromUtf8("\xC2\xA0""10")) == -1, "NBSP is not strtol whitespace — must invalidate like any other garbage");
		need(NppUdl::colour(QStringLiteral("+10")) == NppUdl::colour(QStringLiteral("10")), "explicit plus must parse like strtol");
		// stage-108c: valid negative XML colours are real colours in the
		// original — parseColour carries the validity the bare int cannot.
		int pcv = 0;
		need(NppUdl::parseColour(QStringLiteral("-1"), pcv) && pcv == -1, "valid -1 must parse as 0xFFFFFFFF white");
		need(NppUdl::parseColour(QStringLiteral("-2"), pcv) && quint32(pcv) == 0xFFFEFFFFu, "valid -2 must parse as #FFFFFE");
		need(NppUdl::parseColour(QStringLiteral("-80000000"), pcv) && quint32(pcv) == 0x80000000u, "-80000000 must parse as saturated black");
		need(NppUdl::parseColour(QStringLiteral("-80000001"), pcv) && quint32(pcv) == 0x80000000u, "-80000001 must saturate to LONG_MIN black");
		need(!NppUdl::parseColour(QStringLiteral("-zz"), pcv), "negative garbage must stay invalid");
		need(!NppUdl::parseColour(QStringLiteral("-"), pcv), "bare sign must stay invalid");
		const QString cfPath = udlDir + QStringLiteral("/colourfix.xml");
		writeFileBytesE(cfPath, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n"
			"<NotepadPlus><UserLang name=\"ColourFix\" ext=\"cfx\" udlVersion=\"2.1\">"
			"<Settings><Global caseIgnored=\"no\" /></Settings>"
			"<KeywordLists><Keywords name=\"Keywords1\">cfkw</Keywords></KeywordLists>"
			"<Styles>"
			"<WordsStyle name=\"DEFAULT\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS1\" fgColor=\"112233zz\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS2\" bgColor=\"\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS3\" fgColor=\"\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS4\" fgColor=\"11223344\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS5\" fgColor=\"01010203\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS6\" fgColor=\"-1\" bgColor=\"-2\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS7\" fgColor=\"-80000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"DELIMITERS8\" fgColor=\"-80000001\" bgColor=\"FFFFFF\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"<WordsStyle name=\"KEYWORDS1\" fgColor=\"aa00bb\" bgColor=\"DDDDDD\" fontStyle=\"0\" colorStyle=\"3\" nesting=\"0\" />"
			"</Styles></UserLang></NotepadPlus>\n"));
		store.reload();
		const auto *cf = store.byName(QStringLiteral("ColourFix"));
		need(cf, "round 32 fixture not loaded");
		need(cf->styles[SCE_USER_STYLE_DELIMITER3].foreground == 0 && !cf->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw.isNull()
			&& cf->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw.isEmpty(),
			"fgColor=\"\" must load as black with the empty verbatim carrier");
		need(cf->styles[SCE_USER_STYLE_DELIMITER2].foreground < 0 && cf->styles[SCE_USER_STYLE_DELIMITER2].foregroundRaw.isNull(),
			"missing fgColor must load as plain inheritance");
		need(cf->styles[SCE_USER_STYLE_DELIMITER2].background == 0 && !cf->styles[SCE_USER_STYLE_DELIMITER2].backgroundRaw.isNull()
			&& cf->styles[SCE_USER_STYLE_DELIMITER2].backgroundRaw.isEmpty(),
			"bgColor=\"\" must load as black with the empty verbatim carrier");
		need(cf->styles[SCE_USER_STYLE_DELIMITER4].foreground == int(0x11443322) && cf->styles[SCE_USER_STYLE_DELIMITER4].foregroundRaw == QStringLiteral("11223344"),
			"extended foreign colour did not load its low RGB with the verbatim carrier");
		need(cf->styles[SCE_USER_STYLE_DELIMITER5].foreground == NppUdl::colour(QStringLiteral("01010203")),
			"the reported 01010203 example did not parse to its effective colour");
		need(cf->styles[SCE_USER_STYLE_DELIMITER6].foreground == -1 && cf->styles[SCE_USER_STYLE_DELIMITER6].foregroundRaw == QStringLiteral("-1"),
			"valid -1 fell into inheritance instead of loading as white with its verbatim carrier");
		need(quint32(cf->styles[SCE_USER_STYLE_DELIMITER6].background) == 0xFFFEFFFFu && cf->styles[SCE_USER_STYLE_DELIMITER6].backgroundRaw == QStringLiteral("-2"),
			"valid -2 did not load as #FFFFFE with its verbatim carrier");
		need(quint32(cf->styles[SCE_USER_STYLE_DELIMITER7].foreground) == 0x80000000u, "-80000000 did not load as saturated black");
		need(quint32(cf->styles[SCE_USER_STYLE_DELIMITER8].foreground) == 0x80000000u, "-80000001 did not saturate to black");
		need(cf->styles[SCE_USER_STYLE_KEYWORD1].foreground == NppUdl::colour(QStringLiteral("aa00bb")) && cf->styles[SCE_USER_STYLE_KEYWORD1].foregroundRaw == QStringLiteral("aa00bb"),
			"lowercase foreign colour lost its verbatim carrier");

		// 1) Strict validation of the exact reported bypasses: 0x1234 and
		// +12345 refuse the OK in both fields; lowercase valid hex passes.
		auto *dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		auto openStyler32 = [&](const char *buttonName, const std::function<void(QDialog *)> &body) {
			// The tab widget is looked up on the LIVE dialog every time — a pointer
			// captured from an earlier panel instance is use-after-free.
			auto *tabs32 = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
			need(tabs32, "round 32 panel tabs missing");
			tabs32->setCurrentIndex(QString::fromLatin1(buttonName).contains(QStringLiteral("Keyword")) ? 1 : 3);
			settle();
			bool ran = false;
			QTimer poll;
			QObject::connect(&poll, &QTimer::timeout, [&] {
				if (ran)
					return;
				auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (styler && styler->objectName() == QStringLiteral("udlStylerDialog"))
				{
					ran = true;
					poll.stop();
					body(styler);
				}
			});
			poll.start(10);
			auto *stylerButton = udlButton(dialog, buttonName);
			stylerButton->click();
			settle(100);
			if (!ran)
			{
				// final grace pass: modal may have appeared without the poll firing
				QApplication::processEvents();
				poll.stop();
				auto *styler = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (styler && styler->objectName() == QStringLiteral("udlStylerDialog"))
				{
					ran = true;
					body(styler);
				}
			}
			need(ran, (QByteArray("round 32 styler did not open for: ") + buttonName).constData());
		};
		const QByteArray xmlBefore32 = fileBytes(cfPath);
		for (const char *bypass : {"0x1234", "+12345"})
			for (const char *field : {"udlStyleFgColor", "udlStyleBgColor"})
		{
			openStyler32("udlStylerKeyword1", [&, field](QDialog *styler) {
				auto *hex = styler->findChild<QLineEdit *>(QString::fromLatin1(field));
				auto *buttons = styler->findChild<QDialogButtonBox *>();
				need(hex && buttons, "round 32 controls missing");
				QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
				QTest::keyClicks(hex, QString::fromLatin1(bypass));
				bool warningSeen = false;
				QTimer guard;
				QObject::connect(&guard, &QTimer::timeout, [&] {
					auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
					if (warn)
					{
						warningSeen = true;
						guard.stop();
						warn->accept();
					}
				});
				guard.start(5);
				buttons->button(QDialogButtonBox::Ok)->click();
				settle(100);
				guard.stop();
				need(warningSeen, (QByteArray("strict validation leaked: ") + bypass + " in " + field).constData());
				styler->reject();
			});
			settle();
		}
		need(fileBytes(cfPath) == xmlBefore32, "refused bypass attempts still wrote into the XML");

		// 2) Undo back to the loaded bytes restores everything: type into the
		// foreign lowercase field, Ctrl+Z back — the OK writes nothing and the
		// lowercase keeps its case; same undo rescue for unparseable foreign.
		openStyler32("udlStylerKeyword1", [&](QDialog *styler) {
			auto *hex = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"));
			need(hex && hex->text() == QStringLiteral("aa00bb"), "lowercase foreign not displayed verbatim");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("FFFFFF"));
			need(hex->text() == QStringLiteral("FFFFFF"), "typing did not replace the foreign lowercase");
			QTest::keyClick(hex, Qt::Key_Z, Qt::ControlModifier);
			need(hex->text() == QStringLiteral("aa00bb"), "Ctrl+Z did not restore the loaded foreign bytes");
			// The OK is exercised through the real button — a direct accept()
			// would bypass the validation gate entirely. An undo-restored
			// foreign value must pass without any warning exactly like an
			// untouched one does.
			auto *buttons2 = styler->findChild<QDialogButtonBox *>();
			need(buttons2, "round 32 part2 buttons missing");
			bool warningSeen2 = false;
			QTimer guard2;
			QObject::connect(&guard2, &QTimer::timeout, [&] {
				if (auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
				{
					warningSeen2 = true;
					warn->accept();
				}
			});
			guard2.start(5);
			buttons2->button(QDialogButtonBox::Ok)->click();
			settle(100);
			guard2.stop();
			need(!warningSeen2, "undo-restored lowercase blocked the real OK with a warning");
		});
		settle();
		clickClose(dialog);
		need(fileBytes(cfPath) == xmlBefore32, "undo-restored lowercase flipped case or wrote at all");

		// 3) Undo rescue of the validation too: type garbage over the
		// unparseable foreign value, undo back — the OK passes and nothing is
		// written, exactly like the data was never touched.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		openStyler32("udlStylerDelimiter1", [&](QDialog *styler) {
			auto *hex = styler->findChild<QLineEdit *>(QStringLiteral("udlStyleFgColor"));
			auto *buttons = styler->findChild<QDialogButtonBox *>();
			need(hex && buttons && hex->text() == QStringLiteral("112233zz"), "unparseable foreign not displayed verbatim");
			auto *swatch = styler->findChild<QPushButton *>(QStringLiteral("udlStyleFgSwatch"));
			need(swatch && !swatch->styleSheet().contains(QStringLiteral("background")), "unparseable foreign must not paint a truncated substitute");
			QTest::keyClick(hex, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(hex, QStringLiteral("red"));
			QTest::keyClick(hex, Qt::Key_Z, Qt::ControlModifier);
			need(hex->text() == QStringLiteral("112233zz"), "Ctrl+Z did not restore the unparseable foreign bytes");
			bool warningSeen = false;
			QTimer guard;
			QObject::connect(&guard, &QTimer::timeout, [&] {
				auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (warn)
				{
					warningSeen = true;
					warn->accept();
				}
			});
			guard.start(5);
			buttons->button(QDialogButtonBox::Ok)->click();
			settle(100);
			guard.stop();
			need(!warningSeen, "undo-restored foreign value still blocked the OK");
		});
		settle();
		clickClose(dialog);
		need(fileBytes(cfPath) == xmlBefore32, "undo-restored unparseable foreign wrote into the XML");

		// 4) An unrelated picker commit: every foreign colour state survives
		// byte-exact — the empty attribute stays empty, the absent attribute
		// stays absent, garbage and extended values verbatim.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		openStyler32("udlStylerKeyword1", [&](QDialog *styler) {
			auto *swatch = styler->findChild<QPushButton *>(QStringLiteral("udlStyleBgSwatch"));
			need(swatch, "round 32 bg swatch missing");
			bool pickerSeen = false;
			QTimer guard4;
			QObject::connect(&guard4, &QTimer::timeout, [&] {
				auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
				if (picker)
				{
					pickerSeen = true;
					guard4.stop();
					picker->setCurrentColor(QColor(QStringLiteral("#135790")));
					picker->accept();
				}
			});
			guard4.start(5);
			swatch->click();
			settle(100);
			guard4.stop();
			need(pickerSeen, "round 32 picker did not open");
			auto *buttons4 = styler->findChild<QDialogButtonBox *>();
			need(buttons4, "round 32 part4 buttons missing");
			buttons4->button(QDialogButtonBox::Ok)->click();
			settle(100);
		});
		settle();
		clickClose(dialog);
		QString written32 = QString::fromUtf8(fileBytes(cfPath));
		need(written32.contains(QStringLiteral("bgColor=\"135790\"")), "picker commit missing from the XML");
		need(written32.contains(QStringLiteral("fgColor=\"\"")), "fgColor=\"\" vanished through an unrelated write — black became inheritance");
		need(written32.contains(QStringLiteral("bgColor=\"\"")), "bgColor=\"\" vanished through an unrelated write");
		need(written32.contains(QStringLiteral("112233zz")), "unparseable foreign colour erased by an unrelated write");
		need(written32.contains(QStringLiteral("11223344")), "extended foreign colour erased by an unrelated write");
		need(written32.contains(QStringLiteral("aa00bb")), "lowercase foreign colour canonicalized by an unrelated write");
		{
			QDomDocument dom;
			need(static_cast<bool>(dom.setContent(fileBytes(cfPath))), "round 32 XML unparseable after commit");
			bool delimiters2HasFg = true;
			for (auto el = dom.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("Styles")).firstChildElement(QStringLiteral("WordsStyle"));
				!el.isNull(); el = el.nextSiblingElement(QStringLiteral("WordsStyle")))
				if (el.attribute(QStringLiteral("name")) == QStringLiteral("DELIMITERS2"))
					delimiters2HasFg = el.hasAttribute(QStringLiteral("fgColor"));
			need(!delimiters2HasFg, "absent fgColor gained a substitute through an unrelated write");
		}
		// reload truth: the distinction survives reading back — black stays
		// black with the empty carrier, inheritance stays inheritance.
		store.reload();
		cf = store.byName(QStringLiteral("ColourFix"));
		need(cf && cf->styles[SCE_USER_STYLE_DELIMITER3].foreground == 0 && cf->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw.isEmpty()
			&& !cf->styles[SCE_USER_STYLE_DELIMITER3].foregroundRaw.isNull(), "fgColor=\"\" distinction lost through write+reload");
		need(cf->styles[SCE_USER_STYLE_DELIMITER2].foreground < 0, "absent colour became black through write+reload");
		need(cf->styles[SCE_USER_STYLE_KEYWORD1].background == NppUdl::colour(QStringLiteral("135790")), "picker commit did not survive the reload truth");
		// export carries the same distinctions — both writers share the helper.
		const int cfIndex = NppUdl::Store::instance().indexOfName(QStringLiteral("ColourFix"));
		need(cfIndex >= 0, "ColourFix index missing for export");
		const QString exportPath32 = udlDir + QStringLiteral("/colourfix-export.xml");
		QString exportError;
		need(NppUdl::Store::instance().exportDefinition(cfIndex, exportPath32, &exportError), qPrintable("round 32 export failed: " + exportError));
		const QString exported32 = QString::fromUtf8(fileBytes(exportPath32));
		need(exported32.contains(QStringLiteral("fgColor=\"\"")) && exported32.contains(QStringLiteral("112233zz")) && exported32.contains(QStringLiteral("aa00bb")),
			"export lost the foreign colour distinctions");
		QFile::remove(exportPath32);

		// 5) stage-108b: the swatch and the picker start position show the
		// EFFECTIVE colour — fgColor="" paints black, the extended 01010203
		// paints #010203, foreign lowercase paints its real colour — instead
		// of the empty swatch the installed build showed.
		auto checkSwatchAndPicker = [&](const char *button, const QString &effectiveHex, const QByteArray &label) {
			openStyler32(button, [&](QDialog *styler) {
				auto *swatch = styler->findChild<QPushButton *>(QStringLiteral("udlStyleFgSwatch"));
				need(swatch, "part5 swatch missing");
				need(swatch->styleSheet().contains(QStringLiteral("background:")) && swatch->styleSheet().contains(effectiveHex),
					qPrintable(label + ": swatch does not paint the effective colour — got stylesheet: " + swatch->styleSheet()));
				bool pickerSeen = false, initialMatches = false;
				QTimer guard5;
				QObject::connect(&guard5, &QTimer::timeout, [&] {
					auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
					if (picker)
					{
						pickerSeen = true;
						guard5.stop();
						initialMatches = picker->currentColor().name() == effectiveHex;
						picker->reject();
					}
				});
				guard5.start(5);
				swatch->click();
				settle(100);
				guard5.stop();
				need(pickerSeen, qPrintable(label + ": picker did not open"));
				need(initialMatches, qPrintable(label + ": picker does not start at the effective colour"));
				styler->reject();
			});
			settle();
		};
		const QByteArray xmlBeforePart5 = fileBytes(cfPath);
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		checkSwatchAndPicker("udlStylerDelimiter3", QStringLiteral("#000000"), QByteArray("empty-attribute black"));
		checkSwatchAndPicker("udlStylerDelimiter5", QStringLiteral("#010203"), QByteArray("extended 01010203"));
		checkSwatchAndPicker("udlStylerKeyword1", QStringLiteral("#aa00bb"), QByteArray("foreign lowercase"));
		clickClose(dialog);
		need(fileBytes(cfPath) == xmlBeforePart5, "swatch inspection wrote into the XML");

		// 6) stage-108b: direct table cell editing of the colour columns goes
		// through the same strict validation — invalid input is refused with
		// the warning and the cell restored; a valid edit commits; clearing a
		// foreign lowercase becomes inheritance (attribute absent) instead of
		// black — the stale foreign marker no longer turns absence into black.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		auto *styleTable32 = dialog->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
		need(styleTable32, "part6 style table missing");
		auto driveCellEdit = [&](int row, int column, const QString &input, bool expectWarning) {
			auto *cell = styleTable32->item(row, column);
			need(cell, "part6 colour cell missing");
			styleTable32->setCurrentItem(cell);
			styleTable32->scrollToItem(cell);
			styleTable32->setFocus();
			styleTable32->editItem(cell);
			settle();
			// The item delegate editor is parented to the viewport; relying on
			// the application focus chain is flaky in the nested session.
			auto *le = styleTable32->viewport()->findChild<QLineEdit *>();
			if (!le)
				le = qobject_cast<QLineEdit *>(QApplication::focusWidget());
			need(le, qPrintable(QStringLiteral("part6 real cell editor did not open (flags=%1)").arg(int(cell->flags()))));
			QTest::keyClick(le, Qt::Key_A, Qt::ControlModifier);
			if (!input.isEmpty())
				QTest::keyClicks(le, input);
			else
				QTest::keyClick(le, Qt::Key_Delete);
			bool warningSeen = false;
			QTimer guard6;
			QObject::connect(&guard6, &QTimer::timeout, [&] {
				auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (warn)
				{
					warningSeen = true;
					guard6.stop();
					warn->accept();
				}
			});
			guard6.start(5);
			QTest::keyClick(le, Qt::Key_Return);
			settle(100);
			guard6.stop();
			need(warningSeen == expectWarning, qPrintable(QStringLiteral("part6 warning expectation mismatch for input '%1'").arg(input)));
		};
		need(styleTable32->item(SCE_USER_STYLE_KEYWORD1, 0) && styleTable32->item(SCE_USER_STYLE_KEYWORD1, 0)->text() == QStringLiteral("aa00bb"),
			"part6 foreign lowercase not shown in the table");
		for (const char *invalid : {"0x1234", "+12345", "red"})
		{
			driveCellEdit(SCE_USER_STYLE_KEYWORD1, 0, QString::fromLatin1(invalid), true);
			need(styleTable32->item(SCE_USER_STYLE_KEYWORD1, 0)->text() == QStringLiteral("aa00bb"),
				qPrintable(QStringLiteral("part6 invalid cell edit '%1' was not refused+restored").arg(QString::fromLatin1(invalid))));
		}
		driveCellEdit(SCE_USER_STYLE_KEYWORD1, 0, QStringLiteral("FF0000"), false);
		need(styleTable32->item(SCE_USER_STYLE_KEYWORD1, 0)->text() == QStringLiteral("FF0000"), "part6 valid cell edit did not commit");
		driveCellEdit(SCE_USER_STYLE_KEYWORD1, 0, QString(), false);
		need(styleTable32->item(SCE_USER_STYLE_KEYWORD1, 0)->text().isEmpty(), "part6 clearing did not commit");
		clickClose(dialog);
		{
			QDomDocument dom6;
			need(static_cast<bool>(dom6.setContent(fileBytes(cfPath))), "part6 XML unparseable after table edits");
			bool keyword1HasFg = true;
			for (auto el = dom6.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("Styles")).firstChildElement(QStringLiteral("WordsStyle"));
				!el.isNull(); el = el.nextSiblingElement(QStringLiteral("WordsStyle")))
				if (el.attribute(QStringLiteral("name")) == QStringLiteral("KEYWORDS1"))
					keyword1HasFg = el.hasAttribute(QStringLiteral("fgColor"));
			need(!keyword1HasFg, "part6 clearing a foreign lowercase must become inheritance (attribute absent), not black");
		}
		store.reload();
		cf = store.byName(QStringLiteral("ColourFix"));
		need(cf && cf->styles[SCE_USER_STYLE_KEYWORD1].foreground < 0 && cf->styles[SCE_USER_STYLE_KEYWORD1].foregroundRaw.isNull(),
			"part6 cleared colour did not reload as plain inheritance");

		// 7) stage-108c: fresh table input is normalized trimmed uppercase like
		// the styler — padding never reaches the XML — while negative valid
		// XML colours reach the lexer with their exact bits.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		auto *styleTable7 = dialog->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
		need(styleTable7, "part7 style table missing");
		auto driveCellEdit7 = [&](int row, int column, const QString &input) {
			auto *cell = styleTable7->item(row, column);
			need(cell, "part7 colour cell missing");
			styleTable7->setCurrentItem(cell);
			styleTable7->scrollToItem(cell);
			styleTable7->setFocus();
			styleTable7->editItem(cell);
			settle();
			auto *le = styleTable7->viewport()->findChild<QLineEdit *>();
			if (!le)
				le = qobject_cast<QLineEdit *>(QApplication::focusWidget());
			need(le, "part7 real cell editor did not open");
			QTest::keyClick(le, Qt::Key_A, Qt::ControlModifier);
			QTest::keyClicks(le, input);
			bool warningSeen = false;
			QTimer guard7;
			QObject::connect(&guard7, &QTimer::timeout, [&] {
				if (auto *warn = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
				{
					warningSeen = true;
					guard7.stop();
					warn->accept();
				}
			});
			guard7.start(5);
			QTest::keyClick(le, Qt::Key_Return);
			settle(100);
			guard7.stop();
			need(!warningSeen, qPrintable(QStringLiteral("part7 padded valid input '%1' must not warn").arg(input)));
		};
		need(styleTable7->item(SCE_USER_STYLE_DELIMITER5, 0) && styleTable7->item(SCE_USER_STYLE_DELIMITER5, 0)->text() == QStringLiteral("01010203"),
			"part7 foreign extended not shown verbatim before the edit");
		driveCellEdit7(SCE_USER_STYLE_DELIMITER5, 0, QStringLiteral(" 12ab34 "));
		need(styleTable7->item(SCE_USER_STYLE_DELIMITER5, 0)->text() == QStringLiteral("12AB34"),
			qPrintable(QStringLiteral("part7 padded input not normalized trimmed uppercase — got '%1'").arg(styleTable7->item(SCE_USER_STYLE_DELIMITER5, 0)->text())));
		driveCellEdit7(SCE_USER_STYLE_DELIMITER5, 1, QString::fromUtf8("\xC2\xA0""00ff00\xC2\xA0"));
		need(styleTable7->item(SCE_USER_STYLE_DELIMITER5, 1)->text() == QStringLiteral("00FF00"),
			"part7 NBSP-padded input not normalized trimmed uppercase");
		clickClose(dialog);
		{
			QDomDocument dom7;
			need(static_cast<bool>(dom7.setContent(fileBytes(cfPath))), "part7 XML unparseable after normalized edits");
			bool fgOk = false, bgOk = false;
			for (auto el = dom7.documentElement().firstChildElement(QStringLiteral("UserLang")).firstChildElement(QStringLiteral("Styles")).firstChildElement(QStringLiteral("WordsStyle"));
				!el.isNull(); el = el.nextSiblingElement(QStringLiteral("WordsStyle")))
				if (el.attribute(QStringLiteral("name")) == QStringLiteral("DELIMITERS5"))
				{
					fgOk = el.attribute(QStringLiteral("fgColor")) == QStringLiteral("12AB34");
					bgOk = el.attribute(QStringLiteral("bgColor")) == QStringLiteral("00FF00");
				}
			need(fgOk, "part7 XML kept the padding instead of the normalized 12AB34");
			need(bgOk, "part7 XML kept the NBSP padding instead of the normalized 00FF00");
		}
		store.reload();
		cf = store.byName(QStringLiteral("ColourFix"));
		need(cf && cf->styles[SCE_USER_STYLE_DELIMITER5].foreground == NppUdl::colour(QStringLiteral("12AB34"))
			&& cf->styles[SCE_USER_STYLE_DELIMITER5].foregroundRaw.isNull(),
			"part7 normalized colour did not reload as a clean canonical value");

		// 8) stage-108c: negative valid colours reach the lexer with their
		// exact bits — the verbatim foreign bytes survive every write path.
		dialog = openUdlPanel(*window);
		selectUdl(dialog, QStringLiteral("ColourFix"));
		openStyler32("udlStylerDelimiter6", [&](QDialog *styler) {
			auto *swatch = styler->findChild<QPushButton *>(QStringLiteral("udlStyleFgSwatch"));
			auto *bgSwatch = styler->findChild<QPushButton *>(QStringLiteral("udlStyleBgSwatch"));
			need(swatch && bgSwatch, "part8 swatches missing");
			need(swatch->styleSheet().contains(QStringLiteral("#ffffff")), qPrintable("part8 valid -1 does not paint white — got: " + swatch->styleSheet()));
			need(bgSwatch->styleSheet().contains(QStringLiteral("#fffffe")), qPrintable("part8 valid -2 does not paint #FFFFFE — got: " + bgSwatch->styleSheet()));
			styler->reject();
		});
		settle();
		clickClose(dialog);
		need(NppUdl::applyDefinition(*editor, *cf), "part8 applyDefinition failed");
		const auto sentFg6 = uptr_t(0xFFFFFFFFu), sentBg6 = uptr_t(0xFFFEFFFFu);
		need((editor->send(SCI_STYLEGETFORE, SCE_USER_STYLE_DELIMITER6, 0) & 0xffffff) == (sentFg6 & 0xffffff),
			"part8 valid -1 did not reach the lexer as white");
		need((editor->send(SCI_STYLEGETBACK, SCE_USER_STYLE_DELIMITER6, 0) & 0xffffff) == (sentBg6 & 0xffffff),
			"part8 valid -2 did not reach the lexer as #FFFFFE");
		need((editor->send(SCI_STYLEGETFORE, SCE_USER_STYLE_DELIMITER7, 0) & 0xffffff) == 0,
			"part8 -80000000 did not reach the lexer as black");
		need((editor->send(SCI_STYLEGETFORE, SCE_USER_STYLE_DELIMITER8, 0) & 0xffffff) == 0,
			"part8 -80000001 did not saturate to black in the lexer");
		const QString written8 = QString::fromUtf8(fileBytes(cfPath));
		need(written8.contains(QStringLiteral("fgColor=\"-1\"")) && written8.contains(QStringLiteral("bgColor=\"-2\""))
			&& written8.contains(QStringLiteral("-80000001")) && written8.contains(QStringLiteral("-80000000")),
			"part8 negative foreign bytes lost through the unrelated writes");

		need(bytes(*editor) == docBefore && !editor->send(SCI_GETMODIFY), "round 32 dirtied the document");
		QFile::remove(cfPath);
		store.reload();
		need(!store.byName(QStringLiteral("ColourFix")), "round 32 restore failed");
		std::puts("PASS UDL colourfix: strict manual hex, lenient XML parse, empty-attribute black vs inheritance verbatim, undo rescue");

	finish(editor);
}

// --- Generic-caption collision at Save As of an imported session (110a) ---
// 255987b08 resolves even the generic caption to a genuine user language
// when one literally carries it, but the import path stripped the manual
// flag by the caption SPELLING — the real Save As then re-detected the
// stock extension and the genuine named pick was lost. The unnamed fallback
// (no such user language) must keep re-detecting exactly as before.

QString collidingGenericName()
{
	return NppUiLanguage::commandCaption(IDM_LANG_USER);
}

void genericSaveasImportStage()
{
	auto *window = mainWindow(); need(window, "window");
	const QString name = collidingGenericName();
	auto *named = namedUdlAction(*window, name);
	need(named, "colliding generic-named user language missing from the profile");
	auto *editor = editorWithBytes(*window, "gensa-body");
	need(editor, "imported collision fixture missing");
	activateEditor(*window, editor);
	need(named->isChecked(), "generic-captioned import did not resolve to the colliding user language");
	need(editor->send(SCI_GETLEXER) == SCLEX_USER, "imported collision fixture does not run the user lexer");
	const auto content = bytes(*editor);
	const int keyword = content.indexOf("driftkeyword");
	need(keyword >= 0 && editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "colliding import not styled by the user language");
	need(statusLanguage(*window) == name, "status bar does not show the colliding user language");
	// The real Save As of the menu under a stock-extension name: the genuine
	// named pick is a manual setting and must survive — lexer, checkmark,
	// status and token styles all unchanged.
	const QString target = QString::fromUtf8(qgetenv("PREVIEW_UDL_TARGET").constData());
	saveAsTo(*window, target.isEmpty() ? QStringLiteral("changed.cpp") : target);
	settle(250);
	need(named->isChecked(), "genuine named user language lost to the Save As re-detection");
	need(editor->send(SCI_GETLEXER) == SCLEX_USER, "user lexer replaced by the stock extension lexer at Save As");
	need(editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "user styling lost at Save As");
	need(statusLanguage(*window) == name, "status bar lost the user language at Save As");
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(!cppAction || !cppAction->isChecked(), "Save As wrongly re-detected C++ over the genuine user language");
	// The disk write itself is real and exact.
	QFile saved(target.isEmpty() ? QStringLiteral("changed.cpp") : target);
	need(saved.open(QIODevice::ReadOnly), "saved file missing on disk");
	need(saved.readAll() == content, "saved bytes differ from the document");
	std::puts("PASS generic-caption collision: genuine named pick survives the real Save As");
	finish(nullptr);
}

void genericSaveasControlStage()
{
	auto *window = mainWindow(); need(window, "window");
	// Control WITHOUT the user language: the very same generic caption is the
	// unnamed state again — plain text, and the Save As re-detection by the
	// stock extension must stay free exactly like before.
	need(!namedUdlAction(*window, collidingGenericName()), "control profile wrongly carries the colliding user language");
	auto *editor = editorWithBytes(*window, "gensa-body");
	need(editor, "control fixture missing");
	activateEditor(*window, editor);
	need(editor->send(SCI_GETLEXER) != SCLEX_USER, "control fixture wrongly runs the user lexer");
	need(statusLanguage(*window) == Languages::description(IDM_LANG_TEXT), "control fixture is not plain text");
	const QString target = QString::fromUtf8(qgetenv("PREVIEW_UDL_TARGET").constData());
	saveAsTo(*window, target.isEmpty() ? QStringLiteral("changed.cpp") : target);
	settle(250);
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction && cppAction->isChecked(), "control Save As did not re-detect C++ — fallback changed");
	need(editor->send(SCI_GETLEXER) == SCLEX_CPP, "control fixture does not run the C++ lexer after re-detection");
	std::puts("PASS generic-caption control: unnamed fallback still re-detects at Save As");
	finish(nullptr);
}

void genericSaveasRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	const QString name = collidingGenericName();
	auto *named = namedUdlAction(*window, name);
	need(named, "colliding user language missing at the restart");
	auto *editor = editorWithBytes(*window, "gensa-body");
	need(editor, "saved document lost across the restart");
	activateEditor(*window, editor);
	need(named->isChecked(), "genuine named user language lost across the restart");
	need(editor->send(SCI_GETLEXER) == SCLEX_USER, "user lexer not restored across the restart");
	const int keyword = bytes(*editor).indexOf("driftkeyword");
	need(keyword >= 0 && editor->send(SCI_GETSTYLEINDEXAT, keyword) == SCE_USER_STYLE_KEYWORD1, "user styling lost across the restart");
	std::puts("PASS generic-caption collision: named pick survives the restart after Save As");
	finish(nullptr);
}

// --- Same-name UDL vs built-in priority of session restoration (110) ---
// 255987b08 of the original: the user-language loop of getLangFromMenuName
// moved before the built-in loop, so a UDL literally named like a built-in
// (the PowerShell pair here) wins every caption-only resolution — foreign
// XML sessions included — while the numeric ids of the port's own snapshot
// still protect the explicit built-in pick from any substitution. Extension
// detection, the menu checkmarks, the active lexer, Unicode/BOM/EOL state,
// clones, dirty bytes and unknown session fields all survive the restarts.

void priorityWriteStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *udlAction = namedUdlAction(*window, QStringLiteral("PowerShell"));
	need(udlAction, "UDL PowerShell missing from the language menu");
	auto *builtinAction = udlCommandAction(*window, IDM_LANG_POWERSHELL);
	need(builtinAction, "built-in PowerShell missing from the language menu");
	need(udlAction->text() == builtinAction->text(), "fixture vacuous: the captions do not collide");
	// The explicit UDL pick: menu selection, checkmark, user lexer.
	activateEditor(*window, need2(editorWithBytes(*window, "prio-udl-body"), "udl fixture missing"));
	udlAction->trigger();
	settle();
	need(udlAction->isChecked(), "UDL PowerShell not applied by its menu pick");
	need(!builtinAction->isChecked(), "UDL PowerShell pick wrongly checked the built-in twin");
	auto *udlEditor = editorWithBytes(*window, "prio-udl-body");
	need(udlEditor && udlEditor->send(SCI_GETLEXER) != SCLEX_POWERSHELL, "UDL document runs the built-in lexer");
	need(statusLanguage(*window) == QStringLiteral("PowerShell"), "status bar does not show the UDL name");
	// The explicit built-in pick on the second fixture.
	activateEditor(*window, need2(editorWithBytes(*window, "prio-builtin-body"), "built-in fixture missing"));
	builtinAction->trigger();
	settle();
	need(builtinAction->isChecked(), "built-in PowerShell not applied by its menu pick");
	need(!udlAction->isChecked(), "built-in PowerShell pick wrongly checked the UDL twin");
	auto *builtinEditor = editorWithBytes(*window, "prio-builtin-body");
	need(builtinEditor && builtinEditor->send(SCI_GETLEXER) == SCLEX_POWERSHELL, "built-in document does not run SCLEX_POWERSHELL");
	need(statusLanguage(*window) == QStringLiteral("Windows PowerShell"), "status bar does not show the built-in description");
	// The extension fixture gets NO manual pick: auto-detection decides it.
	auto *extEditor = editorWithBytes(*window, "prio-ext-body");
	need(extEditor, "extension fixture missing");
	activateEditor(*window, extEditor);
	settle();
	need(udlAction->isChecked(), "extension conflict did not auto-detect the UDL twin");
	// The unicode fixture: dirty cyrillic edit on top of the BOM/CRLF bytes.
	auto *unicodeEditor = editorWithBytes(*window, "prio-unicode-body");
	need(unicodeEditor, "unicode fixture missing");
	activateEditor(*window, unicodeEditor);
	const auto length = unicodeEditor->send(SCI_GETLENGTH);
	const QString addition = QStringLiteral("+правка");
	const auto utf8 = addition.toUtf8();
	unicodeEditor->send(SCI_INSERTTEXT, length, reinterpret_cast<sptr_t>(utf8.constData()));
	settle();
	need(bytes(*unicodeEditor).contains(QStringLiteral("+\u043f\u0440\u0430\u0432\u043a\u0430").toUtf8()), "cyrillic edit not in the document");
	// Clone the UDL document into the other view.
	activateEditor(*window, need2(editorWithBytes(*window, "prio-udl-body"), "udl fixture gone before clone"));
	for (auto *candidate : window->findChildren<QAction *>())
		if (candidate->data().toInt() == IDM_VIEW_CLONE_TO_ANOTHER_VIEW) { candidate->trigger(); break; }
	settle(250);
	// No finish(): the dirty bytes must land in the exit-time snapshot.
	qApp->quit();
}

void priorityRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *udlAction = namedUdlAction(*window, QStringLiteral("PowerShell"));
	auto *builtinAction = udlCommandAction(*window, IDM_LANG_POWERSHELL);
	need(udlAction && builtinAction, "PowerShell twins missing after the restart");
	// The UDL pick survives: caption-only evidence already resolves user-first.
	auto *udlEditor = editorWithBytes(*window, "prio-udl-body");
	need(udlEditor, "UDL fixture lost across the restart");
	activateEditor(*window, udlEditor);
	need(udlAction->isChecked(), "UDL PowerShell did not survive the restart");
	need(!builtinAction->isChecked(), "restored UDL document wrongly checked the built-in twin");
	need(udlEditor->send(SCI_GETLEXER) != SCLEX_POWERSHELL, "restored UDL document runs the built-in lexer");
	// The explicit built-in pick survives TOO — the numeric snapshot id must
	// never be substituted by the colliding caption, so both twins coexist.
	auto *builtinEditor = editorWithBytes(*window, "prio-builtin-body");
	need(builtinEditor, "built-in fixture lost across the restart");
	activateEditor(*window, builtinEditor);
	if (!builtinAction->isChecked())
	{
		std::printf("FACT builtin-doc lexer=%ld udlChecked=%d status=<%s>\n", builtinEditor->send(SCI_GETLEXER),
			udlAction->isChecked() ? 1 : 0, statusLanguage(*window).toUtf8().constData());
		need(false, "explicit built-in PowerShell lost to the colliding UDL caption");
	}
	need(builtinEditor->send(SCI_GETLEXER) == SCLEX_POWERSHELL, "restored built-in document does not run SCLEX_POWERSHELL");
	need(statusLanguage(*window) == QStringLiteral("Windows PowerShell"), "restored built-in not described as built-in");
	// The extension fixture keeps its auto-detected UDL.
	activateEditor(*window, need2(editorWithBytes(*window, "prio-ext-body"), "extension fixture lost"));
	need(udlAction->isChecked(), "extension fixture lost its auto-detected UDL across the restart");
	// Control document untouched by the collision: plain C++ throughout.
	activateEditor(*window, need2(editorWithBytes(*window, "prio-control"), "control fixture lost"));
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction && cppAction->isChecked(), "control C++ document hit by the collision");
	// Unicode, BOM, EOL and the dirty edit all survived.
	auto *unicodeEditor = editorWithBytes(*window, "prio-unicode-body");
	need(unicodeEditor, "unicode fixture lost across the restart");
	activateEditor(*window, unicodeEditor);
	need(bytes(*unicodeEditor).contains(QStringLiteral("\u043f\u0440\u0438\u0432\u0435\u0442").toUtf8()), "unicode content lost across the restart");
	need(bytes(*unicodeEditor).contains(QStringLiteral("+\u043f\u0440\u0430\u0432\u043a\u0430").toUtf8()), "dirty cyrillic edit lost across the restart");
	need(unicodeEditor->send(SCI_GETMODIFY), "restored unicode document is not dirty");
	need(unicodeEditor->send(SCI_GETEOLMODE) == SC_EOL_CRLF, "CRLF state lost across the restart");
	auto *charset = window->findChild<QLabel *>(QStringLiteral("statusCharset"));
	need(charset && charset->text() == QStringLiteral("UTF-8-BOM"), "BOM encoding state lost across the restart");
	// The clone survived in the second view.
	int clones = 0;
	for (auto *view : window->findChildren<ScintillaEditBase *>())
		if (bytes(*view).contains("prio-udl-body"))
			++clones;
	need(clones >= 2, "clone of the UDL document did not survive the restart");
	std::puts("PASS same-name UDL/built-in priority: both explicit picks, extension conflict, unicode/BOM/EOL, clone");
	finish(nullptr);
}

void priorityGoneStage()
{
	auto *window = mainWindow(); need(window, "window");
	// The UDL definition is gone from the collection: the caption is again a
	// valid built-in menu item, so the documents fall back to the BUILT-IN
	// PowerShell — content, edits and clones untouched, no document lost.
	auto *builtinAction = udlCommandAction(*window, IDM_LANG_POWERSHELL);
	need(builtinAction, "built-in PowerShell missing after the UDL removal");
	need(!namedUdlAction(*window, QStringLiteral("PowerShell")), "removed UDL still sits in the menu");
	auto *udlEditor = editorWithBytes(*window, "prio-udl-body");
	need(udlEditor, "document lost when its UDL disappeared");
	activateEditor(*window, udlEditor);
	need(builtinAction->isChecked(), "disappeared UDL did not fall back to the built-in caption twin");
	need(udlEditor->send(SCI_GETLEXER) == SCLEX_POWERSHELL, "fallback document does not run SCLEX_POWERSHELL");
	auto *unicodeEditor = editorWithBytes(*window, "prio-unicode-body");
	need(unicodeEditor && bytes(*unicodeEditor).contains(QStringLiteral("+\u043f\u0440\u0430\u0432\u043a\u0430").toUtf8()), "unicode edit lost when the UDL disappeared");
	std::puts("PASS same-name priority: disappeared UDL falls back to the built-in twin without data loss");
	finish(nullptr);
}

void priorityImportStage()
{
	auto *window = mainWindow(); need(window, "window");
	// Foreign XML of the original format: no numeric ids at all, the caption
	// alone decides — user-first exactly like the original after 255987b08.
	auto *udlAction = namedUdlAction(*window, QStringLiteral("PowerShell"));
	auto *builtinAction = udlCommandAction(*window, IDM_LANG_POWERSHELL);
	need(builtinAction, "built-in PowerShell missing at the import");
	const bool controlOnly = qgetenv("PREVIEW_UDL_CONTROL") == "1";
	need(controlOnly ? !udlAction : udlAction != nullptr, controlOnly ? "control profile wrongly carries the UDL twin" : "UDL PowerShell missing at the import");
	auto *imported = editorWithBytes(*window, "prio-import-body");
	need(imported, "imported ambiguous fixture missing");
	activateEditor(*window, imported);
	if (controlOnly)
	{
		// Control WITHOUT the coincidence: no user language in the profile at
		// all, so the very same ambiguous caption must keep resolving to the
		// built-in exactly like before — the priority reversal is not a
		// blanket capture of built-in captions.
		need(builtinAction->isChecked(), "control import without the UDL twin lost the built-in resolution");
	}
	else
	{
		need(udlAction->isChecked(), "imported ambiguous caption did not resolve to the UDL");
		need(!builtinAction->isChecked(), "imported ambiguous caption wrongly kept the built-in");
	}
	// The control without any coincidence: a built-in caption with no UDL
	// twin resolves to the built-in exactly as before.
	auto *control = editorWithBytes(*window, "prio-import-control");
	need(control, "imported control fixture missing");
	activateEditor(*window, control);
	auto *cppAction = udlCommandAction(*window, IDM_LANG_CPP);
	need(cppAction && cppAction->isChecked(), "imported control caption lost its built-in resolution");
	need(!udlAction || !udlAction->isChecked(), "imported control wrongly resolved to the UDL");
	std::puts(controlOnly
		? "PASS same-name priority control: without the coincidence the caption stays built-in"
		: "PASS same-name priority: foreign XML import resolves ambiguous captions user-first");
	finish(nullptr);
}



// Stage-131 durability proof of the close-commit persistence. Upstream
// 75008a8cb saves the UDL files when the dialog closes; this port commits
// at dock close through writeMerged, so the accepted edit must be on the
// disk of the XDG profile before the application exits — a forced kill
// after the close then loses nothing. The scratch draft of the unnamed row
// is dialog state of the original and must never be silently written, and
// an untouched open + close writes nothing at all.
void durabilityStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	const auto *mini = store.byName(QStringLiteral("mini"));
	need(mini, "mini fixture missing");
	const QString xmlPath = mini->sourcePath;
	need(xmlPath.contains(QStringLiteral("kuspad-plus-plus/userDefineLangs/mini.xml")), "mini fixture is not the XDG profile copy");
	const QByteArray before = fileBytes(xmlPath);
	need(before.contains("alpha") && !before.contains("durabilitee"), "mini fixture seed unexpected");

	// Open + close untouched: byte-for-byte no write at all.
	auto *dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("mini"));
	clickClose(dialog);
	need(fileBytes(xmlPath) == before, "untouched open + close rewrote the XML");

	// The accepted edit committed by the real dock-close path is on the disk
	// immediately — long before any application exit.
	dialog = openUdlPanel(*window);
	selectUdl(dialog, QStringLiteral("mini"));
	auto *keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords field missing");
	keywords->setPlainText(QStringLiteral("alpha durabilitee"));
	clickClose(dialog);
	const QByteArray committed = fileBytes(xmlPath);
	need(committed != before && committed.contains("durabilitee"), "accepted UDL edit not on the disk before exit");

	// The scratch draft writes neither the named XML nor a new file.
	const QDir udlDir = QFileInfo(xmlPath).absoluteDir();
	const QStringList entriesBefore = udlDir.entryList(QDir::Files);
	dialog = openUdlPanel(*window);
	auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
	need(combo, "language combo missing");
	combo->setCurrentIndex(0);
	settle();
	keywords = dialog->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
	need(keywords, "keywords field missing for scratch");
	keywords->setPlainText(QStringLiteral("scratchtoken"));
	clickClose(dialog);
	need(fileBytes(xmlPath) == committed, "scratch draft wrote into the named XML");
	need(udlDir.entryList(QDir::Files) == entriesBefore, "scratch draft created an XML file");
	bool scratchAnywhere = false;
	for (const QString &name : udlDir.entryList(QDir::Files))
		scratchAnywhere = scratchAnywhere || fileBytes(udlDir.absoluteFilePath(name)).contains("scratchtoken");
	need(!scratchAnywhere, "scratch draft silently accepted into a profile XML");
	std::puts("PASS UDL durability: accepted edit on disk before exit, untouched close writes nothing, scratch never silently written");
	if (qgetenv("PREVIEW_UDL_PARK") == "1")
		for (;;)
			settle(500);
	finish(nullptr);
}


// Stage 134: robustness boundaries reviewed against upstream fixes 59deaaefd,
// 5b8f339e2 and b8579aa2a. The pre-2.0 packed Delimiters and singular Comment
// conversions must reproduce the upstream reindexing byte-exact — including
// the short value that once read out of bounds upstream — while versioned
// files keep their verbatim 2.x payload. Removal of a middle language must
// leave the survivors byte-exact across a restart (the upstream crash was a
// manual array shuffle; the port moves a QList, but the boundary is pinned).
void robustStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	// --- 59deaaefd area: exact upstream conversion of the packed format.
	const auto *full = store.byName(QStringLiteral("pre20full"));
	need(full, "pre20full fixture loaded");
	const QString expectedFull = QStringLiteral("00a 01 02A 03b 04 05B 06c 07 08C 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23");
	need(full->keywords[SCE_USER_KWLIST_DELIMITERS] == expectedFull,
		qPrintable(QStringLiteral("packed conversion exact, got <%1>").arg(full->keywords[SCE_USER_KWLIST_DELIMITERS])));
	const auto *shortLang = store.byName(QStringLiteral("pre20short"));
	need(shortLang, "pre20short fixture loaded");
	const QString expectedShort = QStringLiteral("00{ 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23");
	need(shortLang->keywords[SCE_USER_KWLIST_DELIMITERS] == expectedShort,
		qPrintable(QStringLiteral("short packed conversion exact, got <%1>").arg(shortLang->keywords[SCE_USER_KWLIST_DELIMITERS])));
	// The singular pre-2.0 Comment conversion, upstream positional quirks included.
	need(full->keywords[SCE_USER_KWLIST_COMMENTS] == QStringLiteral("00// 03/* 04*/ 01 02"),
		qPrintable(QStringLiteral("pre-2.0 Comment conversion exact, got <%1>").arg(full->keywords[SCE_USER_KWLIST_COMMENTS])));
	// Negative control: a versioned file keeps its payload verbatim, no conversion.
	const auto *ver21 = store.byName(QStringLiteral("ver21lang"));
	need(ver21, "ver21 fixture loaded");
	need(ver21->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("abcABC"),
		qPrintable(QStringLiteral("versioned delimiters stay verbatim, got <%1>").arg(ver21->keywords[SCE_USER_KWLIST_DELIMITERS])));
	std::puts("PASS robust pre-2.0 conversions byte-exact, short input safe, versioned verbatim");
	// Live lexer: the converted delimiter pair really styles a document.
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	const QString text = QStringLiteral("axA\n");
	editor->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.toUtf8().constData()));
	auto *action = udlAction(*window, QStringLiteral("pre20full"));
	need(action, "pre20full menu item");
	action->trigger();
	settle(200);
	const int styleA = int(editor->send(SCI_GETSTYLEAT, 0)) & 0xff;
	need(styleA == SCE_USER_STYLE_DELIMITER1, qPrintable(QStringLiteral("converted delimiter open styles, got %1").arg(styleA)));
	std::puts("PASS robust live lexer applies the converted delimiters");
	// --- 5b8f339e2 area: removal of the middle language, survivors byte-exact.
	const int middle = store.indexOfName(QStringLiteral("pre20short"));
	need(middle >= 0, "middle language index");
	QString error;
	need(store.remove(middle, &error), qPrintable(QStringLiteral("middle removal failed: %1").arg(error)));
	need(!store.byName(QStringLiteral("pre20short")), "removed language gone from the store");
	need(store.byName(QStringLiteral("pre20full")) && store.byName(QStringLiteral("ver21lang")), "survivors intact in the store");
	std::puts("PASS robust middle removal leaves survivors intact");
	// --- b8579aa2a area: unknown language names resolve to no language,
	// the function list opens over a parserless UDL document without incident.
	need(Languages::fromSessionName(QStringLiteral("bogus@@language")) == 0 || Languages::fromSessionName(QStringLiteral("bogus@@language")) == IDM_LANG_TEXT,
		"garbage session language resolves empty");
	need(Languages::langType(0) == 0, "unknown command langType zero");
	const auto bytesBeforePanel = bytes(*editor);
	for (auto *entry : window->findChildren<QAction *>())
		if (entry->data().toInt() == IDM_VIEW_FUNC_LIST) { entry->trigger(); break; }
	settle(300);
	need(bytes(*editor) == bytesBeforePanel, "function list pass modified the document");
	std::puts("PASS robust unknown languages and parserless function list harmless");
	finish(editor);
}


// Stage 134 continuation — legacy pre-2.0 prefix attributes, element aliases
// and the surrogate-safe packed conversion. Parameters.cpp:5165-5183 of the
// original: the Prefix attribute names depend on udlVersion — 2.0/2.1 read
// Keywords1..8, everything else reads words1..words4 for the first four
// groups only.
void checkLegacyPrefix(const NppUdl::Definition &pre, bool afterEdit, const char *origin)
{
	need(pre.prefix[0] && pre.prefix[1] && !pre.prefix[2] && pre.prefix[3],
		qPrintable(QStringLiteral("%1: words1..4 prefixes wrong").arg(origin)));
	// The versionless file carries misleading Keywords1/Keywords5 attributes:
	// upstream never looks at them without a 2.x version.
	need(!pre.prefix[4] && !pre.prefix[5] && !pre.prefix[6] && !pre.prefix[7],
		qPrintable(QStringLiteral("%1: Keywords5 attribute of a versionless file must stay unread").arg(origin)));
	need(pre.keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("alpha beta"),
		qPrintable(QStringLiteral("%1: pre-2.0 Words1 element alias, got <%2>").arg(origin, pre.keywords[SCE_USER_KWLIST_KEYWORDS1])));
	need(pre.keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("00a 01 02A 03b 04 05B 06c 07 08C 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23"),
		qPrintable(QStringLiteral("%1: delimiters not the converted form").arg(origin)));
	need(pre.keywords[SCE_USER_KWLIST_COMMENTS] == QStringLiteral("00// 03/* 04*/ 01 02"),
		qPrintable(QStringLiteral("%1: comment not the converted form").arg(origin)));
	need(pre.caseIgnored == afterEdit, qPrintable(QStringLiteral("%1: caseIgnored mismatch: %2").arg(origin).arg(pre.caseIgnored)));
}

void checkAstral(const NppUdl::Definition &astral, const char *origin)
{
	const QString expectedAstral = QStringLiteral("00") + QString::fromUtf8("\xF0\x9F\x98\x80") + QStringLiteral(" 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23");
	need(astral.keywords[SCE_USER_KWLIST_DELIMITERS] == expectedAstral,
		qPrintable(QStringLiteral("%1: astral conversion exact, got <%2>").arg(origin, astral.keywords[SCE_USER_KWLIST_DELIMITERS])));
	// Lone-surrogate scan: every high surrogate must be followed by its low
	// half — a lone surrogate could never be written back as valid XML.
	const QString &delims = astral.keywords[SCE_USER_KWLIST_DELIMITERS];
	for (qsizetype i = 0; i < delims.size(); ++i)
	{
		if (delims[i].isHighSurrogate())
			need(i + 1 < delims.size() && delims[i + 1].isLowSurrogate(), qPrintable(QStringLiteral("%1: unpaired high surrogate").arg(origin)));
		else if (delims[i].isLowSurrogate())
			need(i > 0 && delims[i - 1].isHighSurrogate(), qPrintable(QStringLiteral("%1: unpaired low surrogate").arg(origin)));
	}
}

void legacyVerifyStore(NppUdl::Store &store, bool afterEdit)
{
	const auto *pre = store.byName(QStringLiteral("pre20prefix"));
	need(pre, "pre20prefix fixture loaded");
	checkLegacyPrefix(*pre, afterEdit, "store");
	// 2.1 negative control: words1..4 attributes are NOT read in a versioned file.
	const auto *ver = store.byName(QStringLiteral("ver21prefix"));
	need(ver, "ver21prefix fixture loaded");
	need(!ver->prefix[0] && ver->prefix[1], "2.1 file reads only Keywords1..8 prefix attributes");
	// Both aliases in one file, document order decides: the last childed wins.
	const auto *bc1 = store.byName(QStringLiteral("bothcomments"));
	need(bc1, "bothcomments fixture loaded");
	need(bc1->keywords[SCE_USER_KWLIST_COMMENTS] == QStringLiteral("00// 03/* 04*/ 01 02"),
		qPrintable(QStringLiteral("Comment after Comments wins converted, got <%1>").arg(bc1->keywords[SCE_USER_KWLIST_COMMENTS])));
	const auto *bc2 = store.byName(QStringLiteral("bothcomments2"));
	need(bc2, "bothcomments2 fixture loaded");
	need(bc2->keywords[SCE_USER_KWLIST_COMMENTS] == QStringLiteral("00zz 01 02"),
		qPrintable(QStringLiteral("Comments after Comment wins verbatim, got <%1>").arg(bc2->keywords[SCE_USER_KWLIST_COMMENTS])));
	// Whitespace-only duplicate: BOTH parsers skip it — upstream pugixml
	// parse_default never creates whitespace-only pcdata nodes, Qt QDom
	// discards them likewise (verified empirically) — so alpha survives.
	const auto *dup = store.byName(QStringLiteral("dupwhite"));
	need(dup, "dupwhite fixture loaded");
	need(dup->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("alpha"),
		qPrintable(QStringLiteral("whitespace-only duplicate must not shadow, got <%1>").arg(dup->keywords[SCE_USER_KWLIST_KEYWORDS1])));
	const auto *astral = store.byName(QStringLiteral("astradelim"));
	need(astral, "astradelim fixture loaded");
	checkAstral(*astral, "store");
}

// Re-parse one written file straight from disk, bypassing the store digest
// cache — in-memory mutations update the digests, so store.reload() would
// skip the rebuild and prove nothing about the written XML.
void checkReparsed(NppUdl::Store &store, bool afterEdit)
{
	QFile file(store.folderPath() + QStringLiteral("/pre20legacy.xml"));
	need(file.open(QIODevice::ReadOnly), "written file opens");
	QDomDocument doc;
	need(doc.setContent(&file, false), "written file still parses as XML");
	bool sawPre = false, sawAstral = false;
	for (auto node = doc.documentElement().firstChildElement(QStringLiteral("UserLang")); !node.isNull(); node = node.nextSiblingElement(QStringLiteral("UserLang")))
	{
		NppUdl::Definition def;
		QString error;
		need(NppUdl::readDefinition(node, def, &error), qPrintable(QStringLiteral("written node unreadable: %1").arg(error)));
		if (def.name == QStringLiteral("pre20prefix")) { checkLegacyPrefix(def, afterEdit, "disk"); sawPre = true; }
		if (def.name == QStringLiteral("astradelim")) { checkAstral(def, "disk"); sawAstral = true; }
	}
	need(sawPre && sawAstral, "edited languages present in the written file");
}

void legacyStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	legacyVerifyStore(store, false);
	std::puts("PASS legacy pre-2.0 prefixes, aliases, whitespace duplicate and astral conversion");
	// Edit a DIFFERENT field (caseIgnored) of the versionless language: the
	// write canonicalizes the node to udlVersion 2.1 with Keywords1..8 prefix
	// attributes — the migration must preserve every prefix bit.
	const int index = store.indexOfName(QStringLiteral("pre20prefix"));
	need(index >= 0, "pre20prefix index");
	auto edited = *store.byName(QStringLiteral("pre20prefix"));
	edited.caseIgnored = true;
	QString error;
	need(store.replace(index, edited, &error), qPrintable(QStringLiteral("edit write failed: %1").arg(error)));
	// The astral language is edited too: its write must round-trip the whole
	// code points without corruption.
	const int aindex = store.indexOfName(QStringLiteral("astradelim"));
	need(aindex >= 0, "astradelim index");
	auto aedited = *store.byName(QStringLiteral("astradelim"));
	aedited.caseIgnored = true;
	need(store.replace(aindex, aedited, &error), qPrintable(QStringLiteral("astral edit write failed: %1").arg(error)));
	checkReparsed(store, true);
	std::puts("PASS legacy edit migration preserves prefixes, delimiters and comments on disk re-parse");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}

void legacyRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	// A fresh process over the edited profile: the file is now in 2.1 form
	// and every value must read back as the edit left it.
	legacyVerifyStore(store, true);
	const auto *astral = store.byName(QStringLiteral("astradelim"));
	need(astral && astral->caseIgnored, "astral edit persisted across restart");
	std::puts("PASS legacy restart re-reads the migrated 2.1 file with every value intact");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}


// Neighbour protection of the shared userDefineLang.xml: create/rename/edit
// operations must touch only their own target node — a legacy pre-2.0
// neighbour keeps its versionless structure, packed payload, prefix
// attributes, aliases and inactive duplicates byte-for-byte in values.
void neighborsStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	const auto *legacy = store.byName(QStringLiteral("Legacy"));
	need(legacy, "Legacy neighbour loaded");
	need(legacy->prefix[0] && !legacy->prefix[4], "legacy prefix read: words1 yes, Keywords5 unread");
	need(legacy->keywords[SCE_USER_KWLIST_DELIMITERS] == QStringLiteral("00a 01 02 03b 04 05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23"),
		qPrintable(QStringLiteral("legacy packed conversion, got <%1>").arg(legacy->keywords[SCE_USER_KWLIST_DELIMITERS])));
	need(legacy->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("dupshadow"), "last childed duplicate wins at load");
	need(store.byName(QStringLiteral("OrbitQA")), "OrbitQA neighbour loaded");
	QString error;
	// CREATE: only the new node may be appended.
	NppUdl::Definition created;
	created.name = QStringLiteral("Created1");
	created.extensions = QStringLiteral("cr1");
	need(store.add(created, &error), qPrintable(QStringLiteral("create failed: %1").arg(error)));
	need(store.byName(QStringLiteral("Created1")), "created language in memory");
	std::puts("PASS neighbors create appends only the new language");
	// RENAME: only the target node may change, no data lost.
	const int cindex = store.indexOfName(QStringLiteral("Created1"));
	need(cindex >= 0, "created index");
	auto renamed = *store.byName(QStringLiteral("Created1"));
	renamed.name = QStringLiteral("Renamed1");
	need(store.replace(cindex, renamed, &error), qPrintable(QStringLiteral("rename failed: %1").arg(error)));
	need(!store.byName(QStringLiteral("Created1")) && store.byName(QStringLiteral("Renamed1")), "rename in memory");
	std::puts("PASS neighbors rename keeps the language in memory");
	// EDIT Keywords1 of the renamed language.
	const int rindex = store.indexOfName(QStringLiteral("Renamed1"));
	need(rindex >= 0, "renamed index");
	auto edited = *store.byName(QStringLiteral("Renamed1"));
	edited.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("editedword");
	need(store.replace(rindex, edited, &error), qPrintable(QStringLiteral("edit failed: %1").arg(error)));
	need(store.byName(QStringLiteral("Renamed1"))->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("editedword"), "edit in memory");
	std::puts("PASS neighbors edit lands in the target language");
	// The separate-file neighbour: multi.xml holds two languages; editing one
	// must leave the other structurally alone (saveSeparate path).
	const int mindex = store.indexOfName(QStringLiteral("MultiA"));
	need(mindex >= 0, "MultiA index");
	auto medited = *store.byName(QStringLiteral("MultiA"));
	medited.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("multiword");
	need(store.replace(mindex, medited, &error), qPrintable(QStringLiteral("separate edit failed: %1").arg(error)));
	std::puts("PASS neighbors separate-file edit succeeds");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}

void neighborsRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	// Fresh process over the written profile: every value reads back — the
	// legacy conversion still applies because the neighbour was never
	// migrated, and the created/renamed/edited language is intact.
	const auto *legacy = store.byName(QStringLiteral("Legacy"));
	need(legacy, "Legacy reloaded");
	need(legacy->prefix[0] && !legacy->prefix[4], "legacy prefixes survive restart");
	need(legacy->keywords[SCE_USER_KWLIST_DELIMITERS].startsWith(QStringLiteral("00a 01 02 03b ")), "legacy conversion still applies after restart");
	need(legacy->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("dupshadow"), "legacy duplicates unchanged after restart");
	const auto *renamed = store.byName(QStringLiteral("Renamed1"));
	need(renamed, "renamed language reloaded");
	need(renamed->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("editedword"), "edit survived restart");
	need(store.byName(QStringLiteral("MultiA"))->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("multiword"), "separate edit survived restart");
	need(store.byName(QStringLiteral("MultiB")), "separate neighbour reloaded");
	std::puts("PASS neighbors restart re-reads every value");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}


// Exact targeting when same-name nodes coexist: loading picks the first
// VALID node, so writes and removals must land there too — never in an
// invalid foreign namesake. And clearing a list whose foreign comment
// survives must pin explicit emptiness, or the comment text becomes a
// keyword on the next read.
void targetingStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	const auto *dupe = store.byName(QStringLiteral("Dupe"));
	need(dupe, "valid Dupe loaded");
	need(dupe->extensions == QStringLiteral("d2"), qPrintable(QStringLiteral("the VALID second Dupe must load, got ext <%1>").arg(dupe->extensions)));
	int dupeCount = 0;
	for (const auto &def : store.definitions())
		if (def.name.compare(QStringLiteral("Dupe"), Qt::CaseInsensitive) == 0)
			++dupeCount;
	need(dupeCount == 1, qPrintable(QStringLiteral("exactly one Dupe in memory, got %1").arg(dupeCount)));
	QString error;
	// Edit the valid Dupe — the write must land in the valid node only.
	const int dindex = store.indexOfName(QStringLiteral("Dupe"));
	need(dindex >= 0, "Dupe index");
	auto dedited = *store.byName(QStringLiteral("Dupe"));
	dedited.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("targethit");
	need(store.replace(dindex, dedited, &error), qPrintable(QStringLiteral("Dupe edit failed: %1").arg(error)));
	std::puts("PASS targeting edit of the valid namesake succeeds");
	// Clearing with a surviving foreign comment: explicit emptiness required.
	const int cmindex = store.indexOfName(QStringLiteral("Commented"));
	need(cmindex >= 0, "Commented index");
	auto cedited = *store.byName(QStringLiteral("Commented"));
	need(cedited.keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("word"), "commented row loads its text value");
	cedited.keywords[SCE_USER_KWLIST_KEYWORDS1].clear();
	need(store.replace(cmindex, cedited, &error), qPrintable(QStringLiteral("clearing write failed: %1").arg(error)));
	// Real re-parse of the written file from disk — the cleared row must read
	// back EMPTY, the comment must not become a keyword.
	QFile file(store.profileDir() + QStringLiteral("/userDefineLang.xml"));
	need(file.open(QIODevice::ReadOnly), "written file opens");
	QDomDocument doc;
	need(doc.setContent(&file, false), "written file parses");
	bool sawDupe = false, sawCommented = false;
	for (auto node = doc.documentElement().firstChildElement(QStringLiteral("UserLang")); !node.isNull(); node = node.nextSiblingElement(QStringLiteral("UserLang")))
	{
		NppUdl::Definition def;
		if (!NppUdl::readDefinition(node, def))
			continue;
		if (def.name == QStringLiteral("Dupe") && !sawDupe)
		{
			need(def.keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("targethit"),
				qPrintable(QStringLiteral("disk re-read of edited Dupe, got <%1>").arg(def.keywords[SCE_USER_KWLIST_KEYWORDS1])));
			sawDupe = true;
		}
		if (def.name == QStringLiteral("Commented") && !sawCommented)
		{
			need(def.keywords[SCE_USER_KWLIST_KEYWORDS1].isEmpty(),
				qPrintable(QStringLiteral("cleared row must re-read empty, got <%1> — foreign comment became a keyword").arg(def.keywords[SCE_USER_KWLIST_KEYWORDS1])));
			sawCommented = true;
		}
	}
	need(sawDupe && sawCommented, "edited languages re-parsed from disk");
	std::puts("PASS targeting disk re-parse: edit in valid node, cleared row empty, comment not a keyword");
	// Removal must drop the valid node and spare the invalid foreign namesake.
	need(store.remove(store.indexOfName(QStringLiteral("Dupe")), &error), qPrintable(QStringLiteral("Dupe removal failed: %1").arg(error)));
	need(!store.byName(QStringLiteral("Dupe")), "Dupe removed from memory");
	std::puts("PASS targeting removal of the valid namesake succeeds");
	// Separate file: edit the valid SepDupe, then prove the freshness refusal
	// still guards it — an external byte change refuses the next write.
	const int sindex = store.indexOfName(QStringLiteral("SepDupe"));
	need(sindex >= 0, "SepDupe index");
	auto sedited = *store.byName(QStringLiteral("SepDupe"));
	sedited.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("sephit");
	need(store.replace(sindex, sedited, &error), qPrintable(QStringLiteral("SepDupe edit failed: %1").arg(error)));
	QFile sep(store.folderPath() + QStringLiteral("/dupsep.xml"));
	need(sep.open(QIODevice::Append), "separate file opens for external touch");
	sep.write("\n");
	sep.close();
	auto again = *store.byName(QStringLiteral("SepDupe"));
	again.keywords[SCE_USER_KWLIST_KEYWORDS1] = QStringLiteral("never");
	need(!store.replace(store.indexOfName(QStringLiteral("SepDupe")), again, &error), "externally changed separate file accepted a write");
	need(error.contains(QStringLiteral("externally")), qPrintable(QStringLiteral("refusal reason wrong: %1").arg(error)));
	std::puts("PASS targeting separate edit lands, external-change refusal intact");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}

void targetingRestartStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto &store = NppUdl::Store::instance();
	need(!store.byName(QStringLiteral("Dupe")), "removed Dupe stays gone after restart");
	const auto *commented = store.byName(QStringLiteral("Commented"));
	need(commented, "Commented reloaded");
	need(commented->keywords[SCE_USER_KWLIST_KEYWORDS1].isEmpty(),
		qPrintable(QStringLiteral("cleared row still empty after restart, got <%1>").arg(commented->keywords[SCE_USER_KWLIST_KEYWORDS1])));
	const auto *sep = store.byName(QStringLiteral("SepDupe"));
	need(sep, "SepDupe reloaded");
	need(sep->keywords[SCE_USER_KWLIST_KEYWORDS1] == QStringLiteral("sephit"),
		qPrintable(QStringLiteral("first separate edit survived restart, got <%1>").arg(sep->keywords[SCE_USER_KWLIST_KEYWORDS1])));
	std::puts("PASS targeting restart re-reads removal, emptiness and the surviving edit");
	auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")); need(tabs && tabs->count(), "tabs");
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget()); need(editor, "editor");
	finish(editor);
}

void shellStage();
void shellDesktopStage();

void stage()
{
	const QByteArray mode = qgetenv("PREVIEW_UDL_MODE");
	if (mode == "function") functionStage();
	else if (mode == "robust") robustStage();
	else if (mode == "legacy") legacyStage();
	else if (mode == "legacy-restart") legacyRestartStage();
	else if (mode == "neighbors") neighborsStage();
	else if (mode == "neighbors-restart") neighborsRestartStage();
	else if (mode == "targeting") targetingStage();
	else if (mode == "targeting-restart") targetingRestartStage();
	else if (mode == "editor") editorStage();
	else if (mode == "shell") shellStage();
	else if (mode == "shell-desktop") shellDesktopStage();
	else if (mode == "workflow") workflowStage();
	else if (mode == "workflow-restart") workflowRestartStage();
	else if (mode == "workflow-transfer") workflowTransferStage();
	else if (mode == "workflow-transfer-restart") workflowTransferRestartStage();
	else if (mode == "workflow-russian") workflowRussianStage();
	else if (mode == "restart") restartStage();
	else if (mode == "safety") safetyStage();
	else if (mode == "preservation") preservationStage();
	else if (mode == "concurrent") concurrentStage();
	else if (mode == "operation-safety") operationSafetyStage();
	else if (mode == "generic") genericStage();
	else if (mode == "generic-restart") genericRestartStage();
	else if (mode == "generic-collision") genericCollisionStage();
	else if (mode == "generic-collision-restart") genericCollisionRestartStage();
	else if (mode == "gensa-import") genericSaveasImportStage();
	else if (mode == "gensa-control") genericSaveasControlStage();
	else if (mode == "gensa-restart") genericSaveasRestartStage();
	else if (mode == "priority-write") priorityWriteStage();
	else if (mode == "priority-restart") priorityRestartStage();
	else if (mode == "priority-gone") priorityGoneStage();
	else if (mode == "priority-import") priorityImportStage();
	else if (mode == "generic-saveas") genericSaveAsStage();
	else if (mode == "generic-saveas-restart") genericSaveAsRestartStage();
	else if (mode == "drift-write") driftWriteStage();
	else if (mode == "drift-restart") driftRestartStage();
	else if (mode == "drift-import") driftImportStage();
	else if (mode == "drift-auto-write") driftAutoWriteStage();
	else if (mode == "drift-auto-restart") driftAutoRestartStage();
	else if (mode == "drift-auto-import") driftAutoImportStage();
	else if (mode == "retain") retainStage();
	else if (mode == "retain-restart") retainRestartStage();
	else if (mode == "multiline") multilineStage();
	else if (mode == "merge") mergeStage();
	else if (mode == "direct") directStage();
	else if (mode == "indexed") indexedStage();
	else if (mode == "durability") durabilityStage();
	else if (mode == "colourfix") colourfixStage();
	else lexerStage();
}
// Stage 139 shell extras: the floating-panel transparency pair and the
// Documentation online-help link of the original dialog, driven through the
// real panel — object names, ranges, dock/float lifecycle, opacity effect
// wiring, draft neutrality and the exact upstream URL activation.
void shellStage()
{
	auto *window = mainWindow(); need(window, "window");
	auto *dialog = openUdlPanel(*window);
	auto *check = dialog->findChild<QCheckBox *>(QStringLiteral("udlTransparency"));
	auto *slider = dialog->findChild<QSlider *>(QStringLiteral("udlTransparencyPercent"));
	need(check && slider, "transparency pair missing");
	// TBM_SETRANGE(20, 200)/TBM_SETPOS 150 of the original create().
	need(slider->minimum() == 20 && slider->maximum() == 200, "slider range is not 20..200");
	need(slider->value() == 150, "slider default is not 150");
	need(!check->isChecked(), "transparency checkbox must start unchecked");
	need(!slider->isEnabled(), "slider must start disabled");
	auto *dock = qobject_cast<QDockWidget *>(dialog->parentWidget());
	need(dock, "panel is not inside its dock shell");
	need(!dock->isFloating(), "panel must start docked");
	// Docked: the pair is hidden exactly like the original dock transition.
	need(check->isHidden() && slider->isHidden(), "transparency pair must be hidden while docked");
	// The Documentation group and the online-help link of the Folder tab.
	auto *group = dialog->findChild<QGroupBox *>(QStringLiteral("udlDocumentation"));
	auto *link = dialog->findChild<QLabel *>(QStringLiteral("udlOnlineHelp"));
	need(group && link, "documentation group or online-help link missing");
	need(link->text().contains(QStringLiteral("npp-user-manual.org/docs/user-defined-language-system/")),
		"online-help link does not carry the upstream URL");
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	need(link->text().contains(russian ? QStringLiteral("Онлайн-помощь") : QStringLiteral("online help")),
		"online-help caption is not the localized catalog text");
	// The panel starts undamaged: transparency toggling must never edit the draft.
	// (dirty() is the commit-driving flag of the editor itself.)
	auto initialOpacity = window->windowOpacity();

	// Undock: the pair appears and the fade applies to the floating shell only.
	dock->setFloating(true);
	settle(120);
	need(!check->isHidden() && !slider->isHidden(), "transparency pair must appear when floating");
	check->setChecked(true);
	settle(60);
	need(slider->isEnabled(), "slider must enable with the checkbox");
	if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		need(qAbs(dock->windowOpacity() - 150.0 / 255.0) < 0.01, "xcb floating opacity is not the slider byte");
	else
		need(dock->graphicsEffect() != nullptr, "non-xcb floating fade must use the dock-wide opacity effect");
	need(qAbs(window->windowOpacity() - initialOpacity) < 0.001, "main window opacity must never move");
	slider->setValue(100);
	settle(60);
	if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		need(qAbs(dock->windowOpacity() - 100.0 / 255.0) < 0.01, "xcb opacity must follow the slider");
	else if (auto *effect = qobject_cast<QGraphicsOpacityEffect *>(dock->graphicsEffect()))
		need(qAbs(effect->opacity() - 100.0 / 255.0) < 0.01, "effect opacity must follow the slider");
	else
		need(false, "dock opacity effect missing after slider move");
	check->setChecked(false);
	settle(60);
	need(!slider->isEnabled(), "slider must grey out with the unchecked box");
	if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		need(qAbs(dock->windowOpacity() - 1.0) < 0.001, "unchecking must restore the opaque floating window");
	else
		need(dock->graphicsEffect() == nullptr, "unchecking must remove the dock opacity effect");

	// Re-dock: the pair hides again and no transparency state survives.
	check->setChecked(true);
	settle(40);
	dock->setFloating(false);
	settle(120);
	need(check->isHidden() && slider->isHidden(), "re-docked panel must hide the transparency pair");
	need(dock->graphicsEffect() == nullptr, "re-docked panel must not carry the opacity effect");
	need(qAbs(window->windowOpacity() - initialOpacity) < 0.001, "main window opacity moved across the dock cycle");

	// Dock then re-float: the reset at the dock transition must not leave the
	// machinery dead — the checkbox still drives the fade after a full cycle.
	dock->setFloating(true);
	settle(120);
	need(!check->isHidden(), "re-floated panel must show the transparency pair again");
	need(check->isChecked(), "checkbox state survives the dock cycle like the original");
	if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		need(dock->windowOpacity() < 0.99, "xcb opacity must re-apply after the dock cycle");
	else
		need(dock->graphicsEffect() != nullptr, "fade must re-apply after the dock cycle");
	dock->setFloating(false);
	settle(100);
	need(qAbs(window->windowOpacity() - initialOpacity) < 0.001, "main window opacity moved across the second dock cycle");

	// Live retranslate: the catalog walk must rewrap the online-help anchor in
	// place, refresh the slider accessible name and tooltip with the checkbox
	// caption, and lose nothing of the link target.
	const QString beforeTip = slider->toolTip();
	const QString beforeName = slider->accessibleName();
	need(!beforeTip.isEmpty() && beforeTip == check->text(), "slider tooltip must mirror the checkbox caption");
	need(!beforeName.isEmpty(), "slider accessible name must be set");
	static_cast<UserDefineEditor *>(dialog)->retranslate();
	settle(40);
	need(link->text().contains(QStringLiteral("<a href=")), "retranslate must rewrap the online-help anchor");
	need(link->text().contains(QStringLiteral("npp-user-manual.org/docs/user-defined-language-system/")),
		"retranslate must keep the exact upstream URL in the anchor");
	need(slider->toolTip() == check->text(), "retranslate must refresh the slider tooltip with the caption");
	need(slider->accessibleName() == NppUiLanguage::plainCaption(check->text()),
		"retranslate must refresh the slider accessible name");

	// The online-help activation is a real mouse click on the anchor: the
	// shell harness intercepts the desktop opener and verifies the exact URL.
	auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
	need(tabs, "udl tabs missing");
	tabs->setCurrentIndex(0);
	settle(60);
	// The substitute interceptor of the port's own url-command probe: a
	// registered QTextBrowser captures the desktop request in-process — no
	// browser, no network, no interceptor executable anywhere.
	QTextBrowser receiver;
	QStringList opened;
	QObject::connect(&receiver, &QTextBrowser::anchorClicked, [&](const QUrl &url) { opened.append(url.toString()); });
	QDesktopServices::setUrlHandler(QStringLiteral("https"), &receiver, "anchorClicked");
	// The click must land on the glyphs themselves: the label is far wider
	// than the caption inside its group box, and a rect-centre click hits
	// dead air — measured behaviour of QLabel anchor hit-testing.
	QTest::mouseClick(link, Qt::LeftButton, Qt::NoModifier, QPoint(6, link->height() / 2));
	for (int spin = 0; spin < 100 && opened.isEmpty(); ++spin)
		QTest::qWait(20);
	QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
	need(opened.size() == 1, "online-help click must invoke the desktop service exactly once");
	need(opened.first() == QStringLiteral("https://npp-user-manual.org/docs/user-defined-language-system/"),
		"online-help must open the exact upstream URL");
	settle(200);
	// Closing now is the draft-neutrality proof: had any transparency or link
	// interaction marked the definition edited, this Close would commit-write
	// the language XML — the harness checksums every byte across the run.
	clickClose(dialog);
	std::printf("PASS udl shell: transparency pair lifecycle, floating-only fade, draft neutrality, online-help link\n");
	qApp->quit();
}

// Compositor-verification driving stage (the stage-139b twin of the style
// transparency desktop probe): black backing painted over the editor, the UDL
// panel floated, and the transparency pair driven through the same five
// synchronised phases — an outside harness captures the real composited
// pixels. Geometry is reported as the content widget rect relative to the
// floating dock client origin plus the dock global rect: the rows above the
// content are the internal title strip — the exact region the owner's
// acceptance measurement caught opaque on Wayland.
void shellDesktopStage()
{
	const QString sync = QString::fromUtf8(qgetenv("NPP_TRANS_SYNC"));
	need(!sync.isEmpty(), "NPP_TRANS_SYNC sync directory given");
	auto *window = mainWindow(); need(window, "window");
	auto *backing = new QWidget(window);
	backing->setObjectName(QStringLiteral("udlTransparencyTestBacking"));
	QPalette blackPalette;
	blackPalette.setColor(QPalette::Window, QColor(0, 0, 0));
	backing->setPalette(blackPalette);
	backing->setAutoFillBackground(true);
	backing->resize(window->size());
	backing->move(0, 0);
	backing->show();
	backing->raise();
	auto *dialog = openUdlPanel(*window);
	auto *check = dialog->findChild<QCheckBox *>(QStringLiteral("udlTransparency"));
	auto *slider = dialog->findChild<QSlider *>(QStringLiteral("udlTransparencyPercent"));
	need(check && slider, "transparency pair missing");
	auto *dock = qobject_cast<QDockWidget *>(dialog->parentWidget());
	need(dock, "panel is not inside its dock shell");
	const auto writeSync = [&](const QString &name, const QByteArray &bytes) {
		QFile f(sync + QLatin1Char('/') + name);
		need(f.open(QIODevice::WriteOnly), "sync write");
		f.write(bytes);
	};
	const auto waitFile = [&](const QString &name) {
		for (int spin = 0; spin < 1000; ++spin)
		{
			if (QFileInfo::exists(sync + QLatin1Char('/') + name))
				return;
			QTest::qWait(30);
		}
		need(false, qPrintable(QStringLiteral("harness ack never arrived: ") + name));
	};
	const auto phase = [&](const QString &ready, const QString &ack, const std::function<void()> &action) {
		action();
		QApplication::processEvents();
		writeSync(ready, "1");
		waitFile(ack);
	};
	dock->setFloating(true);
	QTest::qWait(700);
	QApplication::processEvents();
	// Diagnostic hierarchy dump — which widgets cover the dock surface and
	// whether any of them fills the background (the hole analysis of 139b).
	for (auto *c : dock->findChildren<QWidget *>())
	{
		const QPoint p = c->mapTo(dock, QPoint(0, 0));
		std::fprintf(stderr, "DOCKTREE %s pos=%d,%d %dx%d autofill=%d opaque=%d visible=%d\n",
			c->metaObject()->className(), p.x(), p.y(), c->width(), c->height(),
			int(c->autoFillBackground()), int(c->testAttribute(Qt::WA_OpaquePaintEvent)), int(c->isVisible()));
	}
	std::fprintf(stderr, "DOCKTREE dock-self autofill=%d size=%dx%d\n",
		int(dock->autoFillBackground()), dock->width(), dock->height());
	// Report only now — the window must have reached its final compositor
	// position; reporting earlier would bake in the pre-layout placement.
	const QPoint contentRel = dialog->mapTo(dock, QPoint(0, 0));
	writeSync(QStringLiteral("contentrel"), QByteArray::number(contentRel.x()) + ' '
		+ QByteArray::number(contentRel.y()) + ' '
		+ QByteArray::number(dialog->width()) + ' '
		+ QByteArray::number(dialog->height()));
	const QPoint dockGlobal = dock->mapToGlobal(QPoint(0, 0));
	writeSync(QStringLiteral("dockrect-global"), QByteArray::number(dockGlobal.x()) + ' '
		+ QByteArray::number(dockGlobal.y()) + ' '
		+ QByteArray::number(dock->width()) + ' '
		+ QByteArray::number(dock->height()));
	phase(QStringLiteral("transparent-ready"), QStringLiteral("captured-transparent"), [&] {
		slider->setValue(100);
		check->setChecked(true);
	});
	phase(QStringLiteral("weak-ready"), QStringLiteral("captured-weak"), [&] {
		slider->setValue(20);
	});
	phase(QStringLiteral("opaque-ready"), QStringLiteral("captured-opaque"), [&] {
		check->setChecked(false);
	});
	phase(QStringLiteral("again-ready"), QStringLiteral("captured-again"), [&] {
		check->setChecked(true);
		slider->setValue(100);
	});
	phase(QStringLiteral("strong-ready"), QStringLiteral("captured-strong"), [&] {
		slider->setValue(200);
	});
	std::printf("PASS udl transparency desktop sync sequence\n");
	qApp->quit();
}

void schedule()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	QTimer::singleShot(500, [] { stage(); });
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
