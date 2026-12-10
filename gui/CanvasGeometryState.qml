import QtQuick

QtObject {
	property var controller
	property var networkCanvas
	property var networkConfiguration
	property var busLookupById
	property var dragPreview
	property bool genericCxxExample: false
	property real blockSizeScale: 1
	property bool iecSymbolStyle: false
	property color colorBlue: "#3b82f6"
	property color colorAccent: "#64748b"
	property var routeGeometryCache: Object.create(null)
	// Keep this cache as plain JavaScript state: updating a QML property from
	// componentArtworkName during binding evaluation can invalidate that same
	// binding and create a binding loop.
	property var artworkCacheState: ({values:Object.create(null), size:0})

	function clearRouteGeometryCache() {
		routeGeometryCache = Object.create(null)
	}

	function routeForPaint(block, busId, routes) {
		var preview = dragPreview
		if (preview &&
			((preview.kind === "component" && preview.id === block.id) ||
			 (preview.kind === "bus" && preview.id === busId)))
			return null
		// The native C++ SystemTopology SVG is a preview image with its own
		// Graphviz routing. Those paths do not terminate at the IEC ports used by
		// this canvas, and may be curved. Use the orthogonal native routes only
		// after our IEC-aware auto-layout has generated them.
		var configuration = networkConfiguration
		if (genericCxxExample &&
			!(configuration.genericTopology || {}).routesUseIecPorts)
			return null
		return routes[block.id + "|" + busId]
	}

	function routeGeometryForPaint(componentId, busId, route, sceneWidth, sceneHeight) {
		var key = componentId + "|" + busId
		var cached = routeGeometryCache[key]
		if (cached && cached.pointCount === route.length &&
			cached.sceneWidth === sceneWidth && cached.sceneHeight === sceneHeight) return cached
		var first = route[0], firstX = Number(first.x) * sceneWidth, firstY = Number(first.y) * sceneHeight
		var geometry = {pointCount:route.length, sceneWidth:sceneWidth, sceneHeight:sceneHeight,
			points:[firstX, firstY], minX:firstX, maxX:firstX, minY:firstY, maxY:firstY}
		for (var i = 1; i < route.length; i++) {
			var point = route[i]
			var x = Number(point.x) * sceneWidth, y = Number(point.y) * sceneHeight
			geometry.points.push(x, y)
			geometry.minX = Math.min(geometry.minX, x)
			geometry.maxX = Math.max(geometry.maxX, x)
			geometry.minY = Math.min(geometry.minY, y)
			geometry.maxY = Math.max(geometry.maxY, y)
		}
		routeGeometryCache[key] = geometry
		return geometry
	}

	function findBus(busId) {
		return busLookupById ? busLookupById[busId] || null : null
	}

	function busRotationSteps(bus) {
		return controller.rotationSteps(Number(bus && bus.rotationDeg || 0))
	}

	function busGlyphWidth(bus) {
		if (!iecSymbolStyle) return 76 * blockSizeScale
		var longSide = Math.max(100, Number(bus.busbarLength || 100))
		return (busRotationSteps(bus) % 2 ? 100 : longSide) * blockSizeScale
	}

	function busGlyphHeight(bus) {
		if (!iecSymbolStyle) return 46 * blockSizeScale
		var longSide = Math.max(100, Number(bus.busbarLength || 100))
		return (busRotationSteps(bus) % 2 ? longSide : 100) * blockSizeScale
	}

	function busSymbolUrl(bus) {
		// At rotation 0 the vertical variant contains a horizontal busbar,
		// whose long edge exposes top/bottom terminals. Rotation 90 swaps it.
		var direction = busRotationSteps(bus) % 2 ? "horizontal" : "vertical"
		return "iec_busbar_" + direction
	}

	function busPortOffset(bus, side, scale) {
		return controller.busbarPortOffset(
			side, Number(bus && bus.rotationDeg || 0),
			scale === undefined ? 1 : scale)
	}

	function busPortMarkerX(bus, side, width) {
		if (busRotationSteps(bus) % 2) return side === 0 ? width * 0.46 : width * 0.54
		return width / 2
	}

	function busPortMarkerY(bus, side, height) {
		if (busRotationSteps(bus) % 2) return height / 2
		return side === 2 ? height * 0.46 : height * 0.54
	}

	function busConnectionBend(bus, busPoint, nextPoint) {
		// Start perpendicular to the busbar, at the midpoint of its long side.
		// Horizontal bars approach vertically; vertical bars approach horizontally.
		if (!iecSymbolStyle) return Qt.point(nextPoint.x, busPoint.y)
		return busRotationSteps(bus) % 2
			? Qt.point(nextPoint.x, busPoint.y)
			: Qt.point(busPoint.x, nextPoint.y)
	}

	function busPortIndices(bus) {
		if (!iecSymbolStyle) return [0, 1, 2, 3]
		// Connections attach at the midpoint of the long edge: a vertical bar
		// exposes left/right ports, and a horizontal bar exposes top/bottom.
		return busRotationSteps(bus) % 2 ? [0, 1] : [2, 3]
	}

	function busPortSide(bus, nearX, nearY) {
		if (!bus) return 2
		var dx = (nearX - bus.x) * networkCanvas.sceneWidth
		var dy = (nearY - bus.y) * networkCanvas.sceneHeight
		if (iecSymbolStyle)
			return busRotationSteps(bus) % 2 ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
		return Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
	}

	function componentSymbolName(kind, title) {
		function normalize(value) {
			return String(value || "").toLowerCase().replace(/[_\s]+/g, "-")
		}
		var key = normalize(kind)
		var label = normalize(title)
		function classify(value) {
			var tokens = value.split(/[^a-z0-9]+/).filter(function(token) { return token.length > 0 })
			function hasToken(token) { return tokens.indexOf(token) >= 0 }
			if (value === "bus" || value === "busbar") return "bus"
			if (hasToken("generator")) return "generator"
			if (hasToken("transformer")) return "transformer"
			if (hasToken("switch") || hasToken("breaker")) return "switch"
			if (hasToken("motor")) return "motor"
			if (hasToken("load") || hasToken("impedance")) return "load"
			if (hasToken("capacitor") || value === "shunt") return "capacitor"
			if (hasToken("inductor")) return "inductor"
			if (hasToken("resistor") || hasToken("rlc")) return "resistor"
			if (hasToken("line") || hasToken("piline")) return "line"
			if (hasToken("gfl") || hasToken("gfm") || hasToken("vsi") || hasToken("converter")) return "converter"
			if (hasToken("source") || hasToken("injection")) return "source"
			return ""
		}
		// The technical model kind wins over a user-visible name. Otherwise a
		// component named, for example, "Generator line monitor" could borrow
		// generator or PiLine artwork even though its actual model is a line.
		var kindArtwork = classify(key)
		if (kindArtwork && !(key === "source" && label.split(/[^a-z0-9]+/).indexOf("generator") >= 0))
			return kindArtwork
		var titleArtwork = classify(label)
		if (titleArtwork) return titleArtwork
		// Unknown models remain explicitly unillustrated instead of borrowing
		// the PiLine or another unrelated component's artwork.
		return ""
	}
	function componentArtworkName(kind, title, symbolKind) {
		var cacheKey = String(kind || "") + "\u001f" + String(title || "") +
			"\u001f" + String(symbolKind || "")
		var cacheState = artworkCacheState
		var cachedArtwork = cacheState.values[cacheKey]
		if (cachedArtwork !== undefined) return cachedArtwork
		var resolved = componentSymbolName(kind, title)
		var hint = String(symbolKind || "").toLowerCase()
		var knownArtwork = ["bus", "capacitor", "converter", "generator", "inductor", "line", "load", "motor", "resistor", "source", "switch", "transformer"]
		// CIM import may normalize a synchronous machine to a generic source
		// model. Keep that explicit semantic hint, but never let an unrelated
		// hint replace a recognized electrical model (for example a transformer
		// whose display name happens to contain "line").
		var artwork = resolved === "source" && hint === "generator"
			? "generator"
			: (!resolved && knownArtwork.indexOf(hint) >= 0 ? hint : resolved)
		if (cacheState.size >= 2048) {
			cacheState.values = Object.create(null)
			cacheState.size = 0
		}
		cacheState.values[cacheKey] = artwork
		cacheState.size++
		return artwork
	}
	function componentAssetStem(kind, title, symbolKind) {
		var artwork = componentArtworkName(kind, title, symbolKind)
		var key = String(kind || "").toLowerCase()
		if (controller && (controller.mode === "EMT-DC" || controller.mode === "DP-DC")) {
			if (key === "current-source" || key === "controlled-current-source")
				return "dc_current_source"
			if (key === "voltage-source" || key === "network-injection")
				return "dc_voltage_source"
		}
		if (artwork === "source") return "ac_source"
		if (artwork === "line") return "pi_line"
		if (["capacitor", "converter", "generator", "inductor", "load", "resistor", "transformer"].indexOf(artwork) >= 0)
			return artwork
		return ""
	}

	function componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block) {
		if (block && isOneTerminalBlock(block)) {
			var side = onePortSide(block)
			return side === 0 || side === 1 ? "horizontal" : "vertical"
		}
		var artwork = componentArtworkName(kind, title, symbolKind)
		var orientation = artwork === "source" || artwork === "generator" ? "vertical" : "horizontal"
		var steps = controller.rotationSteps(Number(rotationDeg || 0))
		if (steps % 2) orientation = orientation === "horizontal" ? "vertical" : "horizontal"
		return orientation
	}

	function componentHasVerticalPorts(block) {
		return componentSymbolOrientation(block.kind, block.title,
			block.symbolKind, block.rotationDeg, block) === "vertical"
	}

	function usesOrientedSymbolAsset(kind, title, symbolKind) {
		return componentAssetStem(kind, title, symbolKind) !== ""
	}

	function componentSymbolUrl(kind, title, symbolKind, rotationDeg, block) {
		var artwork = componentArtworkName(kind, title, symbolKind)
		var stem = componentAssetStem(kind, title, symbolKind)
		if (!iecSymbolStyle) {
			if (stem === "dc_voltage_source" || stem === "dc_current_source")
				return "iec_" + stem + "_" + componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block)
			return artwork
		}
		if (artwork === "bus") return "iec_busbar_vertical"
		if (stem) return "iec_" + stem + "_" + componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block)
		return artwork
	}

	function componentSymbolRotation(kind, title, symbolKind, rotationDeg) {
		var artwork = componentArtworkName(kind, title, symbolKind)
		if (!iecSymbolStyle || !usesOrientedSymbolAsset(kind, title, symbolKind))
			return Number(rotationDeg || 0)
		// The horizontal/vertical SVG pair already accounts for quarter turns.
		// Directional symbols still need a half-turn for 180°/270° so their
		// semantic terminals (transformer primary/secondary, converter AC/DC)
		// stay aligned with the rotated connection ports.
		if (artwork === "transformer" || artwork === "converter")
			return controller.rotationSteps(Number(rotationDeg || 0)) >= 2 ? 180 : 0
		return 0
	}

	function componentSymbolImageWidth(block) {
		if (!usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return 88
		if (componentAssetStem(block.kind, block.title, block.symbolKind) === "pi_line" &&
			componentSymbolOrientation(block.kind, block.title, block.symbolKind, block.rotationDeg, block) === "vertical") return 20
		return 100
	}

	function componentSymbolImageHeight(block) {
		if (!usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return 60
		if (componentAssetStem(block.kind, block.title, block.symbolKind) === "pi_line" &&
			componentSymbolOrientation(block.kind, block.title, block.symbolKind, block.rotationDeg, block) === "horizontal") return 20
		return 100
	}

	function componentSymbolTint(kind, title, symbolKind) {
		if (controller && (controller.mode === "EMT-DC" || controller.mode === "DP-DC")) return "#c69bff"
		var key = String(kind || "").toLowerCase()
		if (key === "dc-bus" || key === "dc-line") return "#c69bff"
		var label = String(title || "").toLowerCase()
		var artwork = componentArtworkName(kind, title, symbolKind)
		if (key === "bus" || artwork === "generator" || key.indexOf("source") >= 0 || key.indexOf("injection") >= 0 || key.indexOf("motor") >= 0 || label.indexOf("generator") >= 0 || key.indexOf("transformer") >= 0)
			return colorBlue
		return colorAccent
	}


	function isOneTerminalBlock(block) {
		if (block.terminalCount !== undefined && block.terminalCount !== null)
			return Number(block.terminalCount) === 1
		return block.kind === "load" || block.kind === "source" || block.kind === "shunt"
	}

	function onePortSide(block) {
		var bus = findBus(block.bus)
		if (!iecSymbolStyle) {
			if (!bus) return 0
			var dx = (bus.x - block.x) * networkCanvas.sceneWidth
			var dy = (bus.y - block.y) * networkCanvas.sceneHeight
			var side = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
			return rotatePortSide(side, block.rotationDeg || 0)
		}
		var busDx = bus ? (bus.x - block.x) * networkCanvas.sceneWidth : -1
		var busDy = bus ? (bus.y - block.y) * networkCanvas.sceneHeight : 1
		// Orient the one-terminal artwork toward its bus. Forcing generators and
		// sources to a vertical terminal makes a horizontal cable cross the glyph
		// whenever its bus sits to the left or right of the symbol.
		var side = Math.abs(busDx) >= Math.abs(busDy)
			? (busDx <= 0 ? 0 : 1)
			: (busDy <= 0 ? 2 : 3)
		// A one-terminal component starts with its port facing the connected
		// bus, then the explicit quarter-turn rotates the symbol and port as one
		// unit in both symbol styles.
		return rotatePortSide(side, block.rotationDeg || 0)
	}

	function componentSymbolPortAxis(block) {
		var artwork = componentArtworkName(block.kind, block.title, block.symbolKind)
		return artwork === "source" || artwork === "generator" ? "vertical" : "horizontal"
	}

	function componentPortOffset(block, port, additionalScale, forcedSide) {
		var side = forcedSide === undefined
			? componentPortSide(block, port)
			: forcedSide
		return controller.componentPortOffset(
			iecSymbolStyle,
			iecSymbolStyle && usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind),
			Number(block.rotationDeg || 0), side,
			additionalScale === undefined ? 1 : additionalScale)
	}

	function componentPortPosition(block, port, additionalScale) {
		var offset = componentPortOffset(block, port, additionalScale)
		return Qt.point(block.x * networkCanvas.sceneWidth + offset.x,
			block.y * networkCanvas.sceneHeight + offset.y)
	}

	function componentGlyphWidth(block) {
		if (!iecSymbolStyle) return 88 * blockSizeScale
		if (usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return componentSymbolImageWidth(block) * blockSizeScale
		var steps = controller.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 60 : 88) * blockSizeScale
	}

	function componentGlyphHeight(block) {
		if (!iecSymbolStyle) return 50 * blockSizeScale
		if (usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return componentSymbolImageHeight(block) * blockSizeScale
		var steps = controller.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 88 : 60) * blockSizeScale
	}

	function componentLabelWidth(block) {
		var label = String(block.title || block.id || "")
		var readableWidth = Math.max(60, Math.min(180, label.length * 6)) * blockSizeScale
		return Math.max(componentGlyphWidth(block), readableWidth)
	}

	function rotatePortSide(side, rotationDeg) { return controller.rotatePortSide(side, rotationDeg) }

	function onePortBusSide(block) {
		var bus = findBus(block.bus)
		return busPortSide(bus, block.x, block.y)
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
		if (iecSymbolStyle) {
			var endpointBusId = port === 0 ? block.from : block.to
			var endpointBus = findBus(endpointBusId)
			if (endpointBus) {
				var dx = (endpointBus.x - block.x) * networkCanvas.sceneWidth
				var dy = (endpointBus.y - block.y) * networkCanvas.sceneHeight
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
		var bus = findBus(busId)
		var firstSide = 0
		if (bus) {
			var dx = (bus.x - block.x) * networkCanvas.sceneWidth
			var dy = (bus.y - block.y) * networkCanvas.sceneHeight
			firstSide = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
		}
		// Two-terminal symbols have one stable pair of opposing terminals.
		// Rotate that pair together so port 0/1 never collapse onto the same side.
		var side = port === 0 ? firstSide : [1, 0, 3, 2][firstSide]
		return rotatePortSide(side, block.rotationDeg || 0)
	}
}
