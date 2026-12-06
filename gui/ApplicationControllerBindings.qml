import QtQuick

Item {
	id: bindingsRoot
	visible: false
	required property var controller
	required property var applicationState
	required property var selectionState
	signal canvasFitRequested()
	signal projectWorkspaceRestoreRequested()
	signal resultsUpdated()
	signal plotRunSnapshotRequested(var runId, var result, var error)
	signal pendingDocumentActionContinuationRequested()
	signal simulationErrorRequested()

	Connections {
		target: bindingsRoot.controller
		function onModeChanged() {
			bindingsRoot.applicationState.plotResult.resetMetricForMode()
		}
		function onConfigurationChanged() {
			bindingsRoot.selectionState.clearMissingSelection()
		}
		function onCimImportingChanged() {
			if (!bindingsRoot.controller.cimImporting &&
				bindingsRoot.applicationState.caseLoading) {
				bindingsRoot.applicationState.caseLoading = false
				bindingsRoot.canvasFitRequested()
			}
		}
		function onCppImportingChanged() {
			if (!bindingsRoot.controller.cppImporting &&
				bindingsRoot.applicationState.caseLoading)
				bindingsRoot.applicationState.caseLoading = false
		}
		function onCppExportingChanged() {
			if (!bindingsRoot.controller.cppExporting &&
				bindingsRoot.applicationState.caseLoading)
				bindingsRoot.applicationState.caseLoading = false
		}
		function onResultsExportingChanged() {
			if (!bindingsRoot.controller.resultsExporting &&
				bindingsRoot.applicationState.caseLoading)
				bindingsRoot.applicationState.caseLoading = false
		}
		function onWorkspaceStateChanged() {
			if (!bindingsRoot.applicationState.persistingWorkspaceState)
				bindingsRoot.projectWorkspaceRestoreRequested()
		}
		function onLayoutingChanged() {
			if (!bindingsRoot.controller.layouting &&
				bindingsRoot.applicationState.fitCanvasAfterLayout) {
				bindingsRoot.applicationState.fitCanvasAfterLayout = false
				var fitGeneration =
					bindingsRoot.applicationState.canvasViewInteractionGeneration
				Qt.callLater(function() {
					Qt.callLater(function() {
						if (bindingsRoot.applicationState.canvasViewInteractionGeneration ===
							fitGeneration)
							bindingsRoot.canvasFitRequested()
					})
				})
			}
		}
		function onResultsChanged() {
			bindingsRoot.resultsUpdated()
		}
		function onErrorRaised() {
			bindingsRoot.simulationErrorRequested()
		}
		function onPlotRunSnapshotLoaded(runId, result, error) {
			bindingsRoot.plotRunSnapshotRequested(runId, result, error)
		}
		function onProjectSaveFinished(success) {
			if (success &&
				bindingsRoot.applicationState.pendingDocumentAction.length > 0)
				bindingsRoot.pendingDocumentActionContinuationRequested()
		}
		function onProjectLoadFinished(success) {
			if (success) bindingsRoot.selectionState.clearSelection()
		}
	}
}
