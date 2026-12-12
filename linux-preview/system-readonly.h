#pragma once

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <QFile>
#include <QString>

namespace NppSystemReadOnly
{
constexpr mode_t writeMask = S_IWUSR | S_IWGRP | S_IWOTH;
constexpr mode_t permissionsMask = 07777;

struct Result
{
	bool ok = false;
	bool missing = false;
	bool identityChanged = false;
	int error = 0;
	mode_t permissions = 0;
	QString identity;
	bool rememberValid = false;
	mode_t rememberedWriteBits = 0;
	QString memoryState;
};

inline QString identityOf(const struct stat &info)
{
	return QStringLiteral("%1:%2").arg(static_cast<qulonglong>(info.st_dev)).arg(static_cast<qulonglong>(info.st_ino));
}

inline QString identityFromStamp(const QString &stamp)
{
	if (stamp.isEmpty() || stamp == QLatin1String("missing"))
		return {};
	const auto device = stamp.section(':', 0, 0);
	const auto inode = stamp.section(':', 1, 1);
	if (device.isEmpty() || inode.isEmpty())
		return {};
	return device + ':' + inode;
}

inline QString memoryStateOf(const struct stat &info)
{
	return QStringLiteral("%1:%2:%3").arg(static_cast<qulonglong>(info.st_mode & permissionsMask))
		.arg(static_cast<qlonglong>(info.st_ctim.tv_sec)).arg(static_cast<qlonglong>(info.st_ctim.tv_nsec));
}

inline Result toggle(const QString &path, const QString &documentIdentity,
	const QString &rememberedIdentity, const QString &rememberedState, mode_t rememberedWriteBits)
{
	Result result;
	if (path.isEmpty() || path.contains(QChar::Null))
	{
		result.error = EINVAL;
		return result;
	}
	const auto name = QFile::encodeName(path);
	const int fd = ::open(name.constData(), O_PATH | O_CLOEXEC);
	if (fd < 0)
	{
		result.error = errno;
		result.missing = result.error == ENOENT || result.error == ENOTDIR;
		return result;
	}
	const auto finish = [&result, fd] {
		::close(fd);
		return result;
	};
	struct stat before{};
	if (::fstat(fd, &before) != 0)
	{
		result.error = errno;
		return finish();
	}
	if (!S_ISREG(before.st_mode))
	{
		result.error = S_ISDIR(before.st_mode) ? EISDIR : EINVAL;
		return finish();
	}
	result.identity = identityOf(before);
	if (!documentIdentity.isEmpty() && result.identity != documentIdentity)
	{
		result.identityChanged = true;
		result.error = EREMOTEIO;
		return finish();
	}

	const mode_t permissions = before.st_mode & permissionsMask;
	const mode_t writeBits = permissions & writeMask;
	const bool useRemembered = !writeBits && rememberedIdentity == result.identity &&
		rememberedState == memoryStateOf(before) && (rememberedWriteBits & writeMask) != 0;
	const mode_t restoreBits = useRemembered ? rememberedWriteBits & writeMask : static_cast<mode_t>(S_IWUSR);
	const mode_t target = writeBits ? permissions & ~writeMask : permissions | restoreBits;
	const QByteArray procPath = QByteArrayLiteral("/proc/self/fd/") + QByteArray::number(fd);
	if (::chmod(procPath.constData(), target) != 0)
	{
		result.error = errno;
		return finish();
	}

	struct stat pinned{};
	struct stat published{};
	const bool pinnedOk = ::fstat(fd, &pinned) == 0;
	const bool publishedOk = pinnedOk && ::stat(name.constData(), &published) == 0;
	if (!publishedOk || identityOf(published) != result.identity)
	{
		::chmod(procPath.constData(), permissions);
		result.error = publishedOk ? EREMOTEIO : errno;
		result.identityChanged = publishedOk;
		result.missing = !publishedOk && (result.error == ENOENT || result.error == ENOTDIR);
		if (!result.error)
			result.error = EIO;
		return finish();
	}

	result.ok = true;
	result.permissions = pinned.st_mode & permissionsMask;
	result.rememberValid = writeBits != 0 && (pinned.st_mode & permissionsMask) == target;
	result.rememberedWriteBits = writeBits;
	result.memoryState = memoryStateOf(pinned);
	return finish();
}
}
