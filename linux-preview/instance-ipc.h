#pragma once

// Mono-instance handoff of the original winmain.cpp for Linux: an abstract
// unix domain socket — no filesystem object, nothing to clean up, and the
// kernel object itself vanishes with the process, so a crashed server can
// never leave a stale endpoint behind. The name is scoped to exactly the
// original's trust boundary: the owning uid, the profile (the QSettings
// file of this configuration) and the canonical running binary — different
// users, different profiles and different executables can never meet on
// one channel, matching the trusted-sender validation of the original's
// WM_COPYDATA. The receiver additionally checks the kernel peer credentials
// of every connection: the uid is the hard security boundary on a local
// abstract socket. Nothing is ever passed through a shell.

#include <cerrno>
#include <cstdint>
#include <cstring>

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QSocketNotifier>
#include <QTimer>

namespace NppInstance
{
// MultiInstSetting of Parameters.h — the values persist verbatim, matching
// the original's GUIConfig setting="0|1|2" exactly.
enum Mode { Mono = 0, SessionInInstance = 1, Multi = 2 };
inline constexpr auto preferenceKey = "MultiInstance/Mode";

inline int mode(const QSettings &preferences)
{
	const int value = preferences.value(QLatin1String(preferenceKey), Mono).toInt();
	return value >= Mono && value <= Multi ? value : Mono;
}

// One endpoint per (uid, profile, binary): the digest is not a secret — the
// peer-credentials check is the gate — it only keeps unrelated channels apart.
inline QByteArray socketName(const QSettings &preferences)
{
	QCryptographicHash hash(QCryptographicHash::Sha256);
	hash.addData(QByteArray::number(static_cast<qint64>(::geteuid())));
	hash.addData(QByteArrayView("\0", 1));
	// The textual absolute settings path: identical for every launch sharing
	// one profile environment, distinct across profiles — and never empty,
	// unlike canonicalFilePath of a not-yet-existing file.
	hash.addData(QFile::encodeName(QFileInfo(preferences.fileName()).absoluteFilePath()));
	hash.addData(QByteArrayView("\0", 1));
	const auto exe = QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath();
	hash.addData(QFile::encodeName(exe.isEmpty() ? QCoreApplication::applicationFilePath() : exe));
	return QByteArray("npp-instance-") + hash.result().toHex().left(48);
}

namespace detail
{
inline int abstractSocket(const QByteArray &name, bool server)
{
	const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | (server ? SOCK_NONBLOCK : 0), 0);
	if (fd < 0)
		return -1;
	sockaddr_un address{};
	address.sun_family = AF_UNIX;
	address.sun_path[0] = '\0';
	const int length = qMin<int>(name.size(), sizeof(address.sun_path) - 2);
	std::memcpy(address.sun_path + 1, name.constData(), length);
	const auto total = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + 1 + length);
	const bool ok = server ? ::bind(fd, reinterpret_cast<sockaddr *>(&address), total) == 0 && ::listen(fd, 64) == 0
		: ::connect(fd, reinterpret_cast<sockaddr *>(&address), total) == 0;
	if (!ok)
	{
		::close(fd);
		return -1;
	}
	return fd;
}

inline void append32(QByteArray &out, quint32 value)
{
	out.append(static_cast<char>(value & 0xff));
	out.append(static_cast<char>((value >> 8) & 0xff));
	out.append(static_cast<char>((value >> 16) & 0xff));
	out.append(static_cast<char>((value >> 24) & 0xff));
}

inline bool read32(const QByteArray &in, int &at, quint32 &value)
{
	if (at < 0 || at + 4 > in.size())
		return false;
	value = static_cast<quint8>(in[at]) | (static_cast<quint32>(static_cast<quint8>(in[at + 1])) << 8)
		| (static_cast<quint32>(static_cast<quint8>(in[at + 2])) << 16) | (static_cast<quint32>(static_cast<quint8>(in[at + 3])) << 24);
	at += 4;
	return true;
}

inline QByteArray encode(const QByteArray &cwd, const QList<QByteArray> &args)
{
	QByteArray out("NPPI\x01", 5);
	append32(out, static_cast<quint32>(cwd.size()));
	out.append(cwd);
	append32(out, static_cast<quint32>(args.size()));
	for (const auto &arg : args)
	{
		append32(out, static_cast<quint32>(arg.size()));
		out.append(arg);
	}
	return out;
}

inline bool decode(const QByteArray &message, QByteArray &cwd, QList<QByteArray> &args)
{
	if (!message.startsWith(QByteArray("NPPI\x01", 5)))
		return false;
	int at = 5;
	quint32 length = 0, count = 0;
	if (!read32(message, at, length) || length > 1u << 20 || at + static_cast<int>(length) > message.size())
		return false;
	cwd = message.mid(at, static_cast<int>(length));
	at += static_cast<int>(length);
	if (!read32(message, at, count) || count > 4096)
		return false;
	args.clear();
	for (quint32 i = 0; i < count; ++i)
	{
		if (!read32(message, at, length) || length > 1u << 20 || at + static_cast<int>(length) > message.size())
			return false;
		args.append(message.mid(at, static_cast<int>(length)));
		at += static_cast<int>(length);
	}
	return at == message.size();
}
} // namespace detail

enum class Handoff { Delivered, NoServer, Failed, SentUnconfirmed };

// The second-instance side of winmain.cpp: send the exact argument vector and
// the caller's working directory, then wait for the receiver's confirmation.
// The acknowledgement means the running instance has taken ownership of the
// request (its processing is already queued in that instance's event loop —
// a modal dialog or a long load there can never stall this sender). The
// exchange is strictly bounded in time and strictly exactly-once: a request
// whose bytes fully left this process is never transmitted again, because a
// slow peer re-processing it later would mean duplicated execution. Partial
// writes can never execute at all — the receiver decodes only a complete,
// well-formed message — so a failure before the last byte is safe to treat
// as not sent. SentUnconfirmed after a completed write therefore falls back
// to a full instance: the peer either died before reading (execution is then
// impossible) or is genuinely hung, and in both cases continuing locally
// loses nothing; the running-instance dedup of repeated opens absorbs the
// theoretical unstall race.
inline Handoff send(const QByteArray &name, const QByteArray &cwd, const QList<QByteArray> &args, int timeoutMs = 5000)
{
	const int fd = detail::abstractSocket(name, false);
	if (fd < 0)
		return errno == ECONNREFUSED || errno == ENOENT ? Handoff::NoServer : Handoff::Failed;
	const QByteArray message = detail::encode(cwd, args);
	size_t sent = 0;
	const qint64 writeDeadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
	while (sent < static_cast<size_t>(message.size()))
	{
		if (QDateTime::currentMSecsSinceEpoch() > writeDeadline)
		{
			::close(fd);
			return Handoff::Failed;
		}
		const auto written = ::send(fd, message.constData() + sent, message.size() - sent, MSG_NOSIGNAL);
		if (written <= 0)
		{
			if (written < 0 && errno == EINTR)
				continue;
			::close(fd);
			return Handoff::Failed;
		}
		sent += written;
	}
	::shutdown(fd, SHUT_WR);
	const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
	for (;;)
	{
		const qint64 remaining = deadline - QDateTime::currentMSecsSinceEpoch();
		if (remaining <= 0)
			break;
		pollfd wait{fd, POLLIN, 0};
		const int ready = ::poll(&wait, 1, static_cast<int>(qMin<qint64>(remaining, 1000)));
		if (ready < 0 && errno == EINTR)
			continue;
		if (ready <= 0)
			continue;
		char answer = 0;
		const auto received = ::recv(fd, &answer, 1, 0);
		if (received == 1 && answer == '1')
		{
			::close(fd);
			return Handoff::Delivered;
		}
		if (received == 0 || (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
		{
			::close(fd);
			return Handoff::SentUnconfirmed; // the peer died after the request fully arrived
		}
	}
	::close(fd);
	return Handoff::SentUnconfirmed;
}

// The first-instance side: one listener inside the Qt event loop. Each
// connection carries exactly one request; the answer goes back only after the
// handoff callback has fully processed it, so the sender's confirmation means
// the documents really are open (or the activation really happened).
class Server final : public QObject
{
public:
	using Handler = std::function<void(const QByteArray &cwd, const QList<QByteArray> &args)>;

	Server(const QByteArray &name, Handler handler, QObject *parent = nullptr)
		: QObject(parent), _fd(detail::abstractSocket(name, true)), _handler(std::move(handler))
	{
		if (_fd < 0)
			return;
		auto *notifier = new QSocketNotifier(_fd, QSocketNotifier::Read, this);
		connect(notifier, &QSocketNotifier::activated, this, [this] { acceptPending(); });
	}
	~Server() override
	{
		if (_fd >= 0)
			::close(_fd);
		for (auto it = _connections.begin(); it != _connections.end(); ++it)
			::close(it.key());
	}
	bool listening() const { return _fd >= 0; }

private:
	void acceptPending()
	{
		for (;;)
		{
			const int connection = ::accept4(_fd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
			if (connection < 0)
				return;
			// The kernel's own peer record, not anything the client claims:
			// only same-user processes may speak to this instance at all.
			ucred cred{};
			socklen_t credLength = sizeof(cred);
			if (::getsockopt(connection, SOL_SOCKET, SO_PEERCRED, &cred, &credLength) != 0
				|| credLength != sizeof(cred) || cred.uid != ::geteuid())
			{
				::close(connection);
				continue;
			}
			_connections.insert(connection, {});
			auto *notifier = new QSocketNotifier(connection, QSocketNotifier::Read, this);
			connect(notifier, &QSocketNotifier::activated, this, [this, connection] { readConnection(connection); });
		}
	}
	void readConnection(int connection)
	{
		auto it = _connections.find(connection);
		if (it == _connections.end())
			return;
		char chunk[16384];
		const auto received = ::recv(connection, chunk, sizeof(chunk), MSG_DONTWAIT);
		if (received > 0)
		{
			it->append(chunk, static_cast<int>(received));
			if (it->size() > 4 * 1024 * 1024)
				drop(connection); // far beyond any command line: not a handoff at all
			return;
		}
		if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
			return;
		// EOF (or fatal error): the complete request is in. Ownership moves to
		// this instance NOW: the handler is queued into the event loop, so a
		// modal dialog or a slow load inside the processing can never block the
		// acknowledgement — the sender's confirmation is fast and bounded, and
		// the request itself cannot be lost as long as this instance lives.
		// A malformed request is dropped without an answer, which the sender
		// correctly treats as not delivered.
		const QByteArray message = *it;
		QByteArray cwd;
		QList<QByteArray> args;
		const bool valid = received == 0 && detail::decode(message, cwd, args);
		if (valid)
		{
			QTimer::singleShot(0, this, [this, cwd, args] { _handler(cwd, args); });
			const char answer = '1';
			::send(connection, &answer, 1, MSG_NOSIGNAL);
		}
		drop(connection);
	}
	void drop(int connection)
	{
		for (auto *notifier : findChildren<QSocketNotifier *>())
			if (notifier->socket() == connection)
			{
				// Disable before the deferred deletion: the descriptor closes
				// now and its number may be reused at once — a still-enabled
				// notifier would otherwise fire against an unrelated socket.
				notifier->setEnabled(false);
				notifier->deleteLater();
			}
		_connections.remove(connection);
		::close(connection);
	}

	int _fd = -1;
	Handler _handler;
	QHash<int, QByteArray> _connections;
};
} // namespace NppInstance
