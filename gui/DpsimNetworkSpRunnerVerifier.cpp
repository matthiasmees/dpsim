// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkSpRunnerVerifier.h"

#include "DpsimNetworkSpRunner.h"

#include <QTemporaryDir>

#include <cmath>
#include <iostream>

int verifyDpsimNetworkSpRunner() {
  QTemporaryDir output;
  if (!output.isValid()) {
    std::cerr
        << "SP runner verifier could not create a temporary output dir.\n";
    return 1;
  }

  GuiNetworkCase::CaseSpec spec;
  spec.buses.push_back(
      {QStringLiteral("bus1"), QStringLiteral("Bus 1"), 0.5, 0.5, 230.0});
  spec.sourceBus = QStringLiteral("bus1");
  spec.sourceId = QStringLiteral("source");
  spec.sourceKind = QStringLiteral("network-injection");
  spec.voltage = 230.0;
  spec.sourceResistance = 0.35;
  spec.shunts.push_back({QStringLiteral("load"), QStringLiteral("bus1"),
                         1.0 / 6.0, 0.0, QStringLiteral("6 ohm load")});

  try {
    const QVariantMap result = GuiNetworkSp::run(
        spec, output.path(), QStringLiteral("SP_SSNRUNNER_VALIDATION"));
    const QVariantList voltages =
        result.value(QStringLiteral("voltagePu")).toList();
    constexpr double expected = 6.0 / (6.0 + 0.35);
    const bool valid = result.value(QStringLiteral("mode")).toString() ==
                           QStringLiteral("SP") &&
                       result.value(QStringLiteral("converged")).toBool() &&
                       voltages.size() == 1 &&
                       std::abs(voltages.first().toDouble() - expected) < 1e-8;
    if (!valid) {
      std::cerr << "SP SSN source/shunt runner check failed; expected "
                << expected << " pu, got "
                << (voltages.isEmpty() ? -1.0 : voltages.first().toDouble())
                << " pu.\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "SP SSN runner threw: " << error.what() << '\n';
    return 1;
  }

  std::cout << "SP single-phase SSN runner source/shunt validation passed.\n";
  return 0;
}
