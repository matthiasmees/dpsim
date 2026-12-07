import QtQuick

// Projects persist the user's GUI workspace alongside the model. Keep the
// snapshot format and its migration/restore rules together so Main.qml only
// coordinates lifecycle events.
QtObject {
	id: stateRoot
	property var controller
	property var plotWorkspaceState
	property var parameterTableState
	property var canvasViewportState
	property var networkCanvas
	property var canvasViewport
	property bool ready: false
	property bool applying: false
	property bool persisting: false
	property bool leftPanelExpanded: true
	property bool rightPanelExpanded: true
	property bool resultsExpanded: true

	property Timer canvasPersistTimer: Timer {
		interval: 60
		repeat: false
		onTriggered: stateRoot.persist()
	}

	function currentState() {
		var savedRuns = []
		for (var i = 0; i < plotWorkspaceState.runs.length; i++) {
			var run = plotWorkspaceState.runs[i]
			savedRuns.push({runId: run.runId, sequence: run.sequence, mode: run.mode,
				templateId: run.templateId, resultReference: run.resultReference || ""})
		}
		return {rows: plotWorkspaceState.rows, columns: plotWorkspaceState.columns,
			tiles: plotWorkspaceState.tileConfigurations, syncX: plotWorkspaceState.syncX,
			plotAssetLayoutVersion: 2,
			plotRuns: savedRuns,
			maximizedTile: plotWorkspaceState.maximizedTile,
			leftPanelExpanded: leftPanelExpanded,
			rightPanelExpanded: rightPanelExpanded,
			resultsExpanded: resultsExpanded,
			parameterTableExpanded: parameterTableState.windowVisible,
			parameterTableTabIndex: parameterTableState.tabIndex,
			canvasScale: canvasViewportState.diagram.scaleFactor,
			canvasX: canvasViewport.contentX, canvasY: canvasViewport.contentY}
	}

	function persist() {
		canvasPersistTimer.stop()
		if (!ready || applying) return
		persisting = true
		try {
			controller.setWorkspaceState(currentState())
		} finally {
			persisting = false
		}
	}

	function scheduleCanvasPersistence() {
		if (!ready || applying) return
		// Zoom emits scale and viewport changes together. Persist their final
		// snapshot once after the interaction settles instead of fingerprinting
		// the full project for every intermediate coordinate.
		canvasPersistTimer.restart()
	}

	function restore() {
		var state = controller.workspaceState || {}
		// The parameter overview is an auxiliary window, not a restored app
		// window. Always start each workspace restore with it closed.
		parameterTableState.windowVisible = false
		canvasViewportState.fitCanvasViewActive = false
		applying = true
		var existingRuns = plotWorkspaceState.runs, restoredRuns = [], restoredLoadingIds = ({})
		if (state.plotRuns instanceof Array) {
			for (var i = 0; i < state.plotRuns.length && i < plotWorkspaceState.maximumRuns; i++) {
				var savedRun = state.plotRuns[i]
				var runId = savedRun.runId || "", reference = savedRun.resultReference || ""
				var existing = null
				for (var existingIndex = 0; existingIndex < existingRuns.length; existingIndex++) {
					if (existingRuns[existingIndex].runId === runId &&
						existingRuns[existingIndex].resultReference === reference) {
						existing = existingRuns[existingIndex]
						break
					}
				}
				if (existing) {
					restoredRuns.push(existing)
					if (plotWorkspaceState.loadingRunIds[runId]) restoredLoadingIds[runId] = true
				} else restoredRuns.push({runId: runId, sequence: savedRun.sequence || 0,
					mode: savedRun.mode || "", templateId: savedRun.templateId || "",
					resultReference: reference,
					available: !!savedRun.resultReference, loaded: false, result: {}})
			}
		}
		plotWorkspaceState.runs = restoredRuns
		plotWorkspaceState.loadingRunIds = restoredLoadingIds
		var rows = Number(state.rows), columns = Number(state.columns)
		if (state.rows !== undefined && isFinite(rows)) plotWorkspaceState.rows = Math.max(1, Math.min(6, rows))
		if (state.columns !== undefined && isFinite(columns)) plotWorkspaceState.columns = Math.max(1, Math.min(6, columns))
		if (state.tiles instanceof Array) {
			plotWorkspaceState.tileConfigurations = state.tiles
			if (Number(state.plotAssetLayoutVersion || 1) < 2) {
				var migratedTiles = plotWorkspaceState.tileConfigurations.slice(0)
				var assets = plotWorkspaceState.workspaceRunAssets()
				for (var ti = 0; ti < migratedTiles.length; ti++) {
					if (!migratedTiles[ti]) continue
					var migrated = {}, oldConfig = migratedTiles[ti]
					for (var oldKey in oldConfig) migrated[oldKey] = oldConfig[oldKey]
					for (var ri = 0; ri < 2; ri++) {
						var key = ri === 0 ? "run" : "compareRun"
						if (migrated[key] === undefined || Number(migrated[key]) < 0) continue
						var oldRunIndex = Number(migrated[key]), mapped = -1
						for (var ai = 0; ai < assets.length; ai++)
							if (assets[ai].runIndex === oldRunIndex && assets[ai].kind === "main") { mapped = ai; break }
						migrated[key] = mapped >= 0 ? mapped : (key === "compareRun" ? -1 : 0)
					}
					migratedTiles[ti] = migrated
				}
				plotWorkspaceState.tileConfigurations = migratedTiles
			}
		}
		if (state.syncX !== undefined) plotWorkspaceState.syncX = !!state.syncX
		if (state.maximizedTile !== undefined && isFinite(Number(state.maximizedTile)))
			plotWorkspaceState.maximizedTile = Math.max(-1, Math.min(plotWorkspaceState.rows * plotWorkspaceState.columns - 1, Number(state.maximizedTile)))
		if (state.leftPanelExpanded !== undefined) leftPanelExpanded = !!state.leftPanelExpanded
		if (state.rightPanelExpanded !== undefined) rightPanelExpanded = !!state.rightPanelExpanded
		if (state.resultsExpanded !== undefined) resultsExpanded = !!state.resultsExpanded
		if (state.parameterTableTabIndex !== undefined && isFinite(Number(state.parameterTableTabIndex)))
			parameterTableState.tabIndex = Math.max(0, Math.min(7, Number(state.parameterTableTabIndex)))
		Qt.callLater(function() {
			if (state.canvasScale !== undefined && isFinite(Number(state.canvasScale))) canvasViewportState.diagram.scaleFactor = Math.max(0.02, Math.min(2.0, Number(state.canvasScale)))
			if (state.canvasX !== undefined && isFinite(Number(state.canvasX))) canvasViewport.contentX = Math.max(0, Number(state.canvasX))
			if (state.canvasY !== undefined && isFinite(Number(state.canvasY))) canvasViewport.contentY = Math.max(0, Number(state.canvasY))
			stateRoot.applying = false
			stateRoot.ready = true
			if (plotWorkspaceState.workspaceVisible)
				plotWorkspaceState.requestVisibleWorkspaceRunSnapshots()
		})
	}
}
