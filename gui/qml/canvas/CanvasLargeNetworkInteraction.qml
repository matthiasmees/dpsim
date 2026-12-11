import QtQuick

MouseArea {
	property var controller
	property var selectionState
	property var editingState
	property var connectionState
	property var contextMenus
	property var networkCanvas
	property bool largeNetworkView: false
	property var dragTarget: null
	property real dragPointerX: 0
	property real dragPointerY: 0
	property bool dragMoved: false
	property bool suppressClick: false

	objectName: "largeNetworkHitArea"
	x: networkCanvas.x
	y: networkCanvas.y
	width: networkCanvas.width
	height: networkCanvas.height
	scale: 1 / Math.max(0.01, networkCanvas.scaleFactor)
	transformOrigin: Item.TopLeft
	visible: largeNetworkView
	z: 4
	acceptedButtons: Qt.LeftButton | Qt.RightButton
	preventStealing: true
	cursorShape: dragTarget ? Qt.ClosedHandCursor : Qt.OpenHandCursor

	onPressed: function(mouse) {
		suppressClick = false
		dragMoved = false
		dragTarget = mouse.button === Qt.LeftButton
			? editingState.largeNetworkMovableAt(mouse.x, mouse.y) : null
		var pointer = editingState.largeNetworkScenePoint(mouse.x, mouse.y)
		dragPointerX = pointer.x
		dragPointerY = pointer.y
	}

	onPositionChanged: function(mouse) {
		if (!pressed || !dragTarget) return
		var pointer = editingState.largeNetworkScenePoint(mouse.x, mouse.y)
		var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
		if (!dragMoved && dx * dx + dy * dy < 25) return
		dragMoved = true
		var nx = dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)
		var ny = dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)
		editingState.previewDraggedBlock(dragTarget.kind, dragTarget.id, nx, ny)
	}

	onReleased: function(mouse) {
		if (dragTarget && dragMoved) {
			var pointer = editingState.largeNetworkScenePoint(mouse.x, mouse.y)
			var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
			var nx = Math.max(0, Math.min(1, dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)))
			var ny = Math.max(0, Math.min(1, dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)))
			if (dragTarget.kind === "component")
				controller.moveComponent(dragTarget.componentKind, dragTarget.id, nx, ny)
			else controller.moveBus(dragTarget.id, nx, ny)
			editingState.finishDraggedBlock()
			suppressClick = true
		}
		dragTarget = null
	}

	onCanceled: {
		dragTarget = null
		dragMoved = false
		editingState.finishDraggedBlock()
	}

	onClicked: function(mouse) {
		if (suppressClick) { suppressClick = false; return }
		if (mouse.button === Qt.RightButton) {
			var point = editingState.largeNetworkScenePoint(mouse.x, mouse.y)
			var target = selectionState.contextTargetAtScenePoint(point.x, point.y)
			if (target && target.kind === "component")
				contextMenus.openComponentContextMenu(target.item, this, mouse.x, mouse.y)
			else if (target && target.kind === "bus")
				contextMenus.openBusContextMenu(target.item.id, target.item.name || target.item.id,
					this, mouse.x, mouse.y)
			else
				contextMenus.openCanvasContextMenu(this, mouse.x, mouse.y)
			return
		}
		if (!connectionState.handleLargeNetworkClick(mouse.x, mouse.y)) {
			var component = selectionState.nearestLargeComponent(mouse.x, mouse.y)
			if (component) selectionState.selectComponent(component)
			else selectionState.selectNearestLargeBus(mouse.x, mouse.y)
		}
	}
}
