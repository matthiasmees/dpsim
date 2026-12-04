// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QFile>
#include <QString>

#include <string>

/// Streams text lines from a Qt-managed path into the existing CSV parsers.
class GuiCsvLineReader {
public:
  explicit GuiCsvLineReader(const QString &path);

  bool open();
  bool readLine(std::string &line);
  bool rewind();
  QString errorString() const;
  static double parseNumber(const std::string &cell);

private:
  QFile m_file;
};
