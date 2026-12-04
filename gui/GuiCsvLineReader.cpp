// SPDX-License-Identifier: MPL-2.0

#include "GuiCsvLineReader.h"

#include <QByteArray>
#include <QIODevice>

GuiCsvLineReader::GuiCsvLineReader(const QString &path) : m_file(path) {}

bool GuiCsvLineReader::open() {
  return m_file.open(QIODevice::ReadOnly | QIODevice::Text);
}

bool GuiCsvLineReader::readLine(std::string &line) {
  const QByteArray bytes = m_file.readLine();
  if (bytes.isNull() || (bytes.isEmpty() && m_file.atEnd()))
    return false;
  line.assign(bytes.constData(), static_cast<std::size_t>(bytes.size()));
  if (!line.empty() && line.back() == '\n')
    line.pop_back();
  if (!line.empty() && line.back() == '\r')
    line.pop_back();
  return true;
}

bool GuiCsvLineReader::rewind() { return m_file.seek(0); }

QString GuiCsvLineReader::errorString() const { return m_file.errorString(); }
