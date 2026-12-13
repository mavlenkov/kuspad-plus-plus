#pragma once

// Backup on save of PowerEditor/src/NppIO.cpp fileSave: before overwriting a
// named file in place the previous on-disk bytes are copied byte for byte to
// <name>.bak (simple) or nppBackup/<name>.<yyyy-MM-dd_HHmmss>.bak (verbose),
// optionally into a custom backup directory. The copy is atomic per backup
// path: a partially written or colliding copy never destroys the previous
// backup, and the destination directory is pinned by descriptor so swapped
// symlinks cannot redirect the write. SPDX-License-Identifier: GPL-3.0-or-later

#include <QDateTime>
#include <QFileInfo>
#include <QSettings>
#include <QString>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace NppBackupOnSave
{
enum class Mode { None = 0, Simple = 1, Verbose = 2 };

inline constexpr char modeKey[] = "Backup/OnSave";
inline constexpr char useCustomDirKey[] = "Backup/UseCustomDir";
inline constexpr char customDirKey[] = "Backup/CustomDir";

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

// Copy srcFd into a fresh temporary file inside dirFd, fsync it and publish
// atomically. `replace` selects the simple-mode overwrite semantic; verbose
// names are never overwritten — on collision a numeric suffix is appended
// before the .bak extension so two saves inside one timestamp second (or two
// same-named sources sharing a custom directory) each keep their backup.
inline bool publishCopy(int srcFd, const struct stat &srcStat, int dirFd, const QByteArray &finalName,
	bool replace, QString *error)
{
	QByteArray temp = "." + finalName + ".tmp." + QByteArray::number(static_cast<long long>(::getpid()));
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
			*error = QString::fromLocal8Bit(std::strerror(errno));
			return false;
		}
	}
	if (out < 0)
	{
		*error = QString::fromLocal8Bit(std::strerror(EEXIST));
		return false;
	}
	const auto fail = [&](int code) {
		closeFd(out);
		::unlinkat(dirFd, temp.constData(), 0);
		*error = QString::fromLocal8Bit(std::strerror(code));
		return false;
	};
	// The backup must not widen access: replicate the source permission bits
	// exactly (special bits stripped). The 0600 creation mode already covered
	// the copy window, so a failure here only matters when it widens access.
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
	// Publish. Simple mode replaces atomically; verbose never replaces — a
	// hard-link publish fails with EEXIST while the previous backup survives.
	QByteArray published = finalName;
	for (int collision = 0;; ++collision)
	{
		if (replace)
		{
			if (::renameat(dirFd, temp.constData(), dirFd, published.constData()) == 0)
				break;
			const int code = errno;
			::unlinkat(dirFd, temp.constData(), 0);
			*error = QString::fromLocal8Bit(std::strerror(code));
			return false;
		}
		if (::linkat(dirFd, temp.constData(), dirFd, published.constData(), 0) == 0)
		{
			::unlinkat(dirFd, temp.constData(), 0);
			break;
		}
		if (errno != EEXIST || collision >= 99)
		{
			const int code = errno;
			::unlinkat(dirFd, temp.constData(), 0);
			*error = QString::fromLocal8Bit(std::strerror(code));
			return false;
		}
		// <name>.<timestamp>-N.bak keeps the upstream shape except for the
		// deduplication infix required not to lose the colliding backup.
		QByteArray base = finalName;
		if (base.endsWith(".bak"))
			base.chop(4);
		published = base + "-" + QByteArray::number(collision + 1) + ".bak";
	}
	int dirsync;
	do { dirsync = ::fdatasync(dirFd); } while (dirsync < 0 && errno == EINTR);
	return true;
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
	const QByteArray dirBytes = QFile::encodeName(dir);
	struct stat scratch{};
	if (::stat(dirBytes.constData(), &scratch) != 0)
	{
		// Match upstream SHCreateDirectory: the nppBackup subfolder (or a
		// custom directory) is created on demand. A custom directory that the
		// user expects to exist is still created, exactly like the original.
		// Best effort chain creation like SHCreateDirectory; the real error
		// surfaces at the pinned open() below when the chain cannot be built.
		for (int slash = 1; slash < dirBytes.size(); ++slash)
			if (dirBytes.at(slash) == '/')
			{
				const QByteArray part = dirBytes.left(slash);
				if (::mkdir(part.constData(), 0777) != 0 && errno != EEXIST)
					break;
			}
		::mkdir(dirBytes.constData(), 0777);
	}
	int dirFd = ::open(dirBytes.constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (dirFd < 0)
	{
		*error = QString::fromLocal8Bit(std::strerror(errno));
		return false;
	}
	const QByteArray srcBytes = QFile::encodeName(source);
	int srcFd = ::open(srcBytes.constData(), O_RDONLY | O_CLOEXEC);
	if (srcFd < 0)
	{
		Detail::closeFd(dirFd);
		*error = QString::fromLocal8Bit(std::strerror(errno));
		return false;
	}
	struct stat srcStat{};
	bool ok = ::fstat(srcFd, &srcStat) == 0;
	if (!ok)
		*error = QString::fromLocal8Bit(std::strerror(errno));
	// Never overwrite the source through a path alias: if the existing backup
	// target is the very same inode as the source, publishing would corrupt or
	// replace the document itself.
	struct stat existing{};
	if (ok && ::fstatat(dirFd, finalName.constData(), &existing, AT_SYMLINK_NOFOLLOW) == 0
		&& existing.st_dev == srcStat.st_dev && existing.st_ino == srcStat.st_ino)
	{
		ok = false;
		*error = QStringLiteral("backup path resolves to the source file");
	}
	if (ok)
		ok = Detail::publishCopy(srcFd, srcStat, dirFd, finalName, settings.mode == Mode::Simple, error);
	Detail::closeFd(srcFd);
	Detail::closeFd(dirFd);
	return ok;
}
}
