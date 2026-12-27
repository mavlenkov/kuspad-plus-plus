#define _GNU_SOURCE 1 // struct ucred of SO_PEERCRED
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include <ctime>
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <sys/mman.h>

#include <QAction>
#include <QActionGroup>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QApplication>
#include <cstdio>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QSystemTrayIcon>
#include <QComboBox>
#include <QCompleter>
#include <QContextMenuEvent>
#include <QCryptographicHash>
#include <QByteArrayView>
#include <QLibraryInfo>
#include <QTranslator>

#include "ui-language.h"
#include "kwin-keepabove.h"
#include "plugin-api.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDropEvent>
#include <QEventLoop>
#include <QFile>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QColorDialog>
#include <QRadioButton>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QInputDialog>
#include <QElapsedTimer>
#include <QAbstractEventDispatcher>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QDrag>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QPointer>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <QToolBar>
#include <QFrame>
#include <QToolButton>
#include <QDockWidget>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QSet>
#include <QSettings>
#include <QStyle>
#include <QPainter>
#include <QtXml/QDomDocument>
#include <QKeySequenceEdit>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QTabWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QToolButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QAbstractItemView>
#include <sys/file.h>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include "bookmarks.h"
#include "view-modes.h"
#include "clipboard-history.h"
#include "context-menu.h"
#include "column-dialog.h"
#include "default-viewer.h"
#include <gio/gdesktopappinfo.h>
#include "desktop-folders.h"
#include "document-tabs.h"
#include "document-list.h"
#include "document-map.h"
#include "document-peeker.h"
#include "function-list.h"
#include "editor-splitter.h"
#include "edit-commands.h"
#include "edit-extras.h"
#include "editor-status.h"
#include "encodings.h"
#include "new-document-preferences.h"
#include "project-panel.h"
#include "editor-toolbar.h"
#include "find-dialog.h"
#include "findall-error.h"
#include "find-chars-in-range.h"
#include "incremental-find.h"
#include "change-history.h"
#include "character-panel.h"
#include "macro.h"
#include "find-file-paths.h"
#include "file-rename.h"
#include "file-status.h"
#include "file-status-preferences.h"
#include "absent-files.h"
#include "backup-on-save.h"
#include "indentation-preferences.h"
#include "language-menu-preferences.h"
#include "folding.h"
#include "languages.h"
#include "save-filters.h"
#include "user-defined-editor.h"
#include "line-sort.h"
#include "blank-operations.h"
#include "autocompletion.h"
#include "auto-insert.h"
#include "delimiter-preferences.h"
#include "performance-preferences.h"
#include "editing-preferences.h"
#include "margins-preferences.h"
#include "searching-preferences.h"
#include "autocompletion-preferences.h"
#include "comments.h"
#include "hash-tools.h"
#include "about-tools.h"
#include "print-support.h"
#include "print-preferences.h"
#include "locale-sort.h"
#include "log-monitor.h"
#include "mark-styles.h"
#include "mute-sounds.h"
#include "short-title.h"
#include "system-tray.h"
#include "dark-mode.h"
#include "clickable-link.h"
#include "smart-highlight.h"
#include "tag-match.h"
#include "navigation.h"
#include "recent-files.h"
#include "default-directory-preferences.h"
#include "recent-files-preferences.h"
#include "regex-unicode.h"
#include "search-messages.h"
#include "search-results.h"
#include "style-configurator.h"
#include "instance-ipc.h"
#include "session-store.h"
#include "session-view.h"
#include "system-readonly.h"
#include "tab-colours.h"
#include "tab-context.h"
#include "tab-preferences.h"
#include "view-options.h"
#include "windows-dialog.h"
#include "workspace-panel.h"
#include "upstream-menu.h"
#include "shortcut-mapper.h"
#include "ScintillaEditBase.h"
#include "BoostRegexSearch.h"
#include "SciLexer.h"
#include "ILexer.h"
#include "ILoader.h"
#include "Lexilla.h"

namespace {
enum class Encoding : unsigned { Utf8, Utf8Bom, Utf16Le, Utf16Be };

// IDC_EDIT_TOGGLEMACRORECORDING of resource.h (IDCMD+5): a command of the
// original's accelerator table that has no menu item — the shortcut mapper
// still lists it in the Macro category of its Main menu tab with the default
// Ctrl+Shift+R binding of Parameters.cpp:480.
constexpr int toggleMacroRecordingCommand = 50005;

// Upstream accelerator-only ids whose names exist nowhere else in the port —
// only their relative order inside the generated table matters.
constexpr int IDC_PREV_DOC = 50003;
constexpr int IDC_NEXT_DOC = 50004;
constexpr int IDC_EDIT_TOGGLEMACRORECORDING = toggleMacroRecordingCommand;

// Generated by menu-data.py --key-order from the upstream winKeyDefs table:
// the exact priority order of the original's accelerator table. Windows scans
// the ACCEL array linearly and the FIRST matching entry produces the command
// — the deterministic resolution of every key shared by several commands.
#include "shortcut-order.inc"

// One hash built once — a linear scan of the whole table per command per
// keystroke is not acceptable on the typing path.
const QHash<int, int> &acceleratorOrders()
{
	static const QHash<int, int> orders = [] {
		QHash<int, int> map;
		for (int i = 0; i < int(std::size(shortcutOrderWinKeyDefs)); ++i)
			if (!map.contains(shortcutOrderWinKeyDefs[i]))
				map.insert(shortcutOrderWinKeyDefs[i], i);
		return map;
	}();
	return orders;
}

int acceleratorOrder(int id)
{
	return acceleratorOrders().value(id, -1);
}

struct DocumentInfo
{
	const char *endings;
	Encoding encoding;
	unsigned char digest[32];
	unsigned nonRoundtripEncoding;
	bool detectedAnsi;
	// Metadata of the read inode, captured on its descriptor after the read.
	// Zeros when the document does not come from a file snapshot.
	uint64_t device, inode, size;
	int64_t mtimeSec, mtimeNsec, ctimeSec, ctimeNsec;
};

struct DocumentStats
{
	size_t bytes, lines, characters, words, selectedBytes, selectedCharacters, selectedRanges;
};
using CollectStats = bool (*)(void *, DocumentStats *);
struct FileReadOptions
{
	int32_t requested;
	uint32_t defaultEol;
	int32_t ansiCodepage;
	bool openAnsiAsUtf8;
	bool needDigest;
	bool detectEncoding;
};
FileReadOptions readOptions(int requested, const NppNewDocument::Values &defaults, bool detectEncoding)
{
	return {requested, static_cast<uint32_t>(defaults.eolMode), NppEncodings::systemAnsi(), defaults.openAnsiAsUtf8, false, detectEncoding};
}
using Load = const char *(*)(void *, const char *, FileReadOptions, DocumentInfo *);
struct FileIdentity { uint64_t device, inode; };
struct FileLoader
{
	const char *(*prepare)(const char *path, const FileIdentity *identity, const void *searchToken, FileReadOptions options, void **data);
	const char *(*install)(void *view, const void *data, DocumentInfo *info, bool appendLog);
	void (*release)(void *data);
};
using Restore = const char *(*)(void *, const char *, size_t, Encoding, unsigned, const char *, const unsigned char *, size_t, DocumentInfo *);
using TrackEdit = void (*)(ptrdiff_t document, ptrdiff_t view, ptrdiff_t position, ptrdiff_t length, bool inserted, unsigned flags);
using EditorGone = void (*)(ptrdiff_t view);
using ForgetDocument = void (*)(ptrdiff_t document);
using ExportSpellings = const unsigned char *(*)(ptrdiff_t document, size_t *length);
using Save = const char *(*)(void *, void *, DocumentInfo *, bool, bool);
using Search = const char *(*)(void *, unsigned, unsigned, unsigned, const char *, const char *, intptr_t *);

int sciColor(QColor color)
{
	return color.red() | (color.green() << 8) | (color.blue() << 16);
}

void styleEditor(ScintillaEditBase &editor)
{
	const auto palette = editor.palette();
	const auto base = palette.color(QPalette::Base);
	const auto text = palette.color(QPalette::Text);
	const auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont).family().toUtf8();
	editor.sends(SCI_STYLESETFONT, STYLE_DEFAULT, font.constData());
	editor.send(SCI_STYLESETSIZE, STYLE_DEFAULT, 13);
	editor.send(SCI_STYLESETFORE, STYLE_DEFAULT, sciColor(text));
	editor.send(SCI_STYLESETBACK, STYLE_DEFAULT, sciColor(base));
	// Notepad_plus.cpp:451-453 of the original: the monospace check belongs
	// to STYLE_DEFAULT before SCI_STYLECLEARALL so every real style inherits
	// it — ClearStyles copies the whole default including the flag. Scintilla
	// itself verifies the glyph widths and falls back to the general path
	// whenever a style is not monospace or the text is not ASCII.
	editor.send(SCI_STYLESETCHECKMONOSPACED, STYLE_DEFAULT, true);
	editor.send(SCI_STYLECLEARALL);
	// SC_CACHE_PAGE instead of the default SC_CACHE_CARET: positions of the
	// displayed page survive small scrolls — still bounded to the page, no
	// document-wide cache.
	editor.send(SCI_SETLAYOUTCACHE, SC_CACHE_PAGE);
	editor.send(SCI_SETCARETFORE, sciColor(text));
	editor.send(SCI_SETSELFORE, 1, sciColor(palette.color(QPalette::HighlightedText)));
	editor.send(SCI_SETSELBACK, 1, sciColor(palette.color(QPalette::Highlight)));
	editor.send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
	editor.send(SCI_SETMARGINWIDTHN, 0, editor.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, " 999 "));
	editor.send(SCI_SETMARGINWIDTHN, 1, 0);
	editor.send(SCI_SETMARGINLEFT, 0, 8);
	editor.send(SCI_STYLESETFORE, STYLE_LINENUMBER, sciColor(palette.color(QPalette::PlaceholderText)));
	editor.send(SCI_STYLESETBACK, STYLE_LINENUMBER, sciColor(palette.color(QPalette::AlternateBase)));
	editor.send(SCI_SETTABWIDTH, 4);
	editor.send(SCI_SETUSETABS, 0);
}
}

extern "C" intptr_t send_message(void *view, unsigned int id, uintptr_t value, intptr_t data)
{
	return NppRegexUnicode::send(static_cast<ScintillaEditBase *>(view), id, value, data);
}

extern "C" bool search_read_cancelled(const void *token)
{
	return static_cast<const std::atomic_bool *>(token)->load(std::memory_order_relaxed);
}

extern "C" int open_read_nonblocking(const char *path)
{
	return ::open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

extern "C" bool install_document(void *view, const char *bytes, size_t length)
{
	auto *editor = static_cast<ScintillaEditBase *>(view);
	const int options = length > std::numeric_limits<int>::max() ? SC_DOCUMENTOPTION_TEXT_LARGE : SC_DOCUMENTOPTION_DEFAULT;
	auto *loader = reinterpret_cast<Scintilla::ILoader *>(editor->send(SCI_CREATELOADER, length, options));
	if (!loader)
		return false;
	if (length && loader->AddData(bytes, length) != SC_STATUS_OK)
	{
		loader->Release();
		return false;
	}
	// ConvertToDocument transfers the loader's reference. The view takes its own.
	const auto document = reinterpret_cast<intptr_t>(loader->ConvertToDocument());
	editor->send(SCI_SETDOCPOINTER, 0, document);
	editor->send(SCI_RELEASEDOCUMENT, 0, document);
	return true;
}

namespace {
struct SaveDestination
{
	QSaveFile file;
	QString approved;
	NppFileStatus::Observation written;
	int systemError = 0;
	bool targetChanged = false;
	// Batch replacement verifies revisions on a worker thread. At commit time it must
	// not hash the whole target on the interface thread, so any new uncertainty
	// preserves the external file instead of confirming it.
	bool strictRevision = false;

	SaveDestination(const QString &path, QString revision) : file(path), approved(std::move(revision)) {}
};
}

extern "C" bool commit_bytes(void *destination, const char *bytes, size_t length, const char *prefix, size_t prefixLength)
{
	auto &save = *static_cast<SaveDestination *>(destination);
	auto &file = save.file;
	file.setDirectWriteFallback(false);
	if (!file.open(QIODevice::WriteOnly))
	{
		save.systemError = errno;
		return false;
	}
	// QFileDevice reports a failed write only as an unspecified WriteError;
	// preserve the real errno so the user sees ENOSPC or EIO, not "Unknown error".
	if (prefixLength && file.write(prefix, prefixLength) != static_cast<qint64>(prefixLength))
	{
		save.systemError = errno;
		return false;
	}
	const auto size = static_cast<qint64>(length);
	if (size && file.write(bytes, size) != size)
	{
		save.systemError = errno;
		return false;
	}
	if (!file.flush())
	{
		save.systemError = errno;
		return false;
	}
	// Finish potentially slow writeback before checking the target one last time.
	const int fd = file.handle();
	int synced;
	do { synced = ::fdatasync(fd); } while (synced < 0 && errno == EINTR);
	struct stat written{};
	if (synced < 0 || ::fstat(fd, &written) != 0)
	{
		save.systemError = errno;
		return false;
	}
	auto target = NppFileStatus::inspect(file.fileName());
	const bool unchanged = save.strictRevision
		? target.state == NppFileStatus::State::Present && target.stamp == save.approved.section(':', 0, 6)
		: NppFileStatus::matchesRevision(file.fileName(), target, save.approved);
	if (target.readOnly || !unchanged)
	{
		save.targetChanged = true;
		file.cancelWriting();
		return false;
	}
	if (!file.commit())
		return false;
	// A writer can change the file as soon as it appears at the target path.
	// Only the pre-commit snapshot describes the bytes that we wrote.
	save.written.state = NppFileStatus::State::Present;
	save.written.stamp = NppFileStatus::stampFromStat(written);
	return true;
}

extern "C" void hash_file_bytes(const char *prefix, size_t prefixLength, const char *bytes, size_t length, unsigned char *digest)
{
	QCryptographicHash hash(QCryptographicHash::Sha256);
	hash.addData(QByteArrayView(prefix, static_cast<qsizetype>(prefixLength)));
	hash.addData(QByteArrayView(bytes, static_cast<qsizetype>(length)));
	std::memcpy(digest, hash.result().constData(), 32);
}

namespace {
using Source = SessionStore::Kind;
enum class CloseChoice { Ask, Save, Discard };
enum class ReloadMode { KeepPosition, GoToEnd, Monitor };
constexpr auto saveAllConfirmation = "SaveAllConfirm";
// GUIConfig "DetectEncoding" of the original, defaulting to yes like NppGUI.
constexpr auto detectEncodingKey = "DetectEncoding";
// GUIConfig "TaskList" and "MRU" of the original, both defaulting to yes
// like NppGUI::_doTaskList and NppGUI::_styleMRU.
constexpr auto docSwitcherKey = "DocumentSwitcher";
constexpr auto docSwitcherMRUKey = "DocumentSwitcherMRU";
// GUIConfig "docPeekOnTab" and "docPeekOnMap" of the original, both
// defaulting to no like NppGUI::_isDocPeekOnTab and NppGUI::_isDocPeekOnMap.
constexpr auto docPeekOnTabKey = "DocumentPeekOnTab";
constexpr auto docPeekOnMapKey = "DocumentPeekOnMap";
constexpr auto multiSelectionKey = "Editing/multiSelection";
constexpr auto columnToMultiEditKey = "Editing/columnSel2MultiEdit";
constexpr auto rememberSession = "Backup/RememberSession";
constexpr auto periodicBackup = "Backup/Snapshot";
constexpr auto backupInterval = "Backup/IntervalSeconds";
constexpr auto dockLayout = "Panels/Layout";
constexpr auto keepDocumentList = "Panels/KeepDocumentList";
constexpr auto keepClipboardHistory = "Panels/KeepClipboardHistory";
constexpr auto keepCharacterPanel = "Panels/KeepCharacterPanel";
constexpr auto keepFolderWorkspace = "Panels/KeepFolderWorkspace";
constexpr auto keepProjectPanels = "Panels/KeepProjectPanels";
constexpr auto keepDocumentMap = "Panels/KeepDocumentMap";
constexpr auto keepFunctionList = "Panels/KeepFunctionList";
constexpr auto workspaceState = "Panels/FolderWorkspace";
constexpr auto keepFindDialog = "Search/findDlgAlwaysVisible";
constexpr auto preferSearchDisk = "Search/FiF_ignoreunsavedChangesInOpenedFiles";
constexpr auto workspaceSymlinks = "File/isFawSymlinkAllowed";
constexpr auto workspaceFileExtension = "GUI/workspaceExt";
constexpr auto sessionFileExtension = "GUI/sessionExt";
constexpr auto dropOpenFiles = NppDefaultDir::dropFolderKey;
// IDD_PREFERENCE_SUB_GENERAL of the original: menu bar, its right quick
// commands, the status bar and the restart-applied dialog font.
constexpr auto hideMenuBarKey = "Interface/HideMenuBar";
constexpr auto hideRightShortcutsKey = "Interface/HideMenuRightShortcuts";
constexpr auto hideStatusBarKey = "Interface/HideStatusBar";
constexpr auto hideToolBarKey = "Interface/HideToolBar";
// The toolbar visuals persist per theme mode exactly like the dark/lightTb*
// attribute pairs of the original DarkMode section: each mode has its own
// independent icon set, colorization and custom color, and the unconfigured
// defaults differ — standard bitmaps for light, small fluent for dark.
constexpr auto lightToolBarIconSetKey = "Interface/LightToolBarIconSet";
constexpr auto darkToolBarIconSetKey = "Interface/DarkToolBarIconSet";
constexpr auto lightToolBarMonoKey = "Interface/LightToolBarColorMono";
constexpr auto darkToolBarMonoKey = "Interface/DarkToolBarColorMono";
constexpr auto lightToolBarColorKey = "Interface/LightToolBarColorChoice";
constexpr auto darkToolBarColorKey = "Interface/DarkToolBarColorChoice";
constexpr auto lightToolBarCustomColorKey = "Interface/LightToolBarCustomColor";
constexpr auto darkToolBarCustomColorKey = "Interface/DarkToolBarCustomColor";
constexpr auto dialogFontNameKey = "Interface/DialogFontName";
constexpr auto dialogFontSizeKey = "Interface/DialogFontSize";

// The pickable size list of the original's IDC_COMBO_DLG_FONT_SIZE. The
// valid ini range is the original's 8..24 clamp: values outside it are
// invalid input and fall back to the system size, while valid values off
// the pickable list still apply — the page displays them truthfully by
// inserting the real value into the combo.
inline const QVector<int> &dialogFontSizeChoices()
{
	static const QVector<int> sizes{8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24};
	return sizes;
}

std::optional<timespec> modifiedFromStamp(const QString &stamp)
{
	// diskStamp records the original mtime at open/save, including for recovered buffers.
	bool secondsOk = false, nanosOk = false;
	const auto seconds = stamp.section(':', 3, 3).toLongLong(&secondsOk);
	const auto nanos = stamp.section(':', 4, 4).toLong(&nanosOk);
	if (!secondsOk || !nanosOk || nanos < 0 || nanos >= 1000000000)
		return std::nullopt;
	return timespec{static_cast<time_t>(seconds), nanos};
}

struct DocumentState
{
	Source source = Source::Untitled;
	int number = 0;
	QString contentTitle;
	bool tabRenamed = false;
	QString path;
	DocumentInfo info{};
	Encoding savedEncoding = Encoding::Utf8;
	// The disk decoder can differ from the pending save format after conversion.
	int diskEncoding = -1;
	bool ansiMode = false;
	void rememberDecoder(int requested)
	{
		const int encoding = static_cast<int>(info.encoding);
		diskEncoding = encoding > 3 || requested == encoding ? encoding : -1;
	}
	int language = 0;
	bool manualLanguage = false;
	// Buffer::_isLargeFile of the original: fixed once at buffer creation from
	// the on-disk size, never recomputed on reload — the large-file restriction
	// gates styling, word wrap, brace match, auto-completion, smart highlight,
	// clickable links, backup-on-save and the periodic snapshot off it.
	bool largeFile = false;
	// The user dismissed the protection warning bar for this document; clones
	// share the document state, so one dismissal covers every view of it.
	bool largeNoticeDismissed = false;
	bool userReadOnly = false;
	bool diskReadOnly = false;
	bool rememberSystemWriteBits = false;
	mode_t rememberedSystemWriteBits = 0;
	QString systemWriteIdentity;
	QString systemWriteState;
	bool unavailable = false;
	bool availableForReload = false;
	QString declinedReturn;
	LogMonitor *monitoring = nullptr;
	bool refreshingMonitor = false;
	QString sessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
	QString diskStamp;
	// The disk revision the user chose to leave out of the buffer. Save still checks diskStamp.
	QString acknowledgedChange;
	// Clear Change History empties the undo buffer, and in this Scintilla that
	// resets the save point: SCI_GETMODIFY alone can no longer report text that
	// still differs from disk. The flag preserves the unsaved state until the
	// buffer really matches a disk revision again (save, reload, open).
	bool dirtyBeyondUndo = false;
	void recordDiskRevision(const NppFileStatus::Observation &disk)
	{
		diskStamp = NppFileStatus::stampWithDigest(disk.stamp, QByteArray(reinterpret_cast<const char *>(info.digest), sizeof(info.digest)));
		const auto identity = NppSystemReadOnly::identityFromStamp(diskStamp);
		if (!identity.isEmpty() && !systemWriteIdentity.isEmpty() && systemWriteIdentity != identity)
		{
			rememberSystemWriteBits = false;
			rememberedSystemWriteBits = 0;
			systemWriteIdentity.clear();
			systemWriteState.clear();
		}
		acknowledgedChange.clear();
		dirtyBeyondUndo = false;
	}
	bool needsBackup = true;
};

QStringList acceptDroppedFiles(QDropEvent *event)
{
	// acceptLocalFileDrop of document-map.h: strictly copy-or-refuse, since a
	// move-completing drag source may delete the original file.
	return acceptLocalFileDrop(event);
}

// Every Scintilla key binding currently assigned through SCI_ASSIGNCMDKEY,
// in the exact packed form the core matches against. The editor widget uses
// the registry to decide which presses need re-dispatch in translated form:
// a press is rewritten ONLY when a binding actually exists for the
// keyTranslate(VK) code and its modifiers AND the Qt backend's own delivery
// would produce a different key — otherwise nothing changes hands.
QSet<int> assignedScintillaKeyDefs;

// Windows focus restoration for modal dialogs of the original: closing the
// dialog hands keyboard focus back to the control that owned it before — in
// practice the editing surface, so Copy/Cut/Paste and typing reach the
// document again without a click. Qt's own restoration comes back empty when
// the dialog's own focused control dies with it, which stranded every
// focus-routed editor command. QPointer guards against the owner disappearing
// mid-dialog; a control that no longer belongs to this window or cannot take
// focus is not restored, and a null capture restores nothing at all — no
// arbitrary fallback invents a target, so the document never receives input
// that belongs to a search field, a results list or a panel tree.
static void restoreFocusAfterDialog(const QPointer<QWidget> &focusBefore)
{
	if (!focusBefore || !focusBefore->isVisible() || !focusBefore->isEnabled()
		|| focusBefore->focusPolicy() == Qt::NoFocus)
		return;
	// The restoration is deferred past the modal teardown: called synchronously
	// inside exec() unwinding the dialog's own focus-clearing pass still runs
	// afterwards and strips the input right back off the control. On the next
	// event-loop turn the dialog is gone, the owner window is active again and
	// the focus lands for good. The widget itself is the context object, so its
	// destruction mid-dialog cancels the restoration outright.
	QTimer::singleShot(0, focusBefore, [focusBefore] {
		if (!focusBefore || !focusBefore->isVisible() || !focusBefore->isEnabled()
			|| focusBefore->focusPolicy() == Qt::NoFocus)
			return;
		// The restoration is conditional — decided at execution time, not at
		// capture time. It is allowed only when the input is genuinely lost:
		// any focus owner existing now is a newer deliberate choice — the user
		// clicked into the incremental search field, another modal dialog took
		// over, code moved the input — and it always wins; Windows behaves the
		// same because it has no queued restoration at all.
		if (QApplication::focusWidget())
			return;
		// The decisive check for an inactive window, where focusWidget() is
		// null even with a valid focus claim: the window remembers its focus
		// object. The genuine loss keeps the capture itself remembered — the
		// dialog stole nothing but the activation — while any newer claim
		// replaces it, and that claim always wins.
		QWidget *owner = focusBefore->window();
		if (!owner)
			return;
		if (QWindow *handle = owner->windowHandle())
			if (QObject *claimed = handle->focusObject())
				if (claimed != focusBefore)
					return;
		// A newer window of this application holding the activation — another
		// dialog opened meanwhile — owns the input flow as well.
		if (QWidget *active = QApplication::activeWindow())
			if (active != owner)
				return;
		// Activating the window of an application that meanwhile went to the
		// background would steal the desktop input blindly; a foreground-only
		// restoration is the honest equivalent of the Windows behavior.
		if (QGuiApplication::applicationState() != Qt::ApplicationActive)
			return;
		// Activation precedes the focus: a modal dialog owned the active state
		// and nothing hands it back on its own (a plain Qt reproducer loses
		// both the active window and the focus widget for good), so the input
		// would keep going nowhere even with the focus widget stored.
		if (owner)
			owner->activateWindow();
		focusBefore->setFocus(Qt::OtherFocusReason);
	});
}

class DocumentPage final : public ScintillaEditBase
{
public:
	explicit DocumentPage(QWidget *parent, std::shared_ptr<DocumentState> state = std::make_shared<DocumentState>()) :
		ScintillaEditBase(parent), doc(std::move(state))
	{
		// Buffer::getRecentTag of the original lives on the shared document:
		// every representation of a clone carries one recency identity.
		setProperty("nppRecentKey", QVariant::fromValue(reinterpret_cast<quintptr>(doc.get())));
		send(SCI_USEPOPUP, SC_POPUP_NEVER);
		// The pixel-copy scroll of the Qt backend translates the backing store
		// wholesale — the painted frame ring along with the text, since the
		// ring is not part of the document model. ScrollTo emits the signal
		// synchronously after the blit but still before the paint pass, so
		// invalidating the thin ring strips here coalesces into the very same
		// paint event and the frame is repainted in a single pass.
		connect(this, &ScintillaEditBase::verticalScrolled, this, [this](int) {
			if (!property("nppBorderEdge").toBool())
				return;
			const QRect ring = viewport()->rect();
			viewport()->update(QRect(ring.left(), ring.top(), ring.width(), 1));
			viewport()->update(QRect(ring.left(), ring.bottom(), ring.width(), 1));
			viewport()->update(QRect(ring.left(), ring.top() + 1, 1, ring.height() - 2));
			viewport()->update(QRect(ring.right(), ring.top() + 1, 1, ring.height() - 2));
		});
		// The automatic completion/calltip trigger of the original SCN_CHARADDED handler.
		// The SCN_DOUBLECLICK branch of NppNotification.cpp: with exactly Ctrl
		// held the click position is handed to the delimiter selection wired
		// by the window; every other modifier combination keeps Scintilla's
		// own word selection untouched.
		connect(this, &ScintillaEditBase::notify, this, [this](Scintilla::NotificationData *pscn) {
			if (int(pscn->nmhdr.code) != SCN_DOUBLECLICK)
				return;
			if (int(pscn->modifiers) == SCMOD_CTRL && delimiterInput)
			{
				// For some reason Ctrl+DoubleClick on an empty line means that
				// notification->position == -1; the caret position is the
				// fallback of the original.
				const qint64 at = pscn->position != -1 ? pscn->position : send(SCI_GETCURRENTPOS);
				delimiterInput(at);
				return;
			}
			// The else-branch of the original SCN_DOUBLECLICK handler: any
			// non-Ctrl double-click inside a link hotspot opens the address —
			// the delimiter selection of Ctrl+double-click keeps precedence.
			if (int(pscn->modifiers) != SCMOD_CTRL && linkInput && pscn->position != -1)
				linkInput(pscn->position);
		});
		connect(this, &ScintillaEditBase::charAdded, this, [this](int ch) {
			// The maintainIndentation trigger of the original SCN_CHARADDED
			// handler runs before the auto-completion update; it is wired by
			// the window so macro recording/playback can suppress it exactly
			// like NppNotification.cpp does.
			if (autoIndentInput)
				autoIndentInput(ch);
			// Buffer::allowAutoCompletion of the original: the restriction
			// suppresses the automatic completion of large files entirely.
			if (completionSuppressed && completionSuppressed())
				return;
			const auto &dict = NppAutoCompletion::dictionary(doc->language);
			NppAutoCompletion::charAdded(*this, dict, callTip, ch, NppAutoCompletion::Settings::load());
		});
	}
	const std::shared_ptr<DocumentState> doc;
	NppAutoCompletion::CallTipState callTip;
	NppAutoInsert::Tracker<ScintillaEditBase> autoInsertTracker;
	NppMargins::LineWidthFeedback lineWidthFeedback;
	QPointer<QAction> volatileFindNext;
	std::function<void(const QStringList &)> filesDropped;
	std::function<void(DocumentPage *, QMenu *)> fillContextMenu;
	// Editing 1 "Keep selection when right-click outside of selection": when
	// the predicate holds, a right button press inside the editing area never
	// reaches Scintilla, so the caret and the selection survive — the context
	// menu itself is a separate event and still opens.
	std::function<bool()> keepSelectionOnRightClick;
	bool blockInputC0 = true; // ScintillaViewParams::_npcNoInputC0 of the original
	std::function<bool(QKeyEvent *)> editShortcutFallback;
	std::function<void(int)> autoIndentInput;
	std::function<void()> applyIndentation;
	std::function<void(qint64)> delimiterInput;
	std::function<void(qint64)> linkInput;
	std::function<bool()> stylingSuppressed;
	std::function<bool()> completionSuppressed;
	std::function<void()> applyWordChars;
	std::function<void()> applyLexerExtras;
	// An empty document cannot represent positions, folds or bookmarks from the session.
	std::optional<NppSession::File> deferredView;

	QString name() const
	{
		if (doc->source != Source::File && !doc->contentTitle.isEmpty())
			return doc->contentTitle;
		switch (doc->source)
		{
			case Source::File:
				return QFileInfo(doc->path).fileName();
			case Source::Example:
				return NppUiLanguage::port("document.example");
			case Source::Untitled:
				return NppUiLanguage::misc("tab-untitled-string") + QString::number(doc->number);
		}
		return {};
	}

	QString suggestedPath() const
	{
		if (doc->source == Source::File)
			return doc->path;
		if (doc->source == Source::Example && !doc->tabRenamed)
			return NppUiLanguage::port("document.example-copy");
		const QString title = name();
		if (!doc->contentTitle.isEmpty() && title.contains('.'))
			return title;
		const auto extension = Languages::defaultExtension(doc->language);
		return extension.isEmpty() ? title : title + '.' + extension;
	}

	bool isUnchangedEmptyDraft() const
	{
		return doc->source == Source::Untitled && !isDirty() && send(SCI_GETLENGTH) == 0;
	}

	bool isReplaceableDraft() const { return !doc->tabRenamed && isUnchangedEmptyDraft(); }

	bool isDirty() const
	{
		return !doc->unavailable && (send(SCI_GETMODIFY) || doc->dirtyBeyondUndo || doc->info.encoding != doc->savedEncoding || !doc->acknowledgedChange.isEmpty());
	}

	void setMultiEditing(bool enabled, bool convertColumns)
	{
		send(SCI_SETMULTIPLESELECTION, enabled);
		_convertColumns = enabled && convertColumns;
	}

	QIcon statusIcon(bool dirty) const
	{
		static const QIcon saved(":/tabs/saved.ico"), unsaved(":/tabs/unsaved.ico"), readOnly(":/tabs/readonly.ico");
		static const QIcon darkSaved(":/tabs/dark-saved.ico"), darkUnsaved(":/tabs/dark-unsaved.ico"), darkReadOnly(":/tabs/dark-readonly.ico");
		static const QIcon diskReadOnly(":/tabs/system-readonly.ico"), darkDiskReadOnly(":/tabs/dark-system-readonly.ico");
		static const QIcon monitored(":/tabs/monitoring.ico"), darkMonitored(":/tabs/dark-monitoring.ico");
		const bool dark = palette().color(QPalette::Base).lightness() < 128;
		if (doc->monitoring)
			return dark ? darkMonitored : monitored;
		if (doc->diskReadOnly || doc->unavailable)
			return dark ? darkDiskReadOnly : diskReadOnly;
		if (send(SCI_GETREADONLY))
			return dark ? darkReadOnly : readOnly;
		if (dirty)
			return dark ? darkUnsaved : unsaved;
		return dark ? darkSaved : saved;
	}

	int detectLanguage(const QString &path) const
	{
		const auto size = send(SCI_GETLENGTH);
		const auto ptr = reinterpret_cast<const char *>(send(SCI_GETRANGEPOINTER, 0, size));
		return Languages::detect(path, QByteArray::fromRawData(ptr, size));
	}

	// The WS_BORDER/WS_EX_CLIENTEDGE frame of the original editor window: when
	// the Margins/Border/Edge page keeps the border edge on (the default), a
	// one-pixel frame is painted over the outermost surface pixel — never a
	// QFrame, which would shift the text geometry unlike the Win32 border.
	// The surface is the viewport of the scroll area: painting is only legal
	// there, and this paintEvent is the viewport forward of QAbstractScrollArea.
	void paintEvent(QPaintEvent *event) override
	{
		ScintillaEditBase::paintEvent(event);
		if (!property("nppBorderEdge").toBool())
			return;
		QPainter frame(viewport());
		frame.setPen(palette().color(QPalette::Shadow));
		frame.drawRect(viewport()->rect().adjusted(0, 0, -1, -1));
	}

	bool setLanguage(int id, bool force = false, bool sharedLexer = false)
	{
		if (id == doc->language && !force)
			return true;
		// SC_DOCUMENTOPTION_STYLES_NONE of the original: a large-file document
		// never receives lexer styling no matter which language the buffer
		// carries — the lexer is never even run, so nothing is ever styled.
		if (stylingSuppressed && stylingSuppressed())
		{
			send(SCI_SETILEXER, 0, 0);
			doc->language = id;
			if (applyIndentation)
				applyIndentation();
			if (applyWordChars)
				applyWordChars();
			return true;
		}
		if (!Languages::apply(*this, id, sharedLexer))
			return false;
		ViewOptions::languageChanged(*this, id);
		NppFolding::languageChanged(*this, id);
		doc->language = id;
		// Scintilla keeps tab settings per document, and a language switch is
		// exactly the setTabSettings moment of the original — including the
		// reinstall case, where a fresh document starts at Scintilla defaults.
		if (applyIndentation)
			applyIndentation();
		// activateBuffer of the original calls setWordChars after the language
		// setup on every buffer switch.
		if (applyWordChars)
			applyWordChars();
		// setSqlLexer of the original applies the configured
		// sql.backslash.escapes on every lexer (re)install.
		if (applyLexerExtras)
			applyLexerExtras();
		return true;
	}

protected:
	// The base ScintillaEditBase accepts any URL payload on enter and move
	// unconditionally — including move-only drags the drop itself would
	// refuse. File payloads go through the same strictly copy-or-refuse
	// helper in every phase; text keeps the ordinary editing path.
	void dragEnterEvent(QDragEnterEvent *event) override
	{
		if (!event->mimeData()->hasUrls())
			return ScintillaEditBase::dragEnterEvent(event);
		acceptDroppedFiles(event);
	}

	void dragMoveEvent(QDragMoveEvent *event) override
	{
		if (!event->mimeData()->hasUrls())
			return ScintillaEditBase::dragMoveEvent(event);
		acceptDroppedFiles(event);
	}

	void dropEvent(QDropEvent *event) override
	{
		if (!event->mimeData()->hasUrls())
			return ScintillaEditBase::dropEvent(event);
		const auto paths = acceptDroppedFiles(event);
		if (!paths.isEmpty())
			filesDropped(paths);
	}

	void contextMenuEvent(QContextMenuEvent *event) override
	{
		const bool mouse = event->reason() == QContextMenuEvent::Mouse;
		setFocus(mouse ? Qt::MouseFocusReason : Qt::OtherFocusReason);
		const qreal scale = NppBookmarks::coordinateScale(*this);
		QPoint position = event->globalPos();
		if (mouse)
		{
			// Let Scintilla keep selections under the pointer, including rectangular selections.
			auto point = event->pos() * scale;
			// The mirrored RTL surface receives mirrored input like every other mouse path.
			if (rtlSurface())
				point.setX(NppTextDirection::mirrorX(point.x(), viewport()->width()));
			QContextMenuEvent hit(event->reason(), point, position, event->modifiers());
			ScintillaEditBase::contextMenuEvent(&hit);
		}
		else
		{
			const auto caret = send(SCI_GETCURRENTPOS);
			const int x = send(SCI_POINTXFROMPOSITION, 0, caret);
			const int y = send(SCI_POINTYFROMPOSITION, 0, caret) + send(SCI_TEXTHEIGHT, send(SCI_LINEFROMPOSITION, caret));
			const auto point = QPoint(x, y) / scale;
			const auto bounds = viewport()->rect();
			position = viewport()->mapToGlobal(QPoint(qBound(0, point.x(), bounds.right()), qBound(0, point.y(), bounds.bottom())));
		}
		event->accept();

		auto *menu = new QMenu(this);
		menu->setObjectName(QStringLiteral("editorContextMenu"));
		connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
		if (fillContextMenu)
			fillContextMenu(this, menu);
		menu->popup(position);
	}

	bool event(QEvent *event) override
	{
		const auto type = event->type();
		if (type == QEvent::ShortcutOverride || type == QEvent::KeyPress)
		{
			const auto *key = static_cast<QKeyEvent *>(event);
			// XKB can deliver Ctrl+Alt+F3 as XF86Switch_VT_3. Qt then matches Ctrl+F3.
			constexpr quint32 switchVt3 = 0x1008fe03;
			if (key->nativeVirtualKey() == switchVt3 && key->modifiers() == (Qt::ControlModifier | Qt::AltModifier)
				&& volatileFindNext && volatileFindNext->isEnabled())
			{
				event->accept();
				if (type == QEvent::KeyPress)
					volatileFindNext->trigger();
				return true;
			}
			// The physical Delete key has special handling at multiple line endings.
			if (type == QEvent::ShortcutOverride && key->key() == Qt::Key_Delete && key->modifiers() == Qt::NoModifier && send(SCI_GETSELECTIONS) > 1)
			{
				event->accept();
				return true;
			}
		}
		return ScintillaEditBase::event(event);
	}

	// Mirrored mouse input for the RTL surface: the painting mirror flips
	// every coordinate across the viewport width exactly like the OS does for
	// the original WS_EX_LAYOUTRTL window, so the input must arrive mirrored
	// as well — clicking the visible glyph then hits exactly that character.
	// Scintilla itself never learns about the transformation.
	bool rtlSurface() const
	{
		return viewport() && viewport()->property("nppRTL").toBool();
	}

	QMouseEvent mirroredMouseEvent(QMouseEvent *event) const
	{
		const QPointF mirrored(NppTextDirection::mirrorX(event->position().x(), viewport()->width()), event->position().y());
		return QMouseEvent(event->type(), mirrored, event->scenePosition(), event->globalPosition(),
			event->button(), event->buttons(), event->modifiers(), event->source());
	}

	void mousePressEvent(QMouseEvent *event) override
	{
		auto mirrored = mirroredMouseEvent(event);
		const bool rtl = rtlSurface();
		if (event->button() == Qt::RightButton && keepSelectionOnRightClick && keepSelectionOnRightClick())
		{
			// WM_RBUTTONDOWN of ScintillaEditView.cpp: only clicks in the
			// editing area are swallowed; the margins keep the default press.
			const auto &hit = rtl ? mirrored : *event;
			const qreal scale = NppBookmarks::coordinateScale(*this);
			const auto clickX = static_cast<long>(hit.position().x() * scale);
			const auto marginX = static_cast<long>(send(SCI_POINTXFROMPOSITION, 0, 0) + send(SCI_GETXOFFSET, 0, 0));
			if (clickX >= marginX)
			{
				event->accept();
				return;
			}
		}
		if (!rtl)
			return ScintillaEditBase::mousePressEvent(event);
		ScintillaEditBase::mousePressEvent(&mirrored);
	}

	void mouseReleaseEvent(QMouseEvent *event) override
	{
		if (!rtlSurface())
			return ScintillaEditBase::mouseReleaseEvent(event);
		auto mirrored = mirroredMouseEvent(event);
		ScintillaEditBase::mouseReleaseEvent(&mirrored);
	}

	void mouseDoubleClickEvent(QMouseEvent *event) override
	{
		if (!rtlSurface())
			return ScintillaEditBase::mouseDoubleClickEvent(event);
		auto mirrored = mirroredMouseEvent(event);
		ScintillaEditBase::mouseDoubleClickEvent(&mirrored);
	}

	void mouseMoveEvent(QMouseEvent *event) override
	{
		if (!rtlSurface())
			return ScintillaEditBase::mouseMoveEvent(event);
		auto mirrored = mirroredMouseEvent(event);
		ScintillaEditBase::mouseMoveEvent(&mirrored);
	}

	void inputMethodEvent(QInputMethodEvent *event) override
	{
		// The WM_CHAR swallow of the original: control characters never reach
		// the document while the Editing 2 preference says so. Qt's own key
		// path already drops non-printable key text, so an IME commit string
		// (Ctrl+Shift+U input and friends) is the only way they can arrive.
		QString commit = event->commitString();
		bool dropped = false;
		if (blockInputC0 && !commit.isEmpty())
		{
			QString allowed;
			for (const QChar ch : commit)
			{
				const ushort code = ch.unicode();
				if (code <= 31 || code == 127)
				{
					dropped = true;
					continue;
				}
				allowed.append(ch);
			}
			if (dropped)
				commit = allowed;
		}
		if (dropped && commit.isEmpty())
		{
			// A fully refused commit must not become a deletion: the base
			// implementation always applies replacementStart/Length with
			// DeleteChars before looking at the commit text, so swallowing
			// U+0001 would otherwise eat the replaced range, the selection,
			// undo history and the clean state. The refusal is still forwarded
			// with the replacement stripped and the commit emptied: the base
			// then performs its regular TentativeUndo of any interrupted
			// composition (the Ctrl+Shift+U digits of preedit vanish, the
			// original bytes and the save point come back) and leaves the
			// selection alone when no composition was active. An intentionally
			// empty commit of the IME (no characters dropped) never takes
			// this branch and keeps its deleting replacement.
			QInputMethodEvent refused(event->preeditString(), event->attributes());
			ScintillaEditBase::inputMethodEvent(&refused);
			event->accept();
			return;
		}
		// Qt's replacement delete-then-insert is two undo actions upstream of
		// this port cannot change in scintilla/, so every replacing commit is
		// wrapped into a single undo group here: Undo restores the replaced
		// range together with the inserted text, for plain and mixed commits
		// alike, whether or not the C0 filter dropped anything. On a read-only
		// document the base returns before touching anything — and even an
		// empty group would rewrite the mayCoalesce flags of the surrounding
		// typing in UndoHistory::Begin/EndUndoAction, splitting the user's
		// run of typed characters apart, so no group is opened there.
		const bool replacing = event->replacementLength() != 0 && !send(SCI_GETREADONLY);
		if (dropped)
		{
			QInputMethodEvent filtered(event->preeditString(), event->attributes());
			filtered.setCommitString(commit, event->replacementStart(), event->replacementLength());
			if (replacing)
				send(SCI_BEGINUNDOACTION);
			ScintillaEditBase::inputMethodEvent(&filtered);
			if (replacing)
				send(SCI_ENDUNDOACTION);
			event->accept();
			return;
		}
		if (replacing)
			send(SCI_BEGINUNDOACTION);
		ScintillaEditBase::inputMethodEvent(event);
		if (replacing)
			send(SCI_ENDUNDOACTION);
	}

	void keyPressEvent(QKeyEvent *key) override
	{
		// QAction shortcuts die with the enabled state, but enableCommand of
		// the original is only the visual menu state: the accelerator reaches
		// the command regardless. Qt delivers the key here exactly when no
		// enabled shortcut consumed it, so a matching Cut/Copy keypress is
		// run directly — the selection update behind it is idle-queued in
		// Scintilla and the menu state may lag a keystroke behind.
		if (editShortcutFallback && editShortcutFallback(key))
		{
			key->accept();
			return;
		}
		if ((key->key() == Qt::Key_Menu && key->modifiers() == Qt::NoModifier) ||
			(key->key() == Qt::Key_F10 && key->modifiers() == Qt::ShiftModifier))
		{
			QContextMenuEvent menu(QContextMenuEvent::Keyboard, {}, {});
			contextMenuEvent(&menu);
			key->accept();
			return;
		}
		// Preferences > Auto-Completion use-ENTER/use-TAB: with the key disabled the
		// popup is cancelled first and the key keeps its normal meaning, like upstream.
		if (send(SCI_AUTOCACTIVE) && key->modifiers() == Qt::NoModifier &&
			(key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter || key->key() == Qt::Key_Tab))
		{
			const auto settings = NppAutoCompletion::Settings::load();
			const bool enterKey = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
			if ((enterKey && !settings.useEnter) || (!enterKey && !settings.useTab))
				send(SCI_AUTOCCANCEL);
		}
		const auto mode = send(SCI_GETSELECTIONMODE);
		const bool rectangle = mode == SC_SEL_RECTANGLE || mode == SC_SEL_THIN;
		if (key->key() == Qt::Key_Delete && key->modifiers() == Qt::NoModifier && NppEdit::deleteAtLineEnds(*this, rectangle))
		{
			key->accept();
			return;
		}
		if (_convertColumns && rectangle && !(key->modifiers() & (Qt::AltModifier | Qt::MetaModifier)))
		{
			switch (key->key())
			{
				case Qt::Key_Escape:
				{
					const auto caret = send(SCI_GETSELECTIONNCARET, send(SCI_GETMAINSELECTION));
					send(SCI_SETSELECTION, caret, caret);
					[[fallthrough]];
				}
				case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down:
				case Qt::Key_Home: case Qt::Key_End: case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Backspace:
					send(SCI_CHANGESELECTIONMODE, SC_SEL_STREAM);
					send(SCI_SETMOVEEXTENDSSELECTION, false);
					break;
			}
		}
		// Scintilla key bindings are VK-based (shortcuts.xml of the original,
		// keyTranslate'd at SCI_ASSIGNCMDKEY time: OEM_2..OEM_6 become their
		// ASCII characters, the keypad operators become SCK codes, everything
		// else — VK_OEM_1/7, comma, period, the F-keys — passes through as the
		// raw VK). The Qt backend instead hands the core either its own fixed
		// SCK translation or the raw Qt key code, which is a different value
		// space entirely (Qt::Key_F10 is 0x01000039 where Windows delivers
		// 0x79, Qt::Key_Semicolon is 0x3b where a binding stores VK_OEM_1 of
		// 0xba, and the keypad operators share one Qt key with the main-row
		// punctuation so the backend cannot even tell them apart). A press is
		// therefore re-dispatched exactly once in the keyTranslate(VK) form —
		// but ONLY when all of these hold: a binding actually exists for that
		// translated key with exactly these modifiers, and the Qt delivery
		// would produce a DIFFERENT key code. The binding test keeps unbound
		// punctuation and plain text input on the untouched path; the
		// difference test keeps keys whose Qt delivery already matches (the
		// zoom operators Ctrl+minus / Ctrl+KP_Subtract / Ctrl+KP_Add reach
		// SCK_SUBTRACT/SCK_ADD through the backend itself, and the main-row
		// slash already arrives as '/') on their single established delivery,
		// so nothing executes twice.
		const bool keypadPress = key->modifiers() & Qt::KeypadModifier;
		if (const int vk = NppShortcutMapper::vkForQtKey(key->key(), keypadPress,
			key->modifiers() & Qt::ShiftModifier, key->nativeScanCode()))
		{
			const int translated = NppShortcutMapper::scintillaKeyCode(vk);
			int modifiers = 0;
			if (key->modifiers() & Qt::ShiftModifier) modifiers |= SCMOD_SHIFT;
			if (key->modifiers() & Qt::ControlModifier) modifiers |= SCMOD_CTRL;
			if (key->modifiers() & Qt::AltModifier) modifiers |= SCMOD_ALT;
			if (translated != NppShortcutMapper::qtBackendKeyCode(key->key())
				&& assignedScintillaKeyDefs.contains(translated + (modifiers << 16)))
			{
				QKeyEvent rerouted(key->type(), translated, key->modifiers(), key->text(), key->isAutoRepeat(), key->count());
				ScintillaEditBase::keyPressEvent(&rerouted);
				key->accept();
				return;
			}
		}
		ScintillaEditBase::keyPressEvent(key);
	}

private:
	bool _convertColumns = true;
};

QString fileKey(const QString &path)
{
	const QFileInfo file(path);
	const auto canonical = file.canonicalFilePath();
	if (!canonical.isEmpty())
		return canonical;
	// A missing tab can still be reached through a symlink to its parent directory.
	const auto parent = file.dir().canonicalPath();
	return parent.isEmpty() ? QDir::cleanPath(file.absoluteFilePath()) : QDir(parent).filePath(file.fileName());
}

bool isTrashableFile(const QString &path, const struct stat &info)
{
	return S_ISREG(info.st_mode) || (S_ISLNK(info.st_mode) && !QFileInfo(path).isDir());
}

bool confirmFileChange(QMessageBox &dialog, QMessageBox::StandardButton defaultButton = QMessageBox::No,
	QMessageBox::StandardButton escapeButton = QMessageBox::No)
{
	// KDE's native message helper can give Yes keyboard focus even when No is the default.
	dialog.setTextFormat(Qt::PlainText);
	dialog.setDefaultButton(defaultButton);
	dialog.setEscapeButton(escapeButton);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
	dialog.setOption(QMessageBox::Option::DontUseNativeDialog);
	dialog.exec();
#else
	// Older Qt selects the widget implementation at show time. Restore the application setting
	// before entering the event loop so other dialogs keep their native behavior.
	QEventLoop loop;
	QObject::connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
	const bool original = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	dialog.setModal(true);
	dialog.show();
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, original);
	if (dialog.isVisible())
		loop.exec(QEventLoop::DialogExec);
#endif
	return dialog.result() == QMessageBox::Yes || dialog.result() == QMessageBox::Ok;
}

QString textForFind(ScintillaEditBase &editor, bool limitToFindField = true, bool expand = true, sptr_t maxCharacters = 1024);
QString textForFindWithSettings(ScintillaEditBase &editor, const QSettings &prefs);

// One saved user command of shortcuts.xml <UserDefinedCommands>: the exact
// attribute format of the original (name, Ctrl/Alt/Shift yes|no, Key as the
// numeric Windows VK code — letters/digits share ASCII, F-keys 0x70+).
struct RunUserCommand
{
	QString name;
	QString cmdline;
	bool ctrl = false, alt = false, shift = false;
	int key = 0; // Windows VK code as stored in shortcuts.xml; 0 = no shortcut

	QKeySequence sequence() const
	{
		return NppShortcutMapper::KeyStroke{ctrl, alt, shift, key}.sequence();
	}
};

// Empirically verified on the real widget: QKeySequenceEdit preserves the
// shift bit of shifted characters, but DROPS the keypad bit (Ctrl+KP_Plus
// comes out as Ctrl+Key_Plus) and carries no scan code. This filter only
// observes the physical presses inside the edit — never consuming them — so
// the saved stroke keeps keypad, shift and scan exactly as delivered.
class KeySequenceCaptureFilter : public QObject
{
public:
	int key = 0;
	bool ctrl = false, alt = false, shift = false, keypad = false, meta = false;
	quint32 scan = 0;

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::KeyPress)
		{
			auto *press = static_cast<QKeyEvent *>(event);
			switch (press->key())
			{
				case Qt::Key_Control:
				case Qt::Key_Shift:
				case Qt::Key_Alt:
				case Qt::Key_Meta:
					break;
				default:
					key = press->key();
					ctrl = press->modifiers() & Qt::ControlModifier;
					alt = press->modifiers() & Qt::AltModifier;
					shift = press->modifiers() & Qt::ShiftModifier;
					keypad = press->modifiers() & Qt::KeypadModifier;
					meta = press->modifiers() & Qt::MetaModifier;
					scan = press->nativeScanCode();
			}
		}
		return QObject::eventFilter(watched, event);
	}
};

// The stroke of a shortcut edit: the physical capture wins whenever it
// matches the sequence the widget settled on (same key, same ctrl/alt) —
// it is the only source of the keypad bit and the scan code. Programmatic
// or foreign sequences fall back to the sequence itself.
inline void strokeOfSequenceEdit(const QKeySequenceEdit *edit, const KeySequenceCaptureFilter *capture,
	bool &ctrl, bool &alt, bool &shift, int &vk, bool *metaOut = nullptr)
{
	ctrl = alt = shift = false;
	vk = 0;
	if (metaOut)
		*metaOut = false;
	const QKeySequence sequence = edit->keySequence();
	if (sequence.isEmpty())
		return;
	const int combined = sequence[0].toCombined();
	ctrl = (combined & int(Qt::ControlModifier)) != 0;
	alt = (combined & int(Qt::AltModifier)) != 0;
	shift = (combined & int(Qt::ShiftModifier)) != 0;
	bool meta = (combined & int(Qt::MetaModifier)) != 0;
	bool keypad = (combined & int(Qt::KeypadModifier)) != 0;
	quint32 scan = 0;
	const int qtKey = combined & ~int(Qt::KeyboardModifierMask);
	if (capture && capture->key == qtKey && capture->ctrl == ctrl && capture->alt == alt && capture->shift == shift)
	{
		keypad = capture->keypad;
		meta = capture->meta;
		scan = capture->scan;
	}
	if (metaOut)
		*metaOut = meta;
	vk = NppShortcutMapper::vkForQtKey(qtKey, keypad, shift, scan);
}

// The acceptability rule of the original subdialog (shortcut.h isValid plus
// the IDOK enablement): the trimmed name must be non-empty; the shortcut may
// be absent entirely, but a present one must resolve to a supported key —
// an unknown key is never silently stored as Key=0 — and letters, digits,
// space, caps lock, backspace and return need Ctrl or Alt so plain typing
// can never fire a user command.
inline bool shortcutSaveInputValid(const QLineEdit *name, const QKeySequenceEdit *edit,
	const KeySequenceCaptureFilter *capture)
{
	if (name->text().trimmed().isEmpty())
		return false;
	bool ctrl = false, alt = false, shift = false, meta = false;
	int vk = 0;
	strokeOfSequenceEdit(edit, capture, ctrl, alt, shift, vk, &meta);
	if (meta)
		return false;
	if (!edit->keySequence().isEmpty() && !vk)
		return false;
	return NppShortcutMapper::isValidShortcutStroke(ctrl, alt, vk);
}

// The original keeps IDOK disabled while the input is invalid — wrong input
// can neither close the dialog nor reach the file. The accept signal is
// gated as a backstop so Enter shares the exact same rule.
inline void wireShortcutSaveValidation(QDialog *dialog, QLineEdit *name, QKeySequenceEdit *edit,
	KeySequenceCaptureFilter *capture, QDialogButtonBox *buttons)
{
	QAbstractButton *acceptButton = nullptr;
	for (auto *button : buttons->buttons())
		if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole)
			acceptButton = button;
	const auto valid = [name, edit, capture] {
		return shortcutSaveInputValid(name, edit, capture);
	};
	const auto update = [acceptButton, valid] {
		if (acceptButton)
			acceptButton->setEnabled(valid());
	};
	QObject::connect(name, &QLineEdit::textChanged, dialog, update);
	QObject::connect(edit, &QKeySequenceEdit::keySequenceChanged, dialog, update);
	QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [dialog, valid] {
		if (valid())
			dialog->accept();
	});
	update();
}

// The WM_ENTERMENULOOP mechanism of the original: while the menu bar is
// hidden (user preference or a special view mode), a bare Alt press-release
// or F10 still reaches menu navigation — the bar reappears for exactly the
// duration of the interaction and disappears again when the menu loop exits.
// Qt implements no such activation itself, so the window installs this
// application-wide filter: bare Alt means a press and release of the Alt key
// with no other key in between (any mnemonic combination like Alt+F clears
// the candidate, so mnemonics and Alt-bearing shortcuts are never touched),
// and F10 without modifiers activates directly. The activation itself lives
// in PreviewWindow::menuAccessKey.
class MenuAccessFilter final : public QObject
{
public:
	std::function<void(bool f10)> activate;
	std::function<bool(int key)> navigate;

	bool eventFilter(QObject *, QEvent *event) override
	{
		if (!activate)
			return false;
		if (event->type() == QEvent::KeyPress)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			if (navigate && (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right)
				&& key->modifiers() == Qt::NoModifier && !key->isAutoRepeat() && navigate(key->key()))
				return true;
			if (key->key() == Qt::Key_F10 && key->modifiers() == Qt::NoModifier && !key->isAutoRepeat())
			{
				// The platform menu system re-delivers the activating press
				// while the popup grab settles — copies of the SAME press
				// arrive without an intervening release, and only those must
				// be ignored: a physically independent second press is always
				// preceded by the release of the first one, however quickly
				// the user types, so the toggle-off is never swallowed. A
				// press without any release for a whole second is no longer
				// credible as a copy — focus theft can eat a release, and a
				// genuinely held key would have auto-repeated instead.
				const bool redelivery = _f10AwaitingRelease && _f10PressClock.elapsed() < 1000;
				_f10AwaitingRelease = true;
				_f10PressClock.start();
				if (!redelivery)
					activate(true);
				return false; // never eaten: a user binding to F10 must still fire
			}
			if (key->key() == Qt::Key_Alt)
				// Qt normalizes the modifier bit of the pressed modifier key
				// itself out of the event, so both 0 and AltModifier mean a
				// bare Alt. Any extra held modifier (Ctrl+Alt, Alt+Shift) is
				// visible in the mask and rejects the candidate.
				_altAlone = key->modifiers() == Qt::NoModifier || key->modifiers() == Qt::AltModifier;
			else if (_altAlone)
				// Any other key inside the chord — mnemonic letters exactly like
				// a second modifier (Alt+Shift must never open the menu) —
				// cancels the bare-Alt candidate.
				_altAlone = false;
		}
		else if (event->type() == QEvent::KeyRelease)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			if (key->key() == Qt::Key_F10)
				_f10AwaitingRelease = false;
			if (key->key() == Qt::Key_Alt)
			{
				const bool alone = _altAlone && !key->isAutoRepeat();
				_altAlone = false;
				if (alone)
					activate(false);
			}
		}
		return false;
	}

private:
	bool _altAlone = false;
	bool _f10AwaitingRelease = false;
	QElapsedTimer _f10PressClock;
};

// The restart-applied dialog font of IDD_PREFERENCE_SUB_GENERAL. In the
// original the configured HFONT belongs to every dialog; Qt has no dialog
// class font that actually propagates, so the filter applies the configured
// font to each dialog at polish time — children inherit it, the editor, the
// menus, the tabs and the documents keep their own fonts untouched, and a
// dialog widget with an explicitly set font is never overridden.
// Palette changes while the Toolbar preferences page is open: the radio
// states, the enabled half and the picker swatch all belong to the ACTIVE
// theme slot of the original dark/lightTb* pair — they follow the switch
// live. Refreshing only reads; user input is the only writer, so a theme
// flip never dirties the other slot.
class ToolbarPaletteSync final : public QObject
{
public:
	std::function<void()> refresh;
	using QObject::QObject;

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::PaletteChange && refresh)
			refresh();
		return QObject::eventFilter(watched, event);
	}
};

// Preferences category column: the configured dialog font reaches the
// dialog only at polish time (DialogFontFilter), after the construction-time
// rebuild has already measured the titles — the width must follow the font
// whenever it actually changes, not whenever the dialog happened to be built.
class FontChangeHook final : public QObject
{
public:
	std::function<void()> hook;
	using QObject::QObject;

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::FontChange && hook)
			hook();
		return QObject::eventFilter(watched, event);
	}
};

// Scrollable container of the Preferences pages: reports the natural size
// of the wrapped page so the dialog opens at content size on roomy desktops
// exactly like before, but its small minimum lets tight screens shrink the
// window and scroll instead of pushing it off the desktop. Focused controls
// are scrolled into view by QScrollArea itself when tabbing through the page.
class PageScrollArea final : public QScrollArea
{
public:
	using QScrollArea::QScrollArea;

	QSize sizeHint() const override
	{
		if (widget())
		{
			const QSize inner = widget()->sizeHint();
			return inner + QSize(frameWidth() * 2, frameWidth() * 2);
		}
		return QScrollArea::sizeHint();
	}

	QSize minimumSizeHint() const override
	{
		return QSize(80, 60);
	}
};

class DialogFontFilter final : public QObject
{
public:
	explicit DialogFontFilter(const QFont &font, QObject *parent) : QObject(parent), _font(font) { }

	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() == QEvent::Polish)
			if (auto *dialog = qobject_cast<QDialog *>(object))
				if (!dialog->testAttribute(Qt::WA_SetFont))
					dialog->setFont(_font);
		return false;
	}

private:
	QFont _font;
};

namespace {

// The window-to-window tab transfer of NppNotification.cpp "Drop into another
// Notepad++ instance": upstream broadcasts the path in plain text through
// COPYDATA to whichever window class matches. The port routes real Qt
// drag-and-drop through the compositor instead — only a window genuinely
// under the cursor can receive — and the drag payload itself carries NOTHING
// but an opaque channel ticket: a foreign program passing under the cursor
// learns no path, no text, not even that a document travels at all. The path
// itself moves only over the private abstract socket, and only after the
// kernel proves the peer is this very binary running as this very user.
constexpr char tabTransferFormat[] = "application/x-kuspad-plus-plus-tab";

struct TabTransferTicket
{
	qint64 pid = 0;
	QByteArray channel, nonce;
	bool valid = false;
};

TabTransferTicket parseTabTransferTicket(const QByteArray &payload)
{
	TabTransferTicket ticket;
	const auto first = payload.indexOf(':');
	const auto second = payload.indexOf(':', first + 1);
	if (first <= 0 || second <= first + 1)
		return ticket;
	bool numeric = false;
	ticket.pid = payload.left(first).toLongLong(&numeric);
	if (!numeric || ticket.pid <= 0)
		return ticket;
	ticket.channel = payload.mid(first + 1, second - first - 1);
	ticket.nonce = payload.mid(second + 1);
	// Channel names come from transferChannelName and the nonce is one uuid:
	// both are hex-and-dash tokens of a fixed shape, so anything exotic in
	// them means the payload was never written by this binary.
	static const auto shape = QRegularExpression(QStringLiteral("\\A[0-9a-zA-Z-]+\\z"));
	static const auto hexish = QRegularExpression(QStringLiteral("\\A[0-9a-fA-F-]+\\z"));
	ticket.valid = ticket.channel.startsWith("kuspad-transfer-") && ticket.channel.size() < 96
		&& ticket.nonce.size() >= 24 && ticket.nonce.size() < 96
		&& shape.match(QString::fromUtf8(ticket.channel)).hasMatch()
		&& hexish.match(QString::fromUtf8(ticket.nonce)).hasMatch();
	return ticket;
}

// The kernel's own record of the peer binary: /proc/<pid>/exe is maintained
// by the exec machinery itself — a process cannot write another path there.
bool peerRunsThisBinary(pid_t pid)
{
	if (pid <= 0)
		return false;
	const QString own = QFile::symLinkTarget(QStringLiteral("/proc/self/exe"));
	return !own.isEmpty() && QFile::symLinkTarget(QStringLiteral("/proc/%1/exe").arg(pid)) == own;
}

// Test-only phase tracing of the two-sided transfer handshake, enabled
// explicitly through the environment — never on in normal operation.
bool tabTransferTrace()
{
	static const bool enabled = qgetenv("NPP_TT_TRACE") == "1";
	return enabled;
}

void ttTrace(const char *side, const char *phase, qint64 detail = -1)
{
	if (tabTransferTrace())
		std::fprintf(stderr, "tt-trace %s %s %lld\n", side, phase, static_cast<long long>(detail));
}

// Escape during the modal QDrag::exec loop means the user cancelled — the
// loop itself reports IgnoreAction both for Escape and for a release over
// empty space, so the key has to be observed directly.
class DragEscapeProbe : public QObject
{
public:
	bool escape = false;
	int releases = 0;
	bool eventFilter(QObject *, QEvent *event) override
	{
		if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride)
		{
			if (tabTransferTrace())
				std::fprintf(stderr, "tt-trace source key-in-drag type=%d key=%d\n",
					static_cast<int>(event->type()), static_cast<QKeyEvent *>(event)->key());
			if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
				escape = true;
		}
		else if (event->type() == QEvent::MouseButtonRelease)
			++releases;
		return false;
	}
};


} // namespace

class PreviewWindow final : public QMainWindow
{
public:
	PreviewWindow(TrackEdit track, EditorGone editorGone, ForgetDocument forget, ExportSpellings exportSpellings, Load load, Restore restore, Save save, Search search, FindMatches matches, CollectStats stats, NppLineSort::Sort sort, FileLoader fileLoader);
	bool addDocument(Source source, const QString &path = {}, DocumentPage *replaced = nullptr, const SessionStore::Entry *entry = nullptr, int requested = -1, bool unavailable = false);
	void openPaths(const QStringList &paths, bool monitorExisting = false, const DocumentPage *preserveDraft = nullptr);
	void openWorkspace(const QStringList &directories, bool replace);
	void finishStartup();
	bool startSession(bool bypass, bool demo, bool monitorOnOpen);
	bool loadSessionFile(const QString &path, bool *complete = nullptr, QByteArray *contentHash = nullptr);
	void openSessionInteractively(const QString &path);
	bool writeLoadedSessionBack();
	void trackLoadedSession(const QString &path, const QByteArray &contentHash);
	// Notepad_plus_Window.cpp:93 of the original: the nosession mark starts
	// from this process's own command line, before any handoff can reassign it.
	void setCommandLineNoSession(bool on) { _forwardedNoSession = on; }
	// WM_COPYDATA receiver of the original: another process asked this — the
	// first — instance to open its command line. Paths are resolved against
	// the caller's working directory, not this process's one.
	void receiveHandoff(const QByteArray &cwd, const QList<QByteArray> &rawArgs);
	// Command line handoff of the instance transfer commands: the document
	// they traveled with and its explicitly chosen language.
	DocumentPage *currentDocumentPublic() const { return currentDocument(); }
	void setDocumentLanguagePublic(DocumentPage *page, int id) { if (setDocumentLanguage(page, id, true)) updateActiveInfo(page); }
	void loadPlugins();
	QString userPluginsDirectory() const;
	void openPluginsFolder();
	void importPlugins();
	QMenu *pluginsMenuFor(const QString &path);
	intptr_t pluginScintilla(unsigned int message, uintptr_t wParam, intptr_t lParam);
	intptr_t pluginDocumentText(char *buffer, intptr_t capacity);
	void pluginReplaceDocument(const char *text, intptr_t length);
	void addPluginCommand(QMenu *menu, const QString &title, const QString &shortcut, void (*callback)(void *), void *callbackData);

protected:
	void closeEvent(QCloseEvent *event) override;
	void changeEvent(QEvent *event) override;
	void dragEnterEvent(QDragEnterEvent *event) override
	{
		if (!acceptTabTransferDrop(event))
			acceptDroppedFiles(event);
	}
	void dragMoveEvent(QDragMoveEvent *event) override
	{
		if (!acceptTabTransferDrop(event))
			acceptDroppedFiles(event);
	}
	void dropEvent(QDropEvent *event) override;
	void dragLeaveEvent(QDragLeaveEvent *event) override
	{
		_tabTransferPid = 0;
		_tabTransferChannel.clear();
		_tabTransferNonce.clear();
		QMainWindow::dragLeaveEvent(event);
	}

private:
	Load _load;
	FileLoader _fileLoader;
	TrackEdit _track;
	EditorGone _editorGone;
	ForgetDocument _forget;
	ExportSpellings _exportSpellings;
	Restore _restore;
	Save _save;
	Search _search;
	FindMatches _matches;
	CollectStats _stats;
	NppLineSort::Sort _sort;
	SearchResults *_results;
	FindDialog *_findDialog = nullptr;
	DocumentList *_documentList = nullptr;
	QVector<TabColours *> _tabColourStyles;
	DocumentMapPanel *_documentMap = nullptr;
	DocumentPeeker *_peeker = nullptr;
	NppFunctionList::FunctionListPanel *_functionList = nullptr;
	std::unique_ptr<NppFunctionList::ParsersManager> _functionParsers;
	QTimer _mapSync;
	WorkspacePanel *_workspace = nullptr;
	std::array<ProjectPanel *, 3> _projects{};
	bool _workspaceLoaded = false;
	// A -nosession or session-busy instance is a temporary window: its panels
	// are hidden by default at startup, so the visibility it shows is not the
	// user's layout and must never overwrite it. The original keeps the whole
	// DockingManager node verbatim for such instances (Parameters.cpp
	// createXmlTreeFromGUIParams); only a first-ever run with no stored layout
	// at all records what the temporary window itself had.
	bool _temporaryWindow = false;
	QTimer _documentListRefresh;
	ViewOptions *_viewOptions;
	UpstreamMenu _menus;
	QList<std::pair<QAction *, Encoding>> _encodingChoices;
	void addEncodingMenu();
	void changeEncoding(Encoding target, bool convert, bool ansi);
	RecentFiles *_recentFiles;
	DocumentTabs *_tabs = nullptr;
	std::array<DocumentTabs *, 2> _views{};
	std::array<NppEdit::BeginEndSelection, 2> _beginEnd;
	EditorSplitter *_splitter;
	std::unique_ptr<TabPreferences> _tabPreferences;
	int _preferencePage = -1;
	// The compact layout applies on the next launch only, exactly like the
	// warning of the original says — within the running session the menu is
	// restructured in the arrangement it started with.
	bool _languageMenuCompactSession = true;
	// Emptied letter submenus of the compact language menu are never destroyed
	// — they own the actions created inside them — but only unlinked and kept
	// here for reuse; the pool is bounded by the alphabet and its members are
	// children of the language menu, so they die together with the window.
	QHash<char, QMenu *> _languageLetterGroups;
	NppNavigation *_navigation = nullptr;
	ColumnDialog *_columnDialog = nullptr;
	QHash<int, NppHash::HashFromTextDialog *> _hashTextDialogs;
	QHash<int, NppHash::HashFromFilesDialog *> _hashFilesDialogs;
	NppAbout::AboutDialog *_aboutDialog = nullptr;
	NppAbout::DebugInfoDialog *_debugInfoDialog = nullptr;
	NppAbout::CmdLineArgsDialog *_cmdLineArgsDialog = nullptr;
	ClipboardHistory *_clipboardHistory;
	CharacterPanel *_characterPanel = nullptr;
	EditorStatus *_editorStatus;
	// View display modes — port of the original _beforeSpecialView bookkeeping.
	struct SpecialView {
		bool fullScreen = false;
		bool postIt = false;
		bool distractionFree = false;
		std::array<bool, 2> tabWasVisible{true, true};
		bool framelessWas = false;
		bool alwaysOnTopWas = false;
		bool secondViewWasOn = false;
		QList<QPointer<QDockWidget>> visibleDocks;
		struct GeoSnapshot {
			// The frame rect and the maximized state live separately: a blob
			// captured from a maximized window stores the MAXIMIZED rect, and
			// re-applying it would overwrite the compositor's own memory of
			// the normal rect — the very corruption an unmaximize afterwards
			// shows. For a normal window the frame position and the client
			// size are kept apart: move() positions the frame, resize() the
			// client, and mixing the two shifts the window by the decoration.
			bool valid = false;
			bool maximized = false;
			QRect normalRect;
			void clear() { *this = GeoSnapshot(); }
		};
		GeoSnapshot normalSnapshot;
		GeoSnapshot postItSnapshot;
	};
	SpecialView _special;
	// Last compositor-verified always-on-top state, the intent target every
	// request converges to and the serialization of the asynchronous Wayland
	// driver; the generation counter keeps late answers from overwriting
	// newer truth in the menu reflection.
	bool _alwaysOnTopConfirmed = false;
	bool _alwaysOnTopDesired = false;
	bool _alwaysOnTopPinBusy = false;
	int _alwaysOnTopGeneration = 0;
	// Every explicit pin request — menu command or mode transition — advances
	// this generation. Deferred or async continuations capture it and are
	// discarded when a newer command superseded them: a late restore must
	// never overwrite a newer target the user asked for afterwards.
	int _pinCommandGeneration = 0;
	// Geometry restoration after a mode exit converges through deferred
	// passes and must yield to the user: the generation invalidates the
	// series on every new transition or restoration, the shared state lets
	// the passes stop once the target is confirmed, and a move/resize the
	// series itself did not apply — the user re-placing the window right
	// after the exit — cancels the remainder instead of being overwritten.
	struct RestoreSeries {
		int generation = 0;
		QRect target;
		bool appliedOnce = false;
		bool done = false;
		QPoint lastAppliedFramePos;
		QSize lastAppliedClientSize;
	};
	QSharedPointer<RestoreSeries> _activeRestore;
	int _restoreGeneration = 0;
	bool _applyingGeometry = false;
	// Wayland post-it entry is asynchronous by design: the reliable snapshot
	// of the ORIGINAL compositor pin state must arrive before any flag or
	// surface is touched, because the answer read afterwards would describe
	// the already re-created window. The entry performs only inside the
	// callback; a toggle requested while the snapshot is in flight cancels
	// the not-yet-started entry instead of being lost.
	bool _postItSnapshotPending = false;
	bool _postItSnapshotArmed = false;
	bool _postItCancelEntry = false;
	QToolButton *_restoreButton = nullptr;
	void fullScreenToggle();
	void postItToggle();
	void distractionFreeToggle();
	void applyDistractionMargins();
	void resizeEvent(QResizeEvent *event) override;
	void moveEvent(QMoveEvent *event) override;
	void noteExternalGeometryChange();
	void setAlwaysOnTop(bool enabled);
	void applyPinTarget(bool enabled);
	void captureWindowSnapshot(decltype(_special.normalSnapshot) &snap);
	void restoreWindowSnapshot(decltype(_special.normalSnapshot) &snap);
	void applyWaylandPinTarget();
	void updateRestoreButton();
	void exitSpecialModes();
	void setTextDirection(bool rtl);
	IncrementalFindBar *_incrementalFind = nullptr;
	QFrame *_largeFileNotice = nullptr;
	FindCharsInRangeDialog *_findCharsDialog = nullptr;
	QAction *_saveAction;
	QAction *_saveAllAction;
	QSettings _preferences{QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus"};
	std::unique_ptr<SessionStore> _session;
	QTimer _backupTimer;
	bool _monitorOnOpen = false;
	bool _fileCheckQueued = false;
	bool _applicationActivated = false;
	bool _checkingFiles = false;
	bool _restoring = false;
	bool _restoreIncomplete = false;
	// winmain.cpp WM_COPYDATA receiver side: a command line forwarded into this
	// instance carrying -nosession flips exactly the original's
	// _isCmdlineNosessionActivated — the exit-time session write is skipped,
	// while the continuous snapshot protection keeps running unchanged.
	bool _forwardedNoSession = false;
	// setLoadedSessionFilePath of the original: a session file loaded into an
	// otherwise empty instance under the multiInstOnSession choice is written
	// back automatically on exit.
	QString _loadedSessionFile;
	QByteArray _loadedSessionHash;
	bool _snapshotQueued = false;
	bool _sessionChanged = true;
	bool _retirePrevious = false;
	QString _lastSessionError;
	// trayIconControler of the original: the icon exists exactly while the
	// window hides in the tray — minimization or system close in the chosen
	// modes — and is removed by the restoration or the real exit. The icon
	// object itself is created lazily per hiding and destroyed per restoration
	// — the doTrayIcon(ADD/REMOVE) pair of the original — while the menu is
	// one persistent object repopulated in place.
	QSystemTrayIcon *_trayIcon = nullptr;
	QMenu *_trayMenu = nullptr;
	bool _hiddenToTray = false;
	bool _trayRestoreMaximized = false;
	QList<QPointer<QWidget>> _trayHiddenWidgets;
	QDBusServiceWatcher *_trayWatcher = nullptr;
	// The registration verification of the hidden state: every hiding is one
	// generation, and every asynchronous continuation of its poll chain dies
	// with it — answers of previous cycles never decide the current one.
	int _trayGeneration = 0;
	bool _traySniConfirmed = false;
	QStringList _trayOurServices;
	// The confirmed XEmbed selection owner of the current hiding — zero until
	// the first positive legacy confirmation of this generation.
	quint32 _trayLegacyOwner = 0;
	void ensureTrayIcon();
	void populateTrayMenu();
	bool hideToTray();
	void restoreFromTray();
	void trayNewAndPaste();
	void pollTrayRegistration(int generation, int misses);
	void confirmTrayTokens(int generation, int misses, QStringList tokens);

	DocumentPage *documentAt(int index) const { return static_cast<DocumentPage *>(_tabs->widget(index)); }
	DocumentPage *currentDocument() const { return documentAt(_tabs->currentIndex()); }

	// What the upstream buffer calls the full path of the document: the real file
	// path when the tab is backed by a file, the untitled tab name otherwise.
	static QString printFilePath(DocumentPage *page)
	{
		if (page && page->doc->source == Source::File && !page->doc->path.isEmpty())
			return page->doc->path;
		return page ? page->name() : QString();
	}
	static DocumentPage *singleEmptyDraft(DocumentTabs *view)
	{
		auto *page = static_cast<DocumentPage *>(view->currentWidget());
		return view->count() == 1 && page && page->isReplaceableDraft() ? page : nullptr;
	}
	DocumentTabs *otherView(DocumentTabs *view) const { return _views[view == _views[0] ? 1 : 0]; }
	DocumentTabs *tabsFor(const DocumentPage *page) const;
	DocumentPage *peerIn(const DocumentPage *page, DocumentTabs *view) const;
	QList<DocumentPage *> allPages(DocumentTabs *first = nullptr) const;
	QList<DocumentPage *> uniqueDocuments(DocumentTabs *first = nullptr) const;
	void selectView(DocumentTabs *view);
	void peekHoveredTab(DocumentPage *page);
	void endDocumentPeek();
	void activatePage(DocumentPage *page);
	void normalizeViews();
	void transferPage(DocumentPage *page, bool clone);
	DocumentPage *clonePage(DocumentPage *page, DocumentTabs *target);
	void preparePage(DocumentPage &page);
	DocumentPage *attachPage(std::unique_ptr<DocumentPage> page, DocumentTabs *view);
	bool setDocumentLanguage(DocumentPage *page, int id, bool force = false);
	void setDocumentWrap(DocumentPage *page, bool enabled);
	int freeNumber(const DocumentPage *replaced) const;
	DocumentPage *findFile(const QString &path, const DocumentPage *except = nullptr) const;
	void updatePosition(const DocumentPage *page);
	void updateCaption(DocumentPage *page, bool dirty);
	void retranslateUi();
	void updateWindowTitle(DocumentPage *page);
	void updateContentTitle(DocumentPage *page);
	bool tabNameInUse(const QString &title) const;
	void setTemporaryTitle(DocumentPage *page, const QString &title, bool manual);
	void renameTab(DocumentPage *page);
	void updateActiveInfo(DocumentPage *page);
	void updateLargeFileNotice();
	void showFileError(const QString &title, const QString &reason, const QString &path);
	void openFiles();
	// The Default Directory rules of the original: the initial folder of the
	// Open/Save As/Save a Copy As dialogs follows the active document, the
	// remembered last used folder or the custom path, never the process CWD.
	QString initialDir() const;
	void trackWorkingDir(DocumentPage *page);
	void rememberUsedDir(const QString &path);
	QString _workingDir;
	void updateSaveActions();
	void addEditMenu();
	void addSearchMenu();
	void findStatusFeedback(const char *statusId);
	QString findAll(const QByteArray &needle, unsigned mode, unsigned flags, bool allDocuments, const char **statusIdOut = nullptr);
	std::optional<NppFindFiles::Result> discoverFiles(const FindDialog::FileRequest &request, QProgressDialog &progress,
		const std::shared_ptr<std::atomic_bool> &cancelled);
	QString findFiles(const FindDialog::FileRequest &request, const char **statusIdOut = nullptr);
	QString replaceFiles(const FindDialog::FileRequest &request, const char **statusIdOut = nullptr);
	// replaceAllInOpenedDocs of the original: every writable open document
	// gets its own ReplaceAll pass — the search engine wraps each document in
	// its own undo action, so the replacement can be undone per tab.
	QString replaceAllInOpenedDocs(const QByteArray &needle, const QByteArray &insert, unsigned mode, unsigned flags, intptr_t *countOut, const char **statusIdOut = nullptr);
	QList<ProjectPanel::FileEntry> projectFiles(unsigned panels) const;
	bool isWorkspaceFile(const QString &path) const;
	bool isSessionFile(const QString &path) const;
	bool saveReplacedFile(ScintillaEditBase &editor, const QString &path, DocumentInfo &info,
		const QString &approved, QString *failureReason, NppFileStatus::Observation *written = nullptr);
	QString finishFindAll(qsizetype filesSearched, bool allowHide = true);
	void showFindFiles(const QString &directory = {});
	QString markAll(const QByteArray &needle, unsigned mode, unsigned flags, QString &hint, bool &succeeded);
	void addTabMenu();
	QList<NppWindowOrder::Entry> windowEntries(DocumentTabs *view) const;
	bool applyWindowOrder(DocumentTabs *view, const QList<QWidget *> &pages);
	void showWindowsDialog();
	void setTabColour(DocumentPage *page, int colour);
	void addDocumentList(QMenu *menu, bool numbered);
	void addDocumentListPanel();
	void addWorkspacePanel();
	void addProjectPanels();
	void addDocumentMapPanel();
	void addFunctionListPanel();
	void queueFunctionListReload();
	void queueMapSync();
	void queueMapReload();
	bool _mapNeedsReload = false;
	void loadWorkspaceState();
	struct PluginCommandInfo
	{
		QString moduleName;
		int internalID = 0;
		QString title;
		QString defaultShortcut;
		QAction *action = nullptr;
	};
	QVector<QPair<QString, void *>> _pluginModules;
	QVector<PluginCommandInfo> _pluginCommands;
	QString _loadingPluginModule;
	int _loadingPluginCommandIndex = 0;
	void saveDockLayout();
	void saveProjectPanelSettings();
	bool checkProjectPanels();
	void dropPaths(const QStringList &paths);
	void showWithDockLayout(bool noSession);
	void refreshDocumentList();
	void queueDocumentListRefresh();
	void addLanguageActions();
	void refreshUserLanguageMenu();
	void syncUserLanguageDocuments(const UserDefineEditor::Snapshot &before);
	void showUserDefineDialog();
	QVector<QAction *> _udlActions;
	QDockWidget *_userDefineDock = nullptr;
	UserDefineEditor *_userDefineEditor = nullptr;
	QWidget *multiEditingPage(QWidget *parent);
	void addPreferencesMenu();
	// IDD_PREFERENCE_SUB_GENERAL runtime side: the user-controlled visibility
	// of the menu bar, its right quick commands and the status bar, plus the
	// Alt/F10 menu access while the bar is hidden.
	bool menuShouldBeHidden() const;
	void applyMenuVisibility();
	void applyStatusBarVisibility();
	void applyRightShortcutsVisibility();
	EditorToolBar::Visuals toolBarVisuals(bool dark) const;
	bool toolbarDarkMode() const;
	void updateToolbarColorableState(QWidget *page);
	void applyToolBarVisuals(bool force = false);
	void applyToolBarVisibility();
	void menuAccessKey(bool f10);
	bool isMenuLoopPopup(QWidget *widget) const;
	bool menuHop(int key);
	void watchLoopMenu(QMenu *menu);
	void endTransientMenu();
	MenuAccessFilter _menuAccess;
	bool _menuTransient = false;
	QMetaObject::Connection _transientHideWatch;
	QString contextMenuPath() const;
	void loadEditorContextMenu();
	void openEditorContextMenuForEditing();
	void fillEditorContextMenu(DocumentPage *editor, QMenu *menu);
	NppContextMenu::Model _editorContextMenu;
	bool _editorContextMenuLoaded = false;
	void applyStyleTheme();
	// Preferences → Dark Mode of the original: the palette override machinery,
	// the per-mode editor theme memory and the follow-system re-resolution.
	// _darkModeGuard closes the recursion — applying a palette emits the very
	// palette-change notifications the follow logic listens to.
	bool _systemPaletteDark = false;
	bool _darkModeGuard = false;
	// A modal Style Configurator owns the theme state while it previews: a
	// desktop palette flip must still move the palette, but the theme slots
	// and the active theme are the dialog's business until it closes.
	bool _styleConfiguratorModal = false;
	bool _themeReapplyDeferred = false;
	bool _darkModeReapplyPending = false;
	QPalette _systemPalette;
	QPalette _lastAppliedPalette;
	void captureSystemPalette();
	bool effectiveDarkMode() const;
	void applyDarkMode();
	void queueDarkModeReapply();
	void applyDarkModeTheme(bool dark);
	void refreshOpenDarkModePage();
	void recordActiveThemeForMode(bool force = false);
	QString darkModeThemePath(bool dark) const;
	QWidget *buildDarkModePreferencesPage(QWidget *parent);
	void showStyleConfigurator(const QString &preselectGlobalStyle = QString());
	template <class Handler> QAction *onCommand(int id, Handler handler)
	{
		auto *item = _menus.activate(id);
		connect(item, &QAction::triggered, this, std::move(handler));
		// The recording switch of Notepad_plus::command: menu commands that the
		// original records are captured here as type-2 steps, except while the
		// macro system itself is being driven (recording/playback controls must
		// never land inside the macro) or the step came from a playback.
		if (NppMacro::isRecordableMenuCommand(id))
			connect(item, &QAction::triggered, this, [this, id] {
				if (!_recordingMacro || _playingBackMacro)
					return;
				NppMacro::Step step;
				step.type = 2;
				step.message = 0; // mtMenuCommand: the id travels in wParam
				step.wParam = static_cast<uptr_t>(id);
				_macro.append(step);
			});
		return item;
	}
	bool confirmSaveAll();
	void clearChangesHistory();
	struct NamedMacro
	{
		QString name;
		bool ctrl = false, alt = false, shift = false;
		int key = 0;
		NppMacro::Macro steps;
		QAction *action = nullptr;
	};
	void toggleMacroRecording();
	void macroPlayback(const NppMacro::Macro &macro, QVector<sptr_t> *sharedUndoDocs = nullptr);
	void endMacroUndoActions(QVector<sptr_t> &opened);
	void execSavedMacroCommand(const NppMacro::Step &step, NppMacro::SavedSnR &snr);
	void macroPlaybackRepeated(bool untilEof, int times, const NppMacro::Macro &macro);
	void updateMacroState();
	void showMultiMacroDialog();
	void saveCurrentMacro();
	void loadMacros(const QDomDocument &doc, QVector<NamedMacro> *target = nullptr);
	void rebuildMacroMenu();
	bool saveMacroToShortcuts(const NamedMacro &macro, QString *error);
	void runNamedMacro(int index);
	bool saveDocument(DocumentPage *page);
	void saveAll();
	bool saveAs(DocumentPage *page);
	bool writeFile(DocumentPage *page, const QString &path, bool copy = false, bool saveAsFlow = false, bool *overwriteDeclined = nullptr);
	void renameDocument();
	void trashDocument();
	void openContainingFolder(int command);
	bool mayClose(DocumentPage *page, CloseChoice *remaining = nullptr);
	// Window-to-window tab transfer: the drag-out handoff starting a real
	// QDrag, the source side of the private handshake and the receiver side
	// accepting a foreign ticket drop. performExternalTabDrag is modal for
	// the gesture itself — it returns after the mouse is released.
	bool performExternalTabDrag(DocumentPage *page);
	void awaitTabTransferReport(int listenFd, const QByteArray &nonce, const QByteArray &offer,
		const QString &expected, const QString &originalPath, DocumentState *docIdentity,
		QPointer<DocumentPage> target, bool move);
	void closeTransferredOut(DocumentPage *target, const QString &expected, const QString &originalPath,
		DocumentState *docIdentity);
	bool acceptTabTransferDrop(QDropEvent *event);
	// The Xdnd data retrieval of a foreign drag only succeeds while the
	// source is still inside its modal drag — i.e. during enter/move, NOT
	// inside the drop delivery itself. The ticket validated at enter time is
	// therefore cached here and the drop reuses it; both describe the same
	// continuous gesture in this one window. dragLeave/drop clear it again.
	qint64 _tabTransferPid = 0;
	QByteArray _tabTransferChannel, _tabTransferNonce;
	void beginInboundTabTransfer(qint64 sourcePid, const QByteArray &channel, const QByteArray &nonce);
	QByteArray receiveTabTransfer(const QJsonObject &offer);
	void closeGroup(int command);
	void openInNewInstance(DocumentPage *page, bool move, const QPoint *pos = nullptr);
	void viewInBrowser(int id);
	void showRunDialog();
	bool runCommandLine(const QString &cmdline, bool reportError = true);
	void loadUserCommands();
	bool saveUserCommands(const RunUserCommand &newCommand, QString *error = nullptr);
	void rebuildRunMenu();
	QVector<RunUserCommand> _userCommands;

	struct ScintillaCommandState
	{
		int scintillaId = 0;
		int menuCmdId = 0;
		QString name;
		QVector<NppShortcutMapper::KeyStroke> defaultKeys;
		QVector<NppShortcutMapper::KeyStroke> keys;
	};
	QVector<ScintillaCommandState> _scintillaCommands;
	QVector<int> _internalXmlOverrideIds;
	QHash<QString, NppShortcutMapper::KeyStroke> _pluginXmlOverrides;
	void resetScintillaCommands();
	void applyScintillaKeys(DocumentPage *page);
	void applyAllScintillaKeys();
	void showShortcutMapper();
	// The deterministic resolution of accelerator conflicts — see the
	// definition for the evidence chain of the original's semantics.
	bool dispatchConflictedShortcut(QObject *target, QKeyEvent *event);
	bool vetoConflictedShortcut(QObject *target, QKeyEvent *event);
	QVector<QAction *> conflictedCandidates(QObject *target, QKeyEvent *event);
	int incrementalFocusCommand(QObject *target, const QKeySequence &stroke);
	void editCopyCut(bool cut);
	void editPaste();
	bool pasteToMultiSelection(DocumentPage *page, const QString &clipboardStr);
	void pasteStreamSnapshot(DocumentPage *page, const QString &text);
	void pasteSnapshot(DocumentPage *page);
	void pasteSnapshotText(DocumentPage *page, const QString &text, bool rectangular);
	void installAcceleratorOrderFilter();
	void installEmptyPasteKeyFilter();
	bool pasteStrokeClaimed(const QKeySequence &stroke) const;
	int _armedConflictStroke = 0;
	int _armedFocusCommand = 0;
	friend class AcceleratorOrderFilter;
	friend class EmptyPasteKeyFilter;
	QVector<NppShortcutMapper::Item> shortcutMapperItems() const;
	bool applyShortcutMapperItem(const NppShortcutMapper::Item &original, const NppShortcutMapper::Item &edited, QString *error);
	bool deleteShortcutMapperItem(const NppShortcutMapper::Item &item, QString *error);
	template <typename Edit> bool updateShortcutsXml(Edit &&edit, QString *errorOut);
	bool saveInternalCommandShortcut(int id, const NppShortcutMapper::KeyStroke &key, QString *error);
	bool savePluginCommandShortcut(const QString &moduleName, int internalID, const NppShortcutMapper::KeyStroke &key, QString *error);
	bool saveScintillaCommandKeys(int scintillaId, int menuCmdId, const QVector<NppShortcutMapper::KeyStroke> &keys, QString *error);
	bool saveMapperMacro(int index, const QString &originalName, const QString &name, const NppShortcutMapper::KeyStroke &key, bool remove, QString *error);
	bool saveMapperUserCommand(int index, const QString &originalName, const QString &name, const NppShortcutMapper::KeyStroke &key, bool remove, QString *error);

	// Macro state of the original: one recorder for both views, the last
	// recorded macro surviving until the next recording, and the named macros
	// of shortcuts.xml <Macros>. Type-3 steps (saved find/replace commands of
	// the Win32 dialog) are parsed for format compatibility but not replayed —
	// see PORTING.md for the evidence.
	NppMacro::Macro _macro;
	bool _recordingMacro = false, _recordingSaved = false, _playingBackMacro = false;
	QVector<NamedMacro> _namedMacros;
	QMenu *_macroMenu = nullptr;
	QAction *_macroStaticTail = nullptr; // marker after which named macros are inserted
	QAction *_toggleMacroRecordingAction = nullptr; // hidden window-level action of the non-menu toggle command
	QVector<QAction *> _userCommandActions;
	QStringList _runHistory; // session-local combo history of the Run dialog, like the original's persistent combo
	QString _shortcutsBaseline; // sha256 hex of the shortcuts.xml bytes this instance loaded or wrote last
	bool _shortcutsLoadAttempted = false;
	bool _shortcutsLoadExisted = false; // the file was present when this instance first read it
	bool trustedShortcutsBytes(QByteArray *bytesOut);
	void executeUserCommand(const QString &name);
	void openShortcutsForReview();
	void closePages(const QList<DocumentPage *> &targets, bool allOrCancel);
	void reloadFile();
	bool reloadDocument(DocumentPage *page, const NppFileStatus::Observation &disk, ReloadMode mode, const void *prepared = nullptr, std::optional<int> requested = std::nullopt);
	void toggleMonitoring();
	void startMonitoring(DocumentPage *page);
	void setMonitoring(DocumentPage *page, bool enabled);
	bool visibleInView(DocumentPage *page) const;
	void pollMonitor(DocumentPage *page);
	void showMonitorError(DocumentPage *page, const char *error);
	void queueFileCheck(bool applicationActivated = false);
	void checkDocument(DocumentPage *page);
	void refreshDiskActions(bool recheckViewer = false);
	QString _viewerPath;
	QFileSystemWatcher _absentDirectory;
	void updateReadOnlyActions(DocumentPage *page);
	void applyReadOnly(DocumentPage *page);
	void applyMarginsToAll();
	void restructureLanguageMenu();
	void moveLanguageInMenu(int command, bool nowExcluded);
	void applySqlBackslashToAll();
	void applyMarginsTo(DocumentPage &page);
	void setUserReadOnly(DocumentPage *page, bool enabled);
	void setDiskReadOnly(DocumentPage *page, bool enabled);
	void toggleSystemReadOnly();
	void updateEditActions();
	void performEditCommand(unsigned command);
	void updateUndoActions(const DocumentPage *page);
	void addViewMenu();
	void showSummary();
	std::array<int, 2> _zoom{};
	bool _syncZoom = false;
	bool _syncingZoom = false;
	void setViewZoom(DocumentTabs *view, int zoom);
	bool closeTab(int index);
	void removePage(DocumentPage *page, bool rememberFile = true);
	QString sessionDirectory() const { return QFileInfo(_preferences.fileName()).dir().filePath(QStringLiteral("session")); }
	void confirmRecoveredSession(const QString &diagnostic);
	void configureBackupTimer();
	void queueSnapshot();
	// The discarded set is the transactional state of one exit attempt: the
	// documents in it keep their real dirty memory state, but the session
	// entry must record them clean so a restore never revives abandoned edits.
	bool snapshot(bool includeChanges, QString &error, const QSet<DocumentState *> *discarded = nullptr);
	void periodicSnapshot();
	void saveSessionFile();
	bool confirmOverwrite(const QString &path);
	void collectSessionFile(NppSession::Document &session, bool forWriteback = false) const;
	NppSession::File sessionFileInfo(DocumentPage *page) const;
	void applySessionFile(DocumentPage *page, const NppSession::File &entry, int snapshotLanguage = 0);
};

namespace {

// The command line of the original winmain.cpp as the Linux port implements
// it, parsed once and shared verbatim between a fresh process startup and a
// handoff forwarded into the running first instance — the receiver treats
// the bytes exactly as if they had been its own argv.
struct CommandLineInput
{
	QStringList paths;
	bool demo = false, noSession = false, openSession = false, monitor = false, foldersAsWorkspace = false, multiInst = false;
	QString lang, udl, transferAck;
	int line = 0, column = 0, x = 0, y = 0;
	bool xValid = false, yValid = false;
};

CommandLineInput parseCommandLineArgs(const QStringList &arguments)
{
	CommandLineInput input;
	bool parseOptions = true;
	for (const auto &arg : arguments)
	{
		if (parseOptions && arg == "--")
			parseOptions = false;
		else if (parseOptions && arg == "--demo")
			input.demo = true;
		else if (parseOptions && arg == "-nosession")
			input.noSession = true;
		else if (parseOptions && arg == "-openSession")
			input.openSession = true;
		else if (parseOptions && arg == "-openFoldersAsWorkspace")
			input.foldersAsWorkspace = true;
		else if (parseOptions && arg == "-monitor")
			input.monitor = true;
		else if (parseOptions && arg == "-multiInst")
			input.multiInst = true;
		else if (parseOptions && arg.startsWith("-l") && arg.size() > 2)
			input.lang = arg.mid(2);
		else if (parseOptions && arg.startsWith("-udl=") && arg.size() > 5)
			input.udl = arg.mid(5);
		else if (parseOptions && arg.startsWith("-n") && arg.size() > 2)
			input.line = arg.mid(2).toInt();
		else if (parseOptions && arg.startsWith("-c") && arg.size() > 2)
			input.column = arg.mid(2).toInt();
		else if (parseOptions && arg.startsWith("-x") && arg.size() > 2)
		{
			input.x = arg.mid(2).toInt();
			input.xValid = true;
		}
		else if (parseOptions && arg.startsWith("-y") && arg.size() > 2)
		{
			input.y = arg.mid(2).toInt();
			input.yValid = true;
		}
		else if (parseOptions && arg.startsWith("-transferAck="))
			input.transferAck = arg.mid(strlen("-transferAck="));
		else
			input.paths.append(arg);
	}
	return input;
}

// The original's instance handoff document options, applied to the document
// they traveled with: the explicitly chosen language (overriding detection),
// then the exact 1-based line and column the caret came from.
void applyCommandLineDocumentOptions(PreviewWindow &window, const CommandLineInput &input)
{
	if (!input.udl.isEmpty())
		if (auto *page = window.currentDocumentPublic())
			if (const int command = NppUdl::Store::instance().commandForName(input.udl))
				window.setDocumentLanguagePublic(page, command);
	if (!input.lang.isEmpty())
		if (auto *page = window.currentDocumentPublic())
		{
			const auto needle = input.lang.toUtf8();
			for (int command : Languages::commands())
				if (Languages::internalName(command).toUtf8() == needle)
				{
					window.setDocumentLanguagePublic(page, command);
					break;
				}
			// getLangIDFromStr of the original scans the complete
			// _langNameInfoArray, where the embedded-JavaScript row carries
			// the exact public name "javascript" before the standalone
			// "javascript.js" row. langTypeToCommandID maps both rows to
			// the same JavaScript menu command, so honouring that hidden
			// alias here preserves the user's -ljavascript route without
			// inventing a separate embedded-language menu entry.
			if (needle == "javascript")
				window.setDocumentLanguagePublic(page, IDM_LANG_JS);
		}
	if (input.line > 0 || input.column > 0)
	{
		// Loading is synchronous in openPaths, so the original's caret handoff
		// is applied exactly once, right now, in the document it traveled
		// with. Anything later — the user's first keystroke included — is
		// never repositioned again.
		if (auto *page = window.currentDocumentPublic())
		{
			const auto line = static_cast<sptr_t>(qMax(0, input.line - 1));
			sptr_t pos = 0;
			if (input.column > 0)
				pos = page->send(SCI_FINDCOLUMN, static_cast<uptr_t>(line), static_cast<sptr_t>(input.column - 1));
			else
				pos = page->send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
			page->send(SCI_SETSEL, static_cast<uptr_t>(pos), static_cast<sptr_t>(pos));
			page->send(SCI_ENSUREVISIBLE, static_cast<uptr_t>(line));
			page->send(SCI_SCROLLCARET);
		}
	}
}

} // namespace


DocumentTabs *PreviewWindow::tabsFor(const DocumentPage *page) const
{
	for (auto *view : _views)
		if (page && view->indexOf(page) >= 0)
			return view;
	return nullptr;
}

DocumentPage *PreviewWindow::peerIn(const DocumentPage *page, DocumentTabs *view) const
{
	for (int i = 0; i < view->count(); ++i)
	{
		auto *peer = static_cast<DocumentPage *>(view->widget(i));
		if (peer && peer->doc == page->doc)
			return peer;
	}
	return nullptr;
}

QList<DocumentPage *> PreviewWindow::allPages(DocumentTabs *first) const
{
	QList<DocumentPage *> pages;
	if (!first)
		first = _tabs;
	for (auto *view : {first, otherView(first)})
	{
		// The constructor applies the mode theme before the views are born:
		// an empty answer is the correct restyle there, a null dereference
		// is the reported startup crash.
		if (!view)
			continue;
		for (int i = 0; i < view->count(); ++i)
			if (auto *page = static_cast<DocumentPage *>(view->widget(i)))
				pages.append(page);
	}
	return pages;
}

QList<DocumentPage *> PreviewWindow::uniqueDocuments(DocumentTabs *first) const
{
	QList<DocumentPage *> documents;
	QSet<DocumentState *> seen;
	for (auto *page : allPages(first))
		if (!seen.contains(page->doc.get()))
		{
			documents.append(page);
			seen.insert(page->doc.get());
		}
	return documents;
}

void PreviewWindow::selectView(DocumentTabs *view)
{
	if (_tabs == view)
		return;
	// While Qt moves a tab, its page is briefly outside the stack and focus may
	// jump to the other pane. Keep commands bound to the user's original pane.
	for (auto *group : _views)
		if (group->count() && !group->widget(group->count() - 1))
			return;
	_tabs = view;
	queueFileCheck();
	for (auto *group : _views)
		group->setCommandsActive(group == view);
	if (auto *page = currentDocument())
		updateActiveInfo(page);
	queueSnapshot();
	queueMapReload();
	queueFunctionListReload();
}

void PreviewWindow::activatePage(DocumentPage *page)
{
	if (auto *view = tabsFor(page))
	{
		selectView(view);
		view->setCurrentWidget(page);
		page->setFocus();
	}
}

void PreviewWindow::normalizeViews()
{
	if (!_tabs->count())
	{
		if (otherView(_tabs)->count())
			selectView(otherView(_tabs));
		else
		{
			selectView(_views[0]);
			addDocument(Source::Untitled);
		}
	}
	const bool split = _views[0]->count() && _views[1]->count();
	_splitter->showViews(_views[0]->count() > 0, _views[1]->count() > 0);
	_menus.command(IDM_VIEW_ZOOM_SYNC)->setEnabled(split);
	for (auto [command, axis] : {std::pair{IDM_VIEW_SYNSCROLLV, Qt::Vertical}, std::pair{IDM_VIEW_SYNSCROLLH, Qt::Horizontal}})
	{
		auto *action = _menus.command(command);
		action->setEnabled(split);
		action->setChecked(_splitter->scrollSync(axis));
	}
}

// NppNotification.cpp TCN_MOUSEHOVERING/MOUSEHOVERSWITCHING of the original:
// the hovered tab resolves to a buffer of either view, a buffer already
// current in one of the two views only hides the preview, otherwise the tab
// peeker pops under the strip and the open document map mirrors the buffer
// temporarily. Clones compare equal here exactly like upstream — they share
// the Buffer — because the comparison is by document state, not by widget.
void PreviewWindow::peekHoveredTab(DocumentPage *page)
{
	if (!page)
		return endDocumentPeek();
	bool active = false;
	for (auto *view : _views)
		if (auto *current = static_cast<DocumentPage *>(view->currentWidget()))
			active = active || current->doc == page->doc;
	if (active)
		return endDocumentPeek();
	if (_preferences.value(docPeekOnTabKey, false).toBool() && _peeker)
	{
		if (auto *view = tabsFor(page))
		{
			const int index = view->indexOf(page);
			if (index >= 0)
			{
				const QRect local = view->tabBar()->tabRect(index);
				const QRect global(view->tabBar()->mapToGlobal(local.topLeft()), local.size());
				_peeker->peek(page, page->doc->language, global);
			}
		}
	}
	else if (_peeker)
		_peeker->endPeek();
	if (_documentMap && !_documentMap->isHidden())
	{
		if (_preferences.value(docPeekOnMapKey, false).toBool())
			_documentMap->showTemporarily(page, page->doc->language);
		else
			_documentMap->endTemporary();
	}
}

// TCN_MOUSELEAVING of the original: hide the snapshot and restore the map.
// Also the single cleanup point for every interruption the port can observe —
// activation change, close, drag, transfer — so no preview can ever stick.
void PreviewWindow::endDocumentPeek()
{
	if (_peeker)
		_peeker->endPeek();
	if (_documentMap)
		_documentMap->endTemporary();
}

void PreviewWindow::transferPage(DocumentPage *page, bool clone)
{
	endDocumentPeek();
	auto *source = tabsFor(page);
	if (!source || page->doc->unavailable)
		return;
	auto *target = otherView(source);
	if (!clone && source->count() == 1 && !target->count())
		return;
	const bool resumeMonitor = !clone && page->doc->monitoring;
	auto *destination = clonePage(page, target);
	if (!clone)
		removePage(page);
	if (resumeMonitor)
		setMonitoring(destination, true);
	normalizeViews();
	activatePage(destination);
	queueSnapshot();
}

bool PreviewWindow::setDocumentLanguage(DocumentPage *page, int id, bool force)
{
	if (page->doc->language == id && !force)
		return true;
	if (!page->setLanguage(id, true))
		return false;
	if (auto *peer = peerIn(page, otherView(tabsFor(page))))
		peer->setLanguage(id, true, true);
	// The theme pass of setLanguage rewrites the caret-line element colour;
	// the Editing 1 indicator mode must win over it again. The representation
	// colours/appearances of Editing 2 are restored the same way — the
	// maintainStateForNpc/setCRLF pair of the original setLangType.
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view))
		{
			NppEditing::applyToPage(*peer, _preferences);
			applyMarginsTo(*peer);
			if (_viewOptions)
				_viewOptions->restoreRepresentations(*peer);
		}
	if (page == currentDocument())
	{
		queueMapReload();
		queueFunctionListReload();
	}
	return true;
}

void PreviewWindow::setDocumentWrap(DocumentPage *page, bool enabled)
{
	const int mode = enabled ? SC_WRAP_WORD : SC_WRAP_NONE;
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view); peer && peer->send(SCI_GETWRAPMODE) != mode)
		{
			const auto firstLine = peer->send(SCI_DOCLINEFROMVISIBLE, peer->send(SCI_GETFIRSTVISIBLELINE));
			peer->send(SCI_SETWRAPMODE, mode);
			peer->send(SCI_SETFIRSTVISIBLELINE, peer->send(SCI_VISIBLEFROMDOCLINE, firstLine));
		}
}

int PreviewWindow::freeNumber(const DocumentPage *replaced) const
{
	const QString prefix = NppUiLanguage::misc("tab-untitled-string").toCaseFolded();
	QSet<QString> used;
	for (const auto *page : allPages())
		if (page != replaced && page->doc->source != Source::File)
			used.insert(page->name().toCaseFolded());
	int number = 1;
	while (used.contains(prefix + QString::number(number)))
		++number;
	return number;
}

DocumentPage *PreviewWindow::findFile(const QString &path, const DocumentPage *except) const
{
	const auto key = fileKey(path);
	for (auto *page : allPages())
	{
		if ((!except || page->doc != except->doc) && page->doc->source == Source::File && fileKey(page->doc->path) == key)
			return page;
	}
	return nullptr;
}

void PreviewWindow::updatePosition(const DocumentPage *page)
{
	if (_navigation)
		_navigation->refresh();
	_editorStatus->refresh(*page);
}

namespace {

// The platform-language side of a nativeLang switch. At startup KDE's platform
// theme reads LANGUAGE while QApplication is constructed and KIO re-reads it
// when a native chooser is opened; the out-of-process Run picker inherits it
// at spawn. Qt's own standard buttons come from the qtbase catalog of the
// application translator — reloaded here on every switch so dialogs created
// afterwards speak the new language. Regional formats never move: the default
// QLocale captured at startup is restored over any language-driven change.
// ki18n-free selective shadow for the English target: KDE translations reach
// widgets through the Qt translator chain, and a non-empty answer stops the
// lookup — returning the unchanged source text for the observed KDE catalog
// contexts restores English no matter which KDE catalogs were initialized
// (and frozen) earlier in the session, without touching Qt's own contexts.
class KdeSourceTextTranslator final : public QTranslator
{
public:
	QString translate(const char *context, const char *sourceText, const char *disambiguation = nullptr, int n = -1) const override
	{
		if (!context || !sourceText)
			return {};
		static const char *exact[] = {"KStandardGuiItem", "KStandardActions", "KBookmark", "KBookmarkMenu", "KLineEdit", "KMessageWidget", "go back", "go forward", "home page"};
		for (const auto *name : exact)
			if (std::strcmp(context, name) == 0)
				return QString::fromUtf8(sourceText);
		if (std::strncmp(context, "Solid::", 7) == 0 || std::strncmp(context, "KIO::", 5) == 0 || std::strncmp(context, "KFile", 5) == 0)
			return QString::fromUtf8(sourceText);
		return {};
	}
};

struct QtPlatformLanguage
{
	QTranslator translator;
	bool installed = false;
	QVector<QTranslator *> kde;

	static QString platformLocale(const QString &locale)
	{
		return locale.isEmpty() ? QStringLiteral("en_US") : QLocale(locale).name();
	}

	void applyEnvironment(const QString &locale) const
	{
		const auto platform = platformLocale(locale);
		qputenv("LANGUAGE", platform == "en_US" ? QByteArray("en_US") : platform.toLatin1() + ":en_US");
	}

	// Optional KDE Qt-catalogs (<domain>_qt.qm) of the target language, located
	// through the standard data paths — present only when KDE Frameworks
	// translations are installed, never a hard dependency and never a write.
	static QString kdeCatalog(const char *catalog, const QString &locale)
	{
		const QString name = QLocale(locale).name();
		const QString shortName = name.section(u'_', 0, 0);
		for (const QString &language : {name, shortName})
		{
			if (language.isEmpty() || language == QLatin1String("en") || language == QLatin1String("en_US"))
				continue;
			const QString path = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
				QStringLiteral("locale/%1/LC_MESSAGES/%2.qm").arg(language, QString::fromLatin1(catalog)));
			if (!path.isEmpty())
				return path;
		}
		return {};
	}

	void updateKde(const QString &locale)
	{
		for (auto *item : kde)
		{
			QCoreApplication::removeTranslator(item);
			delete item;
		}
		kde.clear();
		const auto install = [this](QTranslator *item) {
			if (QCoreApplication::installTranslator(item))
				kde.append(item);
			else
				delete item;
		};
		if (locale.isEmpty() || QLocale(locale).language() == QLocale::English)
		{
			install(new KdeSourceTextTranslator);
			return;
		}
		for (const char *catalog : {"kwidgetsaddons6_qt", "kconfig6_qt"})
		{
			const QString path = kdeCatalog(catalog, locale);
			if (path.isEmpty())
				continue;
			auto *item = new QTranslator;
			if (item->load(path))
				install(item);
			else
				delete item;
		}
	}

	void install(const QString &locale)
	{
		if (installed)
		{
			QCoreApplication::removeTranslator(&translator);
			installed = false;
		}
		if (!locale.isEmpty() && translator.load(QLocale(locale), QStringLiteral("qtbase"), QStringLiteral("_"), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
			installed = QCoreApplication::installTranslator(&translator);
		updateKde(locale);
	}
};

QtPlatformLanguage &qtPlatformLanguage()
{
	// Deliberately leaked: translators must outlive every dialog of the process.
	static auto *instance = new QtPlatformLanguage;
	return *instance;
}

}

// reloadLang of the original for the running window: changeMenuLang on the
// menu bar, the dock captions, the untitled tab labels and window title, the
// status bar panes. Editor context menus are filled per show from the same
// command captions, so they follow automatically; every dialog created after
// the switch reads the new catalog at construction, exactly like the
// changeDlgLang-on-create model of the original.
void PreviewWindow::retranslateUi()
{
	// reloadContextMenuFromXmlTree of the original: the user's contextMenu.xml
	// is re-read (never written), so TranslateID folder translations resolve in
	// the new language while every custom ItemNameAs/FolderName of the user
	// survives verbatim. Qt standard buttons and the platform language chain
	// follow for every dialog created after the switch.
	loadEditorContextMenu();
	const auto qtLocale = NppUiLanguage::catalog().languages.value(NppUiLanguage::catalog().id).toObject().value("locale").toString();
	qtPlatformLanguage().applyEnvironment(qtLocale);
	qtPlatformLanguage().install(qtLocale);
	_menus.retranslate();
	if (auto *toolBar = findChild<QToolBar *>(QStringLiteral("editorToolBar")))
		static_cast<EditorToolBar *>(toolBar)->refreshCaptions(); // the only object with this name
	if (_characterPanel)
	{
		_characterPanel->setWindowTitle(NppUiLanguage::panel("AsciiInsertion", "PanelTitle"));
		_characterPanel->retranslate();
	}
	if (_clipboardHistory)
	{
		_clipboardHistory->setWindowTitle(NppUiLanguage::panel("ClipboardHistory", "PanelTitle"));
		_clipboardHistory->retranslate();
	}
	if (_documentList)
	{
		_documentList->setWindowTitle(NppUiLanguage::panel("DocList", "PanelTitle"));
		_documentList->retranslate();
	}
	if (_workspace)
	{
		_workspace->setWindowTitle(NppUiLanguage::panel("FolderAsWorkspace", "PanelTitle"));
		_workspace->retranslate();
	}
	if (_documentMap)
		_documentMap->setWindowTitle(NppUiLanguage::panel("DocumentMap", "PanelTitle"));
	if (_functionList)
	{
		_functionList->setWindowTitle(NppUiLanguage::panel("FunctionList", "PanelTitle"));
		_functionList->retranslate();
	}
	if (_results)
		_results->setWindowTitle(NppUiLanguage::misc("find-result-caption"));
	if (_userDefineDock)
		_userDefineDock->setWindowTitle(NppUiLanguage::attribute("UserDefine", "title", QStringLiteral("User Defined Language v2.1")));
	// changeUserDefineLang of the original (Notepad_plus.cpp:7569): the already
	// created UDL panel — open or hidden, docked or floating — re-reads every
	// caption in place; user content, selection and docking state are untouched.
	if (_userDefineEditor)
		_userDefineEditor->retranslate();
	for (int i = 0; i < 3; ++i)
		if (_projects[i])
		{
			_projects[i]->setWindowTitle(NppUiLanguage::panel("ProjectManager", "PanelTitle") + u' ' + QString::number(i + 1));
			_projects[i]->retranslate();
		}
	const auto &language = NppUiLanguage::catalog().languages.value(NppUiLanguage::catalog().id).toObject();
	qApp->setLayoutDirection(language.value("rtl").toBool() ? Qt::RightToLeft : Qt::LeftToRight);
	if (_trayMenu)
		populateTrayMenu();
	// The original applies changeDlgLang to the created DebugInfo only
	// (Notepad_plus.cpp:7561); extending the same treatment to CmdLineArgs and
	// About is a Linux-port extension: the already created dialog instances —
	// open or hidden — follow the new catalog in place instead of keeping the
	// language of their construction.
	if (_cmdLineArgsDialog)
		_cmdLineArgsDialog->retranslate();
	if (_debugInfoDialog)
		_debugInfoDialog->retranslate();
	if (_aboutDialog)
		_aboutDialog->retranslate();
	// changeFindReplaceDlgLang/changeDlgLang("GoToLine") of the original
	// (Notepad_plus.cpp:7503 and 7508): the already created Find and Go To dialogs
	// — open or hidden — re-read their captions from the new catalog in place.
	if (_findDialog)
		_findDialog->retranslate();
	if (_navigation)
		_navigation->retranslate();
	// Notepad_plus.cpp:7544-7555 — the same in-place treatment for the created
	// incremental search bar, Find Characters in Range and Column Editor.
	if (_incrementalFind)
		_incrementalFind->retranslate();
	if (_findCharsDialog)
		_findCharsDialog->retranslate();
	if (_columnDialog)
		_columnDialog->retranslate();
	for (auto *page : uniqueDocuments())
		updateCaption(page, page->isDirty());
	if (auto *page = currentDocument())
		updateActiveInfo(page);
}

void PreviewWindow::updateCaption(DocumentPage *page, bool dirty)
{
	queueDocumentListRefresh();
	auto label = page->name();
	label.replace('&', "&&"); // QTabBar treats a single ampersand as a mnemonic.
	if (dirty)
		label += '*';
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view))
		{
			const int index = view->indexOf(peer);
			view->setTabText(index, label);
			view->setTabIcon(index, peer->statusIcon(dirty));
			view->setTabToolTip(index, page->doc->path.isEmpty() ? page->name() : page->doc->path);
		}
	if (currentDocument() && page->doc == currentDocument()->doc)
		// The manually composed caption carries the modification mark itself,
		// so the savepoint change must retitle — typing, undo back to the
		// savepoint, redo and saving all reach this through savePointChanged.
		updateWindowTitle(currentDocument());
}

QString firstLineTitle(ScintillaEditBase &page)
{
	const auto end = page.send(SCI_GETLINEENDPOSITION, 0);
	QStringDecoder decode(QStringDecoder::Utf8);
	QString name;
	const auto invalid = QStringLiteral("\\/:*?\"<>|");
	bool leading = true;
	// Stop after the visible name is full, even on a multi-megabyte first line.
	for (sptr_t pos = 0; pos < end && name.size() < SessionStore::maxContentTitleLength;)
	{
		const auto size = std::min<sptr_t>(256, end - pos);
		const auto *data = reinterpret_cast<const char *>(page.send(SCI_GETRANGEPOINTER, pos, size));
		if (!data)
			return {};
		const QByteArrayView bytes(data, size);
		const auto nul = bytes.indexOf('\0');
		const QString part = decode(nul < 0 ? bytes : bytes.first(nul));
		for (const QChar ch : part)
		{
			if (leading && ch == ' ')
				continue;
			leading = false;
			if (ch.unicode() < 0x20 || ch.unicode() >= 0xfffe || invalid.contains(ch))
				continue;
			name += ch;
			if (name.size() == SessionStore::maxContentTitleLength)
				break;
		}
		if (nul >= 0)
			break;
		pos += size;
	}
	if (!name.isEmpty() && name.back().isHighSurrogate())
		name.chop(1);
	// Notepad++ trims ASCII spaces again after removing invalid filename characters.
	while (name.endsWith(' '))
		name.chop(1);
	qsizetype start = 0;
	while (start < name.size() && name[start] == ' ')
		++start;
	return name.mid(start);
}

void PreviewWindow::updateContentTitle(DocumentPage *page)
{
	if (page->doc->tabRenamed)
		return;
	const auto title = firstLineTitle(*page);
	if (title.isEmpty() || page->name() == title || tabNameInUse(title))
		return;
	setTemporaryTitle(page, title, false);
}

bool PreviewWindow::tabNameInUse(const QString &title) const
{
	// DocTabView compares full names. A disk file's basename can match a draft.
	for (const auto *other : allPages())
		if (other->doc->source != Source::File && title.compare(other->name(), Qt::CaseInsensitive) == 0)
			return true;
	return false;
}

void PreviewWindow::setTemporaryTitle(DocumentPage *page, const QString &title, bool manual)
{
	const int oldLanguage = page->doc->language;
	page->doc->contentTitle = title;
	page->doc->tabRenamed = manual;
	if (!page->doc->manualLanguage)
		setDocumentLanguage(page, Languages::detect(title));
	updateCaption(page, page->isDirty());
	if (auto *active = currentDocument(); active && active->doc == page->doc)
	{
		if (!manual && oldLanguage == page->doc->language)
			updateWindowTitle(active);
		else
			updateActiveInfo(active);
	}
}

void PreviewWindow::renameTab(DocumentPage *page)
{
	if (!page || page->doc->unavailable)
		return;
	QPointer<DocumentPage> guard(page);
	const auto oldPath = page->doc->path;
	const auto oldName = page->name();
	QDialog dialog(this);
	dialog.setObjectName("renameTabDialog");
	dialog.setWindowTitle(NppUiLanguage::misc("tabrename-title"));
	auto *layout = new QVBoxLayout(&dialog);
	auto *group = new QGroupBox(NppUiLanguage::misc("tabrename-newname"), &dialog);
	group->setAlignment(Qt::AlignHCenter);
	auto *field = new QLineEdit(group);
	field->setObjectName("renameTabName");
	field->setAccessibleName(group->title());
	field->setMaxLength(SessionStore::maxContentTitleLength);
	field->setValidator(new QRegularExpressionValidator(SessionStore::tabNamePattern(), field));
	field->setText(oldName);
	field->selectAll();
	(new QVBoxLayout(group))->addWidget(field);
	layout->addWidget(group);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
	buttons->button(QDialogButtonBox::Ok)->setText(NppUiLanguage::misc("common-ok"));
	buttons->button(QDialogButtonBox::Cancel)->setText(NppUiLanguage::misc("common-cancel"));
	buttons->setCenterButtons(true);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	field->setFocus();
	if (dialog.exec() != QDialog::Accepted || !guard || !tabsFor(page) || !field->hasAcceptableInput())
		return;
	auto title = field->text();
	if (title == (page->doc->source == Source::File ? oldPath : oldName))
		return;
	// StringDlg forbids tabs; Notepad++ trims only ordinary ASCII spaces.
	qsizetype start = 0, end = title.size();
	while (start < end && title[start] == ' ')
		++start;
	while (start < end && title[end - 1] == ' ')
		--end;
	title = title.mid(start, end - start);
	const char *error = title.isEmpty() ? "RenameTabTemporaryNameIsEmpty" : tabNameInUse(title) ? "RenameTabTemporaryNameAlreadyInUse" : nullptr;
	if (error)
	{
		QMessageBox::critical(this, NppUiLanguage::message(error, "title"), NppUiLanguage::message(error, "message"));
		return;
	}
	auto &doc = *page->doc;
	if (doc.source == Source::File)
	{
		if (doc.path != oldPath || NppFileStatus::inspect(oldPath).state != NppFileStatus::State::Missing)
			return;
		setMonitoring(page, false);
		doc.number = freeNumber(nullptr);
		doc.source = Source::Untitled;
		doc.path.clear();
		doc.diskStamp.clear();
		doc.acknowledgedChange.clear();
		doc.diskEncoding = -1;
		doc.needsBackup = true;
		if (page->send(SCI_GETLENGTH) && !page->send(SCI_GETMODIFY))
			page->send(SCI_SETUNDOSAVEPOINT, static_cast<uintptr_t>(-1));
		setDiskReadOnly(page, false);
	}
	setTemporaryTitle(page, title, true);
	queueSnapshot();
}

void PreviewWindow::updateWindowTitle(DocumentPage *page)
{
	setWindowFilePath(page->doc->path);
	// Notepad_plus.cpp:4371-4379 of the original through the port's own
	// caption format: the flag picks the bare file name of a file document,
	// the full native path otherwise — untitled names have no directory part
	// in either mode. Only the visible caption is affected: the file path
	// above, the tab tooltips, the session and the history keep the full path.
	auto title = page->doc->source == Source::File
		? NppShortTitle::captionPath(QDir::toNativeSeparators(page->doc->path), NppShortTitle::enabled(_preferences))
		: page->name();
	// qt_setWindowTitle_helperHelper of qwidget.cpp processes every "[*]"
	// series of the title: an odd-count series loses its last marker to the
	// modification substitution, every even-count series collapses pairwise
	// into literal markers. Two caption shapes follow from that:
	//
	// A document part NOT starting with a literal "[*]" takes the standard
	// Qt template — the leading modification placeholder plus the part with
	// every literal marker doubled: the prefix series is exactly one marker
	// long, so the substitution shows the star only when modified, and the
	// escaped literal series collapse back exactly. The template is static
	// per document — Qt itself re-evaluates it on every setWindowModified —
	// and the placeholder keeps setWindowModified silent: without any "[*]"
	// in the title it warns on every dirty transition.
	//
	// A document part starting with a literal "[*]" cannot use that
	// template — the prefix series would merge with the escaped leading
	// marker into an odd series pairing left-to-right — so the caption is
	// composed manually, star ahead of the part, and then escaped as a
	// whole: doubling makes every series even and the Qt helper collapses
	// them back into exactly the intended caption. updateCaption refreshes
	// the caption on every savepoint change, so the manual star follows
	// typing, undo, redo and saving without any tab switch. The escaped
	// leading marker also keeps the title carrying a "[*]" sequence at all
	// times, so even this shape never trips the setWindowModified warning.
	if (title.startsWith(QLatin1String("[*]")))
	{
		auto caption = (page->isDirty() ? QStringLiteral("*") : QString()) + title + " — " + NppUiLanguage::port("app.title");
		caption.replace("[*]", "[*][*]"); // Qt-helper inversion: even series collapse back to the exact literals.
		setWindowTitle(caption);
	}
	else
	{
		title.replace("[*]", "[*][*]"); // Double the literal markers of the document part only.
		setWindowTitle("[*]" + title + " — " + NppUiLanguage::port("app.title"));
	}
	setWindowModified(page->isDirty());
}

void PreviewWindow::updateLargeFileNotice()
{
	if (!_largeFileNotice)
		return;
	// Once a buffer is large its snapshots and backup copies are gone for
	// good — the flag is creation-fixed, so the warning is purely a property
	// of the document itself; a small file or an unrestricted open never shows it.
	auto *page = currentDocument();
	_largeFileNotice->setVisible(page && page->doc->largeFile && !page->doc->largeNoticeDismissed);
}

void PreviewWindow::updateActiveInfo(DocumentPage *page)
{
	queueDocumentListRefresh();
	_sessionChanged = true;
	updateWindowTitle(page);
	refreshDiskActions();
	for (int id : Languages::commands())
		_menus.command(id)->setChecked(id == page->doc->language);
	_menus.command(IDM_LANG_USER)->setChecked(page->doc->language == IDM_LANG_USER);
	for (auto *action : findChildren<QAction *>())
		if (NppUdl::isCommand(action->data().toInt()))
			action->setChecked(action->data().toInt() == page->doc->language);
	_editorStatus->setDocument(*page, Languages::description(page->doc->language), static_cast<unsigned>(page->doc->info.encoding),
		page->doc->info.endings, page->doc->ansiMode);
	if (_characterPanel)
		_characterPanel->setDocument(static_cast<unsigned>(page->doc->info.encoding), page->doc->ansiMode);
	_menus.command(IDM_VIEW_WRAP)->setChecked(page->send(SCI_GETWRAPMODE) != SC_WRAP_NONE);
	_menus.command(IDM_EDIT_RTL)->setChecked(NppTextDirection::isRTL(*page));
	_menus.command(IDM_EDIT_LTR)->setChecked(!NppTextDirection::isRTL(*page));
	NppHiddenLines::reapply(*page);
	_navigation->refresh();
	updateLargeFileNotice();
	updateSaveActions();
	updateReadOnlyActions(page);
	updateEditActions();
}

void PreviewWindow::showFileError(const QString &title, const QString &reason, const QString &path)
{
	QMessageBox dialog(QMessageBox::Warning, title, reason, QMessageBox::Ok, this);
	dialog.setTextFormat(Qt::PlainText);
	dialog.setInformativeText(path);
	dialog.exec();
}

NppSession::File PreviewWindow::sessionFileInfo(DocumentPage *page) const
{
	NppSession::File file;
	if (page->deferredView)
	{
		file = *page->deferredView;
		file.extraAttributes.clear();
	}
	else
		SessionView::capture(*page, file);
	file.wordWrap = page->send(SCI_GETWRAPMODE) != SC_WRAP_NONE;
	file.rtl = NppTextDirection::isRTL(*page);
	file.filename = page->doc->source == Source::File ? page->doc->path : page->name();
	file.lang = Languages::label(page->doc->language);
	const int encoding = static_cast<int>(page->doc->info.encoding);
	file.encoding = encoding > 3 && !page->doc->ansiMode ? encoding : -1;
	file.userReadOnly = page->doc->userReadOnly;
	auto *view = tabsFor(page);
	file.tabPinned = view->isPinned(page);
	file.tabColourId = TabColours::colourId(*view->tabBar(), view->indexOf(page));
	return file;
}

void PreviewWindow::applySessionFile(DocumentPage *page, const NppSession::File &file, int snapshotLanguage)
{
	{
		// NppIO.cpp:2566-2606 of the original starts from L_TEXT, never
		// re-detects a session entry and applies the result UNCONDITIONALLY:
		// a caption that resolves to nothing — a since-removed user language,
		// a caption of another interface language — means plain text, and so
		// does a caption empty or absent in the format (Parameters.cpp:3537
		// reads a missing lang as L"", which is not the caption of any menu
		// item) — extension detection belongs to new files only. The numeric
		// id of an own-snapshot entry makes the type of a built-in language
		// unambiguous, and built-in ids are stable: the caption may correct a
		// drifting positional user-language slot, but it must never
		// substitute a known built-in — in particular not by a user language
		// that happens to carry its caption in another interface language.
		const int id = file.lang.isEmpty() ? 0 : Languages::fromSessionName(file.lang);
		const bool substitution = snapshotLanguage != 0 && !NppUdl::isCommand(snapshotLanguage)
			&& (id == 0 || NppUdl::isCommand(id));
		if (!substitution)
			setDocumentLanguage(page, id ? id : IDM_LANG_TEXT);
	}
	if (page->doc->unavailable)
	{
		page->deferredView = file;
		page->doc->userReadOnly = file.userReadOnly;
	}
	else
	{
		SessionView::restore(*page, file);
		setUserReadOnly(page, file.userReadOnly);
	}
	// The wrap restoration of the original: a large file keeps word wrap off
	// while the restriction deactivates it, regardless of the saved state.
	if (!page->doc->largeFile || !_preferences.value(NppPerformance::deactivateWordWrapKey, true).toBool())
		setDocumentWrap(page, file.wordWrap);
	// Per-buffer direction like the original File@RTL: absent means LTR, so
	// old sessions open unchanged. Clones share the document direction.
	if (NppTextDirection::isRTL(*page) != file.rtl)
		NppTextDirection::apply(*page, file.rtl);
	updateCaption(page, page->isDirty());
	setTabColour(page, file.tabColourId);
	if (page == currentDocument())
		updateActiveInfo(page);
}

void PreviewWindow::configureBackupTimer()
{
	if (_session && _session->writable() && !_restoreIncomplete && _preferences.value(rememberSession, true).toBool()
		&& _preferences.value(periodicBackup, true).toBool())
		_backupTimer.start(1000 * std::clamp(_preferences.value(backupInterval, 7).toInt(), 1, 86400));
	else
		_backupTimer.stop();
}

void PreviewWindow::queueSnapshot()
{
	_sessionChanged = true;
	if (_restoring || !_backupTimer.isActive() || _snapshotQueued)
		return;
	_snapshotQueued = true;
	QTimer::singleShot(0, this, [this] {
		_snapshotQueued = false;
		if (_backupTimer.isActive())
			periodicSnapshot();
	});
}

bool PreviewWindow::snapshot(bool includeChanges, QString &error, const QSet<DocumentState *> *discarded)
{
	SessionStore::Snapshot state;
	state.activeView = _tabs == _views[1] ? 1 : 0;
	QSet<DocumentState *> captured;
	for (int group = 0; group < 2; ++group)
	{
		auto *tabs = _views[group];
		auto &view = state.views[group];
		for (int i = 0; i < tabs->count(); ++i)
		{
			auto *page = static_cast<DocumentPage *>(tabs->widget(i));
			const bool omitEmpty = page->doc->source == Source::Untitled && (page->doc->tabRenamed || !page->isDirty()) && !page->send(SCI_GETLENGTH);
			if (omitEmpty || (!includeChanges && page->doc->source != Source::File))
				continue;
			if (i <= tabs->currentIndex())
				view.activeIndex = view.files.size();
			SessionStore::Entry item;
			static_cast<NppSession::File &>(item) = sessionFileInfo(page);
			item.id = page->doc->sessionId;
			item.kind = page->doc->source;
			item.number = page->doc->number;
			item.tabRenamed = page->doc->tabRenamed && item.kind != Source::File;
			item.contentNamed = !item.tabRenamed && !page->doc->contentTitle.isEmpty() && item.kind == Source::Untitled;
			item.diskStamp = page->doc->diskStamp;
			if (includeChanges)
				item.acknowledgedChange = page->doc->acknowledgedChange;
			item.language = page->doc->language;
			item.manualLanguage = page->doc->manualLanguage;
			item.currentEncoding = static_cast<int>(page->doc->info.encoding);
			item.savedEncoding = static_cast<int>(page->doc->savedEncoding);
			item.diskEncoding = page->doc->diskEncoding;
			item.nonRoundtripEncoding = page->doc->info.nonRoundtripEncoding;
			item.ansiMode = page->doc->ansiMode;
			item.eolMode = page->send(SCI_GETEOLMODE);
			item.endings = QString::fromUtf8(page->doc->info.endings);
			item.largeFile = page->doc->largeFile;
			item.dirty = includeChanges && page->isDirty() && !(discarded && discarded->contains(page->doc.get()));
			// Clear Change History empties the undo buffer and this Scintilla resets
			// the save point with it, but the text can still differ from the disk
			// revision — dirtyBeyondUndo is exactly that state and must be captured
			// as text-dirty, or a crash recovery would restore unsaved bytes while
			// believing the document is already saved.
			item.textDirty = item.dirty && (page->send(SCI_GETMODIFY) || page->doc->dirtyBeyondUndo);
			// FileManager::backupCurrentBuffer of the original returns early
			// for a large file: no snapshot contents are written at all, and a
			// crash recovery reopens the clean disk file instead.
			// needsBackup=false trusts the backup captured by an earlier snapshot
			// of this process — but only while that backup still exists. A vanished
			// backup (external cleanup, accidents) must transparently re-capture the
			// correct bytes from memory: the document did not change since the
			// capture, so the rewritten backup is exactly the missing generation.
			const bool backupMissing = item.dirty && !page->doc->needsBackup && !page->doc->largeFile
				&& !_session->backupModified(item.id).has_value();
			if (item.dirty && (page->doc->needsBackup || backupMissing) && !captured.contains(page->doc.get()) && !page->doc->largeFile)
			{
				const auto length = page->send(SCI_GETLENGTH);
				const auto *bytes = reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER));
				if (!bytes && length)
				{
					error = NppUiLanguage::port("session.read-tab").arg(page->name());
					return false;
				}
				item.contents = QByteArray(bytes, length);
			}
			// The spelling tags belong to the text generation, not to the capture
			// that wrote it: needsBackup=false means no insertion or deletion since
			// the capture, and tags only ever change on exactly those events, so the
			// current export describes the reused backup bytes exactly. Re-exporting
			// on every snapshot keeps the correct tags bound to their generation even
			// when a periodic snapshot already captured the text before the close.
			if (item.dirty && !page->doc->largeFile)
			{
				size_t spelled = 0;
				if (const auto *blob = _exportSpellings(page->send(SCI_GETDOCPOINTER, 0, 0), &spelled))
					item.spellings = QByteArray(reinterpret_cast<const char *>(blob), spelled);
			}
			if (item.dirty)
				captured.insert(page->doc.get());
			view.files.append(std::move(item));
		}
	}
	if (!_session->save(state, error, _retirePrevious))
		return false;
	_retirePrevious = false;
	_sessionChanged = false;
	for (auto *page : uniqueDocuments())
		page->doc->needsBackup = !captured.contains(page->doc.get());
	return true;
}

void PreviewWindow::periodicSnapshot()
{
	if ((!_sessionChanged && !_retirePrevious) || _restoring || _restoreIncomplete || !_backupTimer.isActive()
		|| !_session || !_session->writable())
		return;
	QString error;
	if (!snapshot(true, error) && error != _lastSessionError)
		statusBar()->showMessage(NppUiLanguage::port("session.snapshot-error").arg(error));
	_lastSessionError = error;
}

void PreviewWindow::confirmRecoveredSession(const QString &diagnostic)
{
	QMessageBox dialog(QMessageBox::Warning, NppUiLanguage::port("session.recovery-title"),
		NppUiLanguage::port("session.recovery-notice"), QMessageBox::NoButton, this);
	dialog.setTextFormat(Qt::PlainText);
	dialog.setInformativeText(NppUiLanguage::port("session.recovery-options"));
	dialog.setDetailedText(diagnostic);
	auto *use = dialog.addButton(NppUiLanguage::port("session.use-recovered"), QMessageBox::AcceptRole);
	auto *openOnly = dialog.addButton(NppUiLanguage::port("session.open-only"), QMessageBox::RejectRole);
	dialog.setDefaultButton(openOnly);
	dialog.setEscapeButton(openOnly);
	dialog.exec();
	if (dialog.clickedButton() != use)
		return;
	QString archivePath, error;
	if (_session->acceptRecovered(archivePath, error))
		QTimer::singleShot(0, this, [this, archivePath] {
			statusBar()->showMessage(NppUiLanguage::port("session.archive-location").arg(NppUiLanguage::isolatedInsertion(archivePath)));
		});
	else
		showFileError(NppUiLanguage::port("session.resume-failed"), error, NppUiLanguage::isolatedInsertion(archivePath));
}

enum class SessionFileAction { Open, Placeholder, Skip };

SessionFileAction sessionFileAction(QWidget *owner, const QString &path, std::optional<bool> &keepAbsent, const QString &manualSession = {})
{
	if (!path.startsWith('/') || path.startsWith("//") || path.contains(QChar::Null))
		return SessionFileAction::Skip;
	const auto observe = [&] {
		const auto disk = NppFileStatus::inspect(path);
		if (disk.state == NppFileStatus::State::Present)
			return SessionFileAction::Open;
		if (disk.error == EISDIR || disk.error == ENAMETOOLONG || disk.error == EINVAL)
			return SessionFileAction::Skip;
		return SessionFileAction::Placeholder;
	};
	auto action = observe();
	if (action != SessionFileAction::Placeholder)
		return action;
	if (!keepAbsent.has_value())
	{
		const auto key = manualSession.isEmpty() ? "FileInaccessibleDefaultSessionXml" : "FileInaccessibleUserSession";
		auto message = NppUiLanguage::message(key, "message");
		if (!manualSession.isEmpty())
			message.replace("$STR_REPLACE$", NppUiLanguage::isolatedInsertion(QFileInfo(manualSession).absoluteFilePath()));
		QMessageBox dialog(QMessageBox::NoIcon, NppUiLanguage::message(key, "title"), message,
			QMessageBox::Yes | QMessageBox::No, owner);
		dialog.setObjectName("sessionAbsentFilesQuestion");
		keepAbsent = confirmFileChange(dialog, QMessageBox::Yes);
		action = observe(); // The file may have returned while the question was open.
	}
	return action == SessionFileAction::Placeholder && !*keepAbsent ? SessionFileAction::Skip : action;
}

bool PreviewWindow::startSession(bool bypass, bool demo, bool monitorOnOpen)
{
	_monitorOnOpen = monitorOnOpen;
	if (!bypass)
	{
		_session = std::make_unique<SessionStore>(sessionDirectory());
		SessionStore::Snapshot state;
		QString message;
		const auto status = _session->open(state, message);
		showWithDockLayout(status == SessionStore::Status::Busy);
		_restoring = true;
		const bool remember = _preferences.value(rememberSession, true).toBool();
		if (remember && (status == SessionStore::Status::Loaded || status == SessionStore::Status::Recovered))
		{
			QHash<QString, DocumentPage *> opened;
			std::array<DocumentPage *, 2> selected{};
			std::optional<bool> keepAbsent;
			if (!NppAbsentFiles::keep(_preferences))
				keepAbsent = false;
			for (int group = 0; group < 2; ++group)
			{
				auto *tabs = _views[group];
				const auto &view = state.views[group];
				for (int i = 0; i < view.files.size(); ++i)
				{
					const auto &entry = view.files.at(i);
					auto *page = opened.value(entry.id);
					if (page)
						page = clonePage(page, tabs);
					else
					{
						const auto path = entry.kind == Source::File ? entry.filename : QString();
						// A verified snapshot is enough to restore an edited file whose original is gone.
						const auto action = entry.kind == Source::File && !entry.dirty
							? sessionFileAction(this, path, keepAbsent) : SessionFileAction::Open;
						if (action == SessionFileAction::Skip)
							continue;
						selectView(tabs);
						if (addDocument(entry.kind, path, nullptr, &entry, -1, action == SessionFileAction::Placeholder))
						{
							page = currentDocument();
							opened.insert(entry.id, page);
						}
					}
					if (!page)
					{
						_restoreIncomplete = true;
						continue;
					}
					applySessionFile(page, entry, entry.language);
					if (entry.manualLanguage && !entry.lang.isEmpty())
					{
						// The caption is the final word on the restored language of a
						// built-in entry — a colliding named entry shadowed by the
						// generic caption is downgraded to plain text, so the manual
						// flag of its numeric application must not keep blocking the
						// Save As re-detection (same rule as the session-file import
						// below). Positional user-language entries are already the
						// final word of addDocument itself: their number is void
						// evidence across definition changes and the exact caption
						// decided there whether anything survived at all.
						if (!NppUdl::isCommand(entry.language))
						{
							// Every reachable case of this built-in branch is
							// already decided by the caption comparison alone:
							// a genuine manual entry keeps a non-generic caption
							// (the numeric substitution protects its language
							// either way), and the only generic-captioned entry
							// — the unnamed pick, numeric IDM_LANG_USER — fell
							// back to plain text inside addDocument no matter
							// what the caption resolves to now, so its flag must
							// stay cleared even when a user language carries the
							// colliding caption since 255987b08.
							const int resolved = Languages::fromSessionName(entry.lang);
							if (resolved)
								page->doc->manualLanguage = entry.lang != NppUiLanguage::commandCaption(IDM_LANG_USER);
						}
					}
					tabs->setPinned(page, entry.tabPinned);
					if (i == view.activeIndex)
						selected[group] = page;
				}
			}
			for (int group = 0; group < 2; ++group)
				if (selected[group])
					_views[group]->setCurrentWidget(selected[group]);
			normalizeViews();
			auto *focus = _views[state.activeView]->count() ? _views[state.activeView] : _views[1 - state.activeView];
			if (focus->count())
				activatePage(static_cast<DocumentPage *>(focus->currentWidget()));
		}
		_restoring = false;
		if (_restoreIncomplete)
			showFileError(NppUiLanguage::port("session.recovery-title"), NppUiLanguage::port("session.restore-partial"), {});
		else if (remember && status == SessionStore::Status::Recovered)
			confirmRecoveredSession(message);
		else if (status == SessionStore::Status::Error)
			showFileError(NppUiLanguage::port("session.recovery-title"), message, {});
		else if (status == SessionStore::Status::Busy)
			statusBar()->showMessage(message);
		configureBackupTimer();
	}
	else
		showWithDockLayout(true);
	return _tabs->count() || addDocument(demo ? Source::Example : Source::Untitled);
}

// The single overwrite confirmation of the workspace save, shared verbatim:
// native dialogs validate only the typed name, so the extension-appended
// final path is confirmed here exactly once and cancelling writes nothing.
bool PreviewWindow::confirmOverwrite(const QString &path)
{
	QMessageBox box(QMessageBox::Warning, NppUiLanguage::port("project.confirm-overwrite-title"),
		NppUiLanguage::port("project.confirm-overwrite-message").replace("%1", QFileInfo(path).fileName()),
		QMessageBox::NoButton, this);
	box.setObjectName(QStringLiteral("sessionOverwriteConfirm"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
	box.setOption(QMessageBox::Option::DontUseNativeDialog);
#endif
	box.setTextFormat(Qt::PlainText);
	auto *overwrite = box.addButton(NppUiLanguage::port("project.confirm-overwrite-overwrite"), QMessageBox::AcceptRole);
	auto *cancel = box.addButton(NppUiLanguage::port("project.confirm-overwrite-cancel"), QMessageBox::RejectRole);
	box.setDefaultButton(cancel);
	box.setEscapeButton(cancel);
	box.exec();
	return box.clickedButton() == overwrite;
}

void PreviewWindow::saveSessionFile()
{
	QFileDialog dialog(this, NppUiLanguage::commandCaption(IDM_FILE_SAVESESSION));
	dialog.setOption(QFileDialog::DontUseNativeDialog);
	dialog.setAcceptMode(QFileDialog::AcceptSave);
	dialog.setFileMode(QFileDialog::AnyFile);
	auto *includeWorkspace = new QCheckBox(NppUiLanguage::misc("session-save-folder-as-workspace"), &dialog);
	includeWorkspace->setObjectName(QStringLiteral("sessionIncludeWorkspace"));
	includeWorkspace->setEnabled(!_workspace->isHidden());
	auto *grid = qobject_cast<QGridLayout *>(dialog.layout());
	grid->addWidget(includeWorkspace, grid->rowCount(), 0, 1, grid->columnCount());
	// fileSaveSession of the original NppIO.cpp: with a user-defined extension
	// the dialog offers the session filter first and appends the extension to
	// a bare typed name. Native dialogs validate only the typed name while the
	// default extension is appended afterwards — exactly like the workspace
	// save — so the dialog confirmation is suppressed and the final path is
	// confirmed ourselves exactly once; cancelling writes nothing.
	const auto extension = NppSession::normalizedExtension(_preferences.value(sessionFileExtension).toString());
	if (!extension.isEmpty())
	{
		dialog.setNameFilters({NppUiLanguage::port("session.file-filter") + u" (*" + extension + u')',
			NppUiLanguage::port("project.all-files-filter")});
		dialog.setDefaultSuffix(extension.mid(1));
	}
	dialog.setOption(QFileDialog::DontConfirmOverwrite, true);
	dialog.setDirectory(initialDir());
	QString path;
	for (;;)
	{
		if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
		{
			rememberUsedDir(dialog.directory().absolutePath());
			return;
		}
		path = dialog.selectedFiles().constFirst();
		if (!QFileInfo::exists(path) || confirmOverwrite(path))
			break;
		dialog.selectFile(path);
	}
	rememberUsedDir(QFileInfo(path).absolutePath());
	NppSession::Document session;
	if (includeWorkspace->isChecked())
	{
		loadWorkspaceState();
		session.fileBrowser = _workspace->tree()->state();
	}
	collectSessionFile(session);
	if (const auto error = NppSession::write(path, session); !error.isEmpty())
		showFileError(NppUiLanguage::port("session.save-failed"), error, path);
}

void PreviewWindow::collectSessionFile(NppSession::Document &session, bool forWriteback) const
{
	session.activeView = _tabs == _views[1] ? 1 : 0;
	for (int group = 0; group < 2; ++group)
	{
		auto *tabs = _views[group];
		auto &view = group ? session.subView : session.mainView;
		for (int i = 0; i < tabs->count(); ++i)
		{
			auto *page = static_cast<DocumentPage *>(tabs->widget(i));
			if (page->doc->source != Source::File)
				continue;
			// The explicit Save Session dialog keeps the established export
			// semantics verified by absent-files.py: entries whose file is not
			// on disk right now are left out. The automatic writeback of a
			// loaded session is writeSession of the original instead — it
			// records every open file document without re-checking the disk:
			// a placeholder the user explicitly chose to keep (the absent-
			// entries answer) MUST survive it, because dropping it here would
			// silently destroy the reference the user just preserved.
			if (!forWriteback && (!QFileInfo(page->doc->path).isFile() ||
				(page->doc->unavailable && NppFileStatus::inspect(page->doc->path).state != NppFileStatus::State::Present)))
				continue;
			if (i <= tabs->currentIndex())
				view.activeIndex = view.files.size();
			view.files.append(sessionFileInfo(page));
		}
	}
}

// fileOpenSession of the original NppIO.cpp: under the multi-instance or
// open-session-in-a-new-instance choice a non-empty window passes the session
// file to a fresh independent process instead of merging it into the current
// one; an otherwise empty instance loads it in place and remembers the file
// for the automatic write-back on exit.
void PreviewWindow::openSessionInteractively(const QString &path)
{
	bool empty = true;
	int pages = 0;
	for (auto *tabs : _views)
		for (int i = 0; i < tabs->count(); ++i)
		{
			++pages;
			const auto *page = static_cast<DocumentPage *>(tabs->widget(i));
			if (page->doc->source != Source::Untitled || page->isDirty())
				empty = false;
		}
	empty = empty && pages <= 2;
	const int mode = NppInstance::mode(_preferences);
	if (!empty && (mode == NppInstance::SessionInInstance || mode == NppInstance::Multi))
	{
		// Exactly the original's ShellExecute argument order — no shell, one
		// argument each, spaces and Unicode travel verbatim. A failed spawn
		// never drops the user's request silently (the original cannot even
		// report it): the failure is shown, the session file itself stays
		// where it is for the next attempt.
		qint64 pid = 0;
		if (!QProcess::startDetached(QCoreApplication::applicationFilePath(),
			{QStringLiteral("-multiInst"), QStringLiteral("-nosession"), QStringLiteral("-openSession"), path}, QString(), &pid))
			showFileError(NppUiLanguage::commandCaption(IDM_FILE_LOADSESSION), NppUiLanguage::port("session.spawn-failed"), path);
		return;
	}
	bool complete = false;
	QByteArray contentHash;
	if (loadSessionFile(path, &complete, &contentHash) && complete && empty && mode == NppInstance::SessionInInstance)
		trackLoadedSession(path, contentHash);
}

void PreviewWindow::receiveHandoff(const QByteArray &cwd, const QList<QByteArray> &rawArgs)
{
	// The WM_COPYDATA receiver path of NppBigSwitch.cpp: the command line is
	// parsed exactly as if it were this process's own, but relative paths
	// belong to the caller's working directory — the sender resolved nothing.
	QStringList arguments;
	for (const auto &raw : rawArgs)
		arguments.append(QString::fromLocal8Bit(raw));
	const auto input = parseCommandLineArgs(arguments);
	const QString base = QFile::decodeName(cwd);
	QStringList resolved;
	for (const auto &path : input.paths)
	{
		if (path.isEmpty())
			continue;
		resolved.append(path.startsWith('/') ? path : QDir::cleanPath(base + '/' + path));
	}
	// loadCommandlineParams of the original: the session interpretation is
	// allowed only for exactly one file — several paths after -openSession
	// are ordinary documents, exactly like the original's fnss.size() == 1.
	if (input.openSession && resolved.size() == 1)
	{
		bool complete = false;
		QByteArray contentHash;
		if (loadSessionFile(resolved.first(), &complete, &contentHash) && complete && NppInstance::mode(_preferences) == NppInstance::SessionInInstance)
			trackLoadedSession(resolved.first(), contentHash);
	}
	else if (input.foldersAsWorkspace)
		openWorkspace(resolved, false);
	else
		openPaths(resolved, input.monitor);
	// winmain.cpp:924 of the original: the forwarded parameter block exists
	// at all only when files travel with it — a file-less launch activates
	// the running window and nothing else, so -n/-c/-l/-udl never reposition
	// or restyle an unrelated document the user is editing.
	if (!resolved.isEmpty())
		applyCommandLineDocumentOptions(*this, input);
	// NppBigSwitch.cpp:984 of the original assigns, never latches: every new
	// handoff replaces the nosession mark, so an ordinary later launch fully
	// restores the session-owning exit behaviour of this instance.
	_forwardedNoSession = input.noSession;
	// NPPM_INTERNAL_RESTOREFROMMINIMIZED + SetForegroundWindow of the
	// original: even a file-less launch reactivates the running window. A
	// window hiding in the tray is the same reactivation — the original's
	// tray restoration path — not a bare show.
	if (_hiddenToTray)
		restoreFromTray();
	else if (isMinimized())
		showNormal();
	else if (!isVisible())
		show();
	raise();
	activateWindow();
}

bool PreviewWindow::loadSessionFile(const QString &path, bool *complete, QByteArray *contentHash)
{
	if (complete)
		*complete = false;
	NppSession::Document session;
	// The writeback identity must be the exact bytes this parse consumes —
	// anything read later can already be someone else's edit: the absent-file
	// question alone gives the user or another program plenty of time to
	// replace the file on disk while loading is still in progress.
	QFile input(path);
	if (!input.open(QIODevice::ReadOnly))
	{
		showFileError(NppUiLanguage::message("SessionFileInvalidError", "title"), input.errorString(), path);
		return false;
	}
	const QByteArray bytes = input.readAll();
	input.close();
	const auto error = NppSession::readContent(bytes, session);
	if (!error.isEmpty())
	{
		showFileError(NppUiLanguage::message("SessionFileInvalidError", "title"), error, path);
		return false;
	}
	if (contentHash)
		*contentHash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
	auto *previous = currentDocument();
	const bool wasRestoring = _restoring;
	_restoring = true;
	std::array<DocumentPage *, 2> selected{};
	QHash<DocumentState *, bool> importedPins;
	const bool rememberAbsent = NppAbsentFiles::keep(_preferences);
	std::optional<bool> keepAbsent;
	if (!rememberAbsent)
		keepAbsent = false;
	QStringList unsupported;
	// Every session entry that does not become a document — for ANY reason,
	// a temporarily unreachable disk included — means the in-memory state is
	// not the file on disk anymore. Only complete reads may ever write back.
	bool anySkipped = false;
	for (int group = 0; group < 2; ++group)
	{
		auto *tabs = _views[group];
		const auto &view = group ? session.subView : session.mainView;
		for (int i = 0; i < view.files.size(); ++i)
		{
			const auto &item = view.files.at(i);
			const auto filename = NppSession::localPath(item.filename, path);
			// loadSession of the original erases entries matching the session
			// or workspace extensions — no recursive sessions, no embedded
			// workspace files. The port never opens them as documents either,
			// but unlike the original counts the drop as an incomplete read:
			// the automatic write-back must not silently destroy the reference.
			if (!filename.isEmpty() && (isSessionFile(filename) || isWorkspaceFile(filename)))
			{
				anySkipped = true;
				continue;
			}
			if (!filename.startsWith('/'))
			{
				if (!rememberAbsent)
					unsupported.append(item.filename);
				anySkipped = true;
				continue;
			}
			selectView(tabs);
			auto *page = findFile(filename);
			if (page && tabsFor(page) != tabs)
				page = clonePage(page, tabs);
			else if (!page)
			{
				const auto action = sessionFileAction(this, filename, keepAbsent, path);
				if (action == SessionFileAction::Skip)
				{
					anySkipped = true;
					continue;
				}
				const int encoding = item.encoding > 3 && NppEncodings::supported(item.encoding) ? item.encoding : -1;
				if (addDocument(Source::File, filename, singleEmptyDraft(tabs), nullptr, encoding, action == SessionFileAction::Placeholder))
					page = currentDocument();
			}
			if (!page)
			{
				anySkipped = true;
				continue;
			}
			applySessionFile(page, item);
			importedPins.insert(page->doc.get(), item.tabPinned);
			if (!item.lang.isEmpty())
			{
				// Same downgrade rule as the snapshot entries: a caption
				// resolving to nothing at all — the generic item with no
				// same-named user language behind it, a foreign interface
				// language, a since-removed user language — already fell back
				// to plain text inside applySessionFile and is no explicit
				// setting of this session either, so the manual pick must not
				// survive and block the Save As re-detection; named user
				// languages carry localization-independent names and keep
				// resolving.
				// 255987b08 of the original made even the generic caption a
				// genuine resolution whenever a user language literally carries
				// it — exactly like any other named caption — so the exception
				// lifts only then; without such a user language the generic
				// caption still denotes the unnamed state (NppIO.cpp:2586 — no
				// restorable language) and the Save As re-detection stays free.
				const int resolved = Languages::fromSessionName(item.lang);
				page->doc->manualLanguage = resolved != 0
					&& (item.lang != NppUiLanguage::commandCaption(IDM_LANG_USER) || NppUdl::isCommand(resolved));
			}
			if (i == view.activeIndex)
				selected[group] = page;
		}
	}
	// Existing tabs keep their relative order as they enter or leave the pinned prefix.
	for (int group = 0; group < 2; ++group)
	{
		auto *tabs = _views[group];
		for (int i = tabs->pinnedCount() - 1; i >= 0; --i)
		{
			auto *page = static_cast<DocumentPage *>(tabs->widget(i));
			if (!importedPins.value(page->doc.get(), true))
				tabs->setPinned(page, false);
		}
		for (int i = tabs->pinnedCount(); i < tabs->count(); ++i)
		{
			auto *page = static_cast<DocumentPage *>(tabs->widget(i));
			if (importedPins.value(page->doc.get()))
				tabs->setPinned(page, true);
		}
		if (selected[group])
			tabs->setCurrentWidget(selected[group]);
	}
	if (!importedPins.isEmpty())
	{
		for (int group = 0; group < 2; ++group)
		{
			auto *tabs = _views[group];
			if (auto *placeholder = singleEmptyDraft(tabs); placeholder && _views[1 - group]->count())
				removePage(placeholder);
		}
	}
	normalizeViews();
	auto *focus = _views[session.activeView]->count() ? _views[session.activeView] : _views[1 - session.activeView];
	if (importedPins.isEmpty() && previous)
		activatePage(previous);
	else if (focus->count())
		activatePage(static_cast<DocumentPage *>(focus->currentWidget()));
	_restoring = wasRestoring;
	if (session.fileBrowser && !session.fileBrowser->roots.isEmpty())
	{
		auto &browser = *session.fileBrowser;
		browser.selected = NppSession::localPath(browser.selected, path);
		for (auto &root : browser.roots)
		{
			root.name = NppSession::localPath(root.name, path);
			for (auto &directory : root.expanded)
				directory = NppSession::localPath(directory, path);
		}
		_workspaceLoaded = true;
		_workspace->tree()->restore(browser);
		_workspace->show();
		_workspace->raise();
	}
	queueSnapshot();
	if (!unsupported.isEmpty())
		showFileError(NppUiLanguage::message("FileInaccessibleUserSession", "title"), NppUiLanguage::port("session.files-missing"), unsupported.join('\n'));
	// Only a completely read session is ever complete: any skipped entry —
	// a file on a disconnected disk included — means the in-memory state no
	// longer represents the file on disk, and an automatic writeback of it
	// would silently destroy the skipped references.
	if (complete)
		*complete = unsupported.isEmpty() && !anySkipped;
	return true;
}

QMenu *PreviewWindow::pluginsMenuFor(const QString &path)
{
	_macroMenu = _menus.macroMenu();
	QMenu *root = _menus.pluginsMenu();
	if (!root || path.isEmpty())
		return nullptr;
	for (QAction *action : root->actions())
		if (action->menu() && action->text() == path)
			return action->menu();
	return root->addMenu(path);
}

namespace {

// The preview runs one window per process, so the host callbacks may use this single
// instance pointer. A multi-window design would pass the window through the user pointer.
PreviewWindow *pluginWindow = nullptr;

intptr_t hostScintilla(unsigned int message, uintptr_t wParam, intptr_t lParam)
{
	return pluginWindow ? pluginWindow->pluginScintilla(message, wParam, lParam) : 0;
}

void hostAddCommand(void *user, const char *menuPath, const char *title, const char *shortcut,
	void (*callback)(void *), void *callbackData)
{
	auto *window = static_cast<PreviewWindow *>(user);
	QMenu *menu = window->pluginsMenuFor(QString::fromUtf8(menuPath ? menuPath : ""));
	if (!menu || !callback)
		return;
	window->addPluginCommand(menu, QString::fromUtf8(title ? title : ""), QString::fromUtf8(shortcut ? shortcut : ""), callback, callbackData);
}

void hostMessageBox(void *user, int warning, const char *title, const char *text)
{
	auto *window = static_cast<PreviewWindow *>(user);
	// Non-modal on purpose: plugin commands must return to the event loop.
	auto *box = new QMessageBox(warning ? QMessageBox::Warning : QMessageBox::Information,
		QString::fromUtf8(title ? title : ""), QString::fromUtf8(text ? text : ""), QMessageBox::Ok, window);
	box->setAttribute(Qt::WA_DeleteOnClose);
	box->setObjectName(QStringLiteral("pluginMessage"));
	box->show();
}

void hostStatusMessage(void *user, const char *text)
{
	auto *window = static_cast<PreviewWindow *>(user);
	window->statusBar()->showMessage(QString::fromUtf8(text ? text : ""), 10000);
}

intptr_t hostDocumentText(void *user, char *buffer, intptr_t capacity)
{
	return static_cast<PreviewWindow *>(user)->pluginDocumentText(buffer, capacity);
}

void hostReplaceDocument(void *user, const char *text, intptr_t length)
{
	static_cast<PreviewWindow *>(user)->pluginReplaceDocument(text, length);
}

} // namespace

void PreviewWindow::addPluginCommand(QMenu *menu, const QString &title, const QString &shortcut,
	void (*callback)(void *), void *callbackData)
{
	auto *action = menu->addAction(title);
	PluginCommandInfo info;
	info.moduleName = _loadingPluginModule;
	info.internalID = _loadingPluginCommandIndex++;
	info.title = title;
	info.defaultShortcut = shortcut;
	info.action = action;
	const QString overrideKey = info.moduleName.toLower() + u'\n' + QString::number(info.internalID);
	if (_pluginXmlOverrides.contains(overrideKey))
	{
		const QKeySequence sequence = _pluginXmlOverrides.value(overrideKey).sequence();
		action->setShortcuts(sequence.isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{sequence});
	}
	else if (!shortcut.isEmpty())
		action->setShortcut(QKeySequence(shortcut));
	QObject::connect(action, &QAction::triggered, action, [callback, callbackData]() { callback(callbackData); });
	_pluginCommands.append(info);
}

intptr_t PreviewWindow::pluginScintilla(unsigned int message, uintptr_t wParam, intptr_t lParam)
{
	if (auto *page = currentDocument())
		return page->send(message, wParam, lParam);
	return 0;
}

intptr_t PreviewWindow::pluginDocumentText(char *buffer, intptr_t capacity)
{
	auto *page = currentDocument();
	if (!page)
		return 0;
	const intptr_t length = page->send(SCI_GETLENGTH, 0, 0);
	if (!buffer || capacity < length + 1)
		return length + 1;
	page->send(SCI_GETTEXT, length + 1, reinterpret_cast<intptr_t>(buffer));
	return length + 1;
}

void PreviewWindow::pluginReplaceDocument(const char *text, intptr_t length)
{
	auto *page = currentDocument();
	if (!page || !text || length < 0)
		return;
	const intptr_t size = page->send(SCI_GETLENGTH, 0, 0);
	// Unlike upstream SCI_SETTEXT this stays one undoable action, so every plugin edit
	// can be reverted with a single Undo - matching the Notepad++ experience.
	page->send(SCI_SETTARGETRANGE, 0, size);
	page->send(SCI_REPLACETARGET, length, reinterpret_cast<intptr_t>(text));
	page->send(SCI_SETCURRENTPOS, 0, 0);
	page->send(SCI_SETANCHOR, 0, 0);
}

QString PreviewWindow::userPluginsDirectory() const
{
	return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/kuspad-plus-plus/plugins");
}

void PreviewWindow::openPluginsFolder()
{
	const QString directory = userPluginsDirectory();
	const auto failed = [this, directory] {
		showFileError(NppUiLanguage::commandCaption(IDM_SETTING_OPENPLUGINSDIR), NppUiLanguage::port("file.folder-open-failed"), directory);
	};
	if (directory.isEmpty() || !QDir().mkpath(directory))
	{
		failed();
		return;
	}
	NppDesktopFolders::openFolder(directory, this, failed);
}

namespace {

QString systemError(int error)
{
	return QString::fromLocal8Bit(std::strerror(error));
}

struct PluginCandidate
{
	QString path, fileName, base;
	int fd = -1;
	int snapshotFd = -1;
	uint64_t size = 0, device = 0, inode = 0;
	mode_t mode = 0;
	QByteArray digest;

	PluginCandidate() = default;
	~PluginCandidate()
	{
		if (fd >= 0)
			::close(fd);
		if (snapshotFd >= 0)
			::close(snapshotFd);
	}
	PluginCandidate(const PluginCandidate &) = delete;
	PluginCandidate &operator=(const PluginCandidate &) = delete;
	PluginCandidate(PluginCandidate &&other) noexcept
	{
		*this = std::move(other);
	}
	PluginCandidate &operator=(PluginCandidate &&other) noexcept
	{
		if (this == &other)
			return *this;
		if (fd >= 0)
			::close(fd);
		if (snapshotFd >= 0)
			::close(snapshotFd);
		path = std::move(other.path);
		fileName = std::move(other.fileName);
		base = std::move(other.base);
		fd = other.fd;
		snapshotFd = other.snapshotFd;
		size = other.size;
		device = other.device;
		inode = other.inode;
		mode = other.mode;
		digest = std::move(other.digest);
		other.fd = -1;
		other.snapshotFd = -1;
		return *this;
	}
};

bool acceptablePluginBaseName(const QString &base)
{
	if (base.isEmpty() || base.startsWith(u'.') || base.trimmed().isEmpty())
		return false;
	if (base.compare(QStringLiteral("Config"), Qt::CaseInsensitive) == 0
		|| base.compare(QStringLiteral("disabled"), Qt::CaseInsensitive) == 0)
		return false;
	for (const QChar ch : base)
		if (ch.unicode() < 32 || ch.unicode() == 127)
			return false;
	return true;
}

QString streamPluginBytes(int input, uint64_t size, int output, QByteArray *digest)
{
	if (size > static_cast<uint64_t>(std::numeric_limits<off_t>::max()))
		return QStringLiteral("file is too large");
	QCryptographicHash hash(QCryptographicHash::Sha256);
	char buffer[65536];
	uint64_t offset = 0;
	while (offset < size)
	{
		const size_t wanted = static_cast<size_t>(std::min<uint64_t>(sizeof buffer, size - offset));
		const ssize_t amount = ::pread(input, buffer, wanted, static_cast<off_t>(offset));
		if (amount == 0)
			return QStringLiteral("unexpected end of file");
		if (amount < 0)
			return systemError(errno);
		hash.addData(QByteArrayView(buffer, static_cast<qsizetype>(amount)));
		if (output >= 0)
		{
			for (ssize_t written = 0; written < amount;)
			{
				const ssize_t step = ::write(output, buffer + written, static_cast<size_t>(amount - written));
				if (step <= 0)
					return systemError(step == 0 ? EIO : errno);
				written += step;
			}
		}
		offset += static_cast<uint64_t>(amount);
	}
	if (digest)
		*digest = hash.result();
	return {};
}

bool elfRange(size_t size, uint64_t offset, uint64_t length)
{
	return offset <= static_cast<uint64_t>(size) && length <= static_cast<uint64_t>(size) - offset;
}

template <typename T>
bool elfValue(const unsigned char *data, size_t size, uint64_t offset, T &value)
{
	if (!elfRange(size, offset, sizeof(T)))
		return false;
	std::memcpy(&value, data + offset, sizeof(T));
	return true;
}

bool elf64ExportsPluginEntry(const unsigned char *data, size_t size)
{
	Elf64_Ehdr header {};
	if (!elfValue(data, size, 0, header)
		|| std::memcmp(header.e_ident, "\x7f" "ELF", 4) != 0
		|| header.e_ident[EI_CLASS] != ELFCLASS64
		|| header.e_ident[EI_DATA] != ELFDATA2LSB
		|| header.e_ident[EI_VERSION] != EV_CURRENT
		|| header.e_type != ET_DYN
		|| header.e_machine != EM_X86_64
		|| header.e_version != EV_CURRENT
		|| header.e_shoff == 0
		|| header.e_shentsize < sizeof(Elf64_Shdr)
		|| header.e_shnum == 0
		|| !elfRange(size, header.e_shoff, 0))
		return false;
	const uint64_t sectionCapacity = (static_cast<uint64_t>(size) - header.e_shoff) / header.e_shentsize;
	if (header.e_shnum > sectionCapacity)
		return false;

	for (unsigned index = 0; index < header.e_shnum; ++index)
	{
		const uint64_t sectionPosition = header.e_shoff + static_cast<uint64_t>(index) * header.e_shentsize;
		Elf64_Shdr symbols {};
		if (!elfValue(data, size, sectionPosition, symbols) || symbols.sh_type != SHT_DYNSYM)
			continue;
		if (symbols.sh_entsize < sizeof(Elf64_Sym) || symbols.sh_size % symbols.sh_entsize != 0
			|| !elfRange(size, symbols.sh_offset, symbols.sh_size) || symbols.sh_link >= header.e_shnum)
			return false;
		const uint64_t stringsPosition = header.e_shoff + static_cast<uint64_t>(symbols.sh_link) * header.e_shentsize;
		Elf64_Shdr strings {};
		if (!elfValue(data, size, stringsPosition, strings)
			|| !elfRange(size, strings.sh_offset, strings.sh_size))
			return false;
		const uint64_t count = symbols.sh_size / symbols.sh_entsize;
		for (uint64_t item = 0; item < count; ++item)
		{
			Elf64_Sym symbol {};
			if (!elfValue(data, size, symbols.sh_offset + item * symbols.sh_entsize, symbol))
				return false;
			const unsigned binding = ELF64_ST_BIND(symbol.st_info);
			const unsigned type = ELF64_ST_TYPE(symbol.st_info);
			if (symbol.st_shndx == SHN_UNDEF || (binding != STB_GLOBAL && binding != STB_WEAK)
				|| (type != STT_FUNC && type != STT_NOTYPE))
				continue;
			if (symbol.st_name >= strings.sh_size)
				return false;
			const char *name = reinterpret_cast<const char *>(data + strings.sh_offset + symbol.st_name);
			const size_t remaining = static_cast<size_t>(strings.sh_size - symbol.st_name);
			const void *end = std::memchr(name, 0, remaining);
			if (!end)
				return false;
			static const char expected[] = "nppPluginEntry";
			const size_t length = static_cast<const char *>(end) - name;
			if (length == sizeof(expected) - 1 && std::memcmp(name, expected, length) == 0)
				return true;
		}
	}
	return false;
}

// Import-time compatibility is established by inspection only. In particular this
// never dlopens the candidate: even a valid shared object may run constructors in
// dlopen, and the user has only chosen it in a file dialog at this point.
bool compatibleNativePlugin(const QString &path, PluginCandidate &candidate)
{
	const QFileInfo info(path);
	candidate.path = path;
	candidate.fileName = info.fileName();
	candidate.base = info.completeBaseName();
	if (!acceptablePluginBaseName(candidate.base) || info.suffix() != QStringLiteral("so"))
		return false;
	const int input = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC);
	if (input < 0)
		return false;
	candidate.fd = input;

	struct stat sourceStat {};
	if (::fstat(input, &sourceStat) != 0 || !S_ISREG(sourceStat.st_mode) || sourceStat.st_size <= 0)
		return false;
	const uint64_t size = static_cast<uint64_t>(sourceStat.st_size);
	if (size > static_cast<uint64_t>(std::numeric_limits<size_t>::max()))
		return false;
	candidate.snapshotFd = ::memfd_create("kuspad-plugin-import", MFD_CLOEXEC);
	if (candidate.snapshotFd < 0)
		return false;
	if (!streamPluginBytes(input, size, candidate.snapshotFd, &candidate.digest).isEmpty())
		return false;
	void *mapping = ::mmap(nullptr, static_cast<size_t>(size), PROT_READ, MAP_PRIVATE, candidate.snapshotFd, 0);
	if (mapping == MAP_FAILED)
		return false;
	const bool exportsEntry = elf64ExportsPluginEntry(static_cast<const unsigned char *>(mapping), static_cast<size_t>(size));
	::munmap(mapping, static_cast<size_t>(size));
	if (!exportsEntry)
		return false;
	candidate.size = size;
	candidate.device = static_cast<uint64_t>(sourceStat.st_dev);
	candidate.inode = static_cast<uint64_t>(sourceStat.st_ino);
	candidate.mode = sourceStat.st_mode & 0777;
	return true;
}

QString pluginSnapshotError(const PluginCandidate &candidate)
{
	const auto changed = [] { return NppUiLanguage::port("plugin.import-changed-detail"); };
	struct stat openStat {}, pathStat {};
	if (::fstat(candidate.fd, &openStat) != 0
		|| ::stat(QFile::encodeName(candidate.path).constData(), &pathStat) != 0
		|| !S_ISREG(openStat.st_mode) || !S_ISREG(pathStat.st_mode)
		|| static_cast<uint64_t>(openStat.st_dev) != candidate.device
		|| static_cast<uint64_t>(openStat.st_ino) != candidate.inode
		|| static_cast<uint64_t>(pathStat.st_dev) != candidate.device
		|| static_cast<uint64_t>(pathStat.st_ino) != candidate.inode
		|| static_cast<uint64_t>(openStat.st_size) != candidate.size
		|| static_cast<uint64_t>(pathStat.st_size) != candidate.size)
		return changed();
	QByteArray digest;
	const QString error = streamPluginBytes(candidate.fd, candidate.size, -1, &digest);
	if (!error.isEmpty())
		return error;
	return digest == candidate.digest ? QString() : changed();
}

int openChildDirectoryNoFollow(int parent, const QString &name, QString *error)
{
	const QByteArray native = QFile::encodeName(name);
	int directory = ::openat(parent, native.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (directory < 0 && errno == ENOENT)
	{
		if (::mkdirat(parent, native.constData(), 0700) != 0 && errno != EEXIST)
		{
			if (error)
				*error = systemError(errno);
			return -1;
		}
		directory = ::openat(parent, native.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	}
	if (directory < 0 && error)
		*error = systemError(errno);
	return directory;
}

int openUserPluginsRoot(const QString &rootPath, QString *error)
{
	const QString root = QDir::cleanPath(rootPath);
	const QString profile = QFileInfo(root).path();
	const QString parentPath = QFileInfo(profile).path();
	const QString profileName = QFileInfo(profile).fileName();
	const QString rootName = QFileInfo(root).fileName();
	if (rootPath.isEmpty() || profileName.isEmpty() || rootName.isEmpty()
		|| profileName == QStringLiteral(".") || profileName == QStringLiteral("..")
		|| rootName == QStringLiteral(".") || rootName == QStringLiteral(".."))
	{
		if (error)
			*error = QStringLiteral("invalid plugin root");
		return -1;
	}

	int parent = ::open(QFile::encodeName(parentPath).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (parent < 0 && errno == ENOENT && QDir().mkpath(parentPath))
		parent = ::open(QFile::encodeName(parentPath).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (parent < 0)
	{
		if (error)
			*error = systemError(errno);
		return -1;
	}
	QScopeGuard closeParent([&] { ::close(parent); });
	const int profileFd = openChildDirectoryNoFollow(parent, profileName, error);
	if (profileFd < 0)
		return -1;
	QScopeGuard closeProfile([&] { ::close(profileFd); });
	return openChildDirectoryNoFollow(profileFd, rootName, error);
}

// Publish only bytes whose identity and digest still match the confirmed snapshot.
// The staging file and the final no-overwrite linkat are both made through the
// already opened destination directory, so replacing a directory by a symlink
// cannot redirect publication outside the user plugin root.
QString copyPluginModuleNoOverwrite(PluginCandidate &candidate, int rootFd)
{
	QString error = pluginSnapshotError(candidate);
	if (!error.isEmpty())
		return error;

	const QByteArray baseNative = QFile::encodeName(candidate.base);
	int directory = ::openat(rootFd, baseNative.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (directory < 0 && errno == ENOENT)
	{
		if (::mkdirat(rootFd, baseNative.constData(), 0700) != 0 && errno != EEXIST)
			return systemError(errno);
		directory = ::openat(rootFd, baseNative.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	}
	if (directory < 0)
		return systemError(errno);
	QScopeGuard closeDirectory([&] { ::close(directory); });

	static unsigned sequence = 0;
	QByteArray stageNative;
	int output = -1;
	for (unsigned attempt = 0; attempt < 100 && output < 0; ++attempt)
	{
		const QString name = QStringLiteral(".plugin-import-%1-%2").arg(static_cast<qlonglong>(::getpid())).arg(++sequence);
		stageNative = QFile::encodeName(name);
		output = ::openat(directory, stageNative.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
		if (output < 0 && errno != EEXIST)
			return systemError(errno);
	}
	if (output < 0)
		return systemError(EEXIST);
	QScopeGuard closeOutput([&] { ::close(output); });
	QScopeGuard removeStage([&] { ::unlinkat(directory, stageNative.constData(), 0); });

	QByteArray copiedDigest;
	error = streamPluginBytes(candidate.snapshotFd, candidate.size, output, &copiedDigest);
	if (!error.isEmpty())
		return error;
	if (copiedDigest != candidate.digest)
		return NppUiLanguage::port("plugin.import-changed-detail");
	if (::fchmod(output, candidate.mode | S_IRUSR | S_IWUSR) != 0)
		return systemError(errno);
	if (::fsync(output) != 0)
		return systemError(errno);
	const QByteArray targetNative = QFile::encodeName(candidate.fileName);
	if (::linkat(directory, stageNative.constData(), directory, targetNative.constData(), 0) != 0)
		return systemError(errno);
	return {};
}

} // namespace

void PreviewWindow::importPlugins()
{
	QFileDialog picker(this, NppUiLanguage::commandCaption(IDM_SETTING_IMPORTPLUGIN));
	picker.setObjectName(QStringLiteral("pluginImportDialog"));
	picker.setFileMode(QFileDialog::ExistingFiles);
	picker.setNameFilters({NppUiLanguage::port("plugin.import-filter"), QCoreApplication::translate("QFileDialog", "All Files (*)")});
	if (picker.exec() != QDialog::Accepted)
		return;

	QStringList paths;
	QSet<QString> seen;
	for (const QString &selected : picker.selectedFiles())
	{
		const QString path = QFileInfo(selected).absoluteFilePath();
		if (!seen.contains(path))
		{
			seen.insert(path);
			paths.append(path);
		}
	}
	if (paths.isEmpty())
		return;

	QStringList incompatible;
	std::vector<PluginCandidate> candidates;
	for (const QString &path : paths)
	{
		PluginCandidate candidate;
		if (compatibleNativePlugin(path, candidate))
			candidates.push_back(std::move(candidate));
		else
			incompatible.append(path);
	}
	if (!incompatible.isEmpty())
	{
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::port("plugin.import-incompatible-title"),
			NppUiLanguage::port("plugin.import-incompatible-message").arg(incompatible.join(u'\n')), QMessageBox::Ok, this);
		box.setObjectName(QStringLiteral("pluginImportError"));
		box.exec();
		return;
	}

	QMessageBox confirm(QMessageBox::Warning, NppUiLanguage::port("plugin.import-confirm-title"),
		NppUiLanguage::port("plugin.import-confirm-message").arg(paths.join(u'\n')), QMessageBox::NoButton, this);
	confirm.setObjectName(QStringLiteral("pluginImportConfirm"));
	auto *importButton = confirm.addButton(NppUiLanguage::port("plugin.import-yes"), QMessageBox::AcceptRole);
	auto *cancelButton = confirm.addButton(NppUiLanguage::port("plugin.import-cancel"), QMessageBox::RejectRole);
	confirm.setEscapeButton(cancelButton);
	confirm.exec();
	if (confirm.clickedButton() != importButton)
		return;

	const QString root = userPluginsDirectory();
	QStringList copied, problems;
	QString rootError;
	const int rootFd = openUserPluginsRoot(root, &rootError);
	if (rootFd < 0)
	{
		problems.append(root + QStringLiteral(" — ") + NppUiLanguage::port("plugin.import-root-error-detail").arg(rootError));
	}
	else
	{
		QScopeGuard closeRoot([&] { ::close(rootFd); });
		for (PluginCandidate &candidate : candidates)
		{
			const QString target = root + QLatin1Char('/') + candidate.base + QLatin1Char('/') + candidate.fileName;
			const QString error = copyPluginModuleNoOverwrite(candidate, rootFd);
			if (!error.isEmpty())
				problems.append(target + QStringLiteral(" — ") + error);
			else
				copied.append(target);
		}
	}

	if (!problems.isEmpty())
	{
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::port("plugin.import-copy-title"),
			NppUiLanguage::port("plugin.import-copy-message").arg(problems.join(u'\n')), QMessageBox::Ok, this);
		box.setObjectName(QStringLiteral("pluginImportError"));
		box.exec();
	}
	if (!copied.isEmpty())
	{
		QMessageBox box(QMessageBox::Information, NppUiLanguage::message("NeedToRestartToLoadPlugins", "title"),
			NppUiLanguage::message("NeedToRestartToLoadPlugins", "message"), QMessageBox::Ok, this);
		box.setObjectName(QStringLiteral("pluginImportRestart"));
		box.exec();
	}
}

void PreviewWindow::loadPlugins()
{
	pluginWindow = this;
	QMenu *root = _menus.pluginsMenu();
	if (!root)
		return;
	root->addSeparator();
	// The interface table must outlive this function: plugins keep the pointer.
	static NppPluginHostV1 host{hostScintilla, hostAddCommand, hostMessageBox, hostStatusMessage, hostDocumentText, hostReplaceDocument};
	// Plugins are loaded from two roots, like Notepad++ ships some plugins next to the
	// executable and installs others per user: the user config plugins directory plus
	// the plugins directory beside the binary (the preview build drops modules there).
	QStringList roots{userPluginsDirectory(),
		QCoreApplication::applicationDirPath() + QStringLiteral("/plugins")};
	QSet<QString> loaded;
	QSet<QString> loadedInodes;
	for (const QString &base : roots)
	for (const QFileInfo &entry : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
		if (entry.fileName().compare(QStringLiteral("Config"), Qt::CaseInsensitive) == 0
			|| entry.fileName().compare(QStringLiteral("disabled"), Qt::CaseInsensitive) == 0)
			continue;
		if (loaded.contains(entry.fileName()))
			continue;
		const QString module = entry.absoluteFilePath() + QLatin1Char('/') + entry.fileName() + QStringLiteral(".so");
		if (!QFile::exists(module))
			continue;
		struct stat moduleStat {};
		QString inodeKey;
		if (::stat(QFile::encodeName(module).constData(), &moduleStat) == 0)
		{
			inodeKey = QString::number(static_cast<qulonglong>(moduleStat.st_dev)) + u':' + QString::number(static_cast<qulonglong>(moduleStat.st_ino));
			if (loadedInodes.contains(inodeKey))
				continue;
		}
		void *handle = dlopen(module.toUtf8().constData(), RTLD_NOW | RTLD_LOCAL);
		if (!handle) {
			statusBar()->showMessage(QStringLiteral("Plugin %1: %2").arg(entry.fileName(), QString::fromUtf8(dlerror())), 10000);
			continue;
		}
		auto entryPoint = reinterpret_cast<NppPluginEntry>(dlsym(handle, "nppPluginEntry"));
		_loadingPluginModule = entry.fileName();
		_loadingPluginCommandIndex = 0;
		const int entryResult = entryPoint ? entryPoint(&host, this) : -1;
		_loadingPluginModule.clear();
		_loadingPluginCommandIndex = 0;
		if (!entryPoint || entryResult != 0) {
			dlclose(handle);
			continue;
		}
		_pluginModules.append({module, handle});
		loaded.insert(entry.fileName());
		if (!inodeKey.isEmpty())
			loadedInodes.insert(inodeKey);
	}
}

void PreviewWindow::finishStartup()
{
	loadPlugins();
	loadEditorContextMenu();
	// Macros are startup data of the original (Parameters.cpp loads them with
	// the profile): the menu entries and their shortcuts must work without
	// touching the Run menu first.
	if (!_shortcutsLoadAttempted)
		loadUserCommands();
	if (_preferences.value(rememberSession, true).toBool() && NppNewDocument::settings(_preferences).addOnStartup)
		addDocument(Source::Untitled);
}

void PreviewWindow::resetScintillaCommands()
{
	_scintillaCommands.clear();
	for (const auto &def : NppShortcutMapper::defaultScintillaCommands())
	{
		ScintillaCommandState command;
		command.scintillaId = def.scintillaId;
		command.menuCmdId = def.menuCmdId;
		command.name = def.name;
		command.defaultKeys = def.defaultKeys;
		command.keys = def.defaultKeys;
		_scintillaCommands.append(command);
	}
}

void PreviewWindow::applyScintillaKeys(DocumentPage *page)
{
	if (!page)
		return;
	if (_scintillaCommands.isEmpty())
		resetScintillaCommands();
	page->send(SCI_CLEARALLCMDKEYS, 0, 0);
	// Notepad++ assigns in reverse order so the row closest to the top of the
	// mapper wins when several rows share the same physical key.
	assignedScintillaKeyDefs.clear();
	for (int i = int(_scintillaCommands.size()) - 1; i >= 0; --i)
	{
		const auto &command = _scintillaCommands[i];
		for (const auto &key : command.keys)
			if (key.key)
			{
				const int definition = NppShortcutMapper::scintillaKeyDefinition(key);
				assignedScintillaKeyDefs.insert(definition);
				page->send(SCI_ASSIGNCMDKEY, definition, command.scintillaId);
			}
	}
}

void PreviewWindow::applyAllScintillaKeys()
{
	if (_scintillaCommands.isEmpty())
		resetScintillaCommands();
	for (auto *page : allPages())
		applyScintillaKeys(page);
	for (const auto &command : std::as_const(_scintillaCommands))
	{
		if (!command.menuCmdId || !_menus.command(command.menuCmdId)
			|| _internalXmlOverrideIds.contains(command.menuCmdId))
			continue;
		if (NppShortcutMapper::sameShortcutSet(command.keys, command.defaultKeys))
		{
			_menus.clearShortcutOverride(command.menuCmdId);
			continue;
		}
		QList<QKeySequence> sequences;
		for (const auto &key : command.keys)
			if (const QKeySequence sequence = key.sequence(); !sequence.isEmpty())
				sequences.append(sequence);
		_menus.setShortcutOverride(command.menuCmdId, sequences);
	}
}

void PreviewWindow::preparePage(DocumentPage &page)
{
	styleEditor(page);
	applyScintillaKeys(&page);
	page.volatileFindNext = _menus.command(IDM_SEARCH_VOLATILE_FINDNEXT);
	page.fillContextMenu = [this](DocumentPage *editor, QMenu *menu) { fillEditorContextMenu(editor, menu); };
	page.setMultiEditing(_preferences.value(multiSelectionKey, true).toBool(), _preferences.value(columnToMultiEditKey, true).toBool());
	page.blockInputC0 = _preferences.value(ViewOptions::npcNoInputC0Key, true).toBool();
	page.send(SCI_SETADDITIONALSELECTIONTYPING, true);
	page.send(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
	page.send(SCI_SETMOUSESELECTIONRECTANGULARSWITCH, true);
	page.send(SCI_SETUNDOSELECTIONHISTORY, SC_UNDO_SELECTION_HISTORY_ENABLED | SC_UNDO_SELECTION_HISTORY_SCROLL);
	NppIndentation::apply(page, page.doc->language, _preferences);
	page.applyIndentation = [this, &page] { NppIndentation::apply(page, page.doc->language, _preferences); };
	page.applyWordChars = [this, &page] { NppDelimiter::applyWordChars(page, _preferences); };
	page.applyLexerExtras = [this, &page] {
		if (page.doc->language == IDM_LANG_SQL)
			page.sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("sql.backslash.escapes"),
				NppLanguageMenu::sqlBackslashEscape(_preferences) ? "1" : "0");
	};
	page.applyWordChars();
	// SC_DOCUMENTOPTION_STYLES_NONE of the original is fixed at document
	// creation together with the large flag: later preference changes do not
	// restyle an already open large file — reopening is required, exactly as
	// the restriction tip of the original says.
	page.stylingSuppressed = [&page] {
		return page.doc->largeFile;
	};
	page.completionSuppressed = [this, &page] {
		return page.doc->largeFile && !NppPerformance::allowed(_preferences, true, NppPerformance::allowAutoCompletionKey);
	};
	page.delimiterInput = [this, &page](qint64 at) {
		NppDelimiter::selectInsideDelimiters(page, at, NppDelimiter::leftmost(_preferences), NppDelimiter::rightmost(_preferences),
			_preferences.value(QLatin1String(NppDelimiter::severalLinesKey), false).toBool());
	};
	page.linkInput = [this, &page](qint64 at) {
		NppClickableLink::activateAt(page, at);
	};
	page.autoIndentInput = [this, &page](int ch) {
		// No macro recording or playing back, like the original guard: the
		// recorded indentation steps must not be duplicated by live triggers.
		if (_recordingMacro || _playingBackMacro)
			return;
		NppIndentation::maintainIndentation(page, NppIndentation::indentClass(page.doc->language), NppIndentation::autoIndent(_preferences), static_cast<wchar_t>(ch));
		// insertMatchedChars of the original runs after maintainIndentation and
		// before the completion update; multi-selection/column mode suppresses
		// it exactly like the upstream isColumnMode gate.
		const auto pairs = NppAutoInsert::Config::load(_preferences);
		if (pairs.hasAny() && page.send(SCI_GETSELECTIONS) <= 1)
			NppAutoInsert::insertMatchedChars(static_cast<ScintillaEditBase &>(page), page.autoInsertTracker, ch, pairs,
				page.doc->language == IDM_LANG_HTML, page.doc->language == IDM_LANG_XML);
	};
	NppBookmarks::install(page, qobject_cast<QMenu *>(_menus.command(IDM_SEARCH_TOGGLE_BOOKMARK)->parent()));
	NppHiddenLines::install(page);
	NppMark::configure(page);
	NppMarkStyles::configure(page);
	NppSmartHighlight::configure(page);
	NppTagMatch::configure(page);
	NppFolding::install(page);
	NppIncrementalFind::configureIndicator(page);
	// The Editing 1 page state: caret, blink rate, current line indicator,
	// wrap indent mode, smooth font, virtual space, scrolling and drag&drop.
	// Reapplied after the initial language set in addDocument, because the
	// theme pass there rewrites the caret-line element colour.
	NppEditing::applyToPage(page, _preferences);
	// SCN_PAINTED of NppNotification.cpp: the dynamic line number margin width
	// tracks the visible lines as the view scrolls, zooms or grows.
	connect(&page, &ScintillaEditBase::notify, &page, [this, &page](Scintilla::NotificationData *pscn) {
		if (int(pscn->nmhdr.code) == SCN_PAINTED)
			NppMargins::updateLineNumberWidth(page, _preferences, page.lineWidthFeedback);
	});
	// Margin clicks can fold without touching anything in the width snapshot.
	connect(&page, &ScintillaEditBase::marginClicked, &page, [&page](Scintilla::Position, Scintilla::KeyMod, int) {
		page.lineWidthFeedback = NppMargins::LineWidthFeedback{};
	});
	page.keepSelectionOnRightClick = [this] { return NppEditing::rightClickKeepsSelection(_preferences); };
	page.editShortcutFallback = [this](QKeyEvent *key) {
		if (key->modifiers() & ~(Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier))
			return false;
		const QKeySequence pressed(static_cast<int>(key->modifiers() & ~Qt::KeypadModifier) + key->key());
		for (int id : {IDM_EDIT_CUT, IDM_EDIT_COPY})
		{
			auto *item = _menus.command(id);
			if (!item || item->isEnabled())
				continue;
			for (const auto &sequence : item->shortcuts())
				if (!sequence.isEmpty() && sequence == pressed)
				{
					// QAction::trigger() is a no-op on a disabled action, so the
					// command body runs directly — same code path as the menu.
					performEditCommand(id == IDM_EDIT_CUT ? SCI_CUT : SCI_COPY);
					return true;
				}
		}
		return false;
	};
}

DocumentPage *PreviewWindow::clonePage(DocumentPage *source, DocumentTabs *target)
{
	if (auto *existing = peerIn(source, target))
	{
		activatePage(existing);
		return existing;
	}
	auto location = sessionFileInfo(source);
	auto *placeholder = singleEmptyDraft(target);
	auto clone = std::make_unique<DocumentPage>(target, source->doc);
	preparePage(*clone);
	clone->send(SCI_SETDOCPOINTER, 0, source->send(SCI_GETDOCPOINTER));
	// Text direction belongs to the shared document, like Buffer::isRTL of the
	// original — a clone in the other view inherits it.
	if (NppTextDirection::isRTL(*source))
		NppTextDirection::apply(*clone, true);
	clone->setLanguage(source->doc->language, true, true);
	auto *page = attachPage(std::move(clone), target);
	if (placeholder)
		removePage(placeholder);
	if (page->doc->unavailable)
		page->deferredView = location;
	else
		SessionView::restore(*page, location, false);
	target->setPinned(page, location.tabPinned);
	setTabColour(page, location.tabColourId);
	return page;
}

bool PreviewWindow::addDocument(Source source, const QString &path, DocumentPage *replaced, const SessionStore::Entry *entry, int requested, bool unavailable)
{
	auto page = std::make_unique<DocumentPage>(_tabs);
	page->doc->source = source;
	page->doc->path = path;
	if (source == Source::Untitled)
		page->doc->number = entry && entry->number > 0 ? entry->number : freeNumber(replaced);
	preparePage(*page);

	const auto defaults = NppNewDocument::settings(_preferences);
	const auto filename = source == Source::File ? QFile::encodeName(path) : QByteArray("");
	const auto *input = source == Source::Example ? nullptr : filename.constData();
	const bool recovered = entry && entry->dirty && entry->contents.has_value();
	const auto disk = NppFileStatus::inspect(path);
	page->doc->unavailable = unavailable && !recovered && disk.state != NppFileStatus::State::Present;

	// Buffer::isLargeFile of the original: the on-disk byte size against the
	// configured threshold, fixed at buffer creation. Reloading reuses the
	// document, so the flag intentionally survives later size changes.
	if (source == Source::File && disk.state == NppFileStatus::State::Present)
		page->doc->largeFile = NppPerformance::isLargeFile(_preferences, QFileInfo(path).size());
	// FileManager::loadFileData of the original: an x64 build warns before
	// reading a file whose load would cross INT_MAX (fileSize plus the in-place
	// growth headroom of min(1MiB, fileSize/6)), unless the user suppressed it.
	if (source == Source::File && !recovered && !page->doc->unavailable
		&& NppPerformance::needs2GBWarning(QFileInfo(path).size())
		&& !NppPerformance::suppress2GBWarning(_preferences))
	{
		QMessageBox ask(QMessageBox::Warning,
			NppUiLanguage::message("WantToOpenHugeFile", "title"),
			NppUiLanguage::message("WantToOpenHugeFile", "message"),
			QMessageBox::Yes | QMessageBox::No, this);
		ask.setObjectName(QStringLiteral("hugeFileWarning"));
		ask.setEscapeButton(QMessageBox::No);
		ask.setDefaultButton(QMessageBox::No);
		if (ask.exec() != QMessageBox::Yes)
			return false;
	}
	if (recovered)
	{
		page->doc->diskStamp = entry->diskStamp;
		page->doc->acknowledgedChange = entry->acknowledgedChange;
	}
	if (entry)
		requested = entry->diskEncoding;
	else if (source == Source::Untitled)
		requested = defaults.encoding;
	const char *error;
	if (recovered)
		error = _restore(page.get(), entry->contents->constData(), entry->contents->size(), static_cast<Encoding>(entry->currentEncoding),
			entry->eolMode, source == Source::File ? filename.constData() : nullptr,
			reinterpret_cast<const unsigned char *>(entry->spellings.constData()), entry->spellings.size(), &page->doc->info);
	else if (page->doc->unavailable)
	{
		const int encoding = entry ? entry->savedEncoding : std::max(requested, 0);
		error = _restore(page.get(), "", 0, static_cast<Encoding>(encoding), entry ? entry->eolMode : defaults.eolMode,
			source == Source::File ? filename.constData() : nullptr, nullptr, 0, &page->doc->info);
		page->doc->diskEncoding = requested;
		if (entry)
			page->doc->diskStamp = entry->diskStamp;
	}
	else
		error = _load(page.get(), input, readOptions(requested, defaults, _preferences.value(detectEncodingKey, true).toBool()), &page->doc->info);
	if (error)
	{
		showFileError(NppUiLanguage::message("OpenFileNoFolderError", "title"), NppUiLanguage::port(error), path);
		return false;
	}

	if (!recovered && !page->doc->unavailable && source == Source::File)
	{
		page->doc->rememberDecoder(requested);
		page->doc->recordDiskRevision(disk);
	}
	page->doc->ansiMode = source == Source::Untitled && !entry ? defaults.ansiMode : page->doc->info.detectedAnsi;
	const int language = source == Source::Untitled ? (entry ? entry->language : defaults.language)
		: source == Source::Example ? IDM_LANG_RUST : page->detectLanguage(path);
	if (!page->setLanguage(language))
		page->setLanguage(IDM_LANG_TEXT);
	NppEditing::applyToPage(*page, _preferences);
	// Buffer::Buffer of the original: word wrap starts enabled for a fresh
	// document when the preference says so — unless the large-file restriction
	// deactivates it. Session entries override through applySessionFile.
	if (!entry && NppEditing::wrapByDefault(_preferences)
		&& !(page->doc->largeFile && _preferences.value(NppPerformance::deactivateWordWrapKey, true).toBool()))
		page->send(SCI_SETWRAPMODE, SC_WRAP_WORD);
	page->doc->savedEncoding = recovered ? static_cast<Encoding>(entry->savedEncoding) : page->doc->info.encoding;
	if (entry)
	{
		page->doc->sessionId = entry->id;
		page->doc->tabRenamed = entry->tabRenamed;
		if (entry->contentNamed || entry->tabRenamed)
			page->doc->contentTitle = entry->filename;
		if (entry->ansiMode)
			page->doc->ansiMode = static_cast<int>(page->doc->info.encoding) == NppEncodings::systemAnsi();
		if (recovered)
		{
			page->doc->info.nonRoundtripEncoding = entry->nonRoundtripEncoding;
			page->doc->diskEncoding = requested;
			page->send(SCI_SETEOLMODE, entry->eolMode);
			// Snapshots written before the textDirty fix recorded this state as
			// dirty=yes/textDirty=no; the remaining dirty candidates are excluded
			// by equal encodings and an empty acknowledgement, so the combination
			// can only come from a Clear Change History revision and is recovered
			// as text-dirty exactly like an explicit entry->textDirty.
			const bool legacyClearedHistory = entry->dirty && !entry->textDirty
				&& entry->currentEncoding == entry->savedEncoding && entry->acknowledgedChange.isEmpty();
			if (entry->textDirty || legacyClearedHistory)
				page->send(SCI_SETUNDOSAVEPOINT, static_cast<uintptr_t>(-1));
		}
		// NppIO.cpp:2566-2606 of the original pins the session language of
		// EVERY restored file — auto-detection belongs to new files only, a
		// restored entry never re-detects: the numeric type of an own snapshot
		// is unambiguous evidence, so an auto-detected document keeps its
		// recorded type even when the extension bindings changed while the
		// editor was closed (a plain-text document must not turn into a user
		// language that only later received its extension, and an
		// auto-detected user language gone from the collection must not turn
		// into the foreign binding now carrying that extension). The numeric
		// typing of an own snapshot is always present for file entries; the
		// untyped caption-only case belongs to the -openSession import path.
		if (entry->language != 0 && (source == Source::File || entry->manualLanguage))
		{
			// The generic User-Defined language is dialog state and never
			// resurrects across a restart — the scratch it stems from starts
			// empty. Its entry restores as plain text and WITHOUT the manual
			// flag, so a later Save As re-detects by the new extension exactly
			// like a never-customized document (Buffer.cpp:358 of the original
			// re-detects whenever the language was not set from the menu; the
			// original never even persists that flag across a restart).
			if (NppUdl::isCommand(entry->language))
			{
				// Named user-language command ids are positional — the index
				// inside the collection at capture time — so the number is
				// void evidence the moment the definitions change: deleting or
				// renaming an earlier language shifts every later one onto a
				// FOREIGN id (the .435 acceptance lost a document language to
				// exactly that), and a merely moved language must keep its
				// pick by exact name instead. The caption alone decides: the
				// exactly cased user language wherever it now sits — since
				// 255987b08 winning even a colliding built-in caption — plain
				// text through the generic exception when no user language
				// carries it — and when nothing resolves the language
				// is gone: plain text WITHOUT the manual flag, so the next
				// Save As re-detects by extension like a never-customized
				// document, never the foreign numeric id.
				const int resolved = Languages::fromSessionName(entry->lang);
				const int restoredLanguage = resolved ? resolved : IDM_LANG_TEXT;
				if (page->setLanguage(restoredLanguage))
					page->doc->manualLanguage = entry->manualLanguage && resolved != 0 && resolved != IDM_LANG_TEXT;
			}
			else
			{
				// Built-in command ids are stable across restarts, so the
				// numeric restore of a known built-in needs no caption at all.
				const int restoredLanguage = entry->language == IDM_LANG_USER ? IDM_LANG_TEXT : entry->language;
				if (page->setLanguage(restoredLanguage))
					page->doc->manualLanguage = entry->manualLanguage && restoredLanguage == entry->language;
			}
		}
	}
	auto *attached = attachPage(std::move(page), _tabs);
	setDiskReadOnly(attached, disk.readOnly);
	if (_monitorOnOpen && source == Source::File && !recovered && disk.state == NppFileStatus::State::Present)
		setMonitoring(attached, true);
	if (replaced)
		removePage(replaced);
	return true;
}

DocumentPage *PreviewWindow::attachPage(std::unique_ptr<DocumentPage> page, DocumentTabs *view)
{
	if (_syncZoom && !view->count() && otherView(view)->count())
		setViewZoom(view, _zoom[otherView(view) == _views[1]]);
	selectView(view);
	page->send(SCI_SETZOOM, _zoom[view == _views[1]]);
	// Change history lives in the Scintilla document, which the loader installs
	// after preparePage; enabling here — with content in place and an empty undo
	// buffer — is what actually creates the edition log. The option is sticky
	// per view, so clones only need the margin/indicator configuration. The
	// Margins/Border/Edge session state decides the flag combination, and the
	// whole margins state of the page follows immediately after.
	NppChangeHistory::configure(*page, NppMargins::chEffectiveFlags(_preferences));
	applyMarginsTo(*page);
	_viewOptions->attach(*page);
	auto *editor = page.get();
	view->addTab(editor, editor->statusIcon(editor->isDirty()), editor->name().replace('&', "&&"));
	page.release(); // The tab widget now owns the editor.
	connect(editor, &ScintillaEditBase::destroyed, this, [this, editor] {
		_editorGone(reinterpret_cast<ptrdiff_t>(editor));
	});
	connect(editor, &ScintillaEditBase::modified, this, [this, editor](Scintilla::ModificationFlags flags,
		Scintilla::Position position, Scintilla::Position length) {
		if (editor->doc->refreshingMonitor)
			return;
		if (static_cast<int>(flags) & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
		{
			_track(editor->send(SCI_GETDOCPOINTER, 0, 0), reinterpret_cast<ptrdiff_t>(editor), position, length,
				(static_cast<int>(flags) & SC_MOD_INSERTTEXT) != 0, static_cast<unsigned>(flags));
			editor->doc->needsBackup = true;
			_sessionChanged = true;
			if (editor->doc->source == Source::Untitled && editor->send(SCI_LINEFROMPOSITION, position) == 0
				&& NppNewDocument::useContentAsTabName(_preferences))
				updateContentTitle(editor);
			for (size_t i = 0; i < _views.size(); ++i)
				if (_beginEnd[i].command && _views[i]->currentWidget() == editor)
					_beginEnd[i].modified(static_cast<int>(flags) & SC_MOD_INSERTTEXT, position, length);
		}
		else if (static_cast<int>(flags) & (SC_MOD_CHANGEMARKER | SC_MOD_CHANGEFOLD))
		{
			_sessionChanged = true;
			if ((static_cast<int>(flags) & SC_MOD_CHANGEFOLD) && editor == currentDocument())
				queueMapReload();
		}
	});
	connect(editor, &ScintillaEditBase::savePointChanged, this, [this, editor] {
		if (editor->doc->refreshingMonitor)
			return;
		updateCaption(editor, editor->isDirty());
		updateSaveActions();
		if (!editor->isDirty())
		{
			_retirePrevious = true;
			queueSnapshot();
		}
	});
	connect(editor, &ScintillaEditBase::updateUi, this, [this, editor](Scintilla::Update updated) {
		if (static_cast<int>(updated))
			_sessionChanged = true;
		_splitter->editorUpdated(*editor);
		if (editor == currentDocument())
		{
			updatePosition(editor);
			updateUndoActions(editor);
			updateEditActions();
			queueMapSync();
			if (_functionList && !_functionList->isHidden())
				_functionList->markEntry();
		}
		// SCN_UPDATEUI of the original: smart highlighting follows the visible
		// lines. Updates from the unfocused view only repaint its own share of
		// the focused selection; the focused view recomputes from scratch.
		if (auto *focused = currentDocument())
		{
			auto *own = tabsFor(editor);
			auto *other = otherView(own);
			auto *otherPage = other->count() ? static_cast<DocumentPage *>(other->currentWidget()) : nullptr;
			if (editor == focused)
			{
				// XmlMatchedTagsHighlighter of the original runs ahead of the
				// smart highlight in the same SCN_UPDATEUI branch.
				if (_preferences.value(NppTagMatch::enableKey, true).toBool())
					NppTagMatch::tagMatch(*focused, Languages::langType(focused->doc->language),
						focused->doc->path, _preferences.value(NppTagMatch::attributesKey, true).toBool());
				const bool sameDocument = otherPage
					&& otherPage->send(SCI_GETDOCPOINTER, 0, 0) == focused->send(SCI_GETDOCPOINTER, 0, 0);
				// Buffer::allowSmartHilite of the original: the highlight scan
				// does not run at all for a large file unless the user allowed it.
				if (NppPerformance::allowed(_preferences, focused->doc->largeFile, NppPerformance::allowSmartHiliteKey))
					NppSmartHighlight::update(*focused, otherPage, otherPage && other->isVisible(), sameDocument, _preferences);
			}
			else if (own && own->currentWidget() == editor && editor->isVisible()
				&& NppPerformance::allowed(_preferences, editor->doc->largeFile, NppPerformance::allowSmartHiliteKey))
				// NppNotification.cpp of the original: the notification arrived
				// from the unfocused view — repaint only its own share of the
				// focused selection. The current-tab check keeps hidden tabs of
				// either view out of the scan: in the original the two Scintilla
				// windows are always the visible ones, in the port every tab is
				// its own widget, and only the current one can ever be seen.
				// Buffer::allowSmartHilite applies to the notifying view's
				// buffer exactly like currentBuf of the original.
				NppSmartHighlight::updateUnfocused(*focused, *editor, _preferences);
		}
		// addHotSpot of the original: the URL hotspots follow the visible
		// lines on vertical scroll and content changes; selection-only updates
		// cost nothing. Buffer::allowClickableLink of the original gates the
		// scan off entirely for a large file unless the user allowed it.
		if ((static_cast<int>(updated) & (SC_UPDATE_CONTENT | SC_UPDATE_V_SCROLL)) != 0)
			NppClickableLink::update(*editor, _preferences,
				NppPerformance::allowed(_preferences, editor->doc->largeFile, NppPerformance::allowClickableLinkKey));
	});
	// SCN_MACRORECORD of the original: the notification is only emitted while
	// Scintilla records, and the string payload is copied here — the pointer is
	// valid exactly for the duration of the emission.
	connect(editor, &ScintillaEditBase::macroRecord, this, [this, editor](Scintilla::Message message, Scintilla::uptr_t wParam, Scintilla::sptr_t lParam) {
		if (!_recordingMacro || _playingBackMacro)
			return;
		const bool windowsEol = editor->send(SCI_GETEOLMODE) == SC_EOL_CRLF;
		NppMacro::recordStep(_macro, static_cast<int>(message), wParam, lParam, windowsEol);
	});
	connect(editor, &ScintillaEditBase::marginClicked, this, [this, editor](Scintilla::Position, Scintilla::KeyMod, int) {
		if (editor == currentDocument())
			queueMapReload();
	});
	connect(editor, &ScintillaEditBase::zoom, this, [this, editor](int zoom) {
		// SCN_ZOOM of the original fires for whichever view zoomed. In the
		// original each view is one visible Scintilla window; here every tab is
		// a separate widget, so only the current visible tab represents its view —
		// a programmatic zoom of a hidden tab neither repaints nor rewrites the
		// view zoom.
		auto *own = tabsFor(editor);
		if (!own || own->currentWidget() != editor || !editor->isVisible())
			return;
		setViewZoom(own, zoom);

		auto *focused = currentDocument();
		if (editor == focused)
		{
			// The visible-line window moved, so the smart highlight scan range
			// is recomputed even if nothing else changed.
			auto *other = otherView(own);
			auto *otherPage = other->count() ? static_cast<DocumentPage *>(other->currentWidget()) : nullptr;
			const bool sameDocument = otherPage
				&& otherPage->send(SCI_GETDOCPOINTER, 0, 0) == editor->send(SCI_GETDOCPOINTER, 0, 0);
			if (NppPerformance::allowed(_preferences, editor->doc->largeFile, NppPerformance::allowSmartHiliteKey))
				NppSmartHighlight::update(*editor, otherPage, otherPage && other->isVisible(), sameDocument, _preferences);
		}
		else if (focused
			&& NppPerformance::allowed(_preferences, editor->doc->largeFile, NppPerformance::allowSmartHiliteKey))
		{
			// For the visible unfocused view the visible-line window moved
			// exactly like in the scroll case, so its share of the focused
			// selection is repainted through the same branch — the focused
			// selection stays the source and restricted large files keep their gate.
			NppSmartHighlight::updateUnfocused(*focused, *editor, _preferences);
		}

		// NppNotification.cpp of the original synchronises from the notifying
		// view into the other one, whichever side started, and suppresses only
		// the synchronisation step of the nested notification. Scanning above
		// still runs for the cascaded visible view, which is what repaints its
		// widened window after the zoom metrics settle.
		if (!_syncingZoom)
		{
			_syncingZoom = true;
			auto *other = otherView(own);
			if (_syncZoom && other->count() && other->isVisible())
				setViewZoom(other, zoom);
			_syncingZoom = false;
		}
	});
	editor->filesDropped = [this, editor](const QStringList &paths) {
		activatePage(editor);
		dropPaths(paths);
	};
	normalizeViews();
	activatePage(editor);
	updateCaption(editor, editor->isDirty());
	return editor;
}

void PreviewWindow::trackWorkingDir(DocumentPage *page)
{
	// notifyBufferActivated of the original: the working directory follows
	// the active document; untitled tabs leave the last tracked one alone.
	if (page && page->doc->source == Source::File)
	{
		const QString dir = QFileInfo(page->doc->path).absolutePath();
		if (QDir(dir).exists())
			_workingDir = dir;
	}
}

QString PreviewWindow::initialDir() const
{
	switch (NppDefaultDir::openSaveDir(_preferences))
	{
		case NppDefaultDir::dirRememberLast:
			// dir_last of the original: only dialog-confirmed folders feed
			// this, document switching never touches it.
			return _preferences.value(QLatin1String(NppDefaultDir::lastUsedDirKey)).toString();
		case NppDefaultDir::dirUserDefined:
		{
			const QString expanded = NppDefaultDir::expandEnvVars(_preferences.value(QLatin1String(NppDefaultDir::defaultDirKey)).toString());
			if (!expanded.isEmpty() && QDir(expanded).exists())
				return expanded;
			// setWorkingDir(NULL) of the original falls back to the program
			// directory when the custom path does not exist.
			return QCoreApplication::applicationDirPath();
		}
		default:
		{
			if (auto *page = currentDocument(); page && page->doc->source == Source::File)
				return QFileInfo(page->doc->path).absolutePath();
			return _workingDir;
		}
	}
}

void PreviewWindow::rememberUsedDir(const QString &path)
{
	// IFileDialog does not change the process directory: the original copies
	// the dialog-confirmed folder itself, and only in the remember mode.
	if (NppDefaultDir::openSaveDir(_preferences) != NppDefaultDir::dirRememberLast || path.isEmpty())
		return;
	const QString dir = QFileInfo(path).isDir() ? path : QFileInfo(path).absolutePath();
	if (QDir(dir).exists())
		_preferences.setValue(QLatin1String(NppDefaultDir::lastUsedDirKey), dir);
}

// Resolving the picked filter row back to its model index. The combo items
// are the model rows in order in BOTH shapes — probed: the Qt generic
// fileTypeCombo carries the full qtFilter texts, the KDE KFileFilterCombo
// the bare labels, or "Label ()" for rows whose label is not unique (the
// KDE duplicate disambiguation — the order and the count still exactly
// follow the filter list). The real current index is therefore authoritative
// once the row count matches and the row text is consistent with the model
// entry at the same position — a user defined language whose label starts
// with the whole label of a builtin language, or duplicates it exactly,
// keeps its own extensions instead of stealing the rows of the builtin.
static int filterIndexByCombo(const NppSaveFilters::Model &model, QComboBox *combo)
{
	if (!combo || combo->count() != model.entries.size())
		return -1;
	const int index = combo->currentIndex();
	if (index < 0 || index >= model.entries.size())
		return -1;
	const QString text = combo->itemText(index);
	const auto &entry = model.entries.at(index);
	if (text == entry.qtFilter || text == entry.label)
		return index;
	// The KDE duplicate-disambiguated form: the label followed by a
	// parenthesised suffix — "Python file ()" in practice.
	if (text.startsWith(entry.label + QLatin1String(" (")) && text.endsWith(u')'))
		return index;
	return -1;
}

// The combo-less resolution of the same contract: the exact qtFilter text of
// the generic dialog first, the exact bare label of the KDE row second. No
// prefix matching ever — a label that is merely the PREFIX of the picked row
// belongs to a different filter. Exact duplicate labels stay ambiguous here
// by construction (the first model row wins) — only the positional
// resolution of filterIndexByCombo tells them apart, which is why the combo
// path is always preferred when the combo is known.
static int filterIndexExact(const NppSaveFilters::Model &model, const QString &filterText)
{
	for (int i = 0; i < model.entries.size(); ++i)
		if (model.entries.at(i).qtFilter == filterText)
			return i;
	for (int i = 0; i < model.entries.size(); ++i)
		if (model.entries.at(i).label == filterText)
			return i;
	return -1;
}

// onPreFileOk of the original CustomFileDialog.cpp:519-556 — and it DOES
// apply to the open dialog: init() is shared by initOpen/initSave, the
// FileDialogEventHandler constructor installHooks()s for both, and the
// KbdProcHook (VK_RETURN in the name edit) plus the CallProcHook (BN_CLICKED
// of the Open/Save button) fire onPreFileOk with no save-only guard anywhere.
// The effect owed to fileOpen: a typed single name without an extension is
// completed with the first extension of the currently selected filter BEFORE
// the file-must-exist validation — alpha with the Python filter opens the
// existing alpha.py — while the All types wildcard (a spec ending in ".*")
// never appends, an explicit extension, an existing directory and the quoted
// multi-pick stay verbatim. The key itself is never swallowed or modified —
// the composition Enter of an IME never reaches this filter as a plain
// Return keypress, exactly like the hook of the original passing the key on.
class OpenTypeConfirmCompletion : public QObject
{
public:
	OpenTypeConfirmCompletion(QFileDialog &dialog, const NppSaveFilters::Model &model)
		: QObject(&dialog), _dialog(&dialog), _model(model)
	{
		qApp->installEventFilter(this);
	}
	~OpenTypeConfirmCompletion() override
	{
		if (qApp)
			qApp->removeEventFilter(this);
	}

protected:
	bool eventFilter(QObject *obj, QEvent *event) override
	{
		const auto type = event->type();
		if (!_wiredCombo)
			wireTypeChange();
		if (type == QEvent::KeyPress || type == QEvent::KeyRelease)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			const bool isReturn = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
			if (isReturn && type == QEvent::KeyPress && key->modifiers() == Qt::NoModifier)
			{
				// The keyboard activation of the Open button — Space/Return on
				// the focused accept button is the same confirming path of the
				// original CallProcHook as the mouse click.
				if (auto *button = qobject_cast<QAbstractButton *>(obj))
					if (isAcceptButton(button))
						complete();
			}
			if ((key->key() == Qt::Key_Space) && type == QEvent::KeyPress)
				if (auto *button = qobject_cast<QAbstractButton *>(obj))
					if (isAcceptButton(button))
						complete();
			if (qobject_cast<QWidget *>(obj) == findEdit())
			{
				if (type == QEvent::KeyPress && isReturn)
				{
					// KbdProcHook of the original: the edit-focused Return only,
					// modifiers unexamined exactly like the wParam == VK_RETURN
					// of the hook. The composition Enter of an IME never arrives
					// here as a plain key press — the input method consumes it.
					complete();
				}
				else if (!isReturn)
				{
					// The Windows common dialog of the original NEVER disables
					// its Open button — the click always reaches onPreFileOk and
					// the validation afterwards. The Qt generic button box
					// disables Open while the typed name does not resolve to an
					// existing file — before the completion could ever fire —
					// so the accept-role button is restored right after the
					// keystroke processing that disabled it. The file-must-exist
					// validation of the accept itself is untouched.
					QTimer::singleShot(0, this, [this] {
						if (auto *edit = findEdit())
							for (auto *box : edit->window()->findChildren<QDialogButtonBox *>())
								if (auto *accept = box->button(QDialogButtonBox::Open))
									accept->setEnabled(true);
								else
									for (auto *button : box->buttons())
										if (box->buttonRole(button) == QDialogButtonBox::AcceptRole)
											button->setEnabled(true);
					});
				}
			}
			return false;
		}
		if (type == QEvent::MouseButtonPress)
		{
			// CallProcHook BN_CLICKED of the original: the Open button press
			// ONLY — never a click into the filter row, the list or the
			// navigation, so the completion can no longer pin the name of one
			// filter onto the accept of another.
			if (auto *button = qobject_cast<QAbstractButton *>(obj))
				if (isAcceptButton(button))
					complete();
		}
		return false;
	}

private:
	// The accept button of the dialog by SEMANTICS, never by the label: the
	// Qt generic shell parents it into the QDialogButtonBox with the accept
	// role; the KDE platform widget carries no button box at all (probed:
	// Open/Cancel sit in a plain QWidget), where the Open button is the
	// default push button and the toolbar, navigator and in-edit tool buttons
	// are excluded by their ancestry. A misidentified Cancel press is
	// harmless by construction — the completion never validates anything and
	// the cancel discards the rewritten text with the dialog.
	bool isAcceptButton(QAbstractButton *button) const
	{
		if (!button || !button->isVisible())
			return false;
		QLineEdit *edit = findEdit();
		if (!edit || button->window() != edit->window())
			return false;
		for (auto *p = button->parentWidget(); p && p != button->window(); p = p->parentWidget())
		{
			if (auto *box = qobject_cast<QDialogButtonBox *>(p))
				return box->buttonRole(button) == QDialogButtonBox::AcceptRole;
			if (p->inherits("QToolBar") || p->inherits("KUrlNavigator") || p->inherits("KLineEdit"))
				return false;
		}
		if (auto *push = qobject_cast<QPushButton *>(button))
			return push->isDefault();
		return false;
	}

	QLineEdit *editInHost(QWidget *top) const
	{
		if (!top || !top->isVisible())
			return nullptr;
		QLineEdit *generic = nullptr;
		for (auto *edit : top->findChildren<QLineEdit *>())
		{
			if (!edit->isVisible())
				continue;
			bool filterRow = false;
			for (auto *p = edit->parentWidget(); p; p = p->parentWidget())
				if (p->inherits("KFileFilterCombo") || p->objectName() == QLatin1String("fileTypeCombo"))
				{
					filterRow = true;
					break;
				}
			if (filterRow)
				continue;
			if (edit->parentWidget() && edit->parentWidget()->inherits("KUrlComboBox"))
				return edit;
			if (edit->objectName() == QLatin1String("fileNameEdit"))
				generic = edit;
		}
		return generic;
	}

	QLineEdit *findEdit() const
	{
		// The KDE location bar is the editable line of the KUrlComboBox that is
		// NOT the filter row; the Qt generic name edit carries fileNameEdit.
		// The live dialog of THIS pick first: the active modal host, then the
		// active window — KDE keeps visible zombies of the earlier picks, and
		// a random first visible host is never the answer.
		if (auto *modal = QApplication::activeModalWidget())
			if (auto *edit = editInHost(modal))
				return edit;
		if (auto *active = QApplication::activeWindow())
			if (auto *edit = editInHost(active))
				return edit;
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *edit = editInHost(top))
				return edit;
		return nullptr;
	}

	// OnTypeChange of the original CustomFileDialog.cpp:301-330: a user pick
	// of a concrete filter replaces the extension of the typed name with the
	// first extension of that filter — alpha.txt becomes alpha.py under the
	// Python filter. The pick is wired once the filter combo of the live
	// dialog exists.
	void wireTypeChange()
	{
		QLineEdit *edit = findEdit();
		if (!edit)
			return;
		QComboBox *combo = nullptr;
		for (auto *candidate : edit->window()->findChildren<QComboBox *>())
			if (candidate->inherits("KFileFilterCombo") || candidate->objectName() == QLatin1String("fileTypeCombo"))
			{
				combo = candidate;
				break;
			}
		if (!combo)
			return;
		_wiredCombo = combo;
		// The replacement is deferred out of the combo signal processing:
		// rewriting the location edit reentrantly inside the platform's own
		// index-change handling corrupts the KDE widget state — the later
		// accept of the dialog never returns. The original applies the same
		// replacement inside its event callback, but Windows does not reenter
		// the control there; the next-turn application is the same user-visible
		// behavior here.
		QObject::connect(combo, &QComboBox::currentIndexChanged, this, [this, combo] {
			// The user-pick evidence is evaluated AT THE SIGNAL — exactly like
			// the original inside its event callback: the platform auto-switch
			// fires inside the keystroke processing of the location edit, so
			// the edit holds the focus at this very moment, while a genuine
			// combo pick never does. Only the WRITE is deferred against the
			// reentrancy — the decision is not, or a user clicking back into
			// the edit right after the pick would disarm the replacement.
			bool editFocusedAtPick = false;
			if (QLineEdit *edit = findEdit())
				editFocusedAtPick = edit->hasFocus();
			QTimer::singleShot(0, this, [this, editFocusedAtPick] {
				if (!editFocusedAtPick)
					typeChanged();
			});
		});
	}

	void typeChanged()
	{
		QLineEdit *edit = findEdit();
		if (!edit || !_wiredCombo)
			return;

		const QString typed = edit->text();
		// Empty input and the quoted multi-file pick are never one name.
		if (typed.isEmpty() || typed.contains(u'"'))
			return;
		// A typed directory path is navigation — stricter than the original,
		// which has no directory guard here, because corrupting a navigation
		// path with a file extension never serves the user of the open dialog.
		QString absolute = typed;
		if (QDir::isRelativePath(absolute))
			absolute = _dialog->directory().absoluteFilePath(typed);
		if (QFileInfo(absolute).isDir())
			return;
		QString ext;
		// The user pick landed on one concrete row of this very combo — the
		// positional resolution first, the exact texts as the fallback.
		int index = filterIndexByCombo(_model, _wiredCombo);
		if (index < 0)
			index = filterIndexExact(_model, _wiredCombo->currentText());
		if (index >= 0)
			ext = _model.firstExt(index);
		// The All types wildcard ends in ".*" — firstExt is empty there and the
		// typed name keeps its extension, exactly like the original.
		if (ext.isEmpty())
			return;
		// replaceExt of the original: erase the existing extension of the file
		// name — never of a directory part — and append the new one. Through
		// the combo of the location bar where it exists: rewriting the bare
		// line edit inside the KDE KUrlComboBox desynchronizes the platform
		// bookkeeping and the later accept of the dialog never returns.
		const QString replaced = NppSaveFilters::replaceExtension(typed, ext);
		auto *comboBox = edit ? qobject_cast<QComboBox *>(edit->parentWidget()) : nullptr;
		if (comboBox)
			comboBox->setCurrentText(replaced);
		else if (edit)
			edit->setText(replaced);
	}

	void complete()
	{
		QLineEdit *edit = findEdit();
		if (!edit)
			return;
		const QString typed = edit->text();
		// Empty input navigates or accepts the list selection; the quoted
		// multi-file pick of the open dialog is never one name.
		if (typed.isEmpty() || typed.contains(u'"'))
			return;
		// hasExt of the original: a dot after the last path separator —
		// explicit extensions and dotfiles like .hidden are already complete.
		if (NppSaveFilters::hasExtension(typed))
			return;
		// doesDirectoryExist(getAbsPath) of the original: a typed directory
		// path is navigation, never a file name to complete.
		QString absolute = typed;
		if (QDir::isRelativePath(absolute))
			absolute = _dialog->directory().absoluteFilePath(typed);
		if (QFileInfo(absolute).isDir())
			return;
		// The first extension of the CURRENT filter — resolved against the
		// live filter combo of the dialog positionally, never by a label
		// prefix: the KDE KFileFilterCombo displays bare labels (or the
		// parenthesised duplicate form), the Qt generic fileTypeCombo the
		// full qtFilter texts — both in the exact model order.
		QComboBox *filterCombo = nullptr;
		if (auto *window = edit->window())
			for (auto *combo : window->findChildren<QComboBox *>())
				if (combo->inherits("KFileFilterCombo") || combo->objectName() == QLatin1String("fileTypeCombo"))
				{
					filterCombo = combo;
					break;
				}
		const QString filterText = filterCombo ? filterCombo->currentText() : _dialog->selectedNameFilter();
		int index = filterIndexByCombo(_model, filterCombo);
		if (index < 0)
			index = filterIndexExact(_model, filterText);
		QString ext;
		if (index >= 0)
			ext = _model.firstExt(index);
		if (ext.isEmpty())
			return;
		edit->setText(typed + ext);
	}

	QFileDialog *_dialog;
	const NppSaveFilters::Model &_model;
	QPointer<QComboBox> _wiredCombo;
};

void PreviewWindow::openFiles()
{
	// OnFolderChanging of the original CustomFileDialog tracks the visited
	// folder during navigation and it lands in the remember-last memory even
	// when the dialog is cancelled — never the merely typed file name.
	QFileDialog dialog(this, NppUiLanguage::commandCaption(IDM_FILE_OPEN), initialDir());
	dialog.setAcceptMode(QFileDialog::AcceptOpen);
	dialog.setFileMode(QFileDialog::ExistingFiles);
	// fileOpen of the original NppIO.cpp:2391-2411: All types first, then
	// every non-excluded language and every user defined language with the
	// UNTRUNCATED extension lists (showAllExt=true) — the open dialog never
	// preselects a language filter.
	const auto model = NppSaveFilters::build(-1, NppLanguageMenu::excluded(_preferences), -1);
	dialog.setNameFilters(model.qtFilters());
	OpenTypeConfirmCompletion completion(dialog, model);
	QStringList paths;
	if (dialog.exec() == QDialog::Accepted)
		paths = dialog.selectedFiles();
	// The Windows dialog navigates into the folder of an accepted typed
	// path, so confirmation seeds the accepted file's folder; cancellation
	// seeds only the folder actually visited.
	rememberUsedDir(!paths.isEmpty() ? QFileInfo(paths.first()).absolutePath() : dialog.directory().absolutePath());
	openPaths(paths);
}

void PreviewWindow::dropEvent(QDropEvent *event)
{
	const auto *mime = event->mimeData();
	if (mime->hasFormat(QLatin1String(tabTransferFormat)))
	{
		const auto raw = mime->data(QLatin1String(tabTransferFormat));
		auto ticket = parseTabTransferTicket(raw);
		// Xdnd delivers the payload lazily: inside the drop handler itself the
		// retrieval comes back empty on X11 because answering it needs the
		// event loop the handler is currently blocking. The enter-validated
		// cache carries exactly this continuous gesture's ticket instead.
		if (!ticket.valid && _tabTransferPid > 0)
		{
			ticket.pid = _tabTransferPid;
			ticket.channel = _tabTransferChannel;
			ticket.nonce = _tabTransferNonce;
			ticket.valid = true;
		}
		_tabTransferPid = 0;
		_tabTransferChannel.clear();
		_tabTransferNonce.clear();
		ttTrace("receiver", ticket.valid ? "drop-valid" : "drop-invalid", ticket.pid);
		if (ticket.valid && ticket.pid != static_cast<qint64>(::getpid()))
		{
			event->acceptProposedAction();
			beginInboundTabTransfer(ticket.pid, ticket.channel, ticket.nonce);
		}
		return;
	}
	const auto paths = acceptDroppedFiles(event);
	if (paths.isEmpty())
		return;
	for (auto *view : _views)
		if (view->isVisible() && view->rect().contains(view->mapFrom(this, event->position().toPoint())))
			selectView(view);
	dropPaths(paths);
}

void PreviewWindow::dropPaths(const QStringList &paths)
{
	QStringList directories;
	for (const auto &path : paths)
		if (QFileInfo(path).isDir())
			directories.append(path);
	if (directories.isEmpty() || _preferences.value(dropOpenFiles, false).toBool())
		openPaths(paths);
	else if (directories.size() == paths.size())
		openWorkspace(directories, false);
	else
	{
		QMessageBox warning(QMessageBox::Warning, NppUiLanguage::message("DroppingFolderAsProjectModeWarning", "title"),
			NppUiLanguage::message("DroppingFolderAsProjectModeWarning", "message"), QMessageBox::Ok, this);
		warning.setTextFormat(Qt::PlainText);
		warning.exec();
	}
}

bool PreviewWindow::isSessionFile(const QString &path) const
{
	// isFileSession of the original NppIO.cpp: the configured extension is
	// matched case-insensitively against the file extension, with or without
	// the leading dot; an empty value disables the recognition entirely.
	const auto extension = NppSession::normalizedExtension(_preferences.value(sessionFileExtension).toString());
	return !extension.isEmpty() && QFileInfo(path).suffix().compare(extension.mid(1), Qt::CaseInsensitive) == 0;
}

bool PreviewWindow::isWorkspaceFile(const QString &path) const
{
	const auto extension = normalizedWorkspaceExtension(_preferences.value(workspaceFileExtension).toString());
	return !extension.isEmpty() && QFileInfo(path).suffix().compare(extension.mid(1), Qt::CaseInsensitive) == 0;
}

void PreviewWindow::openPaths(const QStringList &paths, bool monitorExisting, const DocumentPage *preserveDraft)
{
	for (const auto &argument : paths)
	{
		const auto path = QFileInfo(argument).absoluteFilePath();
		// doOpen of the original checks the session extension before the
		// workspace one: when both match, the file loads as a session. The
		// recognition is central here, so interactive opens, the command line
		// and the mono-instance handoff all share it exactly like upstream.
		if (QFileInfo(path).isFile() && isSessionFile(path))
		{
			openSessionInteractively(path);
			continue;
		}
		if (QFileInfo(path).isFile() && isWorkspaceFile(path) && _projects[0])
		{
			_projects[0]->openWorkspace(path);
			_projects[0]->focusTree();
			continue;
		}
		if (QFileInfo(path).isDir())
		{
			QStringList pending{path}, files;
			while (!pending.isEmpty())
			{
				const QDir directory(pending.takeLast());
				const auto entries = directory.entryInfoList(QDir::Dirs | QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
				for (const auto &entry : entries)
				{
					if (entry.isFile())
						files.append(entry.absoluteFilePath());
					else if (entry.isDir() && !entry.isHidden() && !entry.isSymLink())
						pending.append(entry.absoluteFilePath());
				}
			}
			if (files.size() > 200)
			{
				auto message = NppUiLanguage::message("NbFileToOpenImportantWarning", "message");
				QMessageBox question(QMessageBox::Question, NppUiLanguage::message("NbFileToOpenImportantWarning", "title"),
					message.replace("$INT_REPLACE$", QString::number(files.size())), QMessageBox::Yes | QMessageBox::No, this);
				if (!confirmFileChange(question, QMessageBox::Yes))
					continue;
			}
			openPaths(files, monitorExisting, preserveDraft);
			continue;
		}
		_recentFiles->opened(path);
		if (auto *existing = findFile(path))
		{
			activatePage(existing);
			if (monitorExisting && !existing->doc->monitoring)
				startMonitoring(existing);
		}
		else
		{
			// The invoking document of a shift-confirmed Save a Copy As is
			// never the replaceable draft: an empty source draft keeps its
			// tab, its undo and its redo history (этап 141a).
			auto *draft = singleEmptyDraft(_tabs);
			addDocument(Source::File, path, draft == preserveDraft ? nullptr : draft);
		}
	}
}

void PreviewWindow::reloadFile()
{
	auto *page = currentDocument();
	refreshDiskActions();
	if (page->doc->source != Source::File || (page->doc->unavailable && !page->doc->availableForReload))
		return;
	if (page->isDirty())
	{
		QMessageBox dialog(QMessageBox::Question, NppUiLanguage::message("DocReloadWarning", "title"),
			NppUiLanguage::message("DocReloadWarning", "message"), QMessageBox::Yes | QMessageBox::No, this);
		if (!confirmFileChange(dialog))
			return;
	}
	reloadDocument(page, NppFileStatus::inspect(page->doc->path), ReloadMode::KeepPosition);
}

void PreviewWindow::toggleMonitoring()
{
	auto *page = currentDocument();
	if (page->doc->monitoring)
		setMonitoring(page, false);
	else
		startMonitoring(page);
}

void PreviewWindow::startMonitoring(DocumentPage *page)
{
	if (page->doc->unavailable)
		return;
	const auto disk = NppFileStatus::inspect(page->doc->path);
	if (disk.state == NppFileStatus::State::Present && !page->isDirty())
	{
		setDiskReadOnly(page, disk.readOnly);
		setMonitoring(page, true);
		return;
	}
	updateReadOnlyActions(page); // QAction toggles before delivering triggered().
	const char *key = disk.state == NppFileStatus::State::Present ? "DocTooDirtyToMonitor" : "DocNoExistToMonitor";
	QMessageBox::information(this, NppUiLanguage::message(key, "title"), NppUiLanguage::message(key, "message"));
}

void PreviewWindow::setMonitoring(DocumentPage *page, bool enabled)
{
	auto &monitor = page->doc->monitoring;
	if (bool(monitor) == enabled)
		return;
	if (enabled)
	{
		monitor = new LogMonitor(page->doc->path, page);
		connect(monitor, &QTimer::timeout, page, [this, page] { pollMonitor(page); });
		monitor->start();
	}
	else
	{
		showMonitorError(page, nullptr);
		monitor->stop();
		monitor->deleteLater();
		monitor = nullptr;
	}
	page->doc->userReadOnly = false;
	applyReadOnly(page);
	queueSnapshot();
}

bool PreviewWindow::visibleInView(DocumentPage *page) const
{
	return std::any_of(_views.begin(), _views.end(), [page](DocumentTabs *view) {
		const auto *current = static_cast<DocumentPage *>(view->currentWidget());
		return current && current->doc == page->doc;
	});
}

void PreviewWindow::showMonitorError(DocumentPage *page, const char *error)
{
	auto &previous = page->doc->monitoring->lastError;
	const QString message = error ? NppUiLanguage::port(error) : QString();
	if (auto *active = currentDocument(); active && active->doc == page->doc)
	{
		if (!message.isEmpty())
			statusBar()->showMessage(message);
		else if (!previous.isEmpty() && statusBar()->currentMessage() == previous)
			statusBar()->clearMessage();
	}
	previous = message;
}

struct MonitorUpdate
{
	NppFileStatus::Observation disk;
	QString knownStamp;
	std::shared_ptr<void> prepared;
	const char *error = nullptr;
};

MonitorUpdate readMonitoredFile(FileLoader loader, const QString &path, QString knownStamp, const QString &failedStamp, bool visible, FileReadOptions options)
{
	using namespace NppFileStatus;
	MonitorUpdate update{inspect(path), std::move(knownStamp), {}, nullptr};
	auto &disk = update.disk;
	if (!visible || disk.state != State::Present || disk.stamp == failedStamp || matchesRevision(path, disk, update.knownStamp))
		return update;
	void *data = nullptr;
	const FileIdentity identity{disk.stamp.section(':', 0, 0).toULongLong(), disk.stamp.section(':', 1, 1).toULongLong()};
	update.error = loader.prepare(QFile::encodeName(path).constData(), &identity, nullptr, options, &data);
	if (data)
		update.prepared = std::shared_ptr<void>(data, loader.release);
	auto after = inspect(path);
	if (after.stamp != disk.stamp)
	{
		// Publish a snapshot of a growing inode even if more lines arrived during the read.
		// A truncation, removal or replacement must be checked again on its own revision.
		const bool grew = after.state == State::Present && after.stamp.section(':', 0, 1) == disk.stamp.section(':', 0, 1)
			&& after.stamp.section(':', 2, 2).toULongLong() > disk.stamp.section(':', 2, 2).toULongLong();
		if (!grew)
			return {std::move(after), std::move(update.knownStamp), {}, nullptr};
	}
	return update;
}

void PreviewWindow::pollMonitor(DocumentPage *page)
{
	auto *monitor = page->doc->monitoring;
	if (_restoring || !monitor || monitor->pending)
		return;
	monitor->pending = true;
	const auto path = page->doc->path;
	const auto baseline = page->doc->diskStamp;
	auto *job = new QFutureWatcher<MonitorUpdate>(monitor);
	connect(job, &QFutureWatcher<MonitorUpdate>::finished, monitor, [this, job, monitor, page, baseline, generation = monitor->generation] {
		job->deleteLater();
		if (page->doc->monitoring != monitor || monitor->generation != generation)
			return;
		monitor->pending = false;
		if (page->doc->diskStamp != baseline)
			return;
		const auto update = job->result();
		const auto &disk = update.disk;
		if (monitor->nameRemoved(disk) || disk.state == NppFileStatus::State::Missing || page->isDirty())
		{
			setMonitoring(page, false);
			if (disk.state != NppFileStatus::State::Inaccessible)
				setDiskReadOnly(page, disk.readOnly);
			return;
		}
		if (disk.state != NppFileStatus::State::Present)
			return;
		setDiskReadOnly(page, disk.readOnly);
		page->doc->diskStamp = update.knownStamp;
		if (!visibleInView(page))
			return;
		if (update.error)
		{
			// An incomplete character can become decodable on the next write.
			if (qstrcmp(update.error, "io.invalid-utf8") == 0 || qstrcmp(update.error, "io.invalid-utf16") == 0
				|| qstrcmp(update.error, "io.invalid-codepage") == 0)
				monitor->failedStamp = disk.stamp;
			showMonitorError(page, update.error);
		}
		else if (update.prepared && reloadDocument(page, disk, ReloadMode::Monitor, update.prepared.get()))
			monitor->failedStamp.clear();
	});
	const int requested = page->doc->diskEncoding < 0 ? -2 : page->doc->diskEncoding;
	job->setFuture(QtConcurrent::run(readMonitoredFile, _fileLoader, path, baseline, monitor->failedStamp, visibleInView(page),
		readOptions(requested, NppNewDocument::settings(_preferences), _preferences.value(detectEncodingKey, true).toBool())));
}

bool PreviewWindow::reloadDocument(DocumentPage *page, const NppFileStatus::Observation &disk, ReloadMode mode, const void *prepared, std::optional<int> requested)
{
	const QScopedValueRollback updating(page->doc->refreshingMonitor, mode == ReloadMode::Monitor);
	const auto oldDocument = page->send(SCI_GETDOCPOINTER);
	QList<std::pair<DocumentPage *, NppSession::File>> positions;
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view))
			positions.append({peer, sessionFileInfo(peer)});
	const auto path = QFile::encodeName(page->doc->path);
	const int decoder = requested.value_or(page->doc->diskEncoding);
	const char *error = prepared ? _fileLoader.install(page, prepared, &page->doc->info, true)
		: _load(page, path.constData(), readOptions(decoder, NppNewDocument::settings(_preferences), _preferences.value(detectEncodingKey, true).toBool()), &page->doc->info);
	if (error)
	{
		if (mode != ReloadMode::Monitor)
			showFileError(NppUiLanguage::message("OpenFileNoFolderError", "title"), NppUiLanguage::port(error), page->doc->path);
		else
			showMonitorError(page, error);
		return false;
	}
	const bool returned = page->doc->unavailable;
	page->doc->unavailable = false;
	page->doc->availableForReload = false;
	page->doc->declinedReturn.clear();
	page->doc->savedEncoding = page->doc->info.encoding;
	page->doc->rememberDecoder(decoder);
	page->doc->ansiMode = page->doc->info.detectedAnsi
		|| (page->doc->ansiMode && static_cast<int>(page->doc->info.encoding) == NppEncodings::systemAnsi());
	page->doc->recordDiskRevision(disk);
	const auto newDocument = page->send(SCI_GETDOCPOINTER);
	const bool replaced = newDocument != oldDocument;
	if (replaced)
		for (const auto &[peer, location] : positions)
			if (peer != page)
				peer->send(SCI_SETDOCPOINTER, 0, newDocument);
	setDocumentLanguage(page, page->doc->manualLanguage ? page->doc->language : page->detectLanguage(page->doc->path), replaced);
	// A reload reinstalls the Scintilla document, dropping its edition log;
	// re-enable change history on the fresh document (idempotent when kept).
	NppChangeHistory::configure(*page, NppMargins::chEffectiveFlags(_preferences));
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view))
			applyMarginsTo(*peer);
	if (replaced || returned)
		for (const auto &[peer, location] : positions)
		{
			peer->deferredView.reset();
			_viewOptions->attach(*peer);
			SessionView::restore(*peer, location, peer == page);
		}
	setDiskReadOnly(page, disk.readOnly);
	if (!returned && mode != ReloadMode::KeepPosition)
		for (auto *view : _views)
			if (auto *visible = static_cast<DocumentPage *>(view->currentWidget()); visible && visible->doc == page->doc)
			{
				visible->send(SCI_DOCUMENTEND);
				if (mode != ReloadMode::Monitor)
					break;
			}
	updateCaption(page, false);
	if (auto *active = currentDocument(); active && active->doc == page->doc)
		updateActiveInfo(active);
	else
		updateSaveActions();
	if (mode != ReloadMode::Monitor)
	{
		_retirePrevious = true;
		periodicSnapshot();
		statusBar()->showMessage(NppUiLanguage::port("file.reloaded"));
	}
	else
		showMonitorError(page, nullptr);
	return true;
}

void PreviewWindow::refreshDiskActions(bool recheckViewer)
{
	auto *page = currentDocument();
	const auto path = page && page->doc->source == Source::File ? page->doc->path : QString();
	const QFileInfo file(path);
	const bool exists = !path.isEmpty() && file.isFile();
	_menus.command(IDM_FILE_DELETE)->setEnabled(exists || (!path.isEmpty() && file.isSymLink() && !file.isDir()));
	for (int command : {IDM_FILE_OPEN_FOLDER, IDM_FILE_OPEN_CMD, IDM_FILE_OPEN_POWERSHELL, IDM_FILE_CONTAININGFOLDERASWORKSPACE})
		_menus.command(command)->setEnabled(exists);
	const auto viewerPath = exists ? path : QString();
	if (recheckViewer || viewerPath != _viewerPath)
	{
		_viewerPath = viewerPath;
		_menus.command(IDM_FILE_OPEN_DEFAULT_VIEWER)->setEnabled(exists && NppDefaultViewer::available(path));
	}
	const QString previous = _absentDirectory.directories().value(0);
	QString directory;
	if (page && page->doc->unavailable)
	{
		// Watch an accessible ancestor until the original directory can be watched again.
		directory = QFileInfo(page->doc->path).absolutePath();
		while (directory != previous)
		{
			const QFileInfo candidate(directory);
			if (candidate.isDir() && candidate.isReadable() && _absentDirectory.addPath(directory))
				break;
			const QString above = candidate.absolutePath();
			if (above == directory)
			{
				directory.clear();
				break;
			}
			directory = above;
		}
		page->doc->availableForReload = NppFileStatus::inspect(page->doc->path).state == NppFileStatus::State::Present;
		if (!page->doc->availableForReload)
			page->doc->declinedReturn.clear();
		_menus.command(IDM_FILE_RELOAD)->setEnabled(page->doc->availableForReload);
	}
	if (!previous.isEmpty() && directory != previous)
		_absentDirectory.removePath(previous);
}

void PreviewWindow::queueFileCheck(bool applicationActivated)
{
	if (_restoring || _checkingFiles)
		return;
	_applicationActivated |= applicationActivated;
	if (_fileCheckQueued)
		return;
	_fileCheckQueued = true;
	QTimer::singleShot(0, this, [this] {
		_fileCheckQueued = false;
		const bool activated = std::exchange(_applicationActivated, false);
		if (activated)
			refreshDiskActions();
		const auto scope = NppFileDetection::scope(_preferences);
		if (_restoring || _checkingFiles || !isVisible() || scope == NppFileDetection::Scope::Disabled ||
			(!activated && scope == NppFileDetection::Scope::All))
			return;
		if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			connect(dialog, &QDialog::finished, this, [this, activated] { queueFileCheck(activated); }, Qt::SingleShotConnection);
			return;
		}
		QList<QPointer<DocumentPage>> pending;
		if (scope == NppFileDetection::Scope::All)
			for (auto *page : uniqueDocuments(_tabs))
				pending.append(page);
		else
		{
			auto *page = currentDocument();
			pending.append(page);
			auto *other = static_cast<DocumentPage *>(otherView(_tabs)->currentWidget());
			if (activated && other && (!page || other->doc != page->doc))
				pending.append(other);
		}
		_checkingFiles = true;
		for (const auto &page : pending)
			if (page && tabsFor(page) && page->doc->source == Source::File)
				checkDocument(page);
		_checkingFiles = false;
	});
}

void PreviewWindow::checkDocument(DocumentPage *page)
{
	using namespace NppFileStatus;
	if (page->doc->monitoring)
		return;
	const auto &path = page->doc->path;
	auto disk = inspect(path);
	if (page->doc->unavailable)
	{
		page->doc->availableForReload = disk.state == State::Present;
		if (auto *active = currentDocument(); active && active->doc == page->doc)
			updateSaveActions();
		if (disk.state != State::Present)
		{
			page->doc->declinedReturn.clear();
			return;
		}
	}
	if (disk.state == State::Inaccessible)
		return;
	setDiskReadOnly(page, disk.readOnly);
	const bool missing = disk.state == State::Missing;
	auto &acknowledged = page->doc->acknowledgedChange;
	auto &savedRevision = acknowledged.isEmpty() ? page->doc->diskStamp : acknowledged;
	auto &known = page->doc->unavailable ? page->doc->declinedReturn : savedRevision;
	if (matchesRevision(path, disk, known))
		return;
	bool accept = true;
	QString observed;
	if (missing || page->isDirty() || !NppFileDetection::silent(_preferences))
	{
		observed = revision(path, disk);
		activatePage(page);
		const bool dirty = page->isDirty();
		const char *key = missing ? "DoCloseOrNot" : dirty ? "DoReloadOrNotAndLooseChange" : "DoReloadOrNot";
		const auto message = NppUiLanguage::message(key, "message").replace("$STR_REPLACE$", path);
		QMessageBox dialog(dirty && !missing ? QMessageBox::Warning : QMessageBox::Question,
			NppUiLanguage::message(key, "title"), message, QMessageBox::Yes | QMessageBox::No, this);
		accept = confirmFileChange(dialog, dirty && !missing ? QMessageBox::No : QMessageBox::Yes,
			missing ? QMessageBox::Yes : QMessageBox::No);
		disk = inspect(path);
		if (!matchesRevision(path, disk, observed))
		{
			QTimer::singleShot(0, this, [this] { queueFileCheck(true); });
			return;
		}
		setDiskReadOnly(page, disk.readOnly);
		if (missing && !accept && dialog.clickedButton() == dialog.button(QMessageBox::No))
		{
			if (auto *peer = peerIn(page, otherView(tabsFor(page))))
				removePage(peer);
			removePage(page);
			normalizeViews();
			activatePage(currentDocument());
			QTimer::singleShot(0, this, [this] { queueFileCheck(); });
			return;
		}
	}
	const auto mode = NppFileDetection::goToEnd(_preferences) ? ReloadMode::GoToEnd : ReloadMode::KeepPosition;
	if (!missing && accept && reloadDocument(page, disk, mode))
		return;
	// Retain the editor contents (and undo history), including when decoding the new file failed.
	if (page->doc->unavailable)
	{
		page->doc->declinedReturn = observed.isEmpty() ? revision(path, disk) : observed;
		return;
	}
	page->doc->acknowledgedChange = observed.isEmpty() ? revision(path, disk) : observed;
	page->doc->needsBackup = true;
	updateCaption(page, true);
	updateSaveActions();
	queueSnapshot();
}

void PreviewWindow::updateSaveActions()
{
	const auto *current = currentDocument();
	const bool available = current && !current->doc->unavailable;
	_menus.command(IDM_FILE_RELOAD)->setEnabled(current && current->doc->source == Source::File && (available || current->doc->availableForReload));
	for (int id : {IDM_FILE_SAVEAS, IDM_FILE_SAVECOPYAS, IDM_FILE_RENAME})
		_menus.command(id)->setEnabled(available);
	bool dirty = current && current->isDirty();
	_saveAction->setEnabled(dirty);
	if (!dirty)
		for (auto *page : uniqueDocuments())
			if ((dirty = page->isDirty()))
				break;
	_saveAllAction->setEnabled(dirty);
	// The dirty/untitled boundaries of the instance-transfer and browser
	// commands live in updateReadOnlyActions; a save-point flip is exactly
	// the moment they can change (Notepad_plus.cpp checkDocState).
	if (current)
		updateReadOnlyActions(const_cast<DocumentPage *>(current));
}

QWidget *PreviewWindow::multiEditingPage(QWidget *parent)
{
	// IDD_PREFERENCE_SUB_EDITING2 of the original: the Multi-Editing group,
	// the EOL (CRLF) representation group and the Non-Printing Characters
	// group. Every control applies live — the NPPM_INTERNAL_SETMULTISELECTION/
	// CRLFFORMCHANGED/SETNPC/NPCFORMCHANGED broadcasts of the original.
	auto *page = new QWidget(parent);
	auto *layout = new QVBoxLayout(page);
	const auto caption = [](int id) { return NppUiLanguage::dialog("Preference/Scintillas2", id); };
	const auto tip = [](const char *id, const QString &fallback) { return NppUiLanguage::misc(id, fallback); };
	auto *group = new QGroupBox(caption(IDC_GB_STATIC_MULTIEDITING), page);
	auto *options = new QGridLayout(group);
	auto *multi = new QCheckBox(caption(IDC_CHECK_MULTISELECTION), group);
	auto *column = new QCheckBox(caption(IDC_CHECK_COLUMN2MULTIEDITING), group);
	multi->setObjectName("multiEdit");
	column->setObjectName("columnToMultiEdit");
	multi->setChecked(_preferences.value(multiSelectionKey, true).toBool());
	column->setEnabled(multi->isChecked());
	column->setChecked(multi->isChecked() && _preferences.value(columnToMultiEditKey, true).toBool());
	options->setColumnMinimumWidth(0, 16);
	options->addWidget(multi, 0, 0, 1, 2);
	options->addWidget(column, 1, 1);
	layout->addWidget(group);

	// --- EOL (CRLF): two exclusive radios plus the custom-colour checkbox,
	// mapping onto the four upstream eolMode values exactly like the dialog. ---
	auto *eolGroup = new QGroupBox(caption(IDC_GB_STATIC_CRLF), page);
	auto *eolLayout = new QGridLayout(eolGroup);
	auto *eolDefault = new QRadioButton(caption(IDC_RADIO_ROUNDCORNER_CRLF), eolGroup);
	auto *eolPlain = new QRadioButton(caption(IDC_RADIO_PLAINTEXT_CRLF), eolGroup);
	auto *eolColour = new QCheckBox(caption(IDC_CHECK_WITHCUSTOMCOLOR_CRLF), eolGroup);
	auto *eolLaunch = new QPushButton(QStringLiteral("..."), eolGroup);
	eolDefault->setObjectName("eolDefault");
	eolPlain->setObjectName("eolPlain");
	eolColour->setObjectName("eolCustomColor");
	eolLaunch->setObjectName("eolLaunchStyleConf");
	eolLaunch->setFixedWidth(28);
	eolLaunch->setToolTip(tip("eol-custom-color-tip",
		QStringLiteral("Go to Style Configurator to change the default EOL custom color (\"EOL custom color\").")));
	eolLayout->addWidget(eolDefault, 0, 0, 1, 2);
	eolLayout->addWidget(eolPlain, 1, 0, 1, 2);
	eolLayout->addWidget(eolColour, 2, 0);
	eolLayout->addWidget(eolLaunch, 2, 1, Qt::AlignLeft);
	layout->addWidget(eolGroup);
	{
		const int mode = _preferences.value(ViewOptions::eolModeKey, 1).toInt();
		eolDefault->setChecked(mode == 1 || mode == 3);
		eolPlain->setChecked(mode == 0 || mode == 2);
		eolColour->setChecked(mode >= 2);
	}

	// --- Non-Printing Characters: the appearance radios with the note button,
	// the custom-colour checkbox with its own style-conf button, and the two
	// standalone checkboxes. ---
	auto *npcGroup = new QGroupBox(caption(IDC_GB_STATIC_NPC), page);
	auto *npcLayout = new QVBoxLayout(npcGroup);
	auto *appearanceGroup = new QGroupBox(caption(6260), npcGroup);
	auto *appearanceLayout = new QGridLayout(appearanceGroup);
	auto *npcAbbreviation = new QRadioButton(caption(IDC_RADIO_NPC_ABBREVIATION), appearanceGroup);
	auto *npcCodepoint = new QRadioButton(caption(IDC_RADIO_NPC_CODEPOINT), appearanceGroup);
	auto *npcNote = new QPushButton(QStringLiteral("?"), appearanceGroup);
	auto *npcColour = new QCheckBox(caption(IDC_CHECK_NPC_COLOR), appearanceGroup);
	auto *npcLaunch = new QPushButton(QStringLiteral("..."), appearanceGroup);
	npcAbbreviation->setObjectName("npcAbbreviation");
	npcCodepoint->setObjectName("npcCodepoint");
	npcNote->setObjectName("npcNote");
	npcColour->setObjectName("npcCustomColor");
	npcLaunch->setObjectName("npcLaunchStyleConf");
	npcNote->setFixedWidth(28);
	npcLaunch->setFixedWidth(28);
	npcNote->setToolTip(tip("npcNote-tip",
		QStringLiteral("Representation of selected \"non-ASCII\" whitespace and non-printing (control) characters.\n\nNOTE:\nUsing representation will disable character effects on text.\n\nFor the full list of selected whitespace and non-printing characters check User Manual.\n\nClick on this button to open website with User Manual.")));
	npcAbbreviation->setToolTip(tip("npcAbbreviation-tip",
		QStringLiteral("Abbreviation : name\nNBSP : no-break space\nZWSP : zero-width space\nZWNBSP : zero-width no-break space\n\nFor the full list check User Manual.\nClick on \"?\" button on right to open website with User Manual.")));
	npcCodepoint->setToolTip(tip("npcCodepoint-tip",
		QStringLiteral("Codepoint : name\nU+00A0 : no-break space\nU+200B : zero-width space\nU+FEFF : zero-width no-break space\n\nFor the full list check User Manual.\nClick on \"?\" button on right to open website with User Manual.")));
	npcLaunch->setToolTip(tip("npcCustomColor-tip",
		QStringLiteral("Go to Style Configurator to change the default custom color for selected whitespace and non-printing characters (\"Non-printing characters custom color\").")));
	appearanceLayout->addWidget(npcAbbreviation, 0, 0, 1, 2);
	appearanceLayout->addWidget(npcNote, 0, 2, Qt::AlignLeft);
	appearanceLayout->addWidget(npcCodepoint, 1, 0, 1, 3);
	appearanceLayout->addWidget(npcColour, 2, 0, 1, 2);
	appearanceLayout->addWidget(npcLaunch, 2, 2, Qt::AlignLeft);
	npcLayout->addWidget(appearanceGroup);
	auto *npcInclude = new QCheckBox(caption(IDC_CHECK_NPC_INCLUDECCUNIEOL), npcGroup);
	auto *npcNoInput = new QCheckBox(caption(IDC_CHECK_NPC_NOINPUTC0), npcGroup);
	npcInclude->setObjectName("npcIncludeCcUniEol");
	npcNoInput->setObjectName("npcNoInputC0");
	npcInclude->setToolTip(tip("npcIncludeCcUniEol-tip",
		QStringLiteral("Apply non-printing characters appearance settings to C0, C1 control and Unicode EOL (next line, line separator and paragraph separator) characters.")));
	npcLayout->addWidget(npcInclude);
	npcLayout->addWidget(npcNoInput);
	layout->addWidget(npcGroup);
	layout->addStretch();
	npcAbbreviation->setChecked(_preferences.value(ViewOptions::npcModeKey, 1).toInt() != 2);
	npcCodepoint->setChecked(_preferences.value(ViewOptions::npcModeKey, 1).toInt() == 2);
	npcColour->setChecked(_preferences.value(ViewOptions::npcCustomColorKey, false).toBool());
	npcInclude->setChecked(_preferences.value(ViewOptions::npcIncludeCcUniEolKey, false).toBool());
	npcNoInput->setChecked(_preferences.value(ViewOptions::npcNoInputC0Key, true).toBool());

	auto update = [this, multi, column] {
		const bool enabled = multi->isChecked();
		column->setEnabled(enabled);
		if (!enabled)
		{
			const QSignalBlocker blocker(column);
			column->setChecked(false);
		}
		_preferences.setValue(multiSelectionKey, enabled);
		_preferences.setValue(columnToMultiEditKey, column->isChecked());
		for (auto *editor : allPages())
			editor->setMultiEditing(enabled, column->isChecked());
	};
	connect(multi, &QCheckBox::toggled, page, update);
	connect(column, &QCheckBox::toggled, page, update);

	// The eolMode math of the original dialog: each control recomputes the
	// mode from the current radio+checkbox combination.
	auto updateEol = [this, eolDefault, eolColour] {
		int mode = eolDefault->isChecked() ? 1 : 0;
		if (eolColour->isChecked())
			mode = eolDefault->isChecked() ? 3 : 2;
		_preferences.setValue(ViewOptions::eolModeKey, mode);
		_viewOptions->refreshRepresentations();
	};
	connect(eolDefault, &QRadioButton::toggled, page, [updateEol](bool on) { if (on) updateEol(); });
	connect(eolPlain, &QRadioButton::toggled, page, [updateEol](bool on) { if (on) updateEol(); });
	connect(eolColour, &QCheckBox::toggled, page, [updateEol] { updateEol(); });
	connect(eolLaunch, &QPushButton::clicked, page, [this] { showStyleConfigurator(QStringLiteral("EOL custom color")); });

	connect(npcAbbreviation, &QRadioButton::toggled, page, [this](bool on) {
		if (!on)
			return;
		_preferences.setValue(ViewOptions::npcModeKey, 1);
		_viewOptions->refreshRepresentations();
	});
	connect(npcCodepoint, &QRadioButton::toggled, page, [this](bool on) {
		if (!on)
			return;
		_preferences.setValue(ViewOptions::npcModeKey, 2);
		_viewOptions->refreshRepresentations();
	});
	connect(npcNote, &QPushButton::clicked, page, [] {
		NppAbout::openUrl(QStringLiteral("https://npp-user-manual.org/docs/views/#show-symbol"));
	});
	connect(npcColour, &QCheckBox::toggled, page, [this](bool on) {
		_preferences.setValue(ViewOptions::npcCustomColorKey, on);
		_viewOptions->refreshRepresentations();
	});
	connect(npcLaunch, &QPushButton::clicked, page, [this] { showStyleConfigurator(QStringLiteral("Non-printing characters custom color")); });
	connect(npcInclude, &QCheckBox::toggled, page, [this](bool on) {
		_preferences.setValue(ViewOptions::npcIncludeCcUniEolKey, on);
		_viewOptions->refreshRepresentations();
	});
	connect(npcNoInput, &QCheckBox::toggled, page, [this](bool on) {
		_preferences.setValue(ViewOptions::npcNoInputC0Key, on);
		for (auto *editor : allPages())
			editor->blockInputC0 = on;
	});
	return page;
}

void PreviewWindow::applyStyleTheme()
{
	// WM_UPDATESCINTILLAS of the original: styling is reapplied in place to
	// both views and to the shared document map; document bytes, positions,
	// selections and undo history are never rewritten.
	for (auto *page : uniqueDocuments())
		setDocumentLanguage(page, page->doc->language, true);
	if (_documentMap)
		_documentMap->refreshTheme();
	// drawTabbarColoursFromStylerArray of the original: both tab bars pick up
	// the WidgetStyle colours of the new theme, and the cached swatch pixmaps
	// of the View menu are recomputed. The document list repaints the tab
	// colour of every row with the new banks.
	for (auto *colours : _tabColourStyles)
		colours->refreshTheme();
	if (_findDialog)
		_findDialog->applyStatusColour();
	queueDocumentListRefresh();
}

void PreviewWindow::captureSystemPalette()
{
	// The palette the desktop handed to the application BEFORE any override of
	// this feature. Later re-captures happen only when the arriving palette is
	// not the echo of our own write, so the restore never snapshots our own
	// dark colors. The property publishes it for the consumers that must read
	// the DESKTOP colors even while a tone override owns the application
	// palette — the system accent of the toolbar recoloring is one.
	_systemPalette = qApp->palette();
	_systemPaletteDark = _systemPalette.color(QPalette::Window).lightness() < 128;
	_lastAppliedPalette = _systemPalette;
	qApp->setProperty("nppSystemPalette", QVariant::fromValue(_systemPalette));
}

bool PreviewWindow::effectiveDarkMode() const
{
	return NppDarkMode::effectiveDark(_preferences, _systemPaletteDark);
}

// The theme file bound to a mode slot: the file NAME inside the themes bank
// exactly like the darkThemeName/lightThemeName attributes of the original —
// the empty light default means the plain stylers.xml, the dark default is
// DarkModeDefault.xml. Resolution order mirrors Store::themes: the user bank
// of the profile first, the read-only installation bank second.
QString PreviewWindow::darkModeThemePath(bool dark) const
{
	auto &store = NppStyleTheme::Store::instance();
	const QString name = _preferences.value(dark ? QLatin1String(NppDarkMode::darkThemeKey) : QLatin1String(NppDarkMode::lightThemeKey),
		dark ? QStringLiteral("DarkModeDefault.xml") : QString()).toString();
	if (name.isEmpty() || name.compare(QStringLiteral("stylers.xml"), Qt::CaseInsensitive) == 0)
	{
		if (QFileInfo::exists(store.userStylersPath()))
			return store.userStylersPath();
		return store.installedDefaultPath();
	}
	const QString user = store.userThemeDir() + QLatin1Char('/') + name;
	if (QFileInfo::exists(user))
		return user;
	return store.installedThemeDir() + QLatin1Char('/') + name;
}

// Style Configurator writes the active theme here through the very same
// apply callback: whichever mode is in effect OWNS the choice — the
// setThemeName slot logic of the original. A mode switch itself never lands
// here because the guard is up for the whole application of a mode.
void PreviewWindow::recordActiveThemeForMode(bool force)
{
	if (_darkModeGuard && !force)
		return;
	auto &store = NppStyleTheme::Store::instance();
	const QString path = store.active.path;
	QString name;
	if (path == store.userStylersPath() || path == store.installedDefaultPath())
		name.clear();
	else
		name = QFileInfo(path).fileName();
	if (name.isEmpty() || name.endsWith(QStringLiteral(".xml"), Qt::CaseInsensitive))
		_preferences.setValue(effectiveDarkMode() ? QLatin1String(NppDarkMode::darkThemeKey) : QLatin1String(NppDarkMode::lightThemeKey), name);
}

void PreviewWindow::applyDarkModeTheme(bool dark)
{
	// While the modal Style Configurator is open the active theme may be its
	// live preview — replacing it from a desktop palette flip would destroy
	// an unsaved user choice under their eyes (the editor silently reverted
	// to the slot theme while the dialog still showed the previewed one).
	// The reapplication is deferred and re-resolved after the dialog closes,
	// when Save or Cancel has settled what the theme state actually is.
	if (_styleConfiguratorModal)
	{
		_themeReapplyDeferred = true;
		return;
	}
	auto &store = NppStyleTheme::Store::instance();
	// Migration seeding of profiles that predate the page: neither slot was
	// ever written, but the user may already have a theme choice — the slot
	// of the mode in effect inherits it once instead of snapping back to the
	// factory theme at the first switch. The other slot keeps its factory
	// default exactly like the original's empty attributes do.
	const bool hasDark = _preferences.contains(QLatin1String(NppDarkMode::darkThemeKey));
	const bool hasLight = _preferences.contains(QLatin1String(NppDarkMode::lightThemeKey));
	if (!hasDark && !hasLight)
		recordActiveThemeForMode(true);
	const QString path = darkModeThemePath(dark);
	if (path == store.active.path)
		return;
	NppStyleTheme::Theme loaded;
	if (NppStyleTheme::loadFile(path, loaded))
	{
		store.replaceActive(loaded);
		// The selection key follows the effective theme so a restart restores
		// exactly what the mode switch shows — the same file, no XML writes.
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		settings.setValue(QLatin1String(NppStyleTheme::settingsKey), path);
		settings.sync();
		applyStyleTheme();
	}
}

// refreshDarkMode of the original: a mode change is live, nothing restarts.
// The palette is the honest Qt half; the editor theme, the toolbar icon set
// and the per-mode slots follow the same switch. Data, undo, selection and
// sessions are never touched — the restyle is in place by construction.
// The resolution is a single target palette: the tone colors for an
// effective dark; for a light resolution the last palette the desktop itself
// owned — except a PINNED Light mode on a dark desktop, which is exactly the
// original's fixed light Windows colors: the style's standard palette stands
// in so the window is always readable, never a dark desktop palette the user
// explicitly pinned against. Follow never forces anything — following the
// desktop means taking whichever palette the desktop owns.
void PreviewWindow::applyDarkMode()
{
	if (_darkModeGuard)
		return;
	_darkModeGuard = true;
	const bool dark = effectiveDarkMode();
	// The live publication the paint-time consumers read: the REAL mode —
	// never a palette lightness heuristic, which a customized light tone in
	// an active dark mode deliberately breaks — the tone channels the tab
	// bar resolves per upstream getBackgroundColor/getTextColor/
	// getDarkerTextColor, and the hidden darkTabUseTheme advanced option.
	qApp->setProperty("nppEffectiveDark", dark);
	qApp->setProperty("nppDarkTabUseTheme", NppDarkMode::tabUseTheme(_preferences));
	QPalette target;
	if (dark)
	{
		const auto colors = NppDarkMode::effectiveColors(_preferences, NppDarkMode::tone(_preferences));
		qApp->setProperty("nppDarkToneBackground", static_cast<quint32>(colors.background & 0xFFFFFF));
		qApp->setProperty("nppDarkToneText", static_cast<quint32>(colors.text & 0xFFFFFF));
		qApp->setProperty("nppDarkToneDarkerText", static_cast<quint32>(colors.darkerText & 0xFFFFFF));
		target = NppDarkMode::darkPalette(colors);
		// The error surface channel: no Qt palette role exists for it, so the
		// one error feedback the port owns — the incremental search not-found
		// field — reads the effective colour through this application property.
		qApp->setProperty("nppDarkErrorBackground", QByteArray(QStringLiteral("#%1")
			.arg(colors.errorBackground & 0xFFFFFF, 6, 16, QLatin1Char('0')).toLatin1()));
		qApp->setProperty("nppDarkErrorText", QByteArray(QStringLiteral("#%1")
			.arg(colors.text & 0xFFFFFF, 6, 16, QLatin1Char('0')).toLatin1()));
		// The normal state of the same field is onCtlColorCtrl of the original:
		// the softer control background with the same tone text — published
		// for the very first show before any search has ever run.
		qApp->setProperty("nppDarkControlBackground", QByteArray(QStringLiteral("#%1")
			.arg(colors.softerBackground & 0xFFFFFF, 6, 16, QLatin1Char('0')).toLatin1()));
	}
	else
	{
		target = _systemPalette;
		if (NppDarkMode::mode(_preferences) == NppDarkMode::lightMode
			&& target.color(QPalette::Window).lightness() < 128 && qApp->style())
		{
			// The pinned Light of the original is a FIXED readable light —
			// never the dark desktop. The style's standard palette is the
			// first stand-in, but a dark Qt style answers a dark standard
			// palette (reproduced with a proxy style at the acceptance):
			// the color is verified before use and the explicit light table
			// is the final fallback — readability is guaranteed either way.
			target = qApp->style()->standardPalette();
			if (target.color(QPalette::Window).lightness() < 128)
				target = NppDarkMode::lightPalette();
		}
		qApp->setProperty("nppDarkErrorBackground", QByteArray());
		qApp->setProperty("nppDarkErrorText", QByteArray());
		qApp->setProperty("nppDarkControlBackground", QByteArray());
	}
	if (target != qApp->palette())
	{
		qApp->setPalette(target);
	}
	// The echo ledger: whatever this machinery last wrote — or the desktop
	// palette when nothing is written — is what a later palette change is
	// compared against. Anything else is the desktop itself. The ledger reads
	// the palette BACK after the write: Qt re-resolves every role the target
	// left implicit against the style's standard palette inside setPalette,
	// so the stored truth differs from the target object — comparing against
	// the target would misread every own echo as a desktop change.
	_lastAppliedPalette = qApp->palette();
	applyDarkModeTheme(dark);
	// A mode flip with the SAME theme file in both slots never reaches
	// applyStyleTheme, yet the mode owns half of the widget colours: the
	// tab banks and stripes re-resolve at paint time, but the cached View
	// menu swatches and the already written find status are frozen copies
	// — refresh them here, without any new search or document rewriting.
	for (auto *colours : _tabColourStyles)
		colours->refreshTheme();
	// The close/pin buttons key their icon set, their 16/11 pixel size and the
	// inter-button gap on the real mode (NppDarkMode::isEnabled() of TabBar.cpp)
	// — a flip keeping the very same palette sends no PaletteChange, so the
	// rebuild is explicit here. The click handlers survive the reinstall.
	for (auto *view : _views)
		if (view)
			view->reinstallAllButtons();
	if (_findDialog)
		_findDialog->applyStatusColour();
	applyToolBarVisuals(true);
	refreshOpenDarkModePage();
	if (_incrementalFind)
		_incrementalFind->refreshErrorTint();
	_darkModeGuard = false;
}

// Palette re-resolution, mode-agnostic. The Linux channel reality: the style
// hints report a color scheme only where the platform integration supports
// it — under the generic theme and several minimal desktops the answer is
// always Unknown, and the palette IS the only observable signal. Every
// palette change is deferred one event turn and coalesced — re-entering
// palette writes inside the platform theme's own notification is exactly the
// recursion the original avoids with isFromBtn, and a storm of changes
// resolves once with the final state. The echo ledger decides: an arriving
// palette equal to what this machinery last applied is its own echo and is
// ignored; anything else is the desktop itself — it is captured as the
// restore target AND the darkness heuristic in EVERY mode, so a pinned mode
// never follows the desktop (the pin is re-applied over the arriving
// palette) yet a later switch to Follow still returns the ACTUAL current
// desktop palette rather than a stale startup snapshot.
void PreviewWindow::queueDarkModeReapply()
{
	if (_darkModeGuard || _darkModeReapplyPending)
		return;
	_darkModeReapplyPending = true;
	QTimer::singleShot(0, this, [this] {
		_darkModeReapplyPending = false;
		const QPalette current = qApp->palette();
		if (current != _lastAppliedPalette)
		{
			_systemPalette = current;
			_systemPaletteDark = current.color(QPalette::Window).lightness() < 128;
			qApp->setProperty("nppSystemPalette", QVariant::fromValue(_systemPalette));
		}
		applyDarkMode();
	});
}

QString PreviewWindow::contextMenuPath() const
{
	return QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/contextMenu.xml");
}

void PreviewWindow::loadEditorContextMenu()
{
	const QString path = contextMenuPath();
	NppContextMenu::ensureUserFile(path);
	_editorContextMenu = NppContextMenu::load(path);
	_editorContextMenuLoaded = true;
}

void PreviewWindow::openEditorContextMenuForEditing()
{
	QMessageBox::information(this, NppUiLanguage::message("ContextMenuXmlEditWarning", "title"),
		NppUiLanguage::message("ContextMenuXmlEditWarning", "message"));
	const QString path = contextMenuPath();
	if (!NppContextMenu::ensureUserFile(path))
		return;
	openPaths({path});
	if (auto *page = findFile(QFileInfo(path).absoluteFilePath()))
		activatePage(page);
}

static bool pasteClipboardEmpty();

void PreviewWindow::fillEditorContextMenu(DocumentPage *editor, QMenu *menu)
{
	if (!_editorContextMenuLoaded)
		loadEditorContextMenu();
	if (currentDocument() == editor)
	{
		updateReadOnlyActions(editor);
		updateEditActions();
	}
	const auto plainActionText = [](QAction *action) {
		return NppUiLanguage::plainCaption(action->text().section(u'\t', 0, 0));
	};
	const auto pluginAction = [&](const QString &entry, const QString &command) -> QAction * {
		for (const auto &plugin : std::as_const(_pluginCommands))
		{
			auto *action = plugin.action;
			auto *parentMenu = action ? qobject_cast<QMenu *>(action->parent()) : nullptr;
			if (parentMenu && parentMenu->title().compare(entry, Qt::CaseInsensitive) == 0
				&& plainActionText(action).compare(command, Qt::CaseInsensitive) == 0)
				return action;
		}
		return nullptr;
	};
	const auto enabledFor = [&](int id, QAction *source) {
		if (!source || !source->isEnabled())
			return false;
		const bool writable = !editor->send(SCI_GETREADONLY);
		const bool selected = !editor->send(SCI_GETSELECTIONEMPTY);
		switch (id)
		{
			case IDM_EDIT_UNDO: return writable && editor->send(SCI_CANUNDO);
			case IDM_EDIT_REDO: return writable && editor->send(SCI_CANREDO);
			case IDM_EDIT_CUT:
			case IDM_EDIT_DELETE: return writable && (selected || (id == IDM_EDIT_CUT && NppEditing::lineCopyCutWithoutSelection(_preferences)));
			case IDM_EDIT_COPY: return selected || NppEditing::lineCopyCutWithoutSelection(_preferences);
			case IDM_EDIT_PASTE: return writable && editor->send(SCI_CANPASTE);
		}
		return true;
	};

	const auto fallbackNativeMenu = [&] {
		// ScintillaBase::ContextMenu — the menu the original keeps when there is
		// no usable custom model (including a malformed contextMenu.xml).
		// Scintilla hardcodes these popup captions in English rather than using the
		// application menu catalog (ScintillaBase::ContextMenu).
		const struct { int id; unsigned message; const char *label; bool separator; } entries[] = {
			{IDM_EDIT_UNDO, SCI_UNDO, "Undo", false}, {IDM_EDIT_REDO, SCI_REDO, "Redo", false}, {0, 0, "", true},
			{IDM_EDIT_CUT, SCI_CUT, "Cut", false}, {IDM_EDIT_COPY, SCI_COPY, "Copy", false}, {IDM_EDIT_PASTE, SCI_PASTE, "Paste", false},
			{IDM_EDIT_DELETE, SCI_CLEAR, "Delete", false}, {0, 0, "", true}, {IDM_EDIT_SELECTALL, SCI_SELECTALL, "Select All", false},
		};
		const bool writable = !editor->send(SCI_GETREADONLY);
		const bool selected = !editor->send(SCI_GETSELECTIONEMPTY);
		for (const auto &entry : entries)
		{
			if (entry.separator)
			{
				menu->addSeparator();
				continue;
			}
			bool enabled = true;
			switch (entry.id)
			{
				case IDM_EDIT_UNDO: enabled = writable && editor->send(SCI_CANUNDO); break;
				case IDM_EDIT_REDO: enabled = writable && editor->send(SCI_CANREDO); break;
				case IDM_EDIT_CUT:
				case IDM_EDIT_DELETE: enabled = writable && (selected || (entry.id == IDM_EDIT_CUT && NppEditing::lineCopyCutWithoutSelection(_preferences))); break;
				case IDM_EDIT_COPY: enabled = selected || NppEditing::lineCopyCutWithoutSelection(_preferences); break;
				case IDM_EDIT_PASTE: enabled = writable && editor->send(SCI_CANPASTE); break;
			}
			if (auto *source = _menus.command(entry.id))
			{
				auto *action = menu->addAction(QString::fromLatin1(entry.label));
				action->setData(entry.id);
				action->setEnabled(enabled);
				connect(action, &QAction::triggered, menu, [this, editor, message = entry.message] {
				// Paste keeps the single-snapshot semantics of the main path —
				// the one place this menu must not send the raw engine message.
				if (message == SCI_PASTE)
				{
					pasteSnapshot(editor);
					return;
				}
				editor->send(message);
			});
			}
		}
	};
	if (!_editorContextMenu.valid)
	{
		fallbackNativeMenu();
		return;
	}

	struct ResolvedItem
	{
		const NppContextMenu::Item *item = nullptr;
		int id = -1;
		QAction *source = nullptr;
	};
	QVector<ResolvedItem> resolved;
	for (const auto &item : std::as_const(_editorContextMenu.items))
	{
		ResolvedItem entry{&item, item.id, nullptr};
		if (entry.id > 0)
			entry.source = _menus.command(entry.id);
		else if (!item.menuEntry.isEmpty())
		{
			entry.id = _menus.commandByMenuEntryItemName(item.menuEntry, item.menuItem);
			entry.source = entry.id > 0 ? _menus.command(entry.id) : nullptr;
		}
		else if (!item.pluginEntry.isEmpty())
			entry.source = pluginAction(item.pluginEntry, item.pluginCommand);
		if (entry.id == 0 || entry.source)
			resolved.append(entry);
	}
	if (resolved.isEmpty())
	{
		fallbackNativeMenu();
		return;
	}

	QMenu *folderMenu = nullptr;
	QString currentFolder;
	bool lastSeparator = false;
	for (int position = 0; position < resolved.size(); ++position)
	{
		const auto &entry = resolved[position];
		const auto &item = *entry.item;
		QMenu *parent = menu;
		if (item.folder.isEmpty())
		{
			currentFolder.clear();
			folderMenu = nullptr;
		}
		else if (item.folder != currentFolder)
		{
			currentFolder = item.folder;
			folderMenu = new QMenu(item.folder, menu);
			folderMenu->setObjectName(QStringLiteral("editorContextSubMenu"));
			menu->addMenu(folderMenu);
		}
		if (folderMenu)
			parent = folderMenu;

		if (entry.id == 0)
		{
			if (folderMenu)
			{
				parent->addSeparator();
				lastSeparator = false;
			}
			else if (position != 0 && position != resolved.size() - 1 && !lastSeparator)
			{
				menu->addSeparator();
				lastSeparator = true;
			}
			continue;
		}

		const QString label = item.displayAs.isEmpty() ? plainActionText(entry.source) : item.displayAs;
		auto *action = parent->addAction(label);
		action->setData(entry.id);
		action->setCheckable(entry.source->isCheckable());
		action->setChecked(entry.source->isChecked());
		action->setEnabled(enabledFor(entry.id, entry.source));
		connect(action, &QAction::triggered, menu, [source = entry.source] {
			if (source->isEnabled())
				source->trigger();
		});
		lastSeparator = false;
	}

}

void PreviewWindow::showStyleConfigurator(const QString &preselectGlobalStyle)
{
	// The preview is memory-only end to end: neither the override flags nor
	// the mode theme slot reach the profile before a successful Save & Close,
	// so a parallel instance never adopts a theme the user merely looked at.
	// The slot binding is written exactly once — when the dialog accepted a
	// real save; cancel and every refused save leave the profile untouched.
	const QPointer<QWidget> focusBefore = QApplication::focusWidget();
	NppStyleConfigurator::Dialog dialog(this, [this] { applyStyleTheme(); }, preselectGlobalStyle);
	_styleConfiguratorModal = true;
	const int result = dialog.exec();
	_styleConfiguratorModal = false;
	restoreFocusAfterDialog(focusBefore);
	if (result == QDialog::Accepted)
		recordActiveThemeForMode();
	// The desktop mode may have flipped while the dialog owned the theme
	// state. Re-resolve it now — against whatever Save or Cancel settled:
	// a saved theme is its mode slot already, a cancelled one reverts to the
	// pre-dialog state, and a real mode change applies on top of either.
	if (_themeReapplyDeferred)
	{
		_themeReapplyDeferred = false;
		applyDarkMode();
	}
}

// menuShouldBeHidden of the port: the bar is user-hidden by the preference
// exactly like NPPM_ISMENUHIDDEN of the original, and the special view modes
// hide it on top of that — fullscreen captures its own copy and post-it does
// the same, so while either mode owns the window the bar belongs to the mode.
bool PreviewWindow::menuShouldBeHidden() const
{
	return _preferences.value(hideMenuBarKey, false).toBool()
		|| _special.fullScreen || _special.postIt || _special.distractionFree;
}

void PreviewWindow::applyMenuVisibility()
{
	// Never re-show the bar while a special mode owns it: the mode restores
	// what it captured on exit, exactly like the original.
	if (_special.fullScreen || _special.postIt || _special.distractionFree)
		return;
	menuBar()->setVisible(!_preferences.value(hideMenuBarKey, false).toBool());
}

void PreviewWindow::applyStatusBarVisibility()
{
	if (_special.postIt)
		return;
	statusBar()->setVisible(!_preferences.value(hideStatusBarKey, false).toBool());
}

void PreviewWindow::applyRightShortcutsVisibility()
{
	// The corner widget carries the upstream right quick commands ＋ ▼ ✕.
	// Unlike the destructive RemoveMenu of the original — where bringing them
	// back inside the session was impossible and the original honestly asks
	// for a restart — the Qt corner widget hides and reappears live, and the
	// checkbox therefore restores the commands immediately in both directions.
	if (auto *corner = menuBar()->cornerWidget(Qt::TopRightCorner))
		corner->setVisible(!_preferences.value(hideRightShortcutsKey, false).toBool());
}

// NPPM_INTERNAL_CHANGETOOLBARCOLORABLESTATE of the original: the Standard
// icon set ships multicolour bitmaps nothing recolors, so the whole
// colorization half — both groups and every radio inside — disables; the
// picker button is enabled only for the Custom choice of a recolorable set.
void PreviewWindow::updateToolbarColorableState(QWidget *page)
{
	if (!page)
		return;
	const bool recolorable = toolBarVisuals(toolbarDarkMode()).iconSet != 4;
	const bool custom = toolBarVisuals(toolbarDarkMode()).color == 9;
	for (const char *name : {"toolbarColorizationGroup", "toolbarColorChoiceGroup"})
		if (auto *group = page->findChild<QGroupBox *>(QString::fromUtf8(name)))
			group->setEnabled(recolorable);
	if (auto *picker = page->findChild<QPushButton *>(QStringLiteral("toolbarCustomColorButton")))
		picker->setEnabled(recolorable && custom);
}

// The persisted visual configuration of the toolbar page: every value
// validated against the original's enum ranges, anything out of range is
// the factory default exactly like a missing GUIConfig attribute.
EditorToolBar::Visuals PreviewWindow::toolBarVisuals(bool dark) const
{
	// One slot of the pair: anything out of the original enum ranges is the
	// factory default of THAT mode, like a missing DarkMode attribute.
	EditorToolBar::Visuals visuals = dark ? EditorToolBar::Visuals::darkDefault() : EditorToolBar::Visuals::lightDefault();
	const int set = _preferences.value(dark ? darkToolBarIconSetKey : lightToolBarIconSetKey, visuals.iconSet).toInt();
	visuals.iconSet = set >= 0 && set <= 4 ? set : (dark ? 0 : 4);
	visuals.mono = _preferences.value(dark ? darkToolBarMonoKey : lightToolBarMonoKey, false).toBool();
	const int color = _preferences.value(dark ? darkToolBarColorKey : lightToolBarColorKey, 0).toInt();
	visuals.color = color >= 0 && color <= 9 ? color : 0;
	visuals.customColor = static_cast<QRgb>(_preferences.value(dark ? darkToolBarCustomColorKey : lightToolBarCustomColorKey, 0).toLongLong()) & 0xFFFFFF;
	return visuals;
}

bool PreviewWindow::toolbarDarkMode() const
{
	return palette().color(QPalette::Window).lightness() < 128;
}

void PreviewWindow::applyToolBarVisuals(bool force)
{
	if (auto *bar = findChild<QToolBar *>(QStringLiteral("editorToolBar")))
		static_cast<EditorToolBar *>(bar)->applyVisuals(toolBarVisuals(false), toolBarVisuals(true), force);
}

void PreviewWindow::applyToolBarVisibility()
{
	// Same ownership rule as the menu: while a special mode hides the chrome
	// the bar belongs to the mode, and the exit restore reads the CURRENT
	// configured visibility instead of a stale entry capture.
	if (_special.fullScreen || _special.postIt || _special.distractionFree)
		return;
	if (auto *bar = findChild<QToolBar *>(QStringLiteral("editorToolBar")))
		bar->setVisible(!_preferences.value(hideToolBarKey, false).toBool());
}

// The transient half of WM_ENTERMENULOOP/WM_EXITMENULOOP: activation shows
// the bar when it is hidden and opens the first menu exactly where the bar
// item sits, so arrow keys, mnemonics and the mouse all work in the real
// menu tree. When the menu interaction ends with no popup left, the bar
// returns to the hidden state the configuration asks for.
// True when the widget belongs to the menu loop of the main menu bar: a root
// menu of the bar or a submenu chain hanging off one. Alien popups — context
// menus, completers, anything else — are not the loop.
bool PreviewWindow::isMenuLoopPopup(QWidget *widget) const
{
	for (auto *menu = qobject_cast<QMenu *>(widget); menu; )
	{
		for (auto *action : menuBar()->actions())
			if (action->menu() == menu)
				return true;
		auto *parentMenu = qobject_cast<QMenu *>(menu->parentWidget());
		if (parentMenu == menu)
			break;
		menu = parentMenu;
	}
	return false;
}

// Left/Right navigation swaps one popup for the next inside the same loop,
// so the end-of-loop watcher follows the CURRENT root menu instead of the
// one the loop started with: only a genuinely empty popup state after the
// event turn means the loop exited — selection, Escape or a click outside
// alike. Exactly one watcher at a time: repeated activations replace it.
void PreviewWindow::watchLoopMenu(QMenu *menu)
{
	if (_transientHideWatch)
		disconnect(_transientHideWatch);
	_transientHideWatch = connect(menu, &QMenu::aboutToHide, this, [this] {
		QTimer::singleShot(0, this, [this] {
			if (!QApplication::activePopupWidget())
				endTransientMenu();
		});
	});
}

void PreviewWindow::menuAccessKey(bool f10)
{
	if (!isVisible() || menuBar()->actions().isEmpty())
		return;
	// The key belongs to whoever owns the input now: a modal dialog — the
	// unsaved-changes warning above all — keeps its keyboard focus exactly
	// like the original, where a modal dialog box swallows the menu loop
	// activation whole. The same goes for an alien popup: the menu access key
	// never interrupts a context menu or another application's grab.
	if (QApplication::activeModalWidget())
		return;
	if (auto *alien = QApplication::activePopupWidget(); alien && !isMenuLoopPopup(alien))
		return;
	// A user-assigned F10 belongs to its command exactly like an accelerator
	// of the original winning over the menu activation. Menu command bindings
	// live on the actions themselves; Scintilla-only bindings live in the
	// Scintilla key table of the port, where the VK form of F10 is 0x79 —
	// either collision means the menu stays closed and the key reaches its
	// real owner exactly once.
	if (f10)
	{
		for (auto *action : findChildren<QAction *>())
			if (action->isEnabled() && action->shortcuts().contains(QKeySequence(Qt::Key_F10)))
				return;
		for (const auto &command : std::as_const(_scintillaCommands))
			for (const auto &stroke : command.keys)
				if (stroke.key == 0x79 && !stroke.ctrl && !stroke.alt && !stroke.shift)
					return;
	}
	auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
	if (popup)
	{
		// A second F10 inside the menu loop is the original's exit key. The
		// active popup may be a SUBMENU deep in the chain while the user
		// expectation — and the original's menu loop end — is the whole loop:
		// close the root menu of the chain, the children hide with it and the
		// aboutToHide chain returns the bar to its state and the focus to the
		// editor.
		while (auto *parent = qobject_cast<QMenu *>(popup->parentWidget()))
			if (isMenuLoopPopup(parent))
				popup = parent;
			else
				break;
		popup->close();
		return;
	}
	const bool wasHidden = menuBar()->isHidden();
	if (wasHidden)
	{
		_menuTransient = true;
		menuBar()->show();
	}
	auto *first = menuBar()->actions().constFirst();
	auto *menu = first ? first->menu() : nullptr;
	if (!menu)
	{
		endTransientMenu();
		return;
	}
	watchLoopMenu(menu);
	// The popup opens on the next event turn: a just-reshown bar has no valid
	// item geometry inside the key press itself, and a popup positioned from a
	// stale rectangle is dismissed by the platform before it ever appears. The
	// refusal conditions are re-checked at fire time — a modal warning or an
	// alien popup that appeared in between keeps the keyboard untouched.
	QTimer::singleShot(0, this, [this, menu, first] {
		if (menuBar()->isHidden() || !menuBar()->actions().contains(first)
			|| QApplication::activeModalWidget()
			|| (QApplication::activePopupWidget() && !isMenuLoopPopup(QApplication::activePopupWidget())))
			return;
		menu->popup(menuBar()->mapToGlobal(menuBar()->actionGeometry(first).bottomLeft()));
	});
}

// Left/Right at the root level of the menu loop hops to the neighbouring root
// menu exactly like the Windows menu bar of the original. Qt leaves popups
// opened without the bar itself isolated, so the hop is done here: it applies
// only when exactly one visible menu exists and it is a ROOT menu of the bar
// (a submenu chain open anywhere means the keys belong to Qt's own submenu
// navigation), and Right on an item with a closed submenu still opens that
// submenu first — the original's order.
bool PreviewWindow::menuHop(int key)
{
	if (key != Qt::Key_Left && key != Qt::Key_Right)
		return false;
	QMenu *visible = nullptr;
	int count = 0;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *menu = qobject_cast<QMenu *>(widget); menu && menu->isVisible() && !menu->isHidden())
		{
			++count;
			visible = menu;
		}
	if (count != 1 || !visible)
		return false;
	QAction *current = nullptr;
	const auto actions = menuBar()->actions();
	for (auto *action : actions)
		if (action->menu() == visible)
		{
			current = action;
			break;
		}
	if (!current)
		return false;
	if (key == Qt::Key_Right)
		if (auto *item = visible->activeAction(); item && item->menu())
			return false; // Qt opens the submenu, exactly like the original
	const int index = actions.indexOf(current);
	const int neighbour = (index + (key == Qt::Key_Right ? 1 : -1) + actions.size()) % actions.size();
	auto *target = actions.at(neighbour);
	auto *menu = target ? target->menu() : nullptr;
	if (!menu)
		return false;
	visible->close();
	menu->popup(menuBar()->mapToGlobal(menuBar()->actionGeometry(target).bottomLeft()));
	watchLoopMenu(menu);
	return true;
}

void PreviewWindow::endTransientMenu()
{
	if (!_menuTransient)
		return;
	_menuTransient = false;
	if (menuShouldBeHidden())
		menuBar()->hide();
	// WM_EXITMENULOOP of the original returns the input focus to the editing
	// view — the hidden bar must never keep it.
	if (!QApplication::activeModalWidget() && !QApplication::activePopupWidget())
		if (auto *page = currentDocument())
			page->setFocus();
}

// Live enablement of an OPEN Dark Mode page: the original's enablement
// answers the effective mode whenever it changes — including a follow-system
// desktop flip happening underneath the open dialog. The port writes through
// immediately, so the effective state IS the selection state; the controls
// are found by their object names in whichever top-level dialog hosts them.
void PreviewWindow::refreshOpenDarkModePage()
{
	for (auto *top : QApplication::topLevelWidgets())
	{
		auto *first = top->findChild<QRadioButton *>(QStringLiteral("darkModeTone0"));
		if (!first)
			continue;
		const bool darkChosen = effectiveDarkMode();
		const bool customizedActive = darkChosen && NppDarkMode::tone(_preferences) == NppDarkMode::customizedTone;
		for (int tone = 0; tone <= 6; ++tone)
			if (auto *radio = top->findChild<QRadioButton *>(QStringLiteral("darkModeTone%1").arg(tone)))
				radio->setEnabled(darkChosen);
		if (auto *radio = top->findChild<QRadioButton *>(QStringLiteral("darkModeToneCustomized")))
			radio->setEnabled(darkChosen);
		for (int index = 1; index <= 12; ++index)
		{
			if (auto *picker = top->findChild<QPushButton *>(QStringLiteral("darkModeColor%1").arg(index)))
				picker->setEnabled(customizedActive);
			if (auto *label = top->findChild<QLabel *>(QStringLiteral("darkModeColorLabel%1").arg(index)))
				label->setEnabled(customizedActive);
		}
		if (auto *reset = top->findChild<QToolButton *>(QStringLiteral("darkModeReset")))
			reset->setEnabled(customizedActive);
	}
}

// IDD_PREFERENCE_SUB_DARKMODE of the original, live in both directions like
// every other page of the port. Layout follows preference.rc: the mode triad
// on top, the Tones group below with the seven tone radios in the first
// column, Customized heading the second, the twelve colour rows in their
// three rc columns and the Reset split button bottom right. Every control
// writes through immediately and applies without a restart.
QWidget *PreviewWindow::buildDarkModePreferencesPage(QWidget *parent)
{
	auto *page = new QWidget(parent);
	auto *layout = new QVBoxLayout(page);
	const auto catalogText = [](int id, const QString &fallback = QString()) {
		return NppUiLanguage::dialog("Preference/DarkMode", id, fallback);
	};
	const int currentMode = NppDarkMode::mode(_preferences);
	auto *lightRadio = new QRadioButton(catalogText(IDC_RADIO_DARKMODE_LIGHTMODE, QStringLiteral("Light mode")), page);
	lightRadio->setObjectName(QStringLiteral("darkModeLight"));
	auto *darkRadio = new QRadioButton(catalogText(IDC_RADIO_DARKMODE_DARKMODE, QStringLiteral("Dark mode")), page);
	darkRadio->setObjectName(QStringLiteral("darkModeDark"));
	// IDC_RADIO_DARKMODE_FOLLOWWINDOWS rebound to the Linux desktop: the text
	// is the catalog's own, only the Windows binding in it is adapted.
	QString followText = catalogText(IDC_RADIO_DARKMODE_FOLLOWWINDOWS, QStringLiteral("Follow system"));
	followText.replace(QStringLiteral("Windows"), QStringLiteral("system"));
	auto *followRadio = new QRadioButton(followText, page);
	followRadio->setObjectName(QStringLiteral("darkModeFollow"));
	layout->addWidget(lightRadio);
	layout->addWidget(darkRadio);
	layout->addWidget(followRadio);

	auto *tones = new QGroupBox(catalogText(IDC_DARKMODE_TONES_GB_STATIC, QStringLiteral("Tones")), page);
	tones->setObjectName(QStringLiteral("darkModeTonesGroup"));
	auto *tonesGrid = new QGridLayout(tones);
	struct ToneRow { int tone; int id; const char *fallback; };
	static const ToneRow toneRows[] = {
		{NppDarkMode::blackTone,  7102, "Black"}, {NppDarkMode::redTone,   7103, "Red"},
		{NppDarkMode::greenTone, 7104, "Green"}, {NppDarkMode::blueTone,  7105, "Blue"},
		{NppDarkMode::purpleTone, 7107, "Purple"}, {NppDarkMode::cyanTone, 7108, "Cyan"},
		{NppDarkMode::oliveTone, 7109, "Olive"}
	};
	QList<QRadioButton *> toneRadios;
	int row = 0;
	for (const auto &entry : toneRows)
	{
		auto *radio = new QRadioButton(catalogText(entry.id, QString::fromLatin1(entry.fallback)), tones);
		radio->setObjectName(QStringLiteral("darkModeTone%1").arg(entry.tone));
		radio->setProperty("tone", entry.tone);
		tonesGrid->addWidget(radio, row, 0);
		toneRadios.append(radio);
		++row;
	}
	auto *customized = new QRadioButton(catalogText(IDC_RADIO_DARKMODE_CUSTOMIZED, QStringLiteral("Customized")), tones);
	customized->setObjectName(QStringLiteral("darkModeToneCustomized"));
	customized->setProperty("tone", NppDarkMode::customizedTone);
	tonesGrid->addWidget(customized, 0, 1);
	toneRadios.append(customized);

	// The twelve customized colours in the exact rc columns: content/hot/
	// control/dialog/error in the first, text/darker/disabled/link in the
	// second, the edge trio in the third. Every row is a label — catalog
	// text by the static id — with its colour swatch to the LEFT of the
	// label, mirroring move2CtrlLeft of the original.
	struct ColorRow { int labelId; int colorField; const char *fallback; };
	static const ColorRow colorRows[] = {
		{7116, 0, "Content background"}, {7117, 2, "Hot track item"}, {7118, 1, "Control background"},
		{7119, 3, "Dialog background"}, {7120, 4, "Error"},
		{7121, 5, "Text"}, {7122, 6, "Darker text"}, {7123, 7, "Disabled text"}, {7125, 8, "Link"},
		{7124, 9, "Edge"}, {7126, 10, "Edge highlight"}, {7127, 11, "Edge disabled"}
	};
	// colorField indexes into the Colors struct in the customKeys order:
	// 0 background, 1 softer, 2 hot, 3 pure, 4 error, 5 text, 6 darker,
	// 7 disabled, 8 link, 9 edge, 10 hotEdge, 11 disabledEdge.
	QList<QPushButton *> pickers(12);
	QList<QLabel *> colorLabels;
	static const int columnOf[] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2};
	static const int rowOf[] =    {0, 1, 2, 3, 4, 0, 1, 2, 3, 0, 1, 2};
	for (int index = 0; index < 12; ++index)
	{
		const auto &entry = colorRows[index];
		auto *rowWidget = new QWidget(tones);
		auto *rowLayout = new QHBoxLayout(rowWidget);
		rowLayout->setContentsMargins(0, 0, 0, 0);
		auto *swatch = new QPushButton(rowWidget);
		swatch->setObjectName(QStringLiteral("darkModeColor%1").arg(index + 1));
		swatch->setProperty("colorField", entry.colorField);
		swatch->setFixedSize(25, 25);
		auto *label = new QLabel(catalogText(entry.labelId, QString::fromLatin1(entry.fallback)), rowWidget);
		label->setObjectName(QStringLiteral("darkModeColorLabel%1").arg(index + 1));
		label->setBuddy(swatch);
		rowLayout->addWidget(swatch);
		rowLayout->addWidget(label, 1);
		tonesGrid->addWidget(rowWidget, 1 + rowOf[index], 1 + columnOf[index]);
		pickers[entry.colorField] = swatch;
		colorLabels.append(label);
	}
	// IDD_CUSTOMIZED_RESET_BUTTON — BS_SPLITBUTTON: the main press resets to
	// the black defaults, the dropdown offers every other tone. Qt's split
	// button is the MenuButtonPopup tool button: default action is the press,
	// the arrow opens the very same seven-entry menu of the original.
	auto *reset = new QToolButton(tones);
	reset->setObjectName(QStringLiteral("darkModeReset"));
	reset->setText(catalogText(IDD_CUSTOMIZED_RESET_BUTTON, QStringLiteral("Reset")));
	reset->setPopupMode(QToolButton::MenuButtonPopup);
	auto *resetMenu = new QMenu(reset);
	reset->setMenu(resetMenu);
	QList<QAction *> resetActions;
	for (const auto &entry : toneRows)
	{
		auto *action = resetMenu->addAction(catalogText(entry.id, QString::fromLatin1(entry.fallback)));
		action->setProperty("tone", entry.tone);
		resetActions.append(action);
	}
	tonesGrid->addWidget(reset, 6, 3, Qt::AlignRight | Qt::AlignBottom);
	layout->addWidget(tones);
	layout->addStretch();

	// enableCustomizedColorCtrls + the tones enablement of the original:
	// tones answer only to an effective dark mode — the Dark radio or Follow
	// on a dark desktop — and the customized half additionally needs the
	// Customized tone itself. Swatches always show the real stored colour.
	const auto customValues = [this] {
		const auto colors = NppDarkMode::customColors(_preferences);
		return QList<int>{colors.background, colors.softerBackground, colors.hotBackground, colors.pureBackground,
			colors.errorBackground, colors.text, colors.darkerText, colors.disabledText, colors.linkText,
			colors.edge, colors.hotEdge, colors.disabledEdge};
	};
	const auto refreshSwatches = [this, pickers, customValues] {
		const auto values = customValues();
		for (int field = 0; field < 12; ++field)
			if (pickers[field])
				pickers[field]->setStyleSheet(QStringLiteral("background-color: #%1").arg(values[field] & 0xFFFFFF, 6, 16, QLatin1Char('0')));
	};
	const auto refreshEnablement = [this, toneRadios, pickers, colorLabels, reset] {
		const bool darkChosen = NppDarkMode::mode(_preferences) == NppDarkMode::darkMode
			|| (NppDarkMode::mode(_preferences) == NppDarkMode::followSystem && NppDarkMode::systemDark(_systemPaletteDark));
		const bool customizedActive = darkChosen && NppDarkMode::tone(_preferences) == NppDarkMode::customizedTone;
		for (auto *radio : toneRadios)
			radio->setEnabled(darkChosen);
		for (auto *picker : pickers)
			if (picker)
				picker->setEnabled(customizedActive);
		for (auto *label : colorLabels)
			label->setEnabled(customizedActive);
		reset->setEnabled(customizedActive);
	};
	{
		const QSignalBlocker blockLight(lightRadio), blockDark(darkRadio), blockFollow(followRadio);
		lightRadio->setChecked(currentMode == NppDarkMode::lightMode);
		darkRadio->setChecked(currentMode == NppDarkMode::darkMode);
		followRadio->setChecked(currentMode == NppDarkMode::followSystem);
		const int activeTone = NppDarkMode::tone(_preferences);
		for (auto *radio : toneRadios)
		{
			const QSignalBlocker block(radio);
			radio->setChecked(radio->property("tone").toInt() == activeTone);
		}
	}
	refreshSwatches();
	refreshEnablement();

	const auto applyAndRefresh = [this, refreshSwatches, refreshEnablement] {
		applyDarkMode();
		refreshSwatches();
		refreshEnablement();
	};
	connect(lightRadio, &QRadioButton::toggled, page, [this, applyAndRefresh](bool checked) {
		if (!checked)
			return;
		_preferences.setValue(QLatin1String(NppDarkMode::modeKey), NppDarkMode::lightMode);
		applyAndRefresh();
	});
	connect(darkRadio, &QRadioButton::toggled, page, [this, applyAndRefresh](bool checked) {
		if (!checked)
			return;
		_preferences.setValue(QLatin1String(NppDarkMode::modeKey), NppDarkMode::darkMode);
		applyAndRefresh();
	});
	connect(followRadio, &QRadioButton::toggled, page, [this, applyAndRefresh](bool checked) {
		if (!checked)
			return;
		_preferences.setValue(QLatin1String(NppDarkMode::modeKey), NppDarkMode::followSystem);
		applyAndRefresh();
	});
	for (auto *radio : toneRadios)
		connect(radio, &QRadioButton::toggled, page, [this, radio, applyAndRefresh](bool checked) {
			if (!checked)
				return;
			// preferenceDlg.cpp:2875 of the original: the tone write does set
			// _isEnabled = true — but it never clears the Follow selection,
			// and since the radios disable outside an effective dark the
			// enable-forcing is unreachable in practice. The port's single
			// mode enum needs no such write: the mode selection — follow
			// included — survives the tone change, which is applied live in
			// the same event turn.
			_preferences.setValue(QLatin1String(NppDarkMode::toneKey), radio->property("tone").toInt());
			applyAndRefresh();
		});
	for (auto *picker : pickers)
	{
		if (!picker)
			continue;
		connect(picker, &QPushButton::clicked, page, [this, picker, applyAndRefresh] {
			const int field = picker->property("colorField").toInt();
			const auto colors = NppDarkMode::customColors(_preferences);
			const QList<int> values{colors.background, colors.softerBackground, colors.hotBackground, colors.pureBackground,
				colors.errorBackground, colors.text, colors.darkerText, colors.disabledText, colors.linkText,
				colors.edge, colors.hotEdge, colors.disabledEdge};
			const QColor initial = NppDarkMode::rgb(values[field]);
			// The ColourPicker of the original: OK applies at once, Cancel
			// leaves everything exactly as it was.
			const QColor chosen = QColorDialog::getColor(initial, nullptr, {}, QColorDialog::DontUseNativeDialog);
			if (!chosen.isValid() || chosen == initial)
				return;
			auto updated = colors;
			const int rgb = static_cast<int>(chosen.rgb() & 0xFFFFFF);
			switch (field)
			{
				case 0: updated.background = rgb; break;
				case 1: updated.softerBackground = rgb; break;
				case 2: updated.hotBackground = rgb; break;
				case 3: updated.pureBackground = rgb; break;
				case 4: updated.errorBackground = rgb; break;
				case 5: updated.text = rgb; break;
				case 6: updated.darkerText = rgb; break;
				case 7: updated.disabledText = rgb; break;
				case 8: updated.linkText = rgb; break;
				case 9: updated.edge = rgb; break;
				case 10: updated.hotEdge = rgb; break;
				case 11: updated.disabledEdge = rgb; break;
			}
			NppDarkMode::writeCustomColors(_preferences, updated);
			applyAndRefresh();
		});
	}
	const auto resetToTone = [this, applyAndRefresh](int tone) {
		// IDD_CUSTOMIZED_RESET_BUTTON / IDD_DROPDOWN_RESET_* of the original:
		// the custom slot becomes the chosen tone's factory table — the tone
		// selection itself does not move.
		NppDarkMode::writeCustomColors(_preferences, NppDarkMode::defaultColors(tone));
		applyAndRefresh();
	};
	connect(reset, &QToolButton::clicked, page, [resetToTone] { resetToTone(NppDarkMode::blackTone); });
	for (auto *action : resetActions)
		connect(action, &QAction::triggered, page, [resetToTone, action] { resetToTone(action->property("tone").toInt()); });
	return page;
}

void PreviewWindow::addPreferencesMenu()
{
	onCommand(IDM_LANGSTYLE_CONFIG_DLG, [this] { showStyleConfigurator(); });
	onCommand(IDM_SETTING_IMPORTSTYLETHEMES, [this] { NppStyleConfigurator::importThemes(this); });
	onCommand(IDM_SETTING_EDITCONTEXTMENU, [this] { openEditorContextMenuForEditing(); });
	onCommand(IDM_SETTING_PREFERENCE, [this] {
		QDialog dialog(this);
		dialog.setWindowTitle(NppUiLanguage::attribute("Preference", "title", "Preferences"));
		auto *layout = new QGridLayout(&dialog);
		auto *categories = new QListWidget(&dialog);
		layout->addWidget(categories, 0, 0);
		auto *pages = new QStackedWidget(&dialog);
		auto *pageScroll = new PageScrollArea(&dialog);
		pageScroll->setObjectName(QStringLiteral("preferencesPageScroll"));
		pageScroll->setFrameShape(QFrame::NoFrame);
		pageScroll->setWidgetResizable(true);
		pageScroll->setWidget(pages);
		layout->addWidget(pageScroll, 0, 1);
		connect(categories, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
		auto *close = new QPushButton(&dialog);
		close->setObjectName(QStringLiteral("preferencesClose"));
		connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
		layout->addWidget(close, 1, 1, Qt::AlignRight);
		// changePreferenceDlgLang of the original: the dialog stays open and is
		// re-read in the new language in place. Only the content widgets are
		// recreated — categories/pages/close survive, so their connections are
		// never duplicated, and the current row is restored around the rebuild.
		// The original fixes the category list at design time with WS_HSCROLL
		// as the overflow fallback; a plain maximum width here let the grid
		// squeeze the list below readability once the wide right pages
		// demanded their minimum. Size the column from the widest localized
		// title instead — recomputed on every rebuild AND on every font change,
		// because the configured dialog font only arrives at polish time,
		// after the construction-time rebuild has measured the titles — so
		// live language switches, dialog fonts and scaled desktops stay
		// readable. Allowances cover the frame and the vertical scrollbar;
		// the available screen caps the width so tight desktops elide or
		// scroll horizontally rather than pushing the dialog off-screen.
		const auto fitCategoriesWidth = [categories] {
			int categoryWidth = categories->sizeHintForColumn(0) + categories->frameWidth() * 2
				+ categories->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, categories);
			if (const QScreen *screen = categories->screen())
				categoryWidth = qMin(categoryWidth, qMax(140, screen->availableGeometry().width() / 3));
			categories->setFixedWidth(categoryWidth);
		};
		auto *fontHook = new FontChangeHook(categories);
		fontHook->hook = fitCategoriesWidth;
		categories->installEventFilter(fontHook);
		std::function<void()> rebuild = [&] {
			const int row = categories->currentRow();
			while (auto *stale = pages->widget(0))
			{
				pages->removeWidget(stale);
				stale->deleteLater();
			}
			categories->clear();
			close->setText(NppUiLanguage::dialog("Preference", IDC_BUTTON_CLOSE));
			dialog.setWindowTitle(NppUiLanguage::attribute("Preference", "title", "Preferences"));
			for (const char *section : {"Preference/Global", "Preference/Toolbar", "Preference/Tabbar", "Preference/Scintillas", "Preference/Scintillas2", "Preference/DarkMode", "Preference/MarginsBorderEdge", "Preference/NewDoc", "Preference/DefaultDir", "Preference/RecentFilesHistory", "Preference/Language", "Preference/Indentation", "Preference/Highlighting",
				"Preference/Searching", "Preference/Backup", "Preference/MultiInstance", "Preference/Print", "Preference/AutoCompletion", "Preference/Delimiter", "Preference/Performance", "Preference/Cloud", "Preference/SearchEngine", "Preference/MISC"})
				categories->addItem(NppUiLanguage::attribute(section, "title"));
		auto *general = new QWidget(pages);
		auto *generalLayout = new QVBoxLayout(general);
		auto *languageLabel = new QLabel(NppUiLanguage::dialog("Preference/Global", IDC_LOCALIZATION_GB_STATIC), general);
		auto *languages = new QComboBox(general);
		languages->setObjectName("uiLanguage");
		languages->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		languages->setMinimumContentsLength(24);
		languageLabel->setBuddy(languages);
		languages->addItem(NppUiLanguage::port("preferences.system-language"), QString());
		const auto &catalog = NppUiLanguage::catalog();
		for (auto it = catalog.languages.begin(); it != catalog.languages.end(); ++it)
			languages->addItem(it.value().toObject().value("name").toString(), it.key());
		languages->setCurrentIndex(qMax(0, languages->findData(_preferences.value(NppUiLanguage::setting, QString()))));
		generalLayout->addWidget(languageLabel);
		generalLayout->addWidget(languages);
		// IDD_PREFERENCE_SUB_GENERAL below the localization combo: the Menu
		// group (hide the bar — Alt/F10 keeps reaching it — and hide the right
		// quick commands ＋ ▼ ✕), the Status Bar group and the restart-applied
		// Dialog Font pair. Every visibility checkbox applies live exactly like
		// the NPPM_HIDEMENU/NPPM_HIDESTATUSBAR broadcasts of the original and
		// persists through the same QSettings the startup reads.
		auto *menuGroup = new QGroupBox(NppUiLanguage::dialog("Preference/Global", IDC_MENU_GB_STATIC), general);
		auto *menuColumn = new QVBoxLayout(menuGroup);
		auto *hideMenu = new QCheckBox(NppUiLanguage::dialog("Preference/Global", IDC_CHECK_HIDEMENUBAR), menuGroup);
		hideMenu->setObjectName(QStringLiteral("hideMenuBar"));
		hideMenu->setChecked(_preferences.value(hideMenuBarKey, false).toBool());
		menuColumn->addWidget(hideMenu);
		auto *hideRight = new QCheckBox(NppUiLanguage::dialog("Preference/Global", IDC_CHECK_HIDERIGHTSHORTCUTSOFMENUBAR), menuGroup);
		hideRight->setObjectName(QStringLiteral("hideMenuRightShortcuts"));
		hideRight->setChecked(_preferences.value(hideRightShortcutsKey, false).toBool());
		menuColumn->addWidget(hideRight);
		generalLayout->addWidget(menuGroup);
		connect(hideMenu, &QCheckBox::toggled, general, [this](bool checked) {
			_preferences.setValue(hideMenuBarKey, checked);
			applyMenuVisibility();
		});
		connect(hideRight, &QCheckBox::toggled, general, [this](bool checked) {
			_preferences.setValue(hideRightShortcutsKey, checked);
			applyRightShortcutsVisibility();
		});
		auto *statusGroup = new QGroupBox(NppUiLanguage::dialog("Preference/Global", IDC_STATUSBAR_GB_STATIC), general);
		auto *statusColumn = new QVBoxLayout(statusGroup);
		auto *hideStatus = new QCheckBox(NppUiLanguage::dialog("Preference/Global", IDC_CHECK_HIDESTATUSBAR), statusGroup);
		hideStatus->setObjectName(QStringLiteral("hideStatusBar"));
		hideStatus->setChecked(_preferences.value(hideStatusBarKey, false).toBool());
		statusColumn->addWidget(hideStatus);
		generalLayout->addWidget(statusGroup);
		connect(hideStatus, &QCheckBox::toggled, general, [this](bool checked) {
			_preferences.setValue(hideStatusBarKey, checked);
			applyStatusBarVisibility();
		});
		// Dialog Font: applied after a restart like the original — the pair is
		// persisted here and read once at startup. The default is the system
		// font of the desktop (empty name); a family missing on this Linux
		// machine falls back to the system font instead of a substitution.
		auto *fontGroup = new QGroupBox(NppUiLanguage::dialog("Preference/Global", IDC_DIALOG_FONT_GB_STATIC), general);
		auto *fontForm = new QFormLayout(fontGroup);
		auto *fontSize = new QComboBox(fontGroup);
		fontSize->setObjectName(QStringLiteral("dialogFontSize"));
		for (int size : dialogFontSizeChoices())
			fontSize->addItem(QString::number(size), size);
		const int configuredSize = _preferences.value(dialogFontSizeKey, 0).toInt();
		// What is displayed is what the next restart applies: an invalid or
		// unrepresentable ini value falls back to the system size in both
		// places instead of showing a lie. The fallback happens BEFORE the
		// change signal is connected, so merely opening the page never
		// rewrites the stored setting.
		const int systemSize = QApplication::font("QDialog").pointSize();
		const bool sizeValid = configuredSize >= 8 && configuredSize <= 24;
		const int displaySize = sizeValid ? configuredSize : systemSize;
		int displayIndex = fontSize->findData(displaySize);
		if (displayIndex < 0)
		{
			// The effective size itself is outside the factory list — a 13 pt
			// desktop font above all: the truth must be visible, so the combo
			// gains the real value as an extra item rather than displaying a
			// neighbour that was never applied.
			fontSize->addItem(QString::number(displaySize), displaySize);
			displayIndex = fontSize->count() - 1;
		}
		fontSize->setCurrentIndex(displayIndex);
		auto *fontName = new QComboBox(fontGroup);
		fontName->setObjectName(QStringLiteral("dialogFontName"));
		fontName->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		fontName->setMinimumContentsLength(18);
		const auto families = QFontDatabase::families();
		for (const auto &family : families)
			fontName->addItem(family);
		const QString configuredName = _preferences.value(dialogFontNameKey).toString();
		fontName->setCurrentIndex(qMax(0, fontName->findText(!configuredName.isEmpty() && families.contains(configuredName)
			? configuredName : QApplication::font("QDialog").family())));
		fontForm->addRow(new QLabel(NppUiLanguage::dialog("Preference/Global", IDC_STATIC_DIALOG_FONT_SIZE), fontGroup), fontSize);
		fontForm->addRow(new QLabel(NppUiLanguage::dialog("Preference/Global", IDC_STATIC_DIALOG_FONT_NAME), fontGroup), fontName);
		generalLayout->addWidget(fontGroup);
		connect(fontSize, &QComboBox::currentIndexChanged, general, [this, fontSize] {
			_preferences.setValue(dialogFontSizeKey, fontSize->currentData().toInt());
		});
		connect(fontName, &QComboBox::currentIndexChanged, general, [this, fontName] {
			_preferences.setValue(dialogFontNameKey, fontName->currentText());
		});
		generalLayout->addStretch();
		// IDC_COMBO_LOCALIZATION/CBN_SELCHANGE of the original: English stays the
		// permanent basic language inside every lookup, the selection persists,
		// the running window retranslates like NPPM_INTERNAL_RELOADNATIVELANG and
		// this very dialog is rebuilt in place like changePreferenceDlgLang —
		// the open page and every edited value survive because the widgets are
		// recreated around the persistent QSettings they write to.
		connect(languages, &QComboBox::currentIndexChanged, general, [this, languages, &rebuild] {
			_preferences.setValue(NppUiLanguage::setting, languages->currentData().toString());
			if (NppUiLanguage::switchTo(languages->currentData().toString()))
			{
				retranslateUi();
				rebuild();
			}
		});
		pages->addWidget(general);
		// IDD_PREFERENCE_SUB_TOOLBAR: Hide, the five icon set radios of the
		// original toolBarStatusType order, the Complete/Partial colorization
		// pair and the color choice group — seven fixed colors, Default,
		// System Accent with the "(?)" tooltip and Custom with its picker.
		// Everything applies live like the NPPM_INTERNAL_TOOLBAR* messages and
		// persists through the same QSettings; the Standard set disables the
		// whole colorization half exactly like
		// NPPM_INTERNAL_CHANGETOOLBARCOLORABLESTATE.
		auto *toolbarPage = new QWidget(pages);
		auto *toolbarLayout = new QVBoxLayout(toolbarPage);
		const auto tbLabel = [](int id) { return NppUiLanguage::dialog("Preference/Toolbar", id); };
		auto *hideToolbar = new QCheckBox(tbLabel(IDC_CHECK_HIDE), toolbarPage);
		hideToolbar->setObjectName(QStringLiteral("toolbarHide"));
		hideToolbar->setChecked(_preferences.value(hideToolBarKey, false).toBool());
		toolbarLayout->addWidget(hideToolbar);
		auto *iconSetGroup = new QGroupBox(toolbarPage);
		auto *iconSetColumn = new QVBoxLayout(iconSetGroup);
		struct SetRadio { const char *name; int id; int set; };
		const SetRadio setRadios[]{
			{"toolbarSetFluentSmall", IDC_RADIO_SMALLICON, 0},
			{"toolbarSetFluentLarge", IDC_RADIO_BIGICON, 1},
			{"toolbarSetFilledSmall", IDC_RADIO_SMALLICON2, 2},
			{"toolbarSetFilledLarge", IDC_RADIO_BIGICON2, 3},
			{"toolbarSetStandard", IDC_RADIO_STANDARD, 4},
		};
		// Every write resolves the active mode at write time — never a capture
		// of the theme the dialog was opened in, so a mid-dialog theme flip
		// cannot dirty the other slot.
		QVector<QPair<QRadioButton *, int>> setRadioPtrs;
		for (const auto &row : setRadios)
		{
			auto *radio = new QRadioButton(tbLabel(row.id), iconSetGroup);
			radio->setObjectName(QString::fromUtf8(row.name));
			iconSetColumn->addWidget(radio);
			setRadioPtrs.append({radio, row.set});
			connect(radio, &QRadioButton::toggled, toolbarPage, [this, row, toolbarPage](bool checked) {
				if (!checked)
					return;
				const bool darkNow = toolbarDarkMode();
				_preferences.setValue(darkNow ? darkToolBarIconSetKey : lightToolBarIconSetKey, row.set);
				applyToolBarVisuals();
				// NPPM_INTERNAL_CHANGETOOLBARCOLORABLESTATE of the original:
				// the Standard set has no recolorable icons at all, so the
				// whole colorization half disables with it.
				updateToolbarColorableState(toolbarPage);
			});
		}
		toolbarLayout->addWidget(iconSetGroup);
		auto *colorRow = new QHBoxLayout;
		auto *colorizationGroup = new QGroupBox(tbLabel(IDC_TOOLBAR_GB_COLORIZATION), toolbarPage);
		colorizationGroup->setObjectName(QStringLiteral("toolbarColorizationGroup"));
		auto *colorizationColumn = new QVBoxLayout(colorizationGroup);
		auto *complete = new QRadioButton(tbLabel(IDC_RADIO_COMPLETE), colorizationGroup);
		complete->setObjectName(QStringLiteral("toolbarColorComplete"));
		auto *partial = new QRadioButton(tbLabel(IDC_RADIO_PARTIAL), colorizationGroup);
		partial->setObjectName(QStringLiteral("toolbarColorPartial"));
		colorizationColumn->addWidget(complete);
		colorizationColumn->addWidget(partial);
		auto *choiceGroup = new QGroupBox(tbLabel(IDC_TOOLBAR_GB_COLORCHOICE), toolbarPage);
		choiceGroup->setObjectName(QStringLiteral("toolbarColorChoiceGroup"));
		auto *choiceGrid = new QGridLayout(choiceGroup);
		struct ColorRadio { const char *name; int id; int color; };
		const ColorRadio fixedRadios[]{
			{"toolbarColorRed", IDC_RADIO_RED, 1}, {"toolbarColorGreen", IDC_RADIO_GREEN, 2},
			{"toolbarColorBlue", IDC_RADIO_BLUE, 3}, {"toolbarColorPurple", IDC_RADIO_PURPLE, 4},
			{"toolbarColorCyan", IDC_RADIO_CYAN, 5}, {"toolbarColorOlive", IDC_RADIO_OLIVE, 6},
			{"toolbarColorYellow", IDC_RADIO_YELLOW, 7},
		};
		QVector<QPair<QRadioButton *, int>> colorRadioPtrs;
		int gridRow = 0;
		for (const auto &row : fixedRadios)
		{
			auto *radio = new QRadioButton(tbLabel(row.id), choiceGroup);
			radio->setObjectName(QString::fromUtf8(row.name));
			choiceGrid->addWidget(radio, gridRow++, 0);
			colorRadioPtrs.append({radio, row.color});
			connect(radio, &QRadioButton::toggled, toolbarPage, [this, row, toolbarPage](bool checked) {
				if (!checked)
					return;
				const bool darkNow = toolbarDarkMode();
				_preferences.setValue(darkNow ? darkToolBarColorKey : lightToolBarColorKey, row.color);
				applyToolBarVisuals();
				updateToolbarColorableState(toolbarPage);
			});
		}
		struct ColorRadio specialRadios[]{
			{"toolbarColorDefault", IDC_RADIO_DEFAULTCOLOR, 0},
			{"toolbarColorAccent", IDC_RADIO_ACCENTCOLOR, 8},
			{"toolbarColorCustom", IDC_RADIO_CUSTOMCOLOR, 9},
		};
		gridRow = 0;
		for (const auto &row : specialRadios)
		{
			auto *radio = new QRadioButton(tbLabel(row.id), choiceGroup);
			radio->setObjectName(QString::fromUtf8(row.name));
			choiceGrid->addWidget(radio, gridRow++, 1);
			colorRadioPtrs.append({radio, row.color});
			connect(radio, &QRadioButton::toggled, toolbarPage, [this, row, toolbarPage](bool checked) {
				if (!checked)
					return;
				const bool darkNow = toolbarDarkMode();
				_preferences.setValue(darkNow ? darkToolBarColorKey : lightToolBarColorKey, row.color);
				applyToolBarVisuals();
				updateToolbarColorableState(toolbarPage);
			});
		}
		// The "(?)" accent tip of IDD_ACCENT_TIP_STATIC.
		auto *tip = new QLabel(QStringLiteral("(?)"), choiceGroup);
		tip->setObjectName(QStringLiteral("toolbarAccentTip"));
		tip->setToolTip(NppUiLanguage::misc("toolbar-accent-tip"));
		choiceGrid->addWidget(tip, 1, 2);
		// The colour picker of the original: a small swatch button left of the
		// Custom row — enabled only for the Custom choice on a fluent set.
		auto *picker = new QPushButton(choiceGroup);
		picker->setObjectName(QStringLiteral("toolbarCustomColorButton"));
		picker->setFixedSize(26, 26);
		choiceGrid->addWidget(picker, 2, 2);
		colorRow->addWidget(colorizationGroup);
		colorRow->addWidget(choiceGroup);
		toolbarLayout->addLayout(colorRow);
		toolbarLayout->addStretch();
		// The swatch previews the EFFECTIVE custom color of the active slot:
		// a never-picked zero means the system accent exactly like the icons
		// render it, so the swatch is honest in every state.
		const auto refreshPickerSwatch = [this, picker] {
			const bool darkNow = toolbarDarkMode();
			QRgb rgb = static_cast<QRgb>(_preferences.value(darkNow ? darkToolBarCustomColorKey : lightToolBarCustomColorKey, 0).toLongLong()) & 0xFFFFFF;
			if (!rgb)
				rgb = EditorToolBar::accentColorPublic(darkNow);
			picker->setStyleSheet(QStringLiteral("background-color: #%1").arg(rgb & 0xFFFFFF, 6, 16, QLatin1Char('0')));
		};
		connect(picker, &QPushButton::clicked, toolbarPage, [this, refreshPickerSwatch] {
			const bool darkAtOpen = toolbarDarkMode();
			const QRgb current = static_cast<QRgb>(_preferences.value(darkAtOpen ? darkToolBarCustomColorKey : lightToolBarCustomColorKey, 0).toLongLong()) & 0xFFFFFF;
			// The initial color is the effective one — with a never-picked
			// custom that is the very accent the icons are rendered in
			// (Accent where the palette has one, Highlight elsewhere), never
			// a foreign color the user did not ask for.
			const QColor initial = current ? QColor::fromRgb(current) : QColor::fromRgb(EditorToolBar::accentColorPublic(darkAtOpen));
			// The ColourPicker dialog of the original: OK applies the picked
			// colour at once, Cancel leaves everything exactly as it was.
			const QColor chosen = QColorDialog::getColor(initial, nullptr, {}, QColorDialog::DontUseNativeDialog);
			if (!chosen.isValid() || chosen == initial) // OK without changes is no change at all
				return;
			const QRgb rgb = chosen.rgb() & 0xFFFFFF;
			// The write belongs to the slot the picker was OPENED for — the
			// user edited THAT theme's color; a theme flip inside the modal
			// dialog must not redirect it into the other slot.
			_preferences.setValue(darkAtOpen ? darkToolBarCustomColorKey : lightToolBarCustomColorKey, static_cast<long long>(rgb));
			applyToolBarVisuals();
			refreshPickerSwatch();
		});
		connect(complete, &QRadioButton::toggled, toolbarPage, [this](bool checked) {
			if (!checked)
				return;
			const bool darkNow = toolbarDarkMode();
			_preferences.setValue(darkNow ? darkToolBarMonoKey : lightToolBarMonoKey, true);
			applyToolBarVisuals();
		});
		connect(partial, &QRadioButton::toggled, toolbarPage, [this](bool checked) {
			if (!checked)
				return;
			const bool darkNow = toolbarDarkMode();
			_preferences.setValue(darkNow ? darkToolBarMonoKey : lightToolBarMonoKey, false);
			applyToolBarVisuals();
		});
		connect(hideToolbar, &QCheckBox::toggled, toolbarPage, [this](bool checked) {
			_preferences.setValue(hideToolBarKey, checked);
			applyToolBarVisibility();
		});
		// Re-read the ACTIVE mode slot into the page: checked states, the
		// enabled colorization half and the swatch. Signals stay blocked for
		// the whole refresh — a programmatic sync is never a user write.
		const auto refreshToolbarPage = [this, toolbarPage, complete, partial, setRadioPtrs, colorRadioPtrs, refreshPickerSwatch] {
			const auto visuals = toolBarVisuals(toolbarDarkMode());
			QList<QRadioButton *> all;
			for (const auto &pair : setRadioPtrs)
				all.append(pair.first);
			for (const auto &pair : colorRadioPtrs)
				all.append(pair.first);
			all.append(complete);
			all.append(partial);
			std::vector<std::unique_ptr<QSignalBlocker>> blockers;
			blockers.reserve(all.size());
			for (auto *radio : all)
				blockers.emplace_back(std::make_unique<QSignalBlocker>(radio));
			for (const auto &pair : setRadioPtrs)
				pair.first->setChecked(visuals.iconSet == pair.second);
			complete->setChecked(visuals.mono);
			partial->setChecked(!visuals.mono);
			for (const auto &pair : colorRadioPtrs)
				pair.first->setChecked(visuals.color == pair.second);
			updateToolbarColorableState(toolbarPage);
			refreshPickerSwatch();
		};
		refreshToolbarPage();
		auto *paletteSync = new ToolbarPaletteSync(toolbarPage);
		paletteSync->refresh = refreshToolbarPage;
		toolbarPage->installEventFilter(paletteSync);
		pages->addWidget(toolbarPage);
		pages->addWidget(_tabPreferences->page(pages));
		// IDD_PREFERENCE_SUB_EDITING: every control applies live to both views
		// and their clones like the NPPM_INTERNAL_* broadcasts of the original.
		pages->addWidget(NppEditing::page(pages, _preferences, [this] {
			for (auto *openPage : allPages())
				NppEditing::applyToPage(*openPage, _preferences);
			if (auto *current = currentDocument())
				updateEditActions();
		}));
		pages->addWidget(multiEditingPage(pages));
		pages->addWidget(buildDarkModePreferencesPage(pages));
		pages->addWidget(NppMargins::page(pages, _preferences, [this] { applyMarginsToAll(); }));
		pages->addWidget(NppNewDocument::page(pages, _preferences));
		pages->addWidget(NppDefaultDir::page(pages, _preferences));
		pages->addWidget(NppRecentFiles::page(pages, _preferences, [this] {
			// The NPPM_INTERNAL_RECENTFILELIST_UPDATE/SWITCH messages of the
			// original: the running editor applies the change at once.
			if (_recentFiles)
				_recentFiles->refreshNow();
		}));
		// IDD_PREFERENCE_SUB_INDENTATION: the language list with a [Default]
		// row, per-language Use default/size/Tab-vs-space/Backspace-unindent
		// (enabled exactly by the upstream useDefaultTab rule) and the global
		// Auto-indent radio group. Every change applies immediately, like the
		// NPPM_INTERNAL_SET_TAB_SETTINGS broadcast of the original.
		// IDD_PREFERENCE_SUB_LANGUAGE, placed before Indentation exactly like the
		// category order of the original dialog. Menu moves restructure the live
		// menu bar immediately (the DeleteMenu/InsertMenu pair of the original)
		// while the compact checkbox itself only applies on the next launch.
		pages->addWidget(NppLanguageMenu::page(pages, _preferences,
			[this](int id) { return _menus.command(id); },
			[this](int command, bool nowExcluded) { moveLanguageInMenu(command, nowExcluded); },
			[this](bool) { applySqlBackslashToAll(); }));
		const auto indentLabel = [](int id) { return NppUiLanguage::dialog("Preference/Indentation", id); };
		auto *indentPage = new QWidget(pages);
		auto *indentLayout = new QHBoxLayout(indentPage);
		auto *indentSettings = new QGroupBox(indentLabel(IDC_TABSETTING_GB_STATIC), indentPage);
		auto *indentForm = new QVBoxLayout(indentSettings);
		auto *indentLangs = new QListWidget(indentSettings);
		indentLangs->setObjectName(QStringLiteral("indentLangList"));
		indentLangs->setMaximumHeight(150);
		indentForm->addWidget(indentLangs);
		auto *useDefault = new QCheckBox(indentLabel(IDC_CHECK_DEFAULTTABVALUE), indentSettings);
		useDefault->setObjectName(QStringLiteral("indentUseDefault"));
		indentForm->addWidget(useDefault);
		auto *sizeRow = new QHBoxLayout;
		auto *sizeLabel = new QLabel(indentLabel(IDC_TABSIZE_STATIC), indentSettings);
		sizeRow->addWidget(sizeLabel);
		auto *sizeEdit = new QSpinBox(indentSettings);
		sizeEdit->setObjectName(QStringLiteral("indentSizeEdit"));
		sizeEdit->setRange(1, 127); // the 7-bit size field of the upstream tabSettings bitmask
		sizeEdit->setAlignment(Qt::AlignCenter);
		sizeLabel->setBuddy(sizeEdit);
		sizeRow->addWidget(sizeEdit);
		sizeRow->addStretch();
		indentForm->addLayout(sizeRow);
		auto *usingLabel = new QLabel(indentLabel(IDC_INDENTUSING_STATIC), indentSettings);
		indentForm->addWidget(usingLabel);
		auto *usingTab = new QRadioButton(indentLabel(IDC_RADIO_USINGTAB), indentSettings);
		usingTab->setObjectName(QStringLiteral("indentUsingTab"));
		auto *usingSpace = new QRadioButton(indentLabel(IDC_RADIO_REPLACEBYSPACE), indentSettings);
		usingSpace->setObjectName(QStringLiteral("indentUsingSpace"));
		indentForm->addWidget(usingTab);
		indentForm->addWidget(usingSpace);
		auto *backspaceUnindent = new QCheckBox(indentLabel(IDC_CHECK_BACKSPACEUNINDENT), indentSettings);
		backspaceUnindent->setObjectName(QStringLiteral("indentBackspaceUnindent"));
		indentForm->addWidget(backspaceUnindent);
		indentLayout->addWidget(indentSettings, 1);
		auto *autoIndentBox = new QGroupBox(indentLabel(IDC_GROUPSTATIC_AUTOINDENT), indentPage);
		auto *autoIndentLayout = new QVBoxLayout(autoIndentBox);
		auto *autoNone = new QRadioButton(indentLabel(IDC_RADIO_AUTOINDENT_NONE), autoIndentBox);
		autoNone->setObjectName(QStringLiteral("autoIndentNone"));
		auto *autoBasic = new QRadioButton(indentLabel(IDC_RADIO_AUTOINDENT_BASIC), autoIndentBox);
		autoBasic->setObjectName(QStringLiteral("autoIndentBasic"));
		auto *autoAdvanced = new QRadioButton(indentLabel(IDC_RADIO_AUTOINDENT_ADVANCED), autoIndentBox);
		autoAdvanced->setObjectName(QStringLiteral("autoIndentAdvanced"));
		autoIndentLayout->addWidget(autoNone);
		autoIndentLayout->addWidget(autoBasic);
		autoIndentLayout->addWidget(autoAdvanced);
		autoIndentLayout->addStretch();
		indentLayout->addWidget(autoIndentBox);
		indentLayout->addStretch();
		// The [Default] row caption is a hardcoded wide string upstream — not
		// part of the localized items.
		indentLangs->addItem(QStringLiteral("[Default]"));
		for (const int command : Languages::commands())
			if (const auto *def = Languages::Detail::definition(command); def && def->label && *def->label)
			{
				auto *item = new QListWidgetItem(QString::fromUtf8(def->label), indentLangs);
				item->setData(Qt::UserRole, command);
			}
		const auto refreshIndentControls = [this, indentLangs, useDefault, sizeEdit, usingTab, usingSpace, backspaceUnindent, sizeLabel, usingLabel] {
			const int row = indentLangs->currentRow();
			const bool lang = row > 0;
			useDefault->setVisible(lang);
			const int command = lang ? indentLangs->currentItem()->data(Qt::UserRole).toInt() : 0;
			bool useGlobal = true;
			NppIndentation::Effective shown = NppIndentation::global(_preferences);
			if (lang)
			{
				if (NppIndentation::hasUserLayer(_preferences, command))
					useGlobal = _preferences.value(NppIndentation::langLeaf(command, NppIndentation::leafUseDefault), true).toBool();
				else
				{
					int encoded = 0;
					useGlobal = !NppIndentation::modelSettings(command, encoded);
				}
				shown = useGlobal ? NppIndentation::global(_preferences) : NppIndentation::resolve(_preferences, command);
			}
			useDefault->setChecked(useGlobal);
			sizeEdit->setValue(shown.tabSize);
			(shown.useTabs ? usingTab : usingSpace)->setChecked(true);
			backspaceUnindent->setChecked(shown.backspaceUnindent);
			const bool editable = !lang || !useGlobal;
			sizeEdit->setEnabled(editable);
			usingTab->setEnabled(editable);
			usingSpace->setEnabled(editable);
			backspaceUnindent->setEnabled(editable);
			sizeLabel->setEnabled(editable);
			usingLabel->setEnabled(editable);
		};
		// The original applies the new tab settings to its active view — but
		// upstream shares one Scintilla view per panel across all tabs and
		// reconfigures it at every buffer activation, so every tab picks the
		// new values on focus. Here each tab is its own Scintilla widget, so
		// the equivalent user-visible result is applying to every open page
		// in both views at once, clones included. The three SCI_SET* calls
		// never touch the bytes, caret, selection or undo history.
		const auto applyCurrentTabSettings = [this] {
			for (auto *page : allPages())
				NppIndentation::apply(*page, page->doc->language, _preferences);
		};
		connect(indentLangs, &QListWidget::currentRowChanged, &dialog, [refreshIndentControls](int) { refreshIndentControls(); });
		connect(useDefault, &QCheckBox::toggled, &dialog, [this, indentLangs, refreshIndentControls, applyCurrentTabSettings](bool checked) {
			const int row = indentLangs->currentRow();
			if (row < 1)
				return;
			const int command = indentLangs->currentItem()->data(Qt::UserRole).toInt();
			_preferences.setValue(NppIndentation::langLeaf(command, NppIndentation::leafUseDefault), checked);
			if (!checked)
			{
				// The original copies the global values into the freshly
				// customized language row.
				const auto base = NppIndentation::global(_preferences);
				_preferences.setValue(NppIndentation::langLeaf(command, NppIndentation::leafSize), base.tabSize);
				_preferences.setValue(NppIndentation::langLeaf(command, NppIndentation::leafReplaceBySpace), !base.useTabs);
				_preferences.setValue(NppIndentation::langLeaf(command, NppIndentation::leafBackspaceUnindent), base.backspaceUnindent);
			}
			refreshIndentControls();
			applyCurrentTabSettings();
		});
		connect(sizeEdit, qOverload<int>(&QSpinBox::valueChanged), &dialog, [this, indentLangs, useDefault, applyCurrentTabSettings](int value) {
			if (value < 1)
				return;
			const int row = indentLangs->currentRow();
			if (row > 0 && !useDefault->isChecked())
				_preferences.setValue(NppIndentation::langLeaf(indentLangs->currentItem()->data(Qt::UserRole).toInt(), NppIndentation::leafSize), value);
			else if (row == 0)
				_preferences.setValue(QLatin1String(NppIndentation::tabSizeKey), value);
			else
				return;
			applyCurrentTabSettings();
		});
		connect(usingSpace, &QRadioButton::toggled, &dialog, [this, indentLangs, useDefault, applyCurrentTabSettings](bool spaces) {
			if (!spaces)
				return; // the paired radio handles the Tab side, one write per change
			const int row = indentLangs->currentRow();
			if (row > 0 && !useDefault->isChecked())
				_preferences.setValue(NppIndentation::langLeaf(indentLangs->currentItem()->data(Qt::UserRole).toInt(), NppIndentation::leafReplaceBySpace), true);
			else if (row == 0)
				_preferences.setValue(QLatin1String(NppIndentation::replaceBySpaceKey), true);
			else
				return;
			applyCurrentTabSettings();
		});
		connect(usingTab, &QRadioButton::toggled, &dialog, [this, indentLangs, useDefault, applyCurrentTabSettings](bool tabs) {
			if (!tabs)
				return;
			const int row = indentLangs->currentRow();
			if (row > 0 && !useDefault->isChecked())
				_preferences.setValue(NppIndentation::langLeaf(indentLangs->currentItem()->data(Qt::UserRole).toInt(), NppIndentation::leafReplaceBySpace), false);
			else if (row == 0)
				_preferences.setValue(QLatin1String(NppIndentation::replaceBySpaceKey), false);
			else
				return;
			applyCurrentTabSettings();
		});
		connect(backspaceUnindent, &QCheckBox::toggled, &dialog, [this, indentLangs, useDefault, applyCurrentTabSettings](bool checked) {
			const int row = indentLangs->currentRow();
			if (row > 0 && !useDefault->isChecked())
				_preferences.setValue(NppIndentation::langLeaf(indentLangs->currentItem()->data(Qt::UserRole).toInt(), NppIndentation::leafBackspaceUnindent), checked);
			else if (row == 0)
				_preferences.setValue(QLatin1String(NppIndentation::backspaceUnindentKey), checked);
			else
				return;
			applyCurrentTabSettings();
		});
		const auto savedAutoIndent = NppIndentation::autoIndent(_preferences);
		(savedAutoIndent == NppIndentation::AutoIndent::None ? autoNone : savedAutoIndent == NppIndentation::AutoIndent::Basic ? autoBasic : autoAdvanced)->setChecked(true);
		const auto storeAutoIndent = [this](NppIndentation::AutoIndent mode, bool checked) {
			if (checked)
				_preferences.setValue(QLatin1String(NppIndentation::autoIndentKey), static_cast<int>(mode));
		};
		connect(autoNone, &QRadioButton::toggled, &dialog, [this, storeAutoIndent](bool c) { storeAutoIndent(NppIndentation::AutoIndent::None, c); });
		connect(autoBasic, &QRadioButton::toggled, &dialog, [this, storeAutoIndent](bool c) { storeAutoIndent(NppIndentation::AutoIndent::Basic, c); });
		connect(autoAdvanced, &QRadioButton::toggled, &dialog, [this, storeAutoIndent](bool c) { storeAutoIndent(NppIndentation::AutoIndent::Advanced, c); });
		indentLangs->setCurrentRow(0);
		refreshIndentControls();
		pages->addWidget(indentPage);
		pages->addWidget(NppMarkStyles::preferencesPage(pages, _preferences, [this] {
			// NPPM_INTERNAL_CLEARINDICATOR of the original: any toggle of the
			// highlighting options drops the current smart highlight in both
			// views; the next editor update repaints it if still applicable.
			for (auto *view : _views)
				if (auto *page = static_cast<DocumentPage *>(view->currentWidget()))
					NppSmartHighlight::clear(*page);
		}, [this](bool attributesOnly) {
			// NPPM_INTERNAL_CLEARINDICATORTAGMATCH/TAGATTR of the original.
			for (auto *view : _views)
				if (auto *page = static_cast<DocumentPage *>(view->currentWidget()))
				{
					if (!attributesOnly)
					{
						page->send(SCI_SETINDICATORCURRENT, NppTagMatch::matchIndicator, 0);
						page->send(SCI_INDICATORCLEARRANGE, 0, page->send(SCI_GETLENGTH));
					}
					page->send(SCI_SETINDICATORCURRENT, NppTagMatch::attrIndicator, 0);
					page->send(SCI_INDICATORCLEARRANGE, 0, page->send(SCI_GETLENGTH));
				}
		}));
		const auto backupLabel = [](int id) { return NppUiLanguage::dialog("Preference/Backup", id); };
		pages->addWidget(NppSearching::page(pages, _preferences));
		auto *backupPage = new QWidget(pages);
		auto *backupPageLayout = new QVBoxLayout(backupPage);
		auto *backup = new QGroupBox(backupLabel(IDC_BACKUPDIR_RESTORESESSION_GRP_STATIC), backupPage);
		auto *options = new QVBoxLayout(backup);
		auto *remember = new QCheckBox(backupLabel(IDC_CHECK_REMEMBERSESSION), backup);
		auto *periodic = new QCheckBox(backupLabel(IDC_BACKUPDIR_RESTORESESSION_CHECK), backup);
		auto *seconds = new QSpinBox(backup);
		seconds->setRange(1, 86400);
		seconds->setAlignment(Qt::AlignCenter);
		seconds->setValue(std::clamp(_preferences.value(backupInterval, 7).toInt(), 1, 86400));
		remember->setChecked(_preferences.value(rememberSession, true).toBool());
		periodic->setChecked(_preferences.value(periodicBackup, true).toBool());
		periodic->setEnabled(remember->isChecked());
		seconds->setEnabled(remember->isChecked() && periodic->isChecked());
		options->addWidget(remember);
		options->addWidget(periodic);
		auto *intervalRow = new QHBoxLayout;
		intervalRow->addWidget(new QLabel(backupLabel(IDD_BACKUPDIR_RESTORESESSION_STATIC1), backup));
		intervalRow->addWidget(seconds);
		intervalRow->addWidget(new QLabel(backupLabel(IDD_BACKUPDIR_RESTORESESSION_STATIC2), backup));
		intervalRow->addStretch();
		options->addLayout(intervalRow);
		auto *pathRow = new QHBoxLayout;
		pathRow->addWidget(new QLabel(backupLabel(IDD_BACKUPDIR_RESTORESESSION_PATHLABEL_STATIC), backup));
		auto *path = new QLineEdit(sessionDirectory(), backup);
		path->setReadOnly(true);
		path->setEnabled(seconds->isEnabled());
		path->setToolTip(path->text());
		pathRow->addWidget(path);
		options->addLayout(pathRow);
		options->addWidget(NppAbsentFiles::checkBox(backup, _preferences));
		options->addStretch();
		backupPageLayout->addWidget(backup);
		// Backup on save: the second group of IDD_PREFERENCE_SUB_BACKUP. None is
		// the upstream default; the custom directory row is enabled exactly by
		// the updateBackupOnSaveGUI rule of preferenceDlg.cpp.
		auto *onSave = new QGroupBox(backupLabel(IDC_BACKUPDIR_GRP_STATIC), backupPage);
		onSave->setObjectName(QStringLiteral("backupOnSaveGroup"));
		auto *onSaveLayout = new QVBoxLayout(onSave);
		auto *radioNone = new QRadioButton(backupLabel(IDC_RADIO_BKNONE), onSave);
		radioNone->setObjectName(QStringLiteral("backupOnSaveNone"));
		auto *radioSimple = new QRadioButton(backupLabel(IDC_RADIO_BKSIMPLE), onSave);
		radioSimple->setObjectName(QStringLiteral("backupOnSaveSimple"));
		auto *radioVerbose = new QRadioButton(backupLabel(IDC_RADIO_BKVERBOSE), onSave);
		radioVerbose->setObjectName(QStringLiteral("backupOnSaveVerbose"));
		onSaveLayout->addWidget(radioNone);
		onSaveLayout->addWidget(radioSimple);
		onSaveLayout->addWidget(radioVerbose);
		auto *customCheck = new QCheckBox(backupLabel(IDC_BACKUPDIR_CHECK), onSave);
		customCheck->setObjectName(QStringLiteral("backupCustomDirCheck"));
		onSaveLayout->addWidget(customCheck);
		auto *backupCustomRow = new QHBoxLayout;
		backupCustomRow->addWidget(new QLabel(backupLabel(IDD_BACKUPDIR_STATIC), onSave));
		auto *backupCustomEdit = new QLineEdit(_preferences.value(QLatin1String(NppBackupOnSave::customDirKey)).toString(), onSave);
		backupCustomEdit->setObjectName(QStringLiteral("backupCustomDirEdit"));
		backupCustomRow->addWidget(backupCustomEdit);
		auto *browse = new QPushButton(QStringLiteral("..."), onSave);
		browse->setObjectName(QStringLiteral("backupCustomDirBrowse"));
		browse->setAccessibleName(NppUiLanguage::misc("backup-select-folder", QStringLiteral("Select a folder as backup directory")));
		backupCustomRow->addWidget(browse);
		onSaveLayout->addLayout(backupCustomRow);
		backupPageLayout->addWidget(onSave);
		backupPageLayout->addStretch();
		const int savedMode = std::clamp(_preferences.value(QLatin1String(NppBackupOnSave::modeKey), 0).toInt(), 0, 2);
		(savedMode == 1 ? radioSimple : savedMode == 2 ? radioVerbose : radioNone)->setChecked(true);
		customCheck->setChecked(_preferences.value(QLatin1String(NppBackupOnSave::useCustomDirKey), false).toBool());
		const auto updateBackupOnSave = [this, radioNone, customCheck, backupCustomEdit, browse] {
			const bool active = !radioNone->isChecked();
			customCheck->setEnabled(active);
			const bool custom = active && customCheck->isChecked();
			backupCustomEdit->setEnabled(custom);
			browse->setEnabled(custom);
		};
		updateBackupOnSave();
		connect(radioNone, &QRadioButton::toggled, &dialog, [this, updateBackupOnSave](bool checked) {
			if (checked)
				_preferences.setValue(QLatin1String(NppBackupOnSave::modeKey), 0);
			updateBackupOnSave();
		});
		connect(radioSimple, &QRadioButton::toggled, &dialog, [this, updateBackupOnSave](bool checked) {
			if (checked)
				_preferences.setValue(QLatin1String(NppBackupOnSave::modeKey), 1);
			updateBackupOnSave();
		});
		connect(radioVerbose, &QRadioButton::toggled, &dialog, [this, updateBackupOnSave](bool checked) {
			if (checked)
				_preferences.setValue(QLatin1String(NppBackupOnSave::modeKey), 2);
			updateBackupOnSave();
		});
		connect(customCheck, &QCheckBox::toggled, &dialog, [this, updateBackupOnSave](bool checked) {
			_preferences.setValue(QLatin1String(NppBackupOnSave::useCustomDirKey), checked);
			updateBackupOnSave();
		});
		connect(backupCustomEdit, &QLineEdit::textChanged, &dialog, [this](const QString &text) {
			_preferences.setValue(QLatin1String(NppBackupOnSave::customDirKey), text);
		});
		connect(browse, &QPushButton::clicked, &dialog, [this, backupCustomEdit] {
			const QString chosen = QFileDialog::getExistingDirectory(this,
				NppUiLanguage::misc("backup-select-folder", QStringLiteral("Select a folder as backup directory")), backupCustomEdit->text());
			if (!chosen.isEmpty())
				backupCustomEdit->setText(chosen);
		});
		connect(remember, &QCheckBox::toggled, &dialog, [this, periodic](bool checked) {
			_preferences.setValue(rememberSession, checked);
			periodic->setEnabled(checked);
			if (!checked)
				periodic->setChecked(false);
			configureBackupTimer();
		});
		connect(periodic, &QCheckBox::toggled, &dialog, [this, seconds, path](bool checked) {
			_preferences.setValue(periodicBackup, checked);
			seconds->setEnabled(checked);
			path->setEnabled(checked);
			configureBackupTimer();
		});
		connect(seconds, &QSpinBox::valueChanged, &dialog, [this](int value) {
			_preferences.setValue(backupInterval, value);
			configureBackupTimer();
		});
		pages->addWidget(backupPage);
		auto *instances = new QWidget(pages);
		auto *instanceLayout = new QVBoxLayout(instances);
		const auto panelLabel = [](int id) { return NppUiLanguage::dialog("Preference/MultiInstance", id); };
		// IDD_PREFERENCE_SUB_MULTIINSTANCE: the MultiInstSetting radios of the
		// original in their exact resource order — mono (default), always
		// multi, session-in-new-instance — persisted as the original's
		// GUIConfig values 0/2/1. Like the original restart note says, the
		// choice shapes how NEW launches behave; a running instance keeps the
		// role it started with.
		auto *modeBox = new QGroupBox(panelLabel(IDC_MULTIINST_GB_STATIC), instances);
		auto *modeLayout = new QVBoxLayout(modeBox);
		auto *monoRadio = new QRadioButton(panelLabel(IDC_MONOINST_RADIO), modeBox);
		monoRadio->setObjectName(QStringLiteral("multiInstanceMono"));
		auto *multiRadio = new QRadioButton(panelLabel(IDC_MULTIINST_RADIO), modeBox);
		multiRadio->setObjectName(QStringLiteral("multiInstanceAlways"));
		auto *sessionRadio = new QRadioButton(panelLabel(IDC_SESSIONININST_RADIO), modeBox);
		sessionRadio->setObjectName(QStringLiteral("multiInstanceSession"));
		const int currentMode = NppInstance::mode(_preferences);
		monoRadio->setChecked(currentMode == NppInstance::Mono);
		multiRadio->setChecked(currentMode == NppInstance::Multi);
		sessionRadio->setChecked(currentMode == NppInstance::SessionInInstance);
		const auto storeMode = [this](int value) {
			_preferences.setValue(QLatin1String(NppInstance::preferenceKey), value);
			// The original's registry write is immediate — the very next launch
			// already behaves accordingly. QSettings buffers ini writes, so
			// flush explicitly: other processes read the file, not this memory.
			_preferences.sync();
		};
		connect(monoRadio, &QRadioButton::toggled, &dialog, [storeMode](bool on) { if (on) storeMode(NppInstance::Mono); });
		connect(multiRadio, &QRadioButton::toggled, &dialog, [storeMode](bool on) { if (on) storeMode(NppInstance::Multi); });
		connect(sessionRadio, &QRadioButton::toggled, &dialog, [storeMode](bool on) { if (on) storeMode(NppInstance::SessionInInstance); });
		modeLayout->addWidget(monoRadio);
		modeLayout->addWidget(multiRadio);
		modeLayout->addWidget(sessionRadio);
		auto *restartNote = new QLabel(panelLabel(IDD_STATIC_RESTARTNOTE), modeBox);
		restartNote->setWordWrap(true);
		modeLayout->addWidget(restartNote);
		instanceLayout->addWidget(modeBox);
		auto *panels = new QGroupBox(panelLabel(IDC_PANEL_IGNORESESSION_GB_STATIC), instances);
		auto *panelLayout = new QVBoxLayout(panels);
		auto *description = new QLabel(panelLabel(IDD_STATIC_PANELSTATE_DESCRIPTION), panels);
		description->setWordWrap(true);
		panelLayout->addWidget(description);
		for (const auto &[id, key] : {std::pair{IDC_CHECK_CLIPBOARDHISTORY, keepClipboardHistory}, std::pair{IDC_CHECK_DOCLIST, keepDocumentList},
			std::pair{IDC_CHECK_FILEBROWSER, keepFolderWorkspace}, std::pair{IDC_CHECK_PROJECTPANEL, keepProjectPanels},
			std::pair{IDC_CHECK_CHARPANEL, keepCharacterPanel},
			std::pair{IDC_CHECK_DOCMAP, keepDocumentMap},
			std::pair{IDC_CHECK_FUNCLIST, keepFunctionList}})
		{
			auto *box = new QCheckBox(panelLabel(id), panels);
			box->setChecked(_preferences.value(key, false).toBool());
			connect(box, &QCheckBox::toggled, &dialog, [this, key](bool checked) { _preferences.setValue(key, checked); });
			panelLayout->addWidget(box);
		}
		instanceLayout->addWidget(panels);
		auto *dateBox = new QGroupBox(panelLabel(IDC_DATETIMEFORMAT_GB_STATIC), instances);
		auto *dateLayout = new QVBoxLayout(dateBox);
		auto *reverseOrder = new QCheckBox(panelLabel(IDD_DATETIMEFORMAT_REVERSEORDER_CHECK), dateBox);
		reverseOrder->setObjectName(QStringLiteral("dateTimeReverse"));
		reverseOrder->setChecked(_preferences.value(NppEditExtras::reverseOrderKey(), false).toBool());
		connect(reverseOrder, &QCheckBox::toggled, &dialog, [this](bool on) { _preferences.setValue(NppEditExtras::reverseOrderKey(), on); });
		dateLayout->addWidget(reverseOrder);
		// Format examples pair fixed patterns with sample outputs exactly as the
		// original dialog resource shows them; upstream ships these unlocalized
		// in every language, so the port keeps the verbatim resource strings.
		auto *examplesRow = new QHBoxLayout;
		auto *exampleFormats = new QLabel(QStringLiteral("yyyy-MM-dd HH:mm:ss\nH:m d/M/yyyy\nMMM d, yyyy  tt h:m"), dateBox);
		exampleFormats->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		auto *exampleOutputs = new QLabel(QStringLiteral("1985-10-26 16:24:42\n16:24 26/10/1985\nOct 26, 1985  PM 4:24"), dateBox);
		examplesRow->addStretch();
		examplesRow->addWidget(exampleFormats);
		examplesRow->addSpacing(12);
		examplesRow->addWidget(exampleOutputs);
		examplesRow->addStretch();
		dateLayout->addLayout(examplesRow);
		auto *formatRow = new QHBoxLayout;
		formatRow->addWidget(new QLabel(panelLabel(IDD_DATETIMEFORMAT_STATIC), dateBox));
		auto *formatEdit = new QLineEdit(_preferences.value(NppEditExtras::customFormatKey(), QStringLiteral("yyyy-MM-dd HH:mm:ss")).toString(), dateBox);
		formatEdit->setObjectName(QStringLiteral("dateTimeFormat"));
		auto *preview = new QLabel(dateBox);
		preview->setObjectName(QStringLiteral("dateTimePreview"));
		const auto refreshPreview = [preview, formatEdit] {
			preview->setText(NppEditExtras::formatDateTime(formatEdit->text(), QDateTime::currentDateTime(), QLocale::system()));
		};
		refreshPreview();
		connect(formatEdit, &QLineEdit::textChanged, &dialog, [this, refreshPreview](const QString &text) {
			_preferences.setValue(NppEditExtras::customFormatKey(), text);
			refreshPreview();
		});
		formatRow->addWidget(formatEdit);
		formatRow->addWidget(preview);
		formatRow->addStretch();
		dateLayout->addLayout(formatRow);
		instanceLayout->addWidget(dateBox);
		instanceLayout->addStretch();
		pages->addWidget(instances);
		pages->addWidget(NppPrintPreferences::page(pages, _preferences));
		pages->addWidget(NppAutoCompletionPreferences::page(pages, _preferences));
		// IDD_PREFERENCE_SUB_DELIMITER: every word character list edit broadcasts
		// to all open editors of both views and their clones immediately, like
		// the NPPM_INTERNAL_SETWORDCHARS message of the original.
		pages->addWidget(NppDelimiter::page(pages, _preferences, [this] {
			for (auto *openPage : allPages())
				NppDelimiter::applyWordChars(*openPage, _preferences);
		}));
		// IDD_PREFERENCE_SUB_PERFORMANCE: the Large File Restriction group.
		// Live changes follow the original: toggling the restriction on cleans
		// the smart highlight of every buffer, toggling it off or flipping the
		// clickable-link allowance re-runs the URL scan where it is permitted.
		pages->addWidget(NppPerformance::page(pages, _preferences,
			[this](bool enabledNow) {
				for (auto *openPage : allPages())
				{
					if (enabledNow)
						NppSmartHighlight::clear(*openPage);
					else
						NppClickableLink::update(*openPage, _preferences,
							NppPerformance::allowed(_preferences, openPage->doc->largeFile, NppPerformance::allowClickableLinkKey));
				}
			},
			[this](const char *allowKey, bool allowedNow) {
				using namespace NppPerformance;
				// The original cleans the matching indicators when an allowance
				// is withdrawn, and re-runs the URL scan on either direction of
				// the clickable-link allowance; autoc/word-wrap/suppress persist only.
				const std::string key(allowKey);
				for (auto *openPage : allPages())
				{
					if (key == allowSmartHiliteKey && !allowedNow)
						NppSmartHighlight::clear(*openPage);
					if (key == allowClickableLinkKey)
						NppClickableLink::update(*openPage, _preferences, allowed(_preferences, openPage->doc->largeFile, allowClickableLinkKey));
				}
			}));
		// The Cloud & Link page of the original hosts the cloud-location radios
		// above this group; the cloud profile sync is not ported yet, so the
		// page carries the Clickable Link Settings alone. Changes apply live
		// like NPPM_INTERNAL_UPDATECLICKABLELINKS: disabling drops every
		// hotspot in both views, any other change repaints the visible lines.
		auto *cloudPage = new QWidget(pages);
		auto *cloudLayout = new QVBoxLayout(cloudPage);
		cloudLayout->addWidget(NppClickableLink::preferencesGroup(cloudPage, _preferences, [this](bool disabled) {
			for (auto *openPage : allPages())
			{
				if (disabled)
					NppClickableLink::clearAll(*openPage);
				else
					NppClickableLink::update(*openPage, _preferences,
						NppPerformance::allowed(_preferences, openPage->doc->largeFile, NppPerformance::allowClickableLinkKey));
			}
		}));
		cloudLayout->addStretch();
		pages->addWidget(cloudPage);
		const auto engineLabel = [](int id) { return NppUiLanguage::dialog("Preference/SearchEngine", id); };
		auto *engines = new QWidget(pages);
		auto *engineLayout = new QVBoxLayout(engines);
		auto *engineBox = new QGroupBox(engineLabel(IDC_SEARCHENGINES_GB_STATIC), engines);
		auto *engineOptions = new QVBoxLayout(engineBox);
		const int engineChoice = _preferences.value(NppEditExtras::searchChoiceKey(), 2).toInt();
		const auto engineRadios = {std::pair{IDC_SEARCHENGINE_DUCKDUCKGO_RADIO, 1}, std::pair{IDC_SEARCHENGINE_GOOGLE_RADIO, 2},
			std::pair{IDC_SEARCHENGINE_YAHOO_RADIO, 4}, std::pair{IDC_SEARCHENGINE_STACKOVERFLOW_RADIO, 5}};
		QList<QRadioButton *> engineButtons;
		for (const auto &[cid, value] : engineRadios)
		{
			auto *radio = new QRadioButton(engineLabel(cid), engineBox);
			radio->setObjectName(QStringLiteral("searchEngine%1").arg(value));
			radio->setChecked(engineChoice == value);
			engineOptions->addWidget(radio);
			engineButtons << radio;
			connect(radio, &QRadioButton::toggled, &dialog, [this, value](bool on) {
				if (on)
					_preferences.setValue(NppEditExtras::searchChoiceKey(), value);
			});
		}
		auto *customRow = new QHBoxLayout;
		auto *customRadio = new QRadioButton(engineLabel(IDC_SEARCHENGINE_CUSTOM_RADIO), engineBox);
		customRadio->setObjectName(QStringLiteral("searchEngineCustom"));
		customRadio->setChecked(engineChoice == 0);
		auto *customEdit = new QLineEdit(_preferences.value(NppEditExtras::searchCustomKey()).toString(), engineBox);
		customEdit->setObjectName(QStringLiteral("searchEngineCustomEdit"));
		customEdit->setEnabled(engineChoice == 0);
		customRow->addWidget(customRadio);
		customRow->addWidget(customEdit, 1);
		engineOptions->addLayout(customRow);
		auto *example = new QLabel(engineLabel(6278), engineBox);
		example->setWordWrap(true);
		engineOptions->addWidget(example);
		connect(customRadio, &QRadioButton::toggled, &dialog, [this, customEdit](bool on) {
			customEdit->setEnabled(on);
			if (on)
				_preferences.setValue(NppEditExtras::searchChoiceKey(), 0);
		});
		connect(customEdit, &QLineEdit::textChanged, &dialog, [this](const QString &text) {
			_preferences.setValue(NppEditExtras::searchCustomKey(), text);
		});
		engineLayout->addWidget(engineBox);
		engineLayout->addStretch();
		pages->addWidget(engines);
		auto *misc = new QWidget(pages);
		auto *miscLayout = new QVBoxLayout(misc);
		miscLayout->addWidget(NppFileDetection::group(misc, _preferences), 0, Qt::AlignLeading);
		// IDC_DOCUMENTSWITCHER_STATIC group of the original with its exact
		// dependency: unchecking Enable clears AND disables the MRU box like
		// IDC_CHECK_ENABLEDOCSWITCHER of preferenceDlg.cpp, re-enabling does
		// not bring the check back. Both apply live to every Ctrl+Tab.
		auto *switcherGroup = new QGroupBox(NppUiLanguage::dialog("Preference/MISC", IDC_DOCUMENTSWITCHER_STATIC), misc);
		auto *switcherColumn = new QVBoxLayout(switcherGroup);
		auto *enableSwitcher = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_ENABLEDOCSWITCHER), switcherGroup);
		enableSwitcher->setObjectName(QStringLiteral("docSwitcherEnable"));
		auto *switcherMRU = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_STYLEMRU), switcherGroup);
		switcherMRU->setObjectName(QStringLiteral("docSwitcherMRU"));
		enableSwitcher->setChecked(_preferences.value(docSwitcherKey, true).toBool());
		switcherMRU->setChecked(_preferences.value(docSwitcherMRUKey, true).toBool());
		switcherMRU->setEnabled(enableSwitcher->isChecked());
		connect(enableSwitcher, &QCheckBox::toggled, &dialog, [this, switcherMRU](bool checked) {
			_preferences.setValue(docSwitcherKey, checked);
			if (!checked)
				switcherMRU->setChecked(false);
			switcherMRU->setEnabled(checked);
		});
		connect(switcherMRU, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(docSwitcherMRUKey, checked);
		});
		switcherColumn->addWidget(enableSwitcher);
		switcherColumn->addWidget(switcherMRU);
		miscLayout->addWidget(switcherGroup, 0, Qt::AlignLeading);
		// IDC_DOCUMENTPEEK_STATIC group of the original, sitting right under
		// Document Switcher in preference.rc. The two boxes are independent —
		// preferenceDlg.cpp toggles them without any dependency — both default
		// off like NppGUI, both apply live to every hover and persist through
		// the same QSettings layer as the switcher pair.
		auto *peekerGroup = new QGroupBox(NppUiLanguage::dialog("Preference/MISC", IDC_DOCUMENTPEEK_STATIC), misc);
		auto *peekerColumn = new QVBoxLayout(peekerGroup);
		auto *peekOnTab = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_ENABLEDOCPEEKER), peekerGroup);
		peekOnTab->setObjectName(QStringLiteral("docPeekOnTab"));
		auto *peekOnMap = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_ENABLEDOCPEEKONMAP), peekerGroup);
		peekOnMap->setObjectName(QStringLiteral("docPeekOnMap"));
		peekOnTab->setChecked(_preferences.value(docPeekOnTabKey, false).toBool());
		peekOnMap->setChecked(_preferences.value(docPeekOnMapKey, false).toBool());
		connect(peekOnTab, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(docPeekOnTabKey, checked);
		});
		connect(peekOnMap, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(docPeekOnMapKey, checked);
		});
		peekerColumn->addWidget(peekOnTab);
		peekerColumn->addWidget(peekOnMap);
		miscLayout->addWidget(peekerGroup, 0, Qt::AlignLeading);
		// preference.rc order of the original: the system tray choice row —
		// IDC_COMBO_SYSTRAY_ACTION_CHOICE with the IDC_SYSTRAY_STATIC caption —
		// sits under the Document Peeker group, above the rendering mode row
		// and Mute all sounds. The four positions are the exact
		// sta_none/sta_minimize/sta_close/sta_minimize_close indices of
		// NppGUI::_isMinimizedToTray in their original order, the selection
		// persists at once like the CBN_SELCHANGE write of preferenceDlg.cpp
		// and applies live to every later minimize or system close.
		auto *trayRow = new QHBoxLayout;
		auto *trayChoice = new QComboBox(misc);
		trayChoice->setObjectName(QStringLiteral("trayMode"));
		for (int position = 0; position < 4; ++position)
			trayChoice->addItem(NppUiLanguage::combo("Preference/MISC", IDC_COMBO_SYSTRAY_ACTION_CHOICE, position), position);
		trayChoice->setCurrentIndex(NppSystemTray::mode(_preferences));
		auto *trayLabel = new QLabel(NppUiLanguage::dialog("Preference/MISC", IDC_SYSTRAY_STATIC), misc);
		trayLabel->setBuddy(trayChoice);
		trayRow->addWidget(trayChoice);
		trayRow->addWidget(trayLabel);
		trayRow->addStretch();
		miscLayout->addLayout(trayRow);
		connect(trayChoice, &QComboBox::currentIndexChanged, &dialog, [this, trayChoice](int index) {
			_preferences.setValue(NppSystemTray::key, trayChoice->itemData(index).toInt());
		});
		// preference.rc order of the original: "Mute all sounds" sits between
		// the auto-updater row and the encoding autodetection box. The flag is
		// a plain toggle like IDC_CHECK_MUTE_SOUNDS of preferenceDlg.cpp — no
		// dependencies, live for every later audible hint, persisted at once.
		auto *mute = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_MUTE_SOUNDS), misc);
		mute->setObjectName(QStringLiteral("muteSounds"));
		mute->setChecked(NppMuteSounds::muted(_preferences));
		connect(mute, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(NppMuteSounds::key, checked);
		});
		miscLayout->addWidget(mute);
		// preference.rc order of the original: the encoding autodetection box
		// sits above Save All confirm. Toggling it only decides FUTURE reads —
		// exactly like upstream, already open documents are never re-decoded.
		auto *detect = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_DETECTENCODING), misc);
		detect->setObjectName(QStringLiteral("detectEncoding"));
		detect->setChecked(_preferences.value(detectEncodingKey, true).toBool());
		connect(detect, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(detectEncodingKey, checked);
		});
		miscLayout->addWidget(detect);
		// preference.rc order of the original: "Show only filename in title
		// bar" sits between the encoding autodetection and the Save All
		// confirm. The toggle is live like NPPM_INTERNAL_UPDATETITLEBAR of
		// preferenceDlg.cpp — the caption of the current document follows at
		// once — and persists through the same flat ini layer as the other
		// MISC flags.
		auto *shortTitle = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_SHORTTITLE), misc);
		shortTitle->setObjectName(QStringLiteral("shortTitleBar"));
		shortTitle->setChecked(NppShortTitle::enabled(_preferences));
		connect(shortTitle, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(NppShortTitle::key, checked);
			if (auto *page = currentDocument())
				updateWindowTitle(page);
		});
		miscLayout->addWidget(shortTitle);
		auto *confirm = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_SAVEALLCONFIRM), misc);
		confirm->setChecked(_preferences.value(saveAllConfirmation, true).toBool());
		connect(confirm, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(saveAllConfirmation, checked);
		});
		miscLayout->addWidget(confirm);
		auto *symlinks = new QCheckBox(NppUiLanguage::dialog("Preference/MISC", IDC_CHECK_ALOOWSIMLINKFAW), misc);
		symlinks->setChecked(_preferences.value(workspaceSymlinks, false).toBool());
		connect(symlinks, &QCheckBox::toggled, &dialog, [this](bool checked) {
			_preferences.setValue(workspaceSymlinks, checked);
			_workspace->tree()->setAllowSymlinks(checked);
		});
		miscLayout->addWidget(symlinks);
		auto *sessionRow = new QHBoxLayout;
		auto *sessionLabel = new QLabel(NppUiLanguage::dialog("Preference/MISC", IDC_SESSIONFILEEXT_STATIC), misc);
		auto *sessionEdit = new QLineEdit(_preferences.value(sessionFileExtension).toString(), misc);
		sessionEdit->setObjectName("sessionFileExt");
		sessionLabel->setBuddy(sessionEdit);
		sessionRow->addWidget(sessionLabel);
		sessionRow->addWidget(sessionEdit);
		sessionRow->addStretch();
		miscLayout->addLayout(sessionRow);
		connect(sessionEdit, &QLineEdit::textChanged, &dialog, [this](const QString &text) {
			_preferences.setValue(sessionFileExtension, text);
		});
		auto *workspaceRow = new QHBoxLayout;
		auto *workspaceLabel = new QLabel(NppUiLanguage::dialog("Preference/MISC", IDC_WORKSPACEFILEEXT_STATIC), misc);
		auto *workspaceEdit = new QLineEdit(_preferences.value(workspaceFileExtension).toString(), misc);
		workspaceEdit->setObjectName("workspaceFileExt");
		workspaceLabel->setBuddy(workspaceEdit);
		workspaceRow->addWidget(workspaceLabel);
		workspaceRow->addWidget(workspaceEdit);
		workspaceRow->addStretch();
		miscLayout->addLayout(workspaceRow);
		connect(workspaceEdit, &QLineEdit::textChanged, &dialog, [this](const QString &text) {
			_preferences.setValue(workspaceFileExtension, text);
		});
		miscLayout->addStretch();
		pages->addWidget(misc);
			fitCategoriesWidth();
			categories->setCurrentRow(row >= 0 && row < categories->count() ? row : (_preferencePage < 0 ? pages->indexOf(misc) : qMin(_preferencePage, categories->count() - 1)));
		};
		rebuild();
		// Never open wider or taller than the available desktop: the pages
		// scroll inside their scroll area, the category column and the Close
		// button stay reachable, and roomy desktops are unaffected because
		// the cap only ever shrinks the natural content size.
		if (const QScreen *screen = dialog.screen())
		{
			const QRect available = screen->availableGeometry();
			const QSize hint = dialog.sizeHint();
			if (hint.width() > available.width() || hint.height() > available.height())
				dialog.resize(qMin(hint.width(), available.width()), qMin(hint.height(), available.height()));
		}
		const QPointer<QWidget> focusBefore = QApplication::focusWidget();
		dialog.exec();
		// Upstream writes config.xml when the dialog closes (75008a8cb) — on
		// both the Close button and IDCANCEL, because the edits already
		// applied live and nothing rolls back. The port applies live the same
		// way, so every close path through this exec (Close, Escape, the
		// window button) must leave the accepted edits durable: QSettings
		// otherwise buffers ini writes until destruction, and a process dying
		// right here would lose the whole session's settings.
		_preferences.sync();
		_preferencePage = categories->currentRow();
		restoreFocusAfterDialog(focusBefore);
	});
	onCommand(IDM_SETTING_SHORTCUT_MAPPER, [this] { showShortcutMapper(); });
	onCommand(IDM_SETTING_OPENPLUGINSDIR, [this] { openPluginsFolder(); });
	onCommand(IDM_SETTING_IMPORTPLUGIN, [this] { importPlugins(); });
}

bool PreviewWindow::confirmSaveAll()
{
	if (!_preferences.value(saveAllConfirmation, true).toBool())
		return true;

	const auto caption = [](int id) { return NppUiLanguage::dialog("DoSaveAll", id); };
	QMessageBox dialog(QMessageBox::Question, NppUiLanguage::attribute("DoSaveAll", "title"),
		caption(1766), QMessageBox::NoButton, this);
	dialog.setTextFormat(Qt::PlainText);
	auto *yes = dialog.addButton(caption(6), QMessageBox::YesRole);
	auto *always = dialog.addButton(caption(4), QMessageBox::YesRole);
	auto *no = dialog.addButton(caption(7), QMessageBox::NoRole);
	dialog.setDefaultButton(yes);
	dialog.setEscapeButton(no);
	dialog.exec();
	if (dialog.clickedButton() == always)
		_preferences.setValue(saveAllConfirmation, false);
	return dialog.clickedButton() == yes || dialog.clickedButton() == always;
}

// Notepad_plus.cpp clearChangesHistory: the original drops the undo buffer and
// restarts change history with the same flags. In this Scintilla emptying the
// undo buffer also resets the save point, so a document whose text still
// differs from disk would lose its unsaved indicator; the dirtyBeyondUndo
// flag captured before the reset keeps Ctrl+W/Ctrl+S semantics intact until
// the buffer matches a disk revision again.

// Helpers of the shortcuts.xml machinery, defined further below.
namespace {
QByteArray serializeShortcutsXml(QDomDocument &doc, const QByteArray &originalBytes);
QString boolYesNo(bool value);
QDomDocument parseShortcutsXml(const QByteArray &bytes, bool *ok);
}

// Playback of one macro on the active editor. Mirrors the original loop of
// command(IDM_MACRO_PLAYBACKRECORDEDMACRO): every newly touched document
// opens one undo action, so a single Undo reverts the whole playback per
// document; type-2 steps trigger the recorded menu command on the port;
// type-3 steps (saved find/replace commands) replay through the interactive
// implementations, including the file/project/opened-document operations.
void PreviewWindow::macroPlayback(const NppMacro::Macro &macro, QVector<sptr_t> *sharedUndoDocs)
{
	auto *editor = currentDocument();
	if (!editor)
		return;
	_playingBackMacro = true;
	NppMacro::SavedSnR snr;
	// The undo-action list either belongs to this single playback or is shared
	// across the repetitions of a multiple run (the docs4EndUA parameter of the
	// original): a shared list ends its actions once after the LAST iteration,
	// so one Ctrl+Z undoes the whole repeated run.
	QVector<sptr_t> localOpened;
	QVector<sptr_t> &opened = sharedUndoDocs ? *sharedUndoDocs : localOpened;
	sptr_t lastDoc = -1;
	for (const NppMacro::Step &step : macro)
	{
		editor = currentDocument();
		if (!editor)
			break;
		const sptr_t doc = editor->send(SCI_GETDOCPOINTER, 0, 0);
		if (doc != lastDoc)
		{
			lastDoc = doc;
			if (!opened.contains(doc))
			{
				editor->send(SCI_BEGINUNDOACTION, 0, 0);
				opened.append(doc);
			}
		}
		if (!NppMacro::validateStep(step))
			continue; // malformed input never reaches Scintilla or the menu
		if (step.type == 2)
		{
			// mtMenuCommand of the original: message is 0 and the command id
			// travels in wParam — PlayBack posts WM_COMMAND with it.
			if (auto *item = _menus.command(static_cast<int>(step.wParam)))
				item->trigger();
		}
		else if (step.type == 3)
		{
			execSavedMacroCommand(step, snr);
		}
		else if (NppMacro::isMacroable(step.message, step.type == 1 ? 1 : 0))
		{
			// A recorded SCI_PASTE replays through the same one-snapshot path
			// as a live paste — a textless clipboard stays the upstream no-op
			// and a one-shot source is read exactly once.
			if (step.message == SCI_PASTE)
			{
				pasteSnapshot(editor);
				continue;
			}
			// The PlayBack loop of the original runs only macroable Scintilla
			// messages; anything else in the file (unknown numbers, type
			// mismatches) is skipped rather than executed blindly.
			if (step.type == 1)
				NppRegexUnicode::send(editor, step.message, step.wParam, reinterpret_cast<sptr_t>(step.sParam.constData()));
			else
				NppRegexUnicode::send(editor, step.message, step.wParam, step.lParam);
		}
	}
	if (!sharedUndoDocs)
		endMacroUndoActions(opened);
	_playingBackMacro = false;
}

// execSavedCommand of the original, scoped to what this port can faithfully
// perform: the steps accumulate into the SavedSnR environment exactly like
// the Win32 dialog fields, and IDC_FRCOMMAND_EXEC runs the command through
// the same search engine the interactive dialog uses. Supported in-document
// commands of the original: find next/prev (IDOK/IDC_FINDNEXT/IDC_FINDPREV),
// replace once (IDREPLACE), replace all in the current document
// (IDREPLACEALL), mark all (IDCMARKALL) and the file/project/opened-document
// scan operations, each replayed through the interactive implementation so
// the confirmations and refusal paths match the original.
void PreviewWindow::execSavedMacroCommand(const NppMacro::Step &step, NppMacro::SavedSnR &snr)
{
	switch (step.message)
	{
		case 1700: // IDC_FRCOMMAND_INIT
			snr.reset();
			return;
		case 1601: // IDFINDWHAT
			snr.find = step.sParam;
			return;
		case 1602: // IDREPLACEWITH
			snr.replace = step.sParam;
			return;
		case 1625: // IDNORMAL — carries the search type in its numeric payload
			snr.searchType = static_cast<int>(step.lParam);
			return;
		case 1702: // IDC_FRCOMMAND_BOOLEANS
			snr.booleans = static_cast<unsigned>(step.lParam);
			return;
		case 1652: // IDD_FINDINFILES_FILTERS_COMBO — the file-type masks
			snr.filters = step.sParam;
			return;
		case 1653: // IDD_FINDINFILES_DIR_COMBO — the directory of a file scan
			snr.directory = step.sParam;
			return;
		case 1701: // IDC_FRCOMMAND_EXEC — the command is in the numeric payload
			break;
		default:
			return;
	}
	auto *page = currentDocument();
	if (!page)
		return;
	// The upstream bits, from FindReplaceDlg_rc.h. IDF_WHICH_DIRECTION means
	// DIR_DOWN when SET (FindReplaceDlg.h: DIR_DOWN=true, DIR_UP=false) — the
	// recorded bit is the FORWARD direction.
	const unsigned wholeWord = snr.booleans & 1;   // IDF_WHOLEWORD
	const unsigned matchCase = snr.booleans & 2;   // IDF_MATCHCASE
	const unsigned purgeMarks = snr.booleans & 4;  // IDF_PURGE_CHECK
	const unsigned bookmarkLine = snr.booleans & 16; // IDF_MARKLINE_CHECK
	const unsigned inSelection = snr.booleans & 128; // IDF_IN_SELECTION_CHECK
	const unsigned wrap = snr.booleans & 256;      // IDF_WRAP
	const unsigned downwards = snr.booleans & 512; // IDF_WHICH_DIRECTION — set means down
	const unsigned dotNewline = snr.booleans & 1024; // IDF_REDOTMATCHNL
	unsigned flags = 0;
	if (wholeWord)
		flags |= FindDialog::WholeWord;
	if (matchCase)
		flags |= FindDialog::MatchCase;
	if (dotNewline)
		flags |= FindDialog::DotNewline;
	if (wrap)
		flags |= FindDialog::Wrap;
	if (inSelection)
		flags |= FindDialog::InSelection;
	if (bookmarkLine)
		flags |= FindDialog::BookmarkLine;
	if (purgeMarks)
		flags |= FindDialog::PurgeMarks;
	const auto mode = static_cast<unsigned>(snr.searchType == 1 ? FindDialog::Mode::Extended
		: snr.searchType == 2 ? FindDialog::Mode::Regex : FindDialog::Mode::Normal);
	// WM_FRSAVE_INT of the original stores the value in lParam — see
	// NppBigSwitch.cpp: recordedMacroStep(wParam, 0, lParam, ..., mtSavedSnR).
	const int command = static_cast<int>(step.lParam);
	// execSavedCommand of the original: IDOK honours the recorded direction,
	// legacy IDC_FINDNEXT/IDC_FINDPREV force theirs; a regex upward single
	// search or replace is a no-action step upstream (the power-user setting
	// gates it there; the port engine rejects backward regex itself).
	if (command == 1615) // IDCMARKALL — the interactive marking path of the port
	{
		QString hint;
		bool succeeded = false;
		const QString message = markAll(snr.find, mode, flags, hint, succeeded);
		if (!message.isEmpty())
			statusBar()->showMessage(message, 3000);
		return;
	}
	if (command == 1633) // IDC_CLEAR_ALL — the interactive clearing path
	{
		NppMark::clear(*page, inSelection != 0, bookmarkLine != 0);
		return;
	}
	// The multi-document and file-scan commands of execSavedCommand of the
	// original (FindReplaceDlg.cpp:4760-4804). They run through the very same
	// interactive implementations of the port, including their confirmations.
	if (command == 1636 || command == 1641) // IDC_FINDALL_OPENEDFILES / IDC_FINDALL_CURRENTFILE
	{
		unsigned findFlags = flags;
		if (!(inSelection && command == 1641))
			findFlags &= ~FindDialog::InSelection;
		findAll(snr.find, mode, findFlags, command == 1636);
		return;
	}
	if (command == 1635) // IDC_REPLACE_OPENEDFILES — gated by the same setting as the dialog checkbox
	{
		if (_preferences.value("Search/ConfirmReplaceAllOpen", true).toBool() && !findConfirmReplaceInOpenDocs(this))
			return;
		intptr_t replaced = 0;
		auto message = replaceAllInOpenedDocs(snr.find, snr.replace, mode, flags, &replaced);
		message.replace(QStringLiteral("$INT_REPLACE$"), QString::number(replaced));
		if (!message.isEmpty())
			statusBar()->showMessage(message, 3000);
		return;
	}
	if (command == 1656 || command == 1660 || command == 1665 || command == 1666)
	{
		// IDD_FINDINFILES_FIND_BUTTON / REPLACEINFILES / REPLACEINPROJECTS /
		// FINDINPROJECTS: the file-scan operations. The recorded directory,
		// filters, recursion, hidden-folder and panel bits of the saved
		// environment select the scope, exactly like execSavedCommand reading
		// them back into _env.
		const bool project = command == 1665 || command == 1666;
		const bool replace = command == 1660 || command == 1665;
		const QString folder = QString::fromUtf8(snr.directory);
		const QString type = QString::fromUtf8(snr.filters);
		if (replace)
		{
			const bool confirmed = project ? findConfirmReplaceInProjects(this)
				: findConfirmReplaceInFiles(this, folder, type.isEmpty() ? QStringLiteral("*.*") : type);
			if (!confirmed)
				return;
		}
		FindDialog::FileRequest request;
		request.pattern = QString::fromUtf8(snr.find);
		request.replacement = QString::fromUtf8(snr.replace);
		request.filters = type;
		request.directory = folder.isEmpty() ? folder : QDir().absoluteFilePath(folder);
		request.mode = static_cast<FindDialog::Mode>(mode);
		request.flags = flags;
		request.recursive = (snr.booleans & 32) != 0;  // IDF_FINDINFILES_RECURSIVE_CHECK
		request.hidden = (snr.booleans & 64) != 0;     // IDF_FINDINFILES_INHIDDENDIR_CHECK
		request.replace = replace;
		request.project = project;
		if (project)
		{
			// The panel bits share their numeric values with the
			// in-selection/wrap/direction bits of the in-document operations —
			// the command selects the reading, like in the original.
			if (snr.booleans & 128)
				request.panels |= 1; // IDF_FINDINFILES_PROJECT1_CHECK
			if (snr.booleans & 256)
				request.panels |= 2; // IDF_FINDINFILES_PROJECT2_CHECK
			if (snr.booleans & 512)
				request.panels |= 4; // IDF_FINDINFILES_PROJECT3_CHECK
			request.recursive = true;
			request.hidden = true;
		}
		const auto message = replace ? replaceFiles(request) : findFiles(request);
		if (!message.isEmpty())
			statusBar()->showMessage(message, 3000);
		return;
	}
	unsigned action;
	bool backwards = false;
	if (command == 1609) // IDREPLACEALL
		action = static_cast<unsigned>(FindDialog::Action::ReplaceAll);
	else if (command == 1614) // IDCCOUNTALL
		action = static_cast<unsigned>(FindDialog::Action::Count);
	else if (command == 1608) // IDREPLACE
	{
		// processReplace of the original: the replacement stays a replacement
		// in either direction — backwards selects the engine option, never
		// turns the step into a plain find.
		action = static_cast<unsigned>(FindDialog::Action::Replace);
		backwards = !downwards;
	}
	else if (command == 1) // IDOK — direction from the recorded booleans
	{
		backwards = !downwards;
		action = static_cast<unsigned>(backwards ? FindDialog::Action::Previous : FindDialog::Action::Next);
	}
	else if (command == 1723) // IDC_FINDNEXT — legacy: forced down in the original
		action = static_cast<unsigned>(FindDialog::Action::Next);
	else if (command == 1721) // IDC_FINDPREV — legacy: forced up in the original
	{
		action = static_cast<unsigned>(FindDialog::Action::Previous);
		backwards = true;
	}
	else
		return; // unknown or malformed execution step: skipped, as in the original
	if (backwards)
		flags |= FindDialog::Backwards;
	if (backwards && snr.searchType == 2
		&& (command == 1 || command == 1721 || command == 1608 || command == 1723))
		return; // regex backward search disabled upstream: a no-action step
	intptr_t count = 0;
	const auto *result = _search(page, action, mode, flags, snr.find.constData(), snr.replace.constData(), &count);
	// The playback routes the saved steps through the same dialog commands of
	// the original — an FSNotFound outcome rings and flashes there exactly
	// like the interactive operation it replays.
	findStatusFeedback(result);
	// execSavedCommand of the original surfaces the outcome of the bulk
	// operations on the status bar — count and replace-all produce their
	// localized N-instantiated messages there.
	if ((command == 1614 || command == 1609) && count >= 0)
	{
		auto message = NppSearchMessages::text(result);
		message.replace(QStringLiteral("$INT_REPLACE$"), QString::number(count));
		// getScopeInfoForStatusBar of the original: the trailing scope words
		// follow the in-selection/wrap/direction of the saved environment.
		const char *scope = inSelection ? "find-status-scope-selection" : wrap ? "find-status-scope-all" :
			!downwards ? "find-status-scope-backward" : "find-status-scope-forward";
		message += u' ' + NppUiLanguage::misc(scope);
		if (!message.isEmpty())
			statusBar()->showMessage(message, 3000);
	}
}

// Completes the undo actions the playback opened, on whichever live editor of
// either view still shows the document (the invisible-view swap of the
// original). Documents whose tab no longer exists are skipped.
void PreviewWindow::endMacroUndoActions(QVector<sptr_t> &opened)
{
	while (!opened.isEmpty())
	{
		const sptr_t doc = opened.takeLast();
		bool ended = false;
		for (DocumentTabs *view : _views)
		{
			if (!view || ended)
				continue;
			for (int i = 0; i < view->count() && !ended; ++i)
			{
				auto *page = static_cast<DocumentPage *>(view->widget(i));
				if (page && page->send(SCI_GETDOCPOINTER, 0, 0) == doc)
				{
					page->send(SCI_ENDUNDOACTION, 0, 0);
					ended = true;
				}
			}
		}
	}
}

// The loop of WM_MACRODLGRUNMACRO of the original: a fixed count, or until
// the end of file with the no-progress protection — line movement must be
// monotonic, and one pass that neither moves the caret line nor deletes a
// single line ends the run even before EOF.
// The loop of WM_MACRODLGRUNMACRO of the original: a fixed count, or until
// the end of file. All iterations share one undo-action list, closed once
// after the last pass — a single Ctrl+Z undoes the whole run, however many
// iterations it had. The EOF mode tracks monotonic line movement exactly like
// the original: the pass on the last line still executes, movement direction
// must not flip, and a pass that neither moves the caret line nor deletes a
// line ends the run.
void PreviewWindow::macroPlaybackRepeated(bool untilEof, int times, const NppMacro::Macro &macro)
{
	auto *page = currentDocument();
	if (!page)
		return;
	QVector<sptr_t> docs;
	if (!untilEof)
	{
		for (int i = 0; i < times; ++i)
		{
			macroPlayback(macro, &docs);
			if (!currentDocument())
				break;
		}
		endMacroUndoActions(docs);
		return;
	}
	// The until-EOF branch of WM_MACRODLGRUNMACRO, statement by statement.
	sptr_t lastLine = page->send(SCI_GETLINECOUNT, 0, 0) - 1;
	sptr_t currLine = page->send(SCI_LINEFROMPOSITION, page->send(SCI_GETCURRENTPOS, 0, 0), 0);
	sptr_t deltaLastLine = 0;
	sptr_t deltaCurrLine = 0;
	bool cursorMovedUp = false;
	int counter = 0;
	for (;;)
	{
		macroPlayback(macro, &docs);
		++counter;
		page = currentDocument();
		if (!page)
			break;
		if (counter > 2 && cursorMovedUp != (deltaCurrLine < 0) && deltaLastLine >= 0)
			break; // non-monotonic movement: no guaranteed termination
		cursorMovedUp = deltaCurrLine < 0;
		deltaLastLine = page->send(SCI_GETLINECOUNT, 0, 0) - 1 - lastLine;
		deltaCurrLine = page->send(SCI_LINEFROMPOSITION, page->send(SCI_GETCURRENTPOS, 0, 0), 0) - currLine;
		if (!deltaCurrLine && deltaLastLine >= 0)
			break; // no line movement and no lines removed
		if (deltaLastLine < deltaCurrLine)
			lastLine += deltaLastLine;
		currLine += deltaCurrLine;
		if (currLine > lastLine || currLine < 0
			|| (!deltaCurrLine && currLine == 0 && (deltaLastLine >= 0 || cursorMovedUp)))
			break;
	}
	endMacroUndoActions(docs);
}

// Parses the <Macros> section of an already loaded shortcuts.xml document,
// applying the EOL normalization of Parameters.cpp getActions() so that old
// macros recorded against CRLF/LF text replay with the document-aware
// SCI_NEWLINE and never double the line break. Steps of type 3 are kept for
// fidelity of the data but skipped at playback.
void PreviewWindow::loadMacros(const QDomDocument &doc, QVector<NamedMacro> *target)
{
	const bool member = !target || target == &_namedMacros;
	if (member)
	{
		// Dropping the in-memory list must detach the menu rows first: the
		// actions are owned by the menu, and rebuilding on top of them would
		// duplicate every entry on every reload.
		for (NamedMacro &macro : _namedMacros)
		{
			if (macro.action)
			{
				if (_macroMenu)
					_macroMenu->removeAction(macro.action);
				delete macro.action;
				macro.action = nullptr;
			}
		}
	}
	QVector<NamedMacro> &out = target ? *target : _namedMacros;
	out.clear();
	const auto root = doc.documentElement();
	if (root.isNull() || root.tagName() != QStringLiteral("NotepadPlus"))
		return;
	for (auto node = root.firstChildElement(QStringLiteral("Macros")).firstChildElement(QStringLiteral("Macro"));
		!node.isNull(); node = node.nextSiblingElement(QStringLiteral("Macro")))
	{
		NamedMacro macro;
		macro.name = node.attribute(QStringLiteral("name"));
		macro.ctrl = node.attribute(QStringLiteral("Ctrl")) == QStringLiteral("yes");
		macro.alt = node.attribute(QStringLiteral("Alt")) == QStringLiteral("yes");
		macro.shift = node.attribute(QStringLiteral("Shift")) == QStringLiteral("yes");
		macro.key = node.attribute(QStringLiteral("Key")).toInt();
		for (auto action = node.firstChildElement(QStringLiteral("Action")); !action.isNull();
			action = action.nextSiblingElement(QStringLiteral("Action")))
		{
			// The input boundary of the original's PlayBack, closed at load:
			// the type is one of the four literal encodings, every numeric
			// attribute must parse, and nothing malformed reaches the macro —
			// validateStep at playback is the second net, this is the first.
			bool typeOk = false, messageOk = false, wOk = false, lOk = false;
			const int type = action.attribute(QStringLiteral("type")).toInt(&typeOk);
			const int message = action.attribute(QStringLiteral("message")).toInt(&messageOk);
			const auto wParam = action.attribute(QStringLiteral("wParam")).toULongLong(&wOk);
			const auto lParam = action.attribute(QStringLiteral("lParam")).toLongLong(&lOk);
			// Empty numeric attributes are the normal case of hand-written and
			// original files alike — they mean zero; present-but-broken values
			// invalidate the step.
			const auto present = [](const QDomElement &el, const char *name) {
				return el.hasAttribute(QString::fromLatin1(name)) && !el.attribute(QString::fromLatin1(name)).isEmpty();
			};
			if (!typeOk || type < 0 || type > 3)
				continue;
			if (present(action, "message") && !messageOk)
				continue;
			if (present(action, "wParam") && !wOk)
				continue;
			if (present(action, "lParam") && !lOk)
				continue;
			NppMacro::Step step;
			step.type = type;
			step.message = message;
			step.wParam = wParam;
			step.lParam = lParam;
			step.sParam = action.attribute(QStringLiteral("sParam")).toUtf8();
			// Length-encoded string messages (ADDTEXT/APPENDTEXT carry the byte
			// count in wParam) must fit inside their own sParam bytes —
			// otherwise playback would read past the string.
			if (step.type == 1 && NppMacro::isLengthEncoded(step.message)
				&& step.wParam > static_cast<uptr_t>(step.sParam.size()))
				continue;
			if (step.type == 1)
			{
				if (step.message == SCI_REPLACESEL)
					NppMacro::appendLoadedStep(macro.steps, step);
				else
					macro.steps.append(step);
			}
			else
				macro.steps.append(step);
		}
		if (!macro.name.isEmpty() && !macro.steps.isEmpty())
			out.append(macro);
	}
}

// Inserts the named macros into the Macro menu after the static commands,
// exactly like addCurrentMacro of the original: ids start at ID_MACRO, each
// entry is executable through its own shortcut when one is assigned.
void PreviewWindow::rebuildMacroMenu()
{
	if (!_macroMenu)
		return;
	for (NamedMacro &macro : _namedMacros)
	{
		if (macro.action)
		{
			_macroMenu->removeAction(macro.action);
			delete macro.action;
			macro.action = nullptr;
		}
	}
	QAction *tail = _menus.command(IDM_MACRO_RUNMULTIMACRODLG);
	if (_namedMacros.isEmpty())
		return;
	auto *separator = _macroMenu->insertSeparator(nullptr);
	for (int i = 0; i < _namedMacros.size(); ++i)
	{
		NamedMacro &macro = _namedMacros[i];
		auto *item = new QAction(macro.name, _macroMenu);
		RunUserCommand keyCarrier;
		keyCarrier.ctrl = macro.ctrl;
		keyCarrier.alt = macro.alt;
		keyCarrier.shift = macro.shift;
		keyCarrier.key = macro.key;
		const QKeySequence sequence = keyCarrier.sequence();
		if (!sequence.isEmpty())
			item->setShortcut(sequence);
		const int index = i;
		connect(item, &QAction::triggered, this, [this, index] { runNamedMacro(index); });
		_macroMenu->addAction(item);
		macro.action = item;
		if (i == _namedMacros.size() - 1)
			macro.action->setData(QStringLiteral("macro:%1").arg(index));
	}
	(void)separator;
	(void)tail;
}

// Shared read-merge-write machinery of shortcuts.xml. Writers serialize on
// the sidecar flock, merge into the CURRENT confirmed document, preserve all
// unknown XML nodes/attributes/comments through QDomDocument, publish through
// QSaveFile and atomically refresh the trust hash before releasing the lock.
template <typename Edit>
bool PreviewWindow::updateShortcutsXml(Edit &&edit, QString *errorOut)
{
	const QString profileDirectory = QFileInfo(_preferences.fileName()).absolutePath();
	const QString path = profileDirectory + QStringLiteral("/shortcuts.xml");
	const auto refuse = [&](const QString &key) {
		const QString error = NppUiLanguage::port(key.toLatin1().constData());
		if (errorOut)
			*errorOut = error;
		return false;
	};
	QFile lockFile(profileDirectory + QStringLiteral("/shortcuts.xml.lock"));
	if (!lockFile.open(QIODevice::ReadWrite))
		return refuse(QStringLiteral("run.save-write"));
	const int lockFd = lockFile.handle();
	if (lockFd < 0 || ::flock(lockFd, LOCK_EX) != 0)
		return refuse(QStringLiteral("run.save-write"));
	const auto unlock = qScopeGuard([lockFd] { if (lockFd >= 0) ::flock(lockFd, LOCK_UN); });

	QFile file(path);
	const bool exists = file.exists();
	QByteArray current;
	if (exists)
	{
		if (!file.open(QIODevice::ReadOnly))
			return refuse(QStringLiteral("run.save-read"));
		current = file.readAll();
		file.close();
	}
	QDomDocument doc;
	if (!exists)
	{
		if (_shortcutsLoadExisted || !_shortcutsBaseline.isEmpty())
			return refuse(QStringLiteral("run.save-removed"));
		doc.appendChild(doc.createProcessingInstruction(QStringLiteral("xml"), QStringLiteral("version=\"1.0\" encoding=\"UTF-8\"")));
		doc.appendChild(doc.createElement(QStringLiteral("NotepadPlus")));
	}
	else
	{
		bool parsedOk = false;
		doc = parseShortcutsXml(current, &parsedOk);
		if (!parsedOk)
			return refuse(QStringLiteral("run.save-corrupt"));
		if (doc.documentElement().tagName() != QStringLiteral("NotepadPlus"))
			return refuse(QStringLiteral("run.save-wrongroot"));
		const QString hash = QString::fromLatin1(QCryptographicHash::hash(current, QCryptographicHash::Sha256).toHex());
		const QSettings freshSettings(_preferences.fileName(), QSettings::IniFormat);
		const QString trusted = freshSettings.value(QStringLiteral("run/shortcutsTrustedHash")).toString();
		if (trusted.isEmpty() || trusted != hash)
			return refuse(QStringLiteral("run.save-unvalidated"));
	}
	if (!edit(doc))
		return false;
	QSaveFile out(path);
	if (!out.open(QIODevice::WriteOnly))
		return refuse(QStringLiteral("run.save-write"));
	const QByteArray bytes = serializeShortcutsXml(doc, current);
	if (out.write(bytes) != bytes.size())
		return refuse(QStringLiteral("run.save-write"));
	if (!out.commit())
		return refuse(QStringLiteral("run.save-write"));
	_shortcutsBaseline = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
	_shortcutsLoadExisted = true;
	_preferences.setValue(QStringLiteral("run/shortcutsTrustedHash"), _shortcutsBaseline);
	_preferences.sync();
	return true;
}

// Saves one named macro into shortcuts.xml under the same instance lock as
// the user commands: merge into the CURRENT confirmed on-disk document, keep
// every foreign section and every existing key binding untouched, refuse a
// corrupted or unvalidated file. The XML format is exactly insertMacro of
// the original: a <Macro> element with the key attributes and one <Action>
// per step, string payloads in the sParam attribute.
bool PreviewWindow::saveMacroToShortcuts(const NamedMacro &macro, QString *errorOut)
{
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		QDomElement section = root.firstChildElement(QStringLiteral("Macros"));
		if (section.isNull())
		{
			section = doc.createElement(QStringLiteral("Macros"));
			root.appendChild(section);
		}
		auto node = doc.createElement(QStringLiteral("Macro"));
		node.setAttribute(QStringLiteral("name"), macro.name);
		node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(macro.ctrl));
		node.setAttribute(QStringLiteral("Alt"), boolYesNo(macro.alt));
		node.setAttribute(QStringLiteral("Shift"), boolYesNo(macro.shift));
		node.setAttribute(QStringLiteral("Key"), macro.key);
		for (const NppMacro::Step &step : macro.steps)
		{
			auto action = doc.createElement(QStringLiteral("Action"));
			action.setAttribute(QStringLiteral("type"), step.type);
			action.setAttribute(QStringLiteral("message"), step.message);
			action.setAttribute(QStringLiteral("wParam"), QString::number(step.wParam));
			// recordedMacroStep of the original zeroes the numeric lParam of string
			// steps: the in-memory value is a process address and must never be
			// written as portable data. Numeric lengths are meaningless for these
			// messages — playback takes exactly the saved sParam bytes.
			action.setAttribute(QStringLiteral("lParam"), step.type == 1 ? QStringLiteral("0") : QString::number(step.lParam));
			// insertMacro of the original writes sParam unconditionally — string
			// payloads matter for type 1 (Scintilla text) and type 3 alike (the
			// 1601/1602 find/replace strings of a saved search command).
			if (step.type == 1 || step.type == 3)
				action.setAttribute(QStringLiteral("sParam"), QString::fromUtf8(step.sParam));
			node.appendChild(action);
		}
		section.appendChild(node);
		return true;
	}, errorOut);
}

// The "Save current recorded macro" dialog of the original: a name and an
// optional shortcut. The key capture covers the same key family the loader
// maps back (letters, digits, F1-F12 with Ctrl/Alt/Shift) — the VK codes of
// shortcuts.xml are shared with the Run user commands.
void PreviewWindow::saveCurrentMacro()
{
	if (_macro.isEmpty() || _recordingMacro)
		return;
	QDialog dialog(this);
	// IDD_SHORTCUT_DLG of the original, localized through the
	// ShortcutMapperSubDialg nativeLang section (title/5006/1/2).
	dialog.setWindowTitle(NppUiLanguage::attribute("ShortcutMapperSubDialg", "title", tr("Shortcut")));
	auto *layout = new QFormLayout(&dialog);
	auto *nameEdit = new QLineEdit(&dialog);
	auto *keyEdit = new QKeySequenceEdit(&dialog);
	keyEdit->setMaximumSequenceLength(1);
	auto *macroCapture = new KeySequenceCaptureFilter;
	keyEdit->installEventFilter(macroCapture);
	macroCapture->setParent(keyEdit);
	layout->addRow(NppUiLanguage::dialog("ShortcutMapperSubDialg", 5006, tr("Name")) + ':', nameEdit);
	layout->addRow(tr("Shortcut:"), keyEdit);
	auto *buttons = new QDialogButtonBox(&dialog);
	buttons->addButton(NppUiLanguage::dialog("ShortcutMapperSubDialg", 1, tr("OK")), QDialogButtonBox::AcceptRole);
	buttons->addButton(NppUiLanguage::dialog("ShortcutMapperSubDialg", 2, tr("Cancel")), QDialogButtonBox::RejectRole);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addRow(buttons);
	wireShortcutSaveValidation(&dialog, nameEdit, keyEdit, macroCapture, buttons);
	if (dialog.exec() != QDialog::Accepted)
		return;
	const QString name = nameEdit->text().trimmed();
	if (name.isEmpty())
		return;
	NamedMacro macro;
	macro.name = name;
	macro.steps = _macro;
	strokeOfSequenceEdit(keyEdit, macroCapture, macro.ctrl, macro.alt, macro.shift, macro.key);
	QString error;
	if (!saveMacroToShortcuts(macro, &error))
	{
		QMessageBox::warning(this, tr("Macro"), error);
		return;
	}
	_namedMacros.append(macro);
	_recordingSaved = true;
	rebuildMacroMenu();
	updateMacroState();
}

// The RunMacroDlg of the original: the combo lists the current recorded
// macro plus every named one, and the two radio buttons choose between a
// fixed count and "until the end of file".
void PreviewWindow::showMultiMacroDialog()
{
	QDialog dialog(this);
	dialog.setWindowTitle(NppUiLanguage::attribute("MultiMacro", "title", tr("Run a Macro Multiple Times")));
	auto *layout = new QVBoxLayout(&dialog);
	// RunMacroDlg.rc of the original: the macro selector row, then the two
	// radio rows — "Run [spin] times" and "Run until the end of file" — with
	// the nativeLang ids 8006/8001/8005/8002 and buttons 1/2.
	auto *macroRow = new QHBoxLayout;
	macroRow->addWidget(new QLabel(NppUiLanguage::dialog("MultiMacro", 8006, tr("Macro to run")), &dialog));
	auto *combo = new QComboBox(&dialog);
	QVector<NppMacro::Macro> choices;
	QStringList names;
	if (!_macro.isEmpty() && !_recordingMacro)
		names.append(tr("Current recorded macro"));
	for (const NamedMacro &macro : _namedMacros)
		names.append(macro.name);
	for (int i = 0; i < names.size(); ++i)
		combo->addItem(names[i]);
	if (!_macro.isEmpty() && !_recordingMacro)
		choices.append(_macro);
	for (const NamedMacro &macro : _namedMacros)
		choices.append(macro.steps);
	if (choices.isEmpty())
		return;
	macroRow->addWidget(combo, 1);
	layout->addLayout(macroRow);
	auto *timesRow = new QHBoxLayout;
	auto *timesRadio = new QRadioButton(NppUiLanguage::dialog("MultiMacro", 8001, tr("Run")), &dialog);
	auto *countSpin = new QSpinBox(&dialog);
	countSpin->setRange(1, 100000);
	countSpin->setValue(1);
	auto *timesLabel = new QLabel(NppUiLanguage::dialog("MultiMacro", 8005, tr("times")), &dialog);
	timesRow->addWidget(timesRadio);
	timesRow->addWidget(countSpin);
	timesRow->addWidget(timesLabel);
	timesRow->addStretch(1);
	layout->addLayout(timesRow);
	auto *eofRadio = new QRadioButton(NppUiLanguage::dialog("MultiMacro", 8002, tr("Run until the end of file")), &dialog);
	timesRadio->setChecked(true);
	layout->addWidget(eofRadio);
	auto *buttons = new QDialogButtonBox(&dialog);
	buttons->addButton(NppUiLanguage::dialog("MultiMacro", 1, tr("Run")), QDialogButtonBox::AcceptRole);
	buttons->addButton(NppUiLanguage::dialog("MultiMacro", 2, tr("Cancel")), QDialogButtonBox::RejectRole);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(buttons);
	if (dialog.exec() != QDialog::Accepted)
		return;
	const int index = combo->currentIndex();
	const bool playingCurrentRecording = !_macro.isEmpty() && !_recordingMacro && index == 0;
	if (!playingCurrentRecording)
	{
		// A file-loaded macro executes confirmed content only — the validation
		// of WM_MACRODLGRUNMACRO. What runs comes from the file, not memory.
		QByteArray bytes;
		if (!trustedShortcutsBytes(&bytes))
			return;
		bool parsedOk = false;
		const QDomDocument doc = parseShortcutsXml(bytes, &parsedOk);
		QVector<NamedMacro> fileMacros;
		if (parsedOk)
			loadMacros(doc, &fileMacros);
		const QString wanted = names.value(index);
		NppMacro::Macro steps;
		bool found = false;
		for (const NamedMacro &macro : fileMacros)
			if (macro.name == wanted)
			{
				steps = macro.steps;
				found = true;
				break;
			}
		if (!found)
		{
			loadUserCommands();
			rebuildMacroMenu();
			updateMacroState();
			return;
		}
		macroPlaybackRepeated(eofRadio->isChecked(), countSpin->value(), steps);
		return;
	}
	macroPlaybackRepeated(eofRadio->isChecked(), countSpin->value(), choices.value(index));
}

void PreviewWindow::toggleMacroRecording()
{
	_recordingMacro = !_recordingMacro;
	// SCI_STARTRECORD/SCI_STOPRECORD of the original go to both views; any
	// document edited during the recording contributes steps.
	for (DocumentTabs *view : _views)
		if (view)
			for (int i = 0; i < view->count(); ++i)
				if (auto *page = static_cast<DocumentPage *>(view->widget(i)))
					page->send(_recordingMacro ? SCI_STARTRECORD : SCI_STOPRECORD, 0, 0);
	if (_recordingMacro)
	{
		_macro.clear();
		_recordingSaved = false;
		statusBar()->showMessage(tr("Macro recording started"), 3000);
	}
	else
		statusBar()->showMessage(tr("Macro recording stopped"), 3000);
	updateMacroState();
}

// checkMacroState() of the original.
void PreviewWindow::updateMacroState()
{
	if (auto *item = _menus.command(IDM_MACRO_STARTRECORDINGMACRO))
		item->setEnabled(!_recordingMacro);
	if (auto *item = _menus.command(IDM_MACRO_STOPRECORDINGMACRO))
		item->setEnabled(_recordingMacro);
	if (auto *item = _menus.command(IDM_MACRO_PLAYBACKRECORDEDMACRO))
		item->setEnabled(!_macro.isEmpty() && !_recordingMacro);
	if (auto *item = _menus.command(IDM_MACRO_SAVECURRENTMACRO))
		item->setEnabled(!_macro.isEmpty() && !_recordingMacro && !_recordingSaved);
	if (auto *item = _menus.command(IDM_MACRO_RUNMULTIMACRODLG))
		item->setEnabled((!_macro.isEmpty() && !_recordingMacro) || !_namedMacros.isEmpty());
}

void PreviewWindow::runNamedMacro(int index)
{
	if (index < 0 || index >= _namedMacros.size())
		return;
	// The shortcuts.xml security validation of WM_MACRODLGRUNMACRO: a macro
	// stored in the profile executes file content, so the confirmation gate
	// of the user commands applies equally. The in-memory recording never
	// touched the file and stays exempt. What runs is the CURRENT confirmed
	// content: if a second instance confirmed an edited or deleted macro, the
	// file decides, exactly like executeUserCommand.
	QByteArray bytes;
	if (!trustedShortcutsBytes(&bytes))
		return;
	const QString name = _namedMacros[index].name;
	bool parsedOk = false;
	const QDomDocument doc = parseShortcutsXml(bytes, &parsedOk);
	NppMacro::Macro steps;
	bool found = false;
	if (parsedOk)
	{
		// Parse into a throwaway list: the menu keeps the in-memory rows,
		// only the executed steps come from the confirmed file.
		QVector<NamedMacro> fileMacros;
		loadMacros(doc, &fileMacros);
		for (const NamedMacro &macro : fileMacros)
			if (macro.name == name)
			{
				steps = macro.steps;
				found = true;
				break;
			}
	}
	if (!found)
	{
		// The confirmed version no longer carries this macro: refresh the menu
		// to the file's truth instead of executing stale memory.
		loadUserCommands();
		rebuildMacroMenu();
		updateMacroState();
		return;
	}
	macroPlayback(steps);
}

void PreviewWindow::clearChangesHistory()
{
	auto *page = currentDocument();
	if (!page)
		return;
	const bool wasDirty = page->send(SCI_GETMODIFY);
	const auto pos = page->send(SCI_GETCURRENTPOS);
	const auto flags = page->send(SCI_GETCHANGEHISTORY);
	page->send(SCI_EMPTYUNDOBUFFER);
	page->send(SCI_SETCHANGEHISTORY, SC_CHANGE_HISTORY_DISABLED);
	page->send(SCI_SETCHANGEHISTORY, flags);
	page->send(SCI_GOTOPOS, pos);
	if (wasDirty)
		page->doc->dirtyBeyondUndo = true;
	// A cloned document shares the undo buffer and markers with its peer; redraw
	// both sides like the original does for the other view.
	for (auto *view : _views)
		for (int i = 0; i < view->count(); ++i)
		{
			auto *peer = static_cast<DocumentPage *>(view->widget(i));
			if (peer != page && peer->doc == page->doc)
				peer->update();
		}
	updateCaption(page, page->isDirty());
	updateSaveActions();
	updateUndoActions(page);
}

bool PreviewWindow::saveDocument(DocumentPage *page)
{
	if (!page->isDirty())
		return false;
	if (page->doc->userReadOnly)
	{
		const auto name = page->doc->source == Source::File ? page->doc->path : page->name();
		showFileError(NppUiLanguage::message("ReadOnlyFileCannotBeSaved", "title"),
			NppUiLanguage::message("ReadOnlyFileCannotBeSaved", "message").replace("$STR_REPLACE$", name), {});
		return false;
	}
	return page->doc->source == Source::File ? writeFile(page, page->doc->path) : saveAs(page);
}

void PreviewWindow::saveAll()
{
	QList<DocumentPage *> dirty;
	for (auto *page : uniqueDocuments(_views[0]))
	{
		if (page->isDirty())
			dirty.append(page);
	}
	if (dirty.isEmpty())
		return;
	if (dirty.size() == 1 && dirty.first() == currentDocument() && !peerIn(dirty.first(), otherView(_tabs)))
	{
		saveDocument(dirty.first());
		return;
	}
	if (!confirmSaveAll())
		return;
	int saved = 0;
	for (auto *page : dirty)
	{
		if (saveDocument(page))
			++saved;
	}
	statusBar()->showMessage(NppUiLanguage::port("file.saved-count").arg(saved).arg(dirty.size()));
}


// fileSaveAs of the original NppIO.cpp:1994-2041 — see save-filters.h for the
// shared model. The dialog carries the real type filters (All types first,
// the document language preselected) and, for the widget dialog, the
// localized file-save-assign-type checkbox whose inverted state persists as
// the saveDlgExtFilterToAllTypes preference of the original. The native KDE
// dialog exposes no custom checkbox — its own platform extension handling is
// honoured instead and the shared finalization never duplicates an extension
// either way.
struct SaveTypeDialogState
{
	NppSaveFilters::Model model;
	QCheckBox *appendBox = nullptr;
	bool appendOn = true;
	int initialIndex = 0;
	// The deferred initial preselection is programmatic: the startup
	// SetFileTypeIndex of the original never rewrites the seeded name (the
	// startup OnTypeChange of Windows is a no-op on the then empty edit), so
	// the extension replacement must stay silent for exactly that application
	// — manual extensions and secondary language extensions survive intact.
	bool applyingInitial = false;
	// _lastSelectedType of the original: the last concrete filter the
	// re-checking of the append box returns to.
	int lastConcreteIndex = 0;
	// The native KDE values are latched while the dialog is still open: after
	// exec the platform top level is invisible and its line edits report no
	// visibility, so the authoritative typed name and the real platform
	// checkbox state are captured live by the watcher of the dialog.
	QString nativeTyped;
	QString nativeManualText;  // textEdited only — never the list sync
	bool nativeConfirmedManual = false;  // frozen at the confirming input — KDE cannot spoof it
	// The exact name at the moment the confirming INPUT begins — before the
	// platform accept handling can rewrite the edit. Refreshed by every new
	// confirming input, invalidated by further typing and by the re-show of
	// the repick. This is the only authoritative value for the final path.
	QString nativeConfirmed;
	int nativeAppend = -1;
	int preselectWaits = 0;
	bool nativeBoxWired = false;
	bool nativeEditWired = false;
	bool nativeFilterWired = false;
	// The formation of the fresh dialog completes with the deferred initial
	// preselection — the synchronous witness that the seeding and the filter
	// application of this host already landed.
	bool formed = false;
	// The hand-typed input of the user is protected against the asynchronous
	// initialization of the platform overwriting it: armed by genuine typing
	// (textEdited), disarmed by input that can legitimately re-sync the edit
	// — the list navigation or a click outside it.
	bool manualProtect = false;
	bool restoringManual = false;
	// The evidence of genuine user interaction with the location edit: the
	// platform emits a textEdited of its own with the seeded content during
	// the asynchronous initialization — without a single real input — so the
	// protection of the hand-typed input arms only after the user has truly
	// interacted with the edit — keys, mouse presses inside it (the context
	// menu paste included, however long the menu navigation takes) or the
	// input method. Sticky for the lifetime of the dialog, never a window.
	bool editTouched = false;
	// The synchronous witness of a genuine editing input: raised by the
	// guard exactly for the duration of the event processing of a real key,
	// mouse input or input-method commit inside the edit and lowered by a
	// zero timer once that processing ends. The spoofed textEdited of the
	// platform — the seed write of the asynchronous initialization, the
	// accept-time rewrite — is emitted from its own event processing where
	// the witness is always down; the genuine typed signal rides inside the
	// very keystroke that caused it. No time window, no stickiness: a paste
	// hours into the dialog is covered exactly like the first keystroke.
	bool editInputLive = false;
	// The verbatim seeded name is protected exactly like the hand-typed
	// input: the asynchronous initialization of the platform rewrites the
	// edit with extension-mangled forms of the seed (copy.foo surfacing as
	// copy.f) even after the synchronous formation — before ANY user input
	// the one correct content of the edit is the seed, so every programmatic
	// deviation is restored atomically inside the very textChanged. Input
	// that can legitimately re-sync the edit disarms the protection; the
	// first real editing in the edit replaces it with the manual one.
	QString seedName;
	bool seedProtect = true;
	bool appendActive() const
	{
		return appendBox ? appendBox->isChecked() : appendOn;
	}
};

// The in-process native KDE KFileWidget exposes its parts by class name
// only. The location edit is the visible line edit inside a KUrlComboBox
// that is NOT the KFileFilterCombo of the filter row — its text is the
// authoritative typed name: KDE appends the auto-extension only to the
// accepted URL internally, never rewriting the edit at accept time, so the
// mangling of the platform (the filter auto-switch plus its own append
// turning copy.foo into copy.foo.f) never reaches the product when the
// final path is computed from what the user actually sees and types.
// The real KDEPlatformFileDialog is a SEPARATE top level widget — never a
// child of the QFileDialog shell — exactly like the tooltip installer of the
// copy dialog already treats it.
static QWidget *nativeKdeWidget(QWidget &)
{
	// KDE KEEPS the platform dialogs of earlier picks alive behind the
	// scenes — several top levels may carry a KFileWidget at once, the stale
	// ones hidden with their last typed content, and even VISIBLE zombies of
	// the sequential picks of one probing session. The dialog of THIS pick is
	// the active modal host first, the active window second, and only then
	// any visible one — a random first visible host is never the answer.
	// Everything the dialog needs is latched while it is still open, so the
	// post-exec invisibility never has to be worked around.
	QWidget *visible = nullptr;
	QWidget *active = nullptr;
	QWidget *modal = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
	{
		if (!top->isVisible())
			continue;
		for (auto *part : top->findChildren<QWidget *>())
			if (part->inherits("KFileWidget"))
			{
				if (!visible)
					visible = part;
				if (top->isActiveWindow() && !active)
					active = part;
				if (top == QApplication::activeModalWidget())
					modal = part;
			}
	}
	if (modal)
		return modal;
	if (active)
		return active;
	return visible;
}

static QLineEdit *nativeKdeLocationEdit(QWidget &dialog)
{
	if (auto *widget = nativeKdeWidget(dialog))
		for (auto *edit : widget->findChildren<QLineEdit *>())
			if (edit->isVisible() && edit->parentWidget()
				&& edit->parentWidget()->inherits("KUrlComboBox")
				&& !edit->parentWidget()->inherits("KFileFilterCombo"))
				return edit;
	return nullptr;
}

// The one visible checkbox of KFileWidget is the platform "Automatically
// select filename extension" toggle — the native counterpart of the
// file-save-assign-type checkbox of the original; no second checkbox is
// ever added to the native dialog.
static QCheckBox *nativeKdeAutoExtBox(QWidget &dialog)
{
	if (auto *widget = nativeKdeWidget(dialog))
		for (auto *box : widget->findChildren<QCheckBox *>())
			if (box->isVisible())
				return box;
	return nullptr;
}

static int saveFilterIndex(const NppSaveFilters::Model &model, const QString &qtFilter, int fallback)
{
	for (int i = 0; i < model.entries.size(); ++i)
		if (model.entries.at(i).qtFilter == qtFilter)
			return i;
	return fallback;
}

// The confirming-input sniffer of the native save dialog: KDE rewrites the
// location edit inside its own accept handling (the auto-extension append of
// the platform), so the value latched from textChanged alone can already be
// the mangled one — the regression of the instant Shift+Return confirm. The
// exact pre-accept name is therefore snapshotted when the confirming input
// BEGINS: Return/Enter anywhere inside the host (the edit, the Save button,
// the list), a mouse press on a button, or a mouse double click (the list
// activation). Further typing invalidates the snapshot — it is refreshed by
// the next confirming input anyway — and the re-show of the repick clears it.
// Application-wide but strictly scoped to the host window of this dialog and
// destroyed with the QFileDialog it is parented to.
class SaveTypeNativeGuard : public QObject
{
public:
	SaveTypeNativeGuard(QFileDialog &dialog, SaveTypeDialogState &state, QLineEdit *edit)
		: QObject(&dialog), _state(state), _dialog(&dialog), _edit(edit), _host(edit->window())
	{
		qApp->installEventFilter(this);
	}
	~SaveTypeNativeGuard() override
	{
		if (qApp)
			qApp->removeEventFilter(this);
	}

protected:
	bool eventFilter(QObject *obj, QEvent *event) override
	{
		if (!_edit || !_host)
			return false;
		const auto type = event->type();
		// The witness of genuine editing input lives exactly one event
		// processing: raised when this very event is real input the user edits
		// with, lowered by any other event whatsoever. The spoofed textEdited
		// of the platform is emitted from its own timer/posted processing
		// where the witness is always down; the genuine one rides inside the
		// keystroke or the paste click that caused it. Mouse input inside the
		// edit or its context menu qualifies — the paste activation included —
		// button activations never do: the accept-time spoof rides them.
		bool witnessNow = false;
		auto *wEv = qobject_cast<QWidget *>(obj);
		const bool inEditEv = wEv && (wEv == _edit || (_edit && _edit->isAncestorOf(wEv)));
		const bool inMenuEv = wEv && wEv->window() && wEv->window()->inherits("QMenu");
		if (type == QEvent::KeyPress)
		{
			const int k = static_cast<QKeyEvent *>(event)->key();
			if (inEditEv && k != Qt::Key_Return && k != Qt::Key_Enter
				&& k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta)
				witnessNow = true;
		}
		else if (type == QEvent::InputMethod)
			witnessNow = inEditEv;
		else if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease
			|| type == QEvent::MouseButtonDblClick)
			witnessNow = (inEditEv || inMenuEv) && !qobject_cast<QPushButton *>(wEv);
		_state.editInputLive = witnessNow;
		if (type == QEvent::Show && obj == _host)
		{
			// The repick re-entry. The dialog is RE-CREATED for every repick
			// now — a fresh platform dialog never rewrites its seeded content
			// asynchronously, so no deferred restoration exists at all; the
			// previous snapshot still never substitutes a new confirmation.
			_state.nativeConfirmed.clear();
			_state.nativeConfirmedManual = false;
			return false;
		}
		// The Alt+letter accelerators of the dialog buttons are a confirming
		// keyboard path of their own: the shortcut fires from whatever widget
		// holds the focus, so the snapshot cannot key on the target — it is
		// taken at the ShortcutOverride, the earliest point of the shortcut
		// processing, still ahead of the activation itself. The letters of
		// every alphabet are the unicode range of the key codes; arrows and
		// the bare modifiers never carry one. A non-accelerator combination
		// costs nothing — the normalization inside the snapshot is the exact
		// equivalent path of the typed input, and the snapshot itself is
		// refreshed by the next input either way.
		if (type == QEvent::ShortcutOverride)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			const int k = key->key();
			const bool letter = (k >= Qt::Key_A && k <= Qt::Key_Z) || (k >= Qt::Key_0 && k <= Qt::Key_9)
				|| (k >= 0x100 && k < 0x01000000);
			if ((key->modifiers() & Qt::AltModifier) && letter && wInHost(obj) && !_edit->text().isEmpty())
				snap();
			return false;
		}
		if (type != QEvent::KeyPress && type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick
			&& type != QEvent::InputMethod)
			return false;
		auto *w = qobject_cast<QWidget *>(obj);
		if (!w)
			return false;
		// The filter combo popup is a SEPARATE top level — its keys and clicks
		// never carry the host window, so they used to pass unnoticed and the
		// seed/manual protection stayed armed into the pick cascade: the
		// legitimate extension rewrite of the filter switch was then restored
		// away as a false "mangling" and the platform re-resolved the filter
		// of the restored extension — the confirmed reverted pick. Input in
		// the combo or anywhere inside its popup is dialog input outside the
		// edit: it disarms the protections exactly like the list navigation,
		// because a genuine filter pick redefines the correct edit content by
		// the OnTypeChange of the original itself.
		bool comboInput = false;
		if (w->window() != _host)
		{
			if (!_combo)
				for (auto *candidate : _host->findChildren<QComboBox *>())
					if (candidate->inherits("KFileFilterCombo"))
					{
						_combo = candidate;
						break;
					}
			if (_combo)
			{
				if (w == _combo || _combo->isAncestorOf(w))
					comboInput = true;
				else if (auto *view = _combo->view())
				{
					QWidget *popup = view->window();
					if (popup && popup != _host
						&& (w == view || view->isAncestorOf(w) || w->window() == popup))
						comboInput = true;
				}
			}
			if (!comboInput)
				return false;
			// The combo interaction is never a confirming input — the pick
			// activation does not accept the dialog — so it must not take the
			// pre-accept snapshot of the confirming paths; it only disarms the
			// protections (the pick redefines the correct edit content) and
			// drops the stale snapshot exactly like the list navigation.
			_state.manualProtect = false;
			_state.seedProtect = false;
			bool snapshotDrop = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick;
			if (type == QEvent::KeyPress)
			{
				const int k = static_cast<QKeyEvent *>(event)->key();
				snapshotDrop = k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta;
			}
			if (snapshotDrop)
			{
				_state.nativeConfirmed.clear();
				_state.nativeConfirmedManual = false;
			}
			return false;
		}
		// Input directed at the location edit itself — typing, cursor keys,
		// pastes, clicks placing the caret — never disarms the protection of
		// the hand-typed text; input anywhere else can re-sync the edit from
		// the list or the combos and does.
		const bool inEdit = w == _edit || (_edit && _edit->isAncestorOf(w));
		if (!inEdit)
		{
			_state.manualProtect = false;
			_state.seedProtect = false;
		}
		if (type == QEvent::InputMethod)
		{
			if (inEdit)
			{
				_state.editTouched = true;
				_state.seedProtect = false;
			}
			_state.nativeConfirmed.clear();
			_state.nativeConfirmedManual = false;
			_state.manualProtect = false;
			return false;
		}
		if (type == QEvent::KeyPress)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			const int k = key->key();
			if (k == Qt::Key_Return || k == Qt::Key_Enter)
			{
				if (!_edit->text().isEmpty())
					snap();
				return false;
			}
			// Space activates a push button on the key RELEASE — the confirmed
			// SIGSEGV path that never carries a Return at all. The snapshot at
			// the press still precedes the activation. Space inside the
			// location edit is typing — the edit is no push button — and the
			// checkbox toggle is not a confirm either: only the push buttons
			// of the dialog activate the accept.
			if (k == Qt::Key_Space)
			{
				if (qobject_cast<QPushButton *>(w) && wInHost(obj) && !_edit->text().isEmpty())
					snap();
				return false;
			}
			// Genuine interaction evidence — every non-modifier key in the
			// edit except the confirming Return: the keystroke precedes its
			// textEdited synchronously, the spoofed platform signal never
			// has one. Return is excluded exactly because the accept-time
			// spoof of the platform would otherwise ride on it.
			if (inEdit && k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta)
			{
				_state.editTouched = true;
				_state.seedProtect = false;
			}
			// Every other key anywhere inside the window is real user input —
			// the arrows changing the list selection included; only the bare
			// modifiers are not, they carry no input of their own. A selection
			// change syncs the edit programmatically, so the previous snapshot
			// no longer describes what will be accepted — the pair is dropped
			// and the next confirming input captures the real value.
			if (k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta)
			{
				_state.nativeConfirmed.clear();
				_state.nativeConfirmedManual = false;
			}
			return false;
		}
		if (type == QEvent::MouseButtonDblClick || qobject_cast<QPushButton *>(w))
		{
			if (!_edit->text().isEmpty())
				snap();
			return false;
		}
		// A press anywhere else — the file list, the location edit itself —
		// is the user moving on to a different target: the previous snapshot
		// no longer describes what will be accepted. The context-menu accept
		// of the platform is the one confirming path no input event announces;
		// with the snapshot dropped here it falls back to the live capture,
		// and the verified recovery in the finalization never lets even a
		// surviving stale value override a genuinely selected existing file.
		if (type == QEvent::MouseButtonPress)
		{
			if (inEdit)
			{
				_state.editTouched = true;
				_state.seedProtect = false;
			}
			_state.nativeConfirmed.clear();
			_state.nativeConfirmedManual = false;
		}
		return false;
	}

private:
	// The object is a widget of the very dialog host this guard serves — the
	// reused platform windows of earlier dialogs never count.
	bool wInHost(QObject *obj) const
	{
		auto *w = qobject_cast<QWidget *>(obj);
		return w && _host && (w == _host || _host->isAncestorOf(w) || w->window() == _host);
	}

	void snap()
	{
		// The platform SIGSEGV of the confirmed blocker: KDE accept of a
		// RELATIVE path carrying a directory part crashes inside the
		// location-history insertion of KFileWidget::accept when the listing
		// never carried the target — the very same case with an absolute path
		// is handled correctly by the same platform. The accept therefore only
		// ever sees the absolute equivalent: normalized here — the last moment
		// before the accept processing — against the real current directory of
		// the platform widget, so the typed bytes stay exactly the user's
		// input and nothing is processed twice. Bare names, absolute input,
		// tilde forms and urls are already in the shape the platform handles.
		const QString beforeSnap = _edit->text();
		if (!beforeSnap.isEmpty() && !beforeSnap.startsWith(u'/') && !beforeSnap.startsWith(u'~')
			&& beforeSnap.contains(u'/') && !beforeSnap.contains(QLatin1String("://")))
		{
			QString base;
			if (_dialog)
				base = _dialog->directory().absolutePath();
			if (!base.isEmpty())
			{
				const QString absolute = QDir(base).absoluteFilePath(beforeSnap);
				if (absolute != beforeSnap)
				{
					// The protection bracket of the programmatic rewrite —
					// exactly like the formation commit — the armed manual
					// protection must not restore the pre-normalization text
					// over this one inside the very signal emission.
					_state.restoringManual = true;
					_edit->setText(absolute);
					_state.restoringManual = false;
					// The manual-input tracking follows the normalization: the
					// absolute form IS the hand-typed input now — without this
					// the frozen pair below loses the manual flag and the
					// verified recovery degrades to the strict non-manual path.
					if (_state.nativeManualText == beforeSnap)
						_state.nativeManualText = absolute;
				}
			}
		}
		// The manual-input flag is frozen TOGETHER with the value: the KDE
		// accept processing itself emits a fake textEdited with the mangled
		// name without a single real keystroke, so the live comparison would
		// be spoofed after this moment — the frozen pair is immune.
		_state.nativeConfirmed = _edit->text();
		_state.nativeConfirmedManual = !_edit->text().isEmpty() && _edit->text() == _state.nativeManualText;
		// The confirming input owns the edit from here on — the accept-time
		// rewrites of the platform are the business of the verified recovery
		// in the finalization, not of the pre-accept protection.
		_state.manualProtect = false;
		_state.seedProtect = false;
	}

	SaveTypeDialogState &_state;
	QPointer<QFileDialog> _dialog;
	QPointer<QLineEdit> _edit;
	QPointer<QWidget> _host;
	QPointer<QComboBox> _combo;
};

// The sibling location edit inside the same native host as the given combo —
// the focus witness telling platform auto-switches from genuine filter picks.
static QLineEdit *nativeKdeLocationEditFocusHost(QWidget *combo)
{
	if (auto *top = combo->window())
		for (auto *part : top->findChildren<QWidget *>())
			if (part->inherits("KFileWidget"))
				for (auto *edit : part->findChildren<QLineEdit *>())
					if (edit->isVisible() && edit->parentWidget()
						&& edit->parentWidget()->inherits("KUrlComboBox")
						&& !edit->parentWidget()->inherits("KFileFilterCombo"))
						return edit;
	return nullptr;
}

static void wireNativeSaveTypes(QFileDialog &dialog, SaveTypeDialogState &state);

// The structural finders inside one concrete native host: at formation time
// nothing is visible yet, so the visibility filters of the live finders do
// not apply — the host is known exactly.
static QLineEdit *nativeKdeLocationEditIn(QWidget *host)
{
	for (auto *edit : host->findChildren<QLineEdit *>())
		if (edit->parentWidget() && edit->parentWidget()->inherits("KUrlComboBox")
			&& !edit->parentWidget()->inherits("KFileFilterCombo"))
			return edit;
	return nullptr;
}

static QCheckBox *nativeKdeAutoExtBoxIn(QWidget *host)
{
	for (auto *box : host->findChildren<QCheckBox *>())
		return box;
	return nullptr;
}

// The synchronous formation of the fresh native dialog at the very Show of
// its platform widget — BEFORE the first user input can possibly exist: the
// input events queue behind the show delivery, so the seeded name, the
// preselected filter and the append checkbox are all in place whenever the
// user first touches the dialog — neither input swallowing nor deferred
// substitution of user input exists at all. The parts are found inside the
// host being shown — never in the stale hidden platform dialogs KDE keeps
// around — and the application happens once per host for this dialog.
class SaveTypeFormationWatcher : public QObject
{
public:
	SaveTypeFormationWatcher(QFileDialog &dialog, SaveTypeDialogState &state)
		: QObject(&dialog), _dialog(&dialog), _state(state)
	{
		qApp->installEventFilter(this);
	}
	~SaveTypeFormationWatcher() override
	{
		if (qApp)
			qApp->removeEventFilter(this);
	}

protected:
	bool eventFilter(QObject *obj, QEvent *event) override
	{
		if (event->type() != QEvent::Show && event->type() != QEvent::ChildAdded)
			return false;
		auto *part = qobject_cast<QWidget *>(obj);
		if (!part)
			return false;
		// The trigger is the platform widget of THIS pick showing up: either
		// a KFileWidget part itself or a window newly containing one.
		QWidget *host = nullptr;
		if (part->inherits("KFileWidget"))
			host = part;
		else if (event->type() == QEvent::Show && part->isWindow())
			for (auto *child : part->findChildren<QWidget *>())
				if (child->inherits("KFileWidget"))
					host = child;
		if (!host)
			return false;
		if (_formed.contains(host))
			return false;
		QLineEdit *edit = nativeKdeLocationEditIn(host);
		if (!edit)
			return false;   // the parts are not constructed yet — a later event retries
		_formed.insert(host);
		if (_state.initialIndex >= _state.model.entries.size())
		{
			_state.formed = true;
			return false;
		}
		// Exactly the initial SetFileTypeIndex of the original — see the
		// deferred application for the widget dialog: the auto-extension
		// checkbox rewrite is shielded by forcing it off, the seeded name is
		// bracketed verbatim around the filter application, the persisted
		// append state lands last.
		const QString wanted = _state.model.entries.at(_state.initialIndex).qtFilter;
		QCheckBox *box = nativeKdeAutoExtBoxIn(host);
		if (box)
		{
			_state.applyingInitial = true;
			box->setChecked(false);
			_state.applyingInitial = false;
		}
		const QString seeded = edit->text();
		if (_dialog && _dialog->selectedNameFilter() != wanted)
		{
			_state.applyingInitial = true;
			_dialog->selectNameFilter(wanted);
			_state.applyingInitial = false;
		}
		if (!seeded.isEmpty() && edit->text() != seeded)
			edit->setText(seeded);
		if (box)
		{
			_state.applyingInitial = true;
			box->setChecked(_state.appendOn);
			_state.applyingInitial = false;
		}
		if (_dialog)
			wireNativeSaveTypes(*_dialog, _state);
		// The platform accept of a seeded-but-never-interacted edit silently
		// returns — the proven stall of the immediate Save: only the genuine
		// editing chain (textChanged of the combo reaching the location slot
		// and committing the current items) makes the platform accept the
		// seeded content. The commit is reproduced programmatically here —
		// insert and erase of a single space inside the edit — synchronously
		// inside the formation at the Show event, long before the window is
		// presented, so no user ever sees or loses anything: the text before
		// and after is exactly the seed, and the protection brackets the
		// manipulation against itself.
		if (!edit->text().isEmpty())
		{
			_state.restoringManual = true;
			const int pos = edit->cursorPosition();
			edit->insert(QStringLiteral(" "));
			edit->backspace();
			edit->setCursorPosition(pos);
			_state.restoringManual = false;
		}
		_state.formed = true;
		return false;
	}

private:
	QPointer<QFileDialog> _dialog;
	SaveTypeDialogState &_state;
	QSet<QWidget *> _formed;
};

// The authoritative native values reach the product SYNCHRONOUSLY through
// the widget signals — never through polling: the final keystroke lands in
// the state inside the very same event processing that delivers it, so even
// an immediate confirming click can no longer lose it, and no stale latched
// text can ever replace what the platform accepted. The connections are
// anchored to the QFileDialog — they die with it, while the reused platform
// widgets never accumulate handlers of dead dialogs.
static void wireNativeSaveTypes(QFileDialog &dialog, SaveTypeDialogState &state)
{
	if (!state.nativeEditWired)
		if (auto *edit = nativeKdeLocationEdit(dialog))
		{
			state.nativeEditWired = true;
			if (!edit->text().isEmpty())
				state.nativeTyped = edit->text();
			QObject::connect(edit, &QLineEdit::textChanged, &dialog, [&state, edit](const QString &text) {
				// Even the platform's own accept-time rewrite lands here —
				// harmless now, because the confirming-input snapshot of the
				// guard is the authoritative value for the final path; this
				// live capture only covers the accepts that no input event
				// ever announced.
				if (!text.isEmpty())
					state.nativeTyped = text;
				// The asynchronous initialization of the platform rewrites
				// the edit — with extension-mangled forms of the seed before
				// any input, with the seeded content even AFTER the user has
				// typed — the data loss of the confirmed reports. The one
				// correct content is therefore restored over any programmatic
				// rewrite for as long as the protection is armed: the verbatim
				// seed before input, the genuine hand-typed text after it.
				// Input that can legitimately re-sync the edit (the list
				// navigation, a click outside the edit) disarms the protection
				// beforehand, so a real pick always wins. The restoration is
				// atomic inside this very signal emission — the clobbered
				// state never survives into the next event, however fast the
				// confirming click is.
				QString wantedText;
				if (state.manualProtect)
					wantedText = state.nativeManualText;
				else if (state.seedProtect)
				{
					// Only the recognized mangling of the seed is restored:
					// the stem shared with the seed plus a rewritten or
					// stripped extension (copy.foo surfacing as copy.f). Any
					// other content — a retyped name, a picked entry — is
					// never the asynchronous initialization and always wins.
					const int dot = state.seedName.lastIndexOf(u'.');
					const QString stem = dot > 0 ? state.seedName.left(dot) : state.seedName;
					const bool mangledSeed = !stem.isEmpty()
						&& (text == stem || (text.startsWith(stem) && text.size() > stem.size()
							&& text.at(stem.size()) == u'.'));
					if (mangledSeed && text != state.seedName)
						wantedText = state.seedName;
				}
				if (state.restoringManual || wantedText.isEmpty() || text == wantedText)
					return;
				state.restoringManual = true;
				edit->setText(wantedText);
				state.restoringManual = false;
			});
			// textEdited fires ONLY for keystrokes of the user — never for
			// the programmatic sync of a clicked list entry nor for the
			// platform's own accept-time rewrite. The finalization trusts
			// the recovered name unconditionally only when it is genuinely
			// hand-typed; a list-synced text means the user picked a real
			// existing target, which always wins. The genuine typing also
			// arms the protection of the typed text against the asynchronous
			// initialization rewrites.
			QObject::connect(edit, &QLineEdit::textEdited, &dialog, [&state](const QString &text) {
				// The platform spoofs textEdited with the seeded content
				// during its asynchronous initialization and again with the
				// rewritten content inside its accept handling — neither
				// carries real user interaction with the edit. Only an edit
				// signal after a genuine interaction — keys, mouse input in
				// the edit or the input method — is the hand-typed input of
				// the user; anything else leaves the manual tracking untouched.
				if (!state.editInputLive)
					return;
				state.nativeManualText = text;
				state.manualProtect = true;
			});
			// The exact pre-accept name is captured by the confirming-input
			// sniffer — see the class comment.
			new SaveTypeNativeGuard(dialog, state, edit);
		}
	if (!state.nativeBoxWired)
		if (auto *box = nativeKdeAutoExtBox(dialog))
		{
			state.nativeBoxWired = true;
			state.nativeAppend = box->isChecked() ? 1 : 0;
			QObject::connect(box, &QCheckBox::toggled, &dialog, [&dialog, &state](bool checked) {
				state.nativeAppend = checked ? 1 : 0;
				// OnCheckButtonToggled of the original CustomFileDialog.cpp:341-363
				// for the REAL platform checkbox: clearing forces the wildcard,
				// re-checking returns to the last concrete filter. The
				// programmatic states of the initial application are shielded
				// by applyingInitial and never count as user input.
				if (state.applyingInitial)
					return;
				const int target = checked ? state.lastConcreteIndex : 0;
				if (target < state.model.entries.size())
					dialog.selectNameFilter(state.model.entries.at(target).qtFilter);
			});
		}
	// The native filter combo drives _lastSelectedType of the original: every
	// concrete filter the user actually picks — including the platform
	// auto-switch — is what re-checking the append box returns to.
	if (!state.nativeFilterWired)
		if (auto *widget = nativeKdeWidget(dialog))
			for (auto *combo : widget->findChildren<QComboBox *>())
				if (combo->inherits("KFileFilterCombo"))
				{
					state.nativeFilterWired = true;
					QObject::connect(combo, &QComboBox::currentIndexChanged, &dialog, [&state, combo] {
						// The platform auto-switch is not a user pick: it fires
						// inside the keystroke processing of the location edit
						// — while that edit still has the focus — and must
						// never become the filter the re-checked append box
						// returns to. Only genuine combo picks land here.
						if (auto *edit = nativeKdeLocationEditFocusHost(combo))
							if (edit->hasFocus())
								return;
						// The positional resolution first — a user defined
						// language whose label duplicates or extends a
						// builtin one keeps its own row; the exact texts are
						// the fallback, a prefix never resolves.
						int picked = filterIndexByCombo(state.model, combo);
						if (picked < 0)
							picked = filterIndexExact(state.model, combo->currentText());
						if (picked >= 1)
							state.lastConcreteIndex = picked;
						// OnTypeChange of the original CustomFileDialog.cpp:301-321
						// for the REAL native pick: a concrete filter replaces the
						// extension of the current name with its own first one —
						// even an explicitly typed one — while the wildcard leaves
						// the name untouched. The platform may rewrite the edit on
						// its own inside this very cascade; the replacement is
						// idempotent against it, and it must land BEFORE the
						// extension-based filter re-resolution of the platform so
						// that the re-resolution keeps the just-picked row instead
						// of reverting to the filter of the old extension.
						if (picked >= 1 && !state.model.isWildcard(picked))
						{
							const QString ext = state.model.firstExt(picked);
							// replaceExt of the original succeeds exactly when both
							// the name and the extension are non-empty — even when
							// the text comes back identical — and only then does
							// OnTypeChange re-check the append checkbox: the empty
							// name leaves the box state untouched, and the recheck
							// never fires for it.
							bool replaced = false;
							if (!ext.isEmpty())
								if (auto *edit = nativeKdeLocationEditFocusHost(combo))
								{
									if (!edit->text().isEmpty())
									{
										replaced = true;
										const QString rewritten = NppSaveFilters::replaceExtension(edit->text(), ext);
										if (rewritten != edit->text())
											edit->setText(rewritten);
									}
								}
							// The original re-checks the append checkbox on every
							// concrete type change that replaced — the platform box
							// alike. The programmatic write is shielded from the
							// toggled feedback exactly like the initial application.
							if (replaced)
								if (auto *box = nativeKdeAutoExtBoxIn(combo->window()))
									if (!box->isChecked())
									{
										state.applyingInitial = true;
										box->setChecked(true);
										state.applyingInitial = false;
									}
						}
					});
					break;
				}
}

static SaveTypeDialogState saveTypeStateFor(int language, QSettings &prefs)
{
	SaveTypeDialogState state;
	state.model = NppSaveFilters::build(language, NppLanguageMenu::excluded(prefs));
	state.appendOn = !NppSaveFilters::allTypesPreferred(prefs);
	// The initial filter of the original is the document language, forced to
	// the wildcard when the append checkbox starts unchecked.
	state.initialIndex = state.appendOn ? state.model.languageIndex : 0;
	// _lastSelectedType of the original starts at the document language
	// filter even when the unchecked preference forced the wildcard.
	state.lastConcreteIndex = state.model.languageIndex;
	return state;
}

static void prepareSaveTypeDialog(QFileDialog &dialog, SaveTypeDialogState &state)
{
	dialog.setNameFilters(state.model.qtFilters());
	// _lastSelectedType of the original starts at the document language
	// filter — initialized by saveTypeStateFor and CARRIED across the repick
	// recreation: the recreation never resets what the user picked.
	// The preselection must reach the dialog once it is already visible: on
	// the in-process KDE platform dialog a pre-exec selectNameFilter makes
	// KFileWidget drop the constructor-seeded suggested file name entirely,
	// while the visible dialog applies the same selection exactly like the
	// initial SetFileTypeIndex of the original. The widget dialog is
	// indifferent to the timing; the single deferred application covers both.
	// The synchronous formation of the native dialog happens at the very
	// Show of its platform widget — before the first user input can exist.
	new SaveTypeFormationWatcher(dialog, state);
	if (state.initialIndex < state.model.entries.size())
	{
		auto *selectTimer = new QTimer(&dialog);
		const QString wanted = state.model.entries.at(state.initialIndex).qtFilter;
		QObject::connect(selectTimer, &QTimer::timeout, &dialog, [&dialog, selectTimer, wanted, &state] {
			// The synchronous formation at Show wins whenever it happened —
			// this deferred path remains only for the widget dialog and for
			// a native host whose parts were not constructed at its Show.
			if (state.formed)
			{
				selectTimer->stop();
				selectTimer->deleteLater();
				return;
			}
			// The shell isVisible of a platform-backed dialog lags far behind
			// the moment the native widget is already accepting input — the
			// application must land at the earliest visible moment so the
			// formed state precedes any realistic typing.
			if (!dialog.isVisible() && !nativeKdeWidget(dialog))
				return;
			// The native auto-extension checkbox of KFileWidget rewrites the
			// edit on every filter change while checked — including this
			// programmatic initial preselection, which the original performs
			// silently. It is therefore forced off for exactly the application
			// and then carries the persisted preference state. The checkbox may
			// never become visible when the platform starts on the wildcard —
			// the wait is bounded and the application proceeds without it.
			QCheckBox *nativeBox = nativeKdeAutoExtBox(dialog);
			const bool nativePresent = nativeKdeWidget(dialog) != nullptr;
			if (nativePresent && !nativeBox && ++state.preselectWaits < 25)
				return;
			if (nativeBox)
			{
				state.applyingInitial = true;
				nativeBox->setChecked(false);
				state.applyingInitial = false;
			}
			// Both platforms rewrite the seeded extension inside the filter
			// application itself — Qt in selectNameFilter, KFileWidget in its
			// updateLocationEditExtension — while the initial SetFileTypeIndex
			// of the original is silent. The preselection is therefore bracketed
			// with the verbatim name: whatever the platform rewrote is put back
			// exactly, before any user input could possibly exist. Applied once
			// per dialog — the repick re-entry never resets what the user typed.
			QLineEdit *nameEdit = dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
			if (!nameEdit)
				nameEdit = nativeKdeLocationEdit(dialog);
			const QString seeded = nameEdit ? nameEdit->text() : QString();
			if (dialog.selectedNameFilter() != wanted)
			{
				state.applyingInitial = true;
				dialog.selectNameFilter(wanted);
				state.applyingInitial = false;
			}
			if (nameEdit && !seeded.isEmpty() && nameEdit->text() != seeded)
				nameEdit->setText(seeded);
			if (nativeBox)
			{
				state.applyingInitial = true;
				nativeBox->setChecked(state.appendOn);
				state.applyingInitial = false;
			}
			// The just-found parts are wired right away — the discovery timer
			// below only has to cover the parts appearing later.
			wireNativeSaveTypes(dialog, state);
			// The formation is complete: the seed, the filter and the
			// checkbox are all in place — the dialog accepts input now.
			state.formed = true;
			selectTimer->stop();
			selectTimer->deleteLater();
		});
		selectTimer->start(20);
	}

	// The discovery of the native parts is the only polling left — the
	// platform widgets do not exist before the dialog appears and the auto
	// extension checkbox can surface late when the dialog starts on the
	// wildcard; the VALUES never depend on it anymore: once a part is wired
	// every change arrives through its own signal synchronously, across the
	// repick re-entries exactly the same.
	auto *wireTimer = new QTimer(&dialog);
	QObject::connect(wireTimer, &QTimer::timeout, &dialog, [&dialog, &state, wireTimer] {
		wireNativeSaveTypes(dialog, state);
		if (state.nativeEditWired && state.nativeBoxWired && state.nativeFilterWired)
		{
			wireTimer->stop();
			wireTimer->deleteLater();
		}
	});
	wireTimer->start(25);

	// The widget dialog exposes its fileNameEdit right from construction; a
	// native handle never does — that presence is the reliable discriminator
	// for the checkbox injection into the grid layout.
	if (dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
	{
		state.appendBox = new QCheckBox(NppUiLanguage::misc("file-save-assign-type",
			QStringLiteral("&Append extension")), &dialog);
		state.appendBox->setObjectName(QStringLiteral("saveAppendExtension"));
		state.appendBox->setChecked(state.appendOn);
		if (auto *grid = qobject_cast<QGridLayout *>(dialog.layout()))
			grid->addWidget(state.appendBox, grid->rowCount(), 0, 1, grid->columnCount());
	}

	// OnTypeChange of the original CustomFileDialog: switching the filter to
	// a concrete type replaces the extension of the typed name with the first
	// extension of that filter — even an explicitly typed one — and re-checks
	// the append checkbox. The wildcard filter leaves the name untouched.
	// Qt never emits QFileDialog::filterSelected for the widget dialog (the
	// emission is missing up to at least Qt 6.x), so the type combo itself is
	// what gets watched — exactly like the Windows event handler watches the
	// common dialog control.
	if (auto *combo = [&dialog]() -> QComboBox * {
			for (auto *candidate : dialog.findChildren<QComboBox *>())
				if (candidate->objectName() == QStringLiteral("fileTypeCombo"))
					return candidate;
			return nullptr; }())
		QObject::connect(combo, &QComboBox::currentIndexChanged, &dialog, [combo, &dialog, &state] {
			// The combo text is definitive at the index change itself — the
			// selectedNameFilter of the dialog lags behind it within the same
			// event chain. The positional resolution of the very row the user
			// picked comes first — equal or prefix-sharing labels of user
			// defined languages never steal the rows of a builtin — the exact
			// qtFilter text is the fallback.
			int index = filterIndexByCombo(state.model, combo);
			if (index < 0)
				index = saveFilterIndex(state.model, combo->currentText(), state.initialIndex);
			if (state.applyingInitial)
				return;
			if (state.model.isWildcard(index))
				return;
			state.lastConcreteIndex = index;
			const QString ext = state.model.firstExt(index);
			// The recheck follows the replaceExt success of the original exactly:
			// name and extension both non-empty — the empty name re-checks nothing.
			bool replaced = false;
			if (!ext.isEmpty())
				if (auto *edit = dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
					if (!edit->text().isEmpty())
					{
						replaced = true;
						const QString rewritten = NppSaveFilters::replaceExtension(edit->text(), ext);
						if (rewritten != edit->text())
							edit->setText(rewritten);
					}
			if (replaced && state.appendBox)
				state.appendBox->setChecked(true);
		});

	// OnCheckButtonToggled of the original CustomFileDialog.cpp:341-363:
	// unchecking the append box forces the wildcard filter, re-checking
	// returns to the last concrete filter — and the state persists for the
	// next launch through storeCheckboxState after the dialog closes.
	if (state.appendBox)
	{
		// _lastSelectedType of the original starts at the document language
		// filter even when the unchecked preference forced the wildcard.
		state.lastConcreteIndex = state.model.languageIndex;
		QObject::connect(state.appendBox, &QCheckBox::toggled, &dialog, [&dialog, &state](bool checked) {
			const int target = checked ? state.lastConcreteIndex : 0;
			if (target < state.model.entries.size())
				dialog.selectNameFilter(state.model.entries.at(target).qtFilter);
		});
	}
}

// The upstream dialog initial completion: the suggested name gains the first
// extension of the selected filter when it carries none (the wildcard choice
// of an unchecked append preference never completes). Untitled suggestions
// already bear the language extension through suggestedPath.
static QString saveTypeStartName(const QString &suggested, const SaveTypeDialogState &state)
{
	QString name = QFileInfo(suggested).fileName();
	if (!NppSaveFilters::hasExtension(name) && !state.model.isWildcard(state.initialIndex))
		name += state.model.firstExt(state.initialIndex);
	return name;
}

// onPreFileOk of the original applied to the confirmed path: append the
// first extension of the chosen filter exactly when the name still carries
// no extension of its own and appending is on. For the in-process native
// KDE dialog the authoritative input is the location edit text — the
// platform mangles the accepted URL internally (the filter auto-switch of
// KFileWidget plus its own append turns copy.foo into copy.foo.f, .hidden
// into .hidden.h) without ever rewriting the edit at accept time, so the
// final path is recomputed from what the user actually sees. The append
// state comes from the real platform checkbox then, synchronised with the
// inverted preference of the original — never a second control.
// The repick recreation carries the user's dialog state forward: the
// selected filter — the wildcard included — never resets to the language
// one, the append state follows the just-closed checkbox, and the manual
// status of the confirmed input transfers to the seeded name, so a fast
// repeated confirmation without retyping keeps the authority of the
// hand-typed origin. Everything per-dialog — the wiring flags, the live
// captures, the formation — resets for the fresh dialog.
static void saveTypeCarryState(SaveTypeDialogState &state, QFileDialog &dialog, const QString &confirmedPath)
{
	const int closedIndex = saveFilterIndex(state.model, dialog.selectedNameFilter(), state.initialIndex);
	state.initialIndex = closedIndex;
	if (closedIndex > 0)
		state.lastConcreteIndex = closedIndex;
	if (state.appendBox)
		state.appendOn = state.appendBox->isChecked();
	else if (state.nativeAppend >= 0)
		state.appendOn = state.nativeAppend == 1;
	const bool carryManual = state.nativeConfirmedManual;
	const QString carryName = carryManual && !confirmedPath.isEmpty() ? QFileInfo(confirmedPath).fileName() : QString();
	state.formed = false;
	state.applyingInitial = false;
	state.nativeTyped.clear();
	state.nativeConfirmed.clear();
	state.nativeConfirmedManual = false;
	state.nativeManualText = carryName;
	state.nativeAppend = -1;
	state.preselectWaits = 0;
	state.nativeBoxWired = false;
	state.nativeEditWired = false;
	state.nativeFilterWired = false;
	state.manualProtect = false;
	state.restoringManual = false;
	state.editTouched = false;
	state.editInputLive = false;
	state.seedName = QFileInfo(confirmedPath).fileName();
	state.seedProtect = true;
	state.appendBox = nullptr;
}

static QString saveTypeFinalPath(const QString &path, QFileDialog &dialog, const SaveTypeDialogState &state)
{
	int index = saveFilterIndex(state.model, dialog.selectedNameFilter(), state.initialIndex);
	bool append = state.appendActive();
	QString base = path;
	if (!state.appendBox)
	{
		// The latched native values decide: the live platform widgets are
		// already invisible here.
		if (state.nativeAppend >= 0)
			append = state.nativeAppend == 1;
		// The confirming-input snapshot is authoritative; the live capture is
		// the fallback for the accepts no input event announced. NO trimming —
		// the significant spaces of the typed name are the user's bytes.
		QString typed = state.nativeConfirmed;
		if (typed.isEmpty())
			typed = state.nativeTyped;
		// The recovery is strictly a FILENAME recovery inside the directory
		// the platform actually accepted in: KDE resolves any directory part
		// of a typed path itself — an absolute or relative-with-directory
		// input navigates the platform, proven by the .p evidence landing in
		// the typed directory — so a directory change inside the dialog can
		// never cross directories here, and a clicked list entry (landing in
		// the edit as the very same bare name) stays transparent. Only the
		// url scheme input is left entirely to the platform.
		if (!typed.isEmpty() && !typed.contains(QLatin1String("://")))
		{
			// The recovery is verified, never blind: the typed text replaces
			// the platform-accepted name only when the accepted one is exactly
			// the typed text plus the concrete extension KDE appended on its
			// own — the very mangling this latch exists to undo. A target that
			// exists on disk is the genuinely selected file (the list and the
			// context menu only ever offer existing entries) and always wins;
			// a stale snapshot can never override it.
			const QFileInfo acceptedInfo(base);
			const QString acceptedName = acceptedInfo.fileName();
			// Only the filename part of the typed input is ever compared —
			// the directory part was already resolved by the platform into
			// the accepted path itself. QFileInfo of a trailing-slash input
			// yields an empty filename — a navigation, never a write target.
			const QString typedName = QFileInfo(typed).fileName();
			// The hand-typed name is authoritative for the one mangling KDE
			// performs on it — the concrete auto-appended extension — even
			// when the WRONG mangled target happens to exist on disk already:
			// the user never typed that target, so its existence must not
			// redirect the write into it. Only a name NOT typed by hand (a
			// list sync or a stale snapshot) still requires the target to be
			// absent — a genuinely selected existing file always wins.
			const bool manual = typed == state.nativeConfirmed
				? state.nativeConfirmedManual
				: !typed.isEmpty() && typed == state.nativeManualText;
			if (!typedName.isEmpty() && typedName != acceptedName && acceptedName.startsWith(typedName)
				&& (manual || !acceptedInfo.exists()))
			{
				const QString suffix = acceptedName.mid(typedName.size());
				// The hand-confirmed input is authoritative for ANY dotted
				// suffix the platform added — the user never typed those
				// characters, so whatever the derivation (the filter first
				// extension or KDE's own mime guessing, like the proven .p
				// for a typed .pdf) it is mangling by construction, and the
				// finalize below re-applies the correct extension rules of
				// the original. Only a name NOT typed by hand still needs
				// the suffix to be a filter extension the platform could
				// legitimately append — a snapshot mismatch never strips.
				bool autoAppended = suffix.size() > 1 && suffix.startsWith(u'.')
					&& !suffix.contains(u'/') && !suffix.contains(u' ');
				if (autoAppended && !manual)
				{
					autoAppended = false;
					const QString bareExt = suffix.mid(1);
					for (const auto &entry : state.model.entries)
						for (const auto &ext : entry.exts)
							if (!bareExt.compare(ext, Qt::CaseInsensitive))
								autoAppended = true;
				}
				if (autoAppended)
					base = acceptedInfo.absolutePath() + QLatin1Char('/') + typedName;
			}
		}
	}
	return NppSaveFilters::finalize(base, state.model, index, append);
}

bool PreviewWindow::saveAs(DocumentPage *page)
{
	if (page->doc->unavailable)
		return false;
	// The identity of the invoking document is pinned across the modal
	// dialog and the overwrite question alike (этап 141a).
	QPointer<DocumentPage> invoking(page);
	const std::shared_ptr<DocumentState> invokingDoc = page->doc;
	// The repick after a declined overwrite RE-CREATES the dialog instead of
	// re-showing the same one — exactly like the copy-as flow: a re-shown
	// reused dialog gets its edit content, filter and checkbox rewritten
	// asynchronously by the platform, while a freshly constructed dialog is
	// seeded through the constructor with the confirmed final path verbatim.
	QString seed;
	// The dialog state is created ONCE for the whole repick loop: the filter
	// the user picked — the wildcard included — and the manual status of the
	// confirmed input carry across the recreation instead of resetting to
	// the language defaults.
	SaveTypeDialogState saveTypes = saveTypeStateFor(page->doc->language, _preferences);
	for (;;)
	{
		// setDefFileName of the original seeds only the file NAME: the folder
		// comes from the Default Directory mode even for file-backed documents.
		if (seed.isEmpty())
			// The constructor seed is required exactly like before the filters: the
			// native KDE dialog prefills only from the constructor path, selectFile
			// before exec never reaches it.
			seed = QDir(initialDir()).filePath(saveTypeStartName(page->suggestedPath(), saveTypes));
		saveTypes.seedName = QFileInfo(seed).fileName();
		QFileDialog dialog(this, NppUiLanguage::commandCaption(IDM_FILE_SAVEAS), seed);
		prepareSaveTypeDialog(dialog, saveTypes);
		dialog.setAcceptMode(QFileDialog::AcceptSave);
		dialog.setFileMode(QFileDialog::AnyFile);
		// The dialog confirmation is suppressed exactly like the session save:
		// the final path is confirmed ourselves exactly once with the revision
		// pinned before the prompt — the Windows common dialog behaviour of a
		// declined overwrite returning to the picker is preserved by the loop.
		dialog.setOption(QFileDialog::DontConfirmOverwrite, true);
		QString path;
		const int execResult = dialog.exec();
		const bool accepted = execResult == QDialog::Accepted && !dialog.selectedFiles().isEmpty();
		// fileSaveAs of the original remembers the checkbox state after every
		// dialog close — the cancellation of the picker included.
		if (saveTypes.appendBox)
			NppSaveFilters::storeCheckboxState(_preferences, saveTypes.appendBox->isChecked());
		// The native KDE platform checkbox is the same preference of the
		// original — read back after every close, cancellation included.
		else if (saveTypes.nativeAppend >= 0)
			NppSaveFilters::storeCheckboxState(_preferences, saveTypes.nativeAppend == 1);
		if (accepted)
			path = saveTypeFinalPath(dialog.selectedFiles().constFirst(), dialog, saveTypes);
		rememberUsedDir(!path.isEmpty() ? QFileInfo(path).absolutePath() : dialog.directory().absolutePath());
		if (path.isEmpty() || !invoking || invoking->doc != invokingDoc || !tabsFor(page))
			return false;
		bool repick = false;
		if (writeFile(page, path, false, true, &repick))
			return true;
		if (!repick || !invoking || invoking->doc != invokingDoc || !tabsFor(page))
			return false;
		// The confirmed final path seeds the fresh dialog verbatim.
		saveTypeCarryState(saveTypes, dialog, path);
		seed = path;
	}
}

void PreviewWindow::renameDocument()
{
	QPointer<DocumentPage> page = currentDocument();
	if (!page || page->doc->unavailable)
		return;
	auto &doc = *page->doc;
	const QString source = doc.path;
	if (doc.source != Source::File || NppFileStatus::inspect(source).state == NppFileStatus::State::Missing)
	{
		renameTab(page);
		return;
	}

	const QString caption = NppUiLanguage::commandCaption(IDM_FILE_RENAME);
	const QString target = QFileDialog::getSaveFileName(this, caption, source, Languages::fileDialogFilters().join(";;"),
		nullptr, QFileDialog::DontConfirmOverwrite | QFileDialog::DontResolveSymlinks);
	if (target.isEmpty() || !page || !tabsFor(page) || doc.path != source || QDir::cleanPath(source) == QDir::cleanPath(target))
		return;
	const auto errorTitle = NppUiLanguage::message("RenameTabTemporaryNameAlreadyInUse", "title");
	if (QPointer<DocumentPage> other = findFile(target, page))
	{
		showFileError(errorTitle, NppUiLanguage::message("FileAlreadyOpenedInNpp", "message"), target);
		if (other && tabsFor(other))
			activatePage(other);
		return;
	}

	const auto approved = NppFileStatus::inspectEntry(target);
	if (approved.error)
	{
		showFileError(errorTitle, QString::fromLocal8Bit(std::strerror(approved.error)), target);
		return;
	}
	if (approved.exists())
	{
		QMessageBox confirm(QMessageBox::Question, caption,
			QFileDialog::tr("%1 already exists.\nDo you want to replace it?").arg(target), QMessageBox::Yes | QMessageBox::No, this);
		if (!confirmFileChange(confirm) || !page || !tabsFor(page) || doc.path != source)
			return;
	}

	auto before = NppFileStatus::inspect(source);
	const bool saved = NppFileStatus::matchesRevision(source, before, doc.diskStamp);
	const bool acknowledged = !doc.acknowledgedChange.isEmpty() && NppFileStatus::matchesRevision(source, before, doc.acknowledgedChange);
	if (saved && doc.diskStamp.section(':', 7).isEmpty())
		doc.diskStamp = NppFileStatus::revision(source, before);
	if (acknowledged && doc.acknowledgedChange.section(':', 7).isEmpty())
		doc.acknowledgedChange = NppFileStatus::revision(source, before);
	const auto moved = NppFileRename::move(source, target, approved);
	if (moved.error)
	{
		QString reason = QString::fromLocal8Bit(std::strerror(moved.error));
		if (moved.copyLeft)
			reason = NppUiLanguage::port("file.rename-copy-left").arg(moved.retainedSource.isEmpty() ? source : moved.retainedSource, target, reason);
		showFileError(errorTitle, reason, target);
		return;
	}

	// Moving a file changes its stat stamp, especially across filesystems. Retain
	// the previous save baseline when the on-disk contents had changed independently.
	if (before.state == NppFileStatus::State::Present && before.stamp == moved.sourceStamp && !moved.destinationStamp.isEmpty())
	{
		auto rebase = [&](QString &stamp) {
			const auto digest = stamp.section(':', 7);
			stamp = digest.isEmpty() ? moved.destinationStamp : moved.destinationStamp + ':' + digest;
		};
		if (saved)
			rebase(doc.diskStamp);
		if (acknowledged)
			rebase(doc.acknowledgedChange);
	}
	doc.path = target;
	if (doc.monitoring)
		doc.monitoring->setPath(target);
	_recentFiles->opened(target);
	if (!doc.manualLanguage)
		setDocumentLanguage(page, page->detectLanguage(target));
	setDiskReadOnly(page, NppFileStatus::inspect(target).readOnly);
	updateCaption(page, page->isDirty());
	updateActiveInfo(page);
	_retirePrevious = true;
	periodicSnapshot();
}


void PreviewWindow::syncUserLanguageDocuments(const UserDefineEditor::Snapshot &before)
{
	refreshUserLanguageMenu();
	auto &store = NppUdl::Store::instance();
	// NPPM_INTERNAL_RENAME/REMOVE_USERLANG of the original: buffers follow their
	// language across index shifts. Exact names match first; when the old name
	// vanished, exactly one new same-file name is the rename target. Otherwise
	// the language was removed and the buffer falls back to text.
	QHash<int, int> remapped;
	QSet<QString> beforeNames;
	for (const auto &entry : before)
		beforeNames.insert(entry.first.toCaseFolded());
	for (int oldIndex = 0; oldIndex < before.size(); ++oldIndex)
	{
		int newIndex = store.indexOfName(before[oldIndex].first);
		if (newIndex < 0)
		{
			int candidates = 0, candidate = -1;
			for (int i = 0; i < store.count(); ++i)
			{
				const auto *def = store.at(i);
				if (!def || def->sourcePath != before[oldIndex].second || beforeNames.contains(def->name.toCaseFolded()))
					continue;
				++candidates;
				candidate = i;
			}
			if (candidates == 1)
				newIndex = candidate;
		}
		if (newIndex >= 0)
			remapped.insert(IDM_LANG_USER + 1 + oldIndex, IDM_LANG_USER + 1 + newIndex);
	}
	for (auto *page : allPages())
	{
		const int oldCommand = page->doc->language;
		if (!NppUdl::isCommand(oldCommand))
			continue;
		const int newCommand = remapped.value(oldCommand);
		setDocumentLanguage(page, newCommand ? newCommand : IDM_LANG_TEXT, true);
		page->doc->manualLanguage = newCommand != 0;
	}
	if (auto *page = currentDocument())
		updateActiveInfo(page);
}

void PreviewWindow::showUserDefineDialog()
{
	if (!_userDefineDock)
	{
		_userDefineDock = new QDockWidget(NppUiLanguage::attribute("UserDefine", "title", QStringLiteral("User Defined Language v2.1")), this);
		_userDefineDock->setObjectName(QStringLiteral("userDefineDock"));
		_userDefineDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
		auto changed = [this](const UserDefineEditor::Snapshot &before) { syncUserLanguageDocuments(before); };
		auto preview = [this](const NppUdl::Definition &def) {
			for (auto *page : uniqueDocuments())
			{
				// An empty definition name is the dialog's unnamed scratch row:
				// its live edits preview exactly the documents carrying the
				// generic User-Defined language, mirroring the original where
				// the L_USER lexer of such a buffer is configured from the very
				// same dialog container being edited (ScintillaEditView.cpp:1884).
				const bool scratchTarget = def.name.isEmpty() && page->doc->language == IDM_LANG_USER;
				const bool namedTarget = !def.name.isEmpty() && NppUdl::isCommand(page->doc->language)
					&& NppUdl::Store::instance().nameForCommand(page->doc->language) == def.name;
				if (!scratchTarget && !namedTarget)
					continue;
				NppUdl::applyDefinition(*page, def, false);
				if (auto *peer = peerIn(page, otherView(tabsFor(page))))
					NppUdl::applyDefinition(*peer, def, true);
			}
		};
		_userDefineEditor = new UserDefineEditor(_userDefineDock, changed, preview);
		_userDefineDock->setWidget(_userDefineEditor);
		addDockWidget(Qt::RightDockWidgetArea, _userDefineDock);
		_userDefineDock->hide();
		connect(_userDefineDock->toggleViewAction(), &QAction::toggled, _userDefineEditor, [this](bool) {
			if (_userDefineEditor)
				_userDefineEditor->updateDockText();
		});
		connect(_userDefineDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
			// The dock close button is the same Close path as the upstream dialog:
			// live edits are committed atomically; a refused write reopens the panel
			// instead of silently discarding the user's in-progress definition.
			if (!visible && _userDefineEditor && _userDefineEditor->dirty() && !_userDefineEditor->commit())
				QTimer::singleShot(0, _userDefineDock, &QWidget::show);
		});
	}
	// Reopening restores the last committed state, but activating the already
	// visible modeless panel must not discard in-progress edits.
	if (!_userDefineDock->isVisible())
		_userDefineEditor->reload();
	_userDefineDock->show();
	_userDefineDock->raise();
	_userDefineEditor->updateDockText();
}

namespace {

// The private channel of one instance transfer: an abstract unix socket —
// no filesystem object at all, so there is nothing to inherit, predict or
// clean up beyond closing the descriptor. The random name is the token of
// the handshake; the receiver connects back and reports which revision it
// actually loaded. Linux abstract namespace — exactly the local system
// link this port is allowed to rely on.
int transferSocket(const QByteArray &name, bool server)
{
	const int fd = ::socket(AF_UNIX, (server ? SOCK_STREAM : SOCK_STREAM) | SOCK_CLOEXEC | (server ? SOCK_NONBLOCK : 0), 0);
	if (fd < 0)
		return -1;
	sockaddr_un address{};
	address.sun_family = AF_UNIX;
	address.sun_path[0] = '\0';
	const int length = qMin<int>(name.size(), sizeof(address.sun_path) - 2);
	std::memcpy(address.sun_path + 1, name.constData(), length);
	const auto total = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + 1 + length);
	const bool ok = server ? ::bind(fd, reinterpret_cast<sockaddr *>(&address), total) == 0 && ::listen(fd, 1) == 0
		: ::connect(fd, reinterpret_cast<sockaddr *>(&address), total) == 0;
	if (!ok)
	{
		::close(fd);
		return -1;
	}
	return fd;
}

QByteArray transferChannelName()
{
	return QByteArray("kuspad-transfer-") + QUuid::createUuid().toString(QUuid::WithoutBraces).toUtf8();
}

} // namespace

// NppNotification.cpp of the original, the COPYDATA branch of "drop into
// another Notepad++": the gesture becomes a real QDrag exactly once — at the
// frame crossing observed by the tab strip — so the compositor routes it to
// the concrete window under the cursor on both X11 and Wayland. Nothing
// about foreign window geometry is guessed anywhere in the port.
bool PreviewWindow::performExternalTabDrag(DocumentPage *page)
{
	// The same walls as docOpenInNewInstance of the original, re-checked at
	// the exact handoff moment: only a clean saved file document may travel —
	// never text, never an untitled or dirty buffer, never an autosave.
	if (!page || page->doc->source != Source::File || page->isDirty() || page->doc->unavailable)
	{
		ttTrace("source", "walls-refuse");
		return false;
	}
	auto *view = tabsFor(page);
	if (!view)
		return false;
	const QString path = page->doc->path;
	const QString expected = page->doc->diskStamp;
	DocumentState *const docIdentity = page->doc.get();

	// The offer is fixed at the drag start: the revision in memory right now
	// plus the caret and language the document travels with — the same
	// handoff set the new-instance command line carries.
	QJsonObject offer{{QStringLiteral("path"), path}, {QStringLiteral("stamp"), expected}};
	if (NppUdl::isCommand(page->doc->language))
	{
		if (const QString udl = NppUdl::Store::instance().nameForCommand(page->doc->language); !udl.isEmpty())
			offer[QStringLiteral("udl")] = udl;
	}
	else if (const QString lang = Languages::internalName(page->doc->language); !lang.isEmpty())
		offer[QStringLiteral("lang")] = lang;
	const auto caret = page->send(SCI_GETCURRENTPOS);
	offer[QStringLiteral("line")] = static_cast<int>(page->send(SCI_LINEFROMPOSITION, caret) + 1);
	offer[QStringLiteral("col")] = static_cast<int>(page->send(SCI_GETCOLUMN, caret) + 1);
	const QByteArray offerBytes = QJsonDocument(offer).toJson(QJsonDocument::Compact);

	// One private listening channel per gesture, one nonce per ticket. The
	// mime payload is exactly pid:channel:nonce — usable once, by the one
	// local peer that proves it runs this very binary, and meaningless to
	// anything else the cursor passes over.
	const QByteArray channel = transferChannelName();
	const int listenFd = transferSocket(channel, true);
	if (listenFd < 0)
		return false;
	const QByteArray nonce = QUuid::createUuid().toString(QUuid::WithoutBraces).toUtf8();
	auto *mime = new QMimeData;
	mime->setData(QLatin1String(tabTransferFormat),
		QByteArray::number(static_cast<qint64>(::getpid())) + ':' + channel + ':' + nonce);

	QDrag drag(view->tabBar());
	drag.setMimeData(mime);
	const int index = view->indexOf(page);
	QString label = index >= 0 ? view->tabText(index) : QFileInfo(path).fileName();
	QPixmap pixmap(qMax(48, fontMetrics().horizontalAdvance(label) + 20), fontMetrics().height() + 10);
	pixmap.fill(palette().color(QPalette::Base));
	{
		QPainter painter(&pixmap);
		painter.setPen(palette().color(QPalette::Text));
		painter.drawText(pixmap.rect().adjusted(10, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, label);
	}
	drag.setPixmap(pixmap);
	drag.setHotSpot(QPoint(12, pixmap.height() / 2));

	// exec() is the modal drag loop of Qt: it consumes the release itself and
	// reports what genuinely happened — the action a real accepting window
	// performed, or IgnoreAction when nothing accepted. Escape is observed
	// directly because the loop maps both Escape and a drop onto nothing to
	// the same IgnoreAction.
	// exec() is a nested modal loop: anything may happen to the document
	// while it spins — a session snapshot, a close-command racing the drag,
	// the tab itself being reordered or moved between views. Everything the
	// post-exec branches need is therefore frozen BEFORE entering the loop,
	// and the page is only ever touched through this guarding pointer after
	// it — a deleted or re-purposed document nulls it at destruction time.
	const QPointer<DocumentPage> guard(page);
	auto *probe = new DragEscapeProbe;
	qApp->installEventFilter(probe);
	ttTrace("source", "exec-start");
	const auto action = drag.exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
	const QPoint releasePos = QCursor::pos();
	const int releasesAtExit = probe->releases;
	const bool escapeSeen = probe->escape;
	// Identity revalidation before ANY use: the same DocumentState must
	// still back the same page object carrying the same path — anything
	// less means the document this drag offered no longer exists as such,
	// and every branch below degrades to closing the channel untouched.
	const bool pageValid = guard && guard->doc.get() == docIdentity && guard->doc->path == path;

	ttTrace("source", escapeSeen ? "escape" : (action == Qt::IgnoreAction ? "ignored" : "accepted"), static_cast<qint64>(action));
	if (escapeSeen)
	{
		qApp->removeEventFilter(probe);
		probe->deleteLater();
		::close(listenFd);
		return true;
	}
	if (action == Qt::IgnoreAction)
	{
		::close(listenFd);
		// Qt's platform drags swallow Escape themselves — the key never
		// reaches application filters and the loop reports the same
		// IgnoreAction as a release onto nothing.
		//
		// Wayland: the two are indistinguishable in principle — the pointer
		// focus is frozen to the drag, a release over compositor-owned
		// background is delivered nowhere, keys are grabbed by the
		// compositor, and QCursor::pos() carries no usable global position
		// at all. Verified empirically: identical silence in both cases.
		// No heuristic is safe there, so wayland is a plain conservative
		// no-op — the tab is always preserved.
		if (QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
		{
			qApp->removeEventFilter(probe);
			probe->deleteLater();
			return true;
		}
		// X11: the drag holds an active server grab — the release that ENDS
		// the drag is necessarily delivered to this grabbing client, while
		// after an Escape-cancel the grab is already gone and any later
		// physical release lands on whatever is under the cursor instead.
		// Counting releases that genuinely reach this application inside a
		// short window after the loop therefore discriminates the two
		// cases by construction, not by timing luck. The decision belongs
		// to the normal event loop: pumping events inside this half-torn
		// drag stack was measured to corrupt the heap (munmap_chunk).
		// The timer deliberately has no context object — it must fire even
		// if this window dies first, because it alone retires the global
		// filter; every use of the window goes through the guard.
		const bool copy = QGuiApplication::keyboardModifiers().testFlag(Qt::ControlModifier);
		const QRect frame = frameGeometry();
		const QPointer<PreviewWindow> winGuard(this);
		QTimer::singleShot(70, [winGuard, guard, docIdentity, path, releasePos, copy, frame, probe, releasesAtExit] {
			qApp->removeEventFilter(probe);
			const int releasesLanded = probe->releases - releasesAtExit;
			probe->deleteLater();
			ttTrace("source", "settle", releasesLanded);
			if (!winGuard || !guard || guard->doc.get() != docIdentity || guard->doc->path != path)
				return;
			if (releasesLanded == 0)
			{
				ttTrace("source", "cancel-held");
				return;
			}
			// isInNppZone of the original: a release back inside this
			// window's own frame is a no-op — never a transfer, never a
			// new instance.
			if (frame.contains(releasePos))
				return;
			// Released over free desktop space or a foreign application —
			// exactly upstream's "not a Notepad++ window" branch: the
			// document travels into a new instance at the drop point.
			ttTrace("source", "free-drop");
			winGuard->openInNewInstance(guard, !copy, &releasePos);
		});
		return true;
	}
	// A kuspad++ window genuinely accepted the drop. The action alone is
	// never trusted for closing anything here — only the private handshake
	// reporting the exact revision the receiver loaded can retire the
	// source, and solely for a move.
	// Copy-vs-move comes from what the user's hand is actually doing, not the
	// negotiated action: wayland's dnd action negotiation resolves to Copy
	// regardless of the gesture, which would silently turn every move into a
	// copy. Ctrl held through the release means copy on both desktops — the
	// same rule the free-space fallback above already applies.
	// The probe's work ended with the drag loop — a genuinely accepted drop
	// has no cancel ambiguity to resolve, and the global filter must never
	// outlive the gesture that installed it.
	qApp->removeEventFilter(probe);
	probe->deleteLater();
	const bool copyDrop = QGuiApplication::keyboardModifiers().testFlag(Qt::ControlModifier);
	awaitTabTransferReport(listenFd, nonce, offerBytes, expected, path, docIdentity,
		pageValid ? guard : QPointer<DocumentPage>(), !copyDrop);
	return true;
}

void PreviewWindow::closeTransferredOut(DocumentPage *target, const QString &expected,
	const QString &originalPath, DocumentState *docIdentity)
{
	// Identical retirement rules as the new-instance transfer: the page is
	// still the same DocumentState, still the same path, still exactly the
	// revision the receiver confirmed and still clean — any edit, save or
	// save-as since means the user's newer state wins and the tab stays.
	if (!target || target->doc.get() != docIdentity || target->doc->path != originalPath
		|| target->doc->diskStamp != expected || target->isDirty())
		return;
	if (allPages().size() <= 1)
	{
		removePage(target);
		close();
		if (isVisible())
		{
			// The close was refused — restore the ordinary empty draft and
			// the working focus exactly like the new-instance path does.
			normalizeViews();
			activatePage(currentDocument());
			periodicSnapshot();
		}
		return;
	}
	auto *view = tabsFor(target);
	if (!view)
		return;
	if (!peerIn(target, otherView(view)) && !mayClose(target))
		return;
	removePage(target);
	normalizeViews();
	activatePage(currentDocument());
	periodicSnapshot();
}

// The source side of the window-to-window handshake. Phases: accept a peer
// the kernel proves local and same-binary, read its one-time nonce line
// bound to the peer's own pid, write the frozen offer, read back which
// revision the receiver truly ended up with. Anything short of an exact
// `ok` with the expected stamp — silence, garbage, a conflict, a death —
// leaves the document where it is.
void PreviewWindow::awaitTabTransferReport(int listenFd, const QByteArray &nonce, const QByteArray &offer,
	const QString &expected, const QString &originalPath, DocumentState *docIdentity,
	QPointer<DocumentPage> target, bool move)
{
	struct TransferState
	{
		int fd = -1;
		int phase = 0;
		int outcome = 0;
		pid_t peerPid = 0;
		QByteArray bytes;
		size_t written = 0;
		~TransferState()
		{
			if (fd >= 0)
				::close(fd);
		}
	};
	auto state = std::make_shared<TransferState>();
	auto timer = new QTimer(this);
	timer->setInterval(100);
	const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + 30000;
	connect(timer, &QTimer::timeout, this,
		[this, timer, state, listenFd, nonce, offer, expected, originalPath, docIdentity, target, move, deadline] {
		if (state->outcome == 0)
		{
			if (state->phase == 0)
			{
				const int connection = ::accept4(listenFd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
				if (connection >= 0)
				{
					ucred cred{};
					socklen_t credLength = sizeof(cred);
					if (::getsockopt(connection, SOL_SOCKET, SO_PEERCRED, &cred, &credLength) == 0
						&& credLength == sizeof(cred) && cred.uid == ::getuid() && peerRunsThisBinary(cred.pid))
					{
						state->fd = connection;
						state->peerPid = cred.pid;
						state->phase = 1;
					}
					else
						::close(connection); // a foreign or unrelated client confirms nothing
					if (state->fd >= 0)
						ttTrace("source", "peer-accepted", state->peerPid);
				}
			}
			else if (state->phase == 1)
			{
				char chunk[1024];
				const auto received = ::recv(state->fd, chunk, sizeof(chunk), MSG_DONTWAIT);
				if (received > 0)
					state->bytes.append(chunk, static_cast<int>(received));
				else if (received == 0 || (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK))
					state->outcome = 2;
				if (state->outcome == 0 && state->bytes.size() <= 4096 && state->bytes.contains('\n'))
				{
					const auto line = state->bytes.left(state->bytes.indexOf('\n'));
					const auto parts = line.split(' ');
					// The nonce is consumed by this very validation: one ticket,
					// one transfer, bound to the kernel-verified peer pid.
					if (parts.size() == 3 && parts[0] == "KUSPAD-DROP" && parts[1] == nonce
						&& parts[2].toLongLong() == static_cast<qint64>(state->peerPid))
					{
						state->bytes = offer + '\n';
						state->written = 0;
						state->phase = 2;
						ttTrace("source", "auth-ok");
					}
					else
					{
						state->outcome = 2;
						ttTrace("source", "auth-rejected");
					}
				}
				else if (state->bytes.size() > 4096)
					state->outcome = 2;
			}
			else if (state->phase == 2)
			{
				const auto sent = ::send(state->fd, state->bytes.constData() + state->written,
					state->bytes.size() - state->written, MSG_DONTWAIT | MSG_NOSIGNAL);
				if (sent > 0)
				{
					state->written += static_cast<size_t>(sent);
					if (state->written >= static_cast<size_t>(state->bytes.size()))
					{
						state->bytes.clear();
						state->phase = 3;
					}
				}
				else if (sent < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
					state->outcome = 2;
			}
			else if (state->phase == 3)
			{
				char chunk[1024];
				const auto received = ::recv(state->fd, chunk, sizeof(chunk), MSG_DONTWAIT);
				if (received > 0)
					state->bytes.append(chunk, static_cast<int>(received));
				else if (received == 0 || (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK))
					state->outcome = 2; // a truncated or absent answer confirms nothing
				if (state->outcome == 0 && state->bytes.size() <= 4096 && state->bytes.contains('\n'))
				{
					const auto line = QString::fromUtf8(state->bytes.left(state->bytes.indexOf('\n'))).trimmed();
					state->outcome = line == QStringLiteral("RESULT ok %1").arg(expected) ? 1 : 2;
					ttTrace("source", state->outcome == 1 ? "confirmed" : "result-mismatch");
				}
				else if (state->bytes.size() > 4096)
					state->outcome = 2;
			}
		}
		const bool expired = QDateTime::currentMSecsSinceEpoch() > deadline;
		if (state->outcome == 0 && !expired)
			return;
		timer->stop();
		timer->deleteLater();
		::close(listenFd); // closing the descriptor retires the abstract socket itself
		if (state->outcome == 1 && move && target)
			closeTransferredOut(target, expected, originalPath, docIdentity);
	});
	timer->start();
}

bool PreviewWindow::acceptTabTransferDrop(QDropEvent *event)
{
	const auto *mime = event->mimeData();
	if (!mime->hasFormat(QLatin1String(tabTransferFormat)))
		return false;
	const auto raw = mime->data(QLatin1String(tabTransferFormat));
	const auto ticket = parseTabTransferTicket(raw);
	// The ticket itself is a credential — never written anywhere, not even
	// the diagnostic channel: validity and the self-check outcome suffice.
	if (tabTransferTrace())
		std::fprintf(stderr, "tt-trace receiver enter valid=%d self=%d\n",
			ticket.valid ? 1 : 0, ticket.pid == static_cast<qint64>(::getpid()) ? 1 : 0);
	// A drag of this very process is never accepted back: the release inside
	// the source window's own frame is upstream's no-op zone, and accepting
	// it here would masquerade as a successful transfer to another instance.
	if (!ticket.valid || ticket.pid == static_cast<qint64>(::getpid()))
	{
		_tabTransferPid = 0;
		_tabTransferChannel.clear();
		_tabTransferNonce.clear();
		return false;
	}
	_tabTransferPid = ticket.pid;
	_tabTransferChannel = ticket.channel;
	_tabTransferNonce = ticket.nonce;
	event->acceptProposedAction();
	return true;
}

// The receiver side: connect back to the source's private channel, prove the
// one-time nonce together with this process's kernel-verified pid, read the
// frozen offer, genuinely open the document and report which revision this
// window ended up with. The report is a statement of fact — the source alone
// decides what it means for its own tab.
void PreviewWindow::beginInboundTabTransfer(qint64 sourcePid, const QByteArray &channel, const QByteArray &nonce)
{
	const int fd = transferSocket(channel, false);
	ttTrace("receiver", fd >= 0 ? "connected" : "connect-failed");
	if (fd < 0)
		return;
	::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) | O_NONBLOCK);
	struct InboundState
	{
		int fd = -1;
		int phase = 0;
		QByteArray bytes, reply;
		size_t written = 0;
		~InboundState()
		{
			if (fd >= 0)
				::close(fd);
		}
	};
	auto state = std::make_shared<InboundState>();
	state->fd = fd;
	state->bytes = QByteArray("KUSPAD-DROP ") + nonce + ' ' + QByteArray::number(static_cast<qint64>(::getpid())) + '\n';
	auto timer = new QTimer(this);
	timer->setInterval(100);
	const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + 15000;
	connect(timer, &QTimer::timeout, this, [this, timer, state, deadline] {
		bool done = false;
		if (state->phase == 0)
		{
			const auto sent = ::send(state->fd, state->bytes.constData() + state->written,
				state->bytes.size() - state->written, MSG_DONTWAIT | MSG_NOSIGNAL);
			if (sent > 0)
			{
				state->written += static_cast<size_t>(sent);
				if (state->written >= static_cast<size_t>(state->bytes.size()))
				{
					state->bytes.clear();
					state->written = 0;
					state->phase = 1;
				}
			}
			else if (sent < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
				done = true;
		}
		else if (state->phase == 1)
		{
			char chunk[4096];
			const auto received = ::recv(state->fd, chunk, sizeof(chunk), MSG_DONTWAIT);
			if (received > 0)
				state->bytes.append(chunk, static_cast<int>(received));
			else if (received == 0 || (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK))
				done = true; // a source that says nothing offers nothing
			if (!done && state->bytes.size() <= 65536 && state->bytes.contains('\n'))
			{
				const auto line = state->bytes.left(state->bytes.indexOf('\n'));
				const auto document = QJsonDocument::fromJson(line);
				state->reply = QByteArray("RESULT ") + (document.isObject()
					? receiveTabTransfer(document.object()) : QByteArray("error")) + '\n';
				ttTrace("receiver", "offer-processed");
				state->bytes.clear();
				state->written = 0;
				state->phase = 2;
			}
			else if (state->bytes.size() > 65536)
				done = true;
		}
		else if (state->phase == 2)
		{
			const auto sent = ::send(state->fd, state->reply.constData() + state->written,
				state->reply.size() - state->written, MSG_DONTWAIT | MSG_NOSIGNAL);
			if (sent > 0)
			{
				state->written += static_cast<size_t>(sent);
				if (state->written >= static_cast<size_t>(state->reply.size()))
					done = true;
			}
			else if (sent < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
				done = true;
		}
		if (!done && QDateTime::currentMSecsSinceEpoch() <= deadline)
			return;
		timer->stop();
		timer->deleteLater();
	});
	timer->start();
}

// The receiver's actual acceptance test: genuinely open exactly the offered
// file — or activate it when already open — and answer which disk revision
// this window now represents. A dirty or different-revision copy already
// open here is a conflict the user never loses data to: the transfer is
// refused without replacing anything.
QByteArray PreviewWindow::receiveTabTransfer(const QJsonObject &offer)
{
	const QString path = offer.value(QStringLiteral("path")).toString();
	const QString stamp = offer.value(QStringLiteral("stamp")).toString();
	const QFileInfo info(path);
	if (path.isEmpty() || stamp.isEmpty() || !info.isAbsolute() || !info.isFile())
		return QByteArray("missing");
	if (auto *existing = findFile(path))
	{
		// Already open here: only a clean copy of exactly the same revision
		// may absorb the transfer — anything else is the user's newer state
		// and wins untouched. The disk revision itself is re-read too: when
		// both open copies merely share the SAME stale stamp while the file
		// on disk has already moved on, the transfer's premise is void —
		// absorbing it would retire the source for a copy that no longer
		// represents anything current. Refuse and let both sides keep what
		// they have; the ordinary file-watcher path owns the reload question.
		if (existing->isDirty() || existing->doc->diskStamp != stamp)
			return QByteArray("conflict");
		NppFileStatus::Observation disk = NppFileStatus::inspect(path);
		if (NppFileStatus::revision(path, disk) != stamp)
			return QByteArray("stale");
		activatePage(existing);
		return QByteArray("ok ") + existing->doc->diskStamp.toUtf8();
	}
	// Recent-files changes only ever record a COMPLETED load — a transfer
	// that turns out stale or missing below must leave no trace of a file
	// the user never actually got.
	const int tabsBefore = allPages().size();
	addDocument(Source::File, info.absoluteFilePath(), singleEmptyDraft(_tabs));
	auto *page = findFile(path);
	if (!page)
		return QByteArray("missing");
	const QPointer<DocumentPage> pageGuard(page);
	DocumentState *const pageIdentity = page->doc.get();
	if (page->doc->diskStamp != stamp || page->isDirty())
	{
		// The disk file moved on between the source snapshot and this load —
		// what arrived is not what the user dragged. Undoing the open is
		// safe ONLY while the page is still exactly the untouched copy this
		// transfer created: the nested loops above may have let the user —
		// or a racing watcher answer — type into it or replace it, and that
		// state is never sacrificed to a rollback.
		if (pageGuard && pageGuard->doc.get() == pageIdentity && !pageGuard->isDirty()
			&& pageGuard->doc->path == info.absoluteFilePath() && allPages().size() > tabsBefore)
		{
			removePage(pageGuard, false);
			normalizeViews();
			if (auto *current = currentDocument())
				activatePage(current);
		}
		return QByteArray("stale");
	}
	_recentFiles->opened(path);
	// The language and caret handoff of docOpenInNewInstance, applied to the
	// document they traveled with exactly once.
	if (const QString udl = offer.value(QStringLiteral("udl")).toString(); !udl.isEmpty())
		if (const int command = NppUdl::Store::instance().commandForName(udl))
			setDocumentLanguagePublic(page, command);
	if (const QString lang = offer.value(QStringLiteral("lang")).toString(); !lang.isEmpty())
	{
		const auto needle = lang.toUtf8();
		for (int command : Languages::commands())
			if (Languages::internalName(command).toUtf8() == needle)
			{
				setDocumentLanguagePublic(page, command);
				break;
			}
		if (needle == "javascript")
			setDocumentLanguagePublic(page, IDM_LANG_JS);
	}
	const int line = offer.value(QStringLiteral("line")).toInt();
	const int col = offer.value(QStringLiteral("col")).toInt();
	if (line > 0 || col > 0)
	{
		const auto targetLine = static_cast<sptr_t>(qMax(0, line - 1));
		sptr_t pos = col > 0
			? page->send(SCI_FINDCOLUMN, static_cast<uptr_t>(targetLine), static_cast<sptr_t>(col - 1))
			: page->send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(targetLine));
		page->send(SCI_SETSEL, static_cast<uptr_t>(pos), static_cast<sptr_t>(pos));
		page->send(SCI_SCROLLCARET);
	}
	activatePage(page);
	return QByteArray("ok ") + page->doc->diskStamp.toUtf8();
}

void PreviewWindow::openInNewInstance(DocumentPage *page, bool move, const QPoint *pos)
{
	// The walls of Notepad_plus.cpp:2826-2827, re-checked at execution time:
	// a dirty, untitled or inaccessible buffer never reaches this command —
	// the document on disk IS the confirmed saved version, so closing the
	// tab here afterwards cannot lose a single unsaved byte by construction.
	if (!page || page->doc->source != Source::File || page->isDirty() || page->doc->unavailable)
		return;
	const QString path = page->doc->path;
	// docOpenInNewInstance (Notepad_plus.cpp:5119): the quoted file first,
	// then -multiInst -nosession, then the language — user-defined languages use
	// the original's separate -udl=<name> handoff rather than -ludf.
	QStringList args{path, QStringLiteral("-multiInst"), QStringLiteral("-nosession")};
	if (pos)
	{
		// Drag-out handoff: the drop point travels with the document, negative
		// coordinates included — a monitor left of or above the primary one is
		// a legitimate landing zone in X11.
		args.append(QStringLiteral("-x") + QString::number(pos->x()));
		args.append(QStringLiteral("-y") + QString::number(pos->y()));
	}
	if (NppUdl::isCommand(page->doc->language))
	{
		const QString udl = NppUdl::Store::instance().nameForCommand(page->doc->language);
		if (!udl.isEmpty())
			args.append(QStringLiteral("-udl=") + udl);
	}
	else if (const QString lang = Languages::internalName(page->doc->language); !lang.isEmpty())
		args.append(QStringLiteral("-l") + lang);
	const auto caret = page->send(SCI_GETCURRENTPOS);
	args.append(QStringLiteral("-n") + QString::number(page->send(SCI_LINEFROMPOSITION, caret) + 1));
	args.append(QStringLiteral("-c") + QString::number(page->send(SCI_GETCOLUMN, caret) + 1));
	// The move is confirmed by the receiving process over a private abstract
	// unix socket created solely for this transfer: the revision of the
	// document in memory right now — stat stamp plus the digest of the exact
	// loaded bytes — is what the child must report after genuinely loading
	// that file. A moved-away, replaced or unreadable disk file produces no
	// (or a different) acknowledgement and this window then keeps its copy —
	// the original document in memory is never traded for a process that
	// merely started. Nothing is written to any outside-chosen path: the
	// channel exists only as a kernel object owned by this operation.
	const QString expected = page->doc->diskStamp;
	const QString originalPath = path;
	DocumentState *const docIdentity = page->doc.get();
	int ackFd = -1;
	if (move)
	{
		const QByteArray channel = transferChannelName();
		ackFd = transferSocket(channel, true);
		if (ackFd >= 0)
			args.append(QStringLiteral("-transferAck=") + QString::fromUtf8(channel));
	}
	// The real installed launcher of this very build — never a test double:
	// the path of the running binary itself, started as an independent
	// process with no shell in between, so any Unicode or spacing of the
	// document path travels as exactly one argument.
	qint64 pid = 0;
	if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), args, QString(), &pid) || pid <= 0)
	{
		if (ackFd >= 0)
			::close(ackFd);
		showFileError(NppUiLanguage::commandCaption(move ? IDM_VIEW_GOTO_NEW_INSTANCE : IDM_VIEW_LOAD_IN_NEW_INSTANCE),
			NppUiLanguage::port("view.instance-launch-failed"), path);
		return;
	}
	if (!move)
		return;
	if (ackFd < 0)
		return; // no handshake could be arranged: the safe side is keeping the document
	// Await the receiver's revision report, then close exactly the document
	// the transfer started from: same page, same DocumentState identity,
	// same path and the same clean version it still represents. Saving or
	// Save-As meanwhile moves the version or the path on and the transfer is
	// off — the user's newer state always wins. The view is found through
	// tabsFor: whichever pane is active now is irrelevant.
	struct PendingReport
	{
		int fd = -1;
		QByteArray bytes;
		~PendingReport()
		{
			if (fd >= 0)
				::close(fd);
		}
	};
	QPointer<DocumentPage> target(page);
	auto state = std::make_shared<int>(0); // 0 waiting, 1 confirmed, 2 refused
	auto pending = std::make_shared<PendingReport>();
	auto timer = new QTimer(this);
	timer->setInterval(200);
	const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + 30000;
	connect(timer, &QTimer::timeout, this,
		[this, timer, target, expected, originalPath, docIdentity, ackFd, state, pending, deadline, pid] {
		if (*state == 0)
		{
			// The accepted connection survives across polls through the state
			// object: the bytes of a tiny report may simply not have arrived
			// in the same instant — EAGAIN means keep waiting, EOF before any
			// byte means the peer confirms nothing. Bounded by construction:
			// a revision stamp is a line of digits and hex — anything beyond
			// a few kilobytes is not a handshake at all and never matches.
			if (*state == 0 && pending->fd < 0)
			{
				const int connection = ::accept4(ackFd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
				if (connection >= 0)
				{
					// Only the very instance this transfer launched may confirm
					// it: the peer credentials of the connection are the kernel's
					// own record, not anything the sender claims. A foreign or
					// unrelated client is dropped and the wait continues — the
					// honest receiver still has until the deadline to connect.
					ucred cred{};
					socklen_t credLength = sizeof(cred);
					if (::getsockopt(connection, SOL_SOCKET, SO_PEERCRED, &cred, &credLength) == 0
						&& credLength == sizeof(cred)
						&& cred.pid == static_cast<pid_t>(pid) && cred.uid == ::getuid())
						pending->fd = connection;
					else
						::close(connection);
				}
			}
			if (pending->fd >= 0)
			{
				char chunk[1024];
				const auto received = ::recv(pending->fd, chunk, sizeof(chunk), MSG_DONTWAIT);
				if (received > 0)
				{
					pending->bytes.append(chunk, static_cast<int>(received));
					if (pending->bytes.size() > 4096 || pending->bytes.contains('\n'))
					{
						*state = QString::fromUtf8(pending->bytes.left(4096)).trimmed() == expected ? 1 : 2;
						::close(pending->fd);
						pending->fd = -1;
					}
				}
				else if (received == 0 || (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK))
				{
					if (!pending->bytes.isEmpty())
						*state = QString::fromUtf8(pending->bytes.left(4096)).trimmed() == expected ? 1 : 2;
					else
						*state = 2; // a channel peer that says nothing confirms nothing
					::close(pending->fd);
					pending->fd = -1;
				}
			}
		}
		const bool expired = QDateTime::currentMSecsSinceEpoch() > deadline;
		if (*state == 0 && !expired)
			return;
		timer->stop();
		timer->deleteLater();
		::close(ackFd); // closing the descriptor retires the abstract socket itself
		if (*state != 1 || !target)
			return;
		if (target->doc.get() != docIdentity || target->doc->path != originalPath
			|| target->doc->diskStamp != expected || target->isDirty())
			return;
		if (allPages().size() <= 1)
		{
			// The exact order of the original (Notepad_plus.cpp:5167-5171):
			// doClose FIRST, then the empty application closes itself. The
			// removal has to be real before closeEvent writes the session —
			// otherwise the writeback enumerates the still-open transferred
			// document and the file resurrects at the next launch. No
			// normalizeViews here: its replacement draft would only exist to
			// die with the window a moment later.
			removePage(target);
			close();
			// closeEvent is cancellable — a dirty project panel or UDL scratch
			// the user chooses to keep, a failed loaded-session writeback. The
			// document is already transferred either way: the receiver owns the
			// bytes now. A refused close must never leave the living window
			// tab-less — restore the ordinary empty draft and the working focus
			// exactly like any other last-document close does.
			if (isVisible())
			{
				normalizeViews();
				activatePage(currentDocument());
				periodicSnapshot();
			}
			return;
		}
		auto *view = tabsFor(target);
		if (!view)
			return;
		if (!peerIn(target, otherView(view)) && !mayClose(target))
			return;
		removePage(target);
		normalizeViews();
		activatePage(currentDocument());
		periodicSnapshot();
	});
	timer->start();
}

namespace {

// The exact desktop-entry ids of one browser product — native and packaged
// spellings of that product only. Chromium is NOT Chrome and another vendor
// is never an answer, exactly like the original looking for the concrete
// chrome.exe, firefox.exe or msedge.exe of one manufacturer.
QStringList browserIds(int id)
{
	if (id == IDM_VIEW_IN_FIREFOX)
		return {QStringLiteral("org.mozilla.firefox.desktop"), QStringLiteral("firefox.desktop")};
	if (id == IDM_VIEW_IN_CHROME)
		return {QStringLiteral("com.google.Chrome.desktop"), QStringLiteral("google-chrome.desktop")};
	if (id == IDM_VIEW_IN_EDGE)
		return {QStringLiteral("com.microsoft.Edge.desktop"), QStringLiteral("microsoft-edge.desktop")};
	return {};
}

// The registered application of the concrete product through the normal
// Linux desktop API: GIO resolves the exact desktop id — including Flatpak
// and other packaged registrations — and performs the documented Exec field
// expansion itself, at the field code's own position in the command line.
GDesktopAppInfo *browserApplication(int id)
{
	for (const auto &desktopId : browserIds(id))
		if (auto *application = g_desktop_app_info_new(desktopId.toUtf8().constData()))
			return application;
	return nullptr;
}

} // namespace

void PreviewWindow::viewInBrowser(int id)
{
	auto *page = currentDocument();
	// The original silently does nothing for an untitled buffer and opens
	// the file exactly as it exists on disk — unsaved edits are not exported.
	if (!page || page->doc->source != Source::File)
		return;
	// The concrete registered program of each command, never the default
	// browser: on Linux the registration means the executable of that
	// product being present, exactly like the App Paths registry entry the
	// original looks up. IE has no Linux installation at all — there the
	// original's own localized "cannot be found" box is the honest behavior.
	// The desktop registration through the normal Linux desktop API is the
	// primary truth: GIO itself expands the entry's field codes at their own
	// positions, so a forwarding-style Exec passes the file exactly where
	// the registration asks for it. A plain executable of the same product
	// on PATH is the fallback, like the original's plain program name.
	if (auto *application = browserApplication(id))
	{
		g_autoptr(GFile) file = g_file_new_for_path(QFile::encodeName(page->doc->path).constData());
		GList files{file, nullptr, nullptr};
		g_autoptr(GError) error = nullptr;
		const bool launched = g_app_info_launch(G_APP_INFO(application), &files, nullptr, &error);
		g_object_unref(application);
		if (launched)
			return;
	}
	QStringList candidates;
	if (id == IDM_VIEW_IN_FIREFOX)
		candidates = {QStringLiteral("firefox")};
	else if (id == IDM_VIEW_IN_CHROME)
		candidates = {QStringLiteral("google-chrome"), QStringLiteral("google-chrome-stable")};
	else if (id == IDM_VIEW_IN_EDGE)
		candidates = {QStringLiteral("microsoft-edge"), QStringLiteral("microsoft-edge-stable")};
	QString program;
	for (const auto &candidate : candidates)
	{
		program = QStandardPaths::findExecutable(candidate);
		if (!program.isEmpty())
			break;
	}
	if (!program.isEmpty())
	{
		// One single argument, no shell: spaces, quotes, Unicode or a hash in
		// the path cannot split or reinterpret it, and an absolute path never
		// parses as an option no matter what the file is called.
		if (QProcess::startDetached(program, {page->doc->path}))
			return;
	}
	QMessageBox dialog(QMessageBox::Information,
		NppUiLanguage::message("ViewInBrowser", "title", QStringLiteral("View Current File in Browser")),
		NppUiLanguage::message("ViewInBrowser", "message", QStringLiteral("Application cannot be found in your system.")),
		QMessageBox::Ok, this);
	dialog.setOption(QMessageBox::Option::DontUseNativeDialog);
	dialog.exec();
}

namespace NppRun {

// The variable set of the original RunDlg.cpp: exactly the documented names,
// same meanings. EXT_PART keeps the leading dot, like PathFindExtension.
QString variableValue(const QString &name, DocumentPage *page)
{
	const QString path = page && page->doc->source == Source::File ? page->doc->path : QString();
	if (name == QStringLiteral("FULL_CURRENT_PATH"))
		return path;
	if (name == QStringLiteral("CURRENT_DIRECTORY"))
		return path.isEmpty() ? QString() : QFileInfo(path).absolutePath();
	if (name == QStringLiteral("FILE_NAME"))
		return path.isEmpty() ? QString() : QFileInfo(path).fileName();
	if (name == QStringLiteral("NAME_PART"))
		return path.isEmpty() ? QString() : QFileInfo(path).completeBaseName();
	if (name == QStringLiteral("EXT_PART"))
	{
		const QString suffix = path.isEmpty() ? QString() : QFileInfo(path).suffix();
		return suffix.isEmpty() ? QString() : QStringLiteral(".") + suffix;
	}
	if (name == QStringLiteral("CURRENT_WORD"))
	{
		if (!page)
			return QString();
		// This Scintilla returns the plain character count without a terminator.
		const auto length = page->send(SCI_GETSELTEXT, 0, 0);
		if (length > 0)
		{
			QByteArray bytes(static_cast<int>(length) + 1, '\0');
			page->send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(bytes.data()));
			bytes.truncate(static_cast<int>(length));
			return QString::fromUtf8(bytes);
		}
		const auto caret = page->send(SCI_GETCURRENTPOS);
		const auto start = page->send(SCI_WORDSTARTPOSITION, caret, 1);
		const auto end = page->send(SCI_WORDENDPOSITION, caret, 1);
		if (end <= start)
			return QString();
		QByteArray bytes(static_cast<int>(end - start + 1), '\0');
		Sci_TextRangeFull range{};
		range.chrg.cpMin = start;
		range.chrg.cpMax = end;
		range.lpstrText = bytes.data();
		page->send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
		return QString::fromUtf8(bytes.constData());
	}
	if (name == QStringLiteral("NPP_DIRECTORY"))
		return QCoreApplication::applicationDirPath();
	if (name == QStringLiteral("NPP_FULL_FILE_PATH"))
		return QCoreApplication::applicationFilePath();
	// The original passes the Scintilla values through unchanged — both are
	// zero-based (SCI_LINEFROMPOSITION / SCI_GETCOLUMN of the caret), a
	// documented quirk every upstream command line relies on.
	if (name == QStringLiteral("CURRENT_LINE"))
		return page ? QString::number(page->send(SCI_LINEFROMPOSITION, page->send(SCI_GETCURRENTPOS))) : QStringLiteral("0");
	if (name == QStringLiteral("CURRENT_COLUMN"))
		return page ? QString::number(page->send(SCI_GETCOLUMN, page->send(SCI_GETCURRENTPOS))) : QStringLiteral("0");
	if (name == QStringLiteral("CURRENT_LINESTR"))
	{
		if (!page)
			return QString();
		const auto caret = page->send(SCI_GETCURRENTPOS);
		const auto line = page->send(SCI_LINEFROMPOSITION, caret);
		// SCI_LINELENGTH counts the line ending too, and the original copies
		// exactly those bytes — the trailing CR/LF is part of the value when
		// the line has one; the final line without a terminator yields none.
		const auto start = page->send(SCI_POSITIONFROMLINE, line);
		const auto length = page->send(SCI_LINELENGTH, line);
		QByteArray bytes(static_cast<int>(length + 1), '\0');
		Sci_TextRangeFull range{};
		range.chrg.cpMin = start;
		range.chrg.cpMax = start + length;
		range.lpstrText = bytes.data();
		page->send(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
		return QString::fromUtf8(bytes.constData());
	}
	return QString(); // VAR_NOT_RECOGNIZED — copied through verbatim by the caller
}

// expandNppEnvironmentStrs of the original: unknown or unclosed $(...) survive
// literally, exactly as upstream.
QString expandVariables(const QString &input, DocumentPage *page)
{
	static const QRegularExpression pattern(QStringLiteral(R"re(\$\(([A-Z_]+)\))re"));
	QString result = input;
	int offset = 0;
	for (;;)
	{
		const auto match = pattern.match(result, offset);
		if (!match.hasMatch())
			break;
		const QString name = match.captured(1);
		static const QSet<QString> known{QStringLiteral("FULL_CURRENT_PATH"), QStringLiteral("CURRENT_DIRECTORY"),
			QStringLiteral("FILE_NAME"), QStringLiteral("NAME_PART"), QStringLiteral("EXT_PART"),
			QStringLiteral("CURRENT_WORD"), QStringLiteral("NPP_DIRECTORY"), QStringLiteral("NPP_FULL_FILE_PATH"),
			QStringLiteral("CURRENT_LINE"), QStringLiteral("CURRENT_COLUMN"), QStringLiteral("CURRENT_LINESTR")};
		if (!known.contains(name))
		{
			offset = static_cast<int>(match.capturedEnd());
			continue;
		}
		const QString value = variableValue(name, page);
		result.replace(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), value);
		offset = static_cast<int>(match.capturedStart()) + value.size();
	}
	return result;
}

// Command::extractArgs of the original: the program token ends at the first
// space OUTSIDE double quotes, quotes toggle but stay in the token. The rest
// is the argument string, trimmed of surrounding spaces.
inline std::pair<QString, QString> extractProgramArgs(const QString &cmdline)
{
	bool quoted = false;
	int i = 0;
	for (; i < cmdline.size(); ++i)
	{
		if (cmdline[i] == u' ' && !quoted)
			break;
		if (cmdline[i] == u'"')
			quoted = !quoted;
	}
	QString program = cmdline.left(i);
	QString args;
	if (i < cmdline.size())
	{
		while (i < cmdline.size() && cmdline[i] == u' ')
			++i;
		args = cmdline.mid(i);
		while (args.endsWith(u' '))
			args.chop(1);
	}
	return {program, args};
}

// The documented Linux argument model of this port: there is no shell at all,
// so nothing in the substituted values can ever become another command or a
// shell expansion. Tokens are separated by unquoted whitespace; double quotes
// group (inside them a backslash escapes only the quote and the backslash
// itself), outside quotes a backslash makes the next character literal. A path
// with spaces or cyrillic therefore travels as exactly one argument when the
// user wrote it quoted — the same authoring rule the original documents.
QStringList parseArguments(const QString &input)
{
	QStringList result;
	QString current;
	bool inToken = false, quoted = false;
	for (int i = 0; i < input.size(); ++i)
	{
		const QChar c = input[i];
		if (!quoted && c.isSpace())
		{
			if (inToken)
			{
				result.append(current);
				current.clear();
				inToken = false;
			}
			continue;
		}
		inToken = true;
		if (c == u'"')
		{
			quoted = !quoted;
			continue;
		}
		if (c == u'\\' && i + 1 < input.size() && (!quoted || input[i + 1] == u'"' || input[i + 1] == u'\\'))
		{
			current.append(input[++i]);
			continue;
		}
		current.append(c);
	}
	if (inToken)
		result.append(current);
	return result;
}

inline QString stripQuotes(const QString &token)
{
	return parseArguments(token).value(0, token);
}

} // namespace NppRun
namespace {

// Parsing keeps the spacing-only text nodes of foreign extensions: the
// default QDomDocument mode strips them, which would silently damage
// sections this editor does not even know about.
QDomDocument parseShortcutsXml(const QByteArray &bytes, bool *ok = nullptr)
{
	QDomDocument doc;
	const auto result = doc.setContent(bytes, QDomDocument::ParseOption::PreserveSpacingOnlyNodes);
	const bool parsed = static_cast<bool>(result);
	if (ok)
		*ok = parsed;
	return parsed ? doc : QDomDocument();
}

// Serialization must never lie about the encoding: QDomDocument always
// renders UTF-8, while a file originally saved as UTF-16 carries a matching
// declaration — writing the UTF-8 bytes under the UTF-16 declaration
// produces a document no XML parser can read. The original encoding family
// is preserved: UTF-16 input is re-encoded as UTF-16 with its BOM, anything
// else is normalized to UTF-8 with a truthful declaration. All character
// data survives either way because parsing decoded it into QString first.
QByteArray serializeShortcutsXml(QDomDocument &doc, const QByteArray &originalBytes)
{
	QString text = doc.toString(2);
	const bool utf16le = originalBytes.startsWith("\xFF\xFE");
	const bool utf16be = originalBytes.startsWith("\xFE\xFF") && !utf16le;
	if (utf16le || utf16be)
	{
		QStringEncoder encoder(utf16le ? QStringConverter::Utf16LE : QStringConverter::Utf16BE,
			QStringEncoder::Flag::WriteBom);
		return encoder.encode(text);
	}
	// Normalize to UTF-8 with a declaration that tells the truth.
	static const QRegularExpression encoding(QStringLiteral("encoding\\s*=\\s*([\"'])[^\"']*\\1"),
		QRegularExpression::CaseInsensitiveOption);
	if (text.contains(encoding))
		text.replace(encoding, QStringLiteral("encoding=\"UTF-8\""));
	return text.toUtf8();
}

QString boolYesNo(bool value)
{
	return value ? QStringLiteral("yes") : QStringLiteral("no");
}

} // namespace

// The profile shortcuts.xml next to the other user configuration. Loading is
// tolerant exactly like the original: a missing file simply means no user
// commands, a broken one loads nothing and — crucially — is never overwritten
// by the save path below.
void PreviewWindow::loadUserCommands()
{
	_shortcutsLoadAttempted = true;
	const QString path = QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/shortcuts.xml");
	_userCommands.clear();
	if (_toggleMacroRecordingAction)
		_toggleMacroRecordingAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
	for (const int id : std::as_const(_internalXmlOverrideIds))
		_menus.clearShortcutOverride(id);
	_internalXmlOverrideIds.clear();
	_pluginXmlOverrides.clear();
	for (const auto &plugin : std::as_const(_pluginCommands))
	{
		if (!plugin.action)
			continue;
		if (plugin.defaultShortcut.isEmpty())
			plugin.action->setShortcuts({});
		else
			plugin.action->setShortcut(QKeySequence(plugin.defaultShortcut));
	}
	resetScintillaCommands();
	applyAllScintillaKeys();
	_shortcutsBaseline.clear();
	_shortcutsLoadExisted = false;
	QFile file(path);
	if (!file.exists())
		return;
	_shortcutsLoadExisted = true;
	if (!file.open(QIODevice::ReadOnly))
		return;
	const QByteArray bytes = file.readAll();
	_shortcutsBaseline = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
	bool parsedOk = false;
	const QDomDocument doc = parseShortcutsXml(bytes, &parsedOk);
	if (!parsedOk)
		return; // broken file: no commands, and the save path refuses to clobber it
	// Like the original, the saved commands are always listed in the Run menu —
	// the integrity check gates only their execution, never their visibility.
	const auto root = doc.documentElement();
	if (root.isNull() || root.tagName() != QStringLiteral("NotepadPlus"))
		return;

	const auto strokeOf = [](const QDomElement &node) {
		NppShortcutMapper::KeyStroke key;
		key.ctrl = node.attribute(QStringLiteral("Ctrl")) == QStringLiteral("yes");
		key.alt = node.attribute(QStringLiteral("Alt")) == QStringLiteral("yes");
		key.shift = node.attribute(QStringLiteral("Shift")) == QStringLiteral("yes");
		key.key = node.attribute(QStringLiteral("Key")).toInt();
		if (!key.key)
			key.ctrl = key.alt = key.shift = false;
		return key;
	};

	const auto internal = root.firstChildElement(QStringLiteral("InternalCommands"));
	for (auto node = internal.firstChildElement(QStringLiteral("Shortcut")); !node.isNull();
		node = node.nextSiblingElement(QStringLiteral("Shortcut")))
	{
		const int id = node.attribute(QStringLiteral("id")).toInt();
		if (!id)
			continue;
		const auto key = strokeOf(node);
		QList<QKeySequence> sequences;
		if (const QKeySequence sequence = key.sequence(); !sequence.isEmpty())
			sequences.append(sequence);
		if (id == toggleMacroRecordingCommand)
		{
			if (_toggleMacroRecordingAction)
				_toggleMacroRecordingAction->setShortcuts(sequences);
			continue;
		}
		if (!_menus.command(id))
			continue;
		_menus.setShortcutOverride(id, sequences);
		if (!_internalXmlOverrideIds.contains(id))
			_internalXmlOverrideIds.append(id);
	}

	const auto plugins = root.firstChildElement(QStringLiteral("PluginCommands"));
	for (auto node = plugins.firstChildElement(QStringLiteral("PluginCommand")); !node.isNull();
		node = node.nextSiblingElement(QStringLiteral("PluginCommand")))
	{
		const QString moduleName = node.attribute(QStringLiteral("moduleName"));
		const int internalID = node.attribute(QStringLiteral("internalID"), QStringLiteral("-1")).toInt();
		if (moduleName.isEmpty() || internalID < 0)
			continue;
		const auto key = strokeOf(node);
		const QString lookup = moduleName.toLower() + u'\n' + QString::number(internalID);
		_pluginXmlOverrides.insert(lookup, key);
		for (const auto &plugin : _pluginCommands)
		{
			if (!plugin.action || plugin.internalID != internalID || plugin.moduleName.compare(moduleName, Qt::CaseInsensitive) != 0)
				continue;
			const QKeySequence sequence = key.sequence();
			plugin.action->setShortcuts(sequence.isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{sequence});
		}
	}

	const auto scintillaKeys = root.firstChildElement(QStringLiteral("ScintillaKeys"));
	for (auto child = scintillaKeys.firstChildElement(); !child.isNull(); child = child.nextSiblingElement())
	{
		if (child.tagName() != QStringLiteral("ScintillaKey") && child.tagName() != QStringLiteral("ScintKey"))
			continue;
		const int scintillaId = child.attribute(QStringLiteral("ScintID"), QStringLiteral("-1")).toInt();
		const int menuCmdId = child.attribute(QStringLiteral("menuCmdID"), QStringLiteral("-1")).toInt();
		for (auto &command : _scintillaCommands)
		{
			if (command.scintillaId != scintillaId || command.menuCmdId != menuCmdId)
				continue;
			command.keys.clear();
			const auto first = strokeOf(child);
			if (first.key)
				command.keys.append(first);
			for (auto next = child.firstChildElement(QStringLiteral("NextKey")); !next.isNull();
				next = next.nextSiblingElement(QStringLiteral("NextKey")))
			{
				const auto key = strokeOf(next);
				if (key.key)
					command.keys.append(key);
			}
			break;
		}
	}
	applyAllScintillaKeys();

	for (auto section = root.firstChildElement(QStringLiteral("UserDefinedCommands")); !section.isNull(); section = QDomElement())
	{
		for (auto node = section.firstChildElement(QStringLiteral("Command")); !node.isNull();
			node = node.nextSiblingElement(QStringLiteral("Command")))
		{
			RunUserCommand command;
			command.name = node.attribute(QStringLiteral("name"));
			command.ctrl = node.attribute(QStringLiteral("Ctrl")) == QStringLiteral("yes");
			command.alt = node.attribute(QStringLiteral("Alt")) == QStringLiteral("yes");
			command.shift = node.attribute(QStringLiteral("Shift")) == QStringLiteral("yes");
			command.key = node.attribute(QStringLiteral("Key")).toInt();
			command.cmdline = node.text();
			if (!command.name.isEmpty() && !command.cmdline.isEmpty())
				_userCommands.append(command);
		}
	}
	loadMacros(doc);
	rebuildMacroMenu();
	updateMacroState();
}

// Opens the real shortcuts.xml for review the way the original does. No
// monitoring is ever implied here, and the read-only mode is applied only to
// the page identified by path — never to whatever happens to be current. A
// file the user already opened for editing keeps the user's unsaved edits
// and its mode untouched: the review must not destroy user data.
void PreviewWindow::openShortcutsForReview()
{
	const QString path = QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/shortcuts.xml");
	if (auto *page = findFile(QFileInfo(path).absoluteFilePath()))
	{
		activatePage(page);
		return;
	}
	openPaths(QStringList() << path);
	if (auto *page = findFile(QFileInfo(path).absoluteFilePath()))
	{
		activatePage(page);
		page->send(SCI_SETREADONLY, 1, 0);
	}
}

// The execution-time integrity check of the original (NppCommands.cpp): the
// saved commands are always visible, but running one requires the on-disk
// content to be exactly what the user last confirmed with
// "Validate shortcuts.xml" (or what this editor itself wrote). On a mismatch
// the real file opens read-only for review and the upstream warning explains
// the confirmation step; the command is not executed. Returns the confirmed
// bytes on success.
bool PreviewWindow::trustedShortcutsBytes(QByteArray *bytesOut)
{
	const QString path = QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/shortcuts.xml");
	QFile file(path);
	QString key;
	if (file.exists() && file.open(QIODevice::ReadOnly))
	{
		const QByteArray bytes = file.readAll();
		const QString hash = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
		const QSettings freshSettings(_preferences.fileName(), QSettings::IniFormat);
		const QString trusted = freshSettings.value(QStringLiteral("run/shortcutsTrustedHash")).toString();
		if (!trusted.isEmpty() && trusted == hash)
		{
			if (bytesOut)
				*bytesOut = bytes;
			return true;
		}
		key = trusted.isEmpty() ? QStringLiteral("ShortcutsXmlHMACMissing") : QStringLiteral("ShortcutsXmlTampered");
	}
	else
		key = QStringLiteral("ShortcutsXmlTampered");
	openShortcutsForReview();
	// The upstream nativeLang texts, with the real Linux settings file name.
	QString text = NppUiLanguage::message(key.toLatin1().constData(), "message")
		.replace(QStringLiteral("config.xml"), QStringLiteral("kuspad-plus-plus.ini"));
	// The review can be showing unsaved buffer edits while the mismatch
	// concerns the disk bytes: say so explicitly instead of letting the two
	// versions be confused, and point at the way out before validating.
	if (auto *review = findFile(QFileInfo(path).absoluteFilePath()); review && review->send(SCI_GETMODIFY))
		text += u'\n' + NppUiLanguage::port("run.review-dirty");
	QMessageBox::warning(this, NppUiLanguage::message(key.toLatin1().constData(), "title"), text);
	return false;
}

// Executes a user command by name. The command line is taken from the
// CURRENT confirmed file content — never from a stale string captured when
// the menu was built: if another instance confirmed a version where the
// command was edited, renamed or deleted, it is that version which decides.
void PreviewWindow::executeUserCommand(const QString &name)
{
	QByteArray bytes;
	if (!trustedShortcutsBytes(&bytes))
		return;
	bool parsedOk = false;
	const QDomDocument doc = parseShortcutsXml(bytes, &parsedOk);
	QString cmdline;
	if (parsedOk && doc.documentElement().tagName() == QStringLiteral("NotepadPlus"))
	{
		const auto section = doc.documentElement().firstChildElement(QStringLiteral("UserDefinedCommands"));
		for (auto node = section.firstChildElement(QStringLiteral("Command")); !node.isNull();
			node = node.nextSiblingElement(QStringLiteral("Command")))
			if (node.attribute(QStringLiteral("name")) == name)
			{
				cmdline = node.text();
				break;
			}
	}
	if (cmdline.isEmpty())
	{
		// The confirmed version no longer carries this command: say so and
		// refresh the menu to the file's truth.
		QMessageBox::information(this, NppUiLanguage::port("run.command-gone-title"),
			NppUiLanguage::port("run.command-gone").arg(name));
		loadUserCommands();
		rebuildRunMenu();
		return;
	}
	runCommandLine(cmdline);
}

// Saving a user command NEVER rewrites the document from scratch: the file
// is re-read fresh under an inter-instance lock, and only the missing Command
// nodes are appended to the existing DOM. Every previous command keeps all
// of its attributes (known or unknown), comments, macro/plugin/foreign
// sections and formatting survive because the parsed document itself is
// written back. The write is atomic (QSaveFile) and serialized between
// instances through an flock on a sidecar lock file, so two instances saving
// concurrently both keep their commands: the second writer re-reads inside
// the lock and merges onto the first writer's already committed content.
//
// Hard refusals — the original bytes are never replaced without a clear user
// decision:
//  - the file is corrupted or unreadable XML;
//  - the file is valid XML but its root is not NotepadPlus;
//  - the content is not the one the user last confirmed (an unreviewed
//    foreign file, a late creation by another program, a manual edit after
//    validation) — the user must review it and use "Validate shortcuts.xml"
//    first, exactly the confirmation the execution path requires;
//  - the file existed when this instance read it and has since been removed.
bool PreviewWindow::saveUserCommands(const RunUserCommand &newCommand, QString *errorOut)
{
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		QDomElement section = root.firstChildElement(QStringLiteral("UserDefinedCommands"));
		if (section.isNull())
		{
			section = doc.createElement(QStringLiteral("UserDefinedCommands"));
			root.appendChild(section);
		}
		// Only the one command the user just asked to save joins the confirmed
		// document. Anything renamed, edited or deleted in this version must not
		// be resurrected from this instance's stale in-memory copy.
		bool present = false;
		for (auto node = section.firstChildElement(QStringLiteral("Command")); !node.isNull();
			node = node.nextSiblingElement(QStringLiteral("Command")))
		{
			if (node.attribute(QStringLiteral("name")) == newCommand.name && node.text() == newCommand.cmdline)
			{
				present = true;
				break;
			}
		}
		if (!present)
		{
			auto node = doc.createElement(QStringLiteral("Command"));
			node.setAttribute(QStringLiteral("name"), newCommand.name);
			node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(newCommand.ctrl));
			node.setAttribute(QStringLiteral("Alt"), boolYesNo(newCommand.alt));
			node.setAttribute(QStringLiteral("Shift"), boolYesNo(newCommand.shift));
			node.setAttribute(QStringLiteral("Key"), newCommand.key);
			node.appendChild(doc.createTextNode(newCommand.cmdline));
			section.appendChild(node);
		}
		return true;
	}, errorOut);
}

bool PreviewWindow::saveInternalCommandShortcut(int id, const NppShortcutMapper::KeyStroke &key, QString *error)
{
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		auto section = root.firstChildElement(QStringLiteral("InternalCommands"));
		if (section.isNull())
		{
			section = doc.createElement(QStringLiteral("InternalCommands"));
			root.appendChild(section);
		}
		QDomElement node;
		for (auto candidate = section.firstChildElement(QStringLiteral("Shortcut")); !candidate.isNull();
			candidate = candidate.nextSiblingElement(QStringLiteral("Shortcut")))
			if (candidate.attribute(QStringLiteral("id")).toInt() == id)
			{
				node = candidate;
				break;
			}
		if (node.isNull())
		{
			node = doc.createElement(QStringLiteral("Shortcut"));
			section.appendChild(node);
		}
		node.setAttribute(QStringLiteral("id"), id);
		node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(key.ctrl));
		node.setAttribute(QStringLiteral("Alt"), boolYesNo(key.alt));
		node.setAttribute(QStringLiteral("Shift"), boolYesNo(key.shift));
		node.setAttribute(QStringLiteral("Key"), key.key);
		return true;
	}, error);
}

bool PreviewWindow::savePluginCommandShortcut(const QString &moduleName, int internalID,
	const NppShortcutMapper::KeyStroke &key, QString *error)
{
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		auto section = root.firstChildElement(QStringLiteral("PluginCommands"));
		if (section.isNull())
		{
			section = doc.createElement(QStringLiteral("PluginCommands"));
			root.appendChild(section);
		}
		QDomElement node;
		for (auto candidate = section.firstChildElement(QStringLiteral("PluginCommand")); !candidate.isNull();
			candidate = candidate.nextSiblingElement(QStringLiteral("PluginCommand")))
			if (candidate.attribute(QStringLiteral("moduleName")).compare(moduleName, Qt::CaseInsensitive) == 0
				&& candidate.attribute(QStringLiteral("internalID")).toInt() == internalID)
			{
				node = candidate;
				break;
			}
		if (node.isNull())
		{
			node = doc.createElement(QStringLiteral("PluginCommand"));
			section.appendChild(node);
		}
		node.setAttribute(QStringLiteral("moduleName"), moduleName);
		node.setAttribute(QStringLiteral("internalID"), internalID);
		node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(key.ctrl));
		node.setAttribute(QStringLiteral("Alt"), boolYesNo(key.alt));
		node.setAttribute(QStringLiteral("Shift"), boolYesNo(key.shift));
		node.setAttribute(QStringLiteral("Key"), key.key);
		return true;
	}, error);
}

bool PreviewWindow::saveScintillaCommandKeys(int scintillaId, int menuCmdId,
	const QVector<NppShortcutMapper::KeyStroke> &keys, QString *error)
{
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		auto section = root.firstChildElement(QStringLiteral("ScintillaKeys"));
		if (section.isNull())
		{
			section = doc.createElement(QStringLiteral("ScintillaKeys"));
			root.appendChild(section);
		}
		QDomElement node;
		for (auto candidate = section.firstChildElement(); !candidate.isNull(); candidate = candidate.nextSiblingElement())
		{
			if ((candidate.tagName() == QStringLiteral("ScintillaKey") || candidate.tagName() == QStringLiteral("ScintKey"))
				&& candidate.attribute(QStringLiteral("ScintID")).toInt() == scintillaId
				&& candidate.attribute(QStringLiteral("menuCmdID")).toInt() == menuCmdId)
			{
				node = candidate;
				break;
			}
		}
		if (!node.isNull() && node.tagName() != QStringLiteral("ScintillaKey"))
		{
			section.removeChild(node);
			node = QDomElement();
		}
		if (node.isNull())
		{
			node = doc.createElement(QStringLiteral("ScintillaKey"));
			section.appendChild(node);
		}
		node.setAttribute(QStringLiteral("ScintID"), scintillaId);
		node.setAttribute(QStringLiteral("menuCmdID"), menuCmdId);
		for (auto child = node.firstChildElement(QStringLiteral("NextKey")); !child.isNull();)
		{
			const auto next = child.nextSiblingElement(QStringLiteral("NextKey"));
			node.removeChild(child);
			child = next;
		}
		const auto write = [](QDomElement target, const NppShortcutMapper::KeyStroke &key) {
			target.setAttribute(QStringLiteral("Ctrl"), boolYesNo(key.ctrl));
			target.setAttribute(QStringLiteral("Alt"), boolYesNo(key.alt));
			target.setAttribute(QStringLiteral("Shift"), boolYesNo(key.shift));
			target.setAttribute(QStringLiteral("Key"), key.key);
		};
		write(node, keys.value(0));
		for (int i = 1; i < keys.size(); ++i)
		{
			auto next = doc.createElement(QStringLiteral("NextKey"));
			write(next, keys[i]);
			node.appendChild(next);
		}
		return true;
	}, error);
}

bool PreviewWindow::saveMapperMacro(int index, const QString &originalName, const QString &name,
	const NppShortcutMapper::KeyStroke &key, bool remove, QString *error)
{
	(void)index;
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		auto section = root.firstChildElement(QStringLiteral("Macros"));
		if (section.isNull())
		{
			if (remove)
				return true;
			section = doc.createElement(QStringLiteral("Macros"));
			root.appendChild(section);
		}
		for (auto node = section.firstChildElement(QStringLiteral("Macro")); !node.isNull();
			node = node.nextSiblingElement(QStringLiteral("Macro")))
		{
			if (node.attribute(QStringLiteral("name")) != originalName)
				continue;
			if (remove)
			{
				section.removeChild(node);
				return true;
			}
			node.setAttribute(QStringLiteral("name"), name);
			node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(key.ctrl));
			node.setAttribute(QStringLiteral("Alt"), boolYesNo(key.alt));
			node.setAttribute(QStringLiteral("Shift"), boolYesNo(key.shift));
			node.setAttribute(QStringLiteral("Key"), key.key);
			return true;
		}
		return true;
	}, error);
}

bool PreviewWindow::saveMapperUserCommand(int index, const QString &originalName, const QString &name,
	const NppShortcutMapper::KeyStroke &key, bool remove, QString *error)
{
	(void)index;
	return updateShortcutsXml([&](QDomDocument &doc) {
		auto root = doc.documentElement();
		auto section = root.firstChildElement(QStringLiteral("UserDefinedCommands"));
		if (section.isNull())
		{
			if (remove)
				return true;
			section = doc.createElement(QStringLiteral("UserDefinedCommands"));
			root.appendChild(section);
		}
		for (auto node = section.firstChildElement(QStringLiteral("Command")); !node.isNull();
			node = node.nextSiblingElement(QStringLiteral("Command")))
		{
			if (node.attribute(QStringLiteral("name")) != originalName)
				continue;
			if (remove)
			{
				section.removeChild(node);
				return true;
			}
			node.setAttribute(QStringLiteral("name"), name);
			node.setAttribute(QStringLiteral("Ctrl"), boolYesNo(key.ctrl));
			node.setAttribute(QStringLiteral("Alt"), boolYesNo(key.alt));
			node.setAttribute(QStringLiteral("Shift"), boolYesNo(key.shift));
			node.setAttribute(QStringLiteral("Key"), key.key);
			return true;
		}
		return true;
	}, error);
}

QVector<NppShortcutMapper::Item> PreviewWindow::shortcutMapperItems() const
{
	using NppShortcutMapper::Item;
	using NppShortcutMapper::Kind;
	QVector<Item> result;
	int index = 0;
	for (const auto &command : _menus.commandInfos())
	{
		// The non-menu toggle command precedes the recording entries in the
		// accelerator table of the original (Parameters.cpp:480-482); its row
		// joins the Macro category here at the same relative position. The
		// name resolves through the same MainCommandNames localization as the
		// menu rows — russian.xml carries the dedicated entry for id 50005.
		if (command.id == IDM_MACRO_STARTRECORDINGMACRO)
		{
			Item toggle;
			toggle.kind = Kind::MainMenu;
			toggle.id = toggleMacroRecordingCommand;
			toggle.index = index++;
			toggle.name = NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", toggleMacroRecordingCommand, QStringLiteral("Toggle macro recording"));
			toggle.category = NppUiLanguage::plainCaption(NppUiLanguage::menu("Entries", QString::fromLatin1("macro"), QStringLiteral("Macro")));
			if (_toggleMacroRecordingAction)
				for (const auto &sequence : _toggleMacroRecordingAction->shortcuts())
					if (const auto key = NppShortcutMapper::strokeFromSequence(sequence); key.key)
						toggle.keys.append(key);
			result.append(toggle);
		}
		Item item;
		item.kind = Kind::MainMenu;
		item.id = command.id;
		item.index = index++;
		item.name = NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", command.id, command.name);
		item.category = command.category;
		for (const auto &sequence : command.bindings)
		{
			const auto key = NppShortcutMapper::strokeFromSequence(sequence);
			if (key.key)
				item.keys.append(key);
		}
		result.append(item);
	}
	index = 0;
	for (const auto &macro : _namedMacros)
	{
		Item item;
		item.kind = Kind::Macro;
		item.id = index;
		item.index = index++;
		item.name = macro.name;
		if (macro.key)
			item.keys.append({macro.ctrl, macro.alt, macro.shift, macro.key});
		result.append(item);
	}
	index = 0;
	for (const auto &command : _userCommands)
	{
		Item item;
		item.kind = Kind::RunCommand;
		item.id = index;
		item.index = index++;
		item.name = command.name;
		if (command.key)
			item.keys.append({command.ctrl, command.alt, command.shift, command.key});
		result.append(item);
	}
	index = 0;
	for (const auto &plugin : _pluginCommands)
	{
		Item item;
		item.kind = Kind::PluginCommand;
		item.id = plugin.internalID;
		item.index = index++;
		item.name = plugin.title;
		item.category = plugin.moduleName;
		item.moduleName = plugin.moduleName;
		if (plugin.action && !plugin.action->shortcut().isEmpty())
		{
			const auto key = NppShortcutMapper::strokeFromSequence(plugin.action->shortcut());
			if (key.key)
				item.keys.append(key);
		}
		result.append(item);
	}
	index = 0;
	for (const auto &command : _scintillaCommands)
	{
		Item item;
		item.kind = Kind::ScintillaCommand;
		item.id = command.scintillaId;
		item.subId = command.menuCmdId;
		item.index = index++;
		item.name = command.name;
		item.keys = command.keys;
		result.append(item);
	}
	return result;
}

bool PreviewWindow::applyShortcutMapperItem(const NppShortcutMapper::Item &original,
	const NppShortcutMapper::Item &edited, QString *error)
{
	using NppShortcutMapper::Kind;
	const auto key = edited.keys.value(0);
	switch (original.kind)
	{
		case Kind::MainMenu:
		{
			if (!saveInternalCommandShortcut(original.id, key, error))
				return false;
			QList<QKeySequence> sequences;
			if (const QKeySequence sequence = key.sequence(); !sequence.isEmpty())
				sequences.append(sequence);
			if (original.id == toggleMacroRecordingCommand)
			{
				if (_toggleMacroRecordingAction)
					_toggleMacroRecordingAction->setShortcuts(sequences);
				return true;
			}
			_menus.setShortcutOverride(original.id, sequences);
			if (!_internalXmlOverrideIds.contains(original.id))
				_internalXmlOverrideIds.append(original.id);
			return true;
		}
		case Kind::Macro:
		{
			const int index = original.id;
			if (index < 0 || index >= _namedMacros.size() || edited.name.trimmed().isEmpty())
				return false;
			if (!saveMapperMacro(index, original.name, edited.name.trimmed(), key, false, error))
				return false;
			_namedMacros[index].name = edited.name.trimmed();
			_namedMacros[index].ctrl = key.ctrl;
			_namedMacros[index].alt = key.alt;
			_namedMacros[index].shift = key.shift;
			_namedMacros[index].key = key.key;
			rebuildMacroMenu();
			updateMacroState();
			return true;
		}
		case Kind::RunCommand:
		{
			const int index = original.id;
			if (index < 0 || index >= _userCommands.size() || edited.name.trimmed().isEmpty())
				return false;
			if (!saveMapperUserCommand(index, original.name, edited.name.trimmed(), key, false, error))
				return false;
			_userCommands[index].name = edited.name.trimmed();
			_userCommands[index].ctrl = key.ctrl;
			_userCommands[index].alt = key.alt;
			_userCommands[index].shift = key.shift;
			_userCommands[index].key = key.key;
			rebuildRunMenu();
			return true;
		}
		case Kind::PluginCommand:
		{
			for (const auto &plugin : _pluginCommands)
			{
				if (plugin.internalID != original.id || plugin.moduleName.compare(original.moduleName, Qt::CaseInsensitive) != 0)
					continue;
				if (!savePluginCommandShortcut(plugin.moduleName, plugin.internalID, key, error))
					return false;
				const QKeySequence sequence = key.sequence();
				if (plugin.action)
					plugin.action->setShortcuts(sequence.isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{sequence});
				_pluginXmlOverrides.insert(plugin.moduleName.toLower() + u'\n' + QString::number(plugin.internalID), key);
				return true;
			}
			return false;
		}
		case Kind::ScintillaCommand:
		{
			for (auto &command : _scintillaCommands)
			{
				if (command.scintillaId != original.id || command.menuCmdId != original.subId)
					continue;
				if (!saveScintillaCommandKeys(command.scintillaId, command.menuCmdId, edited.keys, error))
					return false;
				command.keys = edited.keys;
				applyAllScintillaKeys();
				return true;
			}
			return false;
		}
	}
	return false;
}

bool PreviewWindow::deleteShortcutMapperItem(const NppShortcutMapper::Item &item, QString *error)
{
	using NppShortcutMapper::Kind;
	const int index = item.id;
	if (item.kind == Kind::Macro)
	{
		if (index < 0 || index >= _namedMacros.size())
			return false;
		if (!saveMapperMacro(index, item.name, item.name, {}, true, error))
			return false;
		if (auto *action = _namedMacros[index].action)
		{
			if (_macroMenu)
				_macroMenu->removeAction(action);
			removeAction(action);
			delete action;
			_namedMacros[index].action = nullptr;
		}
		_namedMacros.removeAt(index);
		rebuildMacroMenu();
		updateMacroState();
		return true;
	}
	if (item.kind == Kind::RunCommand)
	{
		if (index < 0 || index >= _userCommands.size())
			return false;
		if (!saveMapperUserCommand(index, item.name, item.name, {}, true, error))
			return false;
		_userCommands.removeAt(index);
		rebuildRunMenu();
		return true;
	}
	return false;
}

void PreviewWindow::showShortcutMapper()
{
	if (!_shortcutsLoadAttempted)
		loadUserCommands();
	NppShortcutMapper::Hooks hooks;
	hooks.items = [this] { return shortcutMapperItems(); };
	hooks.apply = [this](const NppShortcutMapper::Item &original, const NppShortcutMapper::Item &edited, QString *error) {
		return applyShortcutMapperItem(original, edited, error);
	};
	hooks.remove = [this](const NppShortcutMapper::Item &item, QString *error) {
		return deleteShortcutMapperItem(item, error);
	};
	const QPointer<QWidget> focusBefore = QApplication::focusWidget();
	NppShortcutMapper::ShortcutMapperDialog dialog(hooks, this);
	dialog.exec();
	restoreFocusAfterDialog(focusBefore);
}

// The user commands live in the Run menu after the Validate entry, exactly
// where the original inserts them, each with its own shortcut.
void PreviewWindow::rebuildRunMenu()
{
	auto *anchor = _menus.command(IDM_EXECUTE);
	if (!anchor)
		return;
	auto *menu = qobject_cast<QMenu *>(anchor->parent());
	if (!menu)
		return;
	if (!_shortcutsLoadAttempted)
		loadUserCommands();
	// The Validate entry is the last static entry of the Run menu, so
	// everything behind it is the user command block. Positional cleanup can
	// neither leak nor stack separators, regardless of how often the menu is
	// rebuilt or what happened to the actions in between.
	const auto existing = menu->actions();
	int tail = -1;
	for (int i = 0; i < existing.size(); ++i)
		if (existing[i]->data().toInt() == IDM_EXECUTE_VALIDATE_SHORTCUTSXML)
			tail = i;
	if (tail >= 0)
		for (int i = existing.size() - 1; i > tail; --i)
			delete existing[i];
	_userCommandActions.clear();
	if (_userCommands.isEmpty())
		return;
	menu->addSeparator();
	for (const auto &command : std::as_const(_userCommands))
	{
		auto *action = menu->addAction(command.name);
		const auto sequence = command.sequence();
		if (!sequence.isEmpty())
			action->setShortcut(sequence);
		const QString name = command.name;
		connect(action, &QAction::triggered, this, [this, name] {
			// The original's execution-time integrity check: the entries are
			// always visible, but running one requires confirmed content —
			// and it is the current confirmed content which decides what runs.
			executeUserCommand(name);
		});
	}
}

// Command::run of the original: split the program token from the argument
// string BEFORE expansion, expand the variables in both, then execute. The
// Linux execution is a direct process spawn — no shell anywhere in the path,
// so a substituted file name or selection can never become another command;
// the argument string is tokenized by the documented quote rules.
bool PreviewWindow::runCommandLine(const QString &cmdline, bool reportError)
{
	// The Linux execution model is stronger than the inherited flat command
	// line: tokenization happens BEFORE variable expansion, so a substituted
	// file name or selection can never split into extra arguments or re-toggle
	// the user's quotes — whatever a variable expands to stays inside exactly
	// the argument the user wrote it in. There is no shell anywhere in the
	// path, so nothing can become another command either.
	auto split = NppRun::extractProgramArgs(cmdline);
	QString program = NppRun::expandVariables(NppRun::stripQuotes(split.first), currentDocument());
	const QStringList tokens = NppRun::parseArguments(split.second);
	QStringList arguments;
	for (const auto &token : tokens)
		arguments.append(NppRun::expandVariables(token, currentDocument()));
	if (program.isEmpty())
		return false;
	qint64 pid = 0;
	const bool started = QProcess::startDetached(program, arguments, QStringLiteral("."), &pid);
	if (!started && reportError)
	{
		// The failure text of the original: command, arguments and the reason.
		// startDetached reports no errno, so the usual causes are classified
		// from the file itself — a missing program must not read like a crash.
		const QFileInfo binary(program);
		QString reason;
		if (!binary.exists())
			reason = QStringLiteral("No such file or directory");
		else if (!binary.isExecutable())
			reason = QStringLiteral("Permission denied");
		else
			reason = QStringLiteral("start failed");
		const QString text = NppUiLanguage::port("run.run-failed")
			.arg(program, arguments.join(u' '), reason);
		QMessageBox::information(this, NppUiLanguage::port("run.run-failed-title"), text);
	}
	return started;
}

// --linux-run-picker: the file chooser of the Run dialog as a separate
// process. The KDE native chooser (KFileWidget) crashes inside KIO's own
// nested-event-loop machinery on some systems — a defect no application
// code in the same process can survive. Running the chooser in this child
// process keeps the editor, its dirty documents and the typed command
// alive no matter what happens inside the platform libraries: the parent
// only ever reads the result bytes. The protocol is deliberately exact:
// stdout carries the selected path as raw filesystem bytes, no separators
// (a file name may contain anything but NUL and slash), empty output means
// cancellation; the exit code is 0 in both cases because any abnormal exit
// IS the failure the parent must report. Usage is internal:
//   kuspad-plus-plus --linux-run-picker <transient-winid-hex> <title>
static int runFilePickerMain(int argc, char **argv)
{
	QApplication app(argc, argv);
	const QString title = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();
	QFileDialog picker(nullptr, title);
	picker.setFileMode(QFileDialog::ExistingFile);
	picker.setObjectName(QStringLiteral("runFilePicker"));
	// Bind the chooser to the Run dialog's window so the window manager
	// stacks and focuses it with the application it belongs to. Cross-process
	// transient-for exists on X11 (WM_TRANSIENT_FOR); on Wayland the
	// compositor owns focus order and KWin already returns focus to the
	// editor window when a child chooser closes — verified behaviour.
	if (argc > 2 && QGuiApplication::platformName() == QLatin1String("xcb"))
	{
		bool numeric = false;
		const xcb_window_t parent = static_cast<xcb_window_t>(QString::fromLatin1(argv[2]).toULongLong(&numeric, 16));
		if (numeric && parent)
		{
			if (xcb_connection_t *connection = NppKwinAbove::X11::connection())
			{
				const xcb_window_t self = static_cast<xcb_window_t>(picker.winId());
				const xcb_atom_t transientFor = NppKwinAbove::X11::atom(connection, "WM_TRANSIENT_FOR");
				xcb_change_property(connection, XCB_PROP_MODE_REPLACE, self, transientFor,
					XCB_ATOM_WINDOW, 32, 1, &parent);
				xcb_flush(connection);
			}
		}
	}
	const int result = picker.exec();
	if (result == QDialog::Accepted && !picker.selectedFiles().isEmpty())
	{
		const QByteArray path = QFile::encodeName(picker.selectedFiles().constFirst());
		if (!path.isEmpty())
		{
			fwrite(path.constData(), 1, size_t(path.size()), stdout);
			fflush(stdout);
		}
	}
	return 0;
}

// The chooser runs out-of-process whenever the platform theme provides a
// NATIVE dialog (KDE's KFileWidget being the important case): only then is
// third-party code with nested event loops involved. With no native dialog
// in play — offscreen test platforms, the generic theme — the fallback is
// Qt's own widget dialog, which carries no such risk and stays in-process
// exactly as before.
static bool runPickerNeedsProcess()
{
	const QString platform = QGuiApplication::platformName();
	if (platform != QLatin1String("xcb") && platform != QLatin1String("wayland"))
		return false;
	const QByteArray theme = qgetenv("QT_QPA_PLATFORMTHEME");
	if (!theme.isEmpty())
		return theme != "generic" && theme != "qt5ct" && theme != "qt6ct";
	// Plasma and GTK sessions select their native theme automatically even
	// without the variable; an empty desktop hint means a minimal session
	// with no native chooser integration.
	return !qgetenv("XDG_CURRENT_DESKTOP").isEmpty();
}

namespace {
// Enter in the Run combo is the original's DEFPUSHBUTTON IDOK activation: the
// Win32 dialog manager always delivers it to the default button. Qt's own
// propagation is conditional — the editable combobox line edit consumes Return
// whenever its completer can match the text against the model, which is exactly
// the case of a command already present in history. The window system may also
// address the key to the QComboBox itself after modal focus transitions (the
// embedded line edit is only its input proxy), so filtering the line edit alone
// still leaves the physical receiver without the original activation. The
// filter is installed on both widgets and makes activation deterministic and
// exactly-once: with no popup open it clicks Run itself and swallows the key,
// so neither the combo, line edit nor dialog can produce a second activation;
// while the list or the completer popup is open the key keeps its selection
// meaning, as with the original's dropped list.
class RunComboActivation : public QObject
{
public:
	RunComboActivation(QComboBox *combo, QPushButton *run) : QObject(combo), _combo(combo), _run(run) {}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::KeyPress)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
			{
				bool selecting = _combo->view() && _combo->view()->isVisible();
				if (auto *completer = _combo->completer())
					if (completer->popup() && completer->popup()->isVisible())
						selecting = true;
				if (!selecting)
				{
					_run->click();
					return true;
				}
			}
		}
		return QObject::eventFilter(watched, event);
	}

private:
	QComboBox *_combo;
	QPushButton *_run;
};
}

void PreviewWindow::showRunDialog()
{
	if (!_shortcutsLoadAttempted)
		loadUserCommands();
	QDialog dialog(this);
	dialog.setObjectName(QStringLiteral("runDialog"));
	// The upstream dialog: caption from <Run title="Run...">, the group label
	// is control 1903, the buttons are ids 1/1904/2 of the same nativeLang
	// section — mnemonics travel with the catalog texts.
	dialog.setWindowTitle(NppUiLanguage::attribute("Run", "title", QStringLiteral("Run...")));
	auto *layout = new QVBoxLayout(&dialog);
	auto *group = new QGroupBox(NppUiLanguage::dialog("Run", 1903, QStringLiteral("The Program to Run")), &dialog);
	group->setObjectName(QStringLiteral("runGroup"));
	group->setAlignment(Qt::AlignHCenter); // BS_CENTER of the original resource
	auto *row = new QHBoxLayout(group);
	auto *combo = new QComboBox(group);
	combo->setEditable(true);
	combo->setObjectName(QStringLiteral("runCombo"));
	combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	// CBS_SORT of the original combo: the history shows sorted, the exact
	// string is never duplicated and the failure path can remove it again.
	_runHistory.sort();
	combo->addItems(_runHistory);
	auto *browse = new QPushButton(QStringLiteral("..."), group);
	browse->setObjectName(QStringLiteral("runBrowse"));
	auto *variables = new QPushButton(QStringLiteral("+"), group);
	variables->setObjectName(QStringLiteral("runVariables"));
	row->addWidget(combo);
	row->addWidget(browse);
	row->addWidget(variables);
	layout->addWidget(group);
	auto *buttons = new QHBoxLayout;
	auto *runButton = new QPushButton(NppUiLanguage::dialog("Run", 1, QStringLiteral("&Run")), &dialog);
	auto *saveButton = new QPushButton(NppUiLanguage::dialog("Run", 1904, QStringLiteral("&Save...")), &dialog);
	auto *cancelButton = new QPushButton(NppUiLanguage::dialog("Run", 2, QStringLiteral("&Cancel")), &dialog);
	runButton->setObjectName(QStringLiteral("runRun"));
	saveButton->setObjectName(QStringLiteral("runSave"));
	cancelButton->setObjectName(QStringLiteral("runCancel"));
	runButton->setDefault(true);
	auto *activation = new RunComboActivation(combo, runButton);
	combo->installEventFilter(activation);
	if (auto *edit = combo->lineEdit())
		edit->installEventFilter(activation);
	buttons->addStretch(1);
	buttons->addWidget(runButton);
	buttons->addWidget(saveButton);
	buttons->addWidget(cancelButton);
	buttons->addStretch(1);
	layout->addLayout(buttons);

	// addTextToCombo of the original: exact strings only once, the new text
	// becomes the current command. The history itself persists for the whole
	// instance across dialog openings, like the original's single combo.
	const auto addToCombo = [this, combo](const QString &text) {
		if (!_runHistory.contains(text))
		{
			_runHistory.append(text);
			_runHistory.sort();
			combo->clear();
			combo->addItems(_runHistory);
		}
		combo->setCurrentText(text);
	};
	const auto removeFromCombo = [this, combo](const QString &text) {
		if (!_runHistory.removeAll(text))
			return;
		combo->clear();
		combo->addItems(_runHistory);
	};

	// Cancel is exactly the original's: nothing is executed, nothing is stored.
	connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
	connect(runButton, &QPushButton::clicked, &dialog, [this, &dialog, combo, addToCombo, removeFromCombo] {
		const QString cmdline = combo->currentText();
		if (cmdline.trimmed().isEmpty())
			return;
		if (runCommandLine(cmdline))
		{
			addToCombo(cmdline);
			dialog.accept();
		}
		else
		{
			// The original removes the failed command from the combo and the
			// dialog stays open for correction — the error box already spoke.
			removeFromCombo(cmdline);
		}
	});
	connect(saveButton, &QPushButton::clicked, &dialog, [this, &dialog, combo] {
		const QString cmdline = combo->currentText();
		if (cmdline.trimmed().isEmpty())
			return;
		// The original's UserCommand dialog: a name and an optional shortcut.
		QDialog saveDialog(&dialog);
		saveDialog.setObjectName(QStringLiteral("userCommandDialog"));
		saveDialog.setWindowTitle(NppUiLanguage::port("run.save-title"));
		auto *form = new QFormLayout(&saveDialog);
		auto *name = new QLineEdit(&saveDialog);
		name->setObjectName(QStringLiteral("runName"));
		auto *keys = new QKeySequenceEdit(&saveDialog);
		keys->setObjectName(QStringLiteral("runKeys"));
		keys->setMaximumSequenceLength(1);
		auto *runCapture = new KeySequenceCaptureFilter;
		keys->installEventFilter(runCapture);
		runCapture->setParent(keys);
		form->addRow(NppUiLanguage::port("run.save-name"), name);
		form->addRow(NppUiLanguage::port("run.save-keys"), keys);
		auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &saveDialog);
		form->addRow(box);
		connect(box, &QDialogButtonBox::rejected, &saveDialog, &QDialog::reject);
		wireShortcutSaveValidation(&saveDialog, name, keys, runCapture, box);
		if (saveDialog.exec() != QDialog::Accepted || name->text().trimmed().isEmpty())
			return;
		RunUserCommand command;
		command.name = name->text().trimmed();
		command.cmdline = cmdline;
		strokeOfSequenceEdit(keys, runCapture, command.ctrl, command.alt, command.shift, command.key);
		QString error;
		if (!saveUserCommands(command, &error))
		{
			QMessageBox::warning(this, NppUiLanguage::port("run.save-title"), error);
			return;
		}
		loadUserCommands();
		rebuildRunMenu();
		dialog.accept();
	});
	// IDC_BUTTON_FILE_BROWSER: pick the program with the desktop's own file
	// dialog (KDE shows the real KFileWidget). Cancelling the picker leaves
	// the typed command untouched; a picked path replaces the combo content,
	// quoted when it contains a space — exactly the upstream rule.
	connect(browse, &QPushButton::clicked, &dialog, [this, &dialog, combo, addToCombo] {
		const QString caption = NppUiLanguage::attribute("Run", "title", QStringLiteral("Run..."));
		const auto applyPicked = [addToCombo](QString fn) {
			if (fn.contains(u' '))
				fn = u'"' + fn + u'"';
			addToCombo(fn);
		};
		if (!runPickerNeedsProcess())
		{
			QFileDialog picker(&dialog, caption);
			picker.setFileMode(QFileDialog::ExistingFile);
			picker.setObjectName(QStringLiteral("runFilePicker"));
			if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty())
				return;
			applyPicked(picker.selectedFiles().constFirst());
			return;
		}
		// Native chooser in a child process: the editor never enters the
		// platform libraries' nested event loops, so even a fatal defect in
		// KIO cannot take the document down. The wait is asynchronous — the
		// Run dialog is disabled for the picker's lifetime, which is the
		// modality the user sees, and re-enabled no matter how the child
		// ends. Cancellation keeps the typed command untouched; a crash is
		// reported once, executes nothing and the user may simply retry.
		char selfPath[4096];
		const ssize_t selfLength = ::readlink("/proc/self/exe", selfPath, sizeof(selfPath) - 1);
		if (selfLength <= 0)
			return;
		selfPath[selfLength] = '\0';
		auto *child = new QProcess(&dialog);
		child->setObjectName(QStringLiteral("runFilePickerProcess"));
		child->setProgram(QFile::decodeName(selfPath));
		child->setArguments({QStringLiteral("--linux-run-picker"),
			QString::number(static_cast<qulonglong>(dialog.winId()), 16), caption});
		auto *failed = new bool(false);
		connect(child, &QProcess::errorOccurred, &dialog,
			[this, &dialog, child, failed, caption](QProcess::ProcessError error) {
				*failed = true;
				if (error != QProcess::FailedToStart)
					return; // crashes also emit finished(), reported there
				// FailedToStart never emits finished(): the chooser cannot
				// even begin, so the dialog must be restored right here.
				delete failed;
				child->deleteLater();
				dialog.setEnabled(true);
				QMessageBox::warning(&dialog, caption, NppUiLanguage::port("run.picker-failed"));
			});
		connect(child, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), &dialog,
			[this, &dialog, child, failed, applyPicked, caption](int code, QProcess::ExitStatus status) {
				const QByteArray out = child->readAllStandardOutput();
				const bool broken = *failed || status != QProcess::NormalExit || code != 0;
				delete failed;
				child->deleteLater();
				dialog.setEnabled(true);
				dialog.raise();
				dialog.activateWindow();
				if (broken)
				{
					QMessageBox::warning(&dialog, caption, NppUiLanguage::port("run.picker-failed"));
					return;
				}
				if (out.isEmpty())
					return; // ordinary cancel: the typed command is untouched
				applyPicked(QFile::decodeName(out));
			});
		dialog.setEnabled(false);
		child->start();
	});
	// IDC_BUTTON_VARIABLES: the upstream popup lists the 11 variables in the
	// resource order; choosing one appends $(NAME) at the END of the command
	// already typed — insertVariable of the original, not a cursor insert.
	connect(variables, &QPushButton::clicked, &dialog, [variables, combo] {
		static const char *entries[][2] = {
			{"FULL_CURRENT_PATH", "Full path to active file"},
			{"CURRENT_DIRECTORY", "Active file's directory"},
			{"FILE_NAME", "Active file's name"},
			{"NAME_PART", "File name without extension"},
			{"EXT_PART", "File extension (with .)"},
			{"CURRENT_WORD", "Selected word or word under caret"},
			{"NPP_DIRECTORY", "Editor executable directory"},
			{"NPP_FULL_FILE_PATH", "Full path of the editor executable"},
			{"CURRENT_LINE", "Line number of caret"},
			{"CURRENT_COLUMN", "Column number of caret"},
			{"CURRENT_LINESTR", "Current line text"},
		};
		QMenu popup(variables);
		popup.setObjectName(QStringLiteral("runVariablesMenu"));
		for (const auto &entry : entries)
		{
			const QString variable = QString::fromLatin1(entry[0]);
			popup.addAction(QString::fromLatin1(entry[0]) + u'\t' + QString::fromLatin1(entry[1]), variables,
				[combo, variable] { combo->setCurrentText(combo->currentText() + QStringLiteral("$(") + variable + u')'); });
		}
		popup.exec(variables->mapToGlobal(QPoint(variables->width(), 0)));
	});
	combo->lineEdit()->selectAll();
	dialog.exec();
}

void PreviewWindow::openContainingFolder(int command)
{
	const auto *page = currentDocument();
	if (!page || page->doc->source != Source::File)
		return;
	const QString path = page->doc->path;
	const QString directory = QFileInfo(path).absolutePath();
	const auto failed = [this, command, directory] {
		const auto reason = command == IDM_FILE_OPEN_FOLDER ? "file.folder-open-failed" : "file.terminal-open-failed";
		showFileError(NppUiLanguage::commandCaption(command), NppUiLanguage::port(reason), directory);
	};
	if (command == IDM_FILE_OPEN_FOLDER)
		NppDesktopFolders::revealFile(path, this, failed);
	else if (command == IDM_FILE_OPEN_POWERSHELL)
	{
		if (!NppDesktopFolders::openPowerShell(directory))
			failed();
	}
	else if (!NppDesktopFolders::openTerminal(directory))
		failed();
}

void PreviewWindow::trashDocument()
{
	QPointer<DocumentPage> page = currentDocument();
	if (!page || page->doc->source != Source::File)
		return;
	const QString path = page->doc->path;
	// Pin the selected entry while the dialog is open. An active log may receive more bytes.
	const int fd = ::open(QFile::encodeName(path).constData(), O_PATH | O_NOFOLLOW | O_CLOEXEC);
	const auto closeEntry = qScopeGuard([fd] { if (fd >= 0) ::close(fd); });
	struct stat approved{};
	if (fd < 0 || ::fstat(fd, &approved) != 0 || !isTrashableFile(path, approved))
	{
		refreshDiskActions();
		return;
	}
	QMessageBox question(QMessageBox::Question, NppUiLanguage::message("DoDeleteOrNot", "title"),
		NppUiLanguage::message("DoDeleteOrNot", "message").replace("$STR_REPLACE$", path), QMessageBox::Ok | QMessageBox::Cancel, this);
	if (!confirmFileChange(question, QMessageBox::Ok, QMessageBox::Cancel) || !page || !tabsFor(page) || page->doc->path != path)
		return;

	const auto failed = [&](const QString &reason) {
		showFileError(NppUiLanguage::message("DeleteFileFailed", "title"), NppUiLanguage::message("DeleteFileFailed", "message"),
			reason.isEmpty() ? path : path + '\n' + reason);
		refreshDiskActions();
	};
	const auto entry = NppFileStatus::inspectEntry(path);
	if (!isTrashableFile(path, entry.info) || entry.info.st_dev != approved.st_dev || entry.info.st_ino != approved.st_ino)
	{
		failed(NppUiLanguage::port("file.changed-on-disk"));
		return;
	}
	const auto gio = QStandardPaths::findExecutable("gio");
	if (gio.isEmpty())
	{
		failed(NppUiLanguage::port("file.trash-needs-gio"));
		return;
	}
	// GIO moves the directory entry and records its original name in the desktop trash.
	QProcess process;
	process.setStandardInputFile(QProcess::nullDevice());
	process.start(gio, {"trash", "--", path}, QIODevice::ReadOnly);
	if (!process.waitForFinished(-1) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
	{
		const auto diagnostic = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
		failed(diagnostic.isEmpty() ? process.errorString() : diagnostic);
		return;
	}
	if (auto *peer = peerIn(page, otherView(tabsFor(page))))
		removePage(peer, false);
	removePage(page, false);
	normalizeViews();
	activatePage(currentDocument());
	periodicSnapshot();
}


bool PreviewWindow::writeFile(DocumentPage *page, const QString &path, bool copy, bool saveAsFlow, bool *overwriteDeclined)
{
	if (page->doc->unavailable)
		return false;
	const bool samePath = page->doc->source == Source::File && fileKey(path) == fileKey(page->doc->path);
	if (auto *existing = findFile(path, copy ? nullptr : page))
	{
		showFileError(NppUiLanguage::message("FileLockedWarning", "title"), NppUiLanguage::message("FileAlreadyOpenedInNpp", "message"), path);
		activatePage(existing);
		return false;
	}
	// The invoking identity is pinned across every modal question of this
	// write (этап 141b): a closed tab, a replaced document or a target opened
	// meanwhile — noticed before the write exactly like the save-asis flow.
	QPointer<DocumentPage> invoking(page);
	const std::shared_ptr<DocumentState> invokingDoc = page->doc;

	auto approved = page->doc->diskStamp;
	// Backup on save of the original fileSave: an in-place overwrite of a named
	// file first copies the previous on-disk bytes. Save As of a different
	// path, Save a Copy and untitled documents leave the loop before the backup
	// stage, exactly like the original. A failed copy asks the localized
	// FileBackupFailed question; only an explicit Yes continues, and the loop
	// then re-inspects the source so a change made while the user was reading
	// goes through the standard overwrite confirmation — No, Escape or closing
	// the dialog aborts the save with the original file, the dirty tab, undo
	// history and the session snapshot untouched.
	bool backupDeclined = false;
	for (;;)
	{
		auto disk = NppFileStatus::inspect(path);
		if (disk.state == NppFileStatus::State::Inaccessible)
		{
			showFileError(NppUiLanguage::message("FileLockedWarning", "title"), QString::fromLocal8Bit(std::strerror(disk.error)), path);
			return false;
		}
		if (samePath)
			setDiskReadOnly(page, disk.readOnly);
		if (disk.readOnly || (samePath && page->doc->userReadOnly))
		{
			showFileError(NppUiLanguage::message("ReadOnlyFileCannotBeSaved", "title"),
				NppUiLanguage::message("ReadOnlyFileCannotBeSaved", "message").replace("$STR_REPLACE$", path), {});
			return false;
		}
		if (copy || !samePath)
		{
			// One overwrite control strictly of the final path (этап 141a):
			// the revision machinery of project-panel.h pins the target
			// BEFORE the single prompt, and the pinned revision is verified
			// again after the answer — a substitution, deletion or change
			// during the question refuses the write without touching the
			// bytes on disk, the tabs or the invoking document. The atomic
			// re-check inside commit_bytes keeps guarding the target against
			// the remaining post-prompt window, and a target appearing out of
			// nowhere after a "missing" pin never gets overwritten silently.
			approved = NppFileStatus::revision(path, disk);
			if (disk.state == NppFileStatus::State::Present)
			{
				if (!confirmOverwrite(path))
				{
					if (overwriteDeclined)
						*overwriteDeclined = true;
					return false;
				}
				auto answered = NppFileStatus::inspect(path);
				auto pinned = approved;
				if (!NppFileStatus::matchesRevision(path, answered, pinned))
				{
					showFileError(NppUiLanguage::message("FileLockedWarning", "title"),
						NppUiLanguage::port("file.changed-during-save"), path);
					return false;
				}
			}
			break;
		}
		if (saveAsFlow)
		{
			// Explicit Save As onto the document's own file (этап 141b): the
			// file dialog confirmation is suppressed, so exactly one overwrite
			// question is owed here — the common dialog of the original asked
			// it inside the picker. The revision is pinned BEFORE the prompt
			// and re-verified after the answer; a change, deletion or
			// substitution during the question refuses the write without data
			// loss. When the file already changed externally the single
			// question IS the changed-on-disk warning — never hidden, and
			// never two questions about the same overwrite. A confirmed
			// overwrite keeps the regular backup-on-save of an in-place save;
			// declining returns to the picker like the Windows common dialog.
			approved = NppFileStatus::revision(path, disk);
			if (disk.state == NppFileStatus::State::Present)
			{
				bool confirmed = false;
				if (!NppFileStatus::matchesRevision(path, disk, page->doc->diskStamp))
				{
					QMessageBox dialog(QMessageBox::Warning, NppUiLanguage::port("file.changed-on-disk"),
						NppUiLanguage::port("file.confirm-overwrite"),
						QMessageBox::Yes | QMessageBox::No, this);
					dialog.setInformativeText(path);
					confirmed = confirmFileChange(dialog);
				}
				else
					confirmed = confirmOverwrite(path);
				if (!confirmed)
				{
					if (overwriteDeclined)
						*overwriteDeclined = true;
					return false;
				}
				if (!invoking || invoking->doc != invokingDoc || !tabsFor(page))
					return false;
				auto answered = NppFileStatus::inspect(path);
				auto pinned = approved;
				if (!NppFileStatus::matchesRevision(path, answered, pinned))
				{
					showFileError(NppUiLanguage::message("FileLockedWarning", "title"),
						NppUiLanguage::port("file.changed-during-save"), path);
					return false;
				}
				// The backup of an in-place overwrite, exactly the regular save.
				if (!backupDeclined && !page->doc->largeFile)
				{
					QString backupTarget, backupError;
					if (!NppBackupOnSave::perform(path, _preferences, &backupTarget, &backupError))
					{
						QMessageBox ask(QMessageBox::Warning, NppUiLanguage::message("FileBackupFailed", "title", QStringLiteral("File Backup Failed")),
							NppUiLanguage::message("FileBackupFailed", "message",
								QStringLiteral("The previous version of the file could not be saved into the backup directory at \"$STR_REPLACE$\".\n\nDo you want to save the current file anyway?"))
								.replace("$STR_REPLACE$", backupTarget),
							QMessageBox::Yes | QMessageBox::No, this);
						ask.setEscapeButton(QMessageBox::No);
						ask.setDefaultButton(QMessageBox::No);
						if (ask.exec() != QMessageBox::Yes)
							return false;
					}
				}
			}
			break;
		}
		if (!NppFileStatus::matchesRevision(path, disk, approved))
		{
			approved = NppFileStatus::revision(path, disk);
			QMessageBox dialog(QMessageBox::Warning, NppUiLanguage::port("file.changed-on-disk"),
				NppUiLanguage::port("file.confirm-overwrite"),
				QMessageBox::Yes | QMessageBox::No, this);
			dialog.setInformativeText(path);
			if (!confirmFileChange(dialog))
				return false;
			continue;
		}
		// fileSave of the original skips the backup copy for large files.
		if (!backupDeclined && !page->doc->largeFile)
		{
			QString backupTarget, backupError;
			if (NppBackupOnSave::perform(path, _preferences, &backupTarget, &backupError))
				break;
			QMessageBox ask(QMessageBox::Warning, NppUiLanguage::message("FileBackupFailed", "title", QStringLiteral("File Backup Failed")),
				NppUiLanguage::message("FileBackupFailed", "message",
					QStringLiteral("The previous version of the file could not be saved into the backup directory at \"$STR_REPLACE$\".\n\nDo you want to save the current file anyway?"))
					.replace("$STR_REPLACE$", backupTarget),
				QMessageBox::Yes | QMessageBox::No, this);
			ask.setEscapeButton(QMessageBox::No);
			ask.setDefaultButton(QMessageBox::No);
			if (ask.exec() != QMessageBox::Yes)
				return false;
			backupDeclined = true;
			continue;
		}
		break;
	}

	// Pre-write revalidation after every modal question above (этап 141b):
	// the invoking page must still be alive, tabbed and the same document,
	// and the target must not have been opened meanwhile — the same guards
	// the save-asis consent applies.
	if (!invoking || invoking->doc != invokingDoc || !tabsFor(page))
		return false;
	if (auto *existing = findFile(path, copy ? nullptr : page))
	{
		showFileError(NppUiLanguage::message("FileLockedWarning", "title"), NppUiLanguage::message("FileAlreadyOpenedInNpp", "message"), path);
		activatePage(existing);
		return false;
	}
	SaveDestination destination(path, approved);
	const char *error = _save(page, &destination, &page->doc->info, !copy, false);
	if (error && qstrcmp(error, "io.buffer-utf8") == 0 && saveAsFlow && !copy)
	{
		// User-refined first-release policy: a Save As (including Ctrl+S of an
		// untitled document, which opens the Save As dialog) is no dead end for
		// invalid UTF-8 bytes — after an explicit warning the current buffer may
		// be written exactly as it is. Only this flow asks; the regular save of
		// a named file, Save a Copy, every batch write and the automatic backup
		// keep the plain refusal, and nothing is written before the consent
		// (the validation fails before the destination file is even opened).
		// The proof hash of the exact buffer is taken now: a modification, a
		// closed tab or a newly opened collision during the question aborts the
		// write, and the atomic revision check inside commit_bytes still guards
		// the target itself.
		const auto length = page->send(SCI_GETLENGTH);
		const auto *bytes = reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER));
		unsigned char proof[32]{};
		if (bytes)
			hash_file_bytes(nullptr, 0, bytes, static_cast<size_t>(length), proof);
		QPointer<DocumentPage> guard(page);
		QMessageBox ask(QMessageBox::Warning, NppUiLanguage::port("save-asis.title"),
			NppUiLanguage::port("save-asis.message"), QMessageBox::NoButton, this);
		ask.setTextFormat(Qt::PlainText);
		ask.setInformativeText(path);
		auto *write = ask.addButton(NppUiLanguage::port("save-asis.write"), QMessageBox::AcceptRole);
		auto *cancel = ask.addButton(NppUiLanguage::port("save-asis.cancel"), QMessageBox::RejectRole);
		// The acceptance of .432 proved the hazard: Enter without any mouse
		// movement or manual focusing sometimes wrote the file. Under the KDE
		// platform theme a QMessageBox inside the unwinding file dialog is
		// shown twice — once as the widget instance and once as the theme's
		// parentless native helper, and the helper arms the write button as
		// focused default regardless of the default recorded here. Forcing the
		// widget implementation for this question (the file dialog itself
		// stays native) leaves a single dialog where the cancel default, the
		// escape button and the deliberate Tab navigation behave the same on
		// every platform theme — the same treatment confirmFileChange already
		// needed for KDE's native helper.
		ask.setDefaultButton(cancel);
		ask.setEscapeButton(cancel);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
		ask.setOption(QMessageBox::Option::DontUseNativeDialog);
		ask.exec();
#else
		// Older Qt selects the widget implementation at show time. Restore the
		// application setting before entering the event loop so other dialogs
		// keep their native behavior.
		QEventLoop loop;
		QObject::connect(&ask, &QDialog::finished, &loop, &QEventLoop::quit);
		const bool originalDialogs = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
		ask.setModal(true);
		ask.show();
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, originalDialogs);
		if (ask.isVisible())
			loop.exec(QEventLoop::DialogExec);
#endif
		if (ask.clickedButton() != write)
			return false;
		if (!guard || !tabsFor(page))
			return false;
		const auto afterLength = page->send(SCI_GETLENGTH);
		const auto *afterBytes = reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER));
		unsigned char after[32]{};
		if (afterBytes)
			hash_file_bytes(nullptr, 0, afterBytes, static_cast<size_t>(afterLength), after);
		if (afterLength != length || std::memcmp(after, proof, sizeof proof) != 0)
		{
			showFileError(NppUiLanguage::message("FileLockedWarning", "title"), NppUiLanguage::port("save-asis.changed"), path);
			return false;
		}
		if (auto *existing = findFile(path, page))
		{
			showFileError(NppUiLanguage::message("FileLockedWarning", "title"), NppUiLanguage::message("FileAlreadyOpenedInNpp", "message"), path);
			activatePage(existing);
			return false;
		}
		error = _save(page, &destination, &page->doc->info, !copy, true);
	}
	if (error)
	{
		QString reason = NppUiLanguage::port(error);
		if (destination.targetChanged)
			reason = NppUiLanguage::port("file.changed-during-save");
		else if (destination.systemError)
			reason = QString::fromLocal8Bit(std::strerror(destination.systemError));
		else if (destination.file.error() != QFileDevice::NoError)
			reason = destination.file.errorString();
		showFileError(NppUiLanguage::message("FileLockedWarning", "title"), reason, path);
		return false;
	}

	if (copy)
	{
		statusBar()->showMessage(NppUiLanguage::port("file.copy-saved"));
		return true;
	}
	page->doc->savedEncoding = page->doc->info.encoding;
	const bool detectLanguage = !page->doc->manualLanguage && (page->doc->source != Source::File || page->doc->path != path);
	if (page->doc->source != Source::File || page->doc->path != path)
	{
		_recentFiles->closed(page->doc->path);
		_recentFiles->opened(path);
	}
	page->doc->source = Source::File;
	if (page->doc->monitoring && page->doc->path != path)
		page->doc->monitoring->setPath(path);
	page->doc->path = path;
	page->doc->rememberDecoder(-1);
	page->doc->recordDiskRevision(destination.written);
	setDiskReadOnly(page, NppFileStatus::inspect(path).readOnly);
	_retirePrevious = true;
	const bool styled = !detectLanguage || setDocumentLanguage(page, page->detectLanguage(path));
	updateCaption(page, false);
	if (currentDocument() && page->doc == currentDocument()->doc)
		updateActiveInfo(currentDocument());
	periodicSnapshot();
	statusBar()->showMessage(styled ? NppUiLanguage::port("file.saved") : NppUiLanguage::port("file.saved-language-error"));
	return true;
}

bool PreviewWindow::mayClose(DocumentPage *page, CloseChoice *remaining)
{
	if (!page->isDirty() || (remaining && *remaining == CloseChoice::Discard))
		return true;
	if (remaining && *remaining == CloseChoice::Save)
		return saveDocument(page);

	activatePage(page);
	const auto caption = [](int id) { return NppUiLanguage::dialog("DoSaveOrNot", id); };
	QMessageBox dialog(QMessageBox::Question, NppUiLanguage::attribute("DoSaveOrNot", "title"),
		caption(1761).replace("$STR_REPLACE$", page->name()), QMessageBox::NoButton, this);
	dialog.setTextFormat(Qt::PlainText);
	dialog.setInformativeText(page->doc->path);
	auto *save = dialog.addButton(caption(6), QMessageBox::AcceptRole);
	auto *discard = dialog.addButton(caption(7), QMessageBox::DestructiveRole);
	auto *saveAll = remaining ? dialog.addButton(caption(4), QMessageBox::YesRole) : nullptr;
	auto *discardAll = remaining ? dialog.addButton(caption(5), QMessageBox::NoRole) : nullptr;
	auto *keep = dialog.addButton(caption(2), QMessageBox::RejectRole);
	dialog.setDefaultButton(keep);
	dialog.setEscapeButton(keep);
	dialog.exec();
	if (saveAll && dialog.clickedButton() == saveAll)
	{
		*remaining = CloseChoice::Save;
		return saveDocument(page);
	}
	if (discardAll && dialog.clickedButton() == discardAll)
	{
		*remaining = CloseChoice::Discard;
		return true;
	}
	if (dialog.clickedButton() == save)
		return saveDocument(page);
	return dialog.clickedButton() == discard;
}

void PreviewWindow::removePage(DocumentPage *page, bool rememberFile)
{
	if (page->doc->monitoring)
		setMonitoring(page, false);
	auto *view = tabsFor(page);
	if (auto *peer = peerIn(page, otherView(view)))
		_results->rebindDocument(page, peer);
	else
	{
		// The closing view was the last one holding the document: its remembered
		// byte spellings must not outlive it in the process-global registry.
		_forget(page->send(SCI_GETDOCPOINTER, 0, 0));
		if (!page->isUnchangedEmptyDraft())
			_retirePrevious = true;
		if (rememberFile)
			_recentFiles->closed(page->doc->path);
	}
	endDocumentPeek();
	view->removeDocument(page);
	queueDocumentListRefresh();
	updateSaveActions();
	page->deleteLater();
	queueSnapshot();
}

bool PreviewWindow::closeTab(int index)
{
	auto *page = documentAt(index);
	if (!page)
		return false;
	// Closing the last empty draft dismisses the Windows dialog but leaves the editor's blank page.
	if (allPages().size() == 1 && page->isReplaceableDraft())
		return true;
	if (!peerIn(page, otherView(_tabs)) && !mayClose(page))
		return false;
	removePage(page);
	normalizeViews();
	activatePage(currentDocument());
	periodicSnapshot();
	return true;
}

void PreviewWindow::closeGroup(int command)
{
	const int active = _tabs->currentIndex();
	const auto pages = allPages();
	QList<DocumentPage *> targets;
	for (auto *page : pages)
	{
		auto *view = tabsFor(page);
		const int index = view->indexOf(page);
		if ((command == IDM_FILE_CLOSEALL_BUT_CURRENT && page == currentDocument())
			|| (command == IDM_FILE_CLOSEALL_BUT_PINNED && view->isPinned(page))
			|| (command == IDM_FILE_CLOSEALL_TOLEFT && (view != _tabs || index >= active))
			|| (command == IDM_FILE_CLOSEALL_TORIGHT && (view != _tabs || index <= active))
			|| (command == IDM_FILE_CLOSEALL_UNCHANGED && (view != _tabs || page->isDirty())))
			continue;
		targets.append(page);
	}
	if (targets.size() == 1 && pages.size() == 1 && targets.first()->isReplaceableDraft())
		return;
	if (command == IDM_FILE_CLOSEALL_TOLEFT || command == IDM_FILE_CLOSEALL_TORIGHT || command == IDM_FILE_CLOSEALL_UNCHANGED
		|| command == IDM_FILE_CLOSEALL_BUT_PINNED)
		std::reverse(targets.begin(), targets.end());
	closePages(targets, command == IDM_FILE_CLOSEALL);
}

void PreviewWindow::closePages(const QList<DocumentPage *> &targets, bool allOrCancel)
{
	QSet<DocumentState *> dirty;
	for (auto *page : targets)
	{
		auto *peer = peerIn(page, otherView(tabsFor(page)));
		if (page->isDirty() && (!peer || targets.contains(peer)))
			dirty.insert(page->doc.get());
	}
	CloseChoice remaining = CloseChoice::Ask;
	QList<DocumentPage *> ready;
	for (auto *page : targets)
	{
		auto *peer = peerIn(page, otherView(tabsFor(page)));
		if ((!peer || ready.contains(peer)) && !mayClose(page, dirty.size() > 1 ? &remaining : nullptr))
		{
			if (allOrCancel)
				return;
			break;
		}
		ready.append(page);
	}
	if (allOrCancel)
		std::reverse(ready.begin(), ready.end());
	for (auto *page : ready)
		removePage(page);
	normalizeViews();
	activatePage(currentDocument());
	periodicSnapshot();
}

void PreviewWindow::changeEvent(QEvent *event)
{
	QMainWindow::changeEvent(event);
	// WM_SYSCOMMAND/SC_MINIMIZE of the original, one event later: the state
	// transition must settle before hiding, so the interception re-checks
	// the minimized state inside the deferred call. A tray that cannot take
	// the window leaves it plainly minimized — never invisible.
	if (event->type() == QEvent::WindowStateChange && isMinimized() && !_hiddenToTray
		&& NppSystemTray::minimizeToTray(NppSystemTray::mode(_preferences)))
		QTimer::singleShot(0, this, [this] {
			if (isMinimized() && !_hiddenToTray && NppSystemTray::minimizeToTray(NppSystemTray::mode(_preferences)))
				hideToTray();
		});
	if (event->type() == QEvent::PaletteChange)
		queueDarkModeReapply();
	if (event->type() == QEvent::PaletteChange)
		QTimer::singleShot(0, this, [this] {
			for (auto *editor : allPages())
			{
				NppMark::configure(*editor);
				NppMarkStyles::configure(*editor);
				NppSmartHighlight::configure(*editor);
			}
			NppMarkStyles::menuColours(_menus, palette());
			for (auto *page : uniqueDocuments())
				updateCaption(page, page->isDirty());
		});
}

// writeSession back to the loaded session file of the original: the
// multiInstOnSession choice carries "save session automatically on exit" —
// a session file loaded into an otherwise empty instance is updated with the
// final state of the tabs it started, silently like the original.
void PreviewWindow::trackLoadedSession(const QString &path, const QByteArray &contentHash)
{
	// The identity of the writeback target is the CONTENT that was actually
	// parsed — captured at read time, before any dialog of the load itself
	// could give the world a chance to replace the file. Only those exact
	// bytes may later be replaced; anything else on disk belongs to someone
	// else.
	if (contentHash.isEmpty())
		return;
	_loadedSessionFile = path;
	_loadedSessionHash = contentHash;
}

// writeSession back to the loaded session file of the original — with the
// safeguards the silent original leaves to chance: only a file whose current
// bytes are still exactly the ones successfully and completely read may be
// replaced. An externally modified, replaced or timestamp-restored file is
// left untouched (the editor still exits normally — overwriting someone
// else's data is the worse side), a vanished file is skipped like the
// original's doesFileExist check, and a genuine write failure is never
// silent: it aborts the close exactly like the session-snapshot failure of
// this port, so nothing is lost inaudibly.
bool PreviewWindow::writeLoadedSessionBack()
{
	if (_loadedSessionFile.isEmpty())
		return true;
	if (!QFile::exists(_loadedSessionFile))
		return true;
	NppSession::Document session;
	collectSessionFile(session, true);
	// The identity check belongs as close to the commit as physically
	// possible: collecting the session above takes time, and a replacement
	// landing in that window must still win the file.
	QFile file(_loadedSessionFile);
	if (!file.open(QIODevice::ReadOnly)
		|| QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256) != _loadedSessionHash)
		return true;
	file.close();
	if (const auto error = NppSession::write(_loadedSessionFile, session); !error.isEmpty())
	{
		showFileError(NppUiLanguage::commandCaption(IDM_FILE_SAVESESSION), error, _loadedSessionFile);
		return false;
	}
	return true;
}

void PreviewWindow::closeEvent(QCloseEvent *event)
{
	// WM_SYSCOMMAND/SC_CLOSE of NppBigSwitch.cpp:3167: only the windowing
	// system's own close request — the title bar button, Alt+F4 — is
	// intercepted in the close modes, exactly like the original. The File >
	// Exit command reaches this handler through a programmatic close() and
	// keeps meaning a real exit. When the tray cannot take the window the
	// close falls through to the ordinary path below instead of abandoning
	// the editor stateless: a system close then really closes, guarded by
	// the same dirty-document prompts as an explicit exit.
	if (event->spontaneous() && !_hiddenToTray
		&& NppSystemTray::closeToTray(NppSystemTray::mode(_preferences)) && hideToTray())
	{
		event->ignore();
		return;
	}
	// UDL controls edit a modeless scratch copy only until its upstream-style
	// commit points. Closing the whole editor is such a point too: a successful
	// atomic write persists before exit, while choosing Keep editing after a
	// freshness/write refusal cancels the close instead of silently losing text.
	if (_userDefineEditor && _userDefineEditor->dirty() && !_userDefineEditor->commit())
	{
		event->ignore();
		return;
	}
	const bool ownsSession = _session && _session->writable() && !_restoreIncomplete;
	// _isCmdlineNosessionActivated of the original: a forwarded -nosession
	// stops the exit-time session save. Unlike a plain disabled session it
	// must never CLEAR the store either — this instance restored and owns it,
	// and wiping it would destroy the crash recovery of the user's edits.
	const bool remember = ownsSession && _preferences.value(rememberSession, true).toBool() && !_forwardedNoSession;
	QString error;
	if (remember && _preferences.value(periodicBackup, true).toBool())
	{
		// The periodic snapshot deliberately carries no contents of a large
		// file — exactly like FileManager::backupCurrentBuffer of the original
		// — so a dirty large document is NOT protected by it and the editor
		// must not treat it as such: closing asks the regular save/discard/
		// cancel question for every one of them before leaving. Small dirty
		// documents stay protected by the snapshot and are never asked about.
		// The prompt loop must be fully transactional: nothing about the
		// documents or the session may change until every answer is in. A
		// discard is only remembered in a local set — a later cancel, a save
		// error, the project panel or a failed snapshot aborts the close with
		// every dirty flag intact, so a repeated exit asks again.
		QSet<DocumentState *> discarded;
		{
			const auto documents = uniqueDocuments(_views[0]);
			int unprotected = 0;
			for (auto *page : documents)
				unprotected += page->isDirty() && page->doc->largeFile;
			if (unprotected)
			{
				CloseChoice unprotectedChoice = CloseChoice::Ask;
				bool resolved = true;
				for (auto *page : documents)
				{
					if (!page->isDirty() || !page->doc->largeFile)
						continue;
					if (!mayClose(page, unprotected > 1 ? &unprotectedChoice : nullptr))
					{
						resolved = false;
						break;
					}
					// Saved documents are clean now; a still dirty document
					// after a positive answer can only be a discard.
					if (page->isDirty())
						discarded.insert(page->doc.get());
				}
				if (!resolved)
				{
					event->ignore();
					return;
				}
			}
		}
		// Panels before the snapshot: the discard-aware snapshot is the point
		// of no return of this exit attempt, so every cancellable check must
		// pass before it is written.
		if (!checkProjectPanels())
		{
			event->ignore();
			return;
		}
		if (snapshot(true, error, &discarded))
		{
			if (!writeLoadedSessionBack())
			{
				event->ignore();
				return;
			}
			_backupTimer.stop();
			saveDockLayout();
			saveProjectPanelSettings();
			event->accept();
			return;
		}
		showFileError(NppUiLanguage::port("session.snapshot-title"), error,
			NppUiLanguage::port("session.save-tabs-or-return"));
	}
	// Keep every page alive until all decisions are made.
	CloseChoice remaining = CloseChoice::Ask;
	int dirty = 0;
	const auto documents = uniqueDocuments(_views[0]);
	for (auto *page : documents)
		dirty += page->isDirty();
	const bool allowAll = dirty > 1;
	for (auto *page : documents)
	{
		if (!mayClose(page, allowAll ? &remaining : nullptr))
		{
			event->ignore();
			return;
		}
	}
	if (!checkProjectPanels())
	{
		event->ignore();
		return;
	}
	if (remember)
	{
		_retirePrevious = true;
		if (!snapshot(false, error))
			showFileError(NppUiLanguage::port("session.tab-list-error"), error, {});
	}
	else
	{
		if (ownsSession && !_forwardedNoSession && !_session->clear(error))
			showFileError(NppUiLanguage::port("session.clear-error"), error, {});
		for (auto it = documents.crbegin(); it != documents.crend(); ++it)
			_recentFiles->closed((*it)->doc->path);
	}
	if (!writeLoadedSessionBack())
	{
		event->ignore();
		return;
	}
	_backupTimer.stop();
	// The docking layout is window chrome, not session data: upstream keeps it
	// in config.xml independently of sessions, so even a -nosession or a
	// non-owning instance still remembers which panels were on screen.
	saveDockLayout();
	saveProjectPanelSettings();
	event->accept();
}


// trayIconControler of the original: the icon carries the embedded approved
// application artwork exactly like the taskbar does, the tooltip is the
// window caption, and the popup is IDR_SYSTRAYPOPUP_MENU of Notepad_plus.rc
// — Activate / New / New and Paste / Open... / Find in Files... / Close Tray
// Icon, localized by the Menu/TrayIcon items of nativeLang exactly like
// changeLangTrayIconContexMenu. The object is lazy and persistent; only its
// visibility is the state, matching doTrayIcon(ADD/REMOVE) of the original.
void PreviewWindow::ensureTrayIcon()
{
	if (_trayIcon)
		return;
	_trayIcon = new QSystemTrayIcon(windowIcon(), this);
	_trayIcon->setObjectName(QStringLiteral("systemTrayIcon"));
	// The menu object is persistent across the add/remove cycles of the
	// icon: recreating it per hiding leaked one menu with its six actions
	// per cycle, and destroying it underneath the DBusMenu delivery stack
	// would be the same use-after-free as the icon itself. One object,
	// repopulated in place — exactly how the original keeps its template.
	if (!_trayMenu)
	{
		_trayMenu = new QMenu(this);
		_trayMenu->setObjectName(QStringLiteral("systemTrayMenu"));
	}
	populateTrayMenu();
	_trayIcon->setContextMenu(_trayMenu);
	connect(_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
		// NPPM_INTERNAL_MINIMIZED_TRAY of the original: the left button is
		// the plain restoration, the middle button New and Paste. The
		// context menu is delivered by Qt itself.
		// The signal is emitted from inside the D-Bus dispatch of the
		// StatusNotifierItem backend. The restoration itself may therefore
		// run right here: its icon teardown is posted out of the emission
		// rather than executed synchronously, so the backend never dies
		// underneath its own delivery — the deferred doTrayIcon(REMOVE)
		// arrangement is what makes the direct reactions below safe.
		if (reason == QSystemTrayIcon::Trigger)
		{
			restoreFromTray();
		}
		else if (reason == QSystemTrayIcon::MiddleClick)
		{
			restoreFromTray();
			trayNewAndPaste();
		}
	});
}

void PreviewWindow::populateTrayMenu()
{
	if (!_trayMenu)
		return;
	// Repopulation must not accumulate the previous generation of actions:
	// QMenu::clear() itself deletes the actions the menu owns, so the set
	// stays bounded across the add/remove cycles of the icon.
	_trayMenu->clear();
	// The rc literals are the permanent fallback, exactly like the untranslated
	// menu template of the original before changeLangTrayIconContexMenu.
	const auto caption = [](int id, const char *fallback) {
		return NppUiLanguage::catalog().lookup(QStringLiteral("menu/TrayIcon/") + QString::number(id), QString::fromLatin1(fallback));
	};
	auto *activate = _trayMenu->addAction(caption(43101, "Activate"), this, [this] { restoreFromTray(); });
	activate->setObjectName(QStringLiteral("trayActivate"));
	_trayMenu->addSeparator();
	auto *newDoc = _trayMenu->addAction(caption(43102, "New"), this, [this] {
		restoreFromTray();
		addDocument(Source::Untitled);
	});
	newDoc->setObjectName(QStringLiteral("trayNew"));
	auto *newPaste = _trayMenu->addAction(caption(43103, "New and Paste"), this, [this] {
		restoreFromTray();
		trayNewAndPaste();
	});
	newPaste->setObjectName(QStringLiteral("trayNewPaste"));
	auto *open = _trayMenu->addAction(caption(43104, "Open..."), this, [this] {
		restoreFromTray();
		openFiles();
	});
	open->setObjectName(QStringLiteral("trayOpen"));
	auto *findFiles = _trayMenu->addAction(caption(43013, "Find in Files..."), this, [this] {
		restoreFromTray();
		showFindFiles();
	});
	findFiles->setObjectName(QStringLiteral("trayFindFiles"));
	_trayMenu->addSeparator();
	// IDM_SYSTRAYPOPUP_CLOSE of the original: the icon is removed and the
	// still hidden window receives the real close — the one path where Exit
	// and the system close mean the same thing. The port restores first, so
	// every dirty-document prompt of the close has its proper parent and a
	// cancel leaves the editor visible rather than hidden; the close itself
	// is programmatic here exactly like the menu route of the original, so
	// it can never re-enter the tray.
	auto *closeTray = _trayMenu->addAction(caption(43105, "Close Tray Icon"), this, [this] {
		restoreFromTray();
		close();
	});
	closeTray->setObjectName(QStringLiteral("trayClose"));
}

bool PreviewWindow::hideToTray()
{
	if (_hiddenToTray)
		return true;
	if (!QSystemTrayIcon::isSystemTrayAvailable())
		return false;
	ensureTrayIcon();
	// ShowWindow(SW_HIDE) of the original with its exact companions: the
	// floating containers hide, the modeless dialogs minimize with the window
	// and the window itself vanishes. Modal dialogs — warnings and prompts —
	// are never touched: they keep demanding their answer on screen, and
	// their window modality keeps the hidden parent unusable regardless.
	_trayRestoreMaximized = (windowState() & Qt::WindowMaximized) != 0;
	_trayHiddenWidgets.clear();
	for (auto *widget : QApplication::topLevelWidgets())
	{
		if (widget == this || !widget->isVisible() || widget->isModal())
			continue;
		bool owned = false;
		for (auto *walker = widget; walker; walker = walker->parentWidget())
			if (walker == this)
			{
				owned = true;
				break;
			}
		if (!owned)
			continue;
		_trayHiddenWidgets.append(widget);
		widget->hide();
	}
	// trayIconControler of the original is created with an empty tip — no
	// tooltip text is set here either; what a host shows for the item is its
	// own business, exactly like the notification area of the original.
	_trayIcon->show();
	// The watcher service vanishing underneath a hidden window is the one
	// way an editor could become unreachable — no taskbar entry, no icon.
	// Registration and loss are both detected: a service disappearance
	// restores the window immediately, and a bounded verification after the
	// asynchronous D-Bus registration restores it when the icon never became
	// visible, so the invisible-window state cannot outlive its own cause.
	if (!_trayWatcher)
	{
		_trayWatcher = new QDBusServiceWatcher(QStringLiteral("org.kde.StatusNotifierWatcher"),
			QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForUnregistration, this);
		connect(_trayWatcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
			if (_hiddenToTray)
				restoreFromTray();
		});
	}
	hide();
	_hiddenToTray = true;
	// QSystemTrayIcon::isVisible means only that this application asked for a
	// visible icon — never that a host accepted and displays it: a watcher
	// answering the registration with an error, a watcher without any host
	// and a silently dropped item all leave the window unreachable while the
	// flag stays true. The registration is therefore verified against the
	// watcher itself, asynchronously and bounded, and the verification keeps
	// polling for as long as the window stays hidden: the loss of the host
	// or of our own item underneath a hidden window restores it instead of
	// abandoning unsaved work in an invisible editor.
	_traySniConfirmed = false;
	_trayOurServices.clear();
	_trayLegacyOwner = 0;
	++_trayGeneration;
	const int generation = _trayGeneration;
	QTimer::singleShot(800, this, [this, generation] { pollTrayRegistration(generation, 0); });
	return true;
}

// org.kde.StatusNotifierWatcher verification of the hidden state. Nothing
// here ever blocks the GUI thread: every round trip is an asynchronous
// D-Bus call with its own timeout, and a watcher that accepts the name but
// never answers is indistinguishable from a broken one — the bounded miss
// count restores the window either way. XEmbed without any SNI watcher is
// the one display path Qt can use that leaves no registry footprint: when
// the watcher service simply does not exist the poll falls back to watching
// the X11 selection owner of the legacy tray — never trusting it blindly,
// since a dead or replaced host takes the icon with it.
void PreviewWindow::pollTrayRegistration(int generation, int misses)
{
	if (!_hiddenToTray || generation != _trayGeneration)
		return;
	auto bus = QDBusConnection::sessionBus();
	if (!bus.isConnected())
	{
		// The bus underneath a hidden window is gone — no activation can
		// ever arrive again, so the window must not stay invisible.
		restoreFromTray();
		return;
	}
	auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.StatusNotifierWatcher"),
		QStringLiteral("/StatusNotifierWatcher"), QStringLiteral("org.freedesktop.DBus.Properties"),
		QStringLiteral("GetAll"));
	message << QStringLiteral("org.kde.StatusNotifierWatcher");
	auto *pending = new QDBusPendingCallWatcher(bus.asyncCall(message, 1200), this);
	connect(pending, &QDBusPendingCallWatcher::finished, this, [this, generation, misses, bus](QDBusPendingCallWatcher *call) {
		call->deleteLater();
		if (!_hiddenToTray || generation != _trayGeneration)
			return;
		const QDBusMessage reply = call->reply();
		auto restore = [this] { restoreFromTray(); };
		if (reply.type() == QDBusMessage::ErrorMessage)
		{
			const QString error = reply.errorName();
			if (error.contains(QLatin1String("ServiceUnknown")) || error.contains(QLatin1String("UnknownService")))
			{
				// ServiceUnknown alone proves nothing about the display path:
				// the daemon raises it when no watcher service exists at all,
				// but a nonconformant watcher answers its own properties with
				// the very same error while holding the name — and its items
				// then mean nothing. The legacy XEmbed path is trusted only
				// when positively confirmed; every doubt returns the editor.
				auto ownerCall = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
					QStringLiteral("/org/freedesktop/DBus"), QStringLiteral("org.freedesktop.DBus"),
					QStringLiteral("NameHasOwner"));
				ownerCall << QStringLiteral("org.kde.StatusNotifierWatcher");
				auto *ownerPending = new QDBusPendingCallWatcher(bus.asyncCall(ownerCall, 1200), this);
				connect(ownerPending, &QDBusPendingCallWatcher::finished, this, [this, generation, restore](QDBusPendingCallWatcher *ownerReply) {
					ownerReply->deleteLater();
					if (!_hiddenToTray || generation != _trayGeneration)
						return;
					const QDBusMessage answer = ownerReply->reply();
					bool watcherPresent = true; // doubts never strand the window
					if (answer.type() == QDBusMessage::ReplyMessage && !answer.arguments().isEmpty())
						watcherPresent = answer.arguments().first().toBool();
					if (watcherPresent)
					{
						// A present watcher that answers ServiceUnknown to the
						// properties of its own interface is broken — nothing
						// about the registration can be trusted.
						restore();
						return;
					}
					// No watcher service anywhere: the only display path left
					// is the legacy XEmbed tray, and it is trusted solely on
					// positive evidence — the selection owner of the X11
					// screen this window really lives on. The owner presence
					// is necessary but never sufficient: nothing here can
					// prove that the host behind the owner actually accepted
					// and displays the icon, so the verification does not end
					// at the first success — it keeps re-reading the owner for
					// as long as the window stays hidden, and the death of the
					// owner window or its replacement by another one returns
					// the editor exactly like the loss of an SNI registration.
					// The xcb round trips below are synchronous on the GUI
					// thread by design: a handful of small local requests per
					// poll cycle, microseconds on any healthy X server — and
					// a server dead enough to stall them takes the whole xcb
					// connection of the process down with it anyway, so no
					// extra timeout would change the outcome.
					xcb_window_t ownerWindow = XCB_WINDOW_NONE;
					if (auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>())
						if (auto *connection = static_cast<xcb_connection_t *>(x11->connection()))
						{
							// The screen of THIS window decides the selection
							// name — _NET_SYSTEM_TRAY_S<n>, never a hardcoded
							// S0: a query_tree round trip reports the root of
							// the window directly, and the setup maps it to
							// the screen number. Anything unreadable is doubt,
							// and doubt restores.
							int screen = -1;
							if (auto *tree = xcb_query_tree_reply(connection,
									xcb_query_tree(connection, static_cast<xcb_window_t>(winId())), nullptr))
							{
								const xcb_window_t root = tree->root;
								free(tree);
								int index = 0;
								for (auto it = xcb_setup_roots_iterator(xcb_get_setup(connection)); it.rem; xcb_screen_next(&it), ++index)
									if (it.data->root == root)
									{
										screen = index;
										break;
									}
							}
							if (screen >= 0)
							{
								const xcb_atom_t selection = NppKwinAbove::X11::atom(connection,
									qPrintable(QStringLiteral("_NET_SYSTEM_TRAY_S%1").arg(screen)));
								if (selection != XCB_ATOM_NONE)
									if (auto *owner = xcb_get_selection_owner_reply(connection, xcb_get_selection_owner(connection, selection), nullptr))
									{
										ownerWindow = owner->owner;
										free(owner);
									}
							}
						}
					if (ownerWindow == XCB_WINDOW_NONE)
					{
						// No owner at all: on X11 the host died or never
						// existed, anywhere else there never was a legacy
						// path — nothing displays the icon anymore.
						restore();
						return;
					}
					if (_trayLegacyOwner == 0)
						_trayLegacyOwner = ownerWindow;
					else if (_trayLegacyOwner != ownerWindow)
					{
						// The confirmed owner window is gone and another one
						// holds the selection now: whether the new host ever
						// re-embeds the icon is not knowable here — the safe
						// answer is the editor back on screen.
						restore();
						return;
					}
					// The legacy host is alive and unchanged — keep watching
					// it underneath the hidden window.
					QTimer::singleShot(1500, this, [this, generation] { pollTrayRegistration(generation, 0); });
				});
				return;
			}
			// A watcher that exists but refuses or never answers the
			// properties of its own interface is broken — the registration
			// cannot be trusted to mean a visible icon.
			restore();
			return;
		}
		const auto values = qdbus_cast<QVariantMap>(reply.arguments().value(0));
		const bool hostRegistered = values.value(QStringLiteral("IsStatusNotifierHostRegistered")).toBool();
		const QStringList items = values.value(QStringLiteral("RegisteredStatusNotifierItems")).toStringList();
		if (!hostRegistered)
		{
			// Without a host no pixel of the icon exists anywhere: safe or
			// not, nothing is displayed. The window comes back immediately.
			restore();
			return;
		}
		// The service token of every item, whatever form the watcher
		// normalizes registrations into: KDE writes service/path pairs,
		// minimal watchers may keep the bare unique or well-known service.
		QStringList tokens;
		for (const auto &item : items)
		{
			QString service = item.section(QLatin1Char('/'), 0, 0);
			if (!service.isEmpty())
				tokens.append(service);
		}
		if (!_traySniConfirmed)
		{
			confirmTrayTokens(generation, misses, tokens);
			return;
		}
		// A confirmed registration that no longer lists our service is the
		// StatusNotifierItemUnregistered loss: the icon is gone while the
		// window is hidden.
		bool stillThere = false;
		for (const auto &service : tokens)
			if (_trayOurServices.contains(service))
			{
				stillThere = true;
				break;
			}
		if (!stillThere)
		{
			restore();
			return;
		}
		// Everything in order — keep watching underneath the hidden window.
		QTimer::singleShot(1500, this, [this, generation] { pollTrayRegistration(generation, 0); });
	});
}

// Ownership verification of the registered items: only an entry whose
// service belongs to THIS process is our icon. The fast path recognizes
// the well-known org.kde.StatusNotifierItem-<pid>-<n> form without any
// round trip; unique names and foreign well-known forms are resolved
// through the daemon, so another application — or another instance of this
// editor — is never mistaken for our icon.
void PreviewWindow::confirmTrayTokens(int generation, int misses, QStringList tokens)
{
	if (!_hiddenToTray || generation != _trayGeneration)
		return;
	const auto pid = static_cast<qlonglong>(::getpid());
	QStringList direct;
	for (const auto &service : tokens)
	{
		if (service.startsWith(QLatin1String("org.kde.StatusNotifierItem-")))
		{
			const auto rest = service.mid(QStringLiteral("org.kde.StatusNotifierItem-").size());
			const auto end = rest.indexOf(QLatin1Char('-'));
			if (end > 0 && rest.left(end).toLongLong() == pid)
				direct.append(service);
		}
	}
	if (!direct.isEmpty())
	{
		_traySniConfirmed = true;
		_trayOurServices = direct;
		QTimer::singleShot(1500, this, [this, generation] { pollTrayRegistration(generation, 0); });
		return;
	}
	if (tokens.isEmpty())
	{
		// No items at all — either the registration is still crossing the
		// bus (one grace round) or it was refused outright.
		if (misses >= 1)
		{
			restoreFromTray();
			return;
		}
		QTimer::singleShot(900, this, [this, generation, misses] { pollTrayRegistration(generation, misses + 1); });
		return;
	}
	// Resolve every candidate in parallel; a single affirmative answer is
	// the confirmation, and a full round of negatives is one miss.
	auto bus = QDBusConnection::sessionBus();
	auto pending = std::make_shared<int>(static_cast<int>(tokens.size()));
	for (const auto &service : tokens)
	{
		auto message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
			QStringLiteral("/org/freedesktop/DBus"), QStringLiteral("org.freedesktop.DBus"),
			QStringLiteral("GetConnectionUnixProcessID"));
		message << service;
		auto *call = new QDBusPendingCallWatcher(bus.asyncCall(message, 1200), this);
		connect(call, &QDBusPendingCallWatcher::finished, this,
			[this, generation, misses, service, pending](QDBusPendingCallWatcher *reply) {
				reply->deleteLater();
				if (!_hiddenToTray || generation != _trayGeneration || _traySniConfirmed)
					return;
				const QDBusMessage answer = reply->reply();
				bool ours = false;
				if (answer.type() == QDBusMessage::ReplyMessage && !answer.arguments().isEmpty())
					ours = answer.arguments().first().toLongLong() == static_cast<qlonglong>(::getpid());
				if (ours)
					_trayOurServices.append(service);
				if (ours || --*pending == 0)
				{
					if (!_trayOurServices.isEmpty())
					{
						_traySniConfirmed = true;
						QTimer::singleShot(1500, this, [this, generation] { pollTrayRegistration(generation, 0); });
						return;
					}
					if (*pending != 0)
						return;
					// Every candidate belongs to someone else — foreign
					// icons only, or a registration that never landed.
					if (misses >= 1)
					{
						restoreFromTray();
						return;
					}
					QTimer::singleShot(900, this, [this, generation, misses] { pollTrayRegistration(generation, misses + 1); });
				}
			});
	}
}

void PreviewWindow::restoreFromTray()
{
	if (!_hiddenToTray)
		return;
	_hiddenToTray = false;
	// WM_LBUTTONUP of NPPM_INTERNAL_MINIMIZED_TRAY: the edit view grabs the
	// focus, the window shows — maximized when it was maximized, like the
	// _isMaximized branch of the popup commands — the floating containers
	// and the modeless dialogs come back and the icon is removed.
	// Qt's window-state algebra cannot jump a hidden minimized window into
	// the maximized state in one step: the minimized bit survives the
	// transition and the window simply never maps. The restoration shows the
	// normal window first — visible and unminimized — and only then
	// re-applies the maximized state the hiding captured, exactly the
	// SW_MAXIMIZE outcome of the original's popup commands.
	showNormal();
	show();
	if (_trayRestoreMaximized)
		QTimer::singleShot(0, this, [this] {
			if (!_hiddenToTray)
				showMaximized();
		});
	raise();
	activateWindow();
	for (const auto &widget : std::as_const(_trayHiddenWidgets))
		if (widget)
			widget->show();
	_trayHiddenWidgets.clear();
	// doTrayIcon(REMOVE) of the original destroys the notification area icon
	// rather than parking it: the Qt object is destroyed with it, so the next
	// hiding registers exactly one fresh StatusNotifierItem — re-showing a
	// hidden QSystemTrayIcon would briefly overlap the dying backend item of
	// the previous registration with its replacement.
	if (_trayIcon)
	{
		// The restoration routinely runs on the D-Bus delivery stack of the
		// StatusNotifierItem backend itself (the Activate method, the platform
		// menu), and destroying that backend synchronously underneath its own
		// dispatch is a use-after-free — the teardown is deferred out of the
		// emission exactly like the posted restoration of the original.
		QSystemTrayIcon *icon = std::exchange(_trayIcon, nullptr);
		QTimer::singleShot(0, icon, [icon] {
			icon->hide();
			icon->deleteLater();
		});
	}
	if (auto *page = currentDocument())
		page->setFocus(Qt::OtherFocusReason);
}

// IDM_SYSTRAYPOPUP_NEW_AND_PASTE of NppCommands.cpp: a NEW untitled document
// is created only when the current one is already a file or carries text —
// an empty untouched draft receives the clipboard directly.
void PreviewWindow::trayNewAndPaste()
{
	if (auto *page = currentDocument())
	{
		const bool untouched = page->doc->source == Source::Untitled && page->send(SCI_GETLENGTH) == 0;
		if (!untouched)
			addDocument(Source::Untitled);
		if (auto *target = currentDocument())
			pasteSnapshot(target);
	}
}

// IDM_EDIT_COPY / IDM_EDIT_CUT of NppCommands.cpp:515-540 verbatim in spirit:
// the editor is the operand only while the editing surface itself owns the
// focus. Everywhere else the clipboard operation belongs to the focused
// control — the search-results rows for the finder, the native copy/cut of a
// text input anywhere else — even when the editor carries a selection.
void PreviewWindow::editCopyCut(bool cut)
{
	QWidget *focus = QApplication::focusWidget();
	if (auto *editor = currentDocument())
		if (focus == editor)
		{
			performEditCommand(cut ? SCI_CUT : SCI_COPY);
			return;
		}
	if (!cut && _results && focus && (focus == _results || _results->isAncestorOf(focus)))
	{
		_results->copyCurrentRow();
		return;
	}
	if (auto *lineEdit = qobject_cast<QLineEdit *>(focus))
	{
		if (cut)
			lineEdit->cut();
		else
			lineEdit->copy();
		return;
	}
	// ::SendMessage(focusedHwnd, WM_COPY/WM_CUT) of the original reaches every
	// other control as well — and does nothing in buttons, labels and lists.
}

// pasteToMultiSelection of ScintillaEditView.cpp:4907 — the ordinary Paste
// into several stream selections distributes the lines of a rectangular
// clipboard copy across the selections by index. The distribution rules of
// the original: enough selections means one line per selection, extras left
// completely untouched; fewer selections means equal groups joined with the
// document EOL. Where the original integer division loses the indivisible
// tail, the port applies its temporary safe rule — every remaining line lands
// in the LAST group (5 lines over 2 selections paste as 2+3) — until the
// owner decides the edge case; and a real last line without a trailing EOL
// is never lost, only the empty artifact of the final EOL is dropped.
static QByteArray pasteBytesForDocument(const QString &text)
{
	// The memory representation is UTF-8 in every document — finish_install
	// sets SC_CP_UTF8 unconditionally and legacy bytes exist only on disk,
	// transcoded by the save path with spelling preservation. Encoding the
	// clipboard text into the disk codec here would write raw legacy bytes
	// into a UTF-8 buffer, corrupting the document exactly like the CP1251
	// blocker of this stage proved (0xff instead of the two-byte я).
	return text.toUtf8();
}

bool PreviewWindow::pasteToMultiSelection(DocumentPage *page, const QString &clipboardStr)
{
	const sptr_t nbSelections = page->send(SCI_GETSELECTIONS);
	if (nbSelections <= 1)
		return false;
	if (clipboardStr.isEmpty())
		return false;
	QString docEol;
	switch (page->send(SCI_GETEOLMODE))
	{
		case SC_EOL_CRLF: docEol = QStringLiteral("\r\n"); break;
		case SC_EOL_CR: docEol = QStringLiteral("\r"); break;
		default: docEol = QStringLiteral("\n"); break;
	}
	// The EOL detection order of the original: CRLF first, then LF, then CR,
	// and the document EOL when the copy carries no line breaks at all.
	QString eol;
	if (clipboardStr.contains(QStringLiteral("\r\n")))
		eol = QStringLiteral("\r\n");
	else if (clipboardStr.contains(QLatin1Char('\n')))
		eol = QStringLiteral("\n");
	else if (clipboardStr.contains(QLatin1Char('\r')))
		eol = QStringLiteral("\r");
	else
		eol = docEol;
	QStringList lines = clipboardStr.split(eol, Qt::KeepEmptyParts);
	if (!lines.isEmpty() && lines.last().isEmpty())
		lines.removeLast(); // the artifact of the final EOL — never a real last line
	const int nbStr = int(lines.size());
	if (!nbStr)
		return false;
	// The content assignment of the original is by selection index — line i of
	// the clipboard goes to selection i. The application order is the reverse:
	// positions are snapshot first and the replacements run descending, so no
	// edit can invalidate the positions of a selection not yet processed —
	// immune to any engine position-adjustment quirk around CRLF insertions.
	struct Target
	{
		sptr_t start = 0, end = 0;
		QString text;
	};
	QVector<Target> targets;
	targets.resize(int(nbSelections));
	for (sptr_t i = 0; i < nbSelections; ++i)
	{
		targets[int(i)].start = page->send(SCI_GETSELECTIONNSTART, i);
		targets[int(i)].end = page->send(SCI_GETSELECTIONNEND, i);
	}
	QStringList assigned;
	assigned.resize(int(nbSelections));
	if (nbSelections >= nbStr)
	{
		// One line per selection; the selections beyond the count keep both
		// their content and their selection exactly like the original.
		for (int i = 0; i < nbStr; ++i)
			assigned[i] = lines[i];
	}
	else
	{
		const int per = nbStr / int(nbSelections);
		const int remainder = nbStr % int(nbSelections);
		int j = 0;
		for (int i = 0; i < int(nbSelections); ++i)
		{
			// Temporary safe rule of the port: the indivisible remainder joins
			// the LAST group instead of being lost like the original's tail.
			const int take = per + (i == int(nbSelections) - 1 ? remainder : 0);
			QString group;
			for (int k = 0; k < take && j < nbStr; ++k, ++j)
			{
				if (k)
					group += docEol;
				group += lines[j];
			}
			assigned[i] = group;
		}
	}
	const int used = nbSelections >= nbStr ? nbStr : int(nbSelections);
	QVector<int> order;
	for (int i = 0; i < used; ++i)
		order.append(i);
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return targets[a].start > targets[b].start; });
	page->send(SCI_BEGINUNDOACTION);
	for (const int index : order)
	{
		const QByteArray bytes = pasteBytesForDocument(assigned[index]);
		sptr_t posStart = targets[index].start;
		page->send(SCI_SETTARGETRANGE, targets[index].start, targets[index].end);
		page->sends(SCI_REPLACETARGET, bytes.size(), bytes.constData());
		posStart += bytes.size();
		page->send(SCI_SETSELECTIONNSTART, index, posStart);
		page->send(SCI_SETSELECTIONNEND, index, posStart);
	}
	page->send(SCI_ENDUNDOACTION);
	return true;
}

// Document::TransformLineEnds of the engine, byte-exact — including the NUL
// stop of the original loop condition: with the EOL conversion on, the text
// beyond the first NUL never survives a paste there either.
static QByteArray transformLineEndsForPaste(const QByteArray &s, sptr_t eolMode)
{
	QByteArray eol;
	switch (eolMode)
	{
		case SC_EOL_CRLF: eol = "\r\n"; break;
		case SC_EOL_CR: eol = "\r"; break;
		default: eol = "\n"; break;
	}
	QByteArray dest;
	dest.reserve(s.size());
	for (int i = 0; i < s.size() && s[i]; ++i)
	{
		if (s[i] == '\n' || s[i] == '\r')
		{
			dest.append(eol);
			if (s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n')
				++i;
		}
		else
			dest.append(s[i]);
	}
	return dest;
}

// The stream half of the snapshot paste — the MultiPaste::Each semantics the
// port puts on every page (preparePage SCI_SETMULTIPASTE): the whole text
// lands at EVERY selection, each range content is replaced and each caret
// collapses to the end of its own insertion. The mechanics mirror
// pasteToMultiSelection: positions snapshot first, replacements descending
// inside one undo action, carets recomputed analytically — no engine
// position-correction quirk can shift the result.
void PreviewWindow::pasteStreamSnapshot(DocumentPage *page, const QString &text)
{
	QByteArray bytes = pasteBytesForDocument(text);
	if (page->send(SCI_GETPASTECONVERTENDINGS))
		bytes = transformLineEndsForPaste(bytes, page->send(SCI_GETEOLMODE));
	if (bytes.isEmpty())
		return;
	const sptr_t nbSel = page->send(SCI_GETSELECTIONS);
	struct PasteRange {
		sptr_t caretPos = 0, caretVS = 0, anchorPos = 0, anchorVS = 0;
		bool skipped = false;
	};
	QVector<PasteRange> ranges;
	ranges.resize(int(nbSel));
	for (sptr_t i = 0; i < nbSel; ++i)
	{
		ranges[int(i)].caretPos = page->send(SCI_GETSELECTIONNCARET, i);
		ranges[int(i)].caretVS = page->send(SCI_GETSELECTIONNCARETVIRTUALSPACE, i);
		ranges[int(i)].anchorPos = page->send(SCI_GETSELECTIONNANCHOR, i);
		ranges[int(i)].anchorVS = page->send(SCI_GETSELECTIONNANCHORVIRTUALSPACE, i);
	}
	// Protection parity with RangeContainsProtected of Editor.cxx: a style is
	// protected when EITHER not changeable OR not visible, and a range carrying
	// even one protected byte is left entirely untouched — no deletion, no
	// insertion. The common document has no protected style at all, so the
	// 256-style scan runs once per paste and the per-byte scan exists only for
	// the rare protected document, never for the ordinary paste.
	bool anyStyleProtected = false;
	bool protectionKnown = false;
	const auto rangeProtected = [&](sptr_t startPos, sptr_t endPos) {
		if (!protectionKnown)
		{
			protectionKnown = true;
			for (int style = 0; style <= 255 && !anyStyleProtected; ++style)
				if (!page->send(SCI_STYLEGETCHANGEABLE, style) || !page->send(SCI_STYLEGETVISIBLE, style))
					anyStyleProtected = true;
		}
		if (!anyStyleProtected)
			return false;
		if (startPos > endPos)
			std::swap(startPos, endPos);
		for (sptr_t pos = startPos; pos < endPos; ++pos)
		{
			const int style = int(page->send(SCI_GETSTYLEAT, pos));
			if (!page->send(SCI_STYLEGETCHANGEABLE, style) || !page->send(SCI_STYLEGETVISIBLE, style))
				return true;
		}
		return false;
	};
	struct OrderedRange {
		int index = 0;
		sptr_t startPos = 0, endPos = 0, startVS = 0;
	};
	QVector<OrderedRange> ordered;
	ordered.reserve(int(nbSel));
	for (int i = 0; i < int(nbSel); ++i)
	{
		const PasteRange &range = ranges[i];
		// SelectionPosition ordering of the engine: the document position
		// first, the virtual space second — the range start is the lesser
		// endpoint under exactly that ordering, virtual space included.
		const bool caretIsStart = range.caretPos < range.anchorPos
			|| (range.caretPos == range.anchorPos && range.caretVS <= range.anchorVS);
		OrderedRange entry;
		entry.index = i;
		entry.startPos = caretIsStart ? range.caretPos : range.anchorPos;
		entry.endPos = caretIsStart ? range.anchorPos : range.caretPos;
		entry.startVS = caretIsStart ? range.caretVS : range.anchorVS;
		ordered.append(entry);
	}
	std::stable_sort(ordered.begin(), ordered.end(), [](const OrderedRange &a, const OrderedRange &b) {
		return a.startPos < b.startPos;
	});
	// ClearSelection of the engine collapses every pasted range onto its start
	// position BEFORE InsertPaste realizes anything — the caret's own virtual
	// space dies with the selection content, and only the START endpoint's
	// virtual space survives into RealizeVirtualSpace. A selection of real
	// bytes therefore pastes unpadded no matter how much virtual space its
	// caret carried, and an all-virtual selection pastes at its nearer edge —
	// both regressions of the first snapshot came from realizing the caret's
	// virtual space instead. Processing runs low-to-high positions with the
	// running length delta of the edits already done, so every position stays
	// correct in the live document and the final caret needs no compensation.
	sptr_t cumDelta = 0;
	QVector<sptr_t> carets(int(nbSel), 0);
	QVector<bool> touched(int(nbSel), false);
	page->send(SCI_BEGINUNDOACTION);
	for (const OrderedRange &entry : ordered)
	{
		const sptr_t start = entry.startPos + cumDelta;
		const sptr_t end = entry.endPos + cumDelta;
		if (rangeProtected(start, end))
		{
			ranges[entry.index].skipped = true;
			continue;
		}
		touched[entry.index] = true;
		const sptr_t delLen = end - start;
		if (delLen > 0)
		{
			page->send(SCI_SETTARGETRANGE, start, end);
			page->sends(SCI_REPLACETARGET, 0, "");
		}
		sptr_t insertPos = start;
		sptr_t padLen = 0;
		if (entry.startVS > 0)
		{
			const sptr_t line = page->send(SCI_LINEFROMPOSITION, start);
			if (start == page->send(SCI_GETLINEINDENTPOSITION, line))
			{
				page->send(SCI_SETLINEINDENTATION, line,
					page->send(SCI_GETLINEINDENTATION, line) + entry.startVS);
				insertPos = page->send(SCI_GETLINEINDENTPOSITION, line);
				padLen = insertPos - start;
			}
			else
			{
				const QByteArray padding(int(entry.startVS), ' ');
				page->send(SCI_SETTARGETRANGE, start, start);
				page->sends(SCI_REPLACETARGET, padding.size(), padding.constData());
				padLen = entry.startVS;
				insertPos = start + padLen;
			}
		}
		page->send(SCI_SETTARGETRANGE, insertPos, insertPos);
		page->sends(SCI_REPLACETARGET, bytes.size(), bytes.constData());
		carets[entry.index] = insertPos + bytes.size();
		cumDelta += bytes.size() + padLen - delLen;
	}
	page->send(SCI_ENDUNDOACTION);
	for (int i = 0; i < int(nbSel); ++i)
	{
		if (!touched[i])
			continue;
		page->send(SCI_SETSELECTIONNANCHOR, i, carets[i]);
		page->send(SCI_SETSELECTIONNCARET, i, carets[i]);
		page->send(SCI_SETSELECTIONNCARETVIRTUALSPACE, i, 0);
		page->send(SCI_SETSELECTIONNANCHORVIRTUALSPACE, i, 0);
	}
}

// One paste action — one clipboard read. The engine reads the clipboard
// several times inside a single Paste (the marker formats, then the text),
// so a one-shot or owner-changing source tears the data between the reads:
// the selection is cleared against the full text and the insertion receives
// the empty tail of the exhausted source. Everything the port pastes now
// comes from THIS single snapshot — the text that was read is the text that
// lands — and a textless read stays the upstream no-op of stage 130a. The
// user clipboard itself is never rewritten for the maneuver.
void PreviewWindow::pasteSnapshot(DocumentPage *page)
{
	if (!page || page->send(SCI_GETREADONLY))
		return;
	// Target identity is captured BEFORE the first clipboard access — the
	// payload read is a round trip that can run reentrant events, so the
	// guard must exist before it to validate anything afterwards.
	const sptr_t documentIdentity = page->send(SCI_GETDOCPOINTER);
	const QPointer<DocumentPage> pageGuard(page);
	QClipboard *clipboard = QApplication::clipboard();
	const QMimeData *mime = clipboard ? clipboard->mimeData() : nullptr;
	if (!mime)
		return;
	// The marker format is copied out before the payload read — the mime data
	// object belongs to the clipboard and must not be dereferenced after a
	// round trip that may have cost its owner its life.
	const bool rectangular = mime->hasFormat(QStringLiteral("text/x-rectangular-marker"));
	const QString text = clipboard->text();
	if (text.isEmpty())
		return;
	if (!pageGuard || page->send(SCI_GETDOCPOINTER) != documentIdentity)
		return;
	pasteSnapshotText(page, text, rectangular);
}

// The snapshot half of the paste: every shape decided from data already read.
// The read-only gate lives here rather than at the callers — editPaste never
// passes through pasteSnapshot, so the protection must not depend on the
// entry path. The macro step is recorded the same way for the same reason:
// the original's engine emitted the macroRecord notification for every
// SCI_PASTE however it arrived — menu, context menu, tray command — and the
// snapshot implementation bypassing the engine must reproduce that step or
// every one of those paths silently drops the paste from the recording.
void PreviewWindow::pasteSnapshotText(DocumentPage *page, const QString &text, bool rectangular)
{
	if (!page || page->send(SCI_GETREADONLY))
		return;
	if (_recordingMacro && !_playingBackMacro)
		NppMacro::recordStep(_macro, SCI_PASTE, 0, 0,
			page->send(SCI_GETEOLMODE) == SC_EOL_CRLF);
	if (rectangular && page->send(SCI_GETSELECTIONS) > 1
		&& page->send(SCI_GETSELECTIONMODE) == SC_SEL_STREAM
		&& pasteToMultiSelection(page, text))
		return;
	if (rectangular)
	{
		// SCI_REPLACERECTANGULAR is the engine's own rectangular paste shape
		// as a public message — the virtual-space padding, the per-line
		// columns and the EOL conversion stay inside the engine, byte-exact.
		const QByteArray bytes = pasteBytesForDocument(text);
		if (!bytes.isEmpty())
			page->sends(SCI_REPLACERECTANGULAR, bytes.size(), bytes.constData());
		return;
	}
	pasteStreamSnapshot(page, text);
}

// Paste of a textless clipboard is a no-op upstream — OpenClipboard without
// CF_UNICODETEXT inserts nothing and deletes nothing. The Qt engine instead
// runs ClearSelection before inserting the empty text, erasing the selection
// for nothing (and a never-populated offscreen clipboard is a null mimeData
// the engine outright dereferences). One text() read decides every empty
// case alike — null mime, cleared clipboard, image-only content, empty
// string — while whitespace, EOL-only and NUL text stay meaningful content.
// The read happens only at paste intent, never per keystroke or menu update.
// X11 makes that read a synchronous round trip to the owner and the owner
// can change right after — the engine re-reads at paste time either way,
// exactly like the original re-reads inside its own Paste.
static bool pasteClipboardEmpty()
{
	const QClipboard *clipboard = QApplication::clipboard();
	if (!clipboard || !clipboard->mimeData())
		return true;
	return clipboard->text().isEmpty();
}

// IDM_EDIT_PASTE of NppCommands.cpp:639: the focus decides exactly like
// Copy/Cut. In the editing surface the document pastes (multi-selection and
// all); in a real text control — the incremental search field being the
// proven case — WM_PASTE reaches THAT control: the field selection is
// replaced and the document stays untouched. Anything else owns no paste at
// all — the document must never absorb input that belongs to another widget.
void PreviewWindow::editPaste()
{
	QWidget *focus = QApplication::focusWidget();
	// Everything about the target is captured BEFORE the first clipboard
	// access: the read below is a round trip that can process events — on X11
	// synchronously inside the clipboard machinery — and a reentrant callback
	// can destroy the target widget, switch the document or move the focus
	// while the paste is still assembling. The guarded object pointers and the
	// document identity exist from before the read, so the validation after it
	// can never dereference them itself.
	const QPointer<QWidget> focusGuard(focus);
	DocumentPage *editorTarget = nullptr;
	sptr_t documentIdentity = 0;
	QPointer<DocumentPage> pageGuard;
	if (auto *editor = currentDocument())
		if (focus == editor)
		{
			editorTarget = editor;
			documentIdentity = editor->send(SCI_GETDOCPOINTER);
			pageGuard = editor;
		}
	// The one read of the whole action — feeding the editor shapes and the
	// text controls alike, so a one-shot source can never tear between a
	// check and the insert in any of the branches. The mime data object is
	// owned by the clipboard and dies with the owner's exit or replacement,
	// so nothing about it may be touched after the payload read: the marker
	// format is copied out first, the text next, never a dereference later.
	QClipboard *clipboard = QApplication::clipboard();
	const QMimeData *mime = clipboard ? clipboard->mimeData() : nullptr;
	if (!mime)
		return;
	const bool rectangular = mime->hasFormat(QStringLiteral("text/x-rectangular-marker"));
	const QString text = clipboard->text();
	if (text.isEmpty())
		return;
	// The round trip above can deliver events — the paste proceeds only when
	// the target is still the same live object, still carrying the same
	// document and still holding the focus; a destroyed target, a switched
	// document or a moved focus aborts the paste whole rather than landing
	// the text in whatever replaced it.
	if (!focusGuard || QApplication::focusWidget() != focus)
		return;
	if (editorTarget)
	{
		if (!pageGuard || editorTarget->send(SCI_GETDOCPOINTER) != documentIdentity)
			return;
		// One snapshot feeds whichever shape the clipboard carries —
		// the multi-selection distribution, the engine rectangular shape
		// or the stream insertion — never a second read of a one-shot source.
		pasteSnapshotText(editorTarget, text, rectangular);
		return;
	}
	if (auto *lineEdit = qobject_cast<QLineEdit *>(focus))
	{
		// QLineEdit::paste() of Qt IS insert(clipboard->text()) — inserting
		// the snapshot directly keeps the exact semantics without re-reading.
		lineEdit->insert(text);
		return;
	}
	if (auto *plainEdit = qobject_cast<QPlainTextEdit *>(focus))
	{
		plainEdit->insertPlainText(text);
		return;
	}
	if (auto *textEdit = qobject_cast<QTextEdit *>(focus))
	{
		textEdit->insertPlainText(text);
		return;
	}
	// ::SendMessage(focusedHwnd, WM_PASTE) of the original reaches every other
	// control as well — read-only surfaces, buttons, labels and lists ignore it.
}

void PreviewWindow::performEditCommand(unsigned command)
{
	auto *editor = currentDocument();
	if (!editor)
		return;
	if (command == SCI_PASTE && pasteClipboardEmpty())
		return;
	if ((command == SCI_CUT || command == SCI_COPY) && editor->send(SCI_GETSELECTIONEMPTY)
		&& NppEditing::lineCopyCutWithoutSelection(_preferences))
	{
		editor->send(SCI_COPYALLOWLINE);
		if (command == SCI_CUT)
			editor->send(SCI_LINEDELETE);
	}
	else
		editor->send(command);
}

void PreviewWindow::addEditMenu()
{
	auto action = [this](int id, unsigned command) {
		return onCommand(id, [this, command] { performEditCommand(command); });
	};
	action(IDM_EDIT_UNDO, SCI_UNDO);
	action(IDM_EDIT_REDO, SCI_REDO);
	onCommand(IDM_EDIT_CUT, [this] { editCopyCut(true); });
	onCommand(IDM_EDIT_COPY, [this] { editCopyCut(false); });
	onCommand(IDM_EDIT_PASTE, [this] { editPaste(); });
	action(IDM_EDIT_DELETE, SCI_CLEAR);
	action(IDM_EDIT_SELECTALL, SCI_SELECTALL);
	_characterPanel = new CharacterPanel(this, [this] { return currentDocument(); });
	addDockWidget(Qt::RightDockWidgetArea, _characterPanel);
	_characterPanel->hide();
	if (auto *page = currentDocument())
		_characterPanel->setDocument(static_cast<unsigned>(page->doc->info.encoding), page->doc->ansiMode);
	auto *characters = onCommand(IDM_EDIT_CHAR_PANEL, [this](bool show) {
		_characterPanel->setVisible(show);
		if (show)
		{
			_characterPanel->raise();
			_characterPanel->setFocus();
		}
		else if (auto *editor = currentDocument())
			editor->setFocus();
	});
	characters->setCheckable(true);
	connect(_characterPanel->toggleViewAction(), &QAction::toggled, characters, &QAction::setChecked);
	_clipboardHistory = new ClipboardHistory(this, [this] { return currentDocument(); });
	addDockWidget(Qt::RightDockWidgetArea, _clipboardHistory);
	_clipboardHistory->hide();
	auto *history = onCommand(IDM_EDIT_CLIPBOARDHISTORY_PANEL, [this](bool show) {
		_clipboardHistory->setVisible(show);
		if (show)
		{
			_clipboardHistory->raise();
			_clipboardHistory->setFocus();
		}
		else if (auto *editor = currentDocument())
			editor->setFocus();
	});
	history->setCheckable(true);
	connect(_clipboardHistory->toggleViewAction(), &QAction::toggled, history, &QAction::setChecked);
	for (int id : {IDM_EDIT_BEGINENDSELECT, IDM_EDIT_BEGINENDSELECT_COLUMNMODE})
		onCommand(id, [this, id] {
			_beginEnd[_tabs == _views[1]].toggle(*currentDocument(), id);
			updateEditActions();
		})->setCheckable(true);
	onCommand(IDM_EDIT_COLUMNMODETIP, [this] {
		QMessageBox::information(this, NppUiLanguage::message("ColumnModeTip", "title"),
			NppUiLanguage::message("ColumnModeTip", "message").trimmed());
	});
	onCommand(IDM_EDIT_COLUMNMODE, [this] {
		if (!_columnDialog)
		{
			_columnDialog = new ColumnDialog(this, _preferences, [this](const NppColumn::Values &values) {
				if (auto *editor = currentDocument())
					NppColumn::apply(*editor, values);
			});
			connect(_columnDialog, &QDialog::finished, this, [this] {
				activateWindow();
				if (auto *editor = currentDocument())
					editor->setFocus();
			});
		}
		_columnDialog->openEditor();
	});
	onCommand(IDM_EDIT_TOGGLEREADONLY, [this](bool enabled) {
		setUserReadOnly(currentDocument(), enabled);
	})->setCheckable(true);
	onCommand(IDM_EDIT_TOGGLESYSTEMREADONLY, [this] { toggleSystemReadOnly(); })->setCheckable(true);
	for (int id : {IDM_EDIT_SETREADONLYFORALLDOCS, IDM_EDIT_CLEARREADONLYFORALLDOCS})
		onCommand(id, [this, id] {
			for (auto *page : uniqueDocuments())
				setUserReadOnly(page, id == IDM_EDIT_SETREADONLYFORALLDOCS);
		});
	for (int id : NppLineSort::commandIds)
		onCommand(id, [this, id] { NppLineSort::execute(*currentDocument(), id, _sort); });
	for (int id : {IDM_EDIT_SORTLINES_LOCALE_ASCENDING, IDM_EDIT_SORTLINES_LOCALE_DESCENDING})
		onCommand(id, [this, id] { NppLocaleSort::execute(*currentDocument(), id == IDM_EDIT_SORTLINES_LOCALE_DESCENDING); });
	for (int id : NppEdit::commandIds)
		onCommand(id, [this, id] { NppEdit::execute(*currentDocument(), id); });
	for (int id : NppBlankOps::commandIds)
		onCommand(id, [this, id] { NppBlankOps::execute(*currentDocument(), id); });
	for (int id : NppComments::commandIds)
		onCommand(id, [this, id] {
			auto *page = currentDocument();
			const auto *language = Languages::Detail::definition(page->doc->language);
			const auto symbols = language ? NppComments::symbols(language->commentLine, language->commentStart, language->commentEnd, language->name)
				: NppComments::Symbols{};
			NppComments::execute(*page, id, symbols);
		});
	for (int id : {IDM_EDIT_AUTOCOMPLETE, IDM_EDIT_AUTOCOMPLETE_CURRENTFILE, IDM_EDIT_AUTOCOMPLETE_PATH,
			IDM_EDIT_FUNCCALLTIP, IDM_EDIT_FUNCCALLTIP_PREVIOUS, IDM_EDIT_FUNCCALLTIP_NEXT})
		onCommand(id, [this, id] {
			auto *page = currentDocument();
			if (!page)
				return;
			const auto &dict = NppAutoCompletion::dictionary(page->doc->language);
			switch (id)
			{
				case IDM_EDIT_AUTOCOMPLETE:
					NppAutoCompletion::showCompletion(*page, dict, true, false, false);
					break;
				case IDM_EDIT_AUTOCOMPLETE_CURRENTFILE:
					NppAutoCompletion::showCompletion(*page, dict, false, true, true);
					break;
				case IDM_EDIT_AUTOCOMPLETE_PATH:
				{
					QString directory = QDir::currentPath();
					if (page->doc->source == Source::File && !page->doc->path.isEmpty())
						directory = QFileInfo(page->doc->path).absolutePath();
					NppAutoCompletion::showPathCompletion(*page, directory);
					break;
				}
				case IDM_EDIT_FUNCCALLTIP:
					NppAutoCompletion::showCallTip(*page, dict, page->callTip);
					break;
				case IDM_EDIT_FUNCCALLTIP_PREVIOUS:
					NppAutoCompletion::callTipNavigate(*page, dict, page->callTip, false);
					break;
				case IDM_EDIT_FUNCCALLTIP_NEXT:
					NppAutoCompletion::callTipNavigate(*page, dict, page->callTip, true);
					break;
			}
		});
	// Edit > Multi-select: the ten commands of the original multiSelectALL/Next
	// submenus plus Skip/Undo, byte-for-byte the logic of NppCommands.cpp over the
	// same Scintilla messages. The last used search flag is shared across documents
	// exactly like the upstream _multiSelectFlag member.
	// Edit > Copy/Cut/Paste Binary and Paste HTML/RTF Content: the formats and
	// semantics of NppCommands.cpp mapped to system MIME. The private length
	// format of the original CF_NPPTEXTLEN becomes application/x-npp-textlen
	// (ASCII decimal), so exact binary bytes — NUL and 0xff included — survive
	// between instances on X11 and Wayland, while text/plain carries the same
	// raw bytes for external Linux applications.
	// The private length is ASCII decimal digits only — no sign, no whitespace:
	// a foreign or corrupted field must not pass as a number.
	const auto isDecimalLength = [](const QByteArray &field) {
		return !field.isEmpty() && std::all_of(field.begin(), field.end(), [](char c) { return c >= '0' && c <= '9'; });
	};
	// Replace only the main selection range in one undo step, preserving the bytes
	// of every other selection. SCI_REPLACESEL of the upstream erases or rewrites
	// all ranges of a multi-selection; SCI_REPLACETARGET is a single UndoGroup and
	// NUL-safe, and the document itself shifts the other selection positions.
	// Read-only rejects the edit before anything changes.
	const auto replaceMainRange = [](ScintillaEditBase *page, sptr_t start, sptr_t end, const QByteArray &bytes) -> bool {
		if (page->send(SCI_GETREADONLY))
			return false;
		page->send(SCI_SETTARGETSTART, start, 0);
		page->send(SCI_SETTARGETEND, end, 0);
		page->sends(SCI_REPLACETARGET, bytes.size(), bytes.constData());
		const sptr_t caret = start + bytes.size();
		const sptr_t main = page->send(SCI_GETMAINSELECTION);
		page->send(SCI_SETSELECTIONNSTART, main, caret);
		page->send(SCI_SETSELECTIONNEND, main, caret);
		return true;
	};
	const auto pasteMainRange = [&replaceMainRange](ScintillaEditBase *page, const QByteArray &bytes) {
		const sptr_t main = page->send(SCI_GETMAINSELECTION);
		const sptr_t start = page->send(SCI_GETSELECTIONNSTART, main);
		const sptr_t end = page->send(SCI_GETSELECTIONNEND, main);
		replaceMainRange(page, start, end, bytes);
	};
	for (int id : {IDM_EDIT_COPY_BINARY, IDM_EDIT_CUT_BINARY, IDM_EDIT_PASTE_BINARY,
			IDM_EDIT_PASTE_AS_HTML, IDM_EDIT_PASTE_AS_RTF})
		onCommand(id, [this, id, isDecimalLength, replaceMainRange, pasteMainRange] {
			auto *page = currentDocument();
			if (!page)
				return;
			auto *clipboard = QGuiApplication::clipboard();
			switch (id)
			{
				case IDM_EDIT_COPY_BINARY:
				case IDM_EDIT_CUT_BINARY:
				{
					// GETSELTEXT replaces NUL bytes with spaces (SelectionText::
					// FixSelectionForClipboard), so the original reads the main
					// selection range straight from the document — getSelectedTextToMultiChar
					// over getWordFromRange, exact bytes with NUL and 0xff included.
					const sptr_t mainSel = page->send(SCI_GETMAINSELECTION);
					const sptr_t selStart = page->send(SCI_GETSELECTIONNSTART, mainSel);
					const sptr_t selEnd = page->send(SCI_GETSELECTIONNEND, mainSel);
					if (selEnd <= selStart)
						return;
					const QByteArray raw = NppEdit::textRange(*page, selStart, selEnd);
					auto *mime = new QMimeData;
					mime->setData(QStringLiteral("text/plain"), raw);
					mime->setData(QStringLiteral("application/x-npp-textlen"), QByteArray::number(raw.size()));
					// text/plain is for external applications; Qt converts it through
					// UTF-8 cross-process (measured: 0xff becomes U+FFFD), so the exact
					// bytes ride in a second private format that X11/Wayland carry verbatim.
					mime->setData(QStringLiteral("application/x-npp-binarytext"), raw);
					clipboard->setMimeData(mime);
					// Only the copied main range leaves the document, and only after the
					// clipboard write succeeded: the upstream REPLACESEL would erase every
					// selection of a multi-selection, losing bytes it never copied.
					if (id == IDM_EDIT_CUT_BINARY)
						replaceMainRange(page, selStart, selEnd, {});
					break;
				}
				case IDM_EDIT_PASTE_BINARY:
				{
					const QMimeData *mime = clipboard->mimeData();
					if (!mime || !mime->hasFormat(QStringLiteral("text/plain")))
						return;
					QByteArray bytes = mime->data(QStringLiteral("text/plain"));
					const QByteArray lenField = mime->data(QStringLiteral("application/x-npp-textlen"));
					if (!lenField.isEmpty())
					{
						// The private length format: exact bytes, NUL and 0xff included.
						// The exact byte carrier wins over text/plain, which Qt re-encodes
						// cross-process. Everything is validated before the document changes:
						// a malformed or negative length or empty content leaves the
						// selection and the undo history untouched, a valid length keeps
						// the upstream safeLen clamping to the buffer size.
						if (!isDecimalLength(lenField))
							return;
						const QByteArray carrier = mime->data(QStringLiteral("application/x-npp-binarytext"));
						if (!carrier.isEmpty())
							bytes = carrier;
						if (bytes.isEmpty())
							return;
						const qint64 declared = lenField.toLongLong();
						const qint64 safeLen = declared <= bytes.size() ? declared : bytes.size();
						if (!safeLen)
							return;
						pasteMainRange(page, bytes.left(safeLen));
					}
					else
					{
						// Foreign text without the length format: up to the first NUL,
						// the upstream cstring behavior.
						QByteArray cstr = bytes.left(qstrlen(bytes.constData()));
						if (cstr.isEmpty())
							return;
						pasteMainRange(page, cstr);
					}
					break;
				}
				case IDM_EDIT_PASTE_AS_HTML:
				case IDM_EDIT_PASTE_AS_RTF:
				{
					// Paste HTML/RTF Content inserts the markup source as text.
					const QMimeData *mime = clipboard->mimeData();
					if (!mime)
						return;
					QByteArray bytes;
					if (id == IDM_EDIT_PASTE_AS_HTML)
						bytes = mime->data(QStringLiteral("text/html"));
					else
					{
						bytes = mime->data(QStringLiteral("application/rtf"));
						if (bytes.isEmpty())
							bytes = mime->data(QStringLiteral("text/rtf"));
					}
					if (bytes.isEmpty())
						return;
					pasteMainRange(page, bytes);
					break;
				}
			}
		});
	// Insert Date/Time: one undoable edit through the upstream BEGINUNDOACTION/
	// REPLACESEL/ADDTEXT/ENDUNDOACTION sequence. Short and long follow the regional
	// data of the user locale (TIME_NOSECONDS, short/long date), the customized
	// insertion interprets the Windows picture format of the settings. Scintilla
	// itself refuses the edit in a read-only document, like the original.
	for (int id : {IDM_EDIT_INSERT_DATETIME_SHORT, IDM_EDIT_INSERT_DATETIME_LONG, IDM_EDIT_INSERT_DATETIME_CUSTOMIZED})
		onCommand(id, [this, id] {
			auto *page = currentDocument();
			if (!page || page->send(SCI_GETREADONLY))
				return;
			const bool reverse = _preferences.value(NppEditExtras::reverseOrderKey(), false).toBool();
			const QString text = id == IDM_EDIT_INSERT_DATETIME_CUSTOMIZED
				? NppEditExtras::customizedDateTime(_preferences)
				: NppEditExtras::insertableDateTime(id == IDM_EDIT_INSERT_DATETIME_SHORT, reverse);
			NppEditExtras::insertTextOnce(*page, text);
		});
	// Redact Selection: every character of every selection becomes the mask glyph,
	// CR/LF pass through — █/● for Unicode documents, #/. for legacy-encoded ones,
	// the Shift modifier switches to the alternative glyph like the upstream.
	onCommand(IDM_EDIT_REDACT_SELECTION, [this] {
		auto *page = currentDocument();
		if (!page || page->send(SCI_GETREADONLY))
			return;
		const bool bullet = (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier) != 0;
		// The mask must be savable in the document encoding. UTF representations
		// always take the block glyph; a legacy encoding takes it only when the
		// glyph round-trips through its codec — Big5 represents █ (the upstream
		// outcome for explicit encodings, which are UTF-8 internally per
		// Buffer.cpp resolveLoadedEncoding), Windows-1251 and CP932 do not, and
		// the savable #/. mask keeps the document writable there.
		const unsigned encoding = static_cast<unsigned>(page->doc->info.encoding);
		bool unicodeDocument = encoding <= 3;
		if (!unicodeDocument)
			for (const auto &entry : NppEncodings::entries)
				if (entry.page == encoding)
				{
					const QByteArray codec = QByteArray(entry.aliases).split(' ').first();
					QStringEncoder encoder(codec.constData());
					QStringDecoder decoder(codec.constData());
					if (encoder.isValid() && decoder.isValid())
					{
						const QString glyph(QChar(0x2588));
						unicodeDocument = decoder(encoder(glyph)) == glyph;
					}
					break;
				}
		NppEditExtras::redactSelection(*page, bullet, unicodeDocument);
	});
	// Copy All File Names/Paths: main view first, sub view second, clones counted
	// once in order of first appearance — the upstream dedupe by Buffer. Untitled
	// documents contribute their tab name. Linux joins the lines with LF, the
	// platform clipboard convention, where the original writes CRLF.
	for (int id : {IDM_EDIT_COPY_ALL_NAMES, IDM_EDIT_COPY_ALL_PATHS})
		onCommand(id, [this, id] {
			QString text;
			QSet<const void *> seen;
			// The original unconditionally walks the main view first and the sub
			// view second (NppCommands.cpp:1538) — the listing must not depend on
			// which view has focus, so the iteration is pinned to _views[0].
			for (const auto *page : allPages(_views[0]))
			{
				if (seen.contains(page->doc.get()))
					continue;
				seen.insert(page->doc.get());
				const bool file = page->doc->source == Source::File;
				text += (id == IDM_EDIT_COPY_ALL_PATHS
					? (file ? page->doc->path : page->name())
					: (file ? QFileInfo(page->doc->path).fileName() : page->name()));
				text += QLatin1Char('\n');
			}
			if (!text.isEmpty())
				QGuiApplication::clipboard()->setText(text);
		});
	// Open Selected File / Containing Folder in Explorer: exactly one selection,
	// environment variables expanded, relative paths resolved against the current
	// document's directory. A missing path shows the upstream warning and changes
	// nothing. Explorer reveals through the shared desktop-folders helper; editing
	// spawns a new instance of the editor with the path as a plain argv element —
	// the selected text is never evaluated by a shell.
	for (int id : {IDM_EDIT_OPENSELECTEDFILETOEDIT, IDM_EDIT_OPENSELECTEDFILEFOLDERINEXPLORER})
		onCommand(id, [this, id] {
			auto *page = currentDocument();
			if (!page || page->send(SCI_GETSELECTIONS) != 1)
				return;
			const sptr_t main = page->send(SCI_GETMAINSELECTION);
			const sptr_t start = page->send(SCI_GETSELECTIONNSTART, main);
			const sptr_t end = page->send(SCI_GETSELECTIONNEND, main);
			if (end <= start)
				return;
			const QString selected = QString::fromUtf8(NppEdit::textRange(*page, start, end));
			const QString docDir = page->doc->source == Source::File ? QFileInfo(page->doc->path).absolutePath() : QString();
			const QString resolved = NppEditExtras::resolveSelectedPath(selected, docDir);
			if (!QFileInfo::exists(resolved))
			{
				QMessageBox::warning(this, NppUiLanguage::message("FilePathNotFoundWarning", "title"),
					NppUiLanguage::message("FilePathNotFoundWarning", "message"));
				return;
			}
			if (id == IDM_EDIT_OPENSELECTEDFILEFOLDERINEXPLORER)
			{
				NppDesktopFolders::revealFile(resolved, this, [this] {
					showFileError(NppUiLanguage::commandCaption(IDM_EDIT_OPENSELECTEDFILEFOLDERINEXPLORER),
						NppUiLanguage::port("file.folder-open-failed"), {});
				});
				return;
			}
			if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), {resolved}))
				showFileError(NppUiLanguage::commandCaption(IDM_EDIT_OPENSELECTEDFILETOEDIT),
					NppUiLanguage::port("file.folder-open-failed"), resolved);
		});
	// Search on Internet: exactly one selection, engine URL from the settings with
	// $(CURRENT_WORD) replaced by the selected text, opened through the platform
	// association — never through a shell.
	onCommand(IDM_EDIT_SEARCHONINTERNET, [this] {
		auto *page = currentDocument();
		if (!page || page->send(SCI_GETSELECTIONS) != 1)
			return;
		const sptr_t main = page->send(SCI_GETMAINSELECTION);
		const sptr_t start = page->send(SCI_GETSELECTIONNSTART, main);
		const sptr_t end = page->send(SCI_GETSELECTIONNEND, main);
		if (end <= start)
			return;
		const QString word = QString::fromUtf8(NppEdit::textRange(*page, start, end)).trimmed();
		if (word.isEmpty())
			return;
		const int choice = _preferences.value(NppEditExtras::searchChoiceKey(), 2).toInt();
		const QString custom = _preferences.value(NppEditExtras::searchCustomKey()).toString();
		NppAbout::openUrl(NppEditExtras::searchUrl(choice, custom, word));
	});
	// Change Search Engine opens the preferences dialog on the Search Engine page.
	onCommand(IDM_EDIT_CHANGESEARCHENGINE, [this] {
		_preferencePage = 11; // "Search Engine" in the category list below
		if (auto *action = _menus.activate(IDM_SETTING_PREFERENCE))
			action->trigger();
	});
	for (int id : {IDM_EDIT_MULTISELECTALL, IDM_EDIT_MULTISELECTALLMATCHCASE, IDM_EDIT_MULTISELECTALLWHOLEWORD,
			IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD, IDM_EDIT_MULTISELECTNEXT, IDM_EDIT_MULTISELECTNEXTMATCHCASE,
			IDM_EDIT_MULTISELECTNEXTWHOLEWORD, IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD,
			IDM_EDIT_MULTISELECTUNDO, IDM_EDIT_MULTISELECTSSKIP})
		onCommand(id, [this, id] {
			auto *page = currentDocument();
			if (!page)
				return;
			static int multiSelectFlag = 0;
			const auto flagOf = [](int command) -> int {
				switch (command)
				{
					case IDM_EDIT_MULTISELECTALLMATCHCASE:
					case IDM_EDIT_MULTISELECTNEXTMATCHCASE: return SCFIND_MATCHCASE;
					case IDM_EDIT_MULTISELECTALLWHOLEWORD:
					case IDM_EDIT_MULTISELECTNEXTWHOLEWORD: return SCFIND_WHOLEWORD;
					case IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD:
					case IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD: return SCFIND_MATCHCASE | SCFIND_WHOLEWORD;
				}
				return 0;
			};
			switch (id)
			{
				case IDM_EDIT_MULTISELECTALL:
				case IDM_EDIT_MULTISELECTALLMATCHCASE:
				case IDM_EDIT_MULTISELECTALLWHOLEWORD:
				case IDM_EDIT_MULTISELECTALLMATCHCASEWHOLEWORD:
				{
					multiSelectFlag = flagOf(id);
					// Not hasSelection(): with multi-selection active and an empty main
					// selection MULTIPLESELECTADDEACH loops forever upstream.
					if (page->send(SCI_GETSELECTIONSTART) == page->send(SCI_GETSELECTIONEND))
					{
						const qint64 caret = page->send(SCI_GETCURRENTPOS);
						const qint64 start = page->send(SCI_WORDSTARTPOSITION, caret, 1);
						const qint64 end = page->send(SCI_WORDENDPOSITION, caret, 1);
						if (start != end)
						{
							page->send(SCI_SETSELECTIONSTART, start);
							page->send(SCI_SETSELECTIONEND, end);
						}
					}
					page->send(SCI_TARGETWHOLEDOCUMENT);
					page->send(SCI_SETSEARCHFLAGS, multiSelectFlag);
					page->send(SCI_MULTIPLESELECTADDEACH);
					break;
				}
				case IDM_EDIT_MULTISELECTNEXT:
				case IDM_EDIT_MULTISELECTNEXTMATCHCASE:
				case IDM_EDIT_MULTISELECTNEXTWHOLEWORD:
				case IDM_EDIT_MULTISELECTNEXTMATCHCASEWHOLEWORD:
					multiSelectFlag = flagOf(id);
					page->send(SCI_TARGETWHOLEDOCUMENT);
					page->send(SCI_SETSEARCHFLAGS, multiSelectFlag);
					page->send(SCI_MULTIPLESELECTADDNEXT);
					break;
				case IDM_EDIT_MULTISELECTUNDO:
				{
					const qint64 n = page->send(SCI_GETSELECTIONS);
					if (n > 0)
						page->send(SCI_DROPSELECTIONN, n - 1);
					break;
				}
				case IDM_EDIT_MULTISELECTSSKIP:
				{
					page->send(SCI_TARGETWHOLEDOCUMENT);
					page->send(SCI_SETSEARCHFLAGS, multiSelectFlag); // the last used flag, like upstream
					page->send(SCI_MULTIPLESELECTADDNEXT);
					const qint64 n = page->send(SCI_GETSELECTIONS);
					if (n > 1)
						page->send(SCI_DROPSELECTIONN, n - 2);
					break;
				}
			}
		});
	for (int id : {IDM_TOOL_MD5_GENERATE, IDM_TOOL_SHA1_GENERATE, IDM_TOOL_SHA256_GENERATE, IDM_TOOL_SHA512_GENERATE})
		onCommand(id, [this, id] {
			auto algorithm = NppHash::Algorithm::Md5;
			if (id == IDM_TOOL_SHA1_GENERATE) algorithm = NppHash::Algorithm::Sha1;
			else if (id == IDM_TOOL_SHA256_GENERATE) algorithm = NppHash::Algorithm::Sha256;
			else if (id == IDM_TOOL_SHA512_GENERATE) algorithm = NppHash::Algorithm::Sha512;
			auto &dialog = _hashTextDialogs[id];
			if (!dialog)
				dialog = new NppHash::HashFromTextDialog(this, algorithm);
			dialog->show();
			dialog->raise();
			dialog->activateWindow();
		});
	for (int id : {IDM_TOOL_MD5_GENERATEFROMFILE, IDM_TOOL_SHA1_GENERATEFROMFILE,
			IDM_TOOL_SHA256_GENERATEFROMFILE, IDM_TOOL_SHA512_GENERATEFROMFILE})
		onCommand(id, [this, id] {
			auto algorithm = NppHash::Algorithm::Md5;
			if (id == IDM_TOOL_SHA1_GENERATEFROMFILE) algorithm = NppHash::Algorithm::Sha1;
			else if (id == IDM_TOOL_SHA256_GENERATEFROMFILE) algorithm = NppHash::Algorithm::Sha256;
			else if (id == IDM_TOOL_SHA512_GENERATEFROMFILE) algorithm = NppHash::Algorithm::Sha512;
			auto &dialog = _hashFilesDialogs[id];
			if (!dialog)
				dialog = new NppHash::HashFromFilesDialog(this, algorithm);
			dialog->show();
			dialog->raise();
			dialog->activateWindow();
		});
	for (int id : {IDM_TOOL_MD5_GENERATEINTOCLIPBOARD, IDM_TOOL_SHA1_GENERATEINTOCLIPBOARD,
			IDM_TOOL_SHA256_GENERATEINTOCLIPBOARD, IDM_TOOL_SHA512_GENERATEINTOCLIPBOARD})
		onCommand(id, [this, id] {
			auto algorithm = NppHash::Algorithm::Md5;
			if (id == IDM_TOOL_SHA1_GENERATEINTOCLIPBOARD) algorithm = NppHash::Algorithm::Sha1;
			else if (id == IDM_TOOL_SHA256_GENERATEINTOCLIPBOARD) algorithm = NppHash::Algorithm::Sha256;
			else if (id == IDM_TOOL_SHA512_GENERATEINTOCLIPBOARD) algorithm = NppHash::Algorithm::Sha512;
			NppHash::selectionIntoClipboard(*currentDocument(), algorithm);
		});
	onCommand(IDM_FILE_PRINT, [this] {
		if (auto *page = currentDocument())
			NppPrint::printWithDialog(this, *page, _preferences, printFilePath(page));
	});
	onCommand(IDM_FILE_PRINTNOW, [this] {
		if (auto *page = currentDocument())
		{
			// Upstream PRINTNOW silently does nothing when the system has no
			// default printer; guard against Qt falling back to a pdf file.
			const QPrinterInfo info = QPrinterInfo::defaultPrinter();
			if (info.isNull())
				return;
			QPrinter printer(info, QPrinter::HighResolution);
			NppPrint::printNow(*page, printer, NppPrint::Settings::load(_preferences), printFilePath(page));
		}
	});
	// The four upstream link slots keep their positions and ids; every one now
	// leads to the Кусьпад++ project: home is the repository itself, the project
	// page slot carries the port documentation, the manual slot the bug report
	// form, and the forum slot the Issues section because Discussions are off.
	for (const auto &[id, url] : {std::pair<int, const char *>{IDM_HOMESWEETHOME, NppAbout::portHomeUrl},
			{IDM_PROJECTPAGE, NppAbout::portDocsUrl}, {IDM_ONLINEDOCUMENT, NppAbout::portReportUrl},
			{IDM_FORUM, NppAbout::portIssuesUrl}})
		onCommand(id, [url] { NppAbout::openUrl(QLatin1String(url)); });
	onCommand(IDM_CMDLINEARGUMENTS, [this] {
		if (!_cmdLineArgsDialog)
			_cmdLineArgsDialog = new NppAbout::CmdLineArgsDialog(this);
		_cmdLineArgsDialog->show();
		_cmdLineArgsDialog->raise();
		_cmdLineArgsDialog->activateWindow();
	});
	onCommand(IDM_DEBUGINFO, [this] {
		if (!_debugInfoDialog)
			_debugInfoDialog = new NppAbout::DebugInfoDialog(this);
		_debugInfoDialog->show();
		_debugInfoDialog->raise();
		_debugInfoDialog->activateWindow();
	});
	onCommand(IDM_ABOUT, [this] {
		// Upstream compares the exact selection case-insensitively with the quoter
		// names; a match starts the quote typing, otherwise the About dialog opens.
		auto *page = currentDocument();
		if (page && page->send(SCI_GETSELECTIONS) == 1)
		{
			const auto start = page->send(SCI_GETSELECTIONSTART);
			const auto end = page->send(SCI_GETSELECTIONEND);
			if (end > start)
			{
				QByteArray bytes(end - start + 1, '\0');
				page->send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(bytes.data()));
				bytes.truncate(qstrlen(bytes.constData()));
				const int index = NppAbout::quoteIndexFromSelection(QString::fromUtf8(bytes));
				if (index == -2)
					return; // "Get them all!!!": upstream showAllQuotes() is an empty body.
				if (index >= 0)
				{
					// Upstream types the quote into a fresh document character by
					// character; the port reproduces the resulting document content
					// as a single undoable insertion without the animation.
					if (!NppAbout::easterEggsDisabled())
					{
						addDocument(Source::Untitled);
						if (auto *fresh = currentDocument())
						{
							const QByteArray quote(NppAbout::quoteText(index));
							fresh->send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>(quote.constData()));
						}
					}
					return;
				}
			}
		}
		if (!_aboutDialog)
			_aboutDialog = new NppAbout::AboutDialog(this, IDM_ABOUT);
		_aboutDialog->show();
		_aboutDialog->raise();
		_aboutDialog->activateWindow();
	});
	for (int id : {IDM_EDIT_FULLPATHTOCLIP, IDM_EDIT_FILENAMETOCLIP, IDM_EDIT_CURRENTDIRTOCLIP})
		onCommand(id, [this, id] {
			const auto *page = currentDocument();
			QString name = page->name();
			if (id == IDM_EDIT_FULLPATHTOCLIP && !page->doc->path.isEmpty())
				name = page->doc->path;
			else if (id == IDM_EDIT_CURRENTDIRTOCLIP)
				name = QFileInfo(page->doc->path).absolutePath();
			QApplication::clipboard()->setText(name);
		});
	connect(QApplication::clipboard(), &QClipboard::dataChanged, this, &PreviewWindow::updateEditActions);
	connect(qobject_cast<QMenu *>(_menus.command(IDM_EDIT_UNDO)->parent()), &QMenu::aboutToShow, this, &PreviewWindow::updateEditActions);
}

void PreviewWindow::applyMarginsTo(DocumentPage &page)
{
	// One view of one document: the whole Margins/Border/Edge state. In
	// distraction free mode the padding part is the divided width of the
	// original getDistractionFreePadding, composed with the border inset.
	NppMargins::applyToEditor(page, _preferences, page.doc->language, _special.distractionFree, page.width(), page.lineWidthFeedback);
	// enableCommand of the original broadcast: the change-history navigation
	// and clear commands follow the effectively applied history state — never
	// the deferred wish of the dialog.
	const bool historyLive = NppMargins::chEffectiveFlags(_preferences) != SC_CHANGE_HISTORY_DISABLED;
	for (int id : {IDM_SEARCH_CHANGED_PREV, IDM_SEARCH_CHANGED_NEXT, IDM_SEARCH_CLEAR_CHANGE_HISTORY})
		_menus.command(id)->setEnabled(historyLive);
}

void PreviewWindow::restructureLanguageMenu()
{
	auto *text = _menus.command(IDM_LANG_TEXT);
	auto *menu = text ? qobject_cast<QMenu *>(text->parentWidget()) : nullptr;
	if (!menu)
		menu = text ? qobject_cast<QMenu *>(text->parent()) : nullptr;
	if (!menu)
		return;
	const auto excludedIds = NppLanguageMenu::excluded(_preferences);
	NppLanguageMenu::restructure(menu, [this](int id) { return _menus.command(id); },
		_languageMenuCompactSession, excludedIds, _languageLetterGroups);
}

void PreviewWindow::moveLanguageInMenu(int command, bool nowExcluded)
{
	auto *text = _menus.command(IDM_LANG_TEXT);
	auto *menu = text ? qobject_cast<QMenu *>(text->parent()) : nullptr;
	if (!menu)
		return;
	auto *action = _menus.command(command);
	if (!action)
		return;
	if (nowExcluded)
		NppLanguageMenu::detachLanguage(menu, action, _languageMenuCompactSession, _languageLetterGroups);
	else
		NppLanguageMenu::insertRestored(menu, action, NppLanguageMenu::itemName(action), _languageMenuCompactSession, _languageLetterGroups);
}

void PreviewWindow::applySqlBackslashToAll()
{
	// NPPM_INTERNAL_SQLBACKSLASHESCAPE of the original: every open SQL buffer
	// of both views gets the property — clones share the document but each
	// view owns its lexer state. The original re-runs defineDocType for the
	// visible buffer so the restyle is immediate rather than waiting for a
	// repaint; SCI_COLOURISE is the direct equivalent here.
	const bool on = NppLanguageMenu::sqlBackslashEscape(_preferences);
	for (auto *page : allPages()) {
		if (page->doc->language == IDM_LANG_SQL) {
			page->sends(SCI_SETPROPERTY, reinterpret_cast<uintptr_t>("sql.backslash.escapes"), on ? "1" : "0");
			page->send(SCI_COLOURISE, 0, -1);
		}
	}
}

void PreviewWindow::applyMarginsToAll()
{
	// The NPPM_INTERNAL_* broadcasts of the original dialog: every open editor
	// of both views — clones share the document state and get their own view
	// margins — then every editor is repainted with the new strips.
	for (auto *page : allPages())
		applyMarginsTo(*page);
}

void PreviewWindow::applyReadOnly(DocumentPage *page)
{
	// SCI_SETREADONLY belongs to the Scintilla document shared by both views.
	const bool readOnly = page->doc->unavailable || page->doc->monitoring || page->doc->userReadOnly || page->doc->diskReadOnly;
	if (readOnly && !page->send(SCI_GETREADONLY))
	{
		// The base inputMethodEvent returns on the read-only check before its
		// TentativeUndo, so a composition interrupted by the toggle (digits of
		// Ctrl+Shift+U still sitting in the document) would be frozen into the
		// text for good. An empty input-method event is the standard way to
		// roll the tentative text back while the document is still writable —
		// without one it is a plain no-op, so this never rewrites the user's
		// edits or the selection. The write protection itself is not bypassed:
		// nothing is inserted, the composition is simply cancelled in time.
		// The Scintilla document is shared by the clones, one event suffices.
		QInputMethodEvent finish(QString(), {});
		QApplication::sendEvent(page, &finish);
	}
	page->send(SCI_SETREADONLY, readOnly);
	updateCaption(page, page->isDirty());
	auto *active = currentDocument();
	if (active && active->doc == page->doc)
	{
		updateReadOnlyActions(active);
		updateEditActions();
	}
}

void PreviewWindow::setUserReadOnly(DocumentPage *page, bool enabled)
{
	if (page->doc->unavailable || page->doc->monitoring || page->doc->userReadOnly == enabled)
		return;
	page->doc->userReadOnly = enabled;
	applyReadOnly(page);
	queueSnapshot();
}

void PreviewWindow::setDiskReadOnly(DocumentPage *page, bool enabled)
{
	// Reload installs a new Scintilla document, including when its permissions remain the same.
	if (page->doc->diskReadOnly == enabled && bool(page->send(SCI_GETREADONLY)) == (enabled || page->doc->unavailable || page->doc->userReadOnly || page->doc->monitoring))
		return;
	page->doc->diskReadOnly = enabled;
	applyReadOnly(page);
}

void PreviewWindow::toggleSystemReadOnly()
{
	auto *page = currentDocument();
	if (!page || page->doc->source != Source::File || page->doc->unavailable || page->doc->path.isEmpty())
		return;
	auto &doc = *page->doc;
	const auto documentIdentity = NppSystemReadOnly::identityFromStamp(doc.diskStamp);
	auto result = NppSystemReadOnly::toggle(doc.path, documentIdentity,
		doc.rememberSystemWriteBits ? doc.systemWriteIdentity : QString(),
		doc.rememberSystemWriteBits ? doc.systemWriteState : QString(), doc.rememberedSystemWriteBits);
	if (!result.ok)
	{
		const auto disk = NppFileStatus::inspect(doc.path);
		if (disk.state != NppFileStatus::State::Inaccessible)
			setDiskReadOnly(page, disk.readOnly);
		updateReadOnlyActions(page);
		QString reason;
		if (result.identityChanged)
			reason = NppUiLanguage::port("file.system-readonly-replaced");
		else if (result.missing)
			reason = NppUiLanguage::port("io.file-not-found");
		else
		{
			QString systemError;
			if (result.error == EACCES || result.error == EPERM)
				systemError = NppUiLanguage::port("file.system-readonly-access-denied");
			else if (result.error == EROFS)
				systemError = NppUiLanguage::port("file.system-readonly-rofs");
			else
				systemError = QString::fromLocal8Bit(std::strerror(result.error));
			reason = NppUiLanguage::port("file.system-readonly-failed").arg(systemError);
		}
		showFileError(NppUiLanguage::message("NoAdminRight2ChangeReadOnlyFileAttribute", "title"), reason, doc.path);
		return;
	}

	doc.rememberSystemWriteBits = result.rememberValid;
	doc.rememberedSystemWriteBits = result.rememberedWriteBits;
	doc.systemWriteIdentity = result.rememberValid ? result.identity : QString();
	doc.systemWriteState = result.rememberValid ? result.memoryState : QString();
	const auto disk = NppFileStatus::inspect(doc.path);
	setDiskReadOnly(page, disk.state == NppFileStatus::State::Present ? disk.readOnly : !(result.permissions & NppSystemReadOnly::writeMask));
	updateReadOnlyActions(page);
}

void PreviewWindow::addEncodingMenu()
{
	auto *choices = new QActionGroup(this);
	auto bind = [this, choices](int id, int value, bool convert) {
		if (value < 0)
			return;
		const auto encoding = static_cast<Encoding>(value);
		const bool ansi = id == IDM_FORMAT_ANSI || id == IDM_FORMAT_CONV2_ANSI;
		auto *item = onCommand(id, [this, encoding, convert, ansi] {
			changeEncoding(encoding, convert, ansi);
			if (auto *page = currentDocument())
				updateActiveInfo(page);
		});
		if (!convert)
		{
			item->setCheckable(true);
			choices->addAction(item);
			_encodingChoices.append({item, encoding});
		}
	};
	for (auto [select, convert, value] : {std::tuple{IDM_FORMAT_ANSI, IDM_FORMAT_CONV2_ANSI, NppEncodings::systemAnsi()},
		std::tuple{IDM_FORMAT_AS_UTF_8, IDM_FORMAT_CONV2_AS_UTF_8, 0}, std::tuple{IDM_FORMAT_UTF_8, IDM_FORMAT_CONV2_UTF_8, 1},
		std::tuple{IDM_FORMAT_UTF_16LE, IDM_FORMAT_CONV2_UTF_16LE, 2}, std::tuple{IDM_FORMAT_UTF_16BE, IDM_FORMAT_CONV2_UTF_16BE, 3}})
	{
		bind(select, value, false);
		bind(convert, value, true);
	}
	for (const auto &entry : NppEncodings::entries)
		bind(entry.command, entry.page, false);
}

void PreviewWindow::changeEncoding(Encoding target, bool convert, bool ansi)
{
	auto *page = currentDocument();
	auto &doc = *page->doc;
	const bool same = doc.info.encoding == target && doc.ansiMode == ansi;
	const bool regional = static_cast<unsigned>(target) > 3 || static_cast<unsigned>(doc.info.encoding) > 3;
	const bool empty = page->isUnchangedEmptyDraft();
	if (!convert && regional && !empty)
	{
		const bool dirty = page->isDirty();
		if (dirty || page->send(SCI_CANUNDO))
		{
			const char *key = dirty ? "SaveCurrentModifWarning" : "LoseUndoAbilityWarning";
			QMessageBox warning(QMessageBox::Warning, NppUiLanguage::message(key, "title"), NppUiLanguage::message(key, "message"),
				QMessageBox::Yes | QMessageBox::No, this);
			warning.setInformativeText(page->name());
			if (!confirmFileChange(warning) || (dirty && !saveDocument(page)))
				return;
		}
		if (doc.source != Source::File && !saveAs(page))
			return;
		if (reloadDocument(page, NppFileStatus::inspect(doc.path), ReloadMode::KeepPosition, nullptr, static_cast<int>(target)))
			doc.ansiMode = ansi && doc.info.encoding == target;
		return;
	}
	if (same)
		return;
	doc.info.encoding = target;
	doc.ansiMode = ansi;
	if (empty && !convert)
		doc.savedEncoding = target;
	updateCaption(page, page->isDirty());
	queueSnapshot();
}

void PreviewWindow::updateReadOnlyActions(DocumentPage *page)
{
	const bool available = !page->doc->unavailable;
	const bool writable = available && !page->send(SCI_GETREADONLY);
	const bool monitored = page->doc->monitoring;
	for (const auto &[action, encoding] : _encodingChoices)
	{
		const bool ansi = action->data().toInt() == IDM_FORMAT_ANSI;
		action->setChecked(page->doc->info.encoding == encoding && page->doc->ansiMode == ansi);
		const bool rereads = static_cast<unsigned>(page->doc->info.encoding) > 3 || static_cast<unsigned>(encoding) > 3;
		action->setEnabled(available && !monitored && (writable || (rereads && !page->isDirty() && page->doc->source == Source::File)));
	}
	_menus.command(IDM_FORMAT_CONV2_ANSI)->setEnabled(writable && NppEncodings::systemAnsi() >= 0
		&& static_cast<unsigned>(page->doc->info.encoding) <= 3);
	auto *monitor = _menus.command(IDM_VIEW_MONITORING);
	monitor->setEnabled(available && page->doc->source == Source::File);
	monitor->setChecked(monitored);
	auto *userReadOnly = _menus.command(IDM_EDIT_TOGGLEREADONLY);
	userReadOnly->setEnabled(available && !monitored && !page->doc->diskReadOnly);
	userReadOnly->setChecked(monitored || page->doc->userReadOnly);
	for (int id : {IDM_EDIT_SETREADONLYFORALLDOCS, IDM_EDIT_CLEARREADONLYFORALLDOCS})
		_menus.command(id)->setEnabled(available && !monitored);
	auto *systemReadOnly = _menus.command(IDM_EDIT_TOGGLESYSTEMREADONLY);
	systemReadOnly->setEnabled(available && page->doc->source == Source::File);
	systemReadOnly->setChecked(available && page->doc->source == Source::File && page->doc->diskReadOnly);
	for (int id : {IDM_VIEW_GOTO_ANOTHER_VIEW, IDM_VIEW_CLONE_TO_ANOTHER_VIEW, IDM_EDIT_COLUMNMODE})
		_menus.command(id)->setEnabled(available);
	// Notepad_plus.cpp:2826-2827 verbatim: both instance commands are off for
	// a dirty, untitled or inaccessible buffer — a clean named document only,
	// so closing it here can never lose a single unsaved byte.
	const bool transferable = available && !page->isDirty() && page->doc->source == Source::File;
	for (int id : {IDM_VIEW_GOTO_NEW_INSTANCE, IDM_VIEW_LOAD_IN_NEW_INSTANCE})
		_menus.command(id)->setEnabled(transferable);
	// The browser commands open the file as it exists on disk; the original
	// enables them whenever the file exists there, unsaved edits or not.
	const bool onDisk = page->doc->source == Source::File && QFileInfo::exists(page->doc->path);
	for (int id : {IDM_VIEW_IN_FIREFOX, IDM_VIEW_IN_CHROME, IDM_VIEW_IN_EDGE, IDM_VIEW_IN_IE})
		_menus.command(id)->setEnabled(onDisk);
	for (int id : NppEdit::commandIds)
		_menus.command(id)->setEnabled(writable);
	for (int id : NppLineSort::commandIds)
		_menus.command(id)->setEnabled(writable);
	for (int id : NppBlankOps::commandIds)
		_menus.command(id)->setEnabled(writable);
	for (int id : NppComments::commandIds)
		_menus.command(id)->setEnabled(writable);
	for (int id : {IDM_EDIT_CUT, IDM_EDIT_DELETE, IDM_EDIT_SORTLINES_LOCALE_ASCENDING, IDM_EDIT_SORTLINES_LOCALE_DESCENDING, IDM_FORMAT_TODOS, IDM_FORMAT_TOUNIX, IDM_FORMAT_TOMAC,
		IDM_FORMAT_CONV2_AS_UTF_8, IDM_FORMAT_CONV2_UTF_8, IDM_FORMAT_CONV2_UTF_16LE, IDM_FORMAT_CONV2_UTF_16BE})
		_menus.command(id)->setEnabled(writable);
}

void PreviewWindow::updateEditActions()
{
	auto *page = currentDocument();
	if (!page)
		return;
	const int pending = _beginEnd[_tabs == _views[1]].command;
	for (int id : {IDM_EDIT_BEGINENDSELECT, IDM_EDIT_BEGINENDSELECT_COLUMNMODE})
	{
		auto *item = _menus.command(id);
		item->setChecked(pending == id);
		item->setEnabled(!pending || pending == id);
	}
	updateUndoActions(page);
	// enableCommand of the original: without the Copy/Cut Line preference the
	// commands follow the selection; with it they are unconditionally usable.
	const bool lineCopyCut = NppEditing::lineCopyCutWithoutSelection(_preferences);
	const bool selected = !page->send(SCI_GETSELECTIONEMPTY);
	_menus.command(IDM_EDIT_CUT)->setEnabled(lineCopyCut || selected);
	_menus.command(IDM_EDIT_COPY)->setEnabled(lineCopyCut || selected);
	_menus.command(IDM_EDIT_PASTE)->setEnabled(page->send(SCI_CANPASTE));
	_menus.command(IDM_EDIT_CURRENTDIRTOCLIP)->setEnabled(!page->doc->path.isEmpty());
}

void PreviewWindow::updateUndoActions(const DocumentPage *page)
{
	const bool writable = !page->send(SCI_GETREADONLY);
	_menus.command(IDM_EDIT_UNDO)->setEnabled(writable && page->send(SCI_CANUNDO));
	_menus.command(IDM_EDIT_REDO)->setEnabled(writable && page->send(SCI_CANREDO));
}

void PreviewWindow::setViewZoom(DocumentTabs *view, int zoom)
{
	const int index = view == _views[1];
	if (_zoom[index] == zoom)
		return;
	_zoom[index] = zoom;
	_preferences.setValue(index ? "View/Zoom2" : "View/Zoom", zoom);
	for (int i = 0; i < view->count(); ++i)
	{
		auto *page = static_cast<DocumentPage *>(view->widget(i));
		if (page->send(SCI_GETZOOM) != zoom)
			page->send(SCI_SETZOOM, zoom);
	}
}

void PreviewWindow::queueDocumentListRefresh()
{
	if (_documentList && _documentList->isVisible() && !_documentListRefresh.isActive())
		_documentListRefresh.start();
}

void PreviewWindow::refreshDocumentList()
{
	QList<DocumentList::Entry> entries;
	for (int group = 0; group < 2; ++group)
	{
		const auto *view = _views[group];
		const auto *bar = view->tabBar();
		for (int i = 0; i < view->count(); ++i)
			if (auto *page = static_cast<DocumentPage *>(view->widget(i)))
				entries.append({page, group, page->name(), page->doc->path, view->tabIcon(i),
					TabColours::background(*bar, TabColours::colourId(*bar, i))});
	}
	_documentList->refresh(entries, currentDocument());
}

void PreviewWindow::addDocumentListPanel()
{
	_documentList = new DocumentList(this, _preferences,
		[this](QWidget *page) { activatePage(static_cast<DocumentPage *>(page)); },
		[this](const QList<QWidget *> &rows) {
			QList<DocumentPage *> targets;
			for (auto *row : rows)
			{
				auto *page = static_cast<DocumentPage *>(row);
				if (tabsFor(page))
					targets.append(page);
			}
			if (targets.isEmpty() || (targets.size() == 1 && targets.first()->isReplaceableDraft() && allPages().size() == 1))
				return;
			closePages(targets, false);
		},
		[this](QWidget *row, const QPoint &at) {
			auto *page = static_cast<DocumentPage *>(row);
			if (auto *view = tabsFor(page))
			{
				activatePage(page);
				view->findChild<QMenu *>("tabContext")->popup(at);
			}
		},
		[this] { addDocument(Source::Untitled); });
	addDockWidget(Qt::LeftDockWidgetArea, _documentList);
	_documentList->hide();
	_documentListRefresh.setSingleShot(true);
	connect(&_documentListRefresh, &QTimer::timeout, this, &PreviewWindow::refreshDocumentList);
	connect(_documentList, &QDockWidget::visibilityChanged, this, [this](bool visible) {
		if (visible)
			refreshDocumentList();
	});
	auto *toggle = onCommand(IDM_VIEW_DOCLIST, [this](bool checked) {
		_documentList->setVisible(checked);
		if (checked)
			_documentList->raise();
	});
	toggle->setCheckable(true);
	connect(_documentList->toggleViewAction(), &QAction::toggled, toggle, &QAction::setChecked);
	// Upstream exposes this separate focus command in the shortcut mapper, with no default binding.
	auto *focus = new QAction(NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", IDM_VIEW_SWITCHTO_DOCLIST), this);
	focus->setData(IDM_VIEW_SWITCHTO_DOCLIST);
	addAction(focus);
	connect(focus, &QAction::triggered, _documentList, &DocumentList::focusList);
}

void PreviewWindow::addWorkspacePanel()
{
	_workspace = new WorkspacePanel(this, [this](const QString &path) { openPaths({path}); }, [this] {
		const auto *page = currentDocument();
		return page && page->doc->source == Source::File ? page->doc->path : QString();
	}, [this](const QString &directory) { showFindFiles(directory); });
	_workspace->tree()->setAllowSymlinks(_preferences.value(workspaceSymlinks, false).toBool());
	addDockWidget(Qt::LeftDockWidgetArea, _workspace);
	_workspace->hide();
	connect(_workspace, &QDockWidget::visibilityChanged, this, [this](bool shown) {
		if (shown)
			loadWorkspaceState();
	});
	auto *toggle = onCommand(IDM_VIEW_FILEBROWSER, [this](bool checked) {
		if (checked)
			_workspace->focusTree();
		else
			_workspace->hide();
	});
	toggle->setCheckable(true);
	connect(_workspace->toggleViewAction(), &QAction::toggled, toggle, &QAction::setChecked);
	auto *focus = new QAction(NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", IDM_VIEW_SWITCHTO_FILEBROWSER), this);
	focus->setData(IDM_VIEW_SWITCHTO_FILEBROWSER);
	addAction(focus);
	connect(focus, &QAction::triggered, _workspace, &WorkspacePanel::focusTree);
	onCommand(IDM_FILE_OPENFOLDERASWORKSPACE, [this] {
		loadWorkspaceState();
		_workspace->chooseRoot();
	});
	onCommand(IDM_FILE_CONTAININGFOLDERASWORKSPACE, [this] {
		const auto *page = currentDocument();
		if (!page || page->doc->source != Source::File || !QFileInfo(page->doc->path).isFile())
			return;
		const QString path = page->doc->path;
		openWorkspace({QFileInfo(path).absolutePath()}, false);
		_workspace->tree()->selectPath(path);
	});
}

void PreviewWindow::addProjectPanels()
{
	for (int i = 0; i < 3; ++i)
	{
		auto *panel = new ProjectPanel(this, i, [this](const QString &path) { openPaths({path}); }, [this](unsigned panels) {
			if (_findDialog && currentDocument())
				_findDialog->showProjects(panels, textForFindWithSettings(*currentDocument(), _preferences));
		}, [this] { return _preferences.value(workspaceFileExtension).toString(); },
			[this] { return initialDir(); }, [this](const QString &dir) { rememberUsedDir(dir); });
		_projects[i] = panel;
		addDockWidget(Qt::LeftDockWidgetArea, panel);
		panel->hide();
		const auto path = _preferences.value(QStringLiteral("Panels/Project%1/Workspace").arg(i + 1)).toString();
		if (!path.isEmpty())
			panel->openWorkspace(path, true);
		const int command = IDM_VIEW_PROJECT_PANEL_1 + i;
		auto *toggle = onCommand(command, [this, i, command](bool checked) {
			auto *panel = _projects[i];
			if (checked)
				panel->focusTree();
			else if (panel->checkIfNeedSave())
				panel->hide();
			else if (auto *action = _menus.command(command))
			{
				QSignalBlocker blocker(action);
				action->setChecked(true);
			}
		});
		toggle->setCheckable(true);
		connect(panel, &QDockWidget::visibilityChanged, this, [this, toggle](bool shown) {
			QSignalBlocker blocker(toggle);
			toggle->setChecked(shown);
			if (_findDialog)
				_findDialog->projectPanelsChanged();
		});
		connect(panel->toggleViewAction(), &QAction::toggled, toggle, &QAction::setChecked);
		auto *focus = new QAction(NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", IDM_VIEW_SWITCHTO_PROJECT_PANEL_1 + i), this);
		focus->setData(IDM_VIEW_SWITCHTO_PROJECT_PANEL_1 + i);
		addAction(focus);
		connect(focus, &QAction::triggered, panel, &ProjectPanel::focusTree);
	}
	if (_findDialog)
		_findDialog->setProjectPanels([this](int index) {
			return index >= 0 && index < 3 && _projects[index] && !_projects[index]->isHidden();
		});
}

void PreviewWindow::addDocumentMapPanel()
{
	_documentMap = new DocumentMapPanel(this, [this]() -> ScintillaEditBase * {
		return currentDocument();
	}, [this] {
		const auto *page = currentDocument();
		return page ? page->doc->language : -1;
	});
	_documentMap->filesDropped = [this](const QStringList &paths) {
		dropPaths(paths);
	};
	addDockWidget(Qt::RightDockWidgetArea, _documentMap);
	_documentMap->hide();
	_mapSync.setSingleShot(true);
	_mapSync.setInterval(30);
	connect(&_mapSync, &QTimer::timeout, this, [this] {
		if (!_documentMap || _documentMap->isHidden())
			return;
		if (_mapNeedsReload || _documentMap->contractionDiffers())
		{
			_mapNeedsReload = false;
			_documentMap->reload();
		}
		else
			_documentMap->syncZone();
	});
	auto *toggle = onCommand(IDM_VIEW_DOC_MAP, [this](bool checked) {
		_documentMap->setVisible(checked);
		if (checked)
		{
			_documentMap->raise();
			queueMapReload();
		}
	});
	toggle->setCheckable(true);
	connect(_documentMap->toggleViewAction(), &QAction::toggled, toggle, &QAction::setChecked);
}

void PreviewWindow::addFunctionListPanel()
{
	// init() of the original panel: the user profile functionList directory
	// first, the installed one next to the executable as the fallback — both
	// layers feed the override map and the per-language parser files.
	const QString userDir = QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/functionList");
	const QString installedDir = QCoreApplication::applicationDirPath() + QStringLiteral("/functionList");
	_functionParsers = std::make_unique<NppFunctionList::ParsersManager>(userDir, installedDir);
	_functionList = new NppFunctionList::FunctionListPanel(this, _functionParsers.get(),
		[this]() -> ScintillaEditBase * { return currentDocument(); },
		[this] {
			const auto *page = currentDocument();
			return page ? Languages::langType(page->doc->language) : -1;
		},
		[this] {
			const auto *page = currentDocument();
			return page && NppUdl::isCommand(page->doc->language) ? Languages::label(page->doc->language) : QString();
		},
		[this] {
			const auto *page = currentDocument();
			return page && page->doc->source == Source::File ? page->doc->path : (page ? page->name() : QString());
		},
		[this] {
			const auto *page = currentDocument();
			return page ? page->name() : QString();
		},
		[this] {
			const auto *page = currentDocument();
			return page ? static_cast<unsigned>(page->doc->info.encoding) : 0u;
		});
	addDockWidget(Qt::RightDockWidgetArea, _functionList);
	_functionList->hide();
	connect(_functionList, &QDockWidget::visibilityChanged, this, [this](bool shown) {
		// DMN_SWITCHIN of the original docking layer.
		if (shown)
			_functionList->reload();
	});
	auto *toggle = onCommand(IDM_VIEW_FUNC_LIST, [this](bool checked) {
		_functionList->setVisible(checked);
		if (checked)
			_functionList->raise();
	});
	toggle->setCheckable(true);
	connect(_functionList->toggleViewAction(), &QAction::toggled, toggle, &QAction::setChecked);
	// 44108 of the original ShortcutMapper: focus the panel (and show it), no
	// default shortcut either.
	auto *focus = new QAction(NppUiLanguage::dialog("ShortcutMapper/MainCommandNames", IDM_VIEW_SWITCHTO_FUNC_LIST), this);
	focus->setData(IDM_VIEW_SWITCHTO_FUNC_LIST);
	addAction(focus);
	connect(focus, &QAction::triggered, _functionList, &NppFunctionList::FunctionListPanel::focusTree);
}

void PreviewWindow::queueFunctionListReload()
{
	if (_functionList && !_functionList->isHidden())
		_functionList->reload();
}

void PreviewWindow::queueMapSync()
{
	if (_documentMap && !_documentMap->isHidden())
		_mapSync.start();
}

void PreviewWindow::queueMapReload()
{
	if (_documentMap && !_documentMap->isHidden())
	{
		_mapNeedsReload = true;
		_mapSync.start();
	}
}

void PreviewWindow::openWorkspace(const QStringList &directories, bool replace)
{
	if (replace)
	{
		_workspaceLoaded = true;
		_workspace->tree()->clearRoots();
	}
	else
		loadWorkspaceState();
	_workspace->focusTree();
	for (const auto &directory : directories)
	{
		const QFileInfo folder(directory);
		if (folder.isDir())
			_workspace->addRoot(folder.absoluteFilePath());
	}
}

void PreviewWindow::loadWorkspaceState()
{
	if (std::exchange(_workspaceLoaded, true))
		return;
	QXmlStreamReader xml(_preferences.value(workspaceState).toByteArray());
	if (xml.readNextStartElement() && xml.qualifiedName() == QLatin1String("FileBrowser"))
	{
		const auto browser = NppSession::readBrowser(xml);
		if (!xml.hasError())
			_workspace->tree()->restore(browser);
	}
}

void PreviewWindow::saveProjectPanelSettings()
{
	for (int i = 0; i < 3; ++i)
		if (_projects[i])
			_preferences.setValue(QStringLiteral("Panels/Project%1/Workspace").arg(i + 1), _projects[i]->workspaceFilePath());
}

bool PreviewWindow::checkProjectPanels()
{
	for (auto *panel : _projects)
		if (panel && !panel->checkIfNeedSave())
			return false;
	return true;
}

void PreviewWindow::saveDockLayout()
{
	// The original's -nosession branch of createXmlTreeFromGUIParams copies
	// the existing DockingManager node verbatim: a temporary window must not
	// replace the stored layout with the hidden-by-default panels it showed.
	// Only when nothing was ever stored — the first-ever run of a fresh
	// profile — does the temporary window's own layout get written, which is
	// why a fresh portable that first runs -nosession with the map open shows
	// it at the first ordinary start as well.
	if (!(_temporaryWindow && _preferences.contains(QString::fromLatin1(dockLayout))))
		_preferences.setValue(dockLayout, saveState());
	if (_workspaceLoaded)
	{
		QByteArray data;
		QXmlStreamWriter xml(&data);
		NppSession::writeBrowser(xml, _workspace->tree()->state());
		if (!xml.hasError())
			_preferences.setValue(workspaceState, data);
	}
}

void PreviewWindow::showWithDockLayout(bool noSession)
{
	_temporaryWindow = noSession;
	const auto state = _preferences.value(dockLayout).toByteArray();
	if (!state.isEmpty() && restoreState(state))
	{
		// Results belong to the current search, not to a saved window layout.
		_results->hide();
		if (noSession)
		{
			if (!_preferences.value(keepDocumentList, false).toBool())
				_documentList->hide();
			if (!_preferences.value(keepClipboardHistory, false).toBool())
				_clipboardHistory->hide();
			if (!_preferences.value(keepCharacterPanel, false).toBool() && _characterPanel)
				_characterPanel->hide();
			if (!_preferences.value(keepFolderWorkspace, false).toBool())
				_workspace->hide();
			if (!_preferences.value(keepProjectPanels, false).toBool())
				for (auto *panel : _projects)
					if (panel)
						panel->hide();
			// IDM_VIEW_DOC_MAP joins the original list of Notepad_plus.cpp:
			// hidden in a temporary window unless its keep-state is on and the
			// stored layout has it visible (pdi._isVisible && showPanel — the
			// restored state above already supplies the visibility half).
			if (!_preferences.value(keepDocumentMap, false).toBool() && _documentMap)
				_documentMap->hide();
			// IDC_CHECK_FUNCLIST of the same original list — the historical
			// misspelling lives in the upstream config.xml key "fuctionList";
			// the port's own settings key carries the correct spelling.
			if (!_preferences.value(keepFunctionList, false).toBool() && _functionList)
				_functionList->hide();
		}
	}
	show();
}

void PreviewWindow::addViewMenu()
{
	for (int id : NppFolding::commandIds)
		onCommand(id, [this, id] {
		NppFolding::execute(*currentDocument(), id, NppEditing::foldToggleable(_preferences));
		// Folding changes the visible content without moving anything in the
		// width guard snapshot — re-arm it explicitly so the margin width
		// follows the fold in both directions.
		currentDocument()->lineWidthFeedback = NppMargins::LineWidthFeedback{};
		queueMapReload();
	});
	onCommand(IDM_VIEW_SUMMARY, &PreviewWindow::showSummary);
	onCommand(IDM_VIEW_MONITORING, [this] { toggleMonitoring(); })->setCheckable(true);
	_zoom = {_preferences.value("View/Zoom", 0).toInt(), _preferences.value("View/Zoom2", 0).toInt()};
	_syncZoom = _preferences.value("View/SyncZoom", false).toBool();
	auto *syncZoom = onCommand(IDM_VIEW_ZOOM_SYNC, [this](bool enabled) {
		_syncZoom = enabled;
		_preferences.setValue("View/SyncZoom", enabled);
		if (enabled && otherView(_tabs)->count())
		{
			// syncZoom() of the original applies the active zoom under the same
			// re-entrancy guard as SCN_ZOOM: the cascaded notification must not
			// immediately synchronise the same value back.
			_syncingZoom = true;
			setViewZoom(otherView(_tabs), currentDocument()->send(SCI_GETZOOM));
			_syncingZoom = false;
		}
	});
	syncZoom->setCheckable(true);
	syncZoom->setChecked(_syncZoom);
	for (auto [command, axis] : {std::pair{IDM_VIEW_SYNSCROLLV, Qt::Vertical}, std::pair{IDM_VIEW_SYNSCROLLH, Qt::Horizontal}})
	{
		auto *sync = onCommand(command, [this, axis](bool enabled) { _splitter->setScrollSync(axis, enabled); });
		sync->setCheckable(true);
		sync->setEnabled(false);
	}
	onCommand(IDM_VIEW_ZOOMIN, [this] { currentDocument()->send(SCI_ZOOMIN); });
	onCommand(IDM_VIEW_ZOOMOUT, [this] { currentDocument()->send(SCI_ZOOMOUT); });
	onCommand(IDM_VIEW_ZOOMRESTORE, [this] { currentDocument()->send(SCI_SETZOOM, 0); });
	onCommand(IDM_VIEW_WRAP, [this](bool checked) {
		setDocumentWrap(currentDocument(), checked);
		queueMapReload();
	})->setCheckable(true);
	onCommand(IDM_VIEW_HIDELINES, [this] { NppHiddenLines::hide(*currentDocument()); });
	auto *fullScreen = onCommand(IDM_VIEW_FULLSCREENTOGGLE, [this] {
		if (!_special.distractionFree)
			fullScreenToggle();
	});
	fullScreen->setCheckable(true);
	fullScreen->setShortcutContext(Qt::ApplicationShortcut);
	auto *alwaysOnTop = onCommand(IDM_VIEW_ALWAYSONTOP, [this](bool) {
		++_pinCommandGeneration;
		setAlwaysOnTop(!_alwaysOnTopDesired);
	});
	alwaysOnTop->setCheckable(true);
	// The real state lives in the compositor on both platforms: a window
	// pinned through the window manager's own menu must show as checked when
	// the menu opens, exactly like the original reading its own window style.
	if (auto *viewMenu = qobject_cast<QMenu *>(alwaysOnTop->parent()))
		connect(viewMenu, &QMenu::aboutToShow, this, [this, alwaysOnTop] {
			if (NppKwinAbove::waylandSession())
			{
				const int generation = _alwaysOnTopGeneration;
				QPointer<QAction> action(alwaysOnTop);
				NppKwinAbove::query(this, [this, action, generation](bool ok, bool above) {
					// A late answer must never overwrite newer truth: only the
					// generation the query started in may apply its result.
					if (ok && action && generation == _alwaysOnTopGeneration)
					{
						_alwaysOnTopConfirmed = above;
						_alwaysOnTopDesired = above;
						action->setChecked(above);
					}
				});
				return;
			}
			bool readable = false;
			const bool above = NppKwinAbove::X11::readAbove(xcb_window_t(winId()), readable);
			if (readable)
			{
				_alwaysOnTopConfirmed = above;
				_alwaysOnTopDesired = above;
				alwaysOnTop->setChecked(above);
			}
		});
	auto *postIt = onCommand(IDM_VIEW_POSTIT, [this] {
		if (!_special.distractionFree)
			postItToggle();
	});
	postIt->setShortcutContext(Qt::ApplicationShortcut);
	onCommand(IDM_EDIT_RTL, [this] { setTextDirection(true); })->setCheckable(true);
	onCommand(IDM_EDIT_LTR, [this] { setTextDirection(false); })->setCheckable(true);
	onCommand(IDM_VIEW_DISTRACTIONFREE, [this] {
		if ((_special.distractionFree && _special.fullScreen && _special.postIt) ||
			(!_special.distractionFree && !_special.fullScreen && !_special.postIt))
			distractionFreeToggle();
	})->setShortcutContext(Qt::ApplicationShortcut);
}

// --- View display modes: port of fullScreenToggle/postItToggle/ -------------
// --- distractionFreeToggle from Notepad_plus.cpp. What is hidden exactly: ---
// --- fullscreen hides the menu bar and the toolbars; post-it hides the tab ---
// --- bar, the status bar, menu and toolbars and forces always-on-top; -----
// --- distraction-free combines both and additionally collapses the second --
// --- view and every visible dock panel. Everything is recorded before being -
// --- hidden and restored exactly, including panels the user hid beforehand. -


void PreviewWindow::setAlwaysOnTop(bool enabled)
{
	// Every explicit command — the menu click, a mode entry or exit — starts
	// a new command generation: a late deferred restore or a stale callback
	// of any older generation must never overwrite this newer intent.
	++_pinCommandGeneration;
	applyPinTarget(enabled);
}

void PreviewWindow::applyPinTarget(bool enabled)
{
	auto *action = _menus.command(IDM_VIEW_ALWAYSONTOP);
	if (NppKwinAbove::waylandSession())
	{
		// xdg-shell has no always-on-top state at all: a Wayland client cannot
		// request keep-above, so the Qt flag would never reach the compositor.
		// KDE ships the toggle itself through its own KRunner backend of KWin
		// (kwin-runner-windows) — the same backend the system menu uses. That
		// action is a TOGGLE, so the absolute semantics requested here is
		// built on a freshly queried real state, never on a stale cache: the
		// intent target is recorded, and the serialized driver below queries
		// the actual keepAbove first, runs the toggle only when the real
		// state differs and verifies afterwards. Rapid repeated requests in
		// one direction collapse into the single target; requests in both
		// directions are applied in order because a finished operation
		// re-examines the current target.
		_alwaysOnTopDesired = enabled;
		// The QAction itself has already flipped visually before this handler
		// ran — nothing about the real window has changed yet, so the checkbox
		// is snapped back to the last confirmed state immediately rather than
		// left showing a wish for seconds. Only a compositor-verified answer
		// may move it again.
		action->setChecked(_alwaysOnTopConfirmed);
		applyWaylandPinTarget();
		return;
	}
	// X11: the truth is the _NET_WM_STATE_ABOVE atom of the real window — an
	// external pin through the window manager is honored exactly as the
	// original honors its own style bits. The EWMH add/remove client messages
	// are idempotent INTENTIONS: sending one is not applying it, and the
	// window manager itself serializes duplicates, so the logic converges
	// through the desired target — a rapid pair of opposite requests leaves
	// exactly one effective message of the final direction, and a repeated
	// request in the same direction adds nothing. The actual atom is read
	// back after the compositor had time to apply, never trusted in advance.
	// The comparison is against the REAL atom, never against the desired
	// cache: re-creating the window (frameless toggle) drops the compositor
	// state while the cache still believes the old truth, and an external pin
	// must be honored exactly as it is. Absolute idempotent add/remove intents
	// make duplicate requests in one direction free and opposite rapid
	// requests converge at the final direction through compositor ordering.
	_alwaysOnTopDesired = enabled;
	bool readable = false;
	const bool realNow = NppKwinAbove::X11::readAbove(xcb_window_t(winId()), readable);
	if (readable)
	{
		_alwaysOnTopConfirmed = realNow;
		// The add/remove client messages are absolute idempotent INTENTIONS,
		// so they are sent unconditionally: skipping the send because the atom
		// already reads as the target is wrong whenever an opposite intent is
		// still in flight — the compositor applies messages in order, and the
		// skipped reverse message is exactly the one that had to cancel it.
		// Duplicates in one direction cost nothing by the same idempotence.
		NppKwinAbove::X11::requestAbove(xcb_window_t(winId()), enabled);
		action->setChecked(enabled);
		QPointer<PreviewWindow> guard(this);
		QTimer::singleShot(300, this, [this, guard, enabled] {
			if (!guard || enabled != _alwaysOnTopDesired)
				return; // superseded by a newer intent or a dead window
			bool ok = false;
			const bool now = NppKwinAbove::X11::readAbove(xcb_window_t(winId()), ok);
			if (!ok)
				return;
			_alwaysOnTopConfirmed = now;
			if (now != enabled)
			{
				// The compositor did not apply the intent — one idempotent
				// repeat of the same direction, still without trusting it.
				NppKwinAbove::X11::requestAbove(xcb_window_t(winId()), enabled);
				return;
			}
			if (auto *a = _menus.command(IDM_VIEW_ALWAYSONTOP))
				a->setChecked(now);
		});
		return;
	}
	auto flags = windowFlags();
	const bool active = (flags & Qt::WindowStaysOnTopHint) != 0;
	if (active == enabled)
	{
		action->setChecked(enabled);
		return;
	}
	// Toggling a window flag re-creates the native window on most platforms:
	// Qt hides the widget, so it is shown again right away.
	setWindowFlag(Qt::WindowStaysOnTopHint, enabled);
	show();
	action->setChecked(enabled);
}

void PreviewWindow::applyWaylandPinTarget()
{
	if (!NppKwinAbove::waylandSession() || _alwaysOnTopPinBusy)
		return; // the running chain re-reads the target when it finishes
	_alwaysOnTopPinBusy = true;
	QPointer<PreviewWindow> guard(this);
	NppKwinAbove::query(this, [this, guard](bool ok, bool above) {
		if (!guard)
			return;
		if (!ok)
		{
			// No honest answer — the checkbox keeps the last confirmed state
			// and the target simply waits for the next explicit request.
			_alwaysOnTopPinBusy = false;
			if (auto *a = _menus.command(IDM_VIEW_ALWAYSONTOP))
				a->setChecked(_alwaysOnTopConfirmed);
			return;
		}
		_alwaysOnTopConfirmed = above;
		if (above == _alwaysOnTopDesired)
		{
			// Already there — including the case of an external pin that
			// must survive untouched: nothing is toggled at all.
			_alwaysOnTopPinBusy = false;
			if (auto *a = _menus.command(IDM_VIEW_ALWAYSONTOP))
				a->setChecked(above);
			return;
		}
		NppKwinAbove::toggle(this, [this, guard](bool ok2, bool after) {
			if (!guard)
				return;
			_alwaysOnTopPinBusy = false;
			if (ok2)
				_alwaysOnTopConfirmed = after;
			if (auto *a = _menus.command(IDM_VIEW_ALWAYSONTOP))
				a->setChecked(_alwaysOnTopConfirmed);
			// Convergence: while the operation ran the target may have moved
			// again — re-examine it exactly once per finished operation, so
			// rapid opposite requests end at the final direction and repeated
			// same-direction requests cost nothing. A failed toggle does not
			// loop: the next explicit request starts the chain again.
			if (ok2 && _alwaysOnTopConfirmed != _alwaysOnTopDesired)
				applyWaylandPinTarget();
		});
	});
}

void PreviewWindow::updateRestoreButton()
{
	const bool special = _special.fullScreen || _special.postIt || _special.distractionFree;
	if (!special)
	{
		if (_restoreButton)
			_restoreButton->hide();
		return;
	}
	if (!_restoreButton)
	{
		_restoreButton = new QToolButton(this);
		_restoreButton->setText(QStringLiteral("\u21a9"));
		auto tooltip = NppUiLanguage::port("viewmodes.restore-tooltip");
		const QString text = tooltip.isEmpty() ? QStringLiteral("Restore the normal view") : tooltip;
		_restoreButton->setToolTip(text);
		_restoreButton->setAccessibleName(text);
		_restoreButton->setAutoRaise(true);
		_restoreButton->setCursor(Qt::ArrowCursor);
		connect(_restoreButton, &QToolButton::clicked, this, &PreviewWindow::exitSpecialModes);
	}
	_restoreButton->adjustSize();
	const int x = width() - _restoreButton->width() - 4;
	_restoreButton->move(qMax(0, x), 2);
	_restoreButton->show();
	_restoreButton->raise();
}

void PreviewWindow::exitSpecialModes()
{
	// The guaranteed way back: one click leaves every special display mode,
	// however they were combined.
	if (_special.distractionFree)
		distractionFreeToggle();
	else
	{
		if (_special.postIt)
			postItToggle();
		if (_special.fullScreen)
			fullScreenToggle();
	}
}

void PreviewWindow::captureWindowSnapshot(decltype(_special.normalSnapshot) &snap)
{
	// The maximized state is captured apart from the rect: re-applying any
	// rect of a maximized window would overwrite the compositor's own memory
	// of the pre-maximize normal rect, and the next ordinary unmaximize would
	// land on the wrong geometry. A maximized window therefore contributes
	// only its state bit — the compositor itself keeps the normal rect it
	// already knows, exactly like in the plain unmaximize round trip that
	// never involves a display mode.
	snap.maximized = (windowState() & Qt::WindowMaximized) != 0;
	// normalGeometry() is tracked by Qt itself even while maximized — it is
	// the client rect the window had before the maximization, verified on the
	// live compositor. For a normal window it simply is the current geometry.
	snap.normalRect = normalGeometry();
	snap.valid = true;
	// A new transition supersedes every restoration pass still in flight:
	// the geometry it converges to belongs to the state being left now, not
	// to the one the older series was written from.
	++_restoreGeneration;
	_activeRestore.clear();
}

void PreviewWindow::restoreWindowSnapshot(decltype(_special.normalSnapshot) &snap)
{
	if (!snap.valid)
	{
		showNormal();
		return;
	}
	if (snap.maximized)
	{
		// State only — never a rect. The frameless round trip is skipped in
		// the fullscreen composition exactly so this window is never destroyed
		// mid-flight, the compositor's own memory of the normal rect is never
		// overwritten by the garbage geometries of a re-created window, and an
		// ordinary unmaximize afterwards returns exactly where the user
		// started — verified against the live compositor both ways.
		// Re-asserted through the full transition: after the fullscreen round
		// trip the toolkit can still believe the window already is maximized
		// and silently drop a bare showMaximized, so the state is explicitly
		// re-established out of the normal state.
		showNormal();
		showMaximized();
		return;
	}
	showNormal();
	// move() positions the FRAME of the window and resize() the client area —
	// measured on the live compositor. Applying one through the other is the
	// exact off-by-decoration shift the re-created window used to show.
	// The frame itself re-appears asynchronously after the frameless round
	// trip, so the placement converges through several late passes instead of
	// trusting the first instant. The series is not unconditional: it ends as
	// soon as the saved rect is confirmed achieved, it dies with a newer
	// transition or restoration, and a geometry change that matches nothing
	// the series itself applied — the user dragging or resizing the window
	// right after the exit — cancels it instead of being overwritten seconds
	// later.
	const QRect normalRect = snap.normalRect;
	++_restoreGeneration;
	auto series = QSharedPointer<RestoreSeries>::create();
	series->generation = _restoreGeneration;
	series->target = normalRect;
	_activeRestore = series;
	QPointer<PreviewWindow> guard(this);
	resize(normalRect.size());
	auto pass = [this, guard, series] {
		if (!guard || series->done || series->generation != _restoreGeneration)
			return;
		if ((windowState() & (Qt::WindowFullScreen | Qt::WindowMaximized)) != 0)
			return; // transition in flight or the compositor moved on — leave it
		const QPoint borders = geometry().topLeft() - frameGeometry().topLeft();
		const QPoint targetFramePos = series->target.topLeft() - borders;
		if (frameGeometry().topLeft() == targetFramePos && geometry().size() == series->target.size())
		{
			// The saved rect is confirmed on the compositor — restoration is
			// complete and no later pass may rewrite the position again.
			series->done = true;
			if (_activeRestore == series)
				_activeRestore.clear();
			return;
		}
		_applyingGeometry = true;
		resize(series->target.size());
		move(targetFramePos);
		_applyingGeometry = false;
		series->appliedOnce = true;
		series->lastAppliedFramePos = targetFramePos;
		series->lastAppliedClientSize = series->target.size();
	};
	for (const int delay : {80, 400, 1000, 1800})
		QTimer::singleShot(delay, this, pass);
}

void PreviewWindow::fullScreenToggle()
{
	if (!_special.fullScreen)
	{
		captureWindowSnapshot(_special.normalSnapshot);
		if (!_special.postIt)
		{
			// Hide the menu and the toolbars. Nothing is captured for them:
			// the restore at exit reads the CURRENT configured visibility,
			// so a change applied inside the mode is honoured in both
			// directions exactly like the live NPPM_HIDETOOLBAR broadcast.
			menuBar()->hide();
			for (auto *bar : findChildren<QToolBar *>())
				if (!bar->objectName().contains("restore", Qt::CaseInsensitive))
					bar->hide();
		}
		showFullScreen();
		_special.fullScreen = true;
	}
	else
	{
		restoreWindowSnapshot(_special.normalSnapshot);
		if (!_special.postIt)
		{
			// The restore is the CURRENT configured visibility, not the entry
			// capture: toggling the General setting inside the mode must win
			// in both directions — exactly what the live NPPM_HIDEMENU
			// broadcast of the original would leave behind.
			menuBar()->setVisible(!_preferences.value(hideMenuBarKey, false).toBool());
			if (auto *bar = findChild<QToolBar *>(QStringLiteral("editorToolBar")))
				bar->setVisible(!_preferences.value(hideToolBarKey, false).toBool());
		}
		_special.fullScreen = false;
	}
	_menus.command(IDM_VIEW_FULLSCREENTOGGLE)->setChecked(_special.fullScreen);
	updateRestoreButton();
	if (currentDocument())
		currentDocument()->setFocus();
}

void PreviewWindow::postItToggle()
{
	if (!_special.postIt)
	{
		// Record and hide: always-on-top state, tab bar, status bar always;
		// menu and toolbars only when fullscreen has not hidden them already.
		// The captured pin is the REAL compositor state, never the Qt flag:
		// a window pinned externally through the window manager keeps its pin
		// inside the mode and after leaving it, exactly like the original
		// keeping its own style bit.
		if (NppKwinAbove::waylandSession())
		{
			// The snapshot of the ORIGINAL compositor state must be complete
			// before a single flag or the surface itself is touched: an answer
			// arriving after the re-creation would describe the NEW unpinned
			// window and overwrite the capture with exactly the wrong truth.
			// The entry therefore performs inside the query callback and the
			// captured value stays immutable for the whole transition.
			if (!_postItSnapshotArmed)
			{
				if (_postItSnapshotPending)
				{
					// A second toggle while the snapshot is still in flight
					// cancels the not-yet-started entry instead of vanishing.
					_postItCancelEntry = !_postItCancelEntry;
					return;
				}
				_postItSnapshotPending = true;
				_postItCancelEntry = false;
				QPointer<PreviewWindow> guard(this);
				NppKwinAbove::query(this, [this, guard](bool ok, bool above) {
					if (!guard)
						return;
					_postItSnapshotPending = false;
					if (_postItCancelEntry)
					{
						_postItCancelEntry = false;
						return; // the user changed their mind before anything moved
					}
					if (ok)
					{
						// A fresh truthful answer outweighs the stale wish:
						// the user may have removed the pin through the window
						// manager itself, and the compositor false then belongs
						// to the same weight class as true. Only a genuinely
						// unfinished command (the driver still serialized)
						// keeps its target as the capture — that intent is
						// still in flight and must not be silently dropped.
						// With no operation in flight the fresh truth replaces
						// BOTH caches: the world changed underneath the wish.
						_alwaysOnTopConfirmed = above;
						if (!_alwaysOnTopPinBusy)
							_alwaysOnTopDesired = above;
					}
					_special.alwaysOnTopWas = _alwaysOnTopPinBusy
						? _alwaysOnTopDesired   // the outstanding command's target
						: _alwaysOnTopConfirmed; // the settled compositor truth
					_postItSnapshotArmed = true;
					postItToggle();
				});
				return;
			}
			_postItSnapshotArmed = false; // consumed: exactly one entry per snapshot
		}
		else
		{
			bool readable = false;
			const bool actual = NppKwinAbove::X11::readAbove(xcb_window_t(winId()), readable);
			_special.alwaysOnTopWas = readable ? actual : _alwaysOnTopDesired;
		}
		// The bar lives inside the tab widget: its visibility is independent
		// from the whole widget's and belongs to each view separately.
		for (int i = 0; i < static_cast<int>(_views.size()); ++i)
			_special.tabWasVisible[i] = _views[i]->tabBar()->isVisible();
		// Nothing is captured for the status bar either: the exit restore
		// reads the CURRENT configured visibility — the preference already
		// answers exactly what _beforeSpecialView._isStatusbarShown =
		// nppGUI._statusBarShow captured in the original.
		if (!_preferences.value(hideStatusBarKey, false).toBool())
			statusBar()->hide();
		for (auto *view : _views)
			view->tabBar()->hide();
		if (!_special.fullScreen)
		{
			menuBar()->hide();
			for (auto *bar : findChildren<QToolBar *>())
				if (!bar->objectName().contains("restore", Qt::CaseInsensitive))
					bar->hide();
		}
		// The original turns the window into WS_POPUP: no caption, no frame.
		// Toggling the flag re-creates the native window, so the geometry is
		// captured first and restored exactly on the way out.
		_special.framelessWas = (windowFlags() & Qt::FramelessWindowHint) != 0;
		if (!_special.framelessWas && !_special.fullScreen)
		{
			// The geometry blob carries the window STATE bits with it. Inside
			// a composition with fullscreen the capture would freeze exactly
			// the fullscreen state into the blob, and restoring it on the way
			// out would re-enter fullscreen behind the back of the mode exit —
			// so the snapshot exists only when the window is genuinely normal.
			if (!_special.fullScreen)
				captureWindowSnapshot(_special.postItSnapshot);
			setWindowFlag(Qt::FramelessWindowHint, true);
			show();
		}
		++_pinCommandGeneration;
		setAlwaysOnTop(true);
		_special.postIt = true;
	}
	else
	{
		if (!_special.fullScreen)
		{
			menuBar()->setVisible(!_preferences.value(hideMenuBarKey, false).toBool());
			if (auto *bar = findChild<QToolBar *>(QStringLiteral("editorToolBar")))
				bar->setVisible(!_preferences.value(hideToolBarKey, false).toBool());
		}
		statusBar()->setVisible(!_preferences.value(hideStatusBarKey, false).toBool());
		for (int i = 0; i < static_cast<int>(_views.size()); ++i)
			_views[i]->tabBar()->setVisible(_special.tabWasVisible[i]);
		// The frame and the geometry come back BEFORE the pin: toggling the
		// frameless flag re-creates the native window, and the compositor
		// drops the keep-above state of the old window with it — a pin
		// restored earlier would be lost again immediately.
		if ((windowFlags() & Qt::FramelessWindowHint) != _special.framelessWas)
		{
			setWindowFlag(Qt::FramelessWindowHint, _special.framelessWas);
			show();
		}
		if (_special.postItSnapshot.valid && !_special.fullScreen)
		{
			restoreWindowSnapshot(_special.postItSnapshot);
			_special.postItSnapshot.clear();
		}
		// Wayland re-creates the shell surface together with the frameless
		// flag, and the keep-above state of the old window dies with it. A
		// restore queried right here can still meet the OLD pinned window
		// mid-swap — the comparison against that stale truth would skip the
		// very toggle that rebuilds the pin — so the absolute restore runs
		// once the compositor had the time to settle the new window. The
		// target itself is already recorded, the delayed call only applies it.
		// Both platforms re-create the native window together with the
		// frameless flag, and the keep-above state of the old window dies with
		// it. The restore is bound to the command generation and to the live
		// surface: each attempt captures the generation of THIS exit, and a
		// newer pin command of any kind (menu toggle, re-entering a mode)
		// discards the attempt before it can overwrite newer truth. Two
		// converging attempts cover the re-creation settling without blocking
		// anything; every attempt is absolute-driven through a fresh query of
		// the current window, so a duplicate in the same direction is free.
		{
			++_pinCommandGeneration;
			QPointer<PreviewWindow> guard(this);
			const bool pinTarget = _special.alwaysOnTopWas;
			const int generation = _pinCommandGeneration;
			applyPinTarget(pinTarget);
			for (const int delay : {250, 1200, 2500})
				QTimer::singleShot(delay, this, [this, guard, pinTarget, generation, delay] {
					if (!guard || generation != _pinCommandGeneration)
						return; // superseded by a newer command — the late call dies here
					applyPinTarget(pinTarget);
				});
		}
		_special.postIt = false;
	}
	updateRestoreButton();
	if (currentDocument())
		currentDocument()->setFocus();
}

void PreviewWindow::resizeEvent(QResizeEvent *event)
{
	QMainWindow::resizeEvent(event);
	// Fullscreen entry settles through several resizes; the padding must track
	// the final editor width exactly like the original's docking resize does.
	applyDistractionMargins();
	noteExternalGeometryChange();
}

void PreviewWindow::moveEvent(QMoveEvent *event)
{
	QMainWindow::moveEvent(event);
	noteExternalGeometryChange();
}

void PreviewWindow::noteExternalGeometryChange()
{
	// The compositor reports the geometry asynchronously, after the applying
	// call already returned — the guard alone cannot tell a pass's own move
	// from a user drag. What can: the geometry the event observes. A change
	// landing exactly on the values the active series last applied is its
	// own application arriving; anything else, once the series has applied
	// at least once and before it converged, is the user re-placing the
	// window — the restoration yields instead of snapping it back later.
	if (_applyingGeometry)
		return;
	auto series = _activeRestore;
	if (!series || series->done || !series->appliedOnce)
		return;
	if ((windowState() & (Qt::WindowFullScreen | Qt::WindowMaximized)) != 0)
		return;
	if (frameGeometry().topLeft() == series->lastAppliedFramePos
	    && geometry().size() == series->lastAppliedClientSize)
		return; // the series's own application arriving asynchronously
	series->done = true;
	_activeRestore.clear();
}

void PreviewWindow::applyDistractionMargins()
{
	// Parameters.h getDistractionFreePadding: width divided by the part
	// configured on the Margins/Border/Edge page (default 4, valid 3..9).
	if (!_special.distractionFree)
		return;
	// Every document of the remaining visible view receives the padding:
	// the second view is collapsed in this mode, and switching tabs must not
	// drop the margins — the original's single active view is the common case.
	// The same computation as the dialog update path — one formula for entry,
	// resize and live settings changes: applyMarginsTo composes the divided
	// width with the border inset for every page of the visible views.
	for (auto *view : _views)
	{
		if (view->isHidden())
			continue;
		for (int index = 0; index < view->count(); ++index)
			if (auto *page = static_cast<DocumentPage *>(view->widget(index)))
				applyMarginsTo(*page);
	}
}

void PreviewWindow::distractionFreeToggle()
{
	if (!_special.distractionFree)
	{
		// Record the second view and the visible dock panels before entering.
		_special.secondViewWasOn = otherView(_tabs)->count() && otherView(_tabs)->isVisible();
		_special.visibleDocks.clear();
		for (auto *dock : findChildren<QDockWidget *>())
			if (!dock->isHidden())
				_special.visibleDocks.append(dock);
		_special.distractionFree = true;
		fullScreenToggle();
		postItToggle();
		if (_special.secondViewWasOn)
		{
			if (otherView(_tabs) == _views[0])
				_splitter->showViews(false, true);
			else
				_splitter->showViews(true, false);
		}
		for (const auto &dock : _special.visibleDocks)
			if (dock)
				dock->hide();
		// Notepad_plus.cpp distractionFreeToggle: SCI_SETMARGINLEFT/RIGHT of
		// editViewWidth/4 on the active view; exact original margins restored.
		applyDistractionMargins();
	}
	else
	{
		// The flag drops BEFORE the margins are restored: leaving the mode
		// resizes the window again, and a live flag would make the resize
		// handler re-apply the padding over the just-restored values.
		_special.distractionFree = false;
		// The normal-mode margins are a pure function of the Margins/Border/Edge
		// settings — recomputing them covers a padding change made inside the
		// mode exactly like NPPM_INTERNAL_UPDATETEXTZONEPADDING of the original,
		// where restoring the stored entry values would resurrect stale numbers.
		for (auto *page : allPages())
			applyMarginsTo(*page);
		// Fullscreen leaves BEFORE the post-it frame is re-created: while the
		// window is fullscreen the toolkit re-applies that state to the new
		// shell surface of the re-created window, and a late configure can
		// resurrect fullscreen behind the back of the exit — the normal state
		// must already be in effect when the surface is replaced.
		fullScreenToggle();
		postItToggle();
		if (_special.secondViewWasOn)
		{
			_splitter->showViews(true, true);
			_special.secondViewWasOn = false;
		}
		for (const auto &dock : _special.visibleDocks)
			if (dock)
				dock->show();
		_special.visibleDocks.clear();
	}
	updateRestoreButton();
	if (currentDocument())
		currentDocument()->setFocus();
}

void PreviewWindow::setTextDirection(bool rtl)
{
	auto *page = currentDocument();
	if (!page)
		return;
	// One-way commands like the original: re-selecting the active direction is
	// a no-op with an audible hint.
	if (NppTextDirection::isRTL(*page) == rtl)
	{
		NppMuteSounds::beep(_preferences);
		return;
	}
	const auto shared = page->send(SCI_GETDOCPOINTER);
	for (auto *view : _views)
		for (int index = 0; index < view->count(); ++index)
		{
			auto *candidate = static_cast<DocumentPage *>(view->widget(index));
			if (candidate && candidate->send(SCI_GETDOCPOINTER) == shared)
				NppTextDirection::apply(*candidate, rtl);
		}
	_menus.command(IDM_EDIT_RTL)->setChecked(rtl);
	_menus.command(IDM_EDIT_LTR)->setChecked(!rtl);
}

void PreviewWindow::showSummary()
{
	using NppUiLanguage::misc;
	auto *page = currentDocument();
	DocumentStats stats{};
	if (!_stats(page, &stats))
	{
		showFileError(misc("summary"), NppUiLanguage::port("summary.read-error"), page->doc->path);
		return;
	}
	QStringList rows;
	const QLocale locale;
	if (page->doc->source == Source::File)
	{
		const QFileInfo file(page->doc->path);
		rows << misc("summary-filepath") + page->doc->path;
		if (file.birthTime().isValid())
			rows << misc("summary-filecreatetime") + locale.toString(file.birthTime(), QLocale::ShortFormat);
		if (file.lastModified().isValid())
			rows << misc("summary-filemodifytime") + locale.toString(file.lastModified(), QLocale::ShortFormat);
	}
	rows << misc("summary-nbchar") + locale.toString(stats.characters)
	     << misc("summary-nbword") + locale.toString(stats.words)
	     << misc("summary-nbline") + locale.toString(stats.lines)
	     << misc("summary-nbbyte") + locale.toString(stats.bytes)
	     << locale.toString(stats.selectedCharacters) + misc("summary-nbsel1") + locale.toString(stats.selectedBytes)
	            + misc("summary-nbsel2") + locale.toString(stats.selectedRanges) + misc("summary-nbrange");
	QMessageBox dialog(QMessageBox::NoIcon, misc("summary"), rows.join('\n'), QMessageBox::Ok, this);
	dialog.setTextFormat(Qt::PlainText);
	dialog.exec();
}

QString textForFind(ScintillaEditBase &editor, bool limitToFindField, bool expand, sptr_t maxCharacters)
{
	const auto [start, end] = NppEdit::selectionOrWord(editor, expand);
	// The Find field fill applies the configured threshold of characters,
	// compared like selStrCharNum <= _fillFindWhatThreshold upstream; a
	// temporary search takes any length.
	if (end == start || (limitToFindField && (end - start > 4 * maxCharacters
		|| editor.send(SCI_COUNTCHARACTERS, start, end) > maxCharacters)))
		return {};
	const auto size = editor.send(SCI_GETSELTEXT);
	QByteArray text(size + 1, Qt::Uninitialized);
	editor.send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(text.data()));
	return QString::fromUtf8(text.constData(), size);
}

// setSearchTextWithSettings of the original: the fill only happens while
// Fill Find Field with Selected Text is enabled, the word under the caret
// expands only while Select Word Under Caret when Nothing Selected is on,
// and the selection is capped by the configured threshold of characters.
QString textForFindWithSettings(ScintillaEditBase &editor, const QSettings &prefs)
{
	if (!prefs.value(QLatin1String(NppSearching::fillFindFieldKey), true).toBool())
		return {};
	return textForFind(editor, true,
		prefs.value(QLatin1String(NppSearching::fillSelectCaretKey), true).toBool(),
		NppSearching::fillFindWhatThreshold(prefs));
}

// FindReplaceDlg::setStatusbarMessage of the original: an FSNotFound status
// rings exactly once — unless muted — and flashes the find dialog, or the
// main window when the dialog is hidden, three times even while muted; the
// flash is visual feedback and never part of the muting. A successful wrap
// never rings and only flashes while the dialog is invisible. QApplication
//::alert is the Qt analog of FlashWindowEx: it requests attention without
// ever grabbing the focus or touching the session of the user.
void PreviewWindow::findStatusFeedback(const char *statusId)
{
	if (!statusId || !*statusId)
		return;
	QWidget *target = _findDialog && _findDialog->isVisible() ? static_cast<QWidget *>(_findDialog) : static_cast<QWidget *>(this);
	if (NppMuteSounds::findNotFound(statusId))
	{
		NppMuteSounds::beep(_preferences);
		QApplication::alert(target, 600);
	}
	else if (NppMuteSounds::findWrapped(statusId) && !(_findDialog && _findDialog->isVisible()))
		QApplication::alert(target, 400);
}

QString PreviewWindow::replaceAllInOpenedDocs(const QByteArray &needle, const QByteArray &insert, unsigned mode, unsigned flags, intptr_t *countOut, const char **statusIdOut)
{
	if (statusIdOut)
		*statusIdOut = nullptr;
	intptr_t count = 0;
	const auto whole = (flags | FindDialog::Wrap) & ~FindDialog::InSelection;
	for (auto *page : uniqueDocuments())
	{
		if (page->send(SCI_GETREADONLY))
			continue;
		intptr_t replaced = 0;
		const auto result = _search(page, static_cast<unsigned>(FindDialog::Action::ReplaceAll),
			mode, whole, needle.constData(), insert.constData(), &replaced);
		if (replaced < 0)
		{
			*countOut = count;
			findStatusFeedback(result);
			if (statusIdOut)
				*statusIdOut = result;
			return NppSearchMessages::text(result);
		}
		count += replaced;
	}
	*countOut = count;
	return NppUiLanguage::misc(count == 1 ? "find-status-replaceinopenedfiles-1-replaced" : "find-status-replaceinopenedfiles-nb-replaced");
}

QString PreviewWindow::findAll(const QByteArray &needle, unsigned mode, unsigned flags, bool allDocuments, const char **statusIdOut)
{
	if (statusIdOut)
		*statusIdOut = nullptr;
	_results->beginSearch(QString::fromUtf8(needle));
	flags |= FindDialog::Wrap;
	if (allDocuments)
		flags &= ~FindDialog::InSelection;
	const auto files = allDocuments ? uniqueDocuments() : QList<DocumentPage *>{currentDocument()};
	// nbUniqueBuffers of the original (Notepad_plus.cpp:2441): the original
	// always scans the main view first, so the error header is computed
	// logically in that order — the result order of the successful scans is
	// untouched and nothing is scanned twice. The entries mirror the unique
	// documents: main membership decides the upfront counting, emptiness
	// decides whether the scan would even compile the regex.
	QSet<DocumentState *> mainDocs;
	QVector<NppFindAllError::ScanEntry> entries;
	if (allDocuments)
	{
		for (int i = 0; i < _views[0]->count(); ++i)
			if (auto *page = static_cast<DocumentPage *>(_views[0]->widget(i)))
				mainDocs.insert(page->doc.get());
		for (auto *page : files)
			entries.append({mainDocs.contains(page->doc.get()), page->send(SCI_GETLENGTH) == 0});
	}
	for (auto *page : files)
	{
		_results->beginFile(page, page->doc->path.isEmpty() ? page->name() : page->doc->path, page->doc->path);
		if (auto *error = _matches(page, mode, flags, needle.constData(), MatchDetails::LineExcerpt, _results, &SearchResults::receive))
		{
			if (NppFindAllError::keepsGroup(error))
			{
				// Notepad_plus.cpp:2473-2484/2546-2557 of the original:
				// finishFilesSearch and putFindResult run even when the scan
				// broke on an invalid regex — the new group lands in the panel
				// with the partial (usually zero) hits, the older groups
				// collapse and the panel shows exactly like after a completed
				// search. Only then does the caller report the FSNotFound regex
				// error — one sound and one flash per operation, never per
				// document, since the scan stops at the error.
				finishFindAll(allDocuments ? NppFindAllError::openedFilesErrorCount(_views[0]->count(), entries) : 1);
			}
			else
				// Every other failure — engine errors, the read failures of the
				// file scans — keeps the rollback: no false group header and no
				// hiding of the dialog for a scan that never completed.
				_results->discardSearch();
			findStatusFeedback(error);
			if (statusIdOut)
				*statusIdOut = error;
			return NppSearchMessages::text(error);
		}
	}
	return finishFindAll(files.size());
}

QString PreviewWindow::finishFindAll(qsizetype filesSearched, bool allowHide)
{
	const auto count = _results->finishSearch(filesSearched);
	for (int id : {IDM_FOCUS_ON_FOUND_RESULTS, IDM_SEARCH_GOTONEXTFOUND, IDM_SEARCH_GOTOPREVFOUND})
		_menus.command(id)->setEnabled(true);
	if (allowHide && count && !_preferences.value(keepFindDialog, false).toBool())
	{
		_findDialog->hide();
		activateWindow();
		_results->focusResults();
	}
	return NppUiLanguage::port("search.results-count").arg(count);
}

void PreviewWindow::showFindFiles(const QString &directory)
{
	_menus.command(IDM_SEARCH_FINDNEXT)->setEnabled(true);
	_menus.command(IDM_SEARCH_FINDPREV)->setEnabled(true);
	_findDialog->showFiles(directory, textForFindWithSettings(*currentDocument(), _preferences));
}

// Closing the progress window must also work while a network mount is still
// reading. Jobs only own their input and output; none retains a pointer to a widget.
template <typename T>
std::optional<T> awaitSearchJob(QFuture<T> future, QProgressDialog &progress)
{
	QFutureWatcher<T> job;
	QEventLoop loop;
	QObject::connect(&job, &QFutureWatcher<T>::finished, &loop, &QEventLoop::quit);
	QObject::connect(&progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
	job.setFuture(future);
	if (!job.isFinished() && !progress.wasCanceled())
		loop.exec();
	if (progress.wasCanceled() || !job.isFinished())
		return std::nullopt;
	return job.result();
}

QList<ProjectPanel::FileEntry> PreviewWindow::projectFiles(unsigned panels) const
{
	QList<ProjectPanel::FileEntry> paths;
	for (int i = 0; i < 3; ++i)
		if ((panels & (1u << i)) && _projects[i] && !_projects[i]->isHidden())
			paths += _projects[i]->fileEntries();
	return paths;
}

std::optional<NppFindFiles::Result> PreviewWindow::discoverFiles(const FindDialog::FileRequest &request,
	QProgressDialog &progress, const std::shared_ptr<std::atomic_bool> &cancelled)
{
	progress.setObjectName("findFilesProgress");
	progress.setWindowModality(Qt::ApplicationModal);
	progress.setAutoClose(false);
	progress.setAutoReset(false);
	connect(&progress, &QProgressDialog::canceled, &progress, [cancelled] { cancelled->store(true); });
	if (request.project)
	{
		NppFindFiles::Result result;
		result.validDirectory = true;
		const NppFindFiles::detail::Masks masks(request.filters);
		for (const auto &entry : projectFiles(request.panels))
			if (masks.file(entry.first))
				result.files.append(entry.second);
		return result;
	}
	const NppFindFiles::Request scope{request.directory, request.filters, request.recursive, request.hidden};
	progress.setWindowTitle(NppUiLanguage::misc("discover-file-candidates-title"));
	progress.setRange(0, 0);
	progress.setLabelText(request.directory);
	progress.show();
	return awaitSearchJob(QtConcurrent::run([scope, cancelled] {
		return NppFindFiles::candidates(scope, *cancelled);
	}), progress);
}

QString PreviewWindow::findFiles(const FindDialog::FileRequest &request, const char **statusIdOut)
{
	if (statusIdOut)
		*statusIdOut = nullptr;
	auto cancelled = std::make_shared<std::atomic_bool>(false);
	const auto stopReading = qScopeGuard([cancelled] { cancelled->store(true); });
	QProgressDialog progress(_findDialog);
	const auto files = discoverFiles(request, progress, cancelled);
	if (!files || files->cancelled)
		return {};
	_findDialog->fileDirectoryChecked(files->validDirectory);
	if (!files->validDirectory)
		return {};

	progress.setWindowTitle(NppUiLanguage::misc("find-in-files-progress-title"));
	progress.setRange(0, qMax(1, static_cast<int>(qMin<qsizetype>(files->files.size(), std::numeric_limits<int>::max()))));
	const bool useBuffers = !_preferences.value(preferSearchDisk, false).toBool();
	QHash<QString, QPointer<DocumentPage>> open;
	if (useBuffers)
		for (auto *page : uniqueDocuments(_tabs))
			if (page->doc->source == Source::File && !page->doc->unavailable)
				open.insert(fileKey(page->doc->path), page);

	ScintillaEditBase scratch;
	scratch.send(SCI_SETCODEPAGE, SC_CP_UTF8);
	connect(&scratch, &ScintillaEditBase::destroyed, this, [&scratch, this] {
		_editorGone(reinterpret_cast<ptrdiff_t>(&scratch));
	});
	connect(&scratch, &ScintillaEditBase::modified, this, [&scratch, this](Scintilla::ModificationFlags flags,
		Scintilla::Position position, Scintilla::Position length) {
		const int type = static_cast<int>(flags);
		if (type & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
			_track(scratch.send(SCI_GETDOCPOINTER, 0, 0), reinterpret_cast<ptrdiff_t>(&scratch), position, length,
				(type & SC_MOD_INSERTTEXT) != 0, static_cast<unsigned>(type));
	});
	const auto needle = request.pattern.toUtf8();
	const auto flags = (request.flags | FindDialog::Wrap) & ~(FindDialog::InSelection | FindDialog::Backwards);
	const auto options = readOptions(-1, NppNewDocument::settings(_preferences), _preferences.value(detectEncodingKey, true).toBool());
	_results->beginSearch(request.pattern);
	qsizetype searched = 0;
	for (const auto &path : files->files)
	{
		progress.setLabelText(path);
		progress.setValue(static_cast<int>(qMin<qsizetype>(searched, progress.maximum())));
		if (progress.wasCanceled())
			break;
		auto *page = open.isEmpty() ? nullptr : open.value(fileKey(path)).data();
		if (page)
			scratch.send(SCI_SETDOCPOINTER, 0, page->send(SCI_GETDOCPOINTER));
		else
		{
			const auto data = awaitSearchJob(QtConcurrent::run([loader = _fileLoader, path, options, cancelled] {
				void *prepared = nullptr;
				loader.prepare(QFile::encodeName(path).constData(), nullptr, cancelled.get(), options, &prepared);
				return std::shared_ptr<void>(prepared, loader.release);
			}), progress);
			if (!data)
				break;
			DocumentInfo info{};
			if (!*data || _fileLoader.install(&scratch, data->get(), &info, false))
			{
				++searched;
				continue;
			}
		}
		++searched;
		_results->beginFile(page, path, path);
		if (const auto *error = _matches(&scratch, static_cast<unsigned>(request.mode), flags,
			needle.constData(), MatchDetails::LineExcerpt, _results, &SearchResults::receive))
		{
			// findInFilelist of the original (Notepad_plus.cpp:2370-2391): the invalid
			// regular expression still runs finishFilesSearch/putFindResult — the zero or
			// partial group lands in the panel with the FULL planned file count, older
			// groups stay intact — and only then does the error status report red; the
			// display(false) of the success path is unreachable, so the dialog never
			// hides on this path. Every other failure rolls the group back instead:
			// no false header for a scan that never completed.
			if (NppFindAllError::keepsGroup(error))
				finishFindAll(files->files.size(), false);
			else
				_results->discardSearch();
			if (statusIdOut)
				*statusIdOut = error;
			findStatusFeedback(error);
			return NppSearchMessages::text(error);
		}
	}
	progress.hide();
	const auto message = finishFindAll(searched);
	statusBar()->showMessage(message);
	return message;
}


bool PreviewWindow::saveReplacedFile(ScintillaEditBase &editor, const QString &path, DocumentInfo &info,
	const QString &approved, QString *failureReason, NppFileStatus::Observation *written)
{
	auto disk = NppFileStatus::inspect(path);
	if (disk.state != NppFileStatus::State::Present || disk.readOnly)
	{
		if (failureReason)
			*failureReason = disk.state == NppFileStatus::State::Present
				? NppUiLanguage::message("ReadOnlyFileCannotBeSaved", "message")
				: QString::fromLocal8Bit(std::strerror(disk.error));
		return false;
	}
	SaveDestination destination(path, approved);
	destination.strictRevision = true;
	if (const char *error = _save(&editor, &destination, &info, true, false))
	{
		if (failureReason)
		{
			if (destination.targetChanged)
				*failureReason = NppUiLanguage::port("file.changed-during-save");
			else if (destination.systemError)
				*failureReason = QString::fromLocal8Bit(std::strerror(destination.systemError));
			else if (destination.file.error() != QFileDevice::NoError)
				*failureReason = destination.file.errorString();
			else
				*failureReason = NppUiLanguage::port(error);
		}
		return false;
	}
	// The page finalization is deliberately NOT here: for an open document the
	// replacement is applied to the live document only after this write succeeds,
	// and the session snapshot must never publish the intermediate state in which
	// the disk already holds the replacement while the dirty buffer still shows
	// the pre-replacement bytes — a crash recovery would trust that stale backup
	// over the correct published file. replaceFiles finalizes the page after the
	// live document matches the published bytes and reaches its save point.
	if (written)
		*written = destination.written;
	return true;
}

QString PreviewWindow::replaceFiles(const FindDialog::FileRequest &request, const char **statusIdOut)
{
	if (statusIdOut)
		*statusIdOut = nullptr;
	auto cancelled = std::make_shared<std::atomic_bool>(false);
	const auto stopReading = qScopeGuard([cancelled] { cancelled->store(true); });
	QProgressDialog progress(_findDialog);
	const auto files = discoverFiles(request, progress, cancelled);
	if (!files || files->cancelled)
		return {};
	_findDialog->fileDirectoryChecked(files->validDirectory);
	if (!files->validDirectory)
		return {};

	progress.setWindowTitle(NppUiLanguage::misc("replace-in-files-progress-title", "Replace In Files progress..."));
	progress.setRange(0, qMax(1, static_cast<int>(qMin<qsizetype>(files->files.size(), std::numeric_limits<int>::max()))));
	const bool useBuffers = !_preferences.value(preferSearchDisk, false).toBool();
	QHash<QString, QPointer<DocumentPage>> open;
	if (useBuffers)
		for (auto *page : uniqueDocuments(_tabs))
			if (page->doc->source == Source::File && !page->doc->unavailable)
				open.insert(fileKey(page->doc->path), page);

	ScintillaEditBase scratch;
	scratch.send(SCI_SETCODEPAGE, SC_CP_UTF8);
	connect(&scratch, &ScintillaEditBase::destroyed, this, [&scratch, this] {
		_editorGone(reinterpret_cast<ptrdiff_t>(&scratch));
	});
	connect(&scratch, &ScintillaEditBase::modified, this, [&scratch, this](Scintilla::ModificationFlags flags,
		Scintilla::Position position, Scintilla::Position length) {
		const int type = static_cast<int>(flags);
		if (type & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
			_track(scratch.send(SCI_GETDOCPOINTER, 0, 0), reinterpret_cast<ptrdiff_t>(&scratch), position, length,
				(type & SC_MOD_INSERTTEXT) != 0, static_cast<unsigned>(type));
	});
	const auto needle = request.pattern.toUtf8();
	const auto insert = request.replacement.toUtf8();
	const auto flags = (request.flags | FindDialog::Wrap) & ~(FindDialog::InSelection | FindDialog::Backwards);
	auto options = readOptions(-1, NppNewDocument::settings(_preferences), _preferences.value(detectEncodingKey, true).toBool());
	// Batch replacement writes the files it reads, so the background loader also hashes
	// the exact bytes it read. The hash never runs on the interface thread.
	options.needDigest = true;
	qsizetype processed = 0, total = 0;
	QSet<QString> physicalTargets;
	QString failurePath, failureReason;
	const auto recordFailure = [&failurePath, &failureReason](const QString &path, const QString &reason) {
		if (failureReason.isEmpty())
		{
			failurePath = path;
			failureReason = reason;
		}
	};
	for (const auto &path : files->files)
	{
		progress.setLabelText(path);
		progress.setValue(static_cast<int>(qMin<qsizetype>(processed, progress.maximum())));
		if (progress.wasCanceled())
			break;
		++processed;
		auto disk = NppFileStatus::inspect(path);
		if (disk.state != NppFileStatus::State::Present || disk.readOnly)
			continue;
		// Atomic replacement creates a new inode, so symlink aliases must be compared by canonical path.
		const auto target = QFileInfo(path).canonicalFilePath();
		if (target.isEmpty() || physicalTargets.contains(target))
			continue;
		physicalTargets.insert(target);
		auto *page = open.isEmpty() ? nullptr : open.value(fileKey(path)).data();
		if (page && (page->doc->userReadOnly || page->doc->diskReadOnly || page->send(SCI_GETREADONLY)))
			continue;
		DocumentInfo fileInfo{};
		DocumentInfo *info = page ? &page->doc->info : &fileInfo;
		if (page)
		{
			// The replacement is computed on a private copy of the open document, never on
			// the shared document itself: the shared document is mutated only after the
			// revision verification and the atomic write have both succeeded, so a refused
			// or failed save leaves the buffer, its undo history and any enclosing macro
			// playback group exactly as they were. An unconditional SCI_UNDO on the shared
			// document would revert unrelated earlier steps of the same undo group.
			const auto length = page->send(SCI_GETLENGTH, 0, 0);
			QByteArray bytes(static_cast<qsizetype>(length) + 1, 0);
			page->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(bytes.data()));
			bytes.truncate(length);
			if (!install_document(&scratch, bytes.constData(), static_cast<size_t>(length)))
				continue;
		}
		else
		{
			const auto data = awaitSearchJob(QtConcurrent::run([loader = _fileLoader, path, options, cancelled] {
				void *prepared = nullptr;
				loader.prepare(QFile::encodeName(path).constData(), nullptr, cancelled.get(), options, &prepared);
				return std::shared_ptr<void>(prepared, loader.release);
			}), progress);
			if (!data)
				break;
			if (!*data || _fileLoader.install(&scratch, data->get(), info, false))
				continue;
		}
		intptr_t replaced = 0;
		const auto *error = _search(&scratch, static_cast<unsigned>(FindDialog::Action::ReplaceAll),
			static_cast<unsigned>(request.mode), flags, needle.constData(), insert.constData(), &replaced);
		if (replaced < 0)
		{
			if (error && std::strcmp(error, "find-status-replaceall-readonly") == 0)
				continue;
			progress.hide();
			if (statusIdOut)
				*statusIdOut = error;
			// setStatusbarMessageWithRegExprErr of the original: the one sound (muted
			// by the preference) and the one flash of the whole batch — exactly once
			// per operation, never per file, since the scan stops at the error.
			findStatusFeedback(error);
			return NppSearchMessages::text(error);
		}
		if (!replaced)
			continue;
		// Bind the check to the exact bytes the replacement was computed from: the buffer
		// revision for open documents, or the inode metadata and hash captured while
		// reading the file. The descriptor stat still names the read inode even when an
		// atomic replacement published a different file at the same path.
		QString approved;
		if (page)
			approved = page->doc->diskStamp;
		else if (info->inode)
		{
			const auto stamp = QStringLiteral("%1:%2:%3:%4:%5:%6:%7").arg(info->device).arg(info->inode)
				.arg(info->size).arg(info->mtimeSec).arg(info->mtimeNsec).arg(info->ctimeSec).arg(info->ctimeNsec);
			const QByteArray digest(reinterpret_cast<const char *>(info->digest), sizeof(info->digest));
			approved = NppFileStatus::stampWithDigest(stamp, digest);
		}
		if (approved.isEmpty())
		{
			recordFailure(path, NppUiLanguage::port("file.changed-during-save"));
			continue;
		}
		// Verifying can mean hashing the target again when metadata alone is ambiguous.
		// Run it on a worker so the interface keeps processing input and cancellation.
		const auto verification = awaitSearchJob(QtConcurrent::run([path, approved] {
			auto target = NppFileStatus::inspect(path);
			auto known = approved;
			return std::make_pair(NppFileStatus::matchesRevision(path, target, known), known);
		}), progress);
		if (!verification)
			break;
		if (!verification->first)
		{
			recordFailure(path, NppUiLanguage::port("file.changed-during-save"));
			continue;
		}
		QString saveFailure;
		NppFileStatus::Observation written;
		if (!saveReplacedFile(scratch, path, *info, verification->second, &saveFailure, &written))
		{
			recordFailure(path, saveFailure);
			continue;
		}
		total += replaced;
		if (page)
		{
			// The write has already published the exact bytes computed on the private copy;
			// replay the same deterministic pass on the live document so the editor shows
			// the replacement with the usual per-occurrence undo structure. This in-memory
			// pass cannot fail the save: the file is already written.
			// The pass goes through the scratch view like the computation always did:
			// replacement messages of a live recording session must not appear as
			// spurious macro steps — only the page views report macro records.
			scratch.send(SCI_SETDOCPOINTER, 0, page->send(SCI_GETDOCPOINTER));
			intptr_t applied = 0;
			_search(&scratch, static_cast<unsigned>(FindDialog::Action::ReplaceAll),
				static_cast<unsigned>(request.mode), flags, needle.constData(), insert.constData(), &applied);
			// The save engine marked the private copy saved; the published bytes are the
			// live document's content now, so the document is at its save point as well.
			scratch.send(SCI_SETSAVEPOINT, 0, 0);
			// Only now — the disk bytes, the live document and the save point agree —
			// the page state is finalized and the session snapshot published. Every
			// snapshot after this point captures either a clean document matching the
			// disk or the user's genuinely newer edits, never the pre-replacement text.
			page->doc->savedEncoding = info->encoding;
			page->doc->rememberDecoder(-1);
			page->doc->recordDiskRevision(written);
			setDiskReadOnly(page, NppFileStatus::inspect(path).readOnly);
			_retirePrevious = true;
			updateCaption(page, false);
			if (currentDocument() && page->doc == currentDocument()->doc)
				updateActiveInfo(currentDocument());
			periodicSnapshot();
		}
	}
	progress.hide();
	if (!failureReason.isEmpty())
		showFileError(NppUiLanguage::message("FileLockedWarning", "title"), failureReason, failurePath);
	auto message = NppUiLanguage::misc(total == 1 ? "find-status-replaceinfiles-1-replaced" : "find-status-replaceinfiles-nb-replaced",
		total == 1 ? "Replace in Files: 1 occurrence was replaced." : "Replace in Files: $INT_REPLACE$ occurrences were replaced.");
	message.replace("$INT_REPLACE$", QString::number(total));
	statusBar()->showMessage(message);
	return message;
}

QString PreviewWindow::markAll(const QByteArray &needle, unsigned mode, unsigned flags, QString &hint, bool &succeeded)
{
	auto &editor = *currentDocument();
	const bool selected = flags & FindDialog::InSelection;
	const bool wrap = flags & FindDialog::Wrap;
	const bool backwards = flags & FindDialog::Backwards;
	const bool bookmark = flags & FindDialog::BookmarkLine;
	if ((flags & FindDialog::PurgeMarks) && !needle.isEmpty() && NppMark::hasSearchRange(editor, selected, wrap, backwards))
		NppMark::clear(editor, selected, bookmark);

	struct Matches {
		ScintillaEditBase &editor;
		bool bookmark;
		intptr_t count = 0;
		bool emptyMatch = false;
	} matches{editor, bookmark};
	const auto receive = [](void *context, const SearchHit *hit) {
		auto &found = *static_cast<Matches *>(context);
		NppMark::add(found.editor, hit->start, hit->end, found.bookmark);
		found.emptyMatch |= hit->start == hit->end;
		++found.count;
	};
	if (const auto *error = _matches(&editor, mode, flags, needle.constData(), MatchDetails::Offsets, &matches, receive))
	{
		succeeded = false;
		if (mode == static_cast<unsigned>(FindDialog::Mode::Regex))
			hint = QString::fromStdString(g_exceptionMessage);
		findStatusFeedback(error);
		return NppSearchMessages::text(error);
	}
	succeeded = true;
	if (!matches.count && (!wrap || (flags & (FindDialog::MatchCase | FindDialog::WholeWord))))
		hint = NppUiLanguage::misc("find-status-cannot-find-pebkac-maybe");
	else if (matches.emptyMatch)
		hint = NppUiLanguage::misc("find-status-regex-find-empty-string");
	const char *scope = selected ? "find-status-scope-selection" : wrap ? "find-status-scope-all" :
		backwards ? "find-status-scope-backward" : "find-status-scope-forward";
	auto result = NppUiLanguage::misc(matches.count == 1 ? "find-status-mark-1-match" : "find-status-mark-nb-matches");
	return result.replace("$INT_REPLACE$", QString::number(matches.count)) + u' ' + NppUiLanguage::misc(scope);
}

void PreviewWindow::addSearchMenu()
{
	_results = new SearchResults(this, [this](QWidget *document, const QString &path, qintptr start, qintptr end) {
		auto *page = static_cast<DocumentPage *>(document);
		if (!tabsFor(page))
			page = nullptr;
		if (!page && !path.isEmpty())
		{
			page = findFile(path);
			if (!page && QFileInfo(path).isFile())
			{
				openPaths({path});
				page = findFile(path);
			}
		}
		if (!page)
		{
			statusBar()->showMessage(NppUiLanguage::port("search.document-closed"));
			return;
		}
		activatePage(page);
		const auto length = page->send(SCI_GETLENGTH);
		page->send(SCI_SETSEL, qMin(start, length), qMin(end, length));
		page->send(SCI_SCROLLCARET);
		activateWindow();
		page->setFocus();
	});
	addDockWidget(Qt::BottomDockWidgetArea, _results);
	_results->setOneEntryPerLineProbe([this] {
		return _preferences.value(QLatin1String(NppSearching::oneEntryPerLineKey), true).toBool();
	});
	_results->hide();
	onCommand(IDM_FOCUS_ON_FOUND_RESULTS, [this] { _results->focusResults(); })->setEnabled(false);
	onCommand(IDM_SEARCH_GOTONEXTFOUND, [this] { _results->nextHit(false); })->setEnabled(false);
	onCommand(IDM_SEARCH_GOTOPREVFOUND, [this] { _results->nextHit(true); })->setEnabled(false);
	auto run = [this](FindDialog::Action action, FindDialog::Mode mode, unsigned flags,
		const QString &pattern, const QString &replacement, QString &hint, int &tone, bool dialogInitiated) {
		const auto needle = pattern.toUtf8();
		const auto insert = replacement.toUtf8();
		// saveInMacro of the original: the in-document dialog actions record
		// their parameters as a type-3 sequence — init, search text, mode,
		// replacement, booleans, exec — in the exact IDC/IDF numbering of
		// FindReplaceDlg_rc.h, so the macro is interchangeable with the
		// original. File/project scans are not macro-recorded there; count is
		// (FindReplaceDlg.cpp:2704 saves it like the other dialog actions).
		// Only the dialog controls themselves write the sequence: the menu
		// commands (F3 repeats, select-and-find) are already captured as
		// type-2 menu steps — recording both would execute the search twice
		// per playback step.
		if (_recordingMacro && dialogInitiated)
		{
			int execCmd = 0;
			unsigned opFlags = 0;
			if (action == FindDialog::Action::Replace)
				execCmd = 1608; // IDREPLACE
			else if (action == FindDialog::Action::ReplaceAll)
				execCmd = 1609; // IDREPLACEALL
			else if (action == FindDialog::Action::MarkAll)
				execCmd = 1615; // IDCMARKALL
			else if (action == FindDialog::Action::Count)
				execCmd = 1614; // IDCCOUNTALL
			else if (action == FindDialog::Action::ClearMarks)
				execCmd = 1633; // IDC_CLEAR_ALL
			else if (action == FindDialog::Action::Next || action == FindDialog::Action::Previous)
				execCmd = 1; // IDOK — both directions record as IDOK since 7.8.5
			if (execCmd)
			{
				if (flags & FindDialog::WholeWord)
					opFlags |= 1; // IDF_WHOLEWORD
				if (flags & FindDialog::MatchCase)
					opFlags |= 2; // IDF_MATCHCASE
				if (flags & FindDialog::DotNewline)
					opFlags |= 1024; // IDF_REDOTMATCHNL
				if (action == FindDialog::Action::MarkAll)
				{
					if (flags & FindDialog::PurgeMarks)
						opFlags |= 4; // IDF_PURGE_CHECK
					if (flags & FindDialog::BookmarkLine)
						opFlags |= 16; // IDF_MARKLINE_CHECK
				}
				if (execCmd == 1633)
				{
					// saveInMacro of the original narrows the clear command to
					// exactly these two bits, dropping everything else.
					opFlags = 0;
					if (flags & FindDialog::BookmarkLine)
						opFlags |= 16; // IDF_MARKLINE_CHECK
					if (flags & FindDialog::InSelection)
						opFlags |= 128; // IDF_IN_SELECTION_CHECK
				}
				else
				{
					// saveInMacro of the original writes these three bits for
					// every non-global in-document operation — single find and
					// replace once, but equally replace-all, count and mark.
					if (flags & FindDialog::InSelection)
						opFlags |= 128; // IDF_IN_SELECTION_CHECK
					if (flags & FindDialog::Wrap)
						opFlags |= 256; // IDF_WRAP
					// IDF_WHICH_DIRECTION upstream means DIR_DOWN when SET
					// (FindReplaceDlg.h: DIR_DOWN=true): the bit is the forward
					// direction, not the backward one.
					if (!(flags & FindDialog::Backwards))
						opFlags |= 512; // IDF_WHICH_DIRECTION — set means down
				}
				const auto pushInt = [this](int msg, sptr_t value) {
					NppMacro::Step step;
					step.type = 3;
					step.message = msg;
					step.lParam = value;
					_macro.append(step);
				};
				const auto pushStr = [this](int msg, const QByteArray &value) {
					NppMacro::Step step;
					step.type = 3;
					step.message = msg;
					step.sParam = value;
					_macro.append(step);
				};
				pushInt(1700, 0); // IDC_FRCOMMAND_INIT
				// saveInMacro of the original writes an empty IDFINDWHAT for
				// IDC_CLEAR_ALL even when the field holds text (FindReplaceDlg.cpp:4471)
				// — and records the clearing with an empty field as well.
				pushStr(1601, execCmd == 1633 ? QByteArray() : needle); // IDFINDWHAT
				pushInt(1625, mode == FindDialog::Mode::Extended ? 1 : mode == FindDialog::Mode::Regex ? 2 : 0); // IDNORMAL
				if (action == FindDialog::Action::Replace || action == FindDialog::Action::ReplaceAll)
					pushStr(1602, insert); // IDREPLACEWITH
				pushInt(1702, opFlags); // IDC_FRCOMMAND_BOOLEANS
				pushInt(1701, execCmd); // IDC_FRCOMMAND_EXEC — the command is in the numeric payload
			}
		}
		intptr_t count = 0;
		QString message;
		if (action == FindDialog::Action::CopyMarked)
		{
			NppMark::copy(*currentDocument());
			return QString();
		}
		if (action == FindDialog::Action::ClearMarks)
			NppMark::clear(*currentDocument(), flags & FindDialog::InSelection, flags & FindDialog::BookmarkLine);
		else if (action == FindDialog::Action::MarkAll)
		{
			// setFindStatus of the original: an engine failure is FSNotFound,
			// the count of the operation is FSMessage — zero matches included.
			bool succeeded = false;
			message = markAll(needle, static_cast<unsigned>(mode), flags, hint, succeeded);
			tone = succeeded ? NppFindStatus::Message : NppFindStatus::NotFound;
		}
		else if (action == FindDialog::Action::FindAllCurrent || action == FindDialog::Action::FindAllOpen)
		{
			// hasInvalidRegExpr of the original (Notepad_plus.cpp:2480-2484/2554-2558):
			// the regex error of the scan is FSNotFound, the count of a completed
			// scan is FSMessage — zero hits included. The decision keys on the
			// untranslated status id of the engine, never on the localized text.
			const char *statusId = nullptr;
			message = findAll(needle, static_cast<unsigned>(mode), flags, action == FindDialog::Action::FindAllOpen, &statusId);
			tone = statusId ? NppFindStatus::toneForId(statusId) : NppFindStatus::Message;
		}
		else if (action == FindDialog::Action::ReplaceAllOpen)
		{
			const char *statusId = nullptr;
			intptr_t replaced = 0;
			message = replaceAllInOpenedDocs(needle, insert, static_cast<unsigned>(mode), flags, &replaced, &statusId);
			count = replaced;
			tone = statusId ? NppFindStatus::toneForId(statusId) : NppFindStatus::Message;
		}
		else
		{
			const auto *result = _search(currentDocument(), static_cast<unsigned>(action),
				static_cast<unsigned>(mode), flags, needle.constData(), insert.constData(), &count);
			findStatusFeedback(result);
			message = NppSearchMessages::text(result);
			// _statusbarFindStatus of the original: the message id already
			// discriminates not-found, wrap and count outcomes.
			tone = NppFindStatus::toneForId(result);
		}
		message.replace("$INT_REPLACE$", QString::number(count)).replace("$STR_REPLACE$", pattern);
		statusBar()->showMessage(message);
		return message;
	};
	auto selectedCharacters = [this]() -> qsizetype {
		auto *editor = currentDocument();
		if (!editor || editor->send(SCI_GETSELECTIONS) > 1 || editor->send(SCI_GETSELECTIONMODE) == SC_SEL_RECTANGLE)
			return 0;
		return editor->send(SCI_COUNTCHARACTERS, editor->send(SCI_GETSELECTIONSTART), editor->send(SCI_GETSELECTIONEND));
	};
	auto *dialog = new FindDialog(this, run, [this] {
		activateWindow();
		if (auto *editor = currentDocument())
			editor->setFocus();
	}, selectedCharacters, &_preferences);
	_findDialog = dialog;
	// saveInMacro of the original lives in the dialog: it hands over the
	// exact step sequence of a file/project/global operation — after the
	// user's confirmation, before execution. Steps land in the recording only
	// while it is active, mirroring isMacroRecording of the original.
	dialog->setMacroRecording([this](const QVector<FindDialog::MacroStepRecord> &records) {
		if (!_recordingMacro)
			return;
		for (const auto &record : records)
		{
			NppMacro::Step step;
			step.type = 3;
			step.message = record.message;
			step.lParam = record.numeric;
			if (record.isText)
			{
				step.lParam = 0;
				step.sParam = record.text.toUtf8();
			}
			_macro.append(step);
		}
	});
	dialog->setFileSearch([this](const FindDialog::FileRequest &request, int *toneOut) {
		// findInFilelist/replaceInFilelist of the original: the invalid regular
		// expression ends in setStatusbarMessageWithRegExprErr — FSNotFound — while
		// the count of a completed scan is FSMessage even when nothing matched.
		const char *statusId = nullptr;
		const auto message = request.replace ? replaceFiles(request, &statusId) : findFiles(request, &statusId);
		if (toneOut)
			*toneOut = statusId ? NppFindStatus::toneForId(statusId) : NppFindStatus::Message;
		return message;
	}, [this] {
		const auto *page = currentDocument();
		if (!page || page->doc->source != Source::File || !QFileInfo(page->doc->path).isFile())
			return QString();
		return QFileInfo(page->doc->path).absolutePath();
	}, [this] { return Languages::fileFilters(currentDocument()->doc->language); });
	if (_projects[0])
		dialog->setProjectPanels([this](int index) {
			return index >= 0 && index < 3 && _projects[index] && !_projects[index]->isHidden();
		});
	onCommand(IDM_SEARCH_FINDINFILES, [this] { showFindFiles(); });
	auto *next = onCommand(IDM_SEARCH_FINDNEXT, [dialog] { dialog->repeat(false, FindDialog::Query::Last); });
	auto *previous = onCommand(IDM_SEARCH_FINDPREV, [dialog] { dialog->repeat(true, FindDialog::Query::Last); });
	next->setEnabled(false);
	previous->setEnabled(false);
	for (int id : {IDM_SEARCH_SETANDFINDNEXT, IDM_SEARCH_SETANDFINDPREV, IDM_SEARCH_VOLATILE_FINDNEXT, IDM_SEARCH_VOLATILE_FINDPREV})
	{
		onCommand(id, [this, dialog, next, previous, id] {
			const bool setFindText = id == IDM_SEARCH_SETANDFINDNEXT || id == IDM_SEARCH_SETANDFINDPREV;
			if (setFindText)
			{
				next->setEnabled(true);
				previous->setEnabled(true);
			}
			const bool backwards = id == IDM_SEARCH_SETANDFINDPREV || id == IDM_SEARCH_VOLATILE_FINDPREV;
			dialog->findSelection(textForFind(*currentDocument(), setFindText, true, NppSearching::fillFindWhatThreshold(_preferences)), backwards, setFindText);
		});
	}
	auto show = [this, dialog, next, previous, selectedCharacters](int id) {
		next->setEnabled(true);
		previous->setEnabled(true);
		auto &editor = *currentDocument();
		const auto selection = selectedCharacters();
		const auto text = textForFindWithSettings(editor, _preferences);
		if (id == IDM_SEARCH_MARK)
			dialog->showMark(text, selection);
		else
			dialog->showTab(id == IDM_SEARCH_REPLACE, text, selection);
	};
	for (int id : {IDM_SEARCH_FIND, IDM_SEARCH_REPLACE, IDM_SEARCH_MARK})
		onCommand(id, [show, id] { show(id); });
	onCommand(IDM_SEARCH_FINDINCREMENT, [this] {
		if (!_incrementalFind->isVisible())
			_incrementalFind->present(currentDocument());
		else
			_incrementalFind->focusOrAdvance();
	});
	onCommand(IDM_SEARCH_FINDCHARINRANGE, [this] {
		if (!_findCharsDialog)
			_findCharsDialog = new FindCharsInRangeDialog(this, [this]() -> ScintillaEditBase * { return currentDocument(); });
		_findCharsDialog->show();
		_findCharsDialog->raise();
		_findCharsDialog->activateWindow();
	});
	onCommand(IDM_SEARCH_CHANGED_NEXT, [this] {
		if (auto *editor = currentDocument())
			if (!NppChangeHistory::goTo(*editor, true))
				NppMuteSounds::beep(_preferences);
	});
	onCommand(IDM_SEARCH_CHANGED_PREV, [this] {
		if (auto *editor = currentDocument())
			if (!NppChangeHistory::goTo(*editor, false))
				NppMuteSounds::beep(_preferences);
	});
	onCommand(IDM_SEARCH_CLEAR_CHANGE_HISTORY, [this] { clearChangesHistory(); });
	onCommand(IDM_MACRO_STARTRECORDINGMACRO, [this] { if (!_recordingMacro) toggleMacroRecording(); });
	onCommand(IDM_MACRO_STOPRECORDINGMACRO, [this] { if (_recordingMacro) toggleMacroRecording(); });
	// IDC_EDIT_TOGGLEMACRORECORDING of NppCommands.cpp:1451 shares the exact
	// handler of the two menu commands — an unconditional toggle, unlike the
	// guarded menu entries above. Being an accelerator of the original rather
	// than editor input, the switching stroke itself is never macro-recorded;
	// a hidden window action reproduces exactly that because Qt delivers the
	// shortcut without the key press ever reaching Scintilla.
	_toggleMacroRecordingAction = new QAction(NppUiLanguage::dialog("ShortcutMapper/MainCommandNames",
		toggleMacroRecordingCommand, QStringLiteral("Toggle macro recording")), this);
	_toggleMacroRecordingAction->setData(toggleMacroRecordingCommand);
	_toggleMacroRecordingAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
	addAction(_toggleMacroRecordingAction);
	connect(_toggleMacroRecordingAction, &QAction::triggered, this, [this] { toggleMacroRecording(); });
	onCommand(IDM_MACRO_PLAYBACKRECORDEDMACRO, [this] {
		if (!_macro.isEmpty() && !_recordingMacro)
			macroPlayback(_macro);
	});
	onCommand(IDM_MACRO_SAVECURRENTMACRO, [this] { saveCurrentMacro(); });
	onCommand(IDM_MACRO_RUNMULTIMACRODLG, [this] { showMultiMacroDialog(); });
	updateMacroState();
	onCommand(IDM_SEARCH_MARKEDTOCLIP, [this] { NppMark::copy(*currentDocument()); });
	onCommand(IDM_SEARCH_GONEXTMARKER_DEF, [this] { NppMark::goTo(*currentDocument(), true); });
	onCommand(IDM_SEARCH_GOPREVMARKER_DEF, [this] { NppMark::goTo(*currentDocument(), false); });
	NppMarkStyles::install(_menus, _preferences, _matches, [this] { return currentDocument(); });
	NppMarkStyles::menuColours(_menus, palette());
}

void PreviewWindow::setTabColour(DocumentPage *page, int colour)
{
	for (auto *view : _views)
		if (auto *peer = peerIn(page, view))
		{
			auto *bar = view->tabBar();
			const int index = view->indexOf(peer);
			if (TabColours::colourId(*bar, index) != colour)
			{
				bar->setTabData(index, colour);
				bar->update(bar->tabRect(index));
				queueDocumentListRefresh();
				queueSnapshot();
			}
		}
}

QList<NppWindowOrder::Entry> PreviewWindow::windowEntries(DocumentTabs *view) const
{
	QList<NppWindowOrder::Entry> entries;
	for (int i = 0; i < view->count(); ++i)
	{
		auto *page = static_cast<DocumentPage *>(view->widget(i));
		const auto &doc = *page->doc;
		auto modified = _session && page->isDirty() ? _session->backupModified(doc.sessionId) : std::nullopt;
		if (!modified)
			modified = modifiedFromStamp(doc.diskStamp);
		QDateTime date;
		int ticks = 0;
		if (modified)
		{
			date = QDateTime::fromSecsSinceEpoch(modified->tv_sec).addMSecs(modified->tv_nsec / 1000000);
			ticks = (modified->tv_nsec % 1000000) / 100;
		}
		entries.append({page, page->name(), doc.path, Languages::internalName(doc.language),
			page->send(SCI_GETLENGTH), date, page->isDirty(), bool(page->send(SCI_GETREADONLY)), ticks});
	}
	return entries;
}

bool PreviewWindow::applyWindowOrder(DocumentTabs *view, const QList<QWidget *> &pages)
{
	const QSet<QWidget *> requested(pages.cbegin(), pages.cend());
	if (view->count() != pages.size() || requested.size() != pages.size())
		return false;
	for (int i = 0; i < view->count(); ++i)
		if (!requested.contains(view->widget(i)))
			return false;
	if (view->pinnedCount())
	{
		auto *dialog = QApplication::activeModalWidget();
		if (QMessageBox::question(dialog ? dialog : this, NppUiLanguage::message("UnPin2Sort", "title"),
			NppUiLanguage::message("UnPin2Sort", "message"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes)
			return false;
		// Start in the other view so shared pins leave its pinned group in their original order.
		auto *other = otherView(view);
		for (int i = other->pinnedCount() - 1; i >= 0; --i)
		{
			auto *peer = static_cast<DocumentPage *>(other->widget(i));
			if (peerIn(peer, view))
				other->setPinned(peer, false);
		}
		for (int i = view->pinnedCount() - 1; i >= 0; --i)
			view->setPinned(view->widget(i), false);
	}
	view->reorder(pages);
	return true;
}

void PreviewWindow::showWindowsDialog()
{
	auto *view = _tabs;
	WindowsDialog dialog(this, [this, view] { return windowEntries(view); }, view->currentWidget(),
		[this](QWidget *page) { activatePage(static_cast<DocumentPage *>(page)); },
		[this](QWidget *page) { saveDocument(static_cast<DocumentPage *>(page)); },
		[this, view](QWidget *page) {
			const int index = view->indexOf(page);
			if (index < 0)
				return false;
			selectView(view);
			return closeTab(index);
		},
		[this, view](const QList<QWidget *> &pages) {
			const int index = view->currentIndex();
			if (!applyWindowOrder(view, pages))
				return false;
			view->setCurrentIndex(index);
			return true;
		},
		[this] { return NppMuteSounds::muted(_preferences); });
	dialog.exec();
}

void PreviewWindow::addTabMenu()
{
	onCommand(IDM_WINDOW_WINDOWS, &PreviewWindow::showWindowsDialog);
	for (int id = IDM_WINDOW_SORT_FN_ASC; id <= IDM_WINDOW_SORT_FD_DSC; ++id)
		onCommand(id, [this, id] {
			auto *view = _tabs;
			auto entries = windowEntries(view);
			const int offset = id - IDM_WINDOW_SORT_FN_ASC;
			NppWindowOrder::sort(entries, offset / 2, (offset % 2) != 0);
			QList<QWidget *> pages;
			for (const auto &entry : entries)
				pages.append(entry.page);
			applyWindowOrder(view, pages);
		});
	onCommand(IDM_VIEW_GOTO_ANOTHER_VIEW, [this] { transferPage(currentDocument(), false); });
	onCommand(IDM_VIEW_CLONE_TO_ANOTHER_VIEW, [this] { transferPage(currentDocument(), true); });
	// docOpenInNewInstance of the original: GOTO moves the document, LOAD only opens it.
	onCommand(IDM_VIEW_GOTO_NEW_INSTANCE, [this] { openInNewInstance(currentDocument(), true); });
	onCommand(IDM_VIEW_LOAD_IN_NEW_INSTANCE, [this] { openInNewInstance(currentDocument(), false); });
	for (int id : {IDM_VIEW_IN_FIREFOX, IDM_VIEW_IN_CHROME, IDM_VIEW_IN_EDGE, IDM_VIEW_IN_IE})
		onCommand(id, [this, id] { viewInBrowser(id); });
	onCommand(IDM_EXECUTE, [this] { showRunDialog(); });
	onCommand(IDM_EXECUTE_VALIDATE_SHORTCUTSXML, [this] {
		// Validate shortcuts.xml of the original: the user has reviewed the
		// current file content and confirms it — the content hash becomes the
		// trusted one and the user commands load. Like the original this is
		// silent on success; the appearing menu entries are the visible result.
		const QString path = QFileInfo(_preferences.fileName()).absolutePath() + QStringLiteral("/shortcuts.xml");
		// When the file is open in an editor buffer with UNSAVED edits, what
		// the user reviewed is not what this confirmation would bless: the
		// buffer shows the edits, the disk carries different bytes. The
		// mismatch is explained and nothing is confirmed — save or revert the
		// buffer first so that reviewed and confirmed content are identical.
		if (auto *review = findFile(QFileInfo(path).absoluteFilePath()); review && review->send(SCI_GETMODIFY))
		{
			activatePage(review);
			QMessageBox::warning(this, NppUiLanguage::commandCaption(IDM_EXECUTE_VALIDATE_SHORTCUTSXML),
				NppUiLanguage::port("run.validate-dirty"));
			return;
		}
		QFile file(path);
		if (!file.exists() || !file.open(QIODevice::ReadOnly))
			return;
		const QByteArray bytes = file.readAll();
		bool parsedOk = false;
		const QDomDocument doc = parseShortcutsXml(bytes, &parsedOk);
		if (!parsedOk || doc.documentElement().tagName() != QStringLiteral("NotepadPlus"))
		{
			QMessageBox::warning(this, NppUiLanguage::commandCaption(IDM_EXECUTE_VALIDATE_SHORTCUTSXML),
				NppUiLanguage::port("run.validate-bad"));
			return;
		}
		_shortcutsBaseline = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
		_preferences.setValue(QStringLiteral("run/shortcutsTrustedHash"), _shortcutsBaseline);
		_preferences.sync();
		loadUserCommands();
		rebuildRunMenu();
	});
	QTimer::singleShot(0, this, [this] {
		// The commands are listed unconditionally — the integrity check fires
		// only when the user actually runs one, never at startup, and nothing
		// steals the focus of the opening document.
		rebuildRunMenu();
	});
	onCommand(IDM_VIEW_SWITCHTO_OTHER_VIEW, [this] {
		auto *other = otherView(_tabs);
		auto *focus = QApplication::focusWidget();
		if (other->count() && (!focus || _tabs->isAncestorOf(focus)))
			activatePage(static_cast<DocumentPage *>(other->currentWidget()));
		else
			activatePage(currentDocument());
	});
	for (int id = IDM_VIEW_TAB_COLOUR_NONE; id <= IDM_VIEW_TAB_COLOUR_5; ++id)
		onCommand(id, [this, id] { setTabColour(currentDocument(), id - IDM_VIEW_TAB_COLOUR_1); });
	for (int index = 0; index < 9; ++index)
	{
		onCommand(IDM_VIEW_TAB1 + index, [this, index] { _tabs->setCurrentIndex(qMin(index, _tabs->count() - 1)); });
	}
	onCommand(IDM_VIEW_TAB_START, [this] { _tabs->setCurrentIndex(0); });
	onCommand(IDM_VIEW_TAB_END, [this] { _tabs->setCurrentIndex(_tabs->count() - 1); });
	auto step = [this](int delta) {
		const int count = _tabs->count();
		if (count)
			_tabs->setCurrentIndex((_tabs->currentIndex() + count + delta) % count);
	};
	onCommand(IDM_VIEW_TAB_NEXT, [step] { step(1); });
	onCommand(IDM_VIEW_TAB_PREV, [step] { step(-1); });
	auto move = [this](int to) { _tabs->moveCurrentWithinGroup(to); };
	onCommand(IDM_VIEW_GOTO_START, [move] { move(0); });
	onCommand(IDM_VIEW_GOTO_END, [this, move] { move(_tabs->count() - 1); });
	onCommand(IDM_VIEW_TAB_MOVEFORWARD, [this, move] { move(_tabs->currentIndex() + 1); });
	onCommand(IDM_VIEW_TAB_MOVEBACKWARD, [this, move] { move(_tabs->currentIndex() - 1); });
	addDocumentList(_menus.windowMenu(), true);
	addDocumentList(_menus.documentListMenu(), false);
}

void PreviewWindow::addDocumentList(QMenu *menu, bool numbered)
{
	connect(menu, &QMenu::aboutToShow, this, [this, menu, numbered, entries = QList<QAction *>{}]() mutable {
		qDeleteAll(entries);
		entries.clear();
		const int count = numbered ? qMin(_tabs->count(), IDM_WINDOW_MRU_LIMIT - IDM_WINDOW_MRU_FIRST + 1) : _tabs->count();
		for (int i = 0; i < count; ++i)
		{
			QPointer<DocumentPage> page = documentAt(i);
			QString prefix = "&";
			if (numbered)
			{
				prefix = QString::number(i + 1);
				prefix.insert(prefix.size() - 1, '&');
				prefix += ": ";
			}
			auto name = page->name();
			if (name.size() > 60)
				name = name.left(29) + "..." + name.right(28);
			auto *action = menu->addAction(prefix + name.replace('&', "&&") + (page->isDirty() ? "*" : ""));
			action->setCheckable(true);
			action->setChecked(i == _tabs->currentIndex());
			connect(action, &QAction::triggered, this, [this, page] {
				if (page && _tabs->indexOf(page) >= 0)
					_tabs->setCurrentWidget(page);
			});
			entries.append(action);
		}
	});
}

void PreviewWindow::refreshUserLanguageMenu()
{
	auto &store = NppUdl::Store::instance();
	store.reload();
	auto *generic = _menus.command(IDM_LANG_USER);
	auto *menu = generic ? qobject_cast<QMenu *>(generic->parent()) : nullptr;
	if (!menu)
		return;
	for (auto *action : _udlActions)
	{
		menu->removeAction(action);
		delete action;
	}
	_udlActions.clear();
	for (int i = 0; i < store.count(); ++i)
	{
		const int id = IDM_LANG_USER + 1 + i;
		auto *item = new QAction(store.at(i)->name, menu);
		item->setData(id);
		item->setCheckable(true);
		menu->insertAction(generic, item);
		connect(item, &QAction::triggered, this, [this, id] {
			auto *page = currentDocument();
			if (setDocumentLanguage(page, id))
				page->doc->manualLanguage = true;
			updateActiveInfo(page);
		});
		_udlActions.append(item);
	}
	// Notepad_plus.rc of the original keeps the generic User-Defined item in
	// the static menu resource at all times — named languages are inserted in
	// front of it, they never replace it — and it is a plain always-enabled
	// language command there (NppCommands.cpp:4018), applying the unnamed
	// live definition of the dialog.
	if (auto *page = currentDocument())
		updateActiveInfo(page);
}

void PreviewWindow::addLanguageActions()
{
	refreshUserLanguageMenu();
	auto &store = NppUdl::Store::instance();
	onCommand(IDM_LANG_OPENUDLDIR, [&store] {
		QDir().mkpath(store.folderPath());
		QDesktopServices::openUrl(QUrl::fromLocalFile(store.folderPath()));
	});
	onCommand(IDM_LANG_UDLCOLLECTION_PROJECT_SITE, [] {
		QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/notepad-plus-plus/userDefinedLanguages")));
	});
	onCommand(IDM_LANG_USER_DLG, [this] { showUserDefineDialog(); });
	{
		auto *generic = onCommand(IDM_LANG_USER, [this] {
			auto *page = currentDocument();
			if (setDocumentLanguage(page, IDM_LANG_USER))
				page->doc->manualLanguage = true;
			updateActiveInfo(page);
		});
		generic->setCheckable(true);
	}
	for (int id : Languages::commands())
	{
		auto *action = onCommand(id, [this, id] {
			auto *page = currentDocument();
			if (setDocumentLanguage(page, id))
				page->doc->manualLanguage = true;
			updateActiveInfo(page);
		});
		action->setCheckable(true);
	}
}


// ---- Deterministic accelerator-conflict resolution (upstream parity) -------
//
// Facts established by stage-111 probes on the unfixed product: when two
// enabled QActions of one window share one key combination, Qt classifies the
// shortcut as ambiguous and delivers NONE of them — Ctrl+Shift+P applied to
// both Playback and the toggle starts neither, Ctrl+C applied to a second
// command cancels copying entirely. The original cannot hit this at all:
// winKeyDefs is one flat accelerator table scanned by TranslateAccelerator in
// declaration order, so the FIRST match wins and exactly one command fires.
//
// The general fix below restores that semantics for every conflict without
// any per-command special case: an application-level filter observes key
// presses destined to widgets of this window, computes the upstream winner
// of the contested stroke and triggers it directly, consuming the key before
// Qt's own (ambiguous) shortcut system. When the stroke names zero or one
// action the filter steps aside and Qt behaves exactly as before — so
// ordinary shortcuts, focus-scoped sequences, dialog-local bindings and
// Scintilla keys are untouched. Priorities mirror the flat tables of
// Accelerator::updateShortcuts: menued/hidden main commands first (ordered by
// their winKeyDefs position, port-only commands after the table in menu
// order), then macros, run-menu user commands and plugin commands — each in
// its own insertion order, exactly how the original appends those entries
// after the main table.

class AcceleratorOrderFilter final : public QObject
{
public:
	PreviewWindow *window = nullptr;

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (!window)
			return false;
		if (event->type() == QEvent::ShortcutOverride &&
			window->vetoConflictedShortcut(watched, static_cast<QKeyEvent *>(event)))
			return true;
		if (event->type() == QEvent::KeyPress &&
			window->dispatchConflictedShortcut(watched, static_cast<QKeyEvent *>(event)))
			return true;
		return false;
	}
};

void PreviewWindow::installAcceleratorOrderFilter()
{
	auto *filter = new AcceleratorOrderFilter;
	filter->window = this;
	filter->setParent(this);
	qApp->installEventFilter(filter);
}

// A paste stroke the user reassigned to another command belongs to that
// command even with an empty clipboard — Undo seeded onto Ctrl+V must still
// undo. The scan mirrors the tiers of the accelerator arbitration: menued
// commands, window actions with command ids, macros, user commands, plugin
// commands.
bool PreviewWindow::pasteStrokeClaimed(const QKeySequence &stroke) const
{
	auto claims = [&](QAction *action) {
		return action && action->shortcuts().contains(stroke);
	};
	const auto infos = _menus.commandInfos();
	for (int i = 0; i < infos.size(); ++i)
		if (claims(_menus.command(infos[i].id)))
			return true;
	for (QAction *action : actions())
		if (claims(action))
			return true;
	for (const auto &macro : _namedMacros)
		if (claims(macro.action))
			return true;
	for (QAction *action : _userCommandActions)
		if (claims(action))
			return true;
	for (const auto &pc : _pluginCommands)
		if (claims(pc.action))
			return true;
	return false;
}

// A physical paste stroke reaches the focused control on paths no menu
// routing ever sees: the engine carries its own default Ctrl+V and
// Shift+Insert bindings (KeyMap.cxx), so any stroke the shortcut system
// does not claim — Shift+Insert names no QAction at all — pastes straight
// inside Scintilla, and a QLineEdit accepts Ctrl+V in its own key handling
// ahead of the window accelerator. Those raw paths read the clipboard once
// per internal step — a one-shot or replaced source loses the selection
// and inserts nothing — and even an empty read deletes the selection of
// the document or the field. The filter intercepts exactly the paste
// strokes at exactly the paste-capable targets and re-enters the single
// snapshot paste of editPaste, so the clipboard text is read exactly once
// per paste action no matter which physical path the stroke took; every
// other key, every other target and every reassigned stroke passes through
// byte-identical. The clipboard is never read speculatively here — the
// interception itself performs the one read of the action.
class EmptyPasteKeyFilter final : public QObject
{
public:
	PreviewWindow *window = nullptr;

	static bool pasteStroke(const QKeyEvent *event)
	{
		const Qt::KeyboardModifiers mods = event->modifiers() &
			(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
		if (event->key() == Qt::Key_V && mods == Qt::ControlModifier)
			return true;
		if (event->key() == Qt::Key_Insert && mods == Qt::ShiftModifier)
			return true;
		return false;
	}

	static bool pasteCapableTarget(QObject *target)
	{
		if (qobject_cast<ScintillaEditBase *>(target))
			return true;
		return qobject_cast<QLineEdit *>(target) || qobject_cast<QPlainTextEdit *>(target)
			|| qobject_cast<QTextEdit *>(target);
	}

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() != QEvent::KeyPress || !window)
			return false;
		auto *keyEvent = static_cast<QKeyEvent *>(event);
		if (!pasteStroke(keyEvent))
			return false;
		// Real input descends through the QWidgetWindow first — the focus
		// widget never appears as the filter target on that path, so the
		// interception keys off the FOCUSED control at the window stage; the
		// widget stage covers synthetic delivery straight to the control.
		QObject *target = nullptr;
		if (pasteCapableTarget(watched))
			target = watched;
		else if (!watched->isWidgetType())
		{
			auto *focus = QApplication::focusWidget();
			if (focus && pasteCapableTarget(focus) && focus->window() == window
				&& !QApplication::activeModalWidget())
				target = focus;
		}
		if (!target)
			return false;
		// At the editor a stroke some command already claims is never ours:
		// an unambiguous claimant fires through Qt's own shortcut activation,
		// an ambiguous overload — Undo reassigned onto Shift+Insert fighting
		// the Paste row — is vetoed and dispatched in upstream winKeyDefs
		// order by the arbitration filter, which runs after this one. Either
		// way the reassigned command survives the empty clipboard. Text input
		// widgets are the opposite case: QLineEdit vetoes the ShortcutOverride
		// of its own editing keys, so no claimed accelerator ever fires there
		// anyway — the choice is only between the widget's own re-reading
		// paste and the snapshot interception.
		const bool editorTarget = qobject_cast<ScintillaEditBase *>(target);
		if (editorTarget)
		{
			const Qt::KeyboardModifiers mods2 = keyEvent->modifiers() &
				(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier);
			if (window->pasteStrokeClaimed(QKeySequence(int(mods2) | keyEvent->key())))
				return false;
		}
		// No accelerator claims the stroke at all — the raw path would paste
		// inside the engine or the widget, reading the clipboard once per
		// internal step and deleting the selection even when the source
		// yields nothing. Swallow it and re-enter the paste through the
		// snapshot implementation: one read of the text for the whole action,
		// the focused control routing of the menu command, and a strict
		// no-op on a textless clipboard.
		if (qobject_cast<QTextEdit *>(target) && !qobject_cast<QPlainTextEdit *>(target))
		{
			// A rich text target genuinely pastes HTML and images as content —
			// leave those to Qt's own multi-format paste; the interception
			// covers the plain text every other target ever inserts. Querying
			// the format list never touches the payload of a one-shot source.
			if (const QMimeData *mime = QApplication::clipboard()->mimeData())
				if (mime->hasHtml() || mime->hasImage())
					return false;
		}
		event->accept();
		window->editPaste();
		return true;
	}
};

void PreviewWindow::installEmptyPasteKeyFilter()
{
	auto *filter = new EmptyPasteKeyFilter;
	filter->window = this;
	filter->setParent(this);
	qApp->installEventFilter(filter);
}

// Shared validation and candidate collection of both phases. Returns the
// upstream-ordered winner list of the stroke — empty when the key names zero
// or one action (no conflict, Qt must behave byte-identically to before).
QVector<QAction *> PreviewWindow::conflictedCandidates(QObject *target, QKeyEvent *event)
{
	QVector<QAction *> result;
	if (!target->isWidgetType())
		return result;
	// KeypadModifier is significant to Qt's own shortcut matching — a keypad
	// stroke must arbitrate only against keypad bindings, never against the
	// main-keyboard twin of the same digit.
	const Qt::KeyboardModifiers mods = event->modifiers() &
		(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier);
	const int key = event->key();
	if (key == 0 || key == Qt::Key_unknown || key == Qt::Key_Control ||
		key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta)
		return result;
	auto *widget = static_cast<QWidget *>(target);
	// Keys pressed inside a dialog keep Qt's own delivery: the original's
	// accelerator table is equally inactive while a modal dialog owns the
	// message loop, so no arbitration is ours to perform there.
	if (widget->window() != this || QApplication::activeModalWidget())
		return result;

	const QKeySequence stroke(int(mods) | key);
	struct Candidate
	{
		QAction *action = nullptr;
		int tier = 0;
		int order = 0;
	};
	QVector<Candidate> candidates;
	QSet<QAction *> seen;
	auto consider = [&candidates, &seen, &stroke](QAction *action, int tier, int order) {
		if (!action || seen.contains(action) || !action->shortcuts().contains(stroke))
			return;
		seen.insert(action);
		candidates.append({action, tier, order});
	};

	const int tableSize = int(std::size(shortcutOrderWinKeyDefs));
	const auto infos = _menus.commandInfos();
	for (int i = 0; i < infos.size(); ++i) {
		QAction *action = _menus.command(infos[i].id);
		// The order lookup runs only for actions that actually carry the
		// contested stroke — never per command per keystroke.
		if (!action || seen.contains(action) || !action->shortcuts().contains(stroke))
			continue;
		int order = acceleratorOrder(infos[i].id);
		if (order < 0)
			order = tableSize + i; // port-only commands keep menu order after the table
		consider(action, 0, order);
	}
	for (QAction *action : actions()) {
		bool ok = false;
		const int id = action->data().toInt(&ok);
		if (!ok || seen.contains(action) || !action->shortcuts().contains(stroke))
			continue;
		int order = acceleratorOrder(id);
		if (order < 0)
			order = tableSize + int(std::size(shortcutOrderWinKeyDefs)); // unknown ids sort last within the tier
		consider(action, 0, order);
	}
	for (int i = 0; i < _namedMacros.size(); ++i)
		consider(_namedMacros[i].action, 1, i);
	for (int i = 0; i < _userCommandActions.size(); ++i)
		consider(_userCommandActions[i], 2, i);
	for (int i = 0; i < _pluginCommands.size(); ++i)
		consider(_pluginCommands[i].action, 3, i);

	if (candidates.size() < 2)
		return result;

	std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) {
		if (a.tier != b.tier)
			return a.tier < b.tier;
		return a.order < b.order;
	});
	for (const auto &candidate : candidates)
		result.append(candidate.action);
	return result;
}

// Phase one — established fact of this Qt build: the KeyPress of a
// shortcut-matching combination never reaches application event filters at
// all; the shortcut machinery consumes it unseen and (for an ambiguous
// overload) fires NOTHING. The only observable — and influenceable — point is
// the ShortcutOverride event that precedes the decision. Accepting it vetoes
// the shortcut system for this press, so the key then arrives as an ordinary
// KeyPress — which phase two below consumes after triggering the winner. The
// veto is applied ONLY when the stroke really is double-booked: with zero or
// one candidate the event chain stays byte-identical to an unfiltered
// application.
// The focus-table priority of the original's message loop (winmain.cpp:1046,
// Notepad_plus_Window.cpp:499, Notepad_plus.cpp:4089): while the focus lives
// inside the incremental-find bar, the keys bound to IDM_SEARCH_FINDNEXT /
// IDM_SEARCH_FINDPREV / IDM_SEARCH_FINDINCREMENT (incrFindAccIds of
// shortcut.cpp:744) are translated by the dialog's OWN accelerator table
// before the main one is ever consulted — they advance the incremental query
// even when the same stroke is contested by an earlier main-menu command
// (the accepted reproduction: IDM_FILE_NEW on F3 must not create a document
// in the field). The port mirrors that by vetoing the shortcut machinery for
// exactly those strokes and routing the press to the bar in phase two. The
// bindings are read live, so remapping Find Next re-arms the bar exactly like
// updateShortcuts rebuilds the dialog tables of the original.
int PreviewWindow::incrementalFocusCommand(QObject *target, const QKeySequence &stroke)
{
	if (!_incrementalFind || !_incrementalFind->isVisible() || !target->isWidgetType())
		return 0;
	auto *widget = static_cast<QWidget *>(target);
	if (widget != _incrementalFind && !_incrementalFind->isAncestorOf(widget))
		return 0;
	// incrFindAccIds of shortcut.cpp:744 — all three commands of the dialog
	// table, FINDINCREMENT included: its live binding must reach the bar's
	// focusOrAdvance exactly like the original's dialog command, even when a
	// main-menu command contests the stroke.
	for (int id : {IDM_SEARCH_FINDNEXT, IDM_SEARCH_FINDPREV, IDM_SEARCH_FINDINCREMENT})
		if (auto *action = _menus.command(id))
			if (!action->shortcuts().isEmpty() && action->shortcuts().contains(stroke))
				return id;
	return 0;
}

bool PreviewWindow::vetoConflictedShortcut(QObject *target, QKeyEvent *event)
{
	if (!target->isWidgetType())
		return false;
	auto *widget = static_cast<QWidget *>(target);
	if (widget->window() != this || QApplication::activeModalWidget())
		return false;
	const Qt::KeyboardModifiers mods = event->modifiers() &
		(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier);
	const int key = event->key();
	if (key == 0 || key == Qt::Key_unknown || key == Qt::Key_Control ||
		key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta)
		return false;
	const QKeySequence stroke(int(mods) | key);
	_armedFocusCommand = incrementalFocusCommand(target, stroke);
	if (!_armedFocusCommand && conflictedCandidates(target, event).isEmpty())
		return false;
	_armedConflictStroke = int(mods) | key;
	event->accept();
	return true;
}

// Phase two — the vetoed key arrives as an ordinary KeyPress: trigger the
// upstream winner exactly once and consume the press so it cannot type into
// the editor or reach any lower-priority consumer.
bool PreviewWindow::dispatchConflictedShortcut(QObject *target, QKeyEvent *event)
{
	const Qt::KeyboardModifiers mods = event->modifiers() &
		(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier);
	if (!_armedConflictStroke || _armedConflictStroke != (int(mods) | event->key()))
		return false;
	// Established by the owner's acceptance trace on real X11/Wayland input:
	// the vetoed press descends through QWidgetWindow FIRST — a QWindow, not a
	// widget. Consuming it there (as the first revision did) ate the key
	// before it could ever reach the focus widget, so nothing fired at all.
	// The window stage must pass the press through; only the widget-level
	// delivery that follows is ours to consume.
	if (!target->isWidgetType())
	{
		return false;
	}
	const int focusCommand = std::exchange(_armedFocusCommand, 0);
	_armedConflictStroke = 0;
	if (focusCommand)
	{
		if (_incrementalFind && _incrementalFind->isVisible())
		{
			if (focusCommand == IDM_SEARCH_FINDPREV)
				_incrementalFind->advancePrevious();
			else if (focusCommand == IDM_SEARCH_FINDINCREMENT)
				_incrementalFind->focusOrAdvance();
			else
				_incrementalFind->advanceNext();
		}
		return true;
	}
	const QVector<QAction *> candidates = conflictedCandidates(target, event);
	if (candidates.isEmpty())
		return true; // bindings changed mid-press — still consumed, never typed
	QAction *winner = candidates.first();
	// A disabled winner blocks the key exactly like a greyed accelerator of
	// the original — the playback-before-first-recording case — but the key
	// is still consumed so no lower-priority double-booked command hijacks
	// what the user sees advertised on the winning menu row.
	if (winner->isEnabled())
		winner->trigger();
	return true;
}

PreviewWindow::PreviewWindow(TrackEdit track, EditorGone editorGone, ForgetDocument forget, ExportSpellings exportSpellings, Load load, Restore restore, Save save, Search search, FindMatches matches, CollectStats stats, NppLineSort::Sort sort, FileLoader fileLoader) :
	_load(load), _fileLoader(fileLoader), _track(track), _editorGone(editorGone), _forget(forget), _exportSpellings(exportSpellings), _restore(restore), _save(save), _search(search), _matches(matches), _stats(stats), _sort(sort), _menus(menuBar())
{
	_workingDir = QDir::currentPath();
	// The very first step of the dark-mode machinery: snapshot the palette the
	// desktop itself provided, before anything in this process can override
	// it — the follow-system heuristic and the restore target both read it.
	captureSystemPalette();
	NppUdl::configureFromSettings();
	NppStyleTheme::Store::instance().configure(QFileInfo(_preferences.fileName()).absolutePath(), QCoreApplication::applicationDirPath(),
		effectiveDarkMode());
	// Live from the start: the configured mode decides the palette and the
	// editor theme of this session without any restart, exactly like the
	// original reading its DarkMode GUIConfig. The follow-system half
	// re-resolves on every desktop scheme change — the signal of the style
	// hints is the WM_SETTINGCHANGE of the original.
	applyDarkMode();
	installEmptyPasteKeyFilter();
	installAcceleratorOrderFilter();
	connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
		queueDarkModeReapply();
	});
	onCommand(IDM_FILE_NEW, [this] { addDocument(Source::Untitled); });
	connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
		if (state == Qt::ApplicationActive)
			queueFileCheck(true);
	});
	onCommand(IDM_FILE_OPEN, &PreviewWindow::openFiles);
	onCommand(IDM_FILE_SAVESESSION, &PreviewWindow::saveSessionFile);
	onCommand(IDM_FILE_LOADSESSION, [this] {
		QFileDialog dialog(this, NppUiLanguage::commandCaption(IDM_FILE_LOADSESSION), initialDir());
		dialog.setAcceptMode(QFileDialog::AcceptOpen);
		dialog.setFileMode(QFileDialog::ExistingFile);
		// fileLoadSession of the original: the session filter comes first when
		// a user extension is configured, all types stay available after it.
		const auto extension = NppSession::normalizedExtension(_preferences.value(sessionFileExtension).toString());
		if (!extension.isEmpty())
			dialog.setNameFilters({NppUiLanguage::port("session.file-filter") + u" (*" + extension + u')',
				NppUiLanguage::port("project.all-files-filter")});
		QString path;
		if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
			path = dialog.selectedFiles().constFirst();
		rememberUsedDir(!path.isEmpty() ? QFileInfo(path).absolutePath() : dialog.directory().absolutePath());
		if (!path.isEmpty())
			openSessionInteractively(path);
	});
	_saveAction = onCommand(IDM_FILE_SAVE, [this] { saveDocument(currentDocument()); });
	onCommand(IDM_FILE_SAVEAS, [this] { saveAs(currentDocument()); });
	onCommand(IDM_FILE_RENAME, &PreviewWindow::renameDocument);
	onCommand(IDM_FILE_DELETE, &PreviewWindow::trashDocument);
	onCommand(IDM_FILE_OPEN_DEFAULT_VIEWER, [this] {
		const auto *page = currentDocument();
		if (!page || page->doc->source != Source::File)
			return;
		const QString path = page->doc->path;
		if (const auto error = NppDefaultViewer::open(path))
			showFileError(NppUiLanguage::commandCaption(IDM_FILE_OPEN_DEFAULT_VIEWER),
				NppUiLanguage::port("file.viewer-open-failed").arg(error->code).arg(error->message), path);
	})->setEnabled(false);
	for (int command : {IDM_FILE_OPEN_FOLDER, IDM_FILE_OPEN_CMD, IDM_FILE_OPEN_POWERSHELL})
		onCommand(command, [this, command] { openContainingFolder(command); });
	connect(qobject_cast<QMenu *>(_menus.command(IDM_FILE_OPEN_FOLDER)->parent()), &QMenu::aboutToShow, this, [this] { refreshDiskActions(); });
	onCommand(IDM_FILE_SAVECOPYAS, [this] {
		auto *page = currentDocument();
		// NppIO.cpp:2068 + CustomFileDialog.cpp:879 of the original: the copy
		// is written without rebinding the document, and only when the user
		// confirmed the dialog WITH SHIFT HELD does the written copy open and
		// activate. The identity of the invoking document is pinned across
		// the modal dialog and the overwrite question alike — neither cancel,
		// nor refusal, nor a failed write may open anything or touch the
		// original; the collision protection of writeFile (both panes) is
		// inherited unchanged.
		QPointer<DocumentPage> invoking(page);
		const std::shared_ptr<DocumentState> invokingDoc = page->doc;
		// fileSaveAsCopySaveButton-tip of the original through the catalogs.
		// The widget dialog carries it on the accept button of its button
		// box; the native KDE dialog is in-process and reachable through
		// topLevelWidgets — its save button (untouched KFileWidget tooltip
		// "Save data") gets the same localized hint where identifiable.
		const QString tip = NppUiLanguage::misc("fileSaveAsCopySaveButton-tip",
			QStringLiteral("Hold Shift while pressing Save to open the copy after saving."));
		// The repick after a declined overwrite RE-CREATES the dialog instead
		// of re-showing the same one: a re-shown reused dialog gets its edit
		// content, filter and checkbox rewritten asynchronously by the
		// platform (the confirmed copy.foo resurfaced as copy.f, the checkbox
		// dropped), while a freshly constructed dialog is seeded through the
		// constructor exactly like the first one — directory, confirmed name,
		// filter and checkbox applied before any user input can exist.
		QString seed;
		// One state for the whole repick loop — see saveAs.
		SaveTypeDialogState saveTypes = saveTypeStateFor(page->doc->language, _preferences);
		for (;;)
		{
			if (seed.isEmpty())
				seed = QDir(initialDir()).filePath(saveTypeStartName(page->suggestedPath(), saveTypes));
			saveTypes.seedName = QFileInfo(seed).fileName();
			QFileDialog dialog(this, NppUiLanguage::commandCaption(IDM_FILE_SAVECOPYAS), seed);
			prepareSaveTypeDialog(dialog, saveTypes);
			dialog.setAcceptMode(QFileDialog::AcceptSave);
			dialog.setFileMode(QFileDialog::AnyFile);
			// The dialog confirmation is suppressed exactly like the session
			// save: the final path is confirmed ourselves exactly once with the
			// revision pinned before the prompt (этап 141a). This also keeps the
			// Shift of the confirming Save click intact — the in-dialog overwrite
			// confirmation used to consume the modifier before exec returned.
			dialog.setOption(QFileDialog::DontConfirmOverwrite, true);
			auto *tipTimer = new QTimer(&dialog);
			QObject::connect(tipTimer, &QTimer::timeout, &dialog, [&dialog, tip] {
				if (auto *box = dialog.findChild<QDialogButtonBox *>())
					for (auto *button : box->buttons())
						if (box->buttonRole(button) == QDialogButtonBox::AcceptRole)
							button->setToolTip(tip);
				for (auto *top : QApplication::topLevelWidgets())
				{
					if (!top->isVisible())
						continue;
					bool kfile = false;
					for (auto *part : top->findChildren<QWidget *>())
						if (part->inherits("KFileWidget"))
							kfile = true;
					if (!kfile)
						continue;
					for (auto *button : top->findChildren<QPushButton *>())
					{
						const auto label = NppUiLanguage::plainCaption(button->text());
						if (button->isVisible() && (button->toolTip() == QStringLiteral("Save data")
							|| label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
							button->setToolTip(tip);
					}
				}
			});
			tipTimer->start(30);
			QString path;
			const int copyExecResult = dialog.exec();
			const bool accepted = copyExecResult == QDialog::Accepted && !dialog.selectedFiles().isEmpty();
			if (saveTypes.appendBox)
				NppSaveFilters::storeCheckboxState(_preferences, saveTypes.appendBox->isChecked());
			else if (saveTypes.nativeAppend >= 0)
				NppSaveFilters::storeCheckboxState(_preferences, saveTypes.nativeAppend == 1);
			if (accepted)
			{
				path = saveTypeFinalPath(dialog.selectedFiles().constFirst(), dialog, saveTypes);
			}
			// GetKeyState(VK_SHIFT) of the original is read right after the
			// dialog closes — the modifier state at the confirming click,
			// latched BEFORE any overwrite question of our own (этап 141a).
			const bool openCopy = !path.isEmpty()
				&& QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
			rememberUsedDir(!path.isEmpty() ? QFileInfo(path).absolutePath() : dialog.directory().absolutePath());
			if (path.isEmpty() || !invoking || invoking->doc != invokingDoc || !tabsFor(page))
				return;
			bool repick = false;
			if (!writeFile(page, path, true, false, &repick))
			{
				if (!repick || !invoking || invoking->doc != invokingDoc || !tabsFor(page))
					return;
				// The confirmed final path seeds the fresh dialog verbatim.
				saveTypeCarryState(saveTypes, dialog, path);
				seed = path;
				continue;
			}
			// doOpen + switchToFile of the original: only a successful write
			// of a shift-confirmed copy opens and activates the written file.
			// A final cancel or refusal opens nothing. The invoking document
			// is never consumed as the replaceable single empty draft.
			if (openCopy && invoking && invoking->doc == invokingDoc)
				openPaths({path}, false, page);
			return;
		}
	});
	addEncodingMenu();
	for (auto [id, mode] : {std::pair{IDM_FORMAT_TODOS, SC_EOL_CRLF}, std::pair{IDM_FORMAT_TOUNIX, SC_EOL_LF},
		std::pair{IDM_FORMAT_TOMAC, SC_EOL_CR}})
	{
		onCommand(id, [this, mode] {
			auto *page = currentDocument();
			page->send(SCI_SETEOLMODE, mode);
			page->send(SCI_CONVERTEOLS, mode);
			page->doc->info.endings = mode == SC_EOL_CRLF ? "CRLF" : mode == SC_EOL_CR ? "CR" : "LF";
			updateActiveInfo(page);
		});
	}
	_saveAllAction = onCommand(IDM_FILE_SAVEALL, &PreviewWindow::saveAll);
	onCommand(IDM_FILE_CLOSE, [this] { closeTab(_tabs->currentIndex()); });
	auto *reload = onCommand(IDM_FILE_RELOAD, &PreviewWindow::reloadFile);
	// Desktop associations can change while a document stays open.
	const auto refreshFileMenu = [this] { refreshDiskActions(true); };
	connect(qobject_cast<QMenu *>(reload->parent()), &QMenu::aboutToShow, this, refreshFileMenu);
	connect(&_absentDirectory, &QFileSystemWatcher::directoryChanged, this, [this] { refreshDiskActions(); });
	for (int id : {IDM_FILE_CLOSEALL, IDM_FILE_CLOSEALL_BUT_CURRENT, IDM_FILE_CLOSEALL_TOLEFT,
		IDM_FILE_CLOSEALL_TORIGHT, IDM_FILE_CLOSEALL_UNCHANGED, IDM_FILE_CLOSEALL_BUT_PINNED})
		onCommand(id, [this, id] { closeGroup(id); });
	onCommand(IDM_FILE_EXIT, &QWidget::close);
	_views = {new DocumentTabs(this), new DocumentTabs(this)};
	_tabs = _views[0];
	_splitter = new EditorSplitter(_preferences, *_views[0], *_views[1], this);
	auto *central = new QWidget(this);
	auto *centralLayout = new QVBoxLayout(central);
	centralLayout->setContentsMargins(0, 0, 0, 0);
	centralLayout->setSpacing(0);
	_incrementalFind = new IncrementalFindBar(central, &_preferences);
	_incrementalFind->editor = [this]() -> ScintillaEditBase * { return currentDocument(); };
	_incrementalFind->refocus = [this] {
		activateWindow();
		if (auto *editor = currentDocument())
			editor->setFocus();
	};
	// NPPM_INTERNAL_INCSEARCHBARPOSITION of the original: the bar is docked above
	// or below the editor area and the position persists in the find history.
	if (_incrementalFind->atTop())
	{
		centralLayout->addWidget(_incrementalFind);
		centralLayout->addWidget(_splitter, 1);
	}
	else
	{
		centralLayout->addWidget(_splitter, 1);
		centralLayout->addWidget(_incrementalFind);
	}
	_incrementalFind->relocate = [this, centralLayout](bool atTop) {
		centralLayout->removeWidget(_incrementalFind);
		centralLayout->insertWidget(atTop ? 0 : 1, _incrementalFind);
	};
	// The large-file protection notice of the port: upstream silently skips
	// both the periodic snapshot contents and the backup-on-save copy of a
	// large file, so the user must know the document is not protected. The
	// bar is non-modal, never grabs the focus, hides per document and simply
	// follows the active tab — no dialogs on switching.
	_largeFileNotice = new QFrame(central);
	_largeFileNotice->setObjectName(QStringLiteral("largeFileNotice"));
	_largeFileNotice->setFrameShape(QFrame::StyledPanel);
	_largeFileNotice->setAutoFillBackground(true);
	{
		auto *noticeLayout = new QHBoxLayout(_largeFileNotice);
		noticeLayout->setContentsMargins(6, 2, 6, 2);
		auto *text = new QLabel(NppUiLanguage::port("large-file.notice"), _largeFileNotice);
		text->setObjectName(QStringLiteral("largeFileNoticeText"));
		text->setWordWrap(true);
		noticeLayout->addWidget(text, 1);
		auto *dismiss = new QToolButton(_largeFileNotice);
		dismiss->setObjectName(QStringLiteral("largeFileNoticeDismiss"));
		dismiss->setText(QStringLiteral("×"));
		dismiss->setToolTip(NppUiLanguage::port("large-file.notice-dismiss"));
		dismiss->setFocusPolicy(Qt::NoFocus);
		dismiss->setAutoRaise(true);
		connect(dismiss, &QToolButton::clicked, this, [this] {
			if (auto *page = currentDocument())
				page->doc->largeNoticeDismissed = true;
			updateLargeFileNotice();
		});
		noticeLayout->addWidget(dismiss);
	}
	_largeFileNotice->hide();
	centralLayout->insertWidget(centralLayout->indexOf(_splitter), _largeFileNotice);
	setCentralWidget(central);
	// DocumentPeeker of the original: one reusable non-activating snapshot
	// popup per window. Both tab strips report their hover into the same
	// pair of handlers — the original resolves the view from the notification
	// inside one handler exactly the same way.
	_peeker = new DocumentPeeker(this);
	for (auto *view : _views)
	{
		view->setDocumentMode(true);
		view->setCommandsActive(view == _tabs);
		view->tabPeekHovered = [this](QWidget *widget) { peekHoveredTab(static_cast<DocumentPage *>(widget)); };
		view->tabPeekEnded = [this] { endDocumentPeek(); };
		connect(view, &QTabWidget::currentChanged, this, [this] { endDocumentPeek(); });
		view->activated = [this, view] { selectView(view); };
		view->canTransfer = [](QWidget *page) { return !static_cast<DocumentPage *>(page)->doc->unavailable; };
		// TaskListDlg rows of the original show Buffer::getFullPathName.
		view->switcherPath = [](QWidget *page) { return printFilePath(static_cast<DocumentPage *>(page)); };
		view->transferRequested = [this](QWidget *page, bool clone) { transferPage(static_cast<DocumentPage *>(page), clone); };
		view->dragOutRequested = [this](QWidget *page, const QPoint &global, bool clone) {
			auto *doc = static_cast<DocumentPage *>(page);
			// CannotMoveDoc of the original (NppNotification.cpp:840): an
			// attempt to move a modified document out of the window answers
			// with the upstream message instead of travelling — the disk
			// revision is not the user's current text and must never masquerade
			// as it. Untitled and unavailable documents stay silent exactly
			// like the menu walls of docOpenInNewInstance do.
			if (doc && doc->doc->source == Source::File && doc->isDirty() && !doc->doc->unavailable)
			{
				QMessageBox::warning(this, NppUiLanguage::message("CannotMoveDoc", "title"),
					NppUiLanguage::message("CannotMoveDoc", "message"));
				return;
			}
			openInNewInstance(doc, !clone, &global);
		};
		view->externalDragGesture = [this](QWidget *page) {
			return performExternalTabDrag(static_cast<DocumentPage *>(page));
		};
		// The same walls as docOpenInNewInstance, asked before any drag
		// object exists: only a clean saved file document may cross the
		// frame into real drag-and-drop.
		view->externalDragEligible = [](QWidget *page) {
			auto *doc = static_cast<DocumentPage *>(page);
			return doc && doc->doc->source == Source::File && !doc->isDirty() && !doc->doc->unavailable;
		};
		view->pinnedChanged = [this, view](QWidget *widget, bool pinned) {
			auto *page = static_cast<DocumentPage *>(widget);
			auto *other = otherView(view);
			if (auto *peer = peerIn(page, other); peer && other->isPinned(peer) != pinned)
				other->setPinned(peer, pinned);
			queueSnapshot();
		};
		_tabColourStyles.append(new TabColours(*view->tabBar(), _menus));
	}
	_splitter->showViews(true, false);
	_tabPreferences = std::make_unique<TabPreferences>(_preferences, *_views[0], _views[1]);
	addEditMenu();
	addViewMenu();
	_viewOptions = new ViewOptions(_menus, _preferences, *_views[0], _views[1]);
	addSearchMenu();
	for (int id : NppBookmarks::commandIds)
		onCommand(id, [this, id] { NppBookmarks::execute(*currentDocument(), id); });
	addTabMenu();
	for (auto *view : _views)
		connect(new TabContext(*view, _menus), &QMenu::aboutToShow, this, refreshFileMenu);
	addDocumentListPanel();
	addWorkspacePanel();
	addProjectPanels();
	addDocumentMapPanel();
	addFunctionListPanel();
	setAcceptDrops(true);
	_recentFiles = new RecentFiles(_menus, _preferences, [this](const QStringList &paths) { openPaths(paths); });
	addLanguageActions();
	// init() of the original: one of the two static language-menu layouts is
	// removed at startup and the excluded commands are deleted from whichever
	// arrangement stays. Within the session only the exclusion set may move.
	_languageMenuCompactSession = NppLanguageMenu::compact(_preferences);
	restructureLanguageMenu();
	_navigation = new NppNavigation(this, _menus, [this] { return currentDocument(); }, [this] {
		auto *page = currentDocument();
		return !page || NppPerformance::allowed(_preferences, page->doc->largeFile, NppPerformance::allowBraceMatchKey);
	});
	addPreferencesMenu();
	addToolBar(Qt::TopToolBarArea, new EditorToolBar(_menus, this));

	_editorStatus = new EditorStatus(this, [this](EditorStatus::Part part, QPoint at) {
		using Part = EditorStatus::Part;
		int id = 0;
		switch (part)
		{
			case Part::Language: id = IDM_LANG_TEXT; break;
			case Part::Endings: id = IDM_FORMAT_TODOS; break;
			case Part::Charset: id = IDM_FORMAT_CONV2_AS_UTF_8; break;
			case Part::Size: _menus.command(IDM_VIEW_SUMMARY)->trigger(); return;
			case Part::Position: _menus.command(IDM_SEARCH_GOTOLINE)->trigger(); return;
			case Part::Typing: return;
		}
		if (auto *menu = qobject_cast<QMenu *>(_menus.command(id)->parent()))
			menu->popup(at);
	});
	setStatusBar(_editorStatus);
	connect(&_backupTimer, &QTimer::timeout, this, &PreviewWindow::periodicSnapshot);
	for (auto *view : _views)
	{
		view->taskListEnabled = [this] { return _preferences.value(docSwitcherKey, true).toBool(); };
		view->mruEnabled = [this] { return _preferences.value(docSwitcherMRUKey, true).toBool(); };
		connect(view->tabBar(), &QTabBar::tabMoved, this, [this] {
			queueDocumentListRefresh();
			queueSnapshot();
		});
		connect(view, &QTabWidget::currentChanged, this, [this, view](int index) {
			if (view == _tabs && index >= 0)
			{
				auto *editor = static_cast<DocumentPage *>(view->widget(index));
				statusBar()->clearMessage();
				updateActiveInfo(editor);
				trackWorkingDir(editor);
				queueFileCheck();
				editor->setFocus();
			}
			queueSnapshot();
			queueMapReload();
			queueFunctionListReload();
		});
		connect(view, &QTabWidget::tabCloseRequested, this, [this, view](int index) {
			selectView(view);
			closeTab(index);
		});
		connect(view, &QTabWidget::tabBarDoubleClicked, this, [this, view](int index) {
			if (index < 0)
			{
				selectView(view);
				addDocument(Source::Untitled);
			}
		});
	}
	connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *focus) {
		for (auto *view : _views)
			if (focus && view->isAncestorOf(focus))
				selectView(view);
	});

	// The GUIConfig startup state of the original: hidden menu bar, hidden
	// right quick commands and hidden status bar are applied before the first
	// show, and the Alt/F10 access filter starts watching immediately — with
	// the bar hidden it is the only menu access, exactly like the original.
	_menuAccess.activate = [this](bool f10) { menuAccessKey(f10); };
	_menuAccess.navigate = [this](int key) { return menuHop(key); };
	qApp->installEventFilter(&_menuAccess);
	applyMenuVisibility();
	applyStatusBarVisibility();
	applyRightShortcutsVisibility();
	applyToolBarVisuals();
	applyToolBarVisibility();

	resize(qMin(screen()->availableGeometry().width(), qMax(810, menuBar()->sizeHint().width() + 12)), 550);
}
}


extern "C" int open_window(int argc, char **argv, TrackEdit track, EditorGone editorGone, ForgetDocument forget, ExportSpellings exportSpellings, Load load, Restore restore, Save save, Search search, FindMatches matches, CollectStats stats, NppLineSort::Sort sort, FileLoader fileLoader)
{
	if (argc > 1 && std::strcmp(argv[1], "--linux-run-picker") == 0)
		return runFilePickerMain(argc, argv);
	const QLocale regionalFormats;
	const auto &catalog = NppUiLanguage::catalog(QFile::decodeName(argv[0]));
	if (!catalog.ready)
	{
		qCritical("Cannot load the interface language pack (ui-languages.rcc).");
		return 1;
	}
	NppAutoCompletion::registerDictionaries(QFile::decodeName(argv[0]));
	const auto language = catalog.languages.value(catalog.id).toObject();
	const auto locale = language.value("locale").toString();
	// KDE's platform theme loads button translations while QApplication is constructed.
	// KIO also reads LANGUAGE when the user opens the native file chooser.
	qtPlatformLanguage().applyEnvironment(locale);
	QApplication app(argc, argv);
	if (QGuiApplication::desktopFileName().isEmpty())
		QGuiApplication::setDesktopFileName(QStringLiteral("kuspad-plus-plus"));
	// The ini path is resolved once, here, while the profile is healthy: even
	// a bare QSettings constructor in a window where the ini is unreadable
	// hollows the shared settings cache (proven by spike), so the save
	// refusal path must only ever read the cached value.
	(void)NppStyleTheme::settingsFilePath();
	{
		// Dialog Font of the General page, applied once at startup exactly like
		// the original's restart requirement. Family and size are independent
		// settings like the original's DEFAULT_DLG_FONT pair: each unconfigured
		// half comes from the system dialog font, so changing only the size or
		// only the family is honoured in full. The safe Linux fallback: a
		// family this machine no longer has degrades to the system family
		// instead of silently substituting a lookalike — the configured size
		// still applies — and the size is clamped to the original's 8..24
		// combo range.
		const QSettings startupSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		const QString configuredFamily = startupSettings.value(dialogFontNameKey).toString();
		const int configuredSize = startupSettings.value(dialogFontSizeKey, 0).toInt();
		if (!configuredFamily.isEmpty() || configuredSize)
		{
			const QFont system = QApplication::font("QDialog");
			QString family = system.family();
			if (!configuredFamily.isEmpty() && QFontDatabase::families().contains(configuredFamily))
				family = configuredFamily;
			int size = system.pointSize();
			if (configuredSize >= 8 && configuredSize <= 24)
				size = configuredSize;
			app.installEventFilter(new DialogFontFilter(QFont(family, size), &app));
		}
	}
	QLocale::setDefault(regionalFormats);
	app.setLayoutDirection(language.value("rtl").toBool() ? Qt::RightToLeft : Qt::LeftToRight);
	qtPlatformLanguage().install(locale);
	auto loadAppIcon = []() {
		QImageReader reader(QStringLiteral(":/app/kuspad.ico"));
		QMap<int, QImage> best;
		const int count = reader.imageCount();
		for (int i = 0; i < count; ++i)
		{
			if (!reader.jumpToImage(i))
				continue;
			QImage img = reader.read();
			if (img.isNull() || img.width() != img.height())
				continue;
			const auto it = best.constFind(img.width());
			if (it == best.constEnd() || img.depth() > it->depth())
				best.insert(img.width(), img);
		}
		QIcon icon;
		for (const QImage &img : std::as_const(best))
			icon.addPixmap(QPixmap::fromImage(img));
		return icon.isNull() ? QIcon(QStringLiteral(":/app/kuspad.ico")) : icon;
	};
	// The embedded approved artwork is the primary icon, not a fallback: a
	// theme lookup would gladly pick a stale chameleon of an older system-wide
	// installation from /usr/share/icons/hicolor, and the portable build must
	// never present itself with the wrong product image. The hicolor files of
	// the package use the machine name kuspad-plus-plus for the desktop
	// contract — the window icon simply never depends on what happens to
	// be installed there.
	app.setWindowIcon(loadAppIcon());
	const auto input = parseCommandLineArgs(app.arguments().mid(1));
	const auto &paths = input.paths;
	const bool demo = input.demo, noSession = input.noSession, openSession = input.openSession, monitor = input.monitor,
		foldersAsWorkspace = input.foldersAsWorkspace;
	const auto &transferAck = input.transferAck;
	const int cmdlineX = input.x, cmdlineY = input.y;
	// isPointValid() of the original: the point counts only when BOTH -x and -y were given.
	const bool cmdlinePos = input.xValid && input.yValid;

	// winmain.cpp mono-instance handoff: unless the user or the command line
	// asked for a separate instance (-multiInst, the Always-in-multi-instance
	// choice, or the port's own --demo scratch mode), a second launch forwards
	// its exact argument vector and working directory to the running first
	// instance and exits — exactly like the explorer "Edit with Notepad++"
	// route of the original. The acknowledgement comes back only after the
	// receiver really processed the request; without it this process simply
	// continues as a full instance of its own, so a request is never lost.
	const QSettings instanceSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	const int instanceMode = NppInstance::mode(instanceSettings);
	const bool mayForward = !demo && !input.multiInst && instanceMode != NppInstance::Multi;
	const QByteArray instanceSocket = NppInstance::socketName(instanceSettings);
	QList<QByteArray> rawArguments;
	for (int i = 1; i < argc; ++i)
		rawArguments.append(QByteArray(argv[i]));
	const QByteArray rawCwd = QFile::encodeName(QDir::currentPath());
	// Exactly-once bookkeeping: the moment this request's bytes fully left
	// the process they may already belong to the running instance — they are
	// never written to any socket again, no matter how the rest unfolds.
	bool payloadSent = false, nobodyAnswered = false;
	if (mayForward)
	{
		// One attempt before any window exists: the common case of an already
		// running instance exits here. When nobody listens yet this may be a
		// simultaneous-startup race, which the bind below resolves decisively.
		const auto first = NppInstance::send(instanceSocket, rawCwd, rawArguments);
		if (first == NppInstance::Handoff::Delivered)
			return 0;
		payloadSent = first == NppInstance::Handoff::SentUnconfirmed;
		nobodyAnswered = first == NppInstance::Handoff::NoServer;
	}
	PreviewWindow window(track, editorGone, forget, exportSpellings, load, restore, save, search, matches, stats, sort, fileLoader);
	window.setCommandLineNoSession(noSession);
	// The nppInstance mutex role of the original: every real editing process —
	// including -multiInst and -nosession ones — may become the first instance
	// later launches forward to. Only --demo scratch windows never serve.
	std::unique_ptr<NppInstance::Server> instanceServer;
	if (!demo)
		instanceServer = std::make_unique<NppInstance::Server>(instanceSocket,
			[&window](const QByteArray &cwd, const QList<QByteArray> &args) { window.receiveHandoff(cwd, args); });
	if (mayForward && instanceServer && !instanceServer->listening() && !payloadSent && nobodyAnswered)
	{
		// Someone else won the bind race while this process was starting and
		// nothing was transmitted yet: deliver and leave. The retry is only
		// legitimate exactly because no byte ever left this process — after a
		// completed write the ownership protocol of the receiver decides, and
		// re-sending would be the classic duplicated execution.
		const auto retryDeadline = QDateTime::currentMSecsSinceEpoch() + 6000;
		for (;;)
		{
			// The remaining budget is handed to the exchange itself: the total
			// wait — every connect, write and read of every attempt together —
			// stays inside one monotonic bound. Only a nobody-answered outcome
			// is worth another attempt at all: a peer that accepted the connect
			// but never confirmed is catatonic, and writing to it again would
			// just stall inside the same frozen buffers.
			const qint64 left = retryDeadline - QDateTime::currentMSecsSinceEpoch();
			if (left <= 0)
				break;
			const auto result = NppInstance::send(instanceSocket, rawCwd, rawArguments, static_cast<int>(left));
			if (result == NppInstance::Handoff::Delivered)
				return 0;
			if (result != NppInstance::Handoff::NoServer)
				break;
			QThread::msleep(200);
		}
	}
	if (mayForward && instanceServer && !instanceServer->listening())
	{
		// The channel belongs to a peer that provably cannot confirm: either
		// it is frozen (its acknowledgement never came inside the bound, so
		// its ownership protocol will drop the queued copy the moment it
		// revives — the send fails against the long-closed channel) or it is
		// dead without releasing the name yet. Continuing as a full instance
		// is therefore both exactly-once and never a silent loss. This
		// instance simply cannot serve as the handoff target itself.
		instanceServer.reset();
		std::fprintf(stderr, "kuspad-plus-plus: the running instance did not accept the handoff; continuing as a separate instance\n");
	}
	if (!window.startSession(noSession || demo, demo, monitor))
		return 1;
	if (foldersAsWorkspace)
		window.openWorkspace(paths, true);
	else if (openSession && paths.size() == 1)
	{
		// loadCommandlineParams of the original: the session interpretation
		// is allowed only for exactly one file, and only a completely read
		// session may ever be written back automatically on exit.
		bool complete = false;
		QByteArray contentHash;
		if (window.loadSessionFile(paths.first(), &complete, &contentHash) && complete && instanceMode == NppInstance::SessionInInstance)
			window.trackLoadedSession(paths.first(), contentHash);
	}
	else if (openSession)
		window.openPaths(paths, monitor);
	else
		window.openPaths(paths, monitor);
	applyCommandLineDocumentOptions(window, input);
	if (!transferAck.isEmpty())
	{
		// The instance-transfer handshake: the parent keeps its copy of the
		// document until the private channel reports exactly which disk
		// revision this process actually loaded — the same content digest the
		// session store uses, so a moved or replaced file can never match by
		// accident. Nothing is written to any path: the answer is a few bytes
		// on the abstract socket the parent owns for this one transfer, and
		// a failed load simply sends nothing — the parent then keeps its
		// original, which is the safe side.
		if (auto *page = window.currentDocumentPublic())
			if (!page->doc->diskStamp.isEmpty() && page->doc->source == Source::File)
			{
				const int fd = transferSocket(transferAck.toUtf8(), false);
				if (fd >= 0)
				{
					const auto answer = page->doc->diskStamp.toUtf8() + '\n';
					size_t sent = 0;
					while (sent < static_cast<size_t>(answer.size()))
					{
						const auto written = ::write(fd, answer.constData() + sent, answer.size() - sent);
						if (written <= 0)
							break;
						sent += written;
					}
					::close(fd);
				}
			}
	}
	if (cmdlinePos)
	{
		const auto frame = window.frameGeometry();
		QPoint target(input.xValid ? cmdlineX : frame.x(), input.yValid ? cmdlineY : frame.y());
		// Notepad_plus_Window.cpp init of the original, after 2ccef4531: a drop
		// landing within 10px of the work-area right or bottom edge shifts the
		// window back by 170 so a part of its title bar always stays reachable —
		// the monitor is resolved for the drop point itself, which is what makes
		// a right-side X11 monitor work. Qt screens already span the complete
		// X11 multi-monitor layout, negative coordinates included.
		auto *screen = QGuiApplication::screenAt(target);
		if (!screen)
		{
			// MONITOR_DEFAULTTONEAREST is NOT the primary monitor: a drop into
			// the gap between two monitors belongs to the geometrically nearest
			// one — distance to each screen's rectangle, zero inside.
			qint64 best = -1;
			for (auto *candidate : QGuiApplication::screens())
			{
				const auto g = candidate->geometry();
				const qint64 dx = qMax<qint64>(0, qMax(g.left() - target.x(), target.x() - (g.left() + g.width())));
				const qint64 dy = qMax<qint64>(0, qMax(g.top() - target.y(), target.y() - (g.top() + g.height())));
				const qint64 distance = dx * dx + dy * dy;
				if (best < 0 || distance < best)
				{
					best = distance;
					screen = candidate;
				}
			}
		}
		if (screen)
		{
			const auto work = screen->availableGeometry();
			// Win32 RECT edges are EXCLUSIVE (right = left + width) while
			// QRect::right()/bottom() are inclusive (one pixel less) — the
			// upstream comparison against rcWork.right is reproduced against
			// x()+width() here, not against the inclusive right().
			const qint64 rightEdge = static_cast<qint64>(work.x()) + work.width();
			const qint64 bottomEdge = static_cast<qint64>(work.y()) + work.height();
			if (target.x() > rightEdge - 10)
				target.setX(target.x() - 170);
			if (target.y() > bottomEdge - 10)
				target.setY(target.y() - 170);
		}
		// On Wayland the compositor owns top-level placement and silently
		// ignores client moves: the position simply cannot be honoured there.
		window.move(target);
	}
	if (!demo)
		window.finishStartup();
	const auto snapshot = qEnvironmentVariable("NPP_PREVIEW_SNAPSHOT");
	if (!snapshot.isEmpty())
		QTimer::singleShot(350, &window, [&window, snapshot] { window.grab().save(snapshot); });
	return app.exec();
}
