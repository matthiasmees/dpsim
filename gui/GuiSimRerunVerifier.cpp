// SPDX-License-Identifier: MPL-2.0

#include "GuiSimRerunVerifier.h"

#include "GuiController.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

int verifySimRerun(GuiController &controller, const QStringList &arguments) {
  const int argumentIndex =
      arguments.indexOf(QStringLiteral("--verify-sim-rerun"));
  if (argumentIndex < 0)
    return EXIT_SUCCESS;

  try {
    if (arguments.size() <= argumentIndex + 2)
      throw std::runtime_error("Pass a saved .sim path and a JSON result "
                               "path to the rerun check.");
    QEventLoop initialUiSettleLoop;
    QTimer::singleShot(300, &initialUiSettleLoop, &QEventLoop::quit);
    initialUiSettleLoop.exec();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (controller.layouting()) {
      QEventLoop initialLayoutLoop;
      QTimer initialLayoutTimeout;
      initialLayoutTimeout.setSingleShot(true);
      QObject::connect(&controller, &GuiController::layoutingChanged,
                       &initialLayoutLoop, [&controller, &initialLayoutLoop]() {
                         if (!controller.layouting())
                           initialLayoutLoop.quit();
                       });
      QObject::connect(&initialLayoutTimeout, &QTimer::timeout,
                       &initialLayoutLoop, &QEventLoop::quit);
      initialLayoutTimeout.start(120000);
      initialLayoutLoop.exec();
      if (controller.layouting())
        throw std::runtime_error(
            "The initial template layout did not settle before project open.");
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QUrl projectUrl =
        QUrl::fromLocalFile(arguments.at(argumentIndex + 1));
    if (!controller.loadCase(projectUrl) || !controller.errorTitle().isEmpty())
      throw std::runtime_error("Could not reopen the saved .sim project: " +
                               controller.errorDetails().toStdString());

    QEventLoop simulationLoop;
    QTimer simulationTimeout;
    simulationTimeout.setSingleShot(true);
    QObject::connect(&controller, &GuiController::runningChanged,
                     &simulationLoop, [&controller, &simulationLoop]() {
                       if (!controller.running())
                         simulationLoop.quit();
                     });
    QObject::connect(&simulationTimeout, &QTimer::timeout, &simulationLoop,
                     &QEventLoop::quit);
    controller.runSimulation();
    if (controller.running()) {
      simulationTimeout.start(120000);
      simulationLoop.exec();
    }
    if (controller.running() || !controller.errorTitle().isEmpty())
      throw std::runtime_error("The reopened .sim project did not rerun: " +
                               controller.errorDetails().toStdString());
    if (controller.results().isEmpty())
      throw std::runtime_error(
          "The reopened .sim run returned no measurements (template=" +
          controller.templateId().toStdString() +
          ", mode=" + controller.mode().toStdString() +
          ", status=" + controller.status().toStdString() + ", log=" +
          controller.logs().join(QStringLiteral(" | ")).toStdString() + ")");

    const QByteArray serialized =
        QJsonDocument::fromVariant(controller.results())
            .toJson(QJsonDocument::Compact);
    QFile resultsFile(arguments.at(argumentIndex + 2));
    if (!resultsFile.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        resultsFile.write(serialized) != serialized.size() ||
        !resultsFile.flush())
      throw std::runtime_error(
          "Could not write the reopened .sim run results.");
    QTextStream(stdout) << "Reopened .sim process rerun completed.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << ".sim process round-trip failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
