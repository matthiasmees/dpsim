#pragma once

#include <QString>

#include <exception>

namespace SimulationErrorDetails {
inline QString format(const std::exception &error, int depth = 0) {
  QString message = QString::fromUtf8(error.what()).trimmed();
  if (message.isEmpty() || message == QStringLiteral("std::exception"))
    message = QStringLiteral(
        "The backend raised an exception without a diagnostic message.");
  if (depth >= 8)
    return message + QStringLiteral("\nNested exception depth limit reached.");
  if (const auto *nested =
          dynamic_cast<const std::nested_exception *>(&error)) {
    try {
      nested->rethrow_nested();
    } catch (const std::exception &inner) {
      message += QStringLiteral("\nCaused by: ") + format(inner, depth + 1);
    } catch (...) {
      message +=
          QStringLiteral("\nCaused by: a non-standard nested exception.");
    }
  }
  return message;
}
} // namespace SimulationErrorDetails
