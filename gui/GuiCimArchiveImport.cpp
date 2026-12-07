// SPDX-License-Identifier: MPL-2.0

#include "GuiCimArchiveImport.h"

#include "DpsimCimRdfReader.h"
#include "GuiPaths.h"
#include "GuiZipArchive.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMap>
#include <QMetaType>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QUrl>

#include <algorithm>
#include <exception>
#include <limits>
#include <memory>
#include <utility>

namespace {

using ProfileArchiveIndex = QMap<QString, QStringList>;

QVariantList referenceValues(const QVariant &value) {
  if (value.metaType().id() == QMetaType::QVariantList)
    return value.toList();
  return value.isValid() && !value.toString().trimmed().isEmpty()
             ? QVariantList{value}
             : QVariantList{};
}

ProfileArchiveIndex buildProfileArchiveIndex() {
  ProfileArchiveIndex index;
  const QString suiteRoot = GuiPaths::dataFile(
      QStringLiteral("cim-test-suites/ENTSOE_TestConfigurations_packageCASv2.0"));
  if (!QDir(suiteRoot).exists())
    return index;
  QDirIterator iterator(suiteRoot, {QStringLiteral("*.zip")}, QDir::Files,
                        QDirIterator::Subdirectories);
  while (iterator.hasNext()) {
    const QString archivePath = iterator.next();
    auto extracted = std::make_unique<QTemporaryDir>();
    if (!extracted->isValid())
      continue;
    try {
      const QStringList profiles =
          GuiZipArchive::extractCimProfiles(archivePath, extracted->path());
      const auto parsed = DpsimCimRdfReader::readFiles(profiles);
      if (!parsed.errorTitle.isEmpty())
        continue;
      for (auto object = parsed.objects.cbegin();
           object != parsed.objects.cend(); ++object) {
        if (object->type.compare(QStringLiteral("FullModel"),
                                 Qt::CaseInsensitive) == 0)
          index[object.key()].push_back(archivePath);
      }
    } catch (const std::exception &) {
      // A broken or non-CGMES ZIP must not prevent importing another archive.
    }
  }
  return index;
}

const ProfileArchiveIndex &profileArchiveIndex() {
  static const ProfileArchiveIndex index = buildProfileArchiveIndex();
  return index;
}

void collectMetadata(const QVariantList &files, QSet<QString> *modelIds,
                     QSet<QString> *dependencies) {
  QStringList paths;
  for (const QVariant &value : files) {
    const QUrl url = value.toUrl();
    const QString path =
        url.isLocalFile() ? url.toLocalFile() : value.toString();
    if (!path.isEmpty())
      paths.push_back(path);
  }
  const auto parsed = DpsimCimRdfReader::readFiles(paths);
  if (!parsed.errorTitle.isEmpty())
    return;
  for (auto object = parsed.objects.cbegin(); object != parsed.objects.cend();
       ++object) {
    if (object->type.compare(QStringLiteral("FullModel"),
                             Qt::CaseInsensitive) != 0)
      continue;
    modelIds->insert(object.key());
    for (const QVariant &value :
         referenceValues(object->fields.value(QStringLiteral("DependentOn")))) {
      const QString dependency = value.toString().trimmed();
      if (!dependency.isEmpty())
        dependencies->insert(dependency);
    }
  }
}

QString bestMatchingArchive(const QStringList &candidates,
                            const QString &sourcePath) {
  if (candidates.isEmpty())
    return {};
  const QString sourceDirectory =
      QDir::cleanPath(QFileInfo(sourcePath).absolutePath());
  const auto tokens = [](const QString &path) {
    QStringList result = QFileInfo(path).completeBaseName().toLower().split(
        QRegularExpression(QStringLiteral("[^a-z0-9]+")), Qt::SkipEmptyParts);
    result.removeAll(QStringLiteral("cgmes"));
    result.removeAll(QStringLiteral("v"));
    return result;
  };
  const QStringList sourceTokens = tokens(sourcePath);
  QString best = candidates.first();
  qint64 bestScore = std::numeric_limits<qint64>::min();
  for (const QString &candidate : candidates) {
    const QString candidateDirectory =
        QDir::cleanPath(QFileInfo(candidate).absolutePath());
    qsizetype commonPathLength = 0;
    const QStringList sourceParts =
        QDir::fromNativeSeparators(sourceDirectory).split(QLatin1Char('/'));
    const QStringList candidateParts =
        QDir::fromNativeSeparators(candidateDirectory).split(QLatin1Char('/'));
    while (commonPathLength < sourceParts.size() &&
           commonPathLength < candidateParts.size() &&
           sourceParts.at(commonPathLength) ==
               candidateParts.at(commonPathLength))
      ++commonPathLength;
    const QStringList candidateTokens = tokens(candidate);
    qsizetype sharedTokens = 0;
    for (const QString &token : sourceTokens)
      if (token.size() > 1 && candidateTokens.contains(token))
        ++sharedTokens;
    // A package can contain several versions of a shared base profile UUID.
    // Prefer the dependency with the most matching case/variant tokens and
    // the closest folder. The selected difference archive's matching
    // complete case has already been added above, so a generic "Assembled"
    // filename bonus here could pull unrelated topologies into that case.
    const qint64 score = static_cast<qint64>(sharedTokens) * 100000 +
                         commonPathLength;
    if (score > bestScore) {
      bestScore = score;
      best = candidate;
    }
  }
  return best;
}

} // namespace

GuiCimArchiveImport::Result
GuiCimArchiveImport::expand(const QVariantList &fileUrls) {
  Result result;
  QSet<QString> loadedArchives;
  QStringList sourceArchives;
  QVariantList dependentProfileFiles;
  bool containsSuiteProfile = false;
  const QString suiteRoot = QDir::cleanPath(GuiPaths::dataFile(
      QStringLiteral("cim-test-suites/ENTSOE_TestConfigurations_packageCASv2.0")));
  const QString suitePrefix = suiteRoot + QDir::separator();
  for (const QVariant &fileValue : fileUrls) {
    const QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (QFileInfo(path).suffix().compare(QStringLiteral("zip"),
                                         Qt::CaseInsensitive) != 0) {
      result.files.push_back(fileValue);
      const QString absolutePath = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
      if (absolutePath.startsWith(suitePrefix)) {
        containsSuiteProfile = true;
        sourceArchives.push_back(absolutePath);
      }
      continue;
    }

    result.containsArchive = true;
    const QString absoluteArchivePath = QFileInfo(path).absoluteFilePath();
    sourceArchives.push_back(absoluteArchivePath);
    if (loadedArchives.contains(absoluteArchivePath))
      continue;
    auto extracted = std::make_unique<QTemporaryDir>();
    if (!extracted->isValid()) {
      result.errorTitle = QStringLiteral("Could not open CIM test archive");
      result.errorMessage =
          QStringLiteral("A temporary folder could not be created.");
      result.errorGuidance =
          QStringLiteral("Check available disk space and try again.");
      return result;
    }
    QStringList profiles;
    try {
      profiles = GuiZipArchive::extractCimProfiles(path, extracted->path());
    } catch (const std::exception &error) {
      result.errorTitle = QStringLiteral("Could not open CIM test archive");
      result.errorMessage = QString::fromUtf8(error.what());
      result.errorGuidance =
          QStringLiteral("Choose a valid ZIP containing XML or RDF profiles.");
      return result;
    }
    for (const QString &profile : profiles)
      result.files.push_back(QVariant::fromValue(QUrl::fromLocalFile(profile)));
    result.temporaryDirectories.push_back(std::move(extracted));
    loadedArchives.insert(absoluteArchivePath);
  }

  const QVariantList explicitlySelectedFiles = result.files;
  bool selectedArchiveHasRunnableCore = false;
  if (result.containsArchive) {
    QStringList selectedPaths;
    for (const QVariant &value : explicitlySelectedFiles) {
      const QUrl url = value.toUrl();
      const QString path = url.isLocalFile() ? url.toLocalFile() : value.toString();
      if (!path.isEmpty())
        selectedPaths.push_back(path);
    }
    const auto selectedModel = DpsimCimRdfReader::readFiles(selectedPaths);
    qsizetype topologyNodes = 0;
    bool hasBranchEquipment = false;
    bool hasSourceEquipment = false;
    for (auto object = selectedModel.objects.cbegin();
         object != selectedModel.objects.cend(); ++object) {
      topologyNodes += object->type == QStringLiteral("TopologicalNode");
      hasBranchEquipment =
          hasBranchEquipment ||
          object->type == QStringLiteral("ACLineSegment") ||
          object->type == QStringLiteral("PowerTransformer");
      hasSourceEquipment =
          hasSourceEquipment ||
          object->type == QStringLiteral("SynchronousMachine") ||
          object->type == QStringLiteral("ExternalNetworkInjection") ||
          object->type == QStringLiteral("EquivalentInjection");
    }
    selectedArchiveHasRunnableCore = topologyNodes >= 2 && hasBranchEquipment &&
                                     hasSourceEquipment;
  }
  // CGMES test cases frequently split EQ/SSH/TP/SV and boundary models among
  // related ZIPs. Pull in the archive that owns each declared FullModel
  // dependency so selecting an individual test case produces its intended
  // profile set without merging unrelated neighboring test cases.
  if (result.containsArchive || containsSuiteProfile) {
    // ENTSO-E "Difference" ZIPs often carry only the changed CGMES profiles;
    // their FullModel.DependentOn list does not consistently name the whole
    // assembled base case. Pair them with the closest assembled complete
    // archive in the same suite folder before following explicit UUID links.
    const QStringList selectedArchives = sourceArchives;
    for (const QString &sourceArchive : selectedArchives) {
      const QStringList sourceTokens =
          QFileInfo(sourceArchive)
              .completeBaseName()
              .toLower()
              .split(QRegularExpression(QStringLiteral("[^a-z0-9]+")),
                     Qt::SkipEmptyParts);
      if (!sourceTokens.contains(QStringLiteral("difference")) ||
          selectedArchiveHasRunnableCore)
        continue;
      const QFileInfoList siblings =
          QDir(QFileInfo(sourceArchive).absolutePath())
              .entryInfoList({QStringLiteral("*.zip")}, QDir::Files,
                             QDir::Name);
      QString bestBase;
      qsizetype bestSharedTokens = -1;
      for (const QFileInfo &sibling : siblings) {
        const QString candidatePath = sibling.absoluteFilePath();
        if (loadedArchives.contains(candidatePath))
          continue;
        const QStringList candidateTokens =
            sibling.completeBaseName()
                .toLower()
                .split(QRegularExpression(QStringLiteral("[^a-z0-9]+")),
                       Qt::SkipEmptyParts);
        // The suite contains both explicitly named "Assembled Complete"
        // archives and plain "Complete" archives. Accept either form while
        // still ranking by shared test/variant tokens below.
        if (!candidateTokens.contains(QStringLiteral("complete")))
          continue;
        qsizetype sharedTokens = 0;
        for (const QString &token : sourceTokens)
          if (token.size() > 1 && candidateTokens.contains(token))
            ++sharedTokens;
        if (sharedTokens > bestSharedTokens) {
          bestSharedTokens = sharedTokens;
          bestBase = candidatePath;
        }
      }
      if (bestBase.isEmpty())
        continue;
      auto extracted = std::make_unique<QTemporaryDir>();
      if (!extracted->isValid()) {
        result.errorTitle = QStringLiteral("Could not resolve CIM profiles");
        result.errorMessage = QStringLiteral(
            "A temporary folder could not be created for the assembled base "
            "case of this difference archive.");
        result.errorGuidance =
            QStringLiteral("Check available disk space and try again.");
        return result;
      }
      try {
        const QStringList profiles =
            GuiZipArchive::extractCimProfiles(bestBase, extracted->path());
        for (const QString &profile : profiles) {
          const QVariant file =
              QVariant::fromValue(QUrl::fromLocalFile(profile));
          result.files.push_back(file);
          dependentProfileFiles.push_back(file);
        }
        result.temporaryDirectories.push_back(std::move(extracted));
        loadedArchives.insert(bestBase);
      } catch (const std::exception &error) {
        result.errorTitle = QStringLiteral("Could not resolve CIM profiles");
        result.errorMessage = QString::fromUtf8(error.what());
        result.errorGuidance = QStringLiteral(
            "Choose the assembled case that corresponds to this difference "
            "archive.");
        return result;
      }
    }
    const ProfileArchiveIndex &index = profileArchiveIndex();
    QSet<QString> modelIds;
    QSet<QString> dependencies;
    collectMetadata(result.files, &modelIds, &dependencies);
    QSet<QString> attemptedDependencies;
    while (true) {
      QString missingDependency;
      for (const QString &dependency : dependencies)
        if (!modelIds.contains(dependency) &&
            !attemptedDependencies.contains(dependency)) {
          missingDependency = dependency;
          break;
        }
      if (missingDependency.isEmpty())
        break;
      attemptedDependencies.insert(missingDependency);
      QStringList candidates = index.value(missingDependency);
      std::sort(candidates.begin(), candidates.end());
      const QString sourceArchive =
          sourceArchives.isEmpty() ? QString{} : sourceArchives.first();
      const QString dependencyArchive =
          bestMatchingArchive(candidates, sourceArchive);
      if (dependencyArchive.isEmpty())
        continue;
      auto extracted = std::make_unique<QTemporaryDir>();
      if (!extracted->isValid()) {
        result.errorTitle = QStringLiteral("Could not resolve CIM profiles");
        result.errorMessage =
            QStringLiteral("A temporary folder could not be created for a "
                           "dependent CGMES profile archive.");
        result.errorGuidance =
            QStringLiteral("Check available disk space and try again.");
        return result;
      }
      try {
        const QStringList archiveProfiles = GuiZipArchive::extractCimProfiles(
            dependencyArchive, extracted->path());
        QStringList dependencyProfiles;
        for (const QString &profile : archiveProfiles) {
          const auto parsedProfile =
              DpsimCimRdfReader::readFiles({profile});
          const auto model = parsedProfile.objects.constFind(missingDependency);
          if (parsedProfile.errorTitle.isEmpty() &&
              model != parsedProfile.objects.cend() &&
              model->type.compare(QStringLiteral("FullModel"),
                                  Qt::CaseInsensitive) == 0)
            dependencyProfiles.push_back(profile);
        }
        if (dependencyProfiles.isEmpty())
          continue;
        for (const QString &profile : dependencyProfiles) {
          const QVariant file =
              QVariant::fromValue(QUrl::fromLocalFile(profile));
          result.files.push_back(file);
          dependentProfileFiles.push_back(file);
        }
        result.temporaryDirectories.push_back(std::move(extracted));
        loadedArchives.insert(dependencyArchive);
        sourceArchives.push_back(dependencyArchive);
        collectMetadata(result.files, &modelIds, &dependencies);
      } catch (const std::exception &error) {
        result.errorTitle = QStringLiteral("Could not resolve CIM profiles");
        result.errorMessage = QString::fromUtf8(error.what());
        result.errorGuidance =
            QStringLiteral("Choose a complete CGMES test archive or open its "
                           "dependent profiles together.");
        return result;
      }
    }
  }
  // Load the assembled base first and the selected difference profiles last:
  // shared CIM IDs in a Difference archive carry the intended overrides.
  if (!dependentProfileFiles.isEmpty()) {
    result.files = dependentProfileFiles;
    result.files.append(explicitlySelectedFiles);
  }
  return result;
}
