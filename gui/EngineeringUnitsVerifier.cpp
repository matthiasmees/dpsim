#include "EngineeringUnitsVerifier.h"

#include "ComponentParameterEditor.h"
#include "Emt3ComponentCatalog.h"
#include "GuiController.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QMetaObject>
#include <QMetaType>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <cmath>
#include <cstdlib>
#include <stdexcept>

int verifyEngineeringUnits(QObject *root, GuiController &controller) {
  const auto format = [root](const QString &key, double value,
                             const QString &label) {
    QVariant result;
    const bool invoked = QMetaObject::invokeMethod(
        root, "engineeringParameterView", Q_RETURN_ARG(QVariant, result),
        Q_ARG(QVariant, QVariant(key)), Q_ARG(QVariant, QVariant(value)),
        Q_ARG(QVariant, QVariant(label)));
    if (!invoked)
      throw std::runtime_error(
          "Could not invoke QML engineering unit formatter.");
    return result.toMap();
  };
  const QVariantMap power = format(QStringLiteral("activePowerW"), 3e6,
                                   QStringLiteral("Active power · W"));
  const QVariantMap inductance = format(QStringLiteral("inductanceH"), 5e-4,
                                        QStringLiteral("Inductance · H"));
  const QVariantMap voltage = format(QStringLiteral("voltageV"), 132000.0,
                                     QStringLiteral("Voltage setpoint · V"));
  const QVariantMap resistance = format(QStringLiteral("resistanceOhm"), 0.004,
                                        QStringLiteral("Resistance · Ω"));
  const QVariantMap capacitance = format(QStringLiteral("capacitanceF"), 2.2e-6,
                                         QStringLiteral("Capacitance · F"));
  const double updatedSiValue =
      600.0 / inductance.value(QStringLiteral("factor")).toDouble();
  const auto plotScale = [root](const QVariantList &values, const QString &unit,
                                const QVariantList &overlays) {
    QVariant result;
    const bool invoked = QMetaObject::invokeMethod(
        root, "engineeringPlotScale", Q_RETURN_ARG(QVariant, result),
        Q_ARG(QVariant, QVariant(values)), Q_ARG(QVariant, QVariant(unit)),
        Q_ARG(QVariant, QVariant(overlays)));
    if (!invoked)
      throw std::runtime_error("Could not invoke QML plot unit formatter.");
    return result.toMap();
  };
  const QVariantMap scaledVoltage =
      plotScale({330000.0, 400000.0}, QStringLiteral("V"), {});
  const QVariantMap scaledPower = plotScale({100.0}, QStringLiteral("MW"), {});
  const QVariantMap perUnit = plotScale({0.98, 1.02}, QStringLiteral("pu"), {});
  const QVariantMap overlayScale = plotScale(
      {1.0}, QStringLiteral("A"),
      {QVariantMap{{QStringLiteral("values"), QVariantList{2500.0}}}});
  int catalogParameterCount = 0;
  QStringList hiddenCatalogParameters;
  for (const QVariant &entry : emt3ComponentCatalog()) {
    const QVariantMap descriptor = entry.toMap();
    const QString kind = descriptor.value(QStringLiteral("kind")).toString();
    const QVariantMap parameters =
        emt3ComponentDefaultParameters(kind, 110000.0);
    const QString componentId = QStringLiteral("catalog_") + kind;
    const QVariantMap component{{QStringLiteral("id"), componentId},
                                {QStringLiteral("kind"), kind},
                                {QStringLiteral("parameters"), parameters}};
    const QVariantMap configuration{
        {QStringLiteral("emt3Components"), QVariantList{component}}};
    for (auto parameter = parameters.cbegin(); parameter != parameters.cend();
         ++parameter) {
      const QVariant value = parameter.value();
      if (!value.isValid() || value.metaType().id() == QMetaType::Bool ||
          !value.canConvert<double>())
        continue;
      ++catalogParameterCount;
      if (!ComponentParameterEditor::isDisplayable(
              configuration, componentId, parameter.key(), kind,
              QStringLiteral("emt3Components")))
        hiddenCatalogParameters.push_back(kind + QLatin1Char('.') +
                                          parameter.key());
    }
  }
  const bool catalogParametersVisible =
      catalogParameterCount > 0 && hiddenCatalogParameters.isEmpty();
  QObject *propertiesEditorState =
      root ? root->property("propertiesEditorState").value<QObject *>()
           : nullptr;
  QObject *selectionState =
      root ? root->property("canvasSelectionState").value<QObject *>()
           : nullptr;
  const QString originalTemplate = controller.templateId();
  QObject *editableComponentEditor =
      root->findChild<QObject *>(QStringLiteral("editableComponentProperties"));
  const auto benchmarkParameterRow =
      [propertiesEditorState, selectionState](const QVariantMap &component,
                                              const QString &kind,
                                              const QString &key) {
        if (!propertiesEditorState || !selectionState)
          return QVariantMap{};
        selectionState->setProperty("selectedComponentId",
                                    component.value(QStringLiteral("id")));
        selectionState->setProperty("selectedComponentKind", kind);
        QVariant rowsValue;
        if (!QMetaObject::invokeMethod(propertiesEditorState,
                                       "selectedParameterRows",
                                       Q_RETURN_ARG(QVariant, rowsValue)))
          return QVariantMap{};
        for (const QVariant &rowValue : rowsValue.toList()) {
          const QVariantMap row = rowValue.toMap();
          if (row.value(QStringLiteral("key")).toString() == key)
            return row;
        }
        return QVariantMap{};
      };
  const auto benchmarkParameterEditable =
      [&benchmarkParameterRow](const QVariantMap &component,
                               const QString &kind, const QString &key) {
        return benchmarkParameterRow(component, kind, key)
            .value(QStringLiteral("editable"))
            .toBool();
      };
  bool benchmarkLoadFieldsEditable = true;
  bool benchmarkLineFieldsEditable = true;
  bool benchmarkSiDisplayScaled = false;
  bool duplicateBenchmarkEditorHidden = editableComponentEditor != nullptr;
  QString benchmarkScaleDetails;
  for (const QString &templateId :
       {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
        QStringLiteral("ieee118")}) {
    controller.setTemplateId(templateId);
    const QVariantMap configuration = controller.configuration();
    const auto firstComponent = [&configuration](const QString &kind) {
      QStringList keys{QStringLiteral("baseComponents")};
      if (kind == QStringLiteral("load"))
        keys << QStringLiteral("loads") << QStringLiteral("extraLoads");
      else if (kind == QStringLiteral("line"))
        keys << QStringLiteral("lines") << QStringLiteral("extraLines");
      else if (kind == QStringLiteral("transformer"))
        keys << QStringLiteral("extraTransformers");
      for (const QString &listKey : keys)
        for (const QVariant &entry : configuration.value(listKey).toList()) {
          QVariantMap component = entry.toMap();
          if (listKey == QStringLiteral("baseComponents")) {
            if (component.value(QStringLiteral("kind")).toString() == kind)
              return component;
          } else {
            component.insert(QStringLiteral("kind"), kind);
            return component;
          }
        }
      return QVariantMap{};
    };
    const QVariantMap load = firstComponent(QStringLiteral("load"));
    const QVariantMap line = firstComponent(QStringLiteral("line"));
    QString loadKey, lineKey;
    for (const QString &key :
         {QStringLiteral("activePowerMw"), QStringLiteral("activePowerKw"),
          QStringLiteral("reactivePowerMvar"),
          QStringLiteral("reactivePowerKvar")})
      if (load.contains(key)) {
        loadKey = key;
        break;
      }
    for (const QString &key :
         {QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH")})
      if (line.contains(key)) {
        lineKey = key;
        break;
      }
    benchmarkLoadFieldsEditable =
        benchmarkLoadFieldsEditable && !load.isEmpty() && !loadKey.isEmpty() &&
        benchmarkParameterEditable(load, QStringLiteral("load"), loadKey);
    benchmarkLineFieldsEditable =
        benchmarkLineFieldsEditable && !line.isEmpty() && !lineKey.isEmpty() &&
        benchmarkParameterEditable(line, QStringLiteral("line"), lineKey);
    QCoreApplication::processEvents();
    duplicateBenchmarkEditorHidden =
        duplicateBenchmarkEditorHidden &&
        !editableComponentEditor->property("visible").toBool();
    if (templateId == QStringLiteral("ieee9-pf")) {
      const QVariantMap transformer =
          firstComponent(QStringLiteral("transformer"));
      const QVariantMap row =
          benchmarkParameterRow(transformer, QStringLiteral("transformer"),
                                QStringLiteral("nominalVoltagePrimaryV"));
      const double factor =
          row.value(QStringLiteral("displayFactor")).toDouble();
      const double displayed =
          row.value(QStringLiteral("displayValue")).toString().toDouble();
      benchmarkSiDisplayScaled =
          row.value(QStringLiteral("label"))
              .toString()
              .contains(QStringLiteral("kV")) &&
          std::abs(factor - 1e-3) < 1e-15 &&
          std::abs(displayed / factor -
                   transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                       .toDouble()) < 1e-6 &&
          row.value(QStringLiteral("editable")).toBool();
      if (!benchmarkSiDisplayScaled)
        benchmarkScaleDetails =
            QString::fromUtf8(QJsonDocument::fromVariant(row).toJson(
                QJsonDocument::Compact)) +
            QStringLiteral(" ") +
            QString::fromUtf8(QJsonDocument::fromVariant(transformer)
                                  .toJson(QJsonDocument::Compact));
    }
  }
  controller.setTemplateId(originalTemplate);
  const bool passed =
      power.value(QStringLiteral("value")).toString() == QStringLiteral("3") &&
      power.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Active power · MW") &&
      std::abs(power.value(QStringLiteral("factor")).toDouble() - 1e-6) <
          1e-15 &&
      inductance.value(QStringLiteral("value")).toString() ==
          QStringLiteral("500") &&
      inductance.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Inductance · µH") &&
      std::abs(updatedSiValue - 6e-4) < 1e-15 &&
      voltage.value(QStringLiteral("value")).toString() ==
          QStringLiteral("132") &&
      voltage.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Voltage setpoint · kV") &&
      resistance.value(QStringLiteral("value")).toString() ==
          QStringLiteral("4") &&
      resistance.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Resistance · mΩ") &&
      capacitance.value(QStringLiteral("value")).toString() ==
          QStringLiteral("2.2") &&
      capacitance.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Capacitance · µF") &&
      scaledVoltage.value(QStringLiteral("unit")).toString() ==
          QStringLiteral("kV") &&
      std::abs(scaledVoltage.value(QStringLiteral("factor")).toDouble() -
               1e-3) < 1e-15 &&
      scaledPower.value(QStringLiteral("unit")).toString() ==
          QStringLiteral("MW") &&
      std::abs(scaledPower.value(QStringLiteral("factor")).toDouble() - 1.0) <
          1e-15 &&
      perUnit.value(QStringLiteral("unit")).toString() ==
          QStringLiteral("pu") &&
      std::abs(perUnit.value(QStringLiteral("factor")).toDouble() - 1.0) <
          1e-15 &&
      overlayScale.value(QStringLiteral("unit")).toString() ==
          QStringLiteral("kA") &&
      std::abs(overlayScale.value(QStringLiteral("factor")).toDouble() - 1e-3) <
          1e-15 &&
      catalogParametersVisible && benchmarkLoadFieldsEditable &&
      benchmarkLineFieldsEditable && benchmarkSiDisplayScaled &&
      duplicateBenchmarkEditorHidden;
  QTextStream(stdout)
      << "Engineering unit display and SI writeback: "
      << (passed ? "passed" : "failed") << "; benchmark load/line fields "
      << (benchmarkLoadFieldsEditable && benchmarkLineFieldsEditable
              ? "editable"
              : "not editable")
      << "; benchmark SI fields "
      << (benchmarkSiDisplayScaled
              ? QStringLiteral("scaled for display")
              : QStringLiteral("not scaled: ") + benchmarkScaleDetails)
      << "; generic editor hidden for built-in cases "
      << (duplicateBenchmarkEditorHidden ? "yes" : "no")
      << "; EMT catalog numeric parameters visible "
      << (catalogParametersVisible
              ? QString::number(catalogParameterCount) + QStringLiteral("/all")
              : QStringLiteral("failed: ") +
                    hiddenCatalogParameters.join(QStringLiteral(", ")))
      << (passed
              ? QString()
              : QStringLiteral(" (power: %1; inductance: %2; SI writeback: %3)")
                    .arg(QString::fromUtf8(QJsonDocument::fromVariant(power)
                                               .toJson(QJsonDocument::Compact)))
                    .arg(
                        QString::fromUtf8(QJsonDocument::fromVariant(inductance)
                                              .toJson(QJsonDocument::Compact)))
                    .arg(updatedSiValue, 0, 'g', 12))
      << "\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
