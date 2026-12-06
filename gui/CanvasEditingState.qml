import QtQuick

// Canvas layout requests and palette placement commands shared by the canvas
// toolbar, palette, and context menus.
QtObject {
	property var controller
	property var networkCanvas
	property var canvasScene
	property var largeNetworkHitArea
	property var selectionState
	property var viewportState
	property var projectWorkspaceState
	property var dragLayer
	property real paletteDragX: 0
	property real paletteDragY: 0
	property point contextCanvasPosition: Qt.point(0.5, 0.5)
	property var diagramBusesSnapshot: []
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
		networkCanvas.requestPaint()
	}

	function largeNetworkScenePoint(x, y) {
		var point = largeNetworkHitArea.mapToItem(canvasScene, x, y)
		return {x: point.x, y: point.y}
	}

	function largeNetworkMovableAt(x, y) {
		var point = largeNetworkScenePoint(x, y)
		var nearest = selectionState.nearestLargeComponentAtScenePoint(point.x, point.y, 64)
		if (nearest)
			return {kind: "component", componentKind: nearest.kind, id: nearest.id, x: nearest.x, y: nearest.y}
		nearest = selectionState.nearestLargeBusAtScenePoint(point.x, point.y, 76)
		return nearest
			? {kind: "bus", componentKind: "", id: nearest.id, x: nearest.x, y: nearest.y} : null
	}

	function normalizedCanvasCenter(item) {
		var center = canvasScene.mapFromItem(item, item.width / 2, item.height / 2)
		return {x: center.x / Math.max(1, networkCanvas.sceneWidth),
			y: center.y / Math.max(1, networkCanvas.sceneHeight)}
	}

	function finishDraggedBlock() {
		dragPreview = null
		dragCommitInProgress = true
		networkCanvas.requestPaint()
	}

	function performAutoLayout() {
		requestTopologyLayout()
	}

	function requestTopologyLayout() {
		viewportState.fitCanvasAfterLayout = diagramBusesSnapshot.length > 0
		controller.autoLayoutAsync("", networkCanvas.sceneWidth,
			networkCanvas.sceneHeight)
		// Very large editable networks use a synchronous grid fallback.
		if (viewportState.fitCanvasAfterLayout && !controller.layouting) {
			viewportState.fitCanvasAfterLayout = false
			var fitGeneration = viewportState.interactionGeneration
			Qt.callLater(function() {
				if (viewportState.interactionGeneration === fitGeneration)
					viewportState.fitCanvasView()
			})
		}
	}

	function finishPaletteDrop(kind) {
		var point = networkCanvas.mapFromItem(dragLayer, paletteDragX,
			paletteDragY)
		point.x += networkCanvas.viewOriginX
		point.y += networkCanvas.viewOriginY
		if (point.x < 0 || point.y < 0 || point.x > networkCanvas.sceneWidth ||
			point.y > networkCanvas.sceneHeight)
			return
		var newId = controller.createComponent(kind,
			point.x / networkCanvas.sceneWidth,
			point.y / networkCanvas.sceneHeight)
		selectCreatedComponent(kind, newId)
		if (!newId) controller.appendLog("Could not add the dropped " + kind + " block here.")
	}

	function beginPalettePlacementAtContext() {
		awaitingPaletteComponent = true
		projectWorkspaceState.leftPanelExpanded = true
		controller.appendLog("Choose a component in the library to place it at the selected canvas position.")
	}

	function finishPalettePlacementAtContext(kind) {
		var position = contextCanvasPosition
		awaitingPaletteComponent = false
		var newId = controller.createComponent(kind, position.x, position.y)
		selectCreatedComponent(kind, newId)
		if (!newId) controller.appendLog("Could not add the selected " + kind + " block here.")
		return newId
	}

	function selectCreatedComponent(kind, newId) {
		if (newId && kind !== "bus") {
			selectionState.selectedComponentId = newId
			selectionState.selectedComponentKind = kind
			selectionState.selectedBusId = ""
			selectionState.selectedName = kind + " · " + newId
		}
	}
}
