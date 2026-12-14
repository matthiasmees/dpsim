// SPDX-License-Identifier: MPL-2.0

#include "GuiPlotImageExport.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSizeF>
#include <QUuid>
#include <QXmlStreamWriter>

namespace GuiPlotImageExport {

QString temporarySnapshotPath() {
  return QDir(QDir::tempPath())
      .filePath(QStringLiteral("dpsim-plot-%1.png")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
}

void removeTemporarySnapshot(const QString &path) {
  const QFileInfo image(path);
  static const QRegularExpression temporaryImageName(
      QStringLiteral("^dpsim-plot-[0-9a-fA-F-]{36}\\.png$"));
  if (QDir::cleanPath(image.absolutePath()) !=
          QDir::cleanPath(QDir::tempPath()) ||
      !temporaryImageName.match(image.fileName()).hasMatch())
    return;
  QFile::remove(image.absoluteFilePath());
}

bool exportSnapshot(const QString &pngPath, const QString &path,
                    QString *errorMessage) {
  const QString format = QFileInfo(path).suffix().toLower();
  if (path.isEmpty() || !QFileInfo::exists(pngPath) ||
      (format != QStringLiteral("png") && format != QStringLiteral("pdf") &&
       format != QStringLiteral("svg"))) {
    if (errorMessage)
      *errorMessage =
          QStringLiteral("Choose a PNG, PDF, or SVG file and wait for the plot image.");
    return false;
  }
  const QImage image(pngPath);
  QFile::remove(pngPath);
  if (image.isNull()) {
    if (errorMessage)
      *errorMessage = QStringLiteral("Could not read the Plot Workspace snapshot.");
    return false;
  }
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly)) {
    if (errorMessage)
      *errorMessage = QStringLiteral("Could not export Plot Workspace image: %1")
                          .arg(output.errorString());
    return false;
  }
  bool saved = false;
  if (format == QStringLiteral("png")) {
    saved = image.save(&output, "PNG");
  } else if (format == QStringLiteral("pdf")) {
    QPdfWriter writer(&output);
    writer.setResolution(144);
    writer.setPageSize(
        QPageSize(QSizeF(image.width(), image.height()), QPageSize::Point));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    QPainter painter(&writer);
    if (painter.isActive()) {
      painter.drawImage(
          writer.pageLayout().paintRectPixels(writer.resolution()), image);
      painter.end();
      saved = true;
    }
  } else {
    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    if (buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG")) {
      QXmlStreamWriter xml(&output);
      xml.writeStartDocument();
      xml.writeStartElement(QStringLiteral("svg"));
      xml.writeDefaultNamespace(QStringLiteral("http://www.w3.org/2000/svg"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(
          QStringLiteral("viewBox"),
          QStringLiteral("0 0 %1 %2").arg(image.width()).arg(image.height()));
      xml.writeStartElement(QStringLiteral("image"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(QStringLiteral("href"),
                         QStringLiteral("data:image/png;base64,%1")
                             .arg(QString::fromLatin1(pngBytes.toBase64())));
      xml.writeEndElement();
      xml.writeEndElement();
      xml.writeEndDocument();
      saved = !xml.hasError();
    }
  }
  if (!saved || !output.commit()) {
    output.cancelWriting();
    if (errorMessage)
      *errorMessage = QStringLiteral("Could not finish Plot Workspace export: %1")
                          .arg(output.errorString());
    return false;
  }
  return true;
}

} // namespace GuiPlotImageExport
