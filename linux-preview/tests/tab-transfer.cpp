// Window-to-window tab transfer probe: rides inside the REAL editor binary
// through LD_PRELOAD (both the dragged-out source instance and the receiving
// one) and only OBSERVES plus minimally prepares. It never injects input —
// every mouse gesture of the harness is real physical input through the
// X server or the nested wayland compositor.
//
//   NPP_TT_REPORT   — state snapshot file, rewritten twice a second:
//                     frame=x,y,w,h of the window frame (global, X11 only)
//                     inner=x,y of the client top-left offset inside the frame
//                     tabrect=x,y,w,h of the FIRST tab, window-client relative
//                     tab=<tab text> per open document, in tab order
//                     active=<tab text> of the current document
//                     dirtyactive=1 when the current document is modified
//                     caret=<position> of the current editor caret
//   NPP_TT_DIRTY=1  — type one ASCII letter into the current editor once at
//                     startup, so the document is genuinely dirty
#include <QApplication>
#include <QMainWindow>
#include <QTabWidget>
#include <QTabBar>
#include <QTimer>
#include <QFile>
#include <QTest>
#include <QDropEvent>
#include <QMimeData>
#include <QKeyEvent>
#include <QDateTime>
#include "Scintilla.h"
#include "ScintillaEditBase.h"

namespace {

QMainWindow *mainWindow()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return main;
	return nullptr;
}

struct DragWatch : QObject
{
	int enters = 0, moves = 0, drops = 0, leaves = 0, keys = 0, escapes = 0;
	QString formats;
	bool eventFilter(QObject *, QEvent *event) override
	{
		if (event->type() == QEvent::KeyPress)
		{
			++keys;
			if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
				++escapes;
		}
		switch (event->type())
		{
		case QEvent::DragEnter: ++enters; break;
		case QEvent::DragMove: ++moves; break;
		case QEvent::DragLeave: ++leaves; break;
		case QEvent::Drop:
		{
			++drops;
			auto *drop = static_cast<QDropEvent *>(event);
			formats = drop->mimeData()->formats().join(QLatin1Char('|'));
			break;
		}
		default: break;
		}
		return false;
	}
};

DragWatch *watch()
{
	static DragWatch instance;
	return &instance;
}


void writeReport()
{
	const QString out = QString::fromUtf8(qgetenv("NPP_TT_REPORT"));
	if (out.isEmpty())
		return;
	auto *window = mainWindow();
	if (!window)
		return;
	auto *view = window->findChild<QTabWidget *>("mainDocumentTabs");
	if (!view)
		return;
	QString report;
	const auto frame = window->frameGeometry();
	report += QStringLiteral("frame=%1,%2,%3,%4\n").arg(frame.x()).arg(frame.y()).arg(frame.width()).arg(frame.height());
	const auto inner = window->geometry().topLeft() - frame.topLeft();
	report += QStringLiteral("inner=%1,%2\n").arg(inner.x()).arg(inner.y());
	if (auto *bar = view->tabBar(); bar->count() > 0)
	{
		const QRect rect = bar->tabRect(0);
		// Window-CLIENT relative: the harness composes it with the window
		// position the compositor itself reports — on wayland clients never
		// learn global coordinates, so nothing here depends on them.
		const QPoint local = bar->mapTo(window, rect.topLeft());
		report += QStringLiteral("tabrect=%1,%2,%3,%4\n").arg(local.x()).arg(local.y()).arg(rect.width()).arg(rect.height());
		// Every tab rect in strip order — reorder scenarios aim the drag at
		// the exact target tab rather than guessing strip geometry.
		for (int index = 0; index < bar->count(); ++index)
		{
			const QRect r = bar->tabRect(index);
			const QPoint l = bar->mapTo(window, r.topLeft());
			report += QStringLiteral("tabrect%1=%2,%3,%4,%5\n").arg(index).arg(l.x()).arg(l.y()).arg(r.width()).arg(r.height());
		}
		report += QStringLiteral("current=") + QString::number(view->currentIndex()) + QLatin1Char('\n');
	}
	for (int index = 0; index < view->count(); ++index)
		report += QStringLiteral("tab=") + view->tabText(index) + QLatin1Char('\n');
	if (auto *edit = qobject_cast<ScintillaEditBase *>(view->currentWidget()))
	{
		report += QStringLiteral("active=") + view->tabText(view->currentIndex()) + QLatin1Char('\n');
		report += QStringLiteral("dirtyactive=") + QString::number(edit->send(SCI_GETMODIFY) ? 1 : 0) + QLatin1Char('\n');
		report += QStringLiteral("caret=") + QString::number(edit->send(SCI_GETCURRENTPOS)) + QLatin1Char('\n');
	}
	report += QStringLiteral("ts=") + QString::number(QDateTime::currentMSecsSinceEpoch()) + QLatin1Char('\n');
	report += QStringLiteral("dragenters=") + QString::number(watch()->enters) + QLatin1Char('\n');
	report += QStringLiteral("dragmoves=") + QString::number(watch()->moves) + QLatin1Char('\n');
	report += QStringLiteral("drops=") + QString::number(watch()->drops) + QLatin1Char('\n');
	report += QStringLiteral("dropformats=") + watch()->formats + QLatin1Char('\n');
	report += QStringLiteral("keys=") + QString::number(watch()->keys) + QLatin1Char('\n');
	report += QStringLiteral("escapes=") + QString::number(watch()->escapes) + QLatin1Char('\n');
	const QString temp = out + QStringLiteral(".tmp");
	QFile f(temp);
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		f.write(report.toUtf8());
		f.close();
		QFile::remove(out);
		QFile::rename(temp, out);
	}
}

void startup()
{
	auto *window = mainWindow();
	if (!window || !window->isVisible())
	{
		QTimer::singleShot(100, qApp, startup);
		return;
	}
	if (qgetenv("NPP_TT_DIRTY") == "1")
		if (auto *view = window->findChild<QTabWidget *>("mainDocumentTabs"))
			if (auto *edit = qobject_cast<ScintillaEditBase *>(view->currentWidget()))
			{
				edit->setFocus(Qt::OtherFocusReason);
				QTest::keyClicks(edit, "q", Qt::NoModifier, 20);
			}
	if (qgetenv("NPP_TT_CARETSEEK") == "1")
		if (auto *view = window->findChild<QTabWidget *>("mainDocumentTabs"))
			if (auto *edit = qobject_cast<ScintillaEditBase *>(view->currentWidget()))
				edit->send(SCI_GOTOLINE, 1);
	auto *timer = new QTimer(window);
	QObject::connect(timer, &QTimer::timeout, writeReport);
	timer->start(400);
	writeReport();
}

void schedule()
{
	qApp->installEventFilter(watch());
	QTimer::singleShot(0, qApp, startup);
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
