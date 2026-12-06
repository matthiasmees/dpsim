#include "ThemeConsistencyVerifier.h"

#include "GuiController.h"

#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMetaObject>
#include <QSettings>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTextStream>
#include <QVariant>

#include <cstdlib>
#include <stdexcept>

int verifyThemeConsistency(QObject *root, GuiController &controller) {
  if (!root)
    throw std::runtime_error("Could not load the QML application window.");

  QTemporaryDir settingsDirectory;
  if (!settingsDirectory.isValid())
    throw std::runtime_error("Could not create isolated theme settings.");
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                     settingsDirectory.path());

  const QString originalTheme = controller.theme();
  const auto snapshot = [root]() {
    QVariant value;
    if (!QMetaObject::invokeMethod(root, "themePaletteSnapshot",
                                   Q_RETURN_ARG(QVariant, value)))
      throw std::runtime_error("Could not read the QML control palette.");
    return value.toMap();
  };

  controller.setTheme(QStringLiteral("Light"));
  QCoreApplication::processEvents();
  const QVariantMap light = snapshot();
  const bool lightWorked =
      !root->property("dark").toBool() &&
      light.value(QStringLiteral("base")).value<QColor>() ==
          QColor(QStringLiteral("#f4f3ee")) &&
      light.value(QStringLiteral("text")).value<QColor>() ==
          QColor(QStringLiteral("#252b32")) &&
      light.value(QStringLiteral("busSymbol")).value<QColor>() ==
          QColor(QStringLiteral("#286bb4")) &&
      light.value(QStringLiteral("loadSymbol")).value<QColor>() ==
          QColor(QStringLiteral("#087e70"));

  controller.setTheme(QStringLiteral("Dark"));
  QCoreApplication::processEvents();
  const QVariantMap dark = snapshot();
  const bool darkWorked =
      root->property("dark").toBool() &&
      dark.value(QStringLiteral("base")).value<QColor>() ==
          QColor(QStringLiteral("#111923")) &&
      dark.value(QStringLiteral("text")).value<QColor>() ==
          QColor(QStringLiteral("#e7edf4")) &&
      dark.value(QStringLiteral("busSymbol")).value<QColor>() ==
          QColor(QStringLiteral("#7eb8ff")) &&
      dark.value(QStringLiteral("loadSymbol")).value<QColor>() ==
          QColor(QStringLiteral("#54c8b0"));
  controller.setTheme(QStringLiteral("not-a-theme"));
  GuiController reloadedController;
  const bool themePersisted =
      controller.theme() == QStringLiteral("Dark") &&
      reloadedController.theme() == QStringLiteral("Dark");

  controller.setTheme(QStringLiteral("System"));
  QCoreApplication::processEvents();
  const bool systemWorked =
      root->property("dark").toBool() ==
      (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
  controller.setTheme(originalTheme);

  const bool passed =
      lightWorked && darkWorked && systemWorked && themePersisted;
  QTextStream(stdout) << "Qt Quick Controls Light/Dark/System palette and "
                         "theme persistence: "
                      << (passed ? "passed" : "failed") << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
