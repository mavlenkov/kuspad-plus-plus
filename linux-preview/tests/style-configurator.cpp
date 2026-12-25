#include "style-configurator-probe.h"

namespace
{
void schedule()
{
	QTimer::singleShot(500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget); window && window->isVisible())
			{
				const auto stage = qgetenv("PREVIEW_STYLE_STAGE");
				if (stage == "negfont")
					StyleProbe::negativeFontSizeStage(*window);
				else if (stage == "negfont2")
					StyleProbe::negativeFontSizeRestart(*window);
				else if (stage == "verify")
					StyleProbe::verify(*window);
				else if (stage == "broken")
					StyleProbe::brokenDirectory(*window);
				else if (stage == "race-first")
					StyleProbe::raceFirst(*window);
				else if (stage == "race-second")
					StyleProbe::raceSecond(*window);
				else if (stage == "builtin-clean")
					StyleProbe::builtinClean(*window);
				else if (stage == "override")
					StyleProbe::overrideStage(*window);
				else if (stage == "override2")
					StyleProbe::overrideRestart(*window);
				else if (stage == "override-conflict")
					StyleProbe::overrideConflictStage(*window);
				else if (stage == "override-conflict2")
					StyleProbe::overrideConflictResolve(*window);
				else if (stage == "override-conflict3")
					StyleProbe::overrideConflictSaved(*window);
				else if (stage == "slot-light")
					StyleProbe::slotStartupLight(*window);
				else if (stage == "slot-dark")
					StyleProbe::slotStartupDark(*window);
				else if (stage == "theme-slots")
					StyleProbe::themeSlotsStage(*window);
				else if (stage == "theme-slots2")
					StyleProbe::themeSlotsRestart(*window);
				else if (stage == "flags-parallel")
					StyleProbe::flagsParallelStage(*window);
				else if (stage == "flags-conflict-bytes")
					StyleProbe::flagsConflictBytesStage(*window);
				else if (stage == "palette-defer")
					StyleProbe::paletteDeferStage(*window);
				else if (stage == "slot-session-seed")
					StyleProbe::slotSessionSeed(*window);
				else if (stage == "slot-session")
					StyleProbe::slotSessionVerify(*window);
				else if (stage == "selection-refuse")
					StyleProbe::selectionRefuseStage(*window);
				else if (stage == "selection-comma")
					StyleProbe::selectionCommaStage(*window);
				else if (stage == "selection-comma2")
					StyleProbe::selectionCommaRestart(*window);
				else if (stage == "selection-rollback")
					StyleProbe::selectionRollbackStage(*window);
				else if (stage == "selection-yesrefuse")
					StyleProbe::selectionYesRefuseStage(*window);
				else if (stage == "selection-typing")
					StyleProbe::selectionTypingStage(*window);
				else if (stage == "selection-parallel")
					StyleProbe::selectionParallelStage(*window);
				else if (stage == "selection-ambient")
					StyleProbe::selectionAmbientStage(*window);
				else if (stage == "override-quoted-rollback")
					StyleProbe::overrideQuotedRollbackStage(*window);
				else if (stage == "selection-capture")
					StyleProbe::selectionCaptureStage(*window);
				else if (stage == "ext-keywords")
					StyleProbe::extKeywordsStage(*window);
				else if (stage == "ext-keywords2")
					StyleProbe::extKeywordsRestart(*window);
				else if (stage == "ext-keycancel")
					StyleProbe::extKeywordsCancel(*window);
				else if (stage == "ext-keyrefuse")
					StyleProbe::extKeywordsRefuse(*window);
				else if (stage == "ext-keyorder")
					StyleProbe::extKeyOrderStage(*window);
				else if (stage == "ext-keyorder2")
					StyleProbe::extKeyOrderRestart(*window);
				else if (stage == "ext-keyduplex")
					StyleProbe::extKeyDuplexStage(*window);
				else if (stage == "ext-keyduplex2")
					StyleProbe::extKeyDuplexRestart(*window);
				else if (stage == "model-merge")
					StyleProbe::modelMergeStage(*window);
				else if (stage == "model-merge2")
					StyleProbe::modelMergeRestart(*window);
				else if (stage == "widget-theme")
					StyleProbe::widgetThemeStage(*window);
				else if (stage == "widget-theme-invalid")
					StyleProbe::widgetThemeInvalidStage(*window);
				else if (stage == "widget-theme-cfg")
					StyleProbe::widgetThemeCfgStage(*window);
				else if (stage == "widget-theme-cfg2")
					StyleProbe::widgetThemeCfgRestart(*window);
				else if (stage == "transparency")
					StyleProbe::transparencyStage(*window);
				else if (stage == "transparency-desktop")
					StyleProbe::transparencyDesktopStage(*window);
				else
					StyleProbe::setup(*window);
				QApplication::processEvents();
				QCoreApplication::exit(0);
				return;
			}
		qFatal("Style Configurator: main window not found");
	});
	QTimer::singleShot(25000, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (widget->isVisible())
				std::fprintf(stderr, "VISIBLE %s title=%s modal=%d\n", widget->metaObject()->className(), widget->windowTitle().toUtf8().constData(), int(widget->isModal()));
		qFatal("Style Configurator: timeout");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
