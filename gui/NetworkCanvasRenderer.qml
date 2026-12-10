import QtQuick

Canvas {
	id: networkCanvasRenderer
	required property var geometryState
	required property var editingState
	required property var selectionState
	required property var networkConfiguration
	required property var diagramBuses
	required property var componentBlocks
	required property var diagram
	required property var canvasViewport
	required property var canvasScene
	required property var gridCanvas
	required property bool darkTheme
	required property bool largeNetworkView
	required property bool genericCxxExample
	required property bool iecSymbolStyle
	required property real canvasGlyphScale
	required property color accentColor
	required property color accentSoftColor
	required property color blueColor
	required property color mutedColor
	required property color panelColor
	required property color raisedColor
	required property color textColor
	required property color warningColor
	objectName: "networkCanvas"
	property bool profileStressPaint: false
	property real stressPaintDurationMs: 0
	property var stressPaintMetrics: ({})
	property int overviewBusCount: networkCanvasRenderer.largeNetworkView
								   ? networkCanvasRenderer.diagramBuses.length : 0
	property int overviewComponentCount: networkCanvasRenderer.largeNetworkView
										 ? networkCanvasRenderer.componentBlocks.length : 0
	property real sceneWidth: canvasScene.width
	property real sceneHeight: canvasScene.height
	property bool viewportTiled: gridCanvas.tiledViewport
	property real viewOriginX: gridCanvas.viewOriginX
	property real viewOriginY: gridCanvas.viewOriginY
	x: viewportTiled ? viewOriginX : 0
	y: viewportTiled ? viewOriginY : 0
	width: viewportTiled ? Math.max(1, canvasViewport.width) : canvasScene.width
	height: viewportTiled ? Math.max(1, canvasViewport.height) : canvasScene.height
	scale: viewportTiled ? 1 / Math.max(0.01, diagram.scaleFactor) : 1
	transformOrigin: Item.TopLeft
	z: 1
	readonly property real scaleFactor: diagram.scaleFactor
	onXChanged: requestPaint()
	onYChanged: requestPaint()
	onWidthChanged: requestPaint()
	onHeightChanged: requestPaint()
	onViewOriginXChanged: requestPaint()
	onViewOriginYChanged: requestPaint()
	onPaint: {
		var stressPaintStart = profileStressPaint ? Date.now() : 0;
		var stressPhaseStart = stressPaintStart;
		var stressPhases = stressPaintStart ? {} : null;
		var stressConnectionCount = 0;
		var stressRoutedConnectionCount = 0;
		var stressRoutePointCount = 0;
		var ctx = getContext("2d");
		ctx.reset();
		ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor);
		if (viewportTiled) {
			ctx.scale(diagram.scaleFactor, diagram.scaleFactor);
			ctx.translate(-viewOriginX, -viewOriginY);
		}
		if (networkCanvasRenderer.largeNetworkView) {
			var cfg = networkCanvasRenderer.networkConfiguration;
			var buses = editingState.applyDragPreview(networkCanvasRenderer.diagramBuses, "bus");
			var blocks = editingState.applyDragPreview(networkCanvasRenderer.componentBlocks, "component");
			var busesById = Object.create(null);
			for (var largeBusIndex = 0; largeBusIndex < buses.length; largeBusIndex++) {
				var largeBus = buses[largeBusIndex];
				if (busesById[largeBus.id] === undefined)
					busesById[largeBus.id] = largeBus;
			}
			function roundedRect(x, y, w, h, r) {
				ctx.beginPath();
				ctx.moveTo(x + r, y);
				ctx.lineTo(x + w - r, y);
				ctx.quadraticCurveTo(x + w, y, x + w, y + r);
				ctx.lineTo(x + w, y + h - r);
				ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
				ctx.lineTo(x + r, y + h);
				ctx.quadraticCurveTo(x, y + h, x, y + h - r);
				ctx.lineTo(x, y + r);
				ctx.quadraticCurveTo(x, y, x + r, y);
				ctx.closePath();
			}
			if (stressPaintStart) {
				stressPhases.prepareMs = Date.now() - stressPhaseStart;
				stressPhaseStart = Date.now();
			}
			var routes = cfg.diagramRoutes || {};
			function rectangleEdge(centerX, centerY, targetX, targetY, halfWidth, halfHeight) {
				var dx = targetX - centerX, dy = targetY - centerY;
				var scale = Math.max(Math.abs(dx) / halfWidth, Math.abs(dy) / halfHeight, 1e-6);
				return {
					x: centerX + dx / scale,
					y: centerY + dy / scale
				};
			}
			var canvasScale = Math.max(0.01, diagram.scaleFactor);
			var inverseCanvasScale = 1 / canvasScale;
			var viewportMargin = 72 * inverseCanvasScale;
			var cullToViewport = viewportTiled;
			var visibleSceneLeft = viewOriginX - viewportMargin;
			var visibleSceneTop = viewOriginY - viewportMargin;
			var visibleSceneRight = viewOriginX + canvasViewport.width * inverseCanvasScale + viewportMargin;
			var visibleSceneBottom = viewOriginY + canvasViewport.height * inverseCanvasScale + viewportMargin;
			var glyphScale = networkCanvasRenderer.canvasGlyphScale;
			var iecSymbols = networkCanvasRenderer.iecSymbolStyle;
			var darkCanvas = networkCanvasRenderer.darkTheme;
			var connectionGroups = [];
			function busForPaint(busId) {
				return busesById[busId] || null;
			}
			function drawConnection(block, busId, terminal) {
				var bus = busForPaint(busId);
				if (!bus)
					return;
				var busX = bus.x * sceneWidth, busY = bus.y * sceneHeight;
				var componentX = block.x * sceneWidth, componentY = block.y * sceneHeight;
				if (stressPaintStart)
					stressConnectionCount++;
				var color = block.kind === "transformer" || block.kind === "source" ? (darkCanvas ? "#6398d7" : "#467fc2") :
																					  (darkCanvas ? "#3d9f91" : "#188b7c");
				// One-terminal assets can switch between horizontal and vertical
				// artwork as the bus moves, so rebuild their short connections
				// from the live ports instead of a layout-time route.
				var route = networkCanvasRenderer.geometryState.isOneTerminalBlock(block) ? null :
																							networkCanvasRenderer.geometryState.routeForPaint(block, busId, routes);
				var hasRoute = route && route.length >= 2;
				var routeGeometry = hasRoute ? networkCanvasRenderer.geometryState.routeGeometryForPaint(block.id, busId,
																										 route, sceneWidth, sceneHeight) : null;
				if (stressPaintStart && hasRoute) {
					stressRoutedConnectionCount++;
					stressRoutePointCount += route.length;
				}
				var start, end;
				if (hasRoute) {
					start = {
						x: routeGeometry.points[0],
						y: routeGeometry.points[1]
					};
					var finalPointOffset = routeGeometry.points.length - 2;
					end = {
						x: routeGeometry.points[finalPointOffset],
						y: routeGeometry.points[finalPointOffset + 1]
					};
					if (cullToViewport) {
						if (routeGeometry.maxX < visibleSceneLeft || routeGeometry.minX > visibleSceneRight
								|| routeGeometry.maxY < visibleSceneTop || routeGeometry.minY > visibleSceneBottom)
							return;
					}
				} else if (iecSymbols) {
					var side = networkCanvasRenderer.geometryState.busPortSide(bus, block.x, block.y);
					var offset = networkCanvasRenderer.geometryState.busPortOffset(bus, side, glyphScale);
					start = {
						x: busX + offset.x,
						y: busY + offset.y
					};
					end = networkCanvasRenderer.geometryState.componentPortPosition(block, terminal, glyphScale);
				} else {
					start = rectangleEdge(busX, busY, componentX, componentY, 56, 26);
					end = rectangleEdge(componentX, componentY, busX, busY, 43, 20);
				}
				if (cullToViewport && !hasRoute) {
					var minX = Math.min(start.x, end.x), maxX = Math.max(start.x, end.x);
					var minY = Math.min(start.y, end.y), maxY = Math.max(start.y, end.y);
					if (maxX < visibleSceneLeft || minX > visibleSceneRight || maxY < visibleSceneTop || minY
							> visibleSceneBottom)
						return;
				}
				var dashed = block.kind === "transformer";
				var group = connectionGroups.length ? connectionGroups[connectionGroups.length - 1] : null;
				if (!group || group.color !== color || group.dashed !== dashed) {
					group = {
						color: color,
						dashed: dashed,
						coordinates: []
					};
					connectionGroups.push(group);
				}
				var coordinates = group.coordinates;
				coordinates.push(start.x, start.y);
				if (hasRoute) {
					for (var routePointOffset = 2; routePointOffset < finalPointOffset; routePointOffset++)
						coordinates.push(routeGeometry.points[routePointOffset]);
				} else if (iecSymbols) {
					// Follow the rotated symbol axis with a single local elbow.
					var componentSide = networkCanvasRenderer.geometryState.componentPortSide(block, terminal);
					if (componentSide === 0 || componentSide === 1)
						coordinates.push(start.x, end.y);
					else
						coordinates.push(end.x, start.y);
				} else {
					var midX = (start.x + end.x) / 2;
					coordinates.push(midX, start.y, midX, end.y);
				}
				coordinates.push(end.x, end.y, null);
			}
			for (var wi = 0; wi < blocks.length; wi++) {
				var wiredBlock = blocks[wi];
				if (wiredBlock.from && wiredBlock.to) {
					drawConnection(wiredBlock, wiredBlock.from, 0);
					drawConnection(wiredBlock, wiredBlock.to, 1);
				} else if (wiredBlock.bus)
					drawConnection(wiredBlock, wiredBlock.bus, 0);
			}
			for (var gi = 0; gi < connectionGroups.length; gi++) {
				var connectionGroup = connectionGroups[gi];
				ctx.beginPath();
				var coordinates = connectionGroup.coordinates;
				var pathStart = true;
				for (var gpi = 0; gpi < coordinates.length; ) {
					var pointX = coordinates[gpi++];
					if (pointX === null) {
						pathStart = true;
						continue;
					}
					var pointY = coordinates[gpi++];
					if (pathStart)
						ctx.moveTo(pointX, pointY);
					else
						ctx.lineTo(pointX, pointY);
					pathStart = false;
				}
				ctx.strokeStyle = connectionGroup.color;
				ctx.lineWidth = 1.5 * inverseCanvasScale;
				ctx.setLineDash(connectionGroup.dashed ? [6 * inverseCanvasScale, 4 * inverseCanvasScale] : []);
				ctx.stroke();
			}
			ctx.setLineDash([]);

			if (stressPaintStart) {
				stressPhases.connectionsMs = Date.now() - stressPhaseStart;
				stressPhaseStart = Date.now();
			}
			ctx.textAlign = "center";
			ctx.textBaseline = "middle";
			for (var ci2 = 0; ci2 < blocks.length; ci2++) {
				var component = blocks[ci2];
				var componentX = component.x * sceneWidth, componentY = component.y * sceneHeight;
				if (cullToViewport && (componentX < visibleSceneLeft || componentX > visibleSceneRight || componentY
									   < visibleSceneTop || componentY > visibleSceneBottom))
					continue;
				var componentWidth = 86, componentHeight = 40;
				var componentColor = component.kind === "source" || component.kind === "transformer" ? (darkCanvas
																										? "#6398d7" : "#467fc2") : (darkCanvas ? "#3d9f91" : "#188b7c");
				if (iecSymbols && canvasScale < 0.08) {
					ctx.beginPath();
					ctx.arc(componentX, componentY, 2.5 / Math.max(0.02, canvasScale), 0, Math.PI * 2);
					ctx.fillStyle = componentColor;
					ctx.fill();
					continue;
				}
				if (!iecSymbols) {
					roundedRect(componentX - componentWidth / 2, componentY - componentHeight / 2, componentWidth, componentHeight,
								5);
					ctx.fillStyle = component.kind === "source" ? networkCanvasRenderer.accentSoftColor :
																  networkCanvasRenderer.raisedColor;
					ctx.fill();
					ctx.lineWidth = component.id === networkCanvasRenderer.selectionState.selectedComponentId ? 3 : 1.5;
					ctx.strokeStyle = component.id === networkCanvasRenderer.selectionState.selectedComponentId
							? networkCanvasRenderer.warningColor : componentColor;
					ctx.stroke();
				}
				var componentLabel = component.title || component.id;
				if (componentLabel === "PiLine")
					componentLabel = "Line " + (component.id.match(/\d+$/) || [""])[0];
				else if (componentLabel === "Transformer")
					componentLabel = "Transformer " + (component.id.match(/\d+$/) || [""])[0];
				else if (componentLabel === "PQ Load")
					componentLabel = "Load " + (component.id.match(/\d+$/) || [""])[0];
				else if (componentLabel === "Generator")
					componentLabel = "Generator " + (component.id.match(/\d+$/) || [""])[0];
				if (!iecSymbols) {
					ctx.fillStyle = networkCanvasRenderer.textColor;
					ctx.font = "13px sans-serif";
					ctx.fillText(componentLabel, componentX, componentY, componentWidth - 8);
				}
			}
			if (stressPaintStart) {
				stressPhases.componentsMs = Date.now() - stressPhaseStart;
				stressPhaseStart = Date.now();
			}
			ctx.textAlign = "center";
			ctx.textBaseline = "middle";
			for (var ni = 0; ni < buses.length; ni++) {
				var node = buses[ni];
				var pointX = node.x * sceneWidth, pointY = node.y * sceneHeight;
				if (cullToViewport && (pointX < visibleSceneLeft || pointX > visibleSceneRight || pointY < visibleSceneTop
									   || pointY > visibleSceneBottom))
					continue;
				var busWidth = 112, busHeight = 52;
				if (iecSymbols && canvasScale < 0.08) {
					var busHalfLength = Math.max(50, Number(node.busbarLength || 100)) / 2;
					ctx.beginPath();
					if (networkCanvasRenderer.geometryState.busRotationSteps(node) % 2) {
						ctx.moveTo(pointX, pointY - busHalfLength);
						ctx.lineTo(pointX, pointY + busHalfLength);
					} else {
						ctx.moveTo(pointX - busHalfLength, pointY);
						ctx.lineTo(pointX + busHalfLength, pointY);
					}
					ctx.strokeStyle = node.id === networkCanvasRenderer.selectionState.selectedBusId
							? networkCanvasRenderer.accentColor : networkCanvasRenderer.blueColor;
					ctx.lineWidth = 2 / Math.max(0.02, canvasScale);
					ctx.stroke();
					continue;
				}
				if (!iecSymbols) {
					roundedRect(pointX - busWidth / 2, pointY - busHeight / 2, busWidth, busHeight, 6);
					ctx.fillStyle = node.id === networkCanvasRenderer.selectionState.selectedBusId
							? networkCanvasRenderer.accentSoftColor : networkCanvasRenderer.panelColor;
					ctx.fill();
					ctx.lineWidth = 2;
					ctx.strokeStyle = node.id === networkCanvasRenderer.selectionState.selectedBusId
							? networkCanvasRenderer.accentColor : networkCanvasRenderer.blueColor;
					ctx.stroke();
					ctx.fillStyle = networkCanvasRenderer.textColor;
					ctx.font = "17px sans-serif";
					ctx.fillText(node.name || node.id, pointX, pointY, busWidth - 8);
				}
			}
			ctx.fillStyle = networkCanvasRenderer.mutedColor;
			ctx.font = "10px sans-serif";
			ctx.textAlign = "left";
			ctx.fillText("Large network · click a bus to inspect", viewOriginX + 10, viewOriginY + 14);
			if (stressPaintStart) {
				stressPhases.busesMs = Date.now() - stressPhaseStart;
				stressPhases.connectionCount = stressConnectionCount;
				stressPhases.routedConnectionCount = stressRoutedConnectionCount;
				stressPhases.routePointCount = stressRoutePointCount;
				stressPaintDurationMs = Date.now() - stressPaintStart;
				stressPaintMetrics = stressPhases;
			}
			return;
		}
		var busesForPaint = editingState.applyDragPreview(networkCanvasRenderer.diagramBuses, "bus");
		var blocksForPaint = editingState.applyDragPreview(networkCanvasRenderer.componentBlocks, "component");
		var busesForPaintById = Object.create(null);
		for (var busIndex = 0; busIndex < busesForPaint.length; busIndex++) {
			var indexedBus = busesForPaint[busIndex];
			if (busesForPaintById[indexedBus.id] === undefined)
				busesForPaintById[indexedBus.id] = indexedBus;
		}
		function busForPaint(busId) {
			return busesForPaintById[busId] || null;
		}
		var genericTopology = networkCanvasRenderer.networkConfiguration.genericTopology || {};
		var routesForPaint = networkCanvasRenderer.genericCxxExample ? (genericTopology.routes || {}) : (
																		   networkCanvasRenderer.networkConfiguration.diagramRoutes || {});
		function busPort(busId, nearX, nearY, explicitPort) {
			var bus = busForPaint(busId);
			if (bus) {
				var portSide = explicitPort;
				var allowedSides = networkCanvasRenderer.geometryState.busPortIndices(bus);
				if (allowedSides.indexOf(portSide) < 0)
					portSide = networkCanvasRenderer.geometryState.busPortSide(bus, nearX, nearY);
				var offset = networkCanvasRenderer.geometryState.busPortOffset(bus, portSide,
																			   networkCanvasRenderer.canvasGlyphScale);
				return {
					x: bus.x * sceneWidth + offset.x,
					y: bus.y * sceneHeight + offset.y,
					side: portSide
				};
			}
			return null;
		}
		function cable(a, b, color, route, bus, block, terminal) {
			if (!a || !b)
				return;
			if (route && route.length >= 2) {
				// Keep stored orthogonal bends, but use the router's exact endpoints.
				var firstPoint = route[0];
				a = {
					x: firstPoint.x * sceneWidth,
					y: firstPoint.y * sceneHeight
				};
				var finalPoint = route[route.length - 1];
				b = {
					x: finalPoint.x * sceneWidth,
					y: finalPoint.y * sceneHeight
				};
			}
			ctx.beginPath();
			ctx.moveTo(a.x, a.y);
			if (route && route.length >= 2) {
				var routeIndex = 1;
				if (networkCanvasRenderer.iecSymbolStyle && bus && route.length > 2) {
					var firstRoutePoint = {
						x: route[1].x * sceneWidth,
						y: route[1].y * sceneHeight
					};
					var busBend = networkCanvasRenderer.geometryState.busConnectionBend(bus, a, firstRoutePoint);
					ctx.lineTo(busBend.x, busBend.y);
					ctx.lineTo(firstRoutePoint.x, firstRoutePoint.y);
					routeIndex = 2;
				}
				for (var ri = routeIndex; ri < route.length - 1; ri++)
					ctx.lineTo(route[ri].x * sceneWidth, route[ri].y * sceneHeight);
			} else {
				var dx = b.x - a.x, dy = b.y - a.y;
				if (networkCanvasRenderer.iecSymbolStyle && bus) {
					var bend = networkCanvasRenderer.geometryState.busConnectionBend(bus, a, b);
					ctx.lineTo(bend.x, bend.y);
				} else if (Math.abs(dx) >= Math.abs(dy)) {
					var mx = (a.x + b.x) / 2;
					ctx.lineTo(mx, a.y);
					ctx.lineTo(mx, b.y);
				} else {
					var my = (a.y + b.y) / 2;
					ctx.lineTo(a.x, my);
					ctx.lineTo(b.x, my);
				}
			}
			ctx.lineTo(b.x, b.y);
			ctx.strokeStyle = color;
			ctx.stroke();
		}

		function componentPort(block, terminal) {
			var offset = networkCanvasRenderer.geometryState.componentPortOffset(block, terminal,
																				 networkCanvasRenderer.canvasGlyphScale);
			return {
				x: block.x * sceneWidth + offset.x,
				y: block.y * sceneHeight + offset.y
			};
		}
		ctx.setLineDash([]);
		ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor);
		for (var wi = 0; wi < blocksForPaint.length; wi++) {
			var block = blocksForPaint[wi], cx = block.x * sceneWidth, cy = block.y * sceneHeight;
			if (networkCanvasRenderer.geometryState.isOneTerminalBlock(block)) {
				var endpoint = componentPort(block, 0);
				var busSide = block.busPort === undefined || block.busPort < 0
						? networkCanvasRenderer.geometryState.onePortBusSide(block) : block.busPort;
				cable(busPort(block.bus, block.x, block.y, busSide), endpoint, block.kind === "source" ? (
																											 networkCanvasRenderer.darkTheme ? "#7eb8ff" : "#286bb4") : (
																											 networkCanvasRenderer.darkTheme ? "#54c8b0" : "#087e70"),
					  networkCanvasRenderer.geometryState.routeForPaint(block, block.bus, routesForPaint),
					  busForPaint(block.bus), block, 0);
			} else {
				var color = block.kind === "transformer"
						? (networkCanvasRenderer.darkTheme ? "#7eb8ff" : "#286bb4")
						: (networkCanvasRenderer.darkTheme ? "#54c8b0" : "#087e70");
				if (block.domain === "DC") color = "#c69bff";
				cable(busPort(block.from, block.x, block.y, block.fromBusPort), componentPort(block, 0), color,
					  networkCanvasRenderer.geometryState.routeForPaint(block, block.from, routesForPaint),
					  busForPaint(block.from), block, 0);
				cable(busPort(block.to, block.x, block.y, block.toBusPort), componentPort(block, 1), color,
					  networkCanvasRenderer.geometryState.routeForPaint(block, block.to, routesForPaint),
					  busForPaint(block.to), block, 1);
				if (block.emt3 && block.connections) {
					for (var terminal = 2; terminal < block.connections.length; terminal++)
						cable(busPort(block.connections[terminal], block.x, block.y), componentPort(block, terminal), color,
							  null, busForPaint(block.connections[terminal]));
				}
			}
		}
	}
}
