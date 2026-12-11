import QtQuick

// Owns canvas fitting, zoom, and automatic-fit cancellation state over explicit
// canvas, diagram, and project-workspace dependencies.
QtObject {
	id: viewportState
	property var canvasScene
	property var networkCanvas
	property var canvasViewport
	property var diagram
	property var diagramBusesSnapshot: []
	property var projectWorkspaceState
	property bool fitCanvasAfterLayout: false
	property bool fitCanvasViewActive: false
	property int interactionGeneration: 0
	property Timer fitTimer: Timer {
		interval: 100
		repeat: false
		onTriggered: viewportState.applyCanvasViewFit()
	}

	function centerCanvasPoint(x, y) {
		var targetX = canvasScene.x + x * networkCanvas.sceneWidth * diagram.scaleFactor
		var targetY = canvasScene.y + y * networkCanvas.sceneHeight * diagram.scaleFactor
		canvasViewport.contentX = Math.max(0, Math.min(canvasViewport.contentWidth - canvasViewport.width,
			targetX - canvasViewport.width / 2))
		canvasViewport.contentY = Math.max(0, Math.min(canvasViewport.contentHeight - canvasViewport.height,
			targetY - canvasViewport.height / 2))
	}

	function zoomCanvas(factor) {
		// The initial-fit content-size handlers must not recenter on this scale
		// change; restore the point under the viewport center after zooming.
		cancelCanvasAutoFit()
		var oldScale = Math.max(0.01, diagram.scaleFactor)
		var centerPoint = canvasViewport.mapToItem(
			canvasScene, Qt.point(canvasViewport.width / 2, canvasViewport.height / 2))
		diagram.scaleFactor = Math.max(0.02, Math.min(2.0, oldScale * factor))
		Qt.callLater(function() {
			var mappedCenter = canvasScene.mapToItem(canvasViewport, centerPoint)
			canvasViewport.contentX = Math.max(0, Math.min(
				canvasViewport.contentWidth - canvasViewport.width,
				canvasViewport.contentX + mappedCenter.x - canvasViewport.width / 2))
			canvasViewport.contentY = Math.max(0, Math.min(
				canvasViewport.contentHeight - canvasViewport.height,
				canvasViewport.contentY + mappedCenter.y - canvasViewport.height / 2))
		})
	}

	function resetCanvasZoom() {
		diagram.scaleFactor = 1.0
		canvasViewport.contentX = 0
		canvasViewport.contentY = 0
	}

	function fitCanvasView() { fitTimer.restart() }

	function cancelCanvasAutoFit() {
		interactionGeneration += 1
		fitCanvasAfterLayout = false
		fitCanvasViewActive = false
		fitTimer.stop()
	}

	function applyCanvasViewFit() {
		projectWorkspaceState.applying = true
		fitCanvasViewActive = diagramBusesSnapshot.length > 0
		var safeWidth = Math.max(120, canvasViewport.width - 24)
		var safeHeight = Math.max(120, canvasViewport.height - 24)
		var fitScale = Math.min(safeWidth / diagram.layoutWidth,
			safeHeight / diagram.layoutHeight)
		// Auto layout must fit the entire model, including IEEE 39/118. Keep a
		// useful upper bound while allowing large canvases to zoom out enough.
		diagram.scaleFactor = Math.max(0.02, Math.min(0.9, fitScale))
		centerFittedCanvasViewport()
		Qt.callLater(function() { viewportState.centerFittedCanvasViewport() })
	}

	function centerFittedCanvasViewport() {
		if (!fitCanvasViewActive) return
		projectWorkspaceState.applying = true
		canvasViewport.contentX = Math.max(0,
			(canvasViewport.contentWidth - canvasViewport.width) / 2)
		canvasViewport.contentY = Math.max(0,
			(canvasViewport.contentHeight - canvasViewport.height) / 2)
		projectWorkspaceState.applying = false
		projectWorkspaceState.persist()
	}

}
