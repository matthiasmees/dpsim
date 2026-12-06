// SPDX-License-Identifier: MPL-2.0

#include "GuiControllerStartupDispatcher.h"

#include "CanvasSettingsVerifier.h"
#include "GuiBenchmarkLayoutCommand.h"
#include "GuiController.h"

#include <QString>

std::optional<int>
dispatchControllerStartupCommands(GuiController &controller,
                                  const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--verify-canvas-settings")))
    return verifyCanvasSettings(controller);

  const int openExampleIndex =
      arguments.indexOf(QStringLiteral("--open-cxx-example"));
  if (openExampleIndex >= 0 && arguments.size() > openExampleIndex + 1)
    controller.setTemplateId(arguments.at(openExampleIndex + 1));

  const int openBenchmarkIndex =
      arguments.indexOf(QStringLiteral("--open-benchmark"));
  if (openBenchmarkIndex >= 0 && arguments.size() > openBenchmarkIndex + 1)
    controller.setTemplateId(arguments.at(openBenchmarkIndex + 1));

  return dispatchBenchmarkLayoutCommand(controller, arguments);
}
