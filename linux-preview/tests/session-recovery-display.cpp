// Stage 119b: the recovery-failed dialog of a damaged automatic session in a
// mixed-direction profile path. The substituted filesystem path inside the
// RTL message must be directionally isolated — one contiguous left-to-right
// insertion in logical order — without changing the path bytes, the files on
// disk or the LTR rendering. Driven by tests/documents.sh.
#include <QApplication>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QTextLayout>
#include <QTextLine>
#include <QTimer>

#include <cstdio>

namespace
{
void require(bool ok, const char *message)
{
	if (!ok)
		qFatal("Session recovery display [%s]: %s", qgetenv("NPP_SRD_STAGE").constData(), message);
}

QByteArray fileBytes(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		qFatal("Session recovery display [%s]: unreadable %s", qgetenv("NPP_SRD_STAGE").constData(), qPrintable(path));
	return file.readAll();
}

void probe()
{
	const QString root = QString::fromUtf8(qgetenv("NPP_SRD_ROOT"));
	const QString sessionDir = QString::fromUtf8(qgetenv("NPP_SRD_SESSDIR"));
	const QString language = QString::fromUtf8(qgetenv("NPP_SRD_STAGE"));
	require(!root.isEmpty() && !sessionDir.isEmpty(), "fixture paths in the environment");

	auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
	if (!box)
		return; // The timer retries until the startup error dialog is up.
	const QString text = box->text();
	require(!text.isEmpty(), "recovery dialog carries the failure message");

	// The insertion itself: byte-exact path, wrapped in directional isolates —
	// LRI before the first byte, PDI right after the last one.
	const QString isolateOpen(QChar(0x2066)), isolateClose(QChar(0x2069));
	const QString wrapped = isolateOpen + root + isolateClose;
	require(text.contains(wrapped), "session root isolated as one LTR run inside the message");
	const int rootIndex = text.indexOf(root);
	require(rootIndex > 0, "session root present in the message");

	// The visual proof on the real dialog text: laid out as one wide line in
	// the label's own directionality, the isolated insertion renders as a
	// contiguous left-to-right span — its first byte left of its last byte,
	// and the early Latin path segment left of the trailing one although RTL
	// letters stand between them in logical order.
	// The visual proof on the real dialog text: laid out as one wide line in
	// the label's own directionality, the Latin components of the insertion
	// must appear in their logical left-to-right order even though RTL
	// letters stand between them — the contiguous rendering of one isolated
	// LTR run. Interior cursor positions of the components are compared:
	// boundary positions are bidi-sensitive by design and prove nothing.
	auto latinOrder = [&root](const QString &rendered) {
		QTextLayout layout(rendered, QApplication::font());
		layout.beginLayout();
		QTextLine line = layout.createLine();
		line.setLineWidth(100000);
		line.setPosition(QPointF(0, 0));
		layout.endLayout();
		const int first = rendered.indexOf(root);
		if (first < 0)
			return false;
		double previous = -1e9;
		for (const char *mark : {"Test", "xdg_config_home", "kuspad-plus-plus", "session"})
		{
			const int at = root.indexOf(QString::fromLatin1(mark));
			if (at < 0)
				return false;
			const double x = line.cursorToX(first + at + 2); // interior of the component
			if (x < previous - 0.5)
				return false;
			previous = x;
		}
		return true;
	};
	const bool rtlLanguage = language != QLatin1String("russian");
	require(latinOrder(text), "Latin path components in logical left-to-right order in the dialog");

	// Negative control of the measurement itself: the same message with the
	// isolates stripped must measurably scramble in RTL chrome — otherwise
	// the check above could not tell correct rendering apart from the defect.
	QString bare = text;
	bare.remove(QChar(0x2066));
	bare.remove(QChar(0x2069));
	require(bare != text, "isolates really present for the control");
	if (rtlLanguage)
		require(!latinOrder(bare), "without isolation the same measurement scrambles — the check has teeth");

	// Nothing of the damage is written away by showing and closing the error:
	// both generations on disk stay byte-exact.
	box->close();
	require(fileBytes(sessionDir + QStringLiteral("/session.xml")) == QByteArray("<truncated"), "corrupt current generation byte-exact after the dialog");
	require(fileBytes(sessionDir + QStringLiteral("/session.xml.bak")) == QByteArray("broken backup"), "corrupt previous generation byte-exact after the dialog");
	std::printf("PASS %s recovery dialog: path isolated LTR in the message, layout verified, damaged bytes untouched\n", qPrintable(language));
	fflush(stdout);
	// The startup modal ran before the main event loop, so a direct quit()
	// here would be lost. Close the real window once the restoration returns —
	// the clean shutdown itself is part of the evidence: documents.sh verifies
	// both damaged generations byte-exact after the process exits.
	auto *finisher = new QTimer(qApp);
	QObject::connect(finisher, &QTimer::timeout, qApp, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				main->close();
				return;
			}
	});
	finisher->start(150);
}

void start()
{
	// The error dialog is modal inside the startup restoration itself: the
	// poller must already exist when that nested event loop spins, so it is
	// created here directly — not deferred behind a zero timer of the main
	// loop that may never get its turn first.
	auto *poller = new QTimer(qApp);
	QObject::connect(poller, &QTimer::timeout, qApp, probe);
	poller->start(60);
	QTimer::singleShot(8000, qApp, [] { qFatal("Session recovery display: no recovery dialog within the timeout"); });
}
}
Q_COREAPP_STARTUP_FUNCTION(start)
