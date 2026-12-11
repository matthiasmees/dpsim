// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantMap>

#include <QStringList>

class GuiSimulationPreflight {
public:
  enum class FailureKind {
    None,
    NetworkValidation,
    CanvasEmtTranslation,
    CanvasNetworkTranslation,
    BenchmarkNetworkTranslation
  };

  struct Result {
    QVariantMap configuration;
    QVariantMap validation;
    QStringList warnings;
    QStringList errors;
    FailureKind failureKind = FailureKind::None;
    qsizetype benchmarkComponentCount = 0;
    bool benchmarkNetworkTranslated = false;
  };

  static Result prepare(const QString &mode, const QString &templateId,
                        const QVariantMap &configuration,
                        const QVariantMap &loggingOptions);
};
