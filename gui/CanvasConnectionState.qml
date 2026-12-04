import QtQuick

// Port picking and pending connection workflow shared by the standard and
// large-network canvas views.
QtObject {
	property var hostWindow
	property var controller

	function startBusWire(busId, busPort) {
		hostWindow.pendingWire = {kind:"bus", id:busId, busPort:busPort}
	}

	function startWire(block, port) {
		hostWindow.pendingWire = {kind: block.kind, id:block.id, port:port}
	}

	function hasPendingWire() { return hostWindow.pendingWire !== null }
	function pendingWireComponentId() { return hostWindow.pendingWire ? hostWindow.pendingWire.id : "" }

	function connectPending(busId, busPort) {
		var h = hostWindow, pending = h.pendingWire
		if (!pending || pending.kind === "bus") return
		controller.connectComponent(pending.kind, pending.id, busId, pending.port, busPort)
		if (connectionWasApplied(pending.kind, pending.id, busId, pending.port))
			h.pendingWire = null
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
			: (kind === "line" ? (config.extraLines || []) : (config.extraTransformers || []))
		for (var j = 0; j < candidates.length; j++) {
			var item = candidates[j]
			if (item.id !== componentId) continue
			return kind === "load" ? item.bus === busId : (port === 0 ? item.from === busId : item.to === busId)
		}
		return false
	}

	function handleComponentPort(block, port) {
		var h = hostWindow
		if (block.generic) {
			h.selectComponent(block)
			return
		}
		if (h.pendingWire && h.pendingWire.kind === "bus") {
			controller.connectComponent(block.kind, block.id, h.pendingWire.id, port, h.pendingWire.busPort)
			if (connectionWasApplied(block.kind, block.id, h.pendingWire.id, port))
				h.pendingWire = null
		} else {
			h.selectComponent(block)
			h.startWire(block, port)
		}
	}

	function nearestComponentPort(block, x, y) {
		var h = hostWindow
		var count = h.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
		var nearest = -1, nearestDistance = Infinity
		for (var port = 0; port < count; port++) {
			var offset = h.componentPortOffset(block, port, 1)
			var dx = x - h.componentGlyphWidth(block) / 2 - offset.x
			var dy = y - h.componentGlyphHeight(block) / 2 - offset.y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = port; nearestDistance = distance }
		}
		return nearestDistance <= 18 * 18 ? nearest : -1
	}

	function nearestBusPort(bus, x, y, width, height) {
		var h = hostWindow
		var ports = h.busPortIndices(bus), nearest = -1, nearestDistance = Infinity
		for (var i = 0; i < ports.length; i++) {
			var side = ports[i]
			var dx = x - h.busPortMarkerX(bus, side, width)
			var dy = y - h.busPortMarkerY(bus, side, height)
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = side; nearestDistance = distance }
		}
		return nearestDistance <= 20 * 20 ? nearest : -1
	}

	function handleLargeNetworkClick(x, y) {
		var h = hostWindow
		var scale = Math.max(0.01, h.networkCanvas.scaleFactor)
		var sceneX = h.networkCanvas.viewOriginX + x / scale
		var sceneY = h.networkCanvas.viewOriginY + y / scale
		var blocks = h.componentBlocks()
		var radiusSquared = Math.pow(18 / scale, 2)
		function hitComponentPort() {
			var nearestBlock = null, nearestPort = -1, nearestDistance = radiusSquared
			for (var i = 0; i < blocks.length; i++) {
				var block = blocks[i]
				var count = h.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
				for (var port = 0; port < count; port++) {
					var offset = h.componentPortOffset(block, port, h.canvasGlyphScale())
					var dx = sceneX - (block.x * h.networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (block.y * h.networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBlock = block
						nearestPort = port
						nearestDistance = distance
					}
				}
			}
			if (!nearestBlock) return false
			h.handleComponentPort(nearestBlock, nearestPort)
			return true
		}
		function hitBusPort() {
			var buses = h.diagramBuses(), nearestBus = null, nearestPort = -1
			var nearestDistance = radiusSquared
			for (var i = 0; i < buses.length; i++) {
				var bus = buses[i]
				var ports = h.busPortIndices(bus)
				for (var pi = 0; pi < ports.length; pi++) {
					var side = ports[pi]
					var offset = h.busPortOffset(bus, side, h.canvasGlyphScale())
					var dx = sceneX - (bus.x * h.networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (bus.y * h.networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBus = bus
						nearestPort = side
						nearestDistance = distance
					}
				}
			}
			if (!nearestBus) return false
			if (h.pendingWire && h.pendingWire.kind !== "bus") connectPending(nearestBus.id, nearestPort)
			else h.startBusWire(nearestBus.id, nearestPort)
			return true
		}
		// At overview zoom the hit layer covers the symbol delegates. Prefer the
		// opposite endpoint type while a connection is pending.
		if (h.pendingWire && h.pendingWire.kind === "bus") return hitComponentPort()
		if (h.pendingWire) return hitBusPort()
		return hitComponentPort() || hitBusPort()
	}
}
