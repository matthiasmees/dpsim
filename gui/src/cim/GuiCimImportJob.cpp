// SPDX-License-Identifier: MPL-2.0

#include "GuiCimImportJob.h"

#include "DpsimCimNetworkAdapter.h"
#include "DpsimCimRdfReader.h"
#include "GuiCimArchiveImport.h"

#include <QUrl>

#include <exception>

GuiCimImportJob::Result GuiCimImportJob::run(const QVariantList &fileUrls) {
  Result result;
  if (fileUrls.isEmpty()) {
    result.cancelled = true;
    return result;
  }

  const GuiCimArchiveImport::Result expanded =
      GuiCimArchiveImport::expand(fileUrls);
  if (!expanded.errorTitle.isEmpty()) {
    result.errorTitle = expanded.errorTitle;
    result.errorMessage = expanded.errorMessage;
    result.errorGuidance = expanded.errorGuidance;
    return result;
  }
  result.selectEmtAfterImport = expanded.containsArchive;
  if (result.selectEmtAfterImport && expanded.files.isEmpty()) {
    result.cancelled = true;
    return result;
  }

  QStringList paths;
  for (const QVariant &fileValue : expanded.files) {
    const QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (path.isEmpty()) {
      result.errorTitle = QStringLiteral("Invalid CIM file selection");
      result.errorMessage =
          QStringLiteral("The selected item is not a local file.");
      result.errorGuidance =
          QStringLiteral("Choose one or more local CIM RDF/XML profile files.");
      return result;
    }
    paths.push_back(path);
  }

  try {
    const DpsimCimRdfReader::Result parsed =
        DpsimCimRdfReader::readFiles(paths);
    if (!parsed.errorTitle.isEmpty()) {
      result.errorTitle = parsed.errorTitle;
      result.errorMessage = parsed.errorMessage;
      result.errorGuidance = parsed.errorGuidance;
      return result;
    }
    const DpsimCimNetworkAdapter::Result converted =
        DpsimCimNetworkAdapter::convert(parsed.objects, parsed.observedSchemas,
                                        paths.size());
    if (!converted.errorTitle.isEmpty()) {
      result.errorTitle = converted.errorTitle;
      result.errorMessage = converted.errorMessage;
      result.errorGuidance = converted.errorGuidance;
      return result;
    }
    result.configuration = converted.configuration;
    result.messages = converted.messages;
  } catch (const std::exception &error) {
    result.errorTitle = QStringLiteral("Could not import CIM network");
    result.errorMessage = QString::fromUtf8(error.what());
    result.errorGuidance = QStringLiteral(
        "Check the selected profiles and try importing them again.");
  }
  return result;
}
