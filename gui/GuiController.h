#pragma once

#include "DpsimTopologyLayout.h"
#include "Emt3ComponentCatalog.h"
#include "GuiCimImportJob.h"
#include "GuiCppExampleExport.h"
#include "GuiCppExampleImport.h"
#include "SimulationAdapter.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QPointF>
#include <QStringList>
#include <QUndoStack>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <QtGlobal>
#include <atomic>
#include <memory>

class SnapshotUndoCommand;
namespace GuiProjectStore {
struct LoadedProject;
}

class GuiController final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
  Q_PROPERTY(QString templateId READ templateId WRITE setTemplateId NOTIFY
                 templateChanged)
  Q_PROPERTY(QVariantList templates READ templates NOTIFY templatesChanged)
  Q_PROPERTY(QVariantList emt3Components READ emt3Components CONSTANT)
  Q_PROPERTY(
      QVariantMap configuration READ configuration NOTIFY configurationChanged)
  Q_PROPERTY(QVariantMap loggingOptions READ loggingOptions NOTIFY
                 loggingOptionsChanged)
  Q_PROPERTY(QVariantMap workspaceState READ workspaceState NOTIFY
                 workspaceStateChanged)
  Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
  Q_PROPERTY(double canvasFontScale READ canvasFontScale NOTIFY
                 canvasAppearanceChanged)
  Q_PROPERTY(
      double blockSizeScale READ blockSizeScale NOTIFY canvasAppearanceChanged)
  Q_PROPERTY(
      QString symbolStyle READ symbolStyle NOTIFY canvasAppearanceChanged)
  Q_PROPERTY(bool running READ running NOTIFY runningChanged)
  Q_PROPERTY(bool previewing READ previewing NOTIFY previewingChanged)
  Q_PROPERTY(bool layouting READ layouting NOTIFY layoutingChanged)
  Q_PROPERTY(bool cimImporting READ cimImporting NOTIFY cimImportingChanged)
  Q_PROPERTY(bool cppImporting READ cppImporting NOTIFY cppImportingChanged)
  Q_PROPERTY(bool cppExporting READ cppExporting NOTIFY cppExportingChanged)
  Q_PROPERTY(bool resultsExporting READ resultsExporting NOTIFY
                 resultsExportingChanged)
  Q_PROPERTY(bool plotWorkspaceCsvExporting READ plotWorkspaceCsvExporting
                 NOTIFY plotWorkspaceCsvExportingChanged)
  Q_PROPERTY(bool plotWorkspaceImageExporting READ plotWorkspaceImageExporting
                 NOTIFY plotWorkspaceImageExportingChanged)
  Q_PROPERTY(bool cimExporting READ cimExporting NOTIFY cimExportingChanged)
  Q_PROPERTY(bool projectSaving READ projectSaving NOTIFY projectSavingChanged)
  Q_PROPERTY(
      bool projectLoading READ projectLoading NOTIFY projectLoadingChanged)
  Q_PROPERTY(QStringList logs READ logs NOTIFY logsChanged)
  Q_PROPERTY(QVariantList logEntries READ logEntries NOTIFY logsChanged)
  Q_PROPERTY(QString status READ status NOTIFY statusChanged)
  Q_PROPERTY(QString buildLabel READ buildLabel CONSTANT)
  Q_PROPERTY(QString buildDetails READ buildDetails CONSTANT)
  Q_PROPERTY(QString errorTitle READ errorTitle NOTIFY errorChanged)
  Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
  Q_PROPERTY(QString errorGuidance READ errorGuidance NOTIFY errorChanged)
  Q_PROPERTY(QVariantMap results READ results NOTIFY resultsChanged)
  Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged)
  Q_PROPERTY(QString projectPath READ projectPath NOTIFY projectPathChanged)
  Q_PROPERTY(
      bool recoveryAvailable READ recoveryAvailable NOTIFY recoveryChanged)
  Q_PROPERTY(QStringList validationComponentIds READ validationComponentIds
                 NOTIFY validationChanged)
  Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
  Q_PROPERTY(bool progressIndeterminate READ progressIndeterminate NOTIFY
                 progressChanged)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoStateChanged)
  Q_PROPERTY(bool canRedo READ canRedo NOTIFY undoStateChanged)
  Q_PROPERTY(QString dpsimSourceRoot READ dpsimSourceRoot WRITE
                 setDpsimSourceRoot NOTIFY dpsimSourceRootChanged)

public:
  explicit GuiController(QObject *parent = nullptr);
  ~GuiController() override;

  QString mode() const { return m_mode; }
  void setMode(const QString &mode);
  QString templateId() const { return m_templateId; }
  void setTemplateId(const QString &templateId);
  QVariantList templates() const { return m_adapter.templates(); }
  Q_INVOKABLE QVariantList networkLibraryEntries() const;
  Q_INVOKABLE QString componentModelDisplayLabel(const QString &kind) const;
  QVariantList emt3Components() const { return emt3ComponentCatalog(); }
  QVariantMap configuration() const { return m_configuration; }
  QVariantMap loggingOptions() const { return m_loggingOptions; }
  QVariantMap workspaceState() const { return m_workspaceState; }
  QString theme() const { return m_theme; }
  void setTheme(const QString &theme);
  double canvasFontScale() const { return m_canvasFontScale; }
  double blockSizeScale() const { return m_blockSizeScale; }
  QString symbolStyle() const { return m_symbolStyle; }
  QString dpsimSourceRoot() const { return m_dpsimSourceRoot; }
  void setDpsimSourceRoot(const QString &path);
  bool running() const { return m_running; }
  bool previewing() const { return m_previewing; }
  bool layouting() const { return m_layouting; }
  bool cimImporting() const { return m_cimImportInProgress; }
  bool cppImporting() const { return m_cppImportInProgress; }
  bool cppExporting() const { return m_cppExportInProgress; }
  bool resultsExporting() const { return m_resultsExportInProgress; }
  bool plotWorkspaceCsvExporting() const {
    return m_plotWorkspaceCsvExportInProgress;
  }
  bool plotWorkspaceImageExporting() const {
    return m_plotWorkspaceImageExportInProgress;
  }
  bool cimExporting() const { return m_cimExportInProgress; }
  bool projectSaving() const { return m_projectSaveInProgress; }
  bool projectLoading() const { return m_projectLoadInProgress; }
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  int maxConcurrentLayoutWorkersForTesting() const {
    return m_maxConcurrentLayoutWorkers->load();
  }
#endif
  QStringList logs() const { return m_logs; }
  QVariantList logEntries() const { return m_logEntries; }
  QString status() const { return m_status; }
  QString buildLabel() const {
    return QStringLiteral("GUI %1 · %2%3")
        .arg(QStringLiteral(DPSIM_GUI_VERSION),
             QStringLiteral(DPSIM_BUILD_REVISION),
             QStringLiteral(DPSIM_GUI_BUILD_MARKER));
  }
  QString buildDetails() const {
    return QStringLiteral("DPsim Power System Studio (GUI)\n"
                          "Version: %1\nRevision: %2\nBranch: %3\nSource: %6\n"
                          "Build: %4 (%5)\n\n"
                          "DPsim Core binary\nVersion: %1\nRevision: %2")
        .arg(QStringLiteral(DPSIM_GUI_VERSION),
             QStringLiteral(DPSIM_BUILD_REVISION),
             QStringLiteral(DPSIM_BUILD_BRANCH),
             QStringLiteral(DPSIM_BUILD_VARIANT),
             QStringLiteral(DPSIM_BUILD_DATE),
             QStringLiteral(DPSIM_GUI_SOURCE_STATE));
  }
  QString errorTitle() const { return m_errorTitle; }
  QString errorDetails() const { return m_errorDetails; }
  QString errorGuidance() const { return m_errorGuidance; }
  QVariantMap results() const { return m_results; }
  bool modified() const { return m_modified; }
  QString projectPath() const { return m_projectPath; }
  bool recoveryAvailable() const { return m_recoveryAvailable; }
  QStringList validationComponentIds() const {
    return m_validationComponentIds;
  }
  double progress() const { return m_progress; }
  bool progressIndeterminate() const { return m_progressIndeterminate; }
  bool canUndo() const { return m_undoStack.canUndo(); }
  bool canRedo() const { return m_undoStack.canRedo(); }

  Q_INVOKABLE void runSimulation();
  Q_INVOKABLE void undo();
  Q_INVOKABLE void redo();
  Q_INVOKABLE void createNewModel();
  Q_INVOKABLE void createStarterModel();
  Q_INVOKABLE void previewTopology();
  Q_INVOKABLE void setGenericTopologyLayout();
  Q_INVOKABLE void setConfigurationValue(const QString &key, double value);
  Q_INVOKABLE void setCanvasFontScale(double value);
  Q_INVOKABLE void setBlockSizeScale(double value);
  Q_INVOKABLE int rotationSteps(double rotationDegrees) const;
  Q_INVOKABLE int rotatePortSide(int side, double rotationDegrees) const;
  Q_INVOKABLE bool componentPortsAreVertical(bool verticalArtwork,
                                             double rotationDegrees) const;
  Q_INVOKABLE QPointF componentPortOffset(bool iecStyle, bool orientedAsset,
                                          double rotationDegrees, int side,
                                          double additionalScale = 1.0) const;
  Q_INVOKABLE QPointF busbarPortOffset(int side, double rotationDegrees,
                                       double additionalScale = 1.0) const;
  Q_INVOKABLE void setSymbolStyle(const QString &style);
  Q_INVOKABLE bool loggingOptionEnabled(const QString &key) const;
  Q_INVOKABLE void setLoggingOption(const QString &key, bool enabled);
  Q_INVOKABLE void setConfigurationString(const QString &key,
                                          const QString &value);
  Q_INVOKABLE bool setComponentValue(const QString &kind,
                                     const QString &componentId,
                                     const QString &key, double value);
  Q_INVOKABLE bool isComponentParameterEditable(const QString &componentId,
                                                const QString &key) const;
  Q_INVOKABLE bool
  isComponentParameterDisplayable(const QString &componentId,
                                  const QString &key, const QString &kind,
                                  const QString &listKey) const;
  Q_INVOKABLE bool setComponentValues(const QVariantList &edits);
  Q_INVOKABLE void setComponentName(const QString &componentId,
                                    const QString &name);
  Q_INVOKABLE void addBus();
  Q_INVOKABLE void removeBus(const QString &busId);
  Q_INVOKABLE void moveBus(const QString &busId, double x, double y);
  Q_INVOKABLE void addLine(const QString &fromBus, const QString &toBus);
  Q_INVOKABLE void removeLine(const QString &lineId);
  Q_INVOKABLE void addTransformer(const QString &fromBus, const QString &toBus);
  Q_INVOKABLE void removeTransformer(const QString &transformerId);
  Q_INVOKABLE void addLoad(const QString &busId);
  Q_INVOKABLE void removeLoad(const QString &loadId);
  Q_INVOKABLE QString createComponent(const QString &kind, double x, double y);
  Q_INVOKABLE void connectComponent(const QString &kind,
                                    const QString &componentId,
                                    const QString &busId, int port,
                                    int busPort = -1);
  Q_INVOKABLE void moveComponent(const QString &kind,
                                 const QString &componentId, double x,
                                 double y);
  Q_INVOKABLE void autoLayout(const QString &layoutName = QString(),
                              double canvasWidth = 900.0,
                              double canvasHeight = 420.0);
  Q_INVOKABLE void autoLayoutAsync(const QString &layoutName = QString(),
                                   double canvasWidth = 900.0,
                                   double canvasHeight = 420.0);
  Q_INVOKABLE void deleteComponent(const QString &kind,
                                   const QString &componentId);
  Q_INVOKABLE QString duplicateComponent(const QString &componentId, double x,
                                         double y);
  Q_INVOKABLE void rotateComponent(const QString &componentId);
  Q_INVOKABLE void setComponentPowerFlowRole(const QString &componentId,
                                             const QString &role);
  Q_INVOKABLE bool saveCase(const QUrl &fileUrl);
  Q_INVOKABLE bool saveCurrentProject();
  Q_INVOKABLE bool saveCaseAsync(const QUrl &fileUrl);
  Q_INVOKABLE bool saveCurrentProjectAsync();
  Q_INVOKABLE bool loadCaseAsync(const QUrl &fileUrl);
  Q_INVOKABLE bool autosaveRecoverySnapshot();
  Q_INVOKABLE bool restoreRecoverySnapshot();
  Q_INVOKABLE void discardRecoverySnapshot();
  void loadIntegratedCppExamples();
  Q_INVOKABLE void setWorkspaceState(const QVariantMap &state);
  Q_INVOKABLE QString archivePlotRunSnapshot(const QString &runId,
                                             const QVariantMap &result);
  Q_INVOKABLE QVariantMap loadPlotRunSnapshot(const QString &filePath);
  Q_INVOKABLE void loadPlotRunSnapshotAsync(const QString &runId,
                                            const QString &filePath);
  Q_INVOKABLE QString saveResultsCsv();
  Q_INVOKABLE bool saveResultsCsvAsync();
  Q_INVOKABLE bool exportPlotWorkspaceCsv(const QString &path,
                                          const QVariantList &columns);
  Q_INVOKABLE bool exportPlotWorkspaceCsvAsync(const QString &path,
                                               const QVariantList &columns);
  Q_INVOKABLE bool exportPlotWorkspaceImage(const QString &pngPath,
                                            const QString &path);
  Q_INVOKABLE bool exportPlotWorkspaceImageAsync(const QString &pngPath,
                                                 const QString &path);
  Q_INVOKABLE QString temporaryPlotWorkspaceImagePath() const;
  Q_INVOKABLE void removeTemporaryPlotWorkspaceImage(const QString &path);
  Q_INVOKABLE QStringList plotWorkspaceLayoutNames() const;
  Q_INVOKABLE QVariantMap plotWorkspaceLayout(const QString &name) const;
  Q_INVOKABLE void savePlotWorkspaceLayout(const QString &name,
                                           const QVariantMap &layout);
  Q_INVOKABLE void removePlotWorkspaceLayout(const QString &name);
  Q_INVOKABLE bool loadCase(const QUrl &fileUrl);
  Q_INVOKABLE void importCim(const QUrl &fileUrl);
  Q_INVOKABLE void importCimFiles(const QVariantList &fileUrls);
  Q_INVOKABLE void importCimFilesAsync(const QVariantList &fileUrls);
  Q_INVOKABLE void importDpsimCpp(const QUrl &fileUrl);
  Q_INVOKABLE bool importDpsimCppAsync(const QUrl &fileUrl);
  Q_INVOKABLE void loadCimDemo(const QString &demoId);
  Q_INVOKABLE bool loadCimDemoAsync(const QString &demoId);
  Q_INVOKABLE void exportCim(const QUrl &fileUrl);
  Q_INVOKABLE void exportCimAsync(const QUrl &fileUrl);
  Q_INVOKABLE bool exportCpp(const QUrl &fileUrl,
                             bool integrateToDpsim = false);
  Q_INVOKABLE bool exportCppAsync(const QUrl &fileUrl,
                                  bool integrateToDpsim = false);
  Q_INVOKABLE void stopPreview();
  Q_INVOKABLE void appendLog(const QString &message);
  Q_INVOKABLE void reportError(const QString &title, const QString &details,
                               const QString &guidance);
  Q_INVOKABLE void clearError();
  Q_INVOKABLE int addCanvasEvent(const QString &type);
  Q_INVOKABLE void updateCanvasEvent(int index, const QString &key,
                                     const QVariant &value);
  Q_INVOKABLE void removeCanvasEvent(int index);
  Q_INVOKABLE bool supportsMechanicalPowerEvent(const QString &kind) const;

signals:
  void templatesChanged();
  void modeChanged();
  void templateChanged();
  void configurationChanged();
  void workspaceStateChanged();
  void themeChanged();
  void canvasAppearanceChanged();
  void loggingOptionsChanged();
  void runningChanged();
  void previewingChanged();
  void layoutingChanged();
  void cimImportingChanged();
  void cppImportingChanged();
  void cppExportingChanged();
  void resultsExportingChanged();
  void plotWorkspaceCsvExportingChanged();
  void plotWorkspaceImageExportingChanged();
  void cimExportingChanged();
  void projectSavingChanged();
  void projectSaveFinished(bool success);
  void projectLoadingChanged();
  void projectLoadFinished(bool success);
  void logsChanged();
  void statusChanged();
  void resultsChanged();
  void errorRaised();
  void errorChanged();
  void modifiedChanged();
  void projectPathChanged();
  void recoveryChanged();
  void validationChanged();
  void progressChanged();
  void undoStateChanged();
  void dpsimSourceRootChanged();
  void plotRunSnapshotLoaded(const QString &runId, const QVariantMap &result,
                             const QString &error);

private:
  void invalidateResults();
  void applyCimImportResult(const GuiCimImportJob::Result &result);
  void applyCppExampleImportResult(const GuiCppExampleImport::Result &imported);
  bool applyCppExampleExportResult(const GuiCppExampleExport::Result &exported);
  void importCimFilesAsyncImpl(const QVariantList &fileUrls,
                               const QString &demoId = {});
  bool applyLoadedProject(const QString &path,
                          const GuiProjectStore::LoadedProject &project);
  QByteArray projectFingerprint() const;
  void updateProjectModified();
  void setProjectSaved(const QString &path);
  void setProjectSaved(const QString &path, const QByteArray &savedFingerprint);
  void setProgress(double progress);
  void appendActivityLog(const QString &message, const QString &severity);
  QVariantMap editorSnapshot() const;
  void recordUndoSnapshot();
  void restoreUndoSnapshot(const QVariantMap &snapshot);
  friend class SnapshotUndoCommand;
  DpsimSimulationAdapter m_adapter;
  DpsimTopologyLayout m_topologyLayout;
  QVariantMap m_ieee9BaseConfiguration;
  QString m_mode = QStringLiteral("EMT");
  // Set by the constructor after the built-in template has been loaded. An
  // empty initial id prevents the startup selection from being mistaken for
  // an already active template and skipped by setTemplateId().
  QString m_templateId;
  QString m_theme = QStringLiteral("System");
  QString m_dpsimSourceRoot;
  double m_canvasFontScale = 1.0;
  double m_blockSizeScale = 1.0;
  QString m_symbolStyle = QStringLiteral("IEC");
  QVariantMap m_loggingOptions;
  QString m_status = QStringLiteral("Ready · EMT simulation");
  QString m_errorTitle;
  QString m_errorDetails;
  QString m_errorGuidance;
  QStringList m_logs{
      QStringLiteral("Choose a C++ case template and run PF, DP, or EMT.")};
  QVariantList m_logEntries{QVariantMap{
      {QStringLiteral("message"),
       QStringLiteral("Choose a C++ case template and run PF, DP, or EMT.")},
      {QStringLiteral("severity"), QStringLiteral("activity")}}};
  QString m_topologyLayoutName = QStringLiteral("Quadratic");
  QString m_lastAutoLayoutTemplateId;
  QVariantMap m_lastAutoLayoutConfiguration;
  QString m_pendingLayoutName;
  QString m_pendingLayoutTemplateId;
  QVariantMap m_pendingLayoutConfiguration;
  QString m_deferredLayoutTemplateId;
  QVariantMap m_deferredLayoutConfiguration;
  double m_deferredLayoutCanvasWidth = 0.0;
  double m_deferredLayoutCanvasHeight = 0.0;
  std::shared_ptr<std::atomic<int>> m_activeLayoutWorkers =
      std::make_shared<std::atomic<int>>(0);
  std::shared_ptr<std::atomic<int>> m_maxConcurrentLayoutWorkers =
      std::make_shared<std::atomic<int>>(0);
  QHash<QString, QVariantMap> m_genericTopologyLayouts;
  QString m_topologyToRestoreTemplateId;
  QVariantMap m_topologyToRestore;
  QVariantMap m_results;
  QString m_activeRunId;
  quint64 m_runSequence = 0;
  QString m_projectPath;
  QString m_recoverySnapshotPath;
  QByteArray m_savedProjectFingerprint;
  bool m_modified = false;
  bool m_recoveryAvailable = false;
  bool m_recoveryDecisionMade = true;
  bool m_writingRecoverySnapshot = false;
  bool m_restoringRecoverySnapshot = false;
  QStringList m_validationComponentIds;
  double m_progress = 0.0;
  bool m_progressIndeterminate = false;
  QUndoStack m_undoStack;
  quint64 m_undoEpoch = 0;
  QVariantMap m_lastUndoSnapshot;
  bool m_restoringEdit = false;
  bool m_batchEditing = false;
  std::shared_ptr<std::atomic_bool> m_stopRequested;
  std::shared_ptr<std::atomic_bool> m_stopPreviewRequested;
  quint64 m_caseRevision = 0;
  QVariantMap m_configuration{
      {"sourceVoltageKv", 20.0},  {"loadActiveKw", 100.0},
      {"loadReactiveKvar", 50.0}, {"lineResistance", 0.05},
      {"sourceBus", "bus1"},      {"plotBus", "BUS5"}};
  QVariantMap m_workspaceState;
  bool m_running = false;
  bool m_previewing = false;
  bool m_cimImportInProgress = false;
  bool m_cppImportInProgress = false;
  bool m_cppExportInProgress = false;
  bool m_resultsExportInProgress = false;
  bool m_plotWorkspaceCsvExportInProgress = false;
  bool m_plotWorkspaceImageExportInProgress = false;
  bool m_cimExportInProgress = false;
  bool m_projectSaveInProgress = false;
  bool m_projectLoadInProgress = false;
  bool m_layouting = false;
  bool m_layoutWorkerActive = false;
  bool m_hasDeferredLayout = false;
  bool m_skipRendererForNextLayout = false;
  quint64 m_layoutRequestId = 0;
  bool m_initializing = true;
};
