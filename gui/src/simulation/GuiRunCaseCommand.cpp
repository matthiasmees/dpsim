// SPDX-License-Identifier: MPL-2.0

#include "GuiRunCaseCommand.h"

#include "SimulationAdapter.h"

#include <QTextStream>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <thread>

std::optional<int> runCaseCommand(const QStringList &arguments) {
  const int runCaseIndex = arguments.indexOf(QStringLiteral("--run-case"));
  if (runCaseIndex >= 0) {
    if (arguments.size() < runCaseIndex + 3) {
      qCritical() << "Usage: dpsim-gui --run-case PF|DP|EMT TEMPLATE_ID";
      return EXIT_FAILURE;
    }
    try {
      const QString mode = arguments.at(runCaseIndex + 1);
      const QString templateId = arguments.at(runCaseIndex + 2);
      QVariantMap configuration;
      int cancelAfterMs = 0;
      for (int i = runCaseIndex + 3; i + 1 < arguments.size(); i += 2) {
        const QString option = arguments.at(i);
        if (option == QStringLiteral("--plot-bus")) {
          configuration.insert(QStringLiteral("plotBus"), arguments.at(i + 1));
          continue;
        }
        if (option == QStringLiteral("--layout")) {
          configuration.insert(QStringLiteral("_guiTopologyLayout"),
                               arguments.at(i + 1));
          continue;
        }
        if (option == QStringLiteral("--add-load-at")) {
          QVariantList loads =
              configuration.value(QStringLiteral("extraLoads")).toList();
          loads.push_back(QVariantMap{
              {"id", QStringLiteral("extraLoad%1").arg(loads.size() + 1)},
              {"bus", arguments.at(i + 1)},
              {"activePowerMw", 10.0},
              {"reactivePowerMvar", 5.0}});
          configuration.insert(QStringLiteral("extraLoads"), loads);
          continue;
        }
        if (option == QStringLiteral("--add-bus")) {
          const QString busId = arguments.at(i + 1).toUpper();
          QVariantList buses =
              configuration.value(QStringLiteral("extraBuses")).toList();
          const QString expected =
              QStringLiteral("BUS%1").arg(10 + buses.size());
          if (busId != expected)
            throw std::invalid_argument("IEEE9 added buses must be numbered "
                                        "BUS10 and upward in order.");
          buses.push_back(QVariantMap{{"id", busId}, {"baseVoltageKv", 230.0}});
          configuration.insert(QStringLiteral("extraBuses"), buses);
          continue;
        }
        if (option == QStringLiteral("--add-line")) {
          const QStringList buses = arguments.at(i + 1).split(QLatin1Char(','));
          if (buses.size() != 2)
            throw std::invalid_argument(
                "--add-line requires BUS4,BUS5 style endpoints.");
          QVariantList lines =
              configuration.value(QStringLiteral("extraLines")).toList();
          lines.push_back(QVariantMap{
              {"id", QStringLiteral("extraLine%1").arg(lines.size() + 1)},
              {"from", buses[0]},
              {"to", buses[1]}});
          configuration.insert(QStringLiteral("extraLines"), lines);
          continue;
        }
        if (option == QStringLiteral("--add-transformer")) {
          const QStringList buses = arguments.at(i + 1).split(QLatin1Char(','));
          if (buses.size() != 2)
            throw std::invalid_argument(
                "--add-transformer requires BUS1,BUS5 style endpoints.");
          QVariantList transformers =
              configuration.value(QStringLiteral("extraTransformers")).toList();
          transformers.push_back(
              QVariantMap{{"id", QStringLiteral("extraTransformer%1")
                                     .arg(transformers.size() + 1)},
                          {"from", buses[0]},
                          {"to", buses[1]}});
          configuration.insert(QStringLiteral("extraTransformers"),
                               transformers);
          continue;
        }
        bool ok = false;
        const double value = arguments.at(i + 1).toDouble(&ok);
        if (!ok)
          throw std::invalid_argument("Case parameter values must be numeric.");
        if (option == QStringLiteral("--voltage-kv"))
          configuration.insert(QStringLiteral("sourceVoltageKv"), value);
        else if (option == QStringLiteral("--load-kw"))
          configuration.insert(QStringLiteral("loadActiveKw"), value);
        else if (option == QStringLiteral("--load-kvar"))
          configuration.insert(QStringLiteral("loadReactiveKvar"), value);
        else if (option == QStringLiteral("--line-resistance"))
          configuration.insert(QStringLiteral("lineResistance"), value);
        else if (option == QStringLiteral("--line-count"))
          configuration.insert(QStringLiteral("lineCount"), value);
        else if (option == QStringLiteral("--load-count"))
          configuration.insert(QStringLiteral("loadCount"), value);
        else if (option == QStringLiteral("--bus-count"))
          configuration.insert(QStringLiteral("busCount"), value);
        else if (option == QStringLiteral("--cancel-after-ms"))
          cancelAfterMs = static_cast<int>(value);
        else
          throw std::invalid_argument("Unknown case parameter option.");
      }
      auto stopRequested = std::make_shared<std::atomic_bool>(false);
      std::thread cancelThread;
      if (cancelAfterMs > 0)
        cancelThread = std::thread([stopRequested, cancelAfterMs]() {
          std::this_thread::sleep_for(std::chrono::milliseconds(cancelAfterMs));
          stopRequested->store(true);
        });
      QVariantMap results;
      try {
        results = DpsimSimulationAdapter{}.run(mode, templateId, configuration,
                                               stopRequested);
      } catch (...) {
        if (cancelThread.joinable())
          cancelThread.join();
        throw;
      }
      if (cancelThread.joinable())
        cancelThread.join();
      QTextStream output(stdout);
      output << "Mode: " << mode << "\nCase: "
             << results.value(QStringLiteral("caseName")).toString() << '\n';
      if (results.value(QStringLiteral("executionKind")).toString() ==
          QStringLiteral("standalone-cxx")) {
        const QVariantList genericTime =
            results.value(QStringLiteral("time")).toList();
        const QVariantList genericSeries =
            results.value(QStringLiteral("plotSeries")).toList();
        output << "Execution: standalone C++ example as authored\n"
               << "Logged samples: " << genericTime.size() << "\n"
               << "Plotted signals: " << genericSeries.size() << "\n"
               << "Topology SVG: "
               << (results.contains(QStringLiteral("topologySvgPath"))
                       ? QStringLiteral("available")
                       : QStringLiteral("not exported"))
               << '\n';
        for (const QVariant &seriesValue : genericSeries) {
          const QVariantMap series = seriesValue.toMap();
          output << "  " << series.value(QStringLiteral("name")).toString()
                 << " (" << series.value(QStringLiteral("unit")).toString()
                 << ")\n";
        }
        output << results.value(QStringLiteral("externalLog")).toString();
        return EXIT_SUCCESS;
      }
      if (results.contains(QStringLiteral("plotBusName")))
        output << "Plot bus: "
               << results.value(QStringLiteral("plotBusName")).toString()
               << '\n';
      if (results.contains(QStringLiteral("time"))) {
        const QVariantList time =
            results.value(QStringLiteral("time")).toList();
        output << "Samples: " << time.size()
               << "\nTime range: " << time.first().toDouble() << " to "
               << time.last().toDouble() << " s\n";
        output << "Stopped early: "
               << (results.value(QStringLiteral("cancelled")).toBool() ? "yes"
                                                                       : "no")
               << '\n';
        const QVariantList voltage =
            results.value(QStringLiteral("voltage")).toList();
        output << "Voltage samples: " << voltage.size() << " ("
               << voltage.first().toDouble() << " to "
               << voltage.last().toDouble() << " V)\n";
      } else {
        const QVariantList voltage =
            results.value(QStringLiteral("voltagePu")).toList();
        const QVariantList active =
            results.value(QStringLiteral("activePowerMw")).toList();
        const QVariantList reactive =
            results.value(QStringLiteral("reactivePowerMvar")).toList();
        output << "Bus\tVoltage (pu)\tP injection (MW)\tQ injection (Mvar)\n";
        for (qsizetype i = 0; i < voltage.size(); ++i)
          output << "Bus " << i + 1 << '\t' << voltage[i].toDouble() << '\t'
                 << active[i].toDouble() << '\t' << reactive[i].toDouble()
                 << '\n';
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      qCritical().noquote() << "DPsim case failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  return std::nullopt;
}
