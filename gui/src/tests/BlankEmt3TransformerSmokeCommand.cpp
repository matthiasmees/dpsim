#include "BlankEmt3TransformerSmokeCommand.h"

#include "SimulationAdapter.h"

#include <QTextStream>

#include <cmath>
#include <cstdlib>
#include <memory>
#include <stdexcept>

int runBlankEmt3TransformerSmoke() {
  QVariantMap configuration{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 50e-6},
      {QStringLiteral("simulationTimeSeconds"), 2e-4},
      {QStringLiteral("nominalVoltageV"), 400.0},
      {QStringLiteral("_guiForceGeneratedEmtForVerification"), true},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("high_bus")},
                       {QStringLiteral("name"), QStringLiteral("High bus")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("low_bus")},
                       {QStringLiteral("name"), QStringLiteral("Low bus")}}}},
      {QStringLiteral("emt3Components"),
       QVariantList{
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("source")},
               {QStringLiteral("kind"), QStringLiteral("network-injection")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("high_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("voltageV"), 400.0},
                            {QStringLiteral("resistanceOhm"), 0.1}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("step_down")},
               {QStringLiteral("kind"), QStringLiteral("transformer")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("high_bus"),
                            QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                            {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                            {QStringLiteral("ratedPowerVA"), 100000.0},
                            {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                            {QStringLiteral("phaseShiftRad"), 0.0},
                            {QStringLiteral("resistanceOhm"), 0.05},
                            {QStringLiteral("inductanceH"), 1e-3}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("ssn_step_down")},
               {QStringLiteral("kind"), QStringLiteral("ssn-transformer")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("high_bus"),
                            QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                            {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                            {QStringLiteral("ratedPowerVA"), 100000.0},
                            {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                            {QStringLiteral("phaseShiftRad"), 0.0},
                            {QStringLiteral("resistanceOhm"), 0.05},
                            {QStringLiteral("inductanceH"), 1e-3},
                            {QStringLiteral("noLoadCurrentPu"), 0.01},
                            {QStringLiteral("noLoadLossPu"), 0.001}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("load")},
               {QStringLiteral("kind"), QStringLiteral("pq-load")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                            {QStringLiteral("reactivePowerVar"), 1000.0}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("flux_reactor")},
               {QStringLiteral("kind"),
                QStringLiteral("piecewise-linear-inductor")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("inductanceH"), 0.01},
                            {QStringLiteral("kneeCurrentA"), 100.0},
                            {QStringLiteral("saturationCurrentA"), 200.0},
                            {QStringLiteral("saturationInductanceH"), 0.001}}}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ssn_coil")},
                       {QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                       {QStringLiteral("terminalCount"), 1},
                       {QStringLiteral("connections"),
                        QStringList{QStringLiteral("low_bus")}},
                       {QStringLiteral("parameters"),
                        QVariantMap{{QStringLiteral("inductanceH"), 0.5}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("ssn_cap")},
               {QStringLiteral("kind"), QStringLiteral("ssn-capacitor")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("capacitanceF"), 10e-6}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("impedance_busload")},
               {QStringLiteral("kind"), QStringLiteral("ssn-impedance-load")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("low_bus")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                            {QStringLiteral("reactivePowerVar"), 100.0}}}}}}};
  try {
    const QVariantMap results = DpsimSimulationAdapter{}.run(
        QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), configuration,
        std::make_shared<std::atomic_bool>(false));
    const QVariantList series =
        results.value(QStringLiteral("plotSeries")).toList();
    const int samples = results.value(QStringLiteral("sampleCount")).toInt();
    bool secondaryVoltageReady = false;
    bool inductorCurrentReady = false;
    bool ssnInductorCurrentReady = false;
    bool ssnCapacitorCurrentReady = false;
    bool ssnImpedanceLoadCurrentReady = false;
    bool ssnTransformerCurrentReady = false;
    double measuredSecondaryVoltage = 0.0;
    for (const QVariant &entry : series) {
      const QVariantMap plot = entry.toMap();
      const QString plotName = plot.value(QStringLiteral("name")).toString();
      if (plotName.contains(QStringLiteral("i_inductor1_0"))) {
        const QVariantList values =
            plot.value(QStringLiteral("values")).toList();
        bool finite = !values.isEmpty();
        bool nonzero = false;
        for (const QVariant &value : values) {
          bool ok = false;
          const double sample = value.toDouble(&ok);
          finite = finite && ok && std::isfinite(sample);
          nonzero = nonzero || (ok && std::abs(sample) > 1e-6);
        }
        inductorCurrentReady = finite && nonzero;
      }
      auto hasFiniteNonzeroSeries = [&plot](const QString &needle) {
        if (!plot.value(QStringLiteral("name")).toString().contains(needle))
          return false;
        const QVariantList values =
            plot.value(QStringLiteral("values")).toList();
        bool finite = !values.isEmpty();
        bool nonzero = false;
        for (const QVariant &value : values) {
          bool ok = false;
          const double sample = value.toDouble(&ok);
          finite = finite && ok && std::isfinite(sample);
          nonzero = nonzero || (ok && std::abs(sample) > 1e-6);
        }
        return finite && nonzero;
      };
      ssnInductorCurrentReady =
          ssnInductorCurrentReady ||
          hasFiniteNonzeroSeries(QStringLiteral("i_inductor2_0"));
      ssnCapacitorCurrentReady =
          ssnCapacitorCurrentReady ||
          hasFiniteNonzeroSeries(QStringLiteral("i_capacitor1_0"));
      ssnImpedanceLoadCurrentReady =
          ssnImpedanceLoadCurrentReady ||
          hasFiniteNonzeroSeries(QStringLiteral("i_load2"));
      ssnTransformerCurrentReady =
          ssnTransformerCurrentReady ||
          hasFiniteNonzeroSeries(QStringLiteral("i_transformer2_0"));
      if (!plot.value(QStringLiteral("name"))
               .toString()
               .endsWith(QStringLiteral("v_node2_0")))
        continue;
      const QVariantList values = plot.value(QStringLiteral("values")).toList();
      if (!values.isEmpty()) {
        const double phaseVoltage = std::abs(values.front().toDouble());
        measuredSecondaryVoltage = phaseVoltage;
        secondaryVoltageReady = secondaryVoltageReady ||
                                (phaseVoltage > 150.0 && phaseVoltage < 220.0);
      }
    }
    QTextStream(stdout)
        << "EMT source and transformer canvas case completed with " << samples
        << " samples; 230 V-level PF/EMT transfer "
        << (secondaryVoltageReady ? "passed" : "failed")
        << " (first low-side phase sample: " << measuredSecondaryVoltage
        << " V); piecewise inductor waveform "
        << (inductorCurrentReady ? "passed" : "failed") << "; SSN inductor "
        << (ssnInductorCurrentReady ? "passed" : "failed") << "; SSN capacitor "
        << (ssnCapacitorCurrentReady ? "passed" : "failed")
        << "; SSN impedance load "
        << (ssnImpedanceLoadCurrentReady ? "passed" : "failed")
        << "; SSN transformer voltage-level mapping and current "
        << (ssnTransformerCurrentReady ? "passed" : "failed") << ".\n";
    return samples > 0 && secondaryVoltageReady && inductorCurrentReady &&
                   ssnInductorCurrentReady && ssnCapacitorCurrentReady &&
                   ssnImpedanceLoadCurrentReady && ssnTransformerCurrentReady
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
  } catch (const std::exception &error) {
    qCritical().noquote() << "Generated EMT transformer smoke run failed:"
                          << error.what();
    return EXIT_FAILURE;
  }
}
