// Stages 119b/119c: the recovery warning dialogs of the automatic and manual
// sessions in mixed-direction paths. Substituted filesystem paths inside RTL
// messages must be directionally isolated — one contiguous left-to-right
// insertion in logical order — without changing the path bytes, the files on
// disk or the LTR rendering, and the text stays plain even with angle
// brackets in the name. Driven by tests/documents.sh.
#include <QAbstractButton>
#include <QApplication>
#include <QFileInfo>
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

// The visual proof on real dialog text: laid out as one wide line in the
// label's own directionality, the Latin components of the insertion must
// appear in their logical left-to-right order even though RTL letters stand
// between them — the contiguous rendering of one isolated LTR run. Interior
// cursor positions of the components are compared: boundary positions are
// bidi-sensitive by design and prove nothing. The landmarks come from the
// fixture environment in their logical order along the path.
bool latinOrder(const QString &rendered, const QString &needle, const QStringList &marks)
{
	QTextLayout layout(rendered, QApplication::font());
	layout.beginLayout();
	QTextLine line = layout.createLine();
	line.setLineWidth(100000);
	line.setPosition(QPointF(0, 0));
	layout.endLayout();
	const int first = rendered.indexOf(needle);
	if (first < 0)
		return false;
	double previous = -1e9;
	for (const QString &mark : marks)
	{
		const int at = needle.indexOf(mark);
		if (at < 0)
			return false;
		const double x = line.cursorToX(first + at + 1); // interior of the component
		if (x < previous - 0.5)
			return false;
		previous = x;
	}
	return true;
}

// The isolation structure and the visual order of one substituted path,
// with the negative control that gives the measurement its teeth: the same
// text without the isolates must measurably scramble in RTL chrome.
void verifyIsolated(const QString &text, const QString &path, const QStringList &marks, bool rtl, bool prefix, bool embedded = true)
{
	const QString isolateOpen(QChar(0x2066)), isolateClose(QChar(0x2069));
	if (prefix)
	{
		// The recovery archive leaf is random: the isolate must open right
		// before the archive prefix and close after its end.
		const int open = text.indexOf(isolateOpen + path);
		require(open >= 0, "isolated archive prefix present in the text");
		const int close = text.indexOf(isolateClose, open + 1);
		require(close > open + 1 + int(path.size()), "isolate closes after the archive path");
	}
	else
		require(text.contains(isolateOpen + path + isolateClose), "path isolated as one LTR run inside the text");
	require(latinOrder(text, path, marks), "Latin path components in logical left-to-right order");
	QString bare = text;
	bare.remove(QChar(0x2066));
	bare.remove(QChar(0x2069));
	require(bare != text, "isolates really present for the control");
	// The control bites only for a path embedded in RTL prose: a paragraph
	// consisting of the path alone takes its base direction from the leading
	// Latin of the path itself, so it renders ordered with or without marks.
	if (rtl && embedded)
		require(!latinOrder(bare, path, marks), "without isolation the same measurement scrambles — the check has teeth");
}

void finishWindow()
{
	// The startup modal ran before the main event loop, so a direct quit()
	// here would be lost. Close the real window once the restoration returns —
	// the clean shutdown itself is part of the evidence: documents.sh verifies
	// the fixture bytes after the process exits.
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

void probe()
{
	const QString root = QString::fromUtf8(qgetenv("NPP_SRD_ROOT"));
	const QString sessionDir = QString::fromUtf8(qgetenv("NPP_SRD_SESSDIR"));
	const QString stage = QString::fromUtf8(qgetenv("NPP_SRD_STAGE"));
	const QStringList marks = QString::fromUtf8(qgetenv("NPP_SRD_MARKS")).split(u'|', Qt::SkipEmptyParts);
	require(!root.isEmpty() && !marks.isEmpty(), "fixture paths and landmarks in the environment");
	const bool rtl = !stage.endsWith(QLatin1String("russian"));

	auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
	if (!box)
		return; // The timer retries until the startup dialog is up.

	if (stage == QLatin1String("arabic") || stage == QLatin1String("hebrew") || stage == QLatin1String("russian"))
	{
		// The recovery-failed error of the damaged automatic session: the
		// session root inside the failure sentence.
		const QString text = box->text();
		require(!text.isEmpty(), "recovery dialog carries the failure message");
		verifyIsolated(text, root, marks, rtl, false);
		box->close();
		require(fileBytes(sessionDir + QStringLiteral("/session.xml")) == QByteArray("<truncated"), "corrupt current generation byte-exact after the dialog");
		require(fileBytes(sessionDir + QStringLiteral("/session.xml.bak")) == QByteArray("broken backup"), "corrupt previous generation byte-exact after the dialog");
		std::printf("PASS %s recovery dialog: path isolated LTR in the message, layout verified, damaged bytes untouched\n", qPrintable(stage));
		fflush(stdout);
		finishWindow();
		return;
	}

	if (stage.startsWith(QLatin1String("resume-")))
	{
		// First the recovery decision of the usable previous generation: the
		// custom use/open-only buttons identify it. Accepting it drives the
		// real acceptRecovered into the failing atomic write — session.xml is
		// a self-bind mount in this fixture, which renameat() cannot replace —
		// and the resume-failed error follows with the archive preserved.
		static bool accepted = false;
		if (!accepted)
		{
			QAbstractButton *use = nullptr;
			for (auto *button : box->buttons())
				if (box->buttonRole(button) == QMessageBox::AcceptRole)
					use = button;
			require(use, "recovery decision offers the use-recovered choice");
			accepted = true;
			use->click();
			return;
		}
		// The resume failure: the nested errors of the text were isolated at
		// their own substitution points (stage 119b); the archive path of the
		// informative text is the 119c case — isolated prefix, plain format.
		const QString info = box->informativeText();
		require(!info.isEmpty(), "resume failure carries the archive path as informative text");
		require(box->textFormat() == Qt::PlainText, "resume failure stays plain text");
		verifyIsolated(info, root, marks, rtl, true, false);
		box->close();
		require(QFileInfo(sessionDir + QStringLiteral("/session.xml")).isFile(), "the mount-blocked manifest survives the failed resume");
		std::printf("PASS %s resume-failed dialog: archive path isolated and monotone in informative text (no negative control — a path-only paragraph is LTR-based by itself), evidence untouched\n", qPrintable(stage));
		fflush(stdout);
		finishWindow();
		return;
	}

	if (stage.startsWith(QLatin1String("manual-")))
	{
		// The manually-saved session question: files of the session are
		// inaccessible, the message names the session by its absolute path —
		// with angle brackets and RTL segments inside the directory names.
		require(box->objectName() == QLatin1String("sessionAbsentFilesQuestion"), "the inaccessible-files question of the manual session");
		const QString text = box->text();
		require(box->textFormat() == Qt::PlainText, "manual session question stays plain text");
		verifyIsolated(text, root, marks, rtl, false, false);
		require(text.contains(QLatin1String("<b>")), "angle brackets of the directory name present verbatim — no markup interpretation");
		// No upstream RTL catalog translates this particular message yet, so the
		// live dialog is the English fallback — a left-to-right paragraph where the
		// insertion cannot scramble either way. The teeth of the mechanism are
		// therefore proven on the insertion itself: the same path inside RTL prose
		// scrambles bare and stays in logical order inside the isolates.
		if (rtl)
		{
			const QString open(QChar(0x2066)), close(QChar(0x2069));
			const QString prose = QString::fromUtf8("بعض الملفات من جلستك ");
			const QString tail = QString::fromUtf8(" غير قابلة للوصول.");
			require(!latinOrder(prose + root + tail, root, marks), "the bare path measurably scrambles inside RTL prose");
			require(latinOrder(prose + open + root + close + tail, root, marks), "the isolated path keeps logical order inside RTL prose");
		}
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::YesRole)
			{
				button->click();
				break;
			}
		std::printf("PASS %s inaccessible-files question: manual session path isolated LTR, plain angle brackets, layout verified\n", qPrintable(stage));
		fflush(stdout);
		finishWindow();
		return;
	}

	qFatal("Session recovery display: unknown stage %s", qPrintable(stage));
}

void start()
{
	// The dialogs are modal inside the startup restoration itself: the poller
	// must already exist when that nested event loop spins, so it is created
	// here directly — not deferred behind a zero timer of the main loop that
	// may never get its turn first.
	auto *poller = new QTimer(qApp);
	QObject::connect(poller, &QTimer::timeout, qApp, probe);
	poller->start(60);
	QTimer::singleShot(10000, qApp, [] { qFatal("Session recovery display: no expected dialog within the timeout"); });
}
}
Q_COREAPP_STARTUP_FUNCTION(start)
