import QtQuick

// Owns canvas fitting, zoom, and automatic-fit cancellation state while the
// host window provides the shared canvas and viewport objects.
QtObject {
	id: viewportState
	property var hostWindow
	property bool fitCanvasAfterLayout: false
	property bool fitCanvasViewActive: false
	property int interactionGeneration: 0
	property Timer fitTimer: Timer {
		interval: 100
		repeat: false
		onTriggered: viewportState.applyCanvasViewFit()
	}

	function centerCanvasPoint(x, y) {
		var h = hostWindow
		var targetX = h.canvasScene.x + x * h.networkCanvas.sceneWidth * h.networkCanvas.scaleFactor
		var targetY = h.canvasScene.y + y * h.networkCanvas.sceneHeight * h.networkCanvas.scaleFactor
		h.canvasViewport.contentX = Math.max(0, Math.min(h.canvasViewport.contentWidth - h.canvasViewport.width,
			targetX - h.canvasViewport.width / 2))
		h.canvasViewport.contentY = Math.max(0, Math.min(h.canvasViewport.contentHeight - h.canvasViewport.height,
			targetY - h.canvasViewport.height / 2))
	}

	function zoomCanvas(factor) {
		var h = hostWindow
		// The initial-fit content-size handlers must not recenter on this scale
		// change; restore the point under the viewport center after zooming.
		cancelCanvasAutoFit()
		var oldScale = Math.max(0.01, h.networkCanvas.scaleFactor)
		var centerX = (h.canvasViewport.contentX + h.canvasViewport.width / 2 - h.canvasScene.x) / oldScale
		var centerY = (h.canvasViewport.contentY + h.canvasViewport.height / 2 - h.canvasScene.y) / oldScale
		h.networkCanvas.scaleFactor = Math.max(0.02, Math.min(2.0, oldScale * factor))
		Qt.callLater(function() {
			viewportState.centerCanvasPoint(centerX / Math.max(1, h.networkCanvas.sceneWidth),
				centerY / Math.max(1, h.networkCanvas.sceneHeight))
		})
	}

	function fitCanvasView() { fitTimer.restart() }

	function cancelCanvasAutoFit() {
		interactionGeneration += 1
		fitCanvasAfterLayout = false
		fitCanvasViewActive = false
		fitTimer.stop()
	}

	function applyCanvasViewFit() {
		var h = hostWindow
		h.applyingWorkspaceState = true
		fitCanvasViewActive = h.diagramBuses().length > 0
		var safeWidth = Math.max(120, h.canvasViewport.width - 24)
		var safeHeight = Math.max(120, h.canvasViewport.height - 24)
		var fitScale = Math.min(safeWidth / h.diagram.layoutWidth,
			safeHeight / h.diagram.layoutHeight)
		if (h.largeNetworkView()) {
			// Preserve a readable glyph floor on large cases; users can zoom in.
			h.networkCanvas.scaleFactor = Math.max(0.05, Math.min(0.5, fitScale))
		} else {
			h.networkCanvas.scaleFactor = Math.max(0.05, Math.min(0.9, fitScale))
		}
		centerFittedCanvasViewport()
		Qt.callLater(function() { viewportState.centerFittedCanvasViewport() })
	}

	function centerFittedCanvasViewport() {
		var h = hostWindow
		if (!fitCanvasViewActive) return
		h.applyingWorkspaceState = true
		h.canvasViewport.contentX = Math.max(0,
			(h.canvasViewport.contentWidth - h.canvasViewport.width) / 2)
		h.canvasViewport.contentY = Math.max(0,
			(h.canvasViewport.contentHeight - h.canvasViewport.height) / 2)
		h.applyingWorkspaceState = false
		h.persistProjectWorkspaceState()
	}

}
