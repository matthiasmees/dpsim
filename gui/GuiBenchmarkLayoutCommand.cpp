// SPDX-License-Identifier: MPL-2.0

#include "GuiBenchmarkLayoutCommand.h"

#include "DpsimTopologyLayout.h"
#include "GuiController.h"

#include <QFile>
#include <QJsonDocument>
#include <QTextStream>

#include <cstdlib>

std::optional<int>
dispatchBenchmarkLayoutCommand(GuiController &controller,
                               const QStringList &arguments) {
  const int index =
      arguments.indexOf(QStringLiteral("--export-benchmark-layout"));
  if (index < 0 || arguments.size() <= index + 2)
    return std::nullopt;

  const QString templateId = arguments.at(index + 1);
  const QString outputPath = arguments.at(index + 2);
  controller.setTemplateId(templateId);
  const QVariantMap configuration = controller.configuration();
  const QVariantMap rendered = DpsimTopologyLayout{}.renderLayout(
      templateId, configuration, QStringLiteral("Quadratic"), 1600.0, 900.0);
  const QVariantMap renderedPositions =
      rendered.value(QStringLiteral("positions")).toMap();
  QVariantMap busPositions, componentPositions;
  for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
       ++it) {
    if (it.key().startsWith(QStringLiteral("bus:")))
      busPositions.insert(it.key().mid(4), it.value());
    else if (it.key().startsWith(QStringLiteral("component:")))
      componentPositions.insert(it.key().mid(10), it.value());
  }
  const QVariantMap metadata{
      {QStringLiteral("schemaVersion"), 1},
      {QStringLiteral("benchmark"), templateId},
      {QStringLiteral("positions"), busPositions},
      {QStringLiteral("components"), componentPositions},
      {QStringLiteral("routes"), rendered.value(QStringLiteral("routes"))},
      {QStringLiteral("edgeCount"),
       configuration.value(QStringLiteral("lines")).toList().size() +
           configuration.value(QStringLiteral("transformers"))
               .toList()
               .size()}};
  QFile output(outputPath);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    QTextStream(stderr) << "Could not write layout metadata: "
                        << output.errorString() << '\n';
    return EXIT_FAILURE;
  }
  output.write(
      QJsonDocument::fromVariant(metadata).toJson(QJsonDocument::Indented));
  if (output.error() != QFileDevice::NoError) {
    QTextStream(stderr) << "Writing layout metadata failed: "
                        << output.errorString() << '\n';
    return EXIT_FAILURE;
  }
  QTextStream(stdout) << "Exported " << templateId << " layout metadata to "
                      << outputPath << '\n';
  return EXIT_SUCCESS;
}
