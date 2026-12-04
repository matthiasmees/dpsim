import QtQuick
import QtQuick.Controls

QtObject {
	property var hostWindow
	property var controller

	function selectNode(busId, name) {
		hostWindow.selectedComponentId = ""
		hostWindow.selectedComponentKind = ""
		hostWindow.selectedBusId = busId
		hostWindow.selectedName = name
		hostWindow.selectedType = "Bus"
		hostWindow.networkCanvas.requestPaint()
	}

	function lineChoices() {
		var blocks = hostWindow.componentBlocks(), choices = []
		for (var i = 0; i < blocks.length; i++)
			if (blocks[i].kind === "line")
				choices.push({id: blocks[i].id, label: blocks[i].title + " · " + blocks[i].id})
		return choices
	}

	function selectComponent(block) {
		hostWindow.selectedComponentId = block.id
		hostWindow.selectedComponentKind = block.kind
		hostWindow.selectedBusId = ""
		hostWindow.selectedName = block.title + " · " + block.id
		hostWindow.selectedType = block.kind
	}

	function textEditorHasFocus() {
		var focused = hostWindow.activeFocusItem
		while (focused) {
			if (focused instanceof TextField || focused instanceof TextArea ||
				focused instanceof TextEdit || focused instanceof TextInput ||
				focused instanceof SpinBox ||
				focused instanceof ComboBox)
				return true
			focused = focused.parent
		}
		return false
	}

	function selectedComponentBlock() {
		if (!hostWindow.selectedComponentId) return null
		var blocks = hostWindow.componentBlocks()
		for (var i = 0; i < blocks.length; ++i)
			if (blocks[i].id === hostWindow.selectedComponentId) return blocks[i]
		return null
	}

	function canCopySelectedComponent() {
		var block = selectedComponentBlock()
		return !textEditorHasFocus() && block && block.emt3
	}

	function copySelectedComponent() {
		if (!canCopySelectedComponent()) return false
		hostWindow.copiedComponentId = hostWindow.selectedComponentId
		return true
	}

	function duplicateSelectedComponent() {
		var block = selectedComponentBlock()
		if (textEditorHasFocus() || !block || !block.emt3) return ""
		var copyId = controller.duplicateComponent(block.id,
			block.x + 0.045, block.y + 0.045)
		if (!copyId) return ""
		var blocks = hostWindow.componentBlocks()
		for (var i = 0; i < blocks.length; ++i)
			if (blocks[i].id === copyId) { selectComponent(blocks[i]); break }
		return copyId
	}

	function canRotateSelectedComponent() {
		var block = selectedComponentBlock()
		return !textEditorHasFocus() && block && block.rotationSupported === true
	}

	function rotateSelectedComponent() {
		if (!canRotateSelectedComponent()) return false
		controller.rotateComponent(hostWindow.selectedComponentId)
		return true
	}

	function pasteCopiedComponentAtViewCenter() {
		if (textEditorHasFocus() || !hostWindow.copiedComponentId) return ""
		var center = hostWindow.canvasScene.mapFromItem(hostWindow.canvasViewport,
			hostWindow.canvasViewport.width / 2, hostWindow.canvasViewport.height / 2)
		return hostWindow.pasteCopiedComponentAt(
			center.x / Math.max(1, hostWindow.networkCanvas.sceneWidth),
			center.y / Math.max(1, hostWindow.networkCanvas.sceneHeight))
	}

	function pasteCopiedComponentAt(x, y) {
		var h = hostWindow
		if (!h.copiedComponentId) return ""
		var newId = controller.duplicateComponent(h.copiedComponentId, x, y)
		if (!newId) {
			controller.appendLog("Could not paste the copied component here.")
			return ""
		}
		var blocks = h.componentBlocks()
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === newId) {
				selectComponent(blocks[i])
				break
			}
		}
		return newId
	}

	function removeContextComponent() {
		var h = hostWindow
		if (!h.contextComponent || !h.contextComponent.removable) return false
		var id = h.contextComponent.id
		controller.deleteComponent(h.contextComponent.kind, id)
		if (h.selectedComponentId === id) {
			h.selectedComponentId = ""
			h.selectedComponentKind = ""
			h.selectedName = ""
			h.selectedType = ""
		}
		h.contextComponent = null
		return true
	}

	function canDeleteSelectedComponent() {
		if (!hostWindow.selectedComponentId) return false
		var blocks = hostWindow.componentBlocks(), removable = false
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === hostWindow.selectedComponentId) {
				removable = !!blocks[i].removable
				break
			}
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedComponent() {
		if (!canDeleteSelectedComponent()) return false
		controller.deleteComponent(hostWindow.selectedComponentKind, hostWindow.selectedComponentId)
		hostWindow.selectedComponentId = ""
		hostWindow.selectedComponentKind = ""
		hostWindow.selectedName = ""
		hostWindow.selectedType = ""
		hostWindow.contextComponent = null
		return true
	}

	function canDeleteSelectedBus() {
		if (!hostWindow.selectedBusId || hostWindow.isGenericCxxExample()) return false
		var config = hostWindow.networkConfiguration
		var buses = controller.templateId === "ieee9-pf" ? (config.extraBuses || []) : (config.buses || [])
		var removable = false
		for (var i = 0; i < buses.length; i++) {
			if (buses[i].id !== hostWindow.selectedBusId) continue
			if (controller.templateId === "ieee9-pf")
				removable = i === buses.length - 1
			else
				removable = controller.templateId === "emt3-canvas"
					? buses.length > 2
					: buses.length > 2 && hostWindow.selectedBusId !== config.sourceBus
			break
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedBus() {
		if (!canDeleteSelectedBus()) return false
		controller.deleteComponent("bus", hostWindow.selectedBusId)
		hostWindow.selectedBusId = ""
		hostWindow.selectedName = ""
		hostWindow.selectedType = ""
		return true
	}

}
