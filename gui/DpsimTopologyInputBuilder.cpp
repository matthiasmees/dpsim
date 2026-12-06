// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyInputBuilder.h"

#include <QSet>
#include <QVariantList>

#include <algorithm>
#include <cmath>

using DpsimTopologyLayoutModel::LayoutDevice;
using DpsimTopologyLayoutModel::LayoutTopologyInput;

namespace {
LayoutTopologyInput extractLayoutTopology(const QVariantMap &configuration) {
  LayoutTopologyInput topology;
  QVariantList busValues =
      configuration.value(QStringLiteral("buses")).toList();
  if (busValues.isEmpty())
    busValues = configuration.value(QStringLiteral("layoutBuses")).toList();
  for (const QVariant &value : busValues) {
    const QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || topology.busRecords.contains(id))
      continue;
    topology.busIds.push_back(id);
    topology.busRecords.insert(id, bus);
  }

  QSet<QString> componentIds;
  auto addDevices = [&](const QVariantList &items, const QString &defaultKind) {
    for (const QVariant &value : items) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (id.isEmpty() || componentIds.contains(id))
        continue;
      const QString kind =
          item.value(QStringLiteral("kind"), defaultKind).toString();
      QString label = item.value(QStringLiteral("name"),
                                 item.value(QStringLiteral("title")))
                          .toString();
      if (label.isEmpty()) {
        if (kind == QStringLiteral("line"))
          label = QStringLiteral("PiLine");
        else if (kind == QStringLiteral("transformer"))
          label = QStringLiteral("Transformer");
        else if (kind == QStringLiteral("source") ||
                 kind == QStringLiteral("generator"))
          label = QStringLiteral("Generator");
        else if (kind == QStringLiteral("load"))
          label = QStringLiteral("PQ Load");
        else
          label = id.left(16);
      }
      LayoutDevice device{id,
                          kind,
                          label,
                          item.value(QStringLiteral("from")).toString(),
                          item.value(QStringLiteral("to")).toString(),
                          item.value(QStringLiteral("bus")).toString()};
      bool initialXValid = false;
      bool initialYValid = false;
      const double initialX =
          item.value(QStringLiteral("x")).toDouble(&initialXValid);
      const double initialY =
          item.value(QStringLiteral("y")).toDouble(&initialYValid);
      if (initialXValid && initialYValid && std::isfinite(initialX) &&
          std::isfinite(initialY) && initialX >= 0.0 && initialX <= 1.0 &&
          initialY >= 0.0 && initialY <= 1.0) {
        device.initialPosition = QPointF(initialX, initialY);
        device.hasInitialPosition = true;
      }
      const QVariantList connections =
          item.value(QStringLiteral("connections")).toList();
      if (device.from.isEmpty() && connections.size() > 1)
        device.from = connections[0].toString();
      if (device.to.isEmpty() && connections.size() > 1)
        device.to = connections[1].toString();
      if (device.bus.isEmpty() && connections.size() == 1)
        device.bus = connections.front().toString();
      const bool validOneTerminal =
          (device.from.isEmpty() || device.to.isEmpty()) &&
          !device.bus.isEmpty() && topology.busRecords.contains(device.bus);
      const bool validBranch = !device.from.isEmpty() && !device.to.isEmpty() &&
                               topology.busRecords.contains(device.from) &&
                               topology.busRecords.contains(device.to);
      if (!validOneTerminal && !validBranch)
        continue;
      topology.devices.push_back(device);
      componentIds.insert(id);
    }
  };
  if (!configuration.value(QStringLiteral("baseComponents")).toList().isEmpty())
    addDevices(configuration.value(QStringLiteral("baseComponents")).toList(),
               QStringLiteral("component"));
  addDevices(configuration.value(QStringLiteral("lines")).toList(),
             QStringLiteral("line"));
  addDevices(configuration.value(QStringLiteral("extraLines")).toList(),
             QStringLiteral("line"));
  addDevices(configuration.value(QStringLiteral("transformers")).toList(),
             QStringLiteral("transformer"));
  addDevices(configuration.value(QStringLiteral("extraTransformers")).toList(),
             QStringLiteral("transformer"));
  addDevices(configuration.value(QStringLiteral("loads")).toList(),
             QStringLiteral("load"));
  addDevices(configuration.value(QStringLiteral("extraLoads")).toList(),
             QStringLiteral("load"));
  addDevices(configuration.value(QStringLiteral("generators")).toList(),
             QStringLiteral("source"));
  addDevices(configuration.value(QStringLiteral("emt3Components")).toList(),
             QStringLiteral("component"));
  const QString sourceBus =
      configuration.value(QStringLiteral("sourceBus")).toString();
  if (!sourceBus.isEmpty() && topology.busRecords.contains(sourceBus) &&
      !std::any_of(topology.devices.cbegin(), topology.devices.cend(),
                   [&](const LayoutDevice &device) {
                     return device.kind == QStringLiteral("source") &&
                            device.bus == sourceBus;
                   }))
    topology.devices.push_back({QStringLiteral("source"),
                                QStringLiteral("source"),
                                QStringLiteral("Slack source"),
                                {},
                                {},
                                sourceBus});
  return topology;
}

} // namespace

LayoutTopologyInput
DpsimTopologyInputBuilder::build(const QVariantMap &configuration) {
  return extractLayoutTopology(configuration);
}
