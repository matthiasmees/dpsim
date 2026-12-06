// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

struct GuiControllerFeedbackState {
  QString status = QStringLiteral("Ready · EMT simulation");
  QString errorTitle;
  QString errorDetails;
  QString errorGuidance;
  QVariantList logEntries{QVariantMap{
      {QStringLiteral("message"),
       QStringLiteral("Choose a C++ case template and run PF, DP, or EMT.")},
      {QStringLiteral("severity"), QStringLiteral("activity")}}};

  void appendActivityLog(const QString &message, const QString &severity) {
    logEntries.prepend(QVariantMap{{QStringLiteral("message"), message},
                                   {QStringLiteral("severity"), severity}});
    constexpr qsizetype maximumEntries = 100;
    while (logEntries.size() > maximumEntries)
      logEntries.removeLast();
  }

  void setError(const QString &title, const QString &details,
                const QString &guidance) {
    errorTitle = title;
    errorDetails = details;
    errorGuidance = guidance;
  }

  bool clearError() {
    if (errorTitle.isEmpty() && errorDetails.isEmpty() &&
        errorGuidance.isEmpty())
      return false;
    errorTitle.clear();
    errorDetails.clear();
    errorGuidance.clear();
    return true;
  }
};
