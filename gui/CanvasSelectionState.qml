import QtQuick
import QtQuick.Controls

QtObject {
	property var controller
	property var networkCanvas
	property var canvasViewport
	property var canvasScene
	property var viewportState
	property var networkConfiguration
	property var componentBlocksSnapshot: []
	property var diagramBusesSnapshot: []
	property var activeFocusItem
	property bool genericCxxExample: false
	property var contextComponent: null
	property string contextBusId: ""
	property string selectedName: ""
	property string selectedType: ""
	property string selectedBusId: ""
	property string selectedComponentId: ""
	property string selectedComponentKind: ""
	property string copiedComponentId: ""
	property var largeNetworkSpatialIndex: null
	readonly property int spatialCellSize: 128

	function spatialBuckets(items, sceneWidth, sceneHeight) {
		var buckets = Object.create(null), cellSize = spatialCellSize
		for (var i = 0; i < items.length; i++) {
			var item = items[i]
			var x = Number(item.x) * sceneWidth, y = Number(item.y) * sceneHeight
			var column = Math.floor(x / cellSize), row = Math.floor(y / cellSize)
			var key = column + "," + row
			if (!buckets[key]) buckets[key] = []
			buckets[key].push({item:item, index:i, x:x, y:y})
		}
		return buckets
	}

	function currentLargeNetworkSpatialIndex() {
		var canvas = networkCanvas
		var configuration = networkConfiguration
		var buses = diagramBusesSnapshot
		var blocks = componentBlocksSnapshot
		var cached = largeNetworkSpatialIndex
		if (cached && cached.configuration === configuration &&
			cached.blocks === blocks &&
			cached.width === canvas.sceneWidth && cached.height === canvas.sceneHeight)
			return cached
		cached = {configuration:configuration, blocks:blocks,
			width:canvas.sceneWidth,
			height:canvas.sceneHeight,
			busBuckets:spatialBuckets(buses, canvas.sceneWidth, canvas.sceneHeight),
			blockBuckets:spatialBuckets(blocks, canvas.sceneWidth, canvas.sceneHeight)}
		largeNetworkSpatialIndex = cached
		return cached
	}

	function nearestSpatialItem(buckets, x, y, radius) {
		var cellSize = spatialCellSize
		var minColumn = Math.floor((x - radius) / cellSize)
		var maxColumn = Math.floor((x + radius) / cellSize)
		var minRow = Math.floor((y - radius) / cellSize)
		var maxRow = Math.floor((y + radius) / cellSize)
		var best = null, bestDistance = radius * radius, bestIndex = Infinity
		for (var column = minColumn; column <= maxColumn; column++) {
			for (var row = minRow; row <= maxRow; row++) {
				var entries = buckets[column + "," + row] || []
				for (var i = 0; i < entries.length; i++) {
					var entry = entries[i]
					var dx = entry.x - x, dy = entry.y - y
					var distance = dx * dx + dy * dy
					if (distance < bestDistance ||
						(distance === bestDistance && entry.index < bestIndex)) {
						best = entry.item
						bestDistance = distance
						bestIndex = entry.index
					}
				}
			}
		}
		return best
	}

	function nearestLargeComponentAtScenePoint(x, y, radius) {
		var index = currentLargeNetworkSpatialIndex()
		return nearestSpatialItem(index.blockBuckets, x, y, radius)
	}

	function nearestLargeBusAtScenePoint(x, y, radius) {
		var index = currentLargeNetworkSpatialIndex()
		return nearestSpatialItem(index.busBuckets, x, y, radius)
	}

	function clearSelection() {
		selectedBusId = ""
		selectedComponentId = ""
		selectedComponentKind = ""
		selectedName = ""
		selectedType = ""
		networkCanvas.requestPaint()
	}

	function selectNode(busId, name) {
		networkCanvas.forceActiveFocus()
		selectedComponentId = ""
		selectedComponentKind = ""
		selectedBusId = busId
		selectedName = name
		selectedType = "Bus"
		networkCanvas.requestPaint()
	}

	function lineChoices() {
		var blocks = componentBlocksSnapshot, choices = []
		for (var i = 0; i < blocks.length; i++)
			if (blocks[i].kind === "line")
				choices.push({id: blocks[i].id, label: blocks[i].title + " · " + blocks[i].id})
		return choices
	}

	function selectComponent(block) {
		networkCanvas.forceActiveFocus()
		selectedComponentId = block.id
		selectedComponentKind = block.kind
		selectedBusId = ""
		selectedName = block.title + " · " + block.id
		selectedType = block.kind
	}

	function clearMissingSelection() {
		var changed = false
		if (selectedBusId) {
			var buses = diagramBusesSnapshot, busFound = false
			for (var i = 0; i < buses.length; i++) {
				if (buses[i].id === selectedBusId) { busFound = true; break }
			}
			if (!busFound) {
				selectedBusId = ""
				selectedName = ""
				selectedType = ""
				changed = true
			}
		}
		if (selectedComponentId) {
			var blocks = componentBlocksSnapshot, componentFound = false
			for (var j = 0; j < blocks.length; j++) {
				if (blocks[j].id === selectedComponentId) { componentFound = true; break }
			}
			if (!componentFound) {
				selectedComponentId = ""
				selectedComponentKind = ""
				selectedName = ""
				selectedType = ""
				changed = true
			}
		}
		if (changed) networkCanvas.requestPaint()
		return changed
	}

	function findCanvasComponent(query) {
		var needle = String(query || "").trim().toLowerCase()
		if (!needle) return false
		var buses = diagramBusesSnapshot
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			if (String(bus.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(bus.name || "").toLowerCase().indexOf(needle) >= 0) {
				selectNode(bus.id, bus.name || bus.id)
				viewportState.centerCanvasPoint(Number(bus.x), Number(bus.y))
				networkCanvas.requestPaint()
				return true
			}
		}
		var blocks = componentBlocksSnapshot
		for (var j = 0; j < blocks.length; j++) {
			var block = blocks[j]
			if (String(block.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.title || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.kind || "").toLowerCase().indexOf(needle) >= 0) {
				selectComponent(block)
				viewportState.centerCanvasPoint(Number(block.x), Number(block.y))
				networkCanvas.requestPaint()
				return true
			}
		}
		controller.appendLog("No bus or component matches ‘" + query + "’.")
		return false
	}

	function selectNearestLargeBus(x, y) {
		var canvas = networkCanvas
		var scale = Math.max(0.01, canvas.scaleFactor)
		x = canvas.viewOriginX + x / scale
		y = canvas.viewOriginY + y / scale
		var blocks = componentBlocksSnapshot, nearestBlock = null, nearestBlockDistance = Infinity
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
		var buses = networkConfiguration.buses || [], best = null, bestDistance = Infinity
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
		var canvas = networkCanvas
		var scale = Math.max(0.01, canvas.scaleFactor)
		x = canvas.viewOriginX + x / scale
		y = canvas.viewOriginY + y / scale
		return nearestLargeComponentAtScenePoint(x, y, 48)
	}

	function textEditorHasFocus() {
		var focused = activeFocusItem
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
		if (!selectedComponentId) return null
		var blocks = componentBlocksSnapshot
		for (var i = 0; i < blocks.length; ++i)
			if (blocks[i].id === selectedComponentId) return blocks[i]
		return null
	}

	function canCopySelectedComponent() {
		var block = selectedComponentBlock()
		return !textEditorHasFocus() && block && block.emt3
	}

	function copySelectedComponent() {
		if (!canCopySelectedComponent()) return false
		copiedComponentId = selectedComponentId
		return true
	}

	function duplicateSelectedComponent() {
		var block = selectedComponentBlock()
		if (textEditorHasFocus() || !block || !block.emt3) return ""
		var copyId = controller.duplicateComponent(block.id,
			block.x + 0.045, block.y + 0.045)
		if (!copyId) return ""
		var blocks = componentBlocksSnapshot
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
		controller.rotateComponent(selectedComponentId)
		return true
	}

	function pasteCopiedComponentAtViewCenter() {
		if (textEditorHasFocus() || !copiedComponentId) return ""
		var center = canvasScene.mapFromItem(canvasViewport,
			canvasViewport.width / 2, canvasViewport.height / 2)
		return pasteCopiedComponentAt(
			center.x / Math.max(1, networkCanvas.sceneWidth),
			center.y / Math.max(1, networkCanvas.sceneHeight))
	}

	function pasteCopiedComponentAt(x, y) {
		if (!copiedComponentId) return ""
		var newId = controller.duplicateComponent(copiedComponentId, x, y)
		if (!newId) {
			controller.appendLog("Could not paste the copied component here.")
			return ""
		}
		var blocks = componentBlocksSnapshot
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === newId) {
				selectComponent(blocks[i])
				break
			}
		}
		return newId
	}

	function removeContextComponent() {
		if (!contextComponent || !contextComponent.removable) return false
		var id = contextComponent.id
		controller.deleteComponent(contextComponent.kind, id)
		if (selectedComponentId === id) {
			selectedComponentId = ""
			selectedComponentKind = ""
			selectedName = ""
			selectedType = ""
		}
		contextComponent = null
		return true
	}

	function canDeleteSelectedComponent() {
		if (!selectedComponentId) return false
		var blocks = componentBlocksSnapshot, removable = false
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === selectedComponentId) {
				removable = !!blocks[i].removable
				break
			}
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedComponent() {
		if (!canDeleteSelectedComponent()) return false
		controller.deleteComponent(selectedComponentKind, selectedComponentId)
		selectedComponentId = ""
		selectedComponentKind = ""
		selectedName = ""
		selectedType = ""
		contextComponent = null
		return true
	}

	function canDeleteSelectedBus() {
		if (!selectedBusId || genericCxxExample) return false
		var config = networkConfiguration
		var buses = controller.templateId === "ieee9-pf" ? (config.extraBuses || []) : (config.buses || [])
		var removable = false
		for (var i = 0; i < buses.length; i++) {
			if (buses[i].id !== selectedBusId) continue
			if (controller.templateId === "ieee9-pf")
				removable = i === buses.length - 1
			else
				removable = controller.templateId === "emt3-canvas"
					? buses.length > 2
					: buses.length > 2 && selectedBusId !== config.sourceBus
			break
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedBus() {
		if (!canDeleteSelectedBus()) return false
		controller.deleteComponent("bus", selectedBusId)
		selectedBusId = ""
		selectedName = ""
		selectedType = ""
		return true
	}

}
