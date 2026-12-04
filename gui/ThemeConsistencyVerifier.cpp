#include "ThemeConsistencyVerifier.h"

#include "GuiController.h"

#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMetaObject>
#include <QStyleHints>
#include <QTextStream>
#include <QVariant>

#include <cstdlib>
#include <stdexcept>

int verifyThemeConsistency(QObject *root, GuiController &controller) {
  if (!root)
    throw std::runtime_error("Could not load the QML application window.");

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

  controller.setTheme(QStringLiteral("System"));
  QCoreApplication::processEvents();
  const bool systemWorked =
      root->property("dark").toBool() ==
      (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
  controller.setTheme(originalTheme);

  const bool passed = lightWorked && darkWorked && systemWorked;
  QTextStream(stdout) << "Qt Quick Controls Light/Dark/System palette: "
                      << (passed ? "passed" : "failed") << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
