import QtQuick
import QtQuick.Controls

QtObject {
	property var hostWindow
	property var controller

	function clearSelection() {
		hostWindow.selectedBusId = ""
		hostWindow.selectedComponentId = ""
		hostWindow.selectedComponentKind = ""
		hostWindow.selectedName = ""
		hostWindow.selectedType = ""
		hostWindow.networkCanvas.requestPaint()
	}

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

	function clearMissingSelection() {
		var changed = false
		if (hostWindow.selectedBusId) {
			var buses = hostWindow.diagramBuses(), busFound = false
			for (var i = 0; i < buses.length; i++) {
				if (buses[i].id === hostWindow.selectedBusId) { busFound = true; break }
			}
			if (!busFound) {
				hostWindow.selectedBusId = ""
				hostWindow.selectedName = ""
				hostWindow.selectedType = ""
				changed = true
			}
		}
		if (hostWindow.selectedComponentId) {
			var blocks = hostWindow.componentBlocks(), componentFound = false
			for (var j = 0; j < blocks.length; j++) {
				if (blocks[j].id === hostWindow.selectedComponentId) { componentFound = true; break }
			}
			if (!componentFound) {
				hostWindow.selectedComponentId = ""
				hostWindow.selectedComponentKind = ""
				hostWindow.selectedName = ""
				hostWindow.selectedType = ""
				changed = true
			}
		}
		if (changed) hostWindow.networkCanvas.requestPaint()
		return changed
	}

	function findCanvasComponent(query) {
		var needle = String(query || "").trim().toLowerCase()
		if (!needle) return false
		var buses = hostWindow.diagramBuses()
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			if (String(bus.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(bus.name || "").toLowerCase().indexOf(needle) >= 0) {
				selectNode(bus.id, bus.name || bus.id)
				hostWindow.centerCanvasPoint(Number(bus.x), Number(bus.y))
				hostWindow.networkCanvas.requestPaint()
				return true
			}
		}
		var blocks = hostWindow.componentBlocks()
		for (var j = 0; j < blocks.length; j++) {
			var block = blocks[j]
			if (String(block.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.title || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.kind || "").toLowerCase().indexOf(needle) >= 0) {
				selectComponent(block)
				hostWindow.centerCanvasPoint(Number(block.x), Number(block.y))
				hostWindow.networkCanvas.requestPaint()
				return true
			}
		}
		controller.appendLog("No bus or component matches ‘" + query + "’.")
		return false
	}

	function selectNearestLargeBus(x, y) {
		var canvas = hostWindow.networkCanvas
		var scale = Math.max(0.01, canvas.scaleFactor)
		x = canvas.viewOriginX + x / scale
		y = canvas.viewOriginY + y / scale
		var blocks = hostWindow.componentBlocks(), nearestBlock = null, nearestBlockDistance = Infinity
		for (var ci = 0; ci < blocks.length; ci++) {
			var block = blocks[ci]
			var cdx = block.x * canvas.sceneWidth - x
			var cdy = block.y * canvas.sceneHeight - y
			var distance = cdx * cdx + cdy * cdy
			if (distance < nearestBlockDistance) { nearestBlock = block; nearestBlockDistance = distance }
		}
		// Canvas blocks are 88×50 scene pixels. Select them before the wider bus
		// hit area so benchmark components can expose their parameters too.
		if (nearestBlock && nearestBlockDistance <= 48 * 48) {
			selectComponent(nearestBlock)
			return
		}
		var buses = hostWindow.networkConfiguration.buses || [], best = null, bestDistance = Infinity
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			var dx = bus.x * canvas.sceneWidth - x
			var dy = bus.y * canvas.sceneHeight - y
			var distance = dx * dx + dy * dy
			if (distance < bestDistance) { best = bus; bestDistance = distance }
		}
		if (best) selectNode(best.id, best.name || best.id)
	}

	function nearestLargeComponent(x, y) {
		var canvas = hostWindow.networkCanvas
		var scale = Math.max(0.01, canvas.scaleFactor)
		x = canvas.viewOriginX + x / scale
		y = canvas.viewOriginY + y / scale
		var blocks = hostWindow.componentBlocks(), nearest = null, nearestDistance = Infinity
		for (var i = 0; i < blocks.length; i++) {
			var block = blocks[i]
			var dx = block.x * canvas.sceneWidth - x
			var dy = block.y * canvas.sceneHeight - y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = block; nearestDistance = distance }
		}
		return nearest && nearestDistance <= 48 * 48 ? nearest : null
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
