import QtQuick

// Canvas layout requests and palette placement commands shared by the canvas
// toolbar, palette, and context menus.
QtObject {
	property var hostWindow
	property var controller
	property bool awaitingPaletteComponent: false

	function performAutoLayout() {
		requestTopologyLayout()
	}

	function requestTopologyLayout() {
		var h = hostWindow
		h.fitCanvasAfterLayout = h.diagramBuses().length > 0
		controller.autoLayoutAsync("", h.networkCanvas.sceneWidth,
			h.networkCanvas.sceneHeight)
		// Very large editable networks use a synchronous grid fallback.
		if (h.fitCanvasAfterLayout && !controller.layouting) {
			h.fitCanvasAfterLayout = false
			var fitGeneration = h.canvasViewInteractionGeneration
			Qt.callLater(function() {
				if (h.canvasViewInteractionGeneration === fitGeneration)
					h.fitCanvasView()
			})
		}
	}

	function finishPaletteDrop(kind) {
		var h = hostWindow
		var point = h.networkCanvas.mapFromItem(h.dragLayer, h.paletteDragX,
			h.paletteDragY)
		point.x += h.networkCanvas.viewOriginX
		point.y += h.networkCanvas.viewOriginY
		if (point.x < 0 || point.y < 0 || point.x > h.networkCanvas.sceneWidth ||
			point.y > h.networkCanvas.sceneHeight)
			return
		var newId = controller.createComponent(kind,
			point.x / h.networkCanvas.sceneWidth,
			point.y / h.networkCanvas.sceneHeight)
		selectCreatedComponent(kind, newId)
		if (!newId) controller.appendLog("Could not add the dropped " + kind + " block here.")
	}

	function beginPalettePlacementAtContext() {
		awaitingPaletteComponent = true
		hostWindow.leftPanelExpanded = true
		controller.appendLog("Choose a component in the library to place it at the selected canvas position.")
	}

	function finishPalettePlacementAtContext(kind) {
		var h = hostWindow
		var position = h.contextCanvasPosition
		awaitingPaletteComponent = false
		var newId = controller.createComponent(kind, position.x, position.y)
		selectCreatedComponent(kind, newId)
		if (!newId) controller.appendLog("Could not add the selected " + kind + " block here.")
		return newId
	}

	function selectCreatedComponent(kind, newId) {
		if (newId && kind !== "bus") {
			hostWindow.selectedComponentId = newId
			hostWindow.selectedComponentKind = kind
			hostWindow.selectedBusId = ""
			hostWindow.selectedName = kind + " · " + newId
		}
	}
}
