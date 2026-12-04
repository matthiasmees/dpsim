// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QByteArray>
#include <QString>

class GuiProcessOutputCapture final {
public:
  static constexpr qsizetype defaultMaximumBytes = 1024 * 1024;

  explicit GuiProcessOutputCapture(
      qsizetype maximumBytes = defaultMaximumBytes);

  void append(const QByteArray &chunk);
  QByteArray retainedBytes() const { return m_output; }
  QString text() const;
  bool truncated() const { return m_truncated; }

private:
  qsizetype m_maximumBytes;
  QByteArray m_output;
  bool m_truncated = false;
};
