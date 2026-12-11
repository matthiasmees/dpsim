// SPDX-License-Identifier: MPL-2.0

#include "CanvasSettingsVerifier.h"

#include "GuiController.h"

#include <QTextStream>

#include <cmath>
#include <cstdlib>

int verifyCanvasSettings(GuiController &controller) {
  const double originalFontScale = controller.canvasFontScale();
  const double originalBlockScale = controller.blockSizeScale();
  const QString originalSymbolStyle = controller.symbolStyle();
  controller.setCanvasFontScale(1.23);
  controller.setBlockSizeScale(1.31);
  controller.setSymbolStyle(QStringLiteral("IEEE"));
  GuiController reloadedController;
  const bool settingsPersisted =
      std::abs(reloadedController.canvasFontScale() - 1.23) < 1e-9 &&
      std::abs(reloadedController.blockSizeScale() - 1.31) < 1e-9 &&
      reloadedController.symbolStyle() == QStringLiteral("IEC");
  controller.setCanvasFontScale(3.0);
  controller.setBlockSizeScale(0.1);
  const bool scalesClamped =
      std::abs(controller.canvasFontScale() - 1.5) < 1e-9 &&
      std::abs(controller.blockSizeScale() - 0.75) < 1e-9;
  controller.setCanvasFontScale(originalFontScale);
  controller.setBlockSizeScale(originalBlockScale);
  controller.setSymbolStyle(originalSymbolStyle);

  const bool passed = settingsPersisted && scalesClamped;
  QTextStream(stdout) << "Canvas display settings persistence and range: "
                      << (passed ? "passed" : "failed") << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
