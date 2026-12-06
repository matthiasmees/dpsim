// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3SourceNameNormalizer.h"

#include "DpsimEmt3SourceFormatting.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace DpsimEmt3SourceNameNormalizer {

void normalize(QString &source, const DpsimEmt3CaseModel::Network &network,
               const std::map<QString, QString> &generatedComponentNames) {
  const auto &buses = network.buses;
  using DpsimEmt3CaseModel::Bus;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::safeId;
  std::vector<std::pair<QString, QString>> replacements;
  replacements.reserve((buses.size() + generatedComponentNames.size()) * 2);
  const auto addCppStringAliases =
      [&replacements](const QString &id, const QString &name,
                      const QStringList &prefixes) {
        const QStringList suffixes{QString{}, QStringLiteral("_PF"),
                                   QStringLiteral("_EMT"), QStringLiteral("_A"),
                                   QStringLiteral("_B")};
        for (const QString &suffix : suffixes) {
          replacements.emplace_back(cppString(id + suffix),
                                    cppString(name + suffix));
          for (const QString &prefix : prefixes)
            replacements.emplace_back(cppString(prefix + id + suffix),
                                      cppString(prefix + name + suffix));
        }
      };
  for (const Bus &bus : buses) {
    replacements.emplace_back(safeId(bus.id), bus.variable);
    addCppStringAliases(bus.id, bus.variable,
                        {QStringLiteral("v_"), QStringLiteral("i_")});
  }
  for (const auto &entry : generatedComponentNames) {
    replacements.emplace_back(safeId(entry.first), entry.second);
    addCppStringAliases(
        entry.first, entry.second,
        {QStringLiteral("i_"), QStringLiteral("p_"), QStringLiteral("state_")});
  }
  std::sort(replacements.begin(), replacements.end(),
            [](const auto &left, const auto &right) {
              return left.first.size() > right.first.size();
            });
  for (std::size_t i = 0; i < replacements.size(); ++i)
    source.replace(replacements[i].first,
                   QStringLiteral("__DPSIM_GENERATED_NAME_%1__").arg(i));
  for (std::size_t i = 0; i < replacements.size(); ++i)
    source.replace(QStringLiteral("__DPSIM_GENERATED_NAME_%1__").arg(i),
                   replacements[i].second);
}

} // namespace DpsimEmt3SourceNameNormalizer
