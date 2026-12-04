// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <QString>

struct GuiTimeSeriesCsvSamples {
  QVariantList times;
  QVariantList series;
  QVariantList rawDataSources;
  qsizetype sampleCount = 0;
  qsizetype rawSampleCount = 0;
};

class GuiTimeSeriesCsvReader {
public:
  static QVariantMap decimate(const QVector<double> &times,
                              const QVector<double> &values,
                              qsizetype maxPoints = 10000);
  static GuiTimeSeriesCsvSamples read(const QString &directory,
                                      const QVariantMap &configuration = {});
};
