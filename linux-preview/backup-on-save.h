#pragma once

// Backup on save of PowerEditor/src/NppIO.cpp fileSave: before overwriting a
// named file in place the previous on-disk bytes are copied byte for byte to
// <name>.bak (simple) or nppBackup/<name>.<yyyy-MM-dd_HHmmss>.bak (verbose),
// optionally into a custom backup directory. The copy is atomic per backup
// path: a partially written or colliding copy never destroys the previous
// backup, and the destination directory is pinned by descriptor so swapped
// symlinks cannot redirect the write. The final component of a custom backup
// directory (or of the nppBackup subfolder) is opened with O_NOFOLLOW: a
// destination replaced by a symlink is a backup failure, never a silent write
// into somebody else's folder. In a shared custom directory the simple-mode
// slots are owned through a user xattr carrying the absolute source path, so
// two documents sharing a file name keep separate backups across restarts
// even though the sources themselves are atomically replaced on every save;
// foreign or unidentified occupants of a slot are never overwritten.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QDateTime>
#include <QFile>
#include <QList>
#include <QFileInfo>
#include <QSettings>
#include <QString>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace NppBackupOnSave
{
enum class Mode { None = 0, Simple = 1, Verbose = 2 };

inline constexpr char modeKey[] = "Backup/OnSave";
inline constexpr char useCustomDirKey[] = "Backup/UseCustomDir";
inline constexpr char customDirKey[] = "Backup/CustomDir";

// User xattr naming the absolute source path a simple-mode backup in a shared
// custom directory belongs to. Stable across restarts and across the atomic
// replacement of the source itself, unlike the source inode.
inline constexpr char sourceXattr[] = "user.nppBackupSource";

struct Settings
{
	Mode mode = Mode::None;
	bool useCustomDir = false;
	QString customDir;
};

inline Settings read(const QSettings &prefs)
{
	Settings out;
	out.mode = static_cast<Mode>(std::clamp(prefs.value(QLatin1String(modeKey), 0).toInt(), 0, 2));
	out.useCustomDir = prefs.value(QLatin1String(useCustomDirKey), false).toBool();
	out.customDir = prefs.value(QLatin1String(customDirKey)).toString();
	return out;
}

// The directory the backup of `source` belongs to, exactly the upstream rule:
// the custom directory when enabled and non-empty, otherwise the file's own
// directory with the nppBackup subfolder for verbose mode.
inline QString targetDir(const QString &source, const Settings &settings)
{
	if (settings.useCustomDir && !settings.customDir.isEmpty())
		return settings.customDir;
	QString dir = QFileInfo(source).absolutePath();
	if (settings.mode == Mode::Verbose)
		dir += QStringLiteral("/nppBackup");
	return dir;
}

inline QString targetName(const QString &source, const Settings &settings, const QDateTime &now)
{
	const QString name = QFileInfo(source).fileName();
	if (settings.mode == Mode::Simple)
		return name + QStringLiteral(".bak");
	return name + QLatin1Char('.') + now.toString(QStringLiteral("yyyy-MM-dd_HHmmss")) + QStringLiteral(".bak");
}

namespace Detail
{
inline void closeFd(int &fd)
{
	if (fd >= 0)
		::close(fd);
	fd = -1;
}

inline QString errnoText(int code)
{
	return QString::fromLocal8Bit(std::strerror(code));
}

// Open the directory `dir` (absolute path) component by component, creating
// missing components fd-relatively like the upstream SHCreateDirectory.
// Intermediate components behave like any normal path lookup; the final
// component — the backup destination itself — is opened with O_NOFOLLOW when
// strictFinal is set, so a destination substituted by a symlink is an error
// rather than a silent write through it. Created components are real
// directories by construction.
inline int openDirFd(const QByteArray &dir, bool strictFinal, QString *error)
{
	int fd = ::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0)
	{
		*error = errnoText(errno);
		return -1;
	}
	QList<QByteArray> parts;
	for (const QByteArray &piece : dir.split('/'))
		if (!piece.isEmpty() && piece != ".")
			parts.append(piece);
	int index = 0;
	for (const QByteArray &part : parts)
	{
		++index;
		const bool last = index >= parts.size();
		int flags = O_RDONLY | O_DIRECTORY | O_CLOEXEC;
		if (last && strictFinal)
			flags |= O_NOFOLLOW;
		int next = ::openat(fd, part.constData(), flags);
		if (next < 0 && errno == ENOENT)
		{
			::mkdirat(fd, part.constData(), 0777);
			next = ::openat(fd, part.constData(), flags);
		}
		if (next < 0)
		{
			const int code = errno;
			closeFd(fd);
			*error = errnoText(code);
			return -1;
		}
		closeFd(fd);
		fd = next;
	}
	return fd;
}

// Resolve the directory the backup is published in, fd-pinned. Simple mode
// next to the document uses the document's own directory as-is: the backup
// lives wherever the document lives, exactly like the original. Verbose mode
// pins the nppBackup subfolder without following a substituted symlink, and a
// custom directory is resolved with a strict final component.
inline int openBackupDir(const QString &source, const Settings &settings, QString *error)
{
	if (settings.useCustomDir && !settings.customDir.isEmpty())
		return openDirFd(QFile::encodeName(settings.customDir), true, error);
	const QByteArray fileDir = QFile::encodeName(QFileInfo(source).absolutePath());
	if (settings.mode == Mode::Simple)
		return openDirFd(fileDir, false, error);
	int base = openDirFd(fileDir, false, error);
	if (base < 0)
		return -1;
	int fd = ::openat(base, "nppBackup", O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0 && errno == ENOENT)
	{
		::mkdirat(base, "nppBackup", 0777);
		fd = ::openat(base, "nppBackup", O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
	}
	closeFd(base);
	if (fd < 0)
		*error = errnoText(errno);
	return fd;
}

inline bool statSlot(int dirFd, const QByteArray &name, struct stat &out)
{
	return ::fstatat(dirFd, name.constData(), &out, AT_SYMLINK_NOFOLLOW) == 0;
}

// Read the owning source path of an existing backup slot. Empty when the slot
// carries no legible ownership record — such copies are never overwritten in
// a shared directory.
inline QByteArray slotOwner(int dirFd, const QByteArray &name)
{
	int fd = ::openat(dirFd, name.constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return {};
	char buffer[4096];
	const ssize_t got = ::fgetxattr(fd, sourceXattr, buffer, sizeof buffer - 1);
	::close(fd);
	if (got <= 0)
		return {};
	return QByteArray(buffer, static_cast<int>(got));
}

// Publish the fully written temporary file as `name`, replacing an existing
// regular entry atomically. Returns 0 on success, EEXIST when the slot is
// occupied and must not be replaced, or another errno on failure.
inline int publishReplace(int dirFd, const QByteArray &temp, const QByteArray &name)
{
	if (::renameat(dirFd, temp.constData(), dirFd, name.constData()) == 0)
		return 0;
	return errno;
}

// Publish the temporary file as `name` only when the slot is still free —
// atomically, so two processes can never both claim it. Returns 0 when the
// slot was claimed, EEXIST when it is (now) occupied, another errno on
// failure.
inline int publishClaim(int dirFd, const QByteArray &temp, const QByteArray &name)
{
	if (::linkat(dirFd, temp.constData(), dirFd, name.constData(), 0) == 0)
	{
		::unlinkat(dirFd, temp.constData(), 0);
		return 0;
	}
	return errno;
}

// Copy srcFd into a fresh temporary file inside dirFd and fsync it. The
// backup never widens access: the source permission bits are replicated
// exactly (special bits stripped) over the 0600 creation mode. When owner
// is non-empty the owning source path is recorded in the slot xattr.
inline bool writeCopy(int srcFd, const struct stat &srcStat, int dirFd, const QByteArray &finalName,
	const QByteArray &owner, bool ownerRequired, QByteArray &temp, QString *error)
{
	temp = "." + finalName + ".tmp." + QByteArray::number(static_cast<long long>(::getpid()));
	int out = -1;
	for (int attempt = 0; attempt < 100; ++attempt)
	{
		const QByteArray candidate = attempt ? temp + "." + QByteArray::number(attempt) : temp;
		out = ::openat(dirFd, candidate.constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
		if (out >= 0)
		{
			temp = candidate;
			break;
		}
		if (errno != EEXIST)
		{
			*error = errnoText(errno);
			return false;
		}
	}
	if (out < 0)
	{
		*error = errnoText(EEXIST);
		return false;
	}
	const auto fail = [&](int code) {
		closeFd(out);
		::unlinkat(dirFd, temp.constData(), 0);
		*error = errnoText(code);
		return false;
	};
	if (!owner.isEmpty() && ::fsetxattr(out, sourceXattr, owner.constData(), owner.size(), 0) != 0 && ownerRequired)
		return fail(errno);
	if (::fchmod(out, srcStat.st_mode & 0777) != 0)
		return fail(errno);
	char buffer[256 * 1024];
	off_t offset = 0;
	for (;;)
	{
		ssize_t got;
		do { got = ::pread(srcFd, buffer, sizeof buffer, offset); } while (got < 0 && errno == EINTR);
		if (got < 0)
			return fail(errno);
		if (got == 0)
			break;
		offset += got;
		ssize_t written = 0;
		while (written < got)
		{
			ssize_t put;
			do { put = ::write(out, buffer + written, got - written); } while (put < 0 && errno == EINTR);
			if (put < 0)
				return fail(errno);
			written += put;
		}
	}
	int synced;
	do { synced = ::fdatasync(out); } while (synced < 0 && errno == EINTR);
	if (synced < 0)
		return fail(errno);
	closeFd(out);
	return true;
}

inline void syncDir(int dirFd)
{
	int dirsync;
	do { dirsync = ::fdatasync(dirFd); } while (dirsync < 0 && errno == EINTR);
}
}

// Copy the current on-disk bytes of `source` to its backup location. Returns
// true when no backup is needed (mode None) or a complete copy was published.
// On failure `target` still names the intended backup path for the upstream
// FileBackupFailed message and `error` describes the system reason.
inline bool perform(const QString &source, const QSettings &prefs, QString *target, QString *error)
{
	const Settings settings = read(prefs);
	if (settings.mode == Mode::None)
		return true;
	const QString dir = targetDir(source, settings);
	const QByteArray finalName = QFile::encodeName(targetName(source, settings, QDateTime::currentDateTime()));
	*target = dir + QLatin1Char('/') + QString::fromLocal8Bit(finalName);
	int dirFd = Detail::openBackupDir(source, settings, error);
	if (dirFd < 0)
		return false;
	const auto fail = [&](const QString &reason) {
		Detail::closeFd(dirFd);
		*error = reason;
		return false;
	};
	const QByteArray srcBytes = QFile::encodeName(source);
	int srcFd = ::open(srcBytes.constData(), O_RDONLY | O_CLOEXEC);
	if (srcFd < 0)
		return fail(Detail::errnoText(errno));
	bool ok = true;
	struct stat srcStat{};
	if (::fstat(srcFd, &srcStat) != 0)
	{
		*error = Detail::errnoText(errno);
		ok = false;
	}
	// Never overwrite the source through a path alias: if the existing backup
	// target is the very same inode as the source, publishing would corrupt or
	// replace the document itself.
	struct stat existing{};
	if (ok && Detail::statSlot(dirFd, finalName, existing)
		&& existing.st_dev == srcStat.st_dev && existing.st_ino == srcStat.st_ino)
	{
		*error = QStringLiteral("backup path resolves to the source file");
		ok = false;
	}
	if (ok)
	{
		const bool shared = settings.useCustomDir && !settings.customDir.isEmpty();
		const QByteArray owner = shared ? srcBytes : QByteArray();
		QByteArray temp;
		if (!Detail::writeCopy(srcFd, srcStat, dirFd, finalName, owner, shared, temp, error))
			ok = false;
		else if (settings.mode == Mode::Verbose)
		{
			// Verbose never replaces: colliding timestamps (fast saves) or
			// same-named sources in one pool are deduplicated with a numeric
			// infix instead of losing either copy.
			QByteArray published = finalName;
			bool done = false;
			for (int collision = 0; collision < 100 && !done; ++collision)
			{
				const int rc = Detail::publishClaim(dirFd, temp, published);
				if (rc == 0)
					done = true;
				else if (rc != EEXIST)
				{
					::unlinkat(dirFd, temp.constData(), 0);
					*error = Detail::errnoText(rc);
					ok = false;
					break;
				}
				else
				{
					QByteArray base = finalName;
					if (base.endsWith(".bak"))
						base.chop(4);
					published = base + "-" + QByteArray::number(collision + 1) + ".bak";
				}
			}
			if (!done && ok)
			{
				::unlinkat(dirFd, temp.constData(), 0);
				*error = Detail::errnoText(EEXIST);
				ok = false;
			}
		}
		else if (!shared)
		{
			// Simple backup next to the document: exactly one source of this
			// name exists in this directory, so the slot belongs to it and is
			// atomically replaced on every save — the upstream rotation. A
			// foreign occupant (symlink, fifo, device, directory) is never
			// destroyed or followed: the backup simply fails.
			if (Detail::statSlot(dirFd, finalName, existing) && !S_ISREG(existing.st_mode))
			{
				::unlinkat(dirFd, temp.constData(), 0);
				*error = QStringLiteral("backup path is occupied by a non-regular file");
				ok = false;
			}
			else if (const int rc = Detail::publishReplace(dirFd, temp, finalName))
			{
				::unlinkat(dirFd, temp.constData(), 0);
				*error = Detail::errnoText(rc);
				ok = false;
			}
		}
		else
		{
			// Simple backup in a shared custom directory: the first free slot
			// keeps the upstream <name>.bak shape, further sources of the same
			// name take <name>-N.bak. A slot is reused only when its ownership
			// xattr names this very source — unidentified or foreign occupants
			// are left alone. Atomic claim/replace keeps two concurrent
			// processes correct.
			bool done = false;
			for (int slot = 0; slot < 100 && !done; ++slot)
			{
				QByteArray candidate = finalName;
				if (slot)
				{
					candidate = finalName;
					if (candidate.endsWith(".bak"))
						candidate.chop(4);
					candidate += "-" + QByteArray::number(slot) + ".bak";
				}
				if (!Detail::statSlot(dirFd, candidate, existing))
				{
					const int rc = Detail::publishClaim(dirFd, temp, candidate);
					if (rc == 0)
						done = true;
					else if (rc != EEXIST)
					{
						::unlinkat(dirFd, temp.constData(), 0);
						*error = Detail::errnoText(rc);
						ok = false;
						break;
					}
					continue; // claimed by a concurrent process: re-inspect
				}
				if (!S_ISREG(existing.st_mode))
					continue; // foreign type in the pool: never destroyed
				if (Detail::slotOwner(dirFd, candidate) == owner)
				{
					const int rc = Detail::publishReplace(dirFd, temp, candidate);
					if (rc == 0)
						done = true;
					else
					{
						::unlinkat(dirFd, temp.constData(), 0);
						*error = Detail::errnoText(rc);
						ok = false;
					}
				}
			}
			if (!done && ok)
			{
				::unlinkat(dirFd, temp.constData(), 0);
				*error = QStringLiteral("no free backup slot in the custom directory");
				ok = false;
			}
		}
		if (ok)
			Detail::syncDir(dirFd);
	}
	Detail::closeFd(srcFd);
	Detail::closeFd(dirFd);
	return ok;
}
}
