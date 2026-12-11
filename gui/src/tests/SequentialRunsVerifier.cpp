#include "SequentialRunsVerifier.h"

#include "GuiController.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QTextStream>
#include <QThreadPool>
#include <QTimer>
#include <QVariant>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

int verifySequentialRuns() {
  try {
    GuiController controller;
    controller.setTemplateId(QStringLiteral("ieee39"));
    controller.setMode(QStringLiteral("EMT"));
    controller.setConfigurationValue(QStringLiteral("timeStepSeconds"), 5e-5);
    controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                     0.01);
    std::vector<double> progressUpdates;
    QObject::connect(&controller, &GuiController::progressChanged,
                     [&controller, &progressUpdates]() {
                       if (controller.running() &&
                           !controller.progressIndeterminate())
                         progressUpdates.push_back(controller.progress());
                     });
    const auto runAndWait = [&controller]() {
      QEventLoop loop;
      QObject::connect(&controller, &GuiController::runningChanged, &loop,
                       [&controller, &loop]() {
                         if (!controller.running())
                           loop.quit();
                       });
      QTimer::singleShot(120000, &loop, &QEventLoop::quit);
      controller.runSimulation();
      if (!controller.running())
        throw std::runtime_error(
            QStringLiteral("The sequential-run simulation did not start "
                           "(previewing=%1, mode=%2, template=%3).")
                .arg(controller.previewing())
                .arg(controller.mode(), controller.templateId())
                .toStdString());
      if (controller.running())
        loop.exec();
      if (controller.running())
        throw std::runtime_error("Timed out waiting for the GUI simulation.");
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      return controller.results();
    };
    const QVariantMap firstRun = runAndWait();
    const QString firstRunId =
        firstRun.value(QStringLiteral("runId")).toString();
    const QVariantList firstRawSources =
        firstRun.value(QStringLiteral("rawDataSources")).toList();
    const QString firstRawPath = firstRawSources.isEmpty()
                                     ? QString{}
                                     : firstRawSources.first()
                                           .toMap()
                                           .value(QStringLiteral("path"))
                                           .toString();
    const QVariantList loads =
        controller.configuration().value(QStringLiteral("loads")).toList();
    if (firstRunId.isEmpty() ||
        firstRun.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        loads.isEmpty() || firstRawPath.isEmpty() ||
        !QFileInfo::exists(firstRawPath) ||
        firstRun.value(QStringLiteral("rawSampleCount")).toInt() <
            firstRun.value(QStringLiteral("sampleCount")).toInt())
      throw std::runtime_error(
          "The first sequential EMT run did not retain and reference its "
          "full-resolution CSV data.");
    const QVariantMap load = loads.first().toMap();
    const QString loadId = load.value(QStringLiteral("id")).toString();
    const double initialPower =
        load.value(QStringLiteral("activePowerKw")).toDouble();
    controller.setComponentValue(QStringLiteral("load"), loadId,
                                 QStringLiteral("activePowerKw"),
                                 initialPower * 1.5);
    const QVariantMap secondRun = runAndWait();
    const QString secondRunId =
        secondRun.value(QStringLiteral("runId")).toString();
    const QVariantList secondRawSources =
        secondRun.value(QStringLiteral("rawDataSources")).toList();
    const QString secondRawPath = secondRawSources.isEmpty()
                                      ? QString{}
                                      : secondRawSources.first()
                                            .toMap()
                                            .value(QStringLiteral("path"))
                                            .toString();
    const QVariantList firstPower =
        firstRun.value(QStringLiteral("activePower")).toList();
    const QVariantList secondPower =
        secondRun.value(QStringLiteral("activePower")).toList();
    if (secondRunId.isEmpty() || secondRunId == firstRunId ||
        secondRun.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        secondRawPath.isEmpty() || !QFileInfo::exists(secondRawPath) ||
        secondRawPath == firstRawPath ||
        secondRun.value(QStringLiteral("rawSampleCount")).toInt() <
            secondRun.value(QStringLiteral("sampleCount")).toInt() ||
        firstPower.isEmpty() || secondPower.isEmpty() ||
        std::abs(firstPower.last().toDouble() - secondPower.last().toDouble()) <
            1e-5 ||
        progressUpdates.size() < 2 || controller.progress() < 0.999 ||
        controller.results().value(QStringLiteral("runId")).toString() !=
            secondRunId)
      throw std::runtime_error(
          "The second EMT run reused stale result identity or plot data.");
    GuiController canvasController;
    canvasController.createStarterModel();
    canvasController.setConfigurationValue(
        QStringLiteral("simulationTimeSeconds"), 0.01);
    std::vector<double> canvasProgressUpdates;
    QObject::connect(&canvasController, &GuiController::progressChanged,
                     [&canvasController, &canvasProgressUpdates]() {
                       if (canvasController.running() &&
                           !canvasController.progressIndeterminate())
                         canvasProgressUpdates.push_back(
                             canvasController.progress());
                     });
    QEventLoop canvasLoop;
    QObject::connect(&canvasController, &GuiController::runningChanged,
                     &canvasLoop, [&canvasController, &canvasLoop]() {
                       if (!canvasController.running())
                         canvasLoop.quit();
                     });
    QTimer::singleShot(120000, &canvasLoop, &QEventLoop::quit);
    canvasController.runSimulation();
    if (canvasController.running())
      canvasLoop.exec();
    if (canvasController.running() ||
        canvasController.progressIndeterminate() ||
        canvasProgressUpdates.size() < 2 ||
        canvasController.progress() < 0.999 ||
        !canvasController.errorTitle().isEmpty())
      throw std::runtime_error(
          "The in-process EMT canvas run did not publish percentage "
          "progress through completion.");
    for (const QString &mode : {QStringLiteral("DP"), QStringLiteral("EMT")}) {
      GuiController ieee9Controller;
      ieee9Controller.setTemplateId(QStringLiteral("ieee9-pf"));
      ieee9Controller.setMode(mode);
      ieee9Controller.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                            5e-5);
      ieee9Controller.setConfigurationValue(
          QStringLiteral("simulationTimeSeconds"), 0.01);
      std::vector<double> ieee9ProgressUpdates;
      QObject::connect(&ieee9Controller, &GuiController::progressChanged,
                       [&ieee9Controller, &ieee9ProgressUpdates]() {
                         if (ieee9Controller.running() &&
                             !ieee9Controller.progressIndeterminate())
                           ieee9ProgressUpdates.push_back(
                               ieee9Controller.progress());
                       });
      QEventLoop ieee9Loop;
      QObject::connect(&ieee9Controller, &GuiController::runningChanged,
                       &ieee9Loop, [&ieee9Controller, &ieee9Loop]() {
                         if (!ieee9Controller.running())
                           ieee9Loop.quit();
                       });
      QTimer::singleShot(120000, &ieee9Loop, &QEventLoop::quit);
      ieee9Controller.runSimulation();
      if (ieee9Controller.running())
        ieee9Loop.exec();
      if (ieee9Controller.running() ||
          ieee9Controller.progressIndeterminate() ||
          ieee9ProgressUpdates.size() < 2 ||
          ieee9Controller.progress() < 0.999 ||
          !ieee9Controller.errorTitle().isEmpty())
        throw std::runtime_error(
            QStringLiteral("The IEEE 9-bus %1 runner did not publish "
                           "percentage progress through completion.")
                .arg(mode)
                .toStdString());
    }
    GuiController cancelledController;
    cancelledController.setTemplateId(QStringLiteral("ieee39"));
    cancelledController.setMode(QStringLiteral("EMT"));
    cancelledController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                              5e-5);
    cancelledController.setConfigurationValue(
        QStringLiteral("simulationTimeSeconds"), 10.0);
    QEventLoop cancelledLoop;
    QObject::connect(&cancelledController, &GuiController::runningChanged,
                     &cancelledLoop, [&cancelledController, &cancelledLoop]() {
                       if (!cancelledController.running())
                         cancelledLoop.quit();
                     });
    QTimer::singleShot(50, &cancelledController, [&cancelledController]() {
      cancelledController.stopPreview();
    });
    QTimer::singleShot(30000, &cancelledLoop, &QEventLoop::quit);
    cancelledController.runSimulation();
    if (!cancelledController.running())
      throw std::runtime_error("The cancellable EMT run did not start.");
    cancelledLoop.exec();
    if (cancelledController.running() ||
        !cancelledController.results()
             .value(QStringLiteral("cancelled"))
             .toBool())
      throw std::runtime_error(
          "Stopping an in-process EMT run did not return partial results.");

    auto *closingController = new GuiController;
    closingController->setTemplateId(QStringLiteral("ieee39"));
    closingController->setMode(QStringLiteral("EMT"));
    closingController->setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                             5e-5);
    closingController->setConfigurationValue(
        QStringLiteral("simulationTimeSeconds"), 10.0);
    closingController->runSimulation();
    if (!closingController->running()) {
      delete closingController;
      throw std::runtime_error(
          "The controller-shutdown EMT run did not start.");
    }
    delete closingController;
    if (!QThreadPool::globalInstance()->waitForDone(30000))
      throw std::runtime_error("The simulation worker did not stop after its "
                               "controller was closed.");
    QCoreApplication::processEvents();
    std::cout << "Sequential EMT GUI runs published distinct run IDs, "
                 "retained separate full-resolution CSV sources, refreshed "
                 "the second run's load-power plot, and reported progress "
                 "through completion for editable canvas and IEEE 9-bus DP "
                 "and EMT runs; stop and controller shutdown retained safe "
                 "worker lifetimes\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Sequential run verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
