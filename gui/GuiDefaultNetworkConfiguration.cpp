// SPDX-License-Identifier: MPL-2.0

#include "GuiDefaultNetworkConfiguration.h"

#include "DpsimPowerFlow.h"

namespace GuiDefaultNetworkConfiguration {

QVariantMap editableTwoBusNetwork() {
  return {{QStringLiteral("sourceVoltageKv"), 20.0},
          {QStringLiteral("loadActiveKw"), 100.0},
          {QStringLiteral("loadReactiveKvar"), 50.0},
          {QStringLiteral("lineResistance"), 0.05},
          {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
          {QStringLiteral("plotBus"), QStringLiteral("BUS5")},
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                           {QStringLiteral("name"), QStringLiteral("Bus 1")},
                           {QStringLiteral("x"), 0.18},
                           {QStringLiteral("y"), 0.5}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                           {QStringLiteral("name"), QStringLiteral("Bus 2")},
                           {QStringLiteral("x"), 0.82},
                           {QStringLiteral("y"), 0.5}}}},
          {QStringLiteral("lines"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                           {QStringLiteral("from"), QStringLiteral("bus1")},
                           {QStringLiteral("to"), QStringLiteral("bus2")}}}},
          {QStringLiteral("loads"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                           {QStringLiteral("bus"), QStringLiteral("bus2")}}}},
          {QStringLiteral("extraLoads"), QVariantList{}},
          {QStringLiteral("extraLines"), QVariantList{}},
          {QStringLiteral("extraTransformers"), QVariantList{}},
          {QStringLiteral("diagramRoutes"), QVariantMap{}},
          {QStringLiteral("extraBuses"), QVariantList{}}};
}

QVariantMap ieee9Network() {
  static const QVariantMap configuration = [] {
    QVariantMap result = editableTwoBusNetwork();
    result.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
    result.insert(
        QStringLiteral("layoutBuses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS1")},
                        {QStringLiteral("name"), QStringLiteral("Bus 1")},
                        {QStringLiteral("x"), 0.12},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS2")},
                        {QStringLiteral("name"), QStringLiteral("Bus 2")},
                        {QStringLiteral("x"), 0.35},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS3")},
                        {QStringLiteral("name"), QStringLiteral("Bus 3")},
                        {QStringLiteral("x"), 0.62},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS4")},
                        {QStringLiteral("name"), QStringLiteral("Bus 4")},
                        {QStringLiteral("x"), 0.23},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS5")},
                        {QStringLiteral("name"), QStringLiteral("Bus 5")},
                        {QStringLiteral("x"), 0.49},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS6")},
                        {QStringLiteral("name"), QStringLiteral("Bus 6")},
                        {QStringLiteral("x"), 0.76},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS7")},
                        {QStringLiteral("name"), QStringLiteral("Bus 7")},
                        {QStringLiteral("x"), 0.12},
                        {QStringLiteral("y"), 0.76}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS8")},
                        {QStringLiteral("name"), QStringLiteral("Bus 8")},
                        {QStringLiteral("x"), 0.49},
                        {QStringLiteral("y"), 0.76}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS9")},
                        {QStringLiteral("name"), QStringLiteral("Bus 9")},
                        {QStringLiteral("x"), 0.82},
                        {QStringLiteral("y"), 0.76}}});
    result.insert(QStringLiteral("baseComponents"),
                  DpsimPowerFlow{}.ieee9BaseComponents());
    return result;
  }();
  return configuration;
}

} // namespace GuiDefaultNetworkConfiguration
