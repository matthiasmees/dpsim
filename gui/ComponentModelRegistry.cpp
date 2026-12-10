// SPDX-License-Identifier: MPL-2.0
#include "ComponentModelRegistry.h"

#include <QStringList>

namespace {
struct Mapping {
  const char *physicalType;
  const char *pf;
  const char *dpSsn;
  const char *emtSsn;
  const char *paletteGroup = "";
  bool primaryPalette = false;
  const char *parameterLabel = "";
  const char *spSsn = "";
  const char *dcSsn = "";
  const char *dpDcSsn = "";
};

Mapping mappingFor(const QString &kind) {
  if (kind == QStringLiteral("network-injection"))
    return {"Network injection",
            "SP::Ph1::NetworkInjection",
            "DP::Ph3::SSN::TheveninSource",
            "EMT::Ph3::SSN::TheveninSource",
            "Network",
            true,
            "",
            "SP::Ph1::SSN::TheveninSource",
            "EMT::DC::SSN::TheveninSource",
            "DP::DC::SSN::TheveninSource"};
  if (kind == QStringLiteral("voltage-source"))
    return {"Voltage source",
            "SP::Ph1::NetworkInjection",
            "DP::Ph3::SSN::TheveninSource",
            "EMT::Ph3::SSN::TheveninSource",
            "Sources",
            true,
            "Voltage source",
            "SP::Ph1::SSN::TheveninSource",
            "EMT::DC::SSN::TheveninSource",
            "DP::DC::SSN::TheveninSource"};
  if (kind == QStringLiteral("controlled-voltage-source") ||
      kind == QStringLiteral("voltage-source-norton"))
    return {"Voltage source",
            "SP::Ph1::NetworkInjection",
            "",
            "",
            "Sources",
            false,
            "",
            "SP::Ph1::SSN::TheveninSource"};
  if (kind == QStringLiteral("current-source"))
    return {"Current source",
            "",
            "DP::Ph3::SSN::CurrentSource",
            "EMT::Ph3::SSN::CurrentSource",
            "Sources",
            true,
            "",
            "SP::Ph1::SSN::CurrentSource",
            "EMT::DC::SSN::CurrentSource",
            "DP::DC::SSN::CurrentSource"};
  if (kind == QStringLiteral("controlled-current-source"))
    return {"Current source",
            "",
            "DP::Ph3::SSN::CurrentSource",
            "EMT::Ph3::SSN::CurrentSource",
            "Sources",
            false,
            "",
            "SP::Ph1::SSN::CurrentSource",
            "EMT::DC::SSN::CurrentSource",
            "DP::DC::SSN::CurrentSource"};
  if (kind == QStringLiteral("resistive-branch"))
    return {"Resistor",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::Resistor",
            "EMT::Ph3::SSN::Resistor",
            "",
            false,
            "",
            "SP::Ph1::SSN::Resistor",
            "",
            "DP::DC::SSN::Resistor"};
  if (kind == QStringLiteral("ssn-induction-motor"))
    return {"Induction motor",
            "SP::Ph1::Load",
            "DP::Ph3::SSN::InductionMotor",
            "EMT::Ph3::SSN_InductionMotor",
            "Loads",
            true,
            "Induction motor",
            "SP::Ph1::SSN::ImpedanceLoad"};
  if (kind == QStringLiteral("piecewise-linear-inductor"))
    return {"Saturable inductor",
            "SP::Ph1::Shunt",
            "DP::Ph3::SSN::PiecewiseLinearInductor",
            "EMT::Ph3::PiecewiseLinearInductor",
            "Passives",
            true,
            "Saturable inductor · SSN",
            "SP::Ph1::SSN::PiecewiseLinearInductor"};
  if (kind == QStringLiteral("ssn-impedance-load"))
    return {"Load",
            "SP::Ph1::Load",
            "DP::Ph3::SSN::ImpedanceLoad",
            "EMT::Ph3::SSN::ImpedanceLoad",
            "Loads",
            false,
            "",
            "SP::Ph1::SSN::ImpedanceLoad"};
  if (kind == QStringLiteral("ssn-pi-line"))
    return {"AC line",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::PiLine",
            "EMT::Ph3::SSN::PiLine",
            "Network",
            true,
            "AC line · SSN",
            "SP::Ph1::SSN::PiLine",
            "EMT::DC::SSN::PiLine",
            "DP::DC::SSN::PiLine"};
  if (kind.contains(QStringLiteral("capacitor"), Qt::CaseInsensitive))
    return {"Capacitor",
            "SP::Ph1::Shunt",
            "DP::Ph3::SSN::Capacitor",
            "EMT::Ph3::SSN::Capacitor",
            "Passives",
            kind == QStringLiteral("capacitor"),
            "",
            "SP::Ph1::SSN::Capacitor",
            "EMT::DC::SSN::Capacitor",
            "DP::DC::SSN::Capacitor"};
  if (kind.contains(QStringLiteral("inductor"), Qt::CaseInsensitive))
    return {"Inductor",
            "SP::Ph1::Shunt",
            "DP::Ph3::SSN::Inductor",
            "EMT::Ph3::SSN::Inductor",
            "Passives",
            kind == QStringLiteral("inductor"),
            "",
            kind == QStringLiteral("piecewise-linear-inductor")
                ? "SP::Ph1::SSN::PiecewiseLinearInductor"
                : "SP::Ph1::SSN::Inductor",
            kind == QStringLiteral("piecewise-linear-inductor")
                ? ""
                : "EMT::DC::SSN::Inductor",
            kind == QStringLiteral("piecewise-linear-inductor")
                ? ""
                : "DP::DC::SSN::Inductor"};
  if (kind == QStringLiteral("ssn-rlc"))
    return {"Series RLC element",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::Full_Serial_RLC",
            "EMT::Ph3::SSN::Full_Serial_RLC",
            "Passives",
            true,
            "Series RLC element",
            "SP::Ph1::SSN::SeriesRLC"};
  if (kind.contains(QStringLiteral("transformer"), Qt::CaseInsensitive))
    return {"Transformer",
            "SP::Ph1::Transformer",
            "DP::Ph3::SSN::Transformer",
            "EMT::Ph3::SSN::Transformer",
            kind == QStringLiteral("ssn-transformer") ? "Network" : "",
            kind == QStringLiteral("ssn-transformer"),
            kind == QStringLiteral("ssn-transformer") ? "Transformer" : "",
            "SP::Ph1::SSN::Transformer",
            "EMT::DC::SSN::Transformer",
            "DP::DC::SSN::Transformer"};
  if (kind == QStringLiteral("pi-line") || kind == QStringLiteral("rx-line"))
    return {"AC line",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::PiLine",
            "EMT::Ph3::SSN::PiLine",
            "",
            false,
            "",
            "SP::Ph1::SSN::PiLine"};
  if (kind == QStringLiteral("half-decoupling-line"))
    return {"AC line",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::PiLine",
            "EMT::Ph3::SSN::PiLine",
            "",
            false,
            "",
            "SP::Ph1::SSN::PiLine"};
  if (kind.contains(QStringLiteral("line"), Qt::CaseInsensitive))
    return {"AC line", "SP::Ph1::PiLine",
            "",        "EMT::Ph3::SSN::PiLine",
            "",        false,
            "",        "SP::Ph1::SSN::PiLine"};
  if (kind == QStringLiteral("rx-load"))
    return {"RX load",
            "SP::Ph1::Load",
            "DP::Ph3::SSN::ImpedanceLoad",
            "EMT::Ph3::SSN::ImpedanceLoad",
            "Loads",
            true,
            "RX load",
            "SP::Ph1::SSN::ImpedanceLoad"};
  if (kind == QStringLiteral("pq-load"))
    return {"PQ load",
            "SP::Ph1::Load",
            "DP::Ph3::SSN::ImpedanceLoad",
            "EMT::Ph3::SSN::ImpedanceLoad",
            "Loads",
            true,
            "PQ load",
            "SP::Ph1::SSN::ImpedanceLoad",
            "EMT::DC::SSN::ConstantPowerLoad",
            "DP::DC::SSN::ConstantPowerLoad"};
  if (kind.contains(QStringLiteral("load"), Qt::CaseInsensitive))
    return {"Load", "SP::Ph1::Load", "", "",
            "",     false,           "", "SP::Ph1::SSN::ImpedanceLoad"};
  if (kind == QStringLiteral("ssn-synchronous-generator-full-order"))
    return {"Synchronous generator",
            "SP::Ph1::SynchronGenerator",
            "DP::Ph3::SSN::SynchronGenerator4Order",
            "EMT::Ph3::SSN::SynchronGenerator4Order",
            "Generators",
            false,
            "4th-order generator",
            "SP::Ph1::SSN::SynchronGenerator"};
  if (kind.contains(QStringLiteral("synchronous-generator"),
                    Qt::CaseInsensitive) ||
      kind == QStringLiteral("ssn-synchronous-generator"))
    return {"Synchronous generator",
            "SP::Ph1::SynchronGenerator",
            "DP::Ph3::SSN::SynchronGenerator4Order",
            "EMT::Ph3::SSN::SynchronGenerator4Order",
            "Generators",
            kind == QStringLiteral("ssn-synchronous-generator"),
            kind == QStringLiteral("ssn-synchronous-generator")
                ? "4th-order generator"
                : "",
            "SP::Ph1::SSN::SynchronGenerator"};
  if (kind == QStringLiteral("ssn-gfm"))
    return {"GFM inverter",
            "SP::Ph1::SynchronGenerator",
            "DP::Ph3::SSN::GridFormingInverter",
            "EMT::Ph3::SSN_GFM",
            "Converters",
            true,
            "GFM inverter",
            "SP::Ph1::SSN::PQInjection"};
  if (kind == QStringLiteral("ssn-mmc"))
    return {"MMC station",       "SP::Ph1::SynchronGenerator",
            "DP::Ph3::SSN::MMC", "EMT::Ph3::SSN_MMC",
            "Converters",        false,
            "MMC station",       "SP::Ph1::SSN::PQInjection"};
  if (kind.startsWith(QStringLiteral("ssn-gfl")))
    return {"GFL inverter",
            "SP::Ph1::SynchronGenerator",
            "DP::Ph3::SSN::GridFollowingInverter",
            kind == QStringLiteral("ssn-gfl-split") ? "EMT::Ph3::SSN_GFL_Split"
                                                    : "EMT::Ph3::SSN_GFL",
            "Converters",
            kind == QStringLiteral("ssn-gfl"),
            "GFL inverter",
            "SP::Ph1::SSN::PQInjection"};
  if (kind == QStringLiteral("vsi-state-space"))
    return {"GFL state-space inverter",
            "SP::Ph1::SynchronGenerator",
            "DP::Ph3::AvVoltSourceInverterStateSpace",
            "EMT::Ph3::AvVoltSourceInverterStateSpace",
            "Converters",
            false,
            "",
            "SP::Ph1::SSN::PQInjection"};
  if (kind.contains(QStringLiteral("switch"), Qt::CaseInsensitive))
    return {"Switch",
            "SP::Ph1::PiLine",
            "DP::Ph3::SSN::Switch",
            "EMT::Ph3::SSN::Switch",
            kind == QStringLiteral("switch") ? "Switches" : "",
            kind == QStringLiteral("switch"),
            "",
            "SP::Ph1::SSN::Switch",
            "EMT::DC::SSN::Switch",
            "DP::DC::SSN::Switch"};
  if (kind.contains(QStringLiteral("resistor"), Qt::CaseInsensitive) ||
      kind == QStringLiteral("shunt"))
    return {"Resistor",
            "SP::Ph1::Shunt",
            "DP::Ph3::SSN::Resistor",
            "EMT::Ph3::SSN::Resistor",
            kind == QStringLiteral("resistor") ? "Passives" : "",
            kind == QStringLiteral("resistor"),
            "",
            "SP::Ph1::SSN::Resistor",
            "EMT::DC::SSN::Resistor",
            "DP::DC::SSN::Resistor"};
  return {"", "", "", ""};
}
} // namespace

QVariantMap componentModelMapping(const QString &kind) {
  const Mapping mapping = mappingFor(kind);
  const QString pf = QString::fromLatin1(mapping.pf);
  const QString dp = QString::fromLatin1(mapping.dpSsn);
  const QString emt = QString::fromLatin1(mapping.emtSsn);
  const QString sp = QString::fromLatin1(mapping.spSsn);
  const QString dc = QString::fromLatin1(mapping.dcSsn);
  const QString dpDc = QString::fromLatin1(mapping.dpDcSsn);
  QStringList domains;
  if (!pf.isEmpty())
    domains << QStringLiteral("PF");
  if (!dp.isEmpty())
    domains << QStringLiteral("DP");
  if (!emt.isEmpty())
    domains << QStringLiteral("EMT");
  if (!sp.isEmpty())
    domains << QStringLiteral("SP");
  if (!dc.isEmpty())
    domains << QStringLiteral("EMT-DC");
  if (!dpDc.isEmpty())
    domains << QStringLiteral("DP-DC");
  return {{QStringLiteral("physicalType"),
           QString::fromLatin1(mapping.physicalType)},
          {QStringLiteral("pfModel"), pf},
          {QStringLiteral("dpSsnModel"), dp},
          {QStringLiteral("emtSsnModel"), emt},
          {QStringLiteral("spSsnModel"), sp},
          {QStringLiteral("dcSsnModel"), dc},
          {QStringLiteral("dpDcSsnModel"), dpDc},
          {QStringLiteral("paletteGroup"),
           QString::fromLatin1(mapping.paletteGroup)},
          {QStringLiteral("primaryPalette"), mapping.primaryPalette},
          {QStringLiteral("parameterLabel"),
           QString::fromUtf8(mapping.parameterLabel)},
          {QStringLiteral("mappedDomains"), domains}};
}

QString componentModelForDomain(const QString &kind, const QString &domain) {
  const Mapping mapping = mappingFor(kind);
  if (domain == QStringLiteral("PF"))
    return QString::fromLatin1(mapping.pf);
  if (domain == QStringLiteral("DP"))
    return QString::fromLatin1(mapping.dpSsn);
  if (domain == QStringLiteral("EMT"))
    return QString::fromLatin1(mapping.emtSsn);
  if (domain == QStringLiteral("SP"))
    return QString::fromLatin1(mapping.spSsn);
  if (domain == QStringLiteral("EMT-DC"))
    return QString::fromLatin1(mapping.dcSsn);
  if (domain == QStringLiteral("DP-DC"))
    return QString::fromLatin1(mapping.dpDcSsn);
  return {};
}

bool componentModelSupportsThreePhaseSsn(const QString &kind,
                                         const QString &domain) {
  if (domain != QStringLiteral("DP") && domain != QStringLiteral("EMT"))
    return false;

  const Mapping mapping = mappingFor(kind);
  const QString model = QString::fromLatin1(
      domain == QStringLiteral("DP") ? mapping.dpSsn : mapping.emtSsn);
  if (model.isEmpty())
    return false;

  if ((domain == QStringLiteral("DP") &&
       model.startsWith(QStringLiteral("DP::Ph3::SSN::"))) ||
      (domain == QStringLiteral("EMT") &&
       model.startsWith(QStringLiteral("EMT::Ph3::SSN"))))
    return true;

  // These audited three-phase models are state-space SSN counterparts whose
  // class names do not include "SSN".
  if (kind == QStringLiteral("vsi-state-space")) {
    const QString expected =
        domain == QStringLiteral("DP")
            ? QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")
            : QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace");
    return model == expected;
  }
  if (kind == QStringLiteral("piecewise-linear-inductor")) {
    const QString expected =
        domain == QStringLiteral("DP")
            ? QStringLiteral("DP::Ph3::SSN::PiecewiseLinearInductor")
            : QStringLiteral("EMT::Ph3::PiecewiseLinearInductor");
    return model == expected;
  }
  return false;
}
