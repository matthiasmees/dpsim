// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QHash>
#include <QString>
#include <QVariantMap>
#include <QtGlobal>

#include <atomic>
#include <memory>

/// Layout request scheduling, caches, restoration, and worker accounting.
///
/// GuiController mutates request state on the GUI thread. Layout workers only
/// access the shared atomic counters captured for each operation.
struct GuiTopologyLayoutState {
  QString layoutName = QStringLiteral("Quadratic");
  QString authoredLayoutTemplateId;
  QVariantMap authoredLayout;
  bool freshCimImportNeedsFirstLayout = false;
  QString lastAutoTemplateId;
  QVariantMap lastAutoConfiguration;
  QString pendingLayoutName;
  QString pendingTemplateId;
  QVariantMap pendingConfiguration;
  QString deferredTemplateId;
  QVariantMap deferredConfiguration;
  double deferredCanvasWidth = 0.0;
  double deferredCanvasHeight = 0.0;
  std::shared_ptr<std::atomic<int>> activeWorkers =
      std::make_shared<std::atomic<int>>(0);
  std::shared_ptr<std::atomic<int>> maxConcurrentWorkers =
      std::make_shared<std::atomic<int>>(0);
  QHash<QString, QVariantMap> genericLayouts;
  QString topologyToRestoreTemplateId;
  QVariantMap topologyToRestore;
  bool layouting = false;
  bool workerActive = false;
  bool hasDeferredRequest = false;
  bool skipRendererForNextRequest = false;
  quint64 requestId = 0;
};
