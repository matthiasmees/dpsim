// SPDX-License-Identifier: MPL-2.0

#include "GuiPlatformIntegration.h"

#include "GuiPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QtGlobal>

#if defined(Q_OS_MACOS)
#include "MacDockIcon.h"
#endif

void GuiPlatformIntegration::initialize(QGuiApplication &application) {
#if defined(Q_OS_MACOS)
  // Qt's macOS Dock tile can keep the icon it discovered before the app bundle
  // was refreshed. Set the current branded mark directly on NSApplication via
  // Qt as well as declaring the bundle's .icns icon in Info.plist.
  const QString dockIconPath =
      QDir(QCoreApplication::applicationDirPath())
          .filePath(QStringLiteral("../Resources/dpsim_icon_dark.png"));
  application.setWindowIcon(QIcon(dockIconPath));
  setMacDockIcon();
#endif

#if defined(DPSIM_GUI_WITH_GRAPHVIZ)
  const QString graphvizPluginDirectory =
      GuiPaths::resolveGraphvizPluginDirectory(
          QCoreApplication::applicationDirPath(), {}, false,
          GuiPaths::currentPlatformBuildName());
  if (qEnvironmentVariableIsEmpty("GVBINDIR") &&
      !graphvizPluginDirectory.isEmpty())
    qputenv("GVBINDIR", graphvizPluginDirectory.toUtf8());
#endif
}
