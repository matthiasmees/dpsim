import QtQuick

// Canvas layout requests and palette placement commands shared by the canvas
// toolbar, palette, and context menus.
QtObject {
	property var hostWindow
	property var controller
	property bool awaitingPaletteComponent: false
	property var dragPreview: null
	property bool dragCommitInProgress: false

	function applyDragPreview(items, kind) {
		var preview = dragPreview
		if (!preview || preview.kind !== kind) return items
		var previewIndex = -1
		for (var i = 0; i < items.length; i++) {
			if (items[i].id === preview.id) {
				previewIndex = i
				break
			}
		}
		if (previewIndex < 0) return items

		// A pointer move repaints the whole canvas. Preserve untouched model
		// objects and copy only the item whose position is being previewed.
		var result = items.slice(0)
		var source = items[previewIndex], copy = {}
		for (var key in source) copy[key] = source[key]
		copy.x = preview.x
		copy.y = preview.y
		result[previewIndex] = copy
		return result
	}

	function previewDraggedBlock(kind, id, x, y) {
		if (dragCommitInProgress) return
		dragPreview = {kind: kind, id: id, x: x, y: y}
		hostWindow.networkCanvas.requestPaint()
	}

	function largeNetworkScenePoint(x, y) {
		var h = hostWindow
		var point = h.largeNetworkHitArea.mapToItem(h.canvasScene, x, y)
		return {x: point.x, y: point.y}
	}

	function largeNetworkMovableAt(x, y) {
		var h = hostWindow
		var point = largeNetworkScenePoint(x, y)
		var blocks = h.componentBlocks(), nearest = null, nearestDistance = Infinity
		for (var i = 0; i < blocks.length; i++) {
			var block = blocks[i]
			var dx = block.x * h.networkCanvas.sceneWidth - point.x
			var dy = block.y * h.networkCanvas.sceneHeight - point.y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = block; nearestDistance = distance }
		}
		if (nearest && nearestDistance <= 64 * 64)
			return {kind: "component", componentKind: nearest.kind, id: nearest.id, x: nearest.x, y: nearest.y}
		var buses = h.diagramBuses()
		nearest = null; nearestDistance = Infinity
		for (var j = 0; j < buses.length; j++) {
			var bus = buses[j]
			var bx = bus.x * h.networkCanvas.sceneWidth - point.x
			var by = bus.y * h.networkCanvas.sceneHeight - point.y
			var busDistance = bx * bx + by * by
			if (busDistance < nearestDistance) { nearest = bus; nearestDistance = busDistance }
		}
		return nearest && nearestDistance <= 76 * 76
			? {kind: "bus", componentKind: "", id: nearest.id, x: nearest.x, y: nearest.y} : null
	}

	function normalizedCanvasCenter(item) {
		var h = hostWindow
		var center = h.canvasScene.mapFromItem(item, item.width / 2, item.height / 2)
		return {x: center.x / Math.max(1, h.networkCanvas.sceneWidth),
			y: center.y / Math.max(1, h.networkCanvas.sceneHeight)}
	}

	function finishDraggedBlock() {
		dragPreview = null
		dragCommitInProgress = true
		hostWindow.networkCanvas.requestPaint()
	}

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
