// Test-only observer: grabs the real composited pixels of an X server's root
// window — the exact image the user would see — and writes it as a PNG.
// Used by the transparency compositor harness to measure KWin's blending of
// the Style Configurator on both xcb and nested-wayland sessions; never part
// of the product.
#include <QApplication>
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>
#include <cstdio>

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		std::fprintf(stderr, "usage: x11-screen-grab <out.png>\n");
		return 2;
	}
	QApplication app(argc, argv);
	QScreen *screen = QGuiApplication::primaryScreen();
	if (!screen)
	{
		std::fprintf(stderr, "no screen\n");
		return 1;
	}
	const QPixmap pixmap = screen->grabWindow(0);
	if (pixmap.isNull() || !pixmap.save(QString::fromLocal8Bit(argv[1]), "PNG"))
	{
		std::fprintf(stderr, "grab failed\n");
		return 1;
	}
	return 0;
}
