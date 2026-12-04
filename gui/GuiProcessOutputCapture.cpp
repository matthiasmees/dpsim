// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessOutputCapture.h"

#include <algorithm>

GuiProcessOutputCapture::GuiProcessOutputCapture(qsizetype maximumBytes)
    : m_maximumBytes(std::max<qsizetype>(0, maximumBytes)) {}

void GuiProcessOutputCapture::append(const QByteArray &chunk) {
  if (chunk.isEmpty())
    return;
  if (m_maximumBytes == 0) {
    m_truncated = true;
    return;
  }
  if (chunk.size() >= m_maximumBytes) {
    m_truncated =
        m_truncated || !m_output.isEmpty() || chunk.size() > m_maximumBytes;
    m_output = chunk.right(m_maximumBytes);
    return;
  }

  m_output.append(chunk);
  if (m_output.size() > m_maximumBytes) {
    m_output.remove(0, m_output.size() - m_maximumBytes);
    m_truncated = true;
  }
}

QString GuiProcessOutputCapture::text() const {
  const QString output = QString::fromUtf8(m_output);
  if (!m_truncated)
    return output;
  return QStringLiteral("[Earlier process output truncated. Showing the most "
                        "recent output.]\n") +
         output;
}
