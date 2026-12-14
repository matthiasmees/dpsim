// SPDX-License-Identifier: MPL-2.0
#include "GuiSignalMetadata.h"

namespace GuiSignalMetadata {

QString unitForSignal(const QString &name, const QString &mode) {
  if (!mode.isEmpty() && name == QStringLiteral("voltage"))
    return mode == QStringLiteral("EMT") || mode.endsWith(QStringLiteral("-DC"))
               ? QStringLiteral("V")
               : QStringLiteral("V rms");
  if (!mode.isEmpty() && name == QStringLiteral("current"))
    return mode == QStringLiteral("EMT") || mode.endsWith(QStringLiteral("-DC"))
               ? QStringLiteral("A")
               : QStringLiteral("A rms");
  if (!mode.isEmpty() && name == QStringLiteral("activePower"))
    return QStringLiteral("MW");
  if (!mode.isEmpty() && name == QStringLiteral("reactivePower"))
    return QStringLiteral("Mvar");

  const QString lower = name.toLower();
  if (lower.startsWith(QLatin1Char('v')) ||
      lower.contains(QStringLiteral("voltage")) ||
      lower.contains(QStringLiteral("_v_")) ||
      lower.endsWith(QStringLiteral("_v")) ||
      lower.contains(QStringLiteral(".voltage")))
    return QStringLiteral("V");
  if (lower.startsWith(QLatin1Char('i')) ||
      lower.contains(QStringLiteral("current")) ||
      lower.contains(QStringLiteral("_i_")) ||
      lower.endsWith(QStringLiteral("_i")) ||
      lower.contains(QStringLiteral(".current")))
    return QStringLiteral("A");
  if (lower.startsWith(QLatin1Char('f')) ||
      lower.contains(QStringLiteral("frequency")) ||
      lower.contains(QStringLiteral("_freq")))
    return QStringLiteral("Hz");
  if (lower.startsWith(QLatin1Char('q')) ||
      lower.contains(QStringLiteral("reactive_power")) ||
      lower.contains(QStringLiteral("reactive power")) ||
      lower.contains(QStringLiteral("_q_")) ||
      lower.endsWith(QStringLiteral("_q")))
    return QStringLiteral("var");
  if (lower.startsWith(QLatin1Char('p')) ||
      lower.contains(QStringLiteral("active_power")) ||
      lower.contains(QStringLiteral("active power")) ||
      lower.contains(QStringLiteral("activepower")) ||
      lower.contains(QStringLiteral("_p_")) ||
      lower.endsWith(QStringLiteral("_p")) ||
      lower.contains(QStringLiteral("_power")))
    return QStringLiteral("W");
  if (lower.startsWith(QStringLiteral("mechanical_speed_")) ||
      lower.startsWith(QStringLiteral("omega_")))
    return QStringLiteral("rad/s");
  if (lower.startsWith(QStringLiteral("rotor_speed_pu_")) ||
      lower.startsWith(QStringLiteral("slip_")))
    return QStringLiteral("pu");
  return {};
}

} // namespace GuiSignalMetadata
