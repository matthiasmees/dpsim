import QtQuick

QtObject {
	property var hostWindow
	property var controller

	function isOneTerminalBlock(block) {
		if (block.terminalCount !== undefined && block.terminalCount !== null)
			return Number(block.terminalCount) === 1
		return block.kind === "load" || block.kind === "source"
	}

	function onePortSide(block) {
		var bus = hostWindow.findBus(block.bus)
		if (!hostWindow.isIecSymbolStyle()) {
			if (!bus) return 0
			var dx = (bus.x - block.x) * hostWindow.networkCanvas.sceneWidth
			var dy = (bus.y - block.y) * hostWindow.networkCanvas.sceneHeight
			var side = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
			return rotatePortSide(side, block.rotationDeg || 0)
		}
		var busDx = bus ? (bus.x - block.x) * hostWindow.networkCanvas.sceneWidth : -1
		var busDy = bus ? (bus.y - block.y) * hostWindow.networkCanvas.sceneHeight : 1
		// Orient the one-terminal artwork toward its bus. Forcing generators and
		// sources to a vertical terminal makes a horizontal cable cross the glyph
		// whenever its bus sits to the left or right of the symbol.
		if (Math.abs(busDx) >= Math.abs(busDy)) return busDx <= 0 ? 0 : 1
		return busDy <= 0 ? 2 : 3
	}

	function componentSymbolPortAxis(block) {
		var artwork = hostWindow.componentArtworkName(block.kind, block.title, block.symbolKind)
		return artwork === "source" || artwork === "generator" ? "vertical" : "horizontal"
	}

	function componentPortOffset(block, port, additionalScale, forcedSide) {
		var side = forcedSide === undefined
			? componentPortSide(block, port)
			: forcedSide
		return controller.componentPortOffset(
			hostWindow.isIecSymbolStyle(),
			hostWindow.isIecSymbolStyle() && hostWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind),
			Number(block.rotationDeg || 0), side,
			additionalScale === undefined ? 1 : additionalScale)
	}

	function componentPortPosition(block, port, additionalScale) {
		var offset = componentPortOffset(block, port, additionalScale)
		return Qt.point(block.x * hostWindow.networkCanvas.sceneWidth + offset.x,
			block.y * hostWindow.networkCanvas.sceneHeight + offset.y)
	}

	function componentGlyphWidth(block) {
		if (!hostWindow.isIecSymbolStyle()) return 88 * hostWindow.blockSizeScale
		if (hostWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return hostWindow.componentSymbolImageWidth(block) * hostWindow.blockSizeScale
		var steps = controller.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 60 : 88) * hostWindow.blockSizeScale
	}

	function componentGlyphHeight(block) {
		if (!hostWindow.isIecSymbolStyle()) return 50 * hostWindow.blockSizeScale
		if (hostWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return hostWindow.componentSymbolImageHeight(block) * hostWindow.blockSizeScale
		var steps = controller.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 88 : 60) * hostWindow.blockSizeScale
	}

	function componentLabelWidth(block) {
		var label = String(block.title || block.id || "")
		var readableWidth = Math.max(60, Math.min(180, label.length * 6)) * hostWindow.blockSizeScale
		return Math.max(componentGlyphWidth(block), readableWidth)
	}

	function rotatePortSide(side, rotationDeg) { return controller.rotatePortSide(side, rotationDeg) }

	function onePortBusSide(block) {
		var bus = hostWindow.findBus(block.bus)
		return hostWindow.busPortSide(bus, block.x, block.y)
	}

	function componentPortSide(block, port) {
		var assignedSide = isOneTerminalBlock(block)
			? block.componentPortSide
			: (port === 0 ? block.fromComponentPortSide : block.toComponentPortSide)
		if (assignedSide !== undefined && assignedSide !== null &&
			Number(assignedSide) >= 0 && Number(assignedSide) <= 3)
			return Number(assignedSide)
		// Single-terminal devices choose their active terminal from the connected
		// bus direction. Keep every renderer on that same side; inferring a
		// two-terminal side from the symbol's default axis can route the wire
		// through the generator/source glyph after a move or in the overview.
		if (isOneTerminalBlock(block)) return onePortSide(block)
		if (block.terminalCount > 2) return rotatePortSide(port % 4, block.rotationDeg || 0)
		if (hostWindow.isIecSymbolStyle()) {
			var endpointBusId = port === 0 ? block.from : block.to
			var endpointBus = hostWindow.findBus(endpointBusId)
			if (endpointBus) {
				var dx = (endpointBus.x - block.x) * hostWindow.networkCanvas.sceneWidth
				var dy = (endpointBus.y - block.y) * hostWindow.networkCanvas.sceneHeight
				var baseAxis = componentSymbolPortAxis(block)
				var verticalAxis = controller.componentPortsAreVertical(
					baseAxis === "vertical", Number(block.rotationDeg || 0))
				if (verticalAxis) return dy < 0 ? 2 : 3
				return dx < 0 ? 0 : 1
			}
			var axis = componentSymbolPortAxis(block)
			var side = axis === "vertical" ? (port === 0 ? 2 : 3) : (port === 0 ? 0 : 1)
			return rotatePortSide(side, block.rotationDeg || 0)
		}
		var busId = isOneTerminalBlock(block) ? block.bus : (block.connections ? block.connections[0] : block.from)
		var bus = hostWindow.findBus(busId)
		var firstSide = 0
		if (bus) {
			var dx = (bus.x - block.x) * hostWindow.networkCanvas.sceneWidth
			var dy = (bus.y - block.y) * hostWindow.networkCanvas.sceneHeight
			firstSide = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
		}
		// Two-terminal symbols have one stable pair of opposing terminals.
		// Rotate that pair together so port 0/1 never collapse onto the same side.
		var side = port === 0 ? firstSide : [1, 0, 3, 2][firstSide]
		return rotatePortSide(side, block.rotationDeg || 0)
	}
}
