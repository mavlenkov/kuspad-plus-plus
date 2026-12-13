#pragma once
// Shared driver for the file dialogs of the editor. The non-native Qt picker
// fills the suggested name into its line edit asynchronously and keeps the
// suggested existing file selected in the list view; a bare setText loses
// against that stale selection when the dialog resolves the accept, and input
// typed before the asynchronous fill settles gets clobbered. The reliable
// sequence is: wait for a visible dialog, let the prefill land and stay stable
// for a few ticks, then type through real key events — the same path a user
// takes — and only then accept.
#include <QApplication>
#include <QFileDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QTimer>

inline void typeFileNameKeys(QLineEdit *edit, const QString &text)
{
	// Direct sendEvent input needs no focus move; leaving the focus chain of
	// the dialog untouched lets Qt restore the previously focused editor
	// when the dialog closes.
	edit->selectAll();
	const auto press = [edit](int key, const QString &input = {}) {
		QKeyEvent down(QEvent::KeyPress, key, Qt::NoModifier, input);
		QApplication::sendEvent(edit, &down);
		QKeyEvent up(QEvent::KeyRelease, key, Qt::NoModifier, input);
		QApplication::sendEvent(edit, &up);
	};
	press(Qt::Key_Backspace);
	for (const QChar &ch : text)
		press(0, QString(ch));
	QApplication::processEvents();
}

// Arms a polling driver for the next modal file dialog. typeText empty means
// cancel instead of accept. expectPrefill waits for the asynchronous suggested
// name of the save dialogs; open dialogs legitimately stay empty, so there the
// first visible frame is enough. onReady, when given, runs instead of the
// typing and accepts/rejects on its own.
inline void driveFileDialog(const QString &typeText, bool expectPrefill, const char *what,
	const std::function<bool(QFileDialog &, QLineEdit &)> &probe = {})
{
	auto *state = new int(0);
	auto *timer = new QTimer(qApp);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, state, typeText, expectPrefill, what, probe] {
		const int ticks = (*state & 0xffff) + 1;
		const bool ready = *state & 0x10000;
		int stable = (*state >> 17) & 0xff;
		*state = ticks | (ready ? 0x10000 : 0) | (stable << 17);
		if (ticks >= 400)
			qFatal("dialog-drive: %s", what);
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		if (!dialog || !dialog->isVisible())
			return;
		auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!edit)
			return;
		if (!ready)
		{
			if (expectPrefill && edit->text().isEmpty())
				return;
			*state |= 0x10000;
			return;
		}
		if (++stable < 3)
		{
			*state = (*state & ~(0xff << 17)) | (stable << 17);
			return;
		}
		if (probe)
		{
			if (!probe(*dialog, *edit))
			{
				// Not resolved yet: keep polling from the stability phase.
				*state = (*state & ~(0xff << 17)) | 0x10000;
				return;
			}
			timer->stop();
			timer->deleteLater();
			delete state;
			return;
		}
		timer->stop();
		timer->deleteLater();
		delete state;
		if (typeText.isEmpty())
		{
			QMetaObject::invokeMethod(dialog, "reject", Qt::DirectConnection);
			return;
		}
		// Save dialogs need real key input against the stale selection of the
		// suggested existing file; open dialogs have no suggestion, so plain
		// text entry is exact there and avoids the path completer that slash
		// input would trigger.
		if (expectPrefill)
			typeFileNameKeys(edit, typeText);
		else
		{
			edit->setText(typeText);
			QApplication::processEvents();
		}
		QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
	});
	timer->start(25);
}
