import QtQuick

// Projects persist the user's GUI workspace alongside the model. Keep the
// snapshot format and its migration/restore rules together so Main.qml only
// coordinates lifecycle events.
QtObject {
	property var hostWindow
	property var controller

	function currentState() {
		var h = hostWindow
		var savedRuns = []
		for (var i = 0; i < h.plotRuns.length; i++) {
			var run = h.plotRuns[i]
			savedRuns.push({runId: run.runId, sequence: run.sequence, mode: run.mode,
				templateId: run.templateId, resultReference: run.resultReference || ""})
		}
		return {rows: h.plotWorkspaceRows, columns: h.plotWorkspaceColumns,
			tiles: h.plotTileConfigurations, syncX: h.plotWorkspaceSyncX,
			plotAssetLayoutVersion: 2,
			plotRuns: savedRuns,
			maximizedTile: h.plotWorkspaceMaximizedTile,
			leftPanelExpanded: h.leftPanelExpanded, rightPanelExpanded: h.rightPanelExpanded,
			resultsExpanded: h.resultsExpanded,
			parameterTableExpanded: h.parameterTableExpanded,
			parameterTableTabIndex: h.parameterTableTabIndex,
			canvasScale: h.networkCanvas.scaleFactor,
			canvasX: h.canvasViewport.contentX, canvasY: h.canvasViewport.contentY}
	}

	function restore() {
		var h = hostWindow
		var state = controller.workspaceState || {}
		// The parameter overview is an auxiliary window, not a restored app
		// window. Always start each workspace restore with it closed.
		h.parameterTableExpanded = false
		h.fitCanvasViewActive = false
		h.applyingWorkspaceState = true
		var existingRuns = h.plotRuns, restoredRuns = [], restoredLoadingIds = ({})
		if (state.plotRuns instanceof Array) {
			for (var i = 0; i < state.plotRuns.length && i < h.maximumArchivedPlotRuns; i++) {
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
					if (h.loadingPlotRunIds[runId]) restoredLoadingIds[runId] = true
				} else restoredRuns.push({runId: runId, sequence: savedRun.sequence || 0,
					mode: savedRun.mode || "", templateId: savedRun.templateId || "",
					resultReference: reference,
					available: !!savedRun.resultReference, loaded: false, result: {}})
			}
		}
		h.plotRuns = restoredRuns
		h.loadingPlotRunIds = restoredLoadingIds
		var rows = Number(state.rows), columns = Number(state.columns)
		if (state.rows !== undefined && isFinite(rows)) h.plotWorkspaceRows = Math.max(1, Math.min(6, rows))
		if (state.columns !== undefined && isFinite(columns)) h.plotWorkspaceColumns = Math.max(1, Math.min(6, columns))
		if (state.tiles instanceof Array) {
			h.plotTileConfigurations = state.tiles
			if (Number(state.plotAssetLayoutVersion || 1) < 2) {
				var migratedTiles = h.plotTileConfigurations.slice(0)
				var assets = h.workspaceRunAssets()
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
				h.plotTileConfigurations = migratedTiles
			}
		}
		if (state.syncX !== undefined) h.plotWorkspaceSyncX = !!state.syncX
		if (state.maximizedTile !== undefined && isFinite(Number(state.maximizedTile)))
			h.plotWorkspaceMaximizedTile = Math.max(-1, Math.min(h.plotWorkspaceRows * h.plotWorkspaceColumns - 1, Number(state.maximizedTile)))
		if (state.leftPanelExpanded !== undefined) h.leftPanelExpanded = !!state.leftPanelExpanded
		if (state.rightPanelExpanded !== undefined) h.rightPanelExpanded = !!state.rightPanelExpanded
		if (state.resultsExpanded !== undefined) h.resultsExpanded = !!state.resultsExpanded
		if (state.parameterTableTabIndex !== undefined && isFinite(Number(state.parameterTableTabIndex)))
			h.parameterTableTabIndex = Math.max(0, Math.min(7, Number(state.parameterTableTabIndex)))
		Qt.callLater(function() {
			if (state.canvasScale !== undefined && isFinite(Number(state.canvasScale))) h.networkCanvas.scaleFactor = Math.max(0.02, Math.min(2.0, Number(state.canvasScale)))
			if (state.canvasX !== undefined && isFinite(Number(state.canvasX))) h.canvasViewport.contentX = Math.max(0, Number(state.canvasX))
			if (state.canvasY !== undefined && isFinite(Number(state.canvasY))) h.canvasViewport.contentY = Math.max(0, Number(state.canvasY))
			h.applyingWorkspaceState = false
			h.workspaceStateReady = true
			if (h.plotWorkspaceVisible)
				h.requestVisibleWorkspaceRunSnapshots()
		})
	}
}
