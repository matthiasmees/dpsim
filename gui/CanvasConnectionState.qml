import QtQuick

// Port picking and pending connection workflow shared by the standard and
// large-network canvas views.
QtObject {
	property var controller
	property var networkCanvas
	property var geometryState
	property var selectionState
	property var componentBlocksSnapshot: []
	property var diagramBusesSnapshot: []
	property real glyphScale: 1
	property var pendingWire: null

	function startBusWire(busId, busPort) {
		pendingWire = {kind:"bus", id:busId, busPort:busPort}
	}

	function startWire(block, port) {
		pendingWire = {kind: block.kind, id:block.id, port:port}
	}

	function hasPendingWire() { return pendingWire !== null }
	function pendingWireComponentId() { return pendingWire ? pendingWire.id : "" }

	function connectPending(busId, busPort) {
		var pending = pendingWire
		if (!pending || pending.kind === "bus") return
		controller.connectComponent(pending.kind, pending.id, busId, pending.port, busPort)
		if (connectionWasApplied(pending.kind, pending.id, busId, pending.port))
			pendingWire = null
	}

	function connectionWasApplied(kind, componentId, busId, port) {
		var config = controller.configuration
		var entries = config.emt3Components || []
		for (var i = 0; i < entries.length; i++) {
			var component = entries[i]
			if (component.id !== componentId || component.kind !== kind) continue
			var connections = component.connections || []
			return port >= 0 && port < connections.length && connections[port] === busId
		}
		var candidates = kind === "load" ? (config.extraLoads || [])
			: (kind === "shunt" ? (config.shunts || [])
			: (kind === "line" ? (config.extraLines || []) : (config.extraTransformers || [])))
		for (var j = 0; j < candidates.length; j++) {
			var item = candidates[j]
			if (item.id !== componentId) continue
			return kind === "load" || kind === "shunt" ? item.bus === busId : (port === 0 ? item.from === busId : item.to === busId)
		}
		return false
	}

	function handleComponentPort(block, port) {
		if (block.generic) {
			selectionState.selectComponent(block)
			return
		}
		if (pendingWire && pendingWire.kind === "bus") {
			controller.connectComponent(block.kind, block.id, pendingWire.id, port, pendingWire.busPort)
			if (connectionWasApplied(block.kind, block.id, pendingWire.id, port))
				pendingWire = null
		} else {
			selectionState.selectComponent(block)
			startWire(block, port)
		}
	}

	function nearestComponentPort(block, x, y) {
		var count = geometryState.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
		var nearest = -1, nearestDistance = Infinity
		for (var port = 0; port < count; port++) {
			var offset = geometryState.componentPortOffset(block, port, 1)
			var dx = x - geometryState.componentGlyphWidth(block) / 2 - offset.x
			var dy = y - geometryState.componentGlyphHeight(block) / 2 - offset.y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = port; nearestDistance = distance }
		}
		return nearestDistance <= 18 * 18 ? nearest : -1
	}

	function nearestBusPort(bus, x, y, width, height) {
		var ports = geometryState.busPortIndices(bus), nearest = -1, nearestDistance = Infinity
		for (var i = 0; i < ports.length; i++) {
			var side = ports[i]
			var dx = x - geometryState.busPortMarkerX(bus, side, width)
			var dy = y - geometryState.busPortMarkerY(bus, side, height)
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = side; nearestDistance = distance }
		}
		return nearestDistance <= 20 * 20 ? nearest : -1
	}

	function handleLargeNetworkClick(x, y) {
		var scale = Math.max(0.01, networkCanvas.scaleFactor)
		var sceneX = networkCanvas.viewOriginX + x / scale
		var sceneY = networkCanvas.viewOriginY + y / scale
		var blocks = componentBlocksSnapshot
		var radiusSquared = Math.pow(18 / scale, 2)
		function hitComponentPort() {
			var nearestBlock = null, nearestPort = -1, nearestDistance = radiusSquared
			for (var i = 0; i < blocks.length; i++) {
				var block = blocks[i]
				var count = geometryState.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
				for (var port = 0; port < count; port++) {
					var offset = geometryState.componentPortOffset(block, port, glyphScale)
					var dx = sceneX - (block.x * networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (block.y * networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBlock = block
						nearestPort = port
						nearestDistance = distance
					}
				}
			}
			if (!nearestBlock) return false
			handleComponentPort(nearestBlock, nearestPort)
			return true
		}
		function hitBusPort() {
			var buses = diagramBusesSnapshot, nearestBus = null, nearestPort = -1
			var nearestDistance = radiusSquared
			for (var i = 0; i < buses.length; i++) {
				var bus = buses[i]
				var ports = geometryState.busPortIndices(bus)
				for (var pi = 0; pi < ports.length; pi++) {
					var side = ports[pi]
					var offset = geometryState.busPortOffset(bus, side, glyphScale)
					var dx = sceneX - (bus.x * networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (bus.y * networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBus = bus
						nearestPort = side
						nearestDistance = distance
					}
				}
			}
			if (!nearestBus) return false
			if (pendingWire && pendingWire.kind !== "bus") connectPending(nearestBus.id, nearestPort)
			else startBusWire(nearestBus.id, nearestPort)
			return true
		}
		// At overview zoom the hit layer covers the symbol delegates. Prefer the
		// opposite endpoint type while a connection is pending.
		if (pendingWire && pendingWire.kind === "bus") return hitComponentPort()
		if (pendingWire) return hitBusPort()
		return hitComponentPort() || hitBusPort()
	}
}
