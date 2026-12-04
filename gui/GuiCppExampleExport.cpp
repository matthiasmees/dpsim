// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleExport.h"

#include "DpsimCppExampleIntegration.h"
#include "DpsimCppNetworkAdapter.h"
#include "DpsimEmt3CaseGenerator.h"
#include "GuiPaths.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace {

GuiCppExampleExport::Result errorResult(const QString &title,
                                        const QString &message,
                                        const QString &guidance) {
  GuiCppExampleExport::Result result;
  result.errorTitle = title;
  result.errorMessage = message;
  result.errorGuidance = guidance;
  return result;
}

QString cppOutputPath(QString path) {
  if (QFileInfo(path).suffix().compare(QStringLiteral("cpp"),
                                       Qt::CaseInsensitive) != 0)
    path += QStringLiteral(".cpp");
  return path;
}

} // namespace

GuiCppExampleExport::Result GuiCppExampleExport::write(
    const QString &templateId, const QVariantMap &configuration,
    const QVariantList &templates, const QString &sourceRootPath,
    const QString &requestedPath, bool integrateToDpsim) {
  QByteArray source;
  QString outputPath = requestedPath;
  QString successMessage;
  if (templateId == QStringLiteral("cpp-readonly")) {
    source = configuration.value(QStringLiteral("cppSourceText"))
                 .toString()
                 .toUtf8();
    outputPath = cppOutputPath(outputPath);
    successMessage = QStringLiteral("Exported read-only DPsim source to %1.");
  } else if (templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap entry;
    for (const QVariant &candidate : templates) {
      const QVariantMap map = candidate.toMap();
      if (map.value(QStringLiteral("id")).toString() == templateId) {
        entry = map;
        break;
      }
    }
    const QString relativeSource =
        entry.value(QStringLiteral("source")).toString();
    const QString sourcePath = GuiPaths::cppExampleSourceFile(relativeSource);
    QFile input(sourcePath);
    if (entry.isEmpty() || sourcePath.isEmpty() ||
        !input.open(QIODevice::ReadOnly))
      return errorResult(
          QStringLiteral("Could not export built-in C++ example"),
          QStringLiteral("The original example source is not available in "
                         "this installation."),
          QStringLiteral("Use a development build that includes the C++ "
                         "example sources."));
    source = input.readAll();
    outputPath = cppOutputPath(outputPath);
    successMessage = QStringLiteral("Exported built-in example %1 to %2.")
                         .arg(entry.value(QStringLiteral("name")).toString(),
                              QFileInfo(outputPath).fileName());
  } else {
    QVariantMap exportConfiguration = configuration;
    if (templateId == QStringLiteral("cim-import") ||
        templateId == QStringLiteral("ieee39") ||
        templateId == QStringLiteral("ieee118") ||
        templateId == QStringLiteral("ieee9-pf")) {
      exportConfiguration =
          DpsimCppNetworkAdapter::canvasConfigurationForNetwork(configuration);
      if (exportConfiguration.isEmpty())
        return errorResult(
            QStringLiteral("Could not export this network as C++"),
            QStringLiteral("The loaded network does not contain a connected "
                           "bus model with a reference source."),
            QStringLiteral("Load a complete CIM grid with a reference "
                           "machine or choose a supported built-in grid."));
    } else if (templateId != QStringLiteral("emt3-canvas")) {
      return errorResult(
          QStringLiteral("Could not export this model as C++"),
          QStringLiteral("C++ export supports editable three-phase canvas "
                         "models, loaded CIM networks, and registered C++ "
                         "examples."),
          QStringLiteral("Load a supported grid or create an editable "
                         "three-phase canvas model, then use File → Export "
                         "to C++."));
    }

    const QVariantMap generated =
        DpsimEmt3CaseGenerator::generate(exportConfiguration);
    const QStringList errors =
        generated.value(QStringLiteral("errors")).toStringList();
    if (!generated.value(QStringLiteral("runnable")).toBool() ||
        !errors.isEmpty())
      return errorResult(
          QStringLiteral("Could not generate DPsim C++ source"),
          errors.isEmpty()
              ? QStringLiteral("The current model is not supported by the "
                               "C++ generator.")
              : errors.join(QLatin1Char('\n')),
          QStringLiteral("Resolve the model validation issues and try the "
                         "export again."));

    source = generated.value(QStringLiteral("source")).toString().toUtf8();
    outputPath = cppOutputPath(outputPath);
    const QString networkType = templateId == QStringLiteral("emt3-canvas")
                                    ? QStringLiteral("editable canvas")
                                    : QStringLiteral("loaded grid");
    successMessage = QStringLiteral("Exported the %1 network as DPsim C++ "
                                    "to %2.")
                         .arg(networkType, QFileInfo(outputPath).fileName());
  }

  QSaveFile output(outputPath);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text) ||
      output.write(source) != source.size() || !output.commit())
    return errorResult(
        QStringLiteral("Could not save DPsim C++ source"), output.errorString(),
        QStringLiteral("Choose another writable location and try again."));

  Result result;
  result.success = true;
  result.outputPath = outputPath;
  result.logMessage = successMessage;
  if (integrateToDpsim) {
    QString integrationError;
    if (!DpsimCppExampleIntegration::integrateCppExportIntoDpsim(
            sourceRootPath, outputPath, source, &result.registration,
            &integrationError))
      return errorResult(
          QStringLiteral("Could not integrate DPsim C++ example"),
          integrationError,
          QStringLiteral("Select the DPsim source checkout with a configured "
                         "examples build, then choose a unique .cpp "
                         "filename."));
  }
  return result;
}
