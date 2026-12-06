// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleCommandDispatcher.h"

#include "DpsimTopologyLayout.h"
#include "GuiCppResultPersistenceVerifier.h"
#include "SimulationAdapter.h"

#include <QTextStream>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>

std::optional<int> dispatchCppExampleCommands(const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--list-cxx-examples"))) {
    QTextStream output(stdout);
    for (const QVariant &value : DpsimSimulationAdapter{}.templates()) {
      const QVariantMap item = value.toMap();
      if (item.value(QStringLiteral("executionKind")).toString() !=
          QStringLiteral("standalone-cxx"))
        continue;
      output << item.value(QStringLiteral("id")).toString() << '\t'
             << item.value(QStringLiteral("source")).toString() << '\n';
    }
    return EXIT_SUCCESS;
  }
  const int previewExampleIndex =
      arguments.indexOf(QStringLiteral("--preview-cxx-example"));
  if (previewExampleIndex >= 0 && arguments.size() > previewExampleIndex + 1) {
    const QString templateId = arguments.at(previewExampleIndex + 1);
    QVariantMap configuration{
        {QStringLiteral("_previewOnly"), true},
        {QStringLiteral("_guiTopologyLayout"), QStringLiteral("Quadratic")}};
    try {
      const QVariantMap preview = DpsimSimulationAdapter{}.run(
          QStringLiteral("Preview"), templateId, configuration, {});
      const QVariantMap topology =
          preview.value(QStringLiteral("topology")).toMap();
      const int buses = topology.value(QStringLiteral("buses")).toList().size();
      const QVariantList components =
          topology.value(QStringLiteral("components")).toList();
      const QVariantMap layoutConfiguration{
          {QStringLiteral("buses"), topology.value(QStringLiteral("buses"))},
          {QStringLiteral("baseComponents"), components}};
      const QVariantMap layout = DpsimTopologyLayout{}.renderLayout(
          templateId, layoutConfiguration,
          QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      const QVariantMap positions =
          layout.value(QStringLiteral("positions")).toMap();
      const QVariantMap routes = layout.value(QStringLiteral("routes")).toMap();
      const double canvasWidth =
          layout.value(QStringLiteral("canvasWidth")).toDouble();
      const double canvasHeight =
          layout.value(QStringLiteral("canvasHeight")).toDouble();
      bool routesOrthogonalAndOnBusPorts = !routes.isEmpty();
      for (auto route = routes.cbegin();
           route != routes.cend() && routesOrthogonalAndOnBusPorts; ++route) {
        const QString busId = route.key().section(QLatin1Char('|'), 1);
        const QVariantMap bus =
            positions.value(QStringLiteral("bus:") + busId).toMap();
        const QVariantList points = route.value().toList();
        if (bus.isEmpty() || points.size() < 2) {
          routesOrthogonalAndOnBusPorts = false;
          break;
        }
        const QVariantMap anchor = points.front().toMap();
        const double dx = (anchor.value(QStringLiteral("x")).toDouble() -
                           bus.value(QStringLiteral("x")).toDouble()) *
                          canvasWidth;
        const double dy = (anchor.value(QStringLiteral("y")).toDouble() -
                           bus.value(QStringLiteral("y")).toDouble()) *
                          canvasHeight;
        const bool verticalBar =
            qRound(bus.value(QStringLiteral("rotationDeg")).toDouble()) % 180 !=
            0;
        const bool midpointPort =
            verticalBar
                ? std::abs(std::abs(dx) - 4.0) < 1e-5 && std::abs(dy) < 1e-5
                : std::abs(dx) < 1e-5 && std::abs(std::abs(dy) - 4.0) < 1e-5;
        if (!midpointPort) {
          routesOrthogonalAndOnBusPorts = false;
          break;
        }
        for (qsizetype pointIndex = 1; pointIndex < points.size();
             ++pointIndex) {
          const QVariantMap previous = points[pointIndex - 1].toMap();
          const QVariantMap current = points[pointIndex].toMap();
          const double segmentX =
              (current.value(QStringLiteral("x")).toDouble() -
               previous.value(QStringLiteral("x")).toDouble()) *
              canvasWidth;
          const double segmentY =
              (current.value(QStringLiteral("y")).toDouble() -
               previous.value(QStringLiteral("y")).toDouble()) *
              canvasHeight;
          if (std::abs(segmentX) > 1e-5 && std::abs(segmentY) > 1e-5) {
            routesOrthogonalAndOnBusPorts = false;
            break;
          }
        }
      }
      bool generatorModelFound = false;
      for (const QVariant &value : components) {
        const QVariantMap component = value.toMap();
        const QString modelType =
            component.value(QStringLiteral("modelType")).toString().toLower();
        const QString identity =
            (component.value(QStringLiteral("id")).toString() +
             QLatin1Char(' ') +
             component.value(QStringLiteral("name")).toString())
                .toLower();
        if (component.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("source") &&
            (modelType.contains(QStringLiteral("generator")) ||
             modelType.contains(QStringLiteral("synchron")) ||
             modelType.contains(QStringLiteral("syngen")) ||
             identity.contains(QStringLiteral("generator")) ||
             identity.contains(QStringLiteral("syngen")) ||
             identity.contains(QStringLiteral("syncgen")) ||
             identity.startsWith(QStringLiteral("gen")))) {
          generatorModelFound = true;
          break;
        }
      }
      const int routeCount = routes.size();
      QTextStream(stdout) << "C++ topology preview: " << buses << " buses, "
                          << components.size() << " components, " << routeCount
                          << " routed connections; auto layout "
                          << (routesOrthogonalAndOnBusPorts ? "passed"
                                                            : "failed")
                          << "; generator model "
                          << (generatorModelFound ? "recognized"
                                                  : "not present")
                          << '\n';
      return buses > 0 && !components.isEmpty() && routeCount > 0 &&
                     routesOrthogonalAndOnBusPorts
                 ? EXIT_SUCCESS
                 : EXIT_FAILURE;
    } catch (const std::exception &error) {
      qCritical().noquote() << "C++ topology preview failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  const int verifyLayoutsIndex =
      arguments.indexOf(QStringLiteral("--verify-cxx-layout-plots"));
  if (verifyLayoutsIndex >= 0) {
    if (arguments.size() <= verifyLayoutsIndex + 1) {
      qCritical() << "Usage: dpsim-gui --verify-cxx-layout-plots cpp-TARGET";
      return EXIT_FAILURE;
    }
    try {
      const QString templateId = arguments.at(verifyLayoutsIndex + 1);
      QVariantMap configuration{
          {QStringLiteral("_guiTopologyLayout"), QStringLiteral("Quadratic")}};
      QVariantMap previewConfiguration{
          {QStringLiteral("_previewOnly"), true},
          {QStringLiteral("_guiTopologyLayout"), QStringLiteral("Quadratic")}};
      const QVariantMap preview = DpsimSimulationAdapter{}.run(
          QStringLiteral("Preview"), templateId, previewConfiguration, {});
      const QVariantMap topology =
          preview.value(QStringLiteral("topology")).toMap();
      const QVariantList buses =
          topology.value(QStringLiteral("buses")).toList();
      const QVariantList components =
          topology.value(QStringLiteral("components")).toList();
      const QVariantMap layoutConfiguration{
          {QStringLiteral("buses"), buses},
          {QStringLiteral("baseComponents"), components}};
      const QVariantMap layout = DpsimTopologyLayout{}.renderLayout(
          templateId, layoutConfiguration,
          QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      const QVariantMap routes = layout.value(QStringLiteral("routes")).toMap();
      const QVariantMap positions =
          layout.value(QStringLiteral("positions")).toMap();
      if (buses.isEmpty() || components.isEmpty() || routes.isEmpty() ||
          positions.isEmpty())
        throw std::runtime_error(
            "The C++ auto layout did not produce renderable topology and "
            "routed connections.");
      const QVariantMap results = DpsimSimulationAdapter{}.run(
          QStringLiteral("PF"), templateId, configuration,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList referenceTime =
          results.value(QStringLiteral("time")).toList();
      const QVariantList referenceSeries =
          results.value(QStringLiteral("plotSeries")).toList();
      if (referenceTime.isEmpty() || referenceSeries.isEmpty())
        throw std::runtime_error(
            "The C++ example did not produce CSV plot data.");
      bool sawVoltage = false;
      bool sawCurrent = false;
      for (const QVariant &value : referenceSeries) {
        const QVariantMap signal = value.toMap();
        const QVariantList values =
            signal.value(QStringLiteral("values")).toList();
        const QVariantList signalTimes =
            signal.value(QStringLiteral("times")).toList();
        if (values.isEmpty() || values.size() != signalTimes.size())
          throw std::runtime_error(
              QStringLiteral("Signal %1 has no matching per-signal time axis.")
                  .arg(signal.value(QStringLiteral("name")).toString())
                  .toStdString());
        sawVoltage =
            sawVoltage || signal.value(QStringLiteral("unit")).toString() ==
                              QStringLiteral("V");
        sawCurrent =
            sawCurrent || signal.value(QStringLiteral("unit")).toString() ==
                              QStringLiteral("A");
      }
      if (!sawVoltage || !sawCurrent)
        throw std::runtime_error("The example CSV data did not expose both "
                                 "voltage and current signals.");
      const GuiCppResultPersistenceVerifier::Result persistence =
          GuiCppResultPersistenceVerifier::verify(
              templateId, DpsimSimulationAdapter{}.templates(), configuration,
              results);
      if (!persistence.error.isEmpty())
        throw std::runtime_error(persistence.error.toStdString());
      QTextStream(stdout) << "C++ auto layout and plots: passed ("
                          << buses.size() << " buses, " << routes.size()
                          << " routes, " << referenceTime.size() << " samples, "
                          << referenceSeries.size()
                          << " signals with per-series time axes, project "
                          << "save/reload retained "
                          << persistence.retainedRawFiles
                          << " full-resolution CSV files)\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      qCritical().noquote() << "C++ layout plot check failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  return std::nullopt;
}
