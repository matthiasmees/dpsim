#include "GuiProjectStore.h"

#include "GuiProjectAttachments.h"
#include "GuiProjectDocument.h"

#include <QJsonDocument>
#include <QSaveFile>

namespace GuiProjectStore {
namespace {

void setError(SaveError *error, const QString &title, const QString &message,
              const QString &guidance) {
  if (!error)
    return;
  error->title = title;
  error->message = message;
  error->guidance = guidance;
}

} // namespace

bool save(const QString &path, const QString &templateId, const QString &mode,
          const QVariantMap &configuration, const QVariantMap &workspace,
          const QString &symbolStyle, SaveError *error) {
  QVariantMap portableWorkspace = workspace;
  QString attachmentError;
  QString attachmentGuidance;
  if (!GuiProjectAttachments::prepareWorkspaceForSave(
          &portableWorkspace, &attachmentError, &attachmentGuidance)) {
    setError(error, QStringLiteral("Could not package project results"),
             attachmentError, attachmentGuidance);
    return false;
  }

  const QJsonObject document = GuiProjectDocument::create(
      templateId, mode, QJsonObject::fromVariantMap(configuration),
      QJsonObject::fromVariantMap(portableWorkspace), symbolStyle);
  const QByteArray bytes =
      QJsonDocument(document).toJson(QJsonDocument::Indented);
  if (bytes.size() > MaximumFileBytes) {
    setError(error, QStringLiteral("Could not save model"),
             QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                            "limit."),
             QStringLiteral("Reduce the retained run history or export the "
                            "results separately before saving."));
    return false;
  }

  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    setError(error, QStringLiteral("Could not save model"),
             output.errorString(),
             QStringLiteral("Choose a writable local folder and check that "
                            "the file is not locked."));
    return false;
  }
  return true;
}

} // namespace GuiProjectStore
