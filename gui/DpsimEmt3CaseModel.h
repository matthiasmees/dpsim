// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <map>
#include <vector>

namespace DpsimEmt3CaseModel {

struct Bus {
  QString id;
  QString variable;
};

struct Component {
  QString id;
  QString kind;
  QStringList connections;
  QVariantMap parameters;
};

// Source-independent network data shared by Canvas validators and emitters.
// It is assembled during case preparation and treated as read-only by the
// generation modules.
struct Network {
  std::vector<Bus> buses;
  std::map<QString, QString> busVariables;
  std::map<QString, double> busNominalVoltages;
  std::vector<Component> sources;
  std::vector<Component> pvGenerators;
  std::vector<Component> pqInverters;
  std::vector<Component> lines;
  std::vector<Component> loads;
  std::vector<Component> shunts;
  std::vector<Component> piecewiseInductors;
  std::vector<Component> ssnPassives;
};

struct PreparedCase {
  Network network;
  QStringList errors;
  QStringList warnings;
  QString slackGeneratorId;
  double frequencyHz = 50.0;
  double timeStepSeconds = 50e-6;
  double durationSeconds = 0.1;
  double nominalVoltageV = 400.0;
  double sourceVoltageV = 400.0;
};

} // namespace DpsimEmt3CaseModel
