#include <QApplication>
#include <QImage>
#include <QMainWindow>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

// Dump the effective window icon of the running application: for every size
// slot the .ico provides (16/32/48/64/128/256) render the icon pixmap, convert
// to straight RGBA8888 (non-premultiplied) and write the raw bytes into
// $NPP_ICON_DUMP_DIR/<size>.rgba. tests/app-icon.py compares those bytes with
// the six PNGs the packaging extractor derives from the same approved
// branding/kuspad.ico — catching both a wrong source image and any theme
// lookup picking a stale system installation.
namespace
{
void schedule()
{
	QTimer::singleShot(0, [] {
		auto *ready = new QTimer(qApp);
		QObject::connect(ready, &QTimer::timeout, [ready] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *window = qobject_cast<QMainWindow *>(widget); window && window->isVisible())
				{
					ready->stop();
					const char *outDir = std::getenv("NPP_ICON_DUMP_DIR");
					if (!outDir)
					{
						std::puts("app-icon: NPP_ICON_DUMP_DIR missing");
						qApp->exit(3);
						return;
					}
					const QIcon icon = window->windowIcon();
					for (int size : {16, 32, 48, 64, 128, 256})
					{
						const QImage image = icon.pixmap(size, size).toImage().convertToFormat(QImage::Format_RGBA8888);
						if (image.width() != size || image.height() != size)
						{
							std::printf("app-icon: size %d rendered as %dx%d\n", size, image.width(), image.height());
							qApp->exit(4);
							return;
						}
						char path[4096];
						std::snprintf(path, sizeof(path), "%s/%d.rgba", outDir, size);
						if (FILE *out = std::fopen(path, "wb"))
						{
							for (int row = 0; row < image.height(); ++row)
								std::fwrite(image.constScanLine(row), 1, size_t(image.width()) * 4, out);
							std::fclose(out);
						}
					}
					std::printf("app-icon: dumped 6 slots, actual available %d\n", int(icon.availableSizes().size()));
					std::fflush(stdout);
					window->close();
					qApp->quit();
					return;
				}
		});
		ready->start(30);
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
