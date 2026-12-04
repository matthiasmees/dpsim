import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui

Rectangle {
    property var hostWindow
    property var controller
    property var actions: ({})
    property var shortcutHints: ({})
    property alias canvasItem: networkCanvas
    property alias viewportItem: canvasViewport
    property alias diagramItem: diagram
    property alias gridCanvasItem: gridCanvas
    property alias sceneItem: canvasScene
    property alias searchField: componentSearchField

					SplitView.fillWidth: true; SplitView.fillHeight: true; SplitView.minimumWidth: hostWindow.compact ? 300 : 360
					color: hostWindow.colorCanvas
					ColumnLayout {
						anchors.fill: parent; anchors.margins: hostWindow.compact ? 7 : 16; spacing: hostWindow.compact ? 5 : 10
						RowLayout {
							spacing: hostWindow.compact ? 4 : 12
							ToolButton {
								visible: !hostWindow.leftPanelExpanded
								text: "›"; font.pixelSize: 20; padding: 2
								Accessible.name: "Show component library"
								ToolTip.text: "Show component library"; ToolTip.visible: hovered
								onClicked: hostWindow.leftPanelExpanded = true
							}
							ColumnLayout { spacing: 2
							Label { text: hostWindow.isEmtCanvas() ? "Blank 3-phase EMT network" : (hostWindow.isGenericCxxExample() ? hostWindow.currentTemplate().name : (controller.templateId === "ieee9-pf" ? "IEEE 9-bus network" : (controller.templateId === "cim-import" ? (hostWindow.networkConfiguration.demoName || "Imported CIM demo network") : "Editable network"))); color: hostWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold }
								Label {
									visible: !hostWindow.compact
									text: ["ieee9-pf", "ieee39", "ieee118", "cim-import"].indexOf(controller.templateId) >= 0
										? "Demo case · changes reset when reopened; Save As keeps a copy"
										: (hostWindow.currentTemplate() ? hostWindow.currentTemplate().source : "DPsim C++ case")
									color: hostWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideRight
								}
							}
							Item { Layout.fillWidth: true }
							ToolButton {
								visible: !hostWindow.rightPanelExpanded
								text: "‹"; font.pixelSize: 20; padding: 2
								Accessible.name: "Show properties panel"
								ToolTip.text: "Show properties panel"; ToolTip.visible: hovered
								onClicked: hostWindow.rightPanelExpanded = true
							}
							Button {
								action: actions.autoLayout
								objectName: "canvasAutoLayoutButton"
								visible: !hostWindow.isEmtCanvas()
								text: controller.layouting ? (hostWindow.compact ? "…" : "Arranging…") : (hostWindow.compact ? "Auto" : "Auto layout")
								ToolTip.text: "Arrange buses and connected blocks"
								ToolTip.visible: hovered
							}
							TextField {
								id: componentSearchField
								objectName: "componentSearchField"
								visible: !hostWindow.isEmtCanvas() && !hostWindow.isGenericCxxExample()
								Layout.preferredWidth: hostWindow.compact ? 105 : 160
								placeholderText: "Find bus or component"
								Accessible.name: "Find a bus or component"
								font.pixelSize: 11
								onAccepted: {
									hostWindow.findCanvasComponent(text)
								}
							}
							Button { objectName: "canvasZoomOutButton"; text: "−"; onClicked: hostWindow.zoomCanvas(1 / 1.2); ToolTip.text: "Zoom out · " + shortcutHints.zoomOut.nativeText; ToolTip.visible: hovered }
							Label { text: Math.round(networkCanvas.scaleFactor * 100) + "%"; color: hostWindow.colorMuted; font.pixelSize: 10 }
							Button { objectName: "canvasZoomInButton"; text: "+"; onClicked: hostWindow.zoomCanvas(1.2); ToolTip.text: "Zoom in · " + shortcutHints.zoomIn.nativeText; ToolTip.visible: hovered }
						}
						Rectangle {
							id: diagram
							Layout.fillWidth: true; Layout.fillHeight: true; radius: 10
							color: hostWindow.colorPanel; border.color: hostWindow.colorLine
							property real scaleFactor: 0.9
				property int overviewBusCount: hostWindow.diagramBuses().length
				property int overviewColumns: Math.max(1, Math.ceil(Math.sqrt(overviewBusCount)))
				property int overviewRows: Math.max(1, Math.ceil(overviewBusCount / overviewColumns))
				property real layoutWidth: hostWindow.largeNetworkView() ? Math.max(canvasViewport.width, overviewColumns * 520, hostWindow.networkConfiguration.diagramCanvasWidth || 0, (hostWindow.networkConfiguration.genericTopology || {}).canvasWidth || 0) : Math.max(1600, canvasViewport.width, hostWindow.networkConfiguration.diagramCanvasWidth || 0, (hostWindow.networkConfiguration.genericTopology || {}).canvasWidth || 0)
				property real layoutHeight: hostWindow.largeNetworkView() ? Math.max(canvasViewport.height, overviewRows * 360, hostWindow.networkConfiguration.diagramCanvasHeight || 0, (hostWindow.networkConfiguration.genericTopology || {}).canvasHeight || 0) : Math.max(900, canvasViewport.height, hostWindow.networkConfiguration.diagramCanvasHeight || 0, (hostWindow.networkConfiguration.genericTopology || {}).canvasHeight || 0)
				Component.onCompleted: {
					if (hostWindow.largeNetworkView()) scaleFactor = 0.3
					if (!hostWindow.isEmtCanvas() && controller.projectPath.length === 0)
						hostWindow.requestTopologyLayout()
				}
							Flickable {
								id: canvasViewport
				objectName: "canvasViewport"
								anchors.fill: parent; anchors.margins: 12
								clip: true
								boundsBehavior: Flickable.StopAtBounds
								flickableDirection: Flickable.HorizontalAndVerticalFlick
								onMovementStarted: hostWindow.cancelCanvasAutoFit()
								contentWidth: Math.max(width, diagram.layoutWidth * diagram.scaleFactor)
								contentHeight: Math.max(height, diagram.layoutHeight * diagram.scaleFactor)
								ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
								ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
								Item {
									id: canvasScene
					objectName: "canvasScene"
									width: diagram.layoutWidth; height: diagram.layoutHeight
									scale: diagram.scaleFactor
									transformOrigin: Item.TopLeft
									x: Math.max(0, (canvasViewport.contentWidth - width * scale) / 2)
									y: Math.max(0, (canvasViewport.contentHeight - height * scale) / 2)
									Canvas {
										id: gridCanvas
						property bool viewportTiled: hostWindow.largeNetworkView()
						property real viewOriginX: viewportTiled ? Math.max(0, (canvasViewport.contentX - canvasScene.x) / Math.max(0.01, diagram.scaleFactor)) : 0
						property real viewOriginY: viewportTiled ? Math.max(0, (canvasViewport.contentY - canvasScene.y) / Math.max(0.01, diagram.scaleFactor)) : 0
						x: viewportTiled ? viewOriginX : 0
						y: viewportTiled ? viewOriginY : 0
										width: viewportTiled ? Math.max(1, canvasViewport.width) : canvasScene.width
										height: viewportTiled ? Math.max(1, canvasViewport.height) : canvasScene.height
										scale: viewportTiled ? 1 / Math.max(0.01, diagram.scaleFactor) : 1
										transformOrigin: Item.TopLeft
										onPaint: {
											var ctx = getContext("2d"); ctx.reset()
											var scale = Math.max(0.01, diagram.scaleFactor)
											if (viewportTiled) ctx.scale(scale, scale)
											var gridStep = 10 * Math.max(1, Math.ceil(8 / (10 * scale)))
											ctx.setLineDash([1 / scale, 9 / scale]); ctx.lineWidth = 0.75 / scale
											ctx.strokeStyle = hostWindow.dark ? "#273442" : "#dedcd5"
							var firstX = Math.ceil((viewOriginX + 0.001) / gridStep) * gridStep
							var firstY = Math.ceil((viewOriginY + 0.001) / gridStep) * gridStep
											var tileWidth = viewportTiled ? canvasViewport.width / scale : width
											var tileHeight = viewportTiled ? canvasViewport.height / scale : height
											for (var gx = firstX; gx < viewOriginX + tileWidth; gx += gridStep) { ctx.beginPath(); ctx.moveTo(gx - viewOriginX, 0); ctx.lineTo(gx - viewOriginX, tileHeight); ctx.stroke() }
											for (var gy = firstY; gy < viewOriginY + tileHeight; gy += gridStep) { ctx.beginPath(); ctx.moveTo(0, gy - viewOriginY); ctx.lineTo(tileWidth, gy - viewOriginY); ctx.stroke() }
										}
										onWidthChanged: requestPaint()
										onHeightChanged: requestPaint()
						onXChanged: requestPaint()
						onYChanged: requestPaint()
									}
							Canvas {
								id: networkCanvas
								objectName: "networkCanvas"
								property bool profileStressPaint: false
								property real stressPaintDurationMs: 0
				property var stressPaintMetrics: ({})
				property int overviewBusCount: hostWindow.largeNetworkView() ? hostWindow.diagramBuses().length : 0
				property int overviewComponentCount: hostWindow.largeNetworkView() ? hostWindow.componentBlocks().length : 0
							property real sceneWidth: canvasScene.width
							property real sceneHeight: canvasScene.height
							property bool viewportTiled: hostWindow.largeNetworkView()
							property real viewOriginX: viewportTiled ? Math.max(0, (canvasViewport.contentX - canvasScene.x) / Math.max(0.01, diagram.scaleFactor)) : 0
							property real viewOriginY: viewportTiled ? Math.max(0, (canvasViewport.contentY - canvasScene.y) / Math.max(0.01, diagram.scaleFactor)) : 0
							x: viewportTiled ? viewOriginX : 0
							y: viewportTiled ? viewOriginY : 0
										width: viewportTiled ? Math.max(1, canvasViewport.width) : canvasScene.width
										height: viewportTiled ? Math.max(1, canvasViewport.height) : canvasScene.height
										scale: viewportTiled ? 1 / Math.max(0.01, diagram.scaleFactor) : 1
										transformOrigin: Item.TopLeft
								z: 1
								property alias scaleFactor: diagram.scaleFactor
								onXChanged: requestPaint()
								onYChanged: requestPaint()
								onWidthChanged: requestPaint()
								onHeightChanged: requestPaint()
								onViewOriginXChanged: requestPaint()
								onViewOriginYChanged: requestPaint()
								onPaint: {
								var stressPaintStart = profileStressPaint ? Date.now() : 0
					var stressPhaseStart = stressPaintStart
					var stressPhases = stressPaintStart ? {} : null
				var stressConnectionCount = 0
				var stressRoutedConnectionCount = 0
				var stressRoutePointCount = 0
								var ctx = getContext("2d"); ctx.reset()
								ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor)
								if (viewportTiled) {
									ctx.scale(diagram.scaleFactor, diagram.scaleFactor)
									ctx.translate(-viewOriginX, -viewOriginY)
								}
									if (hostWindow.largeNetworkView()) {
										var cfg = hostWindow.networkConfiguration
									var buses = hostWindow.applyDragPreview(cfg.buses || [], "bus"), points = {}
									var blocks = hostWindow.applyDragPreview(hostWindow.componentBlocks(), "component"), centers = {}
									for (var bi = 0; bi < buses.length; bi++) points[buses[bi].id] = {x:buses[bi].x * sceneWidth, y:buses[bi].y * sceneHeight}
										function roundedRect(x, y, w, h, r) {
											ctx.beginPath()
											ctx.moveTo(x + r, y)
											ctx.lineTo(x + w - r, y); ctx.quadraticCurveTo(x + w, y, x + w, y + r)
											ctx.lineTo(x + w, y + h - r); ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h)
											ctx.lineTo(x + r, y + h); ctx.quadraticCurveTo(x, y + h, x, y + h - r)
											ctx.lineTo(x, y + r); ctx.quadraticCurveTo(x, y, x + r, y); ctx.closePath()
										}
										for (var pi = 0; pi < blocks.length; pi++) {
											var block = blocks[pi]
											centers[block.id] = {x:block.x * sceneWidth, y:block.y * sceneHeight}
										}
						if (stressPaintStart) {
							stressPhases.prepareMs = Date.now() - stressPhaseStart
							stressPhaseStart = Date.now()
						}
				var routes = cfg.diagramRoutes || {}
										function rectangleEdge(center, target, halfWidth, halfHeight) {
											var dx = target.x - center.x, dy = target.y - center.y
											var scale = Math.max(Math.abs(dx) / halfWidth, Math.abs(dy) / halfHeight, 1e-6)
											return {x:center.x + dx / scale, y:center.y + dy / scale}
										}
						var canvasScale = Math.max(0.01, diagram.scaleFactor)
						var inverseCanvasScale = 1 / canvasScale
						var viewportMargin = 72 * inverseCanvasScale
						var cullToViewport = viewportTiled
						var visibleSceneLeft = viewOriginX - viewportMargin
						var visibleSceneTop = viewOriginY - viewportMargin
						var visibleSceneRight = viewOriginX + canvasViewport.width * inverseCanvasScale + viewportMargin
						var visibleSceneBottom = viewOriginY + canvasViewport.height * inverseCanvasScale + viewportMargin
						var glyphScale = hostWindow.canvasGlyphScale()
						var iecSymbols = hostWindow.isIecSymbolStyle()
						var darkCanvas = hostWindow.dark
						var connectionGroups = []
						function drawConnection(block, busId, terminal) {
							var busPoint = points[busId], componentPoint = centers[block.id]
							if (!busPoint || !componentPoint) return
							if (stressPaintStart) stressConnectionCount++
							var color = block.kind === "transformer" || block.kind === "source"
								? (darkCanvas ? "#6398d7" : "#467fc2")
								: (darkCanvas ? "#3d9f91" : "#188b7c")
							// One-terminal assets can switch between horizontal and vertical
							// artwork as the bus moves, so rebuild their short connections
							// from the live ports instead of a layout-time route.
							var route = hostWindow.isOneTerminalBlock(block) ? null : hostWindow.routeForPaint(block, busId, routes)
							var hasRoute = route && route.length >= 2
							if (stressPaintStart && hasRoute) {
								stressRoutedConnectionCount++
								stressRoutePointCount += route.length
							}
							var start, end
							if (hasRoute) {
								start = {x:route[0].x * sceneWidth, y:route[0].y * sceneHeight}
								var finalRoutePoint = route[route.length - 1]
								end = {x:finalRoutePoint.x * sceneWidth, y:finalRoutePoint.y * sceneHeight}
								if (cullToViewport) {
									var routeBounds = hostWindow.routeBoundsForPaint(
										block.id, busId, route)
									var routeMinX = routeBounds.minX * sceneWidth
									var routeMaxX = routeBounds.maxX * sceneWidth
									var routeMinY = routeBounds.minY * sceneHeight
									var routeMaxY = routeBounds.maxY * sceneHeight
									if (routeMaxX < visibleSceneLeft || routeMinX > visibleSceneRight ||
										routeMaxY < visibleSceneTop || routeMinY > visibleSceneBottom) return
								}
							} else if (iecSymbols) {
								var bus = hostWindow.findBus(busId)
								var side = hostWindow.busPortSide(bus, block.x, block.y)
								var offset = hostWindow.busPortOffset(bus, side, glyphScale)
								start = {x: busPoint.x + offset.x, y: busPoint.y + offset.y}
								end = hostWindow.componentPortPosition(block, terminal, glyphScale)
							} else {
								start = rectangleEdge(busPoint, componentPoint, 56, 26)
								end = rectangleEdge(componentPoint, busPoint, 43, 20)
							}
							var path = [start]
							if (hasRoute) {
								for (var ri = 1; ri < route.length - 1; ri++)
									path.push({x:route[ri].x * sceneWidth, y:route[ri].y * sceneHeight})
							} else if (iecSymbols) {
								// Follow the rotated symbol axis with a single local elbow.
								var componentSide = hostWindow.componentPortSide(block, terminal)
								if (componentSide === 0 || componentSide === 1) path.push({x:start.x, y:end.y})
								else path.push({x:end.x, y:start.y})
							} else {
								var midX = (start.x + end.x) / 2
								path.push({x:midX, y:start.y}, {x:midX, y:end.y})
							}
							path.push(end)
							if (cullToViewport && !hasRoute) {
								var minX = path[0].x, maxX = path[0].x
								var minY = path[0].y, maxY = path[0].y
								for (var bp = 1; bp < path.length; bp++) {
									minX = Math.min(minX, path[bp].x); maxX = Math.max(maxX, path[bp].x)
									minY = Math.min(minY, path[bp].y); maxY = Math.max(maxY, path[bp].y)
								}
								if (maxX < visibleSceneLeft || minX > visibleSceneRight ||
									maxY < visibleSceneTop || minY > visibleSceneBottom) return
							}
							var dashed = block.kind === "transformer"
							var group = connectionGroups.length ? connectionGroups[connectionGroups.length - 1] : null
							if (!group || group.color !== color || group.dashed !== dashed) {
								group = {color:color, dashed:dashed, paths:[]}
								connectionGroups.push(group)
							}
							group.paths.push(path)
						}
						for (var wi = 0; wi < blocks.length; wi++) {
							var wiredBlock = blocks[wi]
							if (wiredBlock.from && wiredBlock.to) {
								drawConnection(wiredBlock, wiredBlock.from, 0)
								drawConnection(wiredBlock, wiredBlock.to, 1)
							} else if (wiredBlock.bus) drawConnection(wiredBlock, wiredBlock.bus, 0)
						}
						for (var gi = 0; gi < connectionGroups.length; gi++) {
							var connectionGroup = connectionGroups[gi]
							ctx.beginPath()
							for (var gp = 0; gp < connectionGroup.paths.length; gp++) {
								var connectionPath = connectionGroup.paths[gp]
								ctx.moveTo(connectionPath[0].x, connectionPath[0].y)
								for (var gpi = 1; gpi < connectionPath.length; gpi++)
									ctx.lineTo(connectionPath[gpi].x, connectionPath[gpi].y)
							}
							ctx.strokeStyle = connectionGroup.color
							ctx.lineWidth = 1.5 * inverseCanvasScale
							ctx.setLineDash(connectionGroup.dashed ? [6 * inverseCanvasScale, 4 * inverseCanvasScale] : [])
							ctx.stroke()
						}
						ctx.setLineDash([])

						if (stressPaintStart) {
							stressPhases.connectionsMs = Date.now() - stressPhaseStart
							stressPhaseStart = Date.now()
						}
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ci2 = 0; ci2 < blocks.length; ci2++) {
											var component = blocks[ci2], componentCenter = centers[component.id]
											if (!componentCenter) continue
											if (cullToViewport && (componentCenter.x < visibleSceneLeft || componentCenter.x > visibleSceneRight ||
												componentCenter.y < visibleSceneTop || componentCenter.y > visibleSceneBottom)) continue
											var componentWidth = 86, componentHeight = 40
											var componentColor = component.kind === "source" || component.kind === "transformer"
												? (darkCanvas ? "#6398d7" : "#467fc2")
												: (darkCanvas ? "#3d9f91" : "#188b7c")
											if (iecSymbols && canvasScale < 0.08) {
												ctx.beginPath()
												ctx.arc(componentCenter.x, componentCenter.y, 2.5 / Math.max(0.02, canvasScale), 0, Math.PI * 2)
												ctx.fillStyle = componentColor; ctx.fill()
												continue
											}
							if (!iecSymbols) {
								roundedRect(componentCenter.x - componentWidth / 2, componentCenter.y - componentHeight / 2, componentWidth, componentHeight, 5)
								ctx.fillStyle = component.kind === "source" ? hostWindow.colorAccentSoft : hostWindow.colorRaised; ctx.fill()
								ctx.lineWidth = component.id === hostWindow.selectedComponentId ? 3 : 1.5
								ctx.strokeStyle = component.id === hostWindow.selectedComponentId ? hostWindow.colorWarning : componentColor; ctx.stroke()
							}
											var componentLabel = component.title || component.id
											if (componentLabel === "PiLine") componentLabel = "Line " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "Transformer") componentLabel = "Transformer " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "PQ Load") componentLabel = "Load " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "Generator") componentLabel = "Generator " + (component.id.match(/\d+$/) || [""])[0]
							if (!iecSymbols) {
								ctx.fillStyle = hostWindow.colorText; ctx.font = "13px sans-serif"; ctx.fillText(componentLabel, componentCenter.x, componentCenter.y, componentWidth - 8)
							}
										}
						if (stressPaintStart) {
							stressPhases.componentsMs = Date.now() - stressPhaseStart
							stressPhaseStart = Date.now()
						}
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ni = 0; ni < buses.length; ni++) {
											var node = buses[ni], point = points[node.id]
											if (cullToViewport && (point.x < visibleSceneLeft || point.x > visibleSceneRight ||
												point.y < visibleSceneTop || point.y > visibleSceneBottom)) continue
											var busWidth = 112, busHeight = 52
												if (iecSymbols && canvasScale < 0.08) {
													var busHalfLength = Math.max(50, Number(node.busbarLength || 100)) / 2
													ctx.beginPath()
														if (hostWindow.busRotationSteps(node) % 2) {
														ctx.moveTo(point.x, point.y - busHalfLength); ctx.lineTo(point.x, point.y + busHalfLength)
													} else {
														ctx.moveTo(point.x - busHalfLength, point.y); ctx.lineTo(point.x + busHalfLength, point.y)
													}
													ctx.strokeStyle = node.id === hostWindow.selectedBusId ? hostWindow.colorAccent : hostWindow.colorBlue
													ctx.lineWidth = 2 / Math.max(0.02, canvasScale); ctx.stroke()
													continue
												}
							if (!iecSymbols) {
								roundedRect(point.x - busWidth / 2, point.y - busHeight / 2, busWidth, busHeight, 6)
								ctx.fillStyle = node.id === hostWindow.selectedBusId ? hostWindow.colorAccentSoft : hostWindow.colorPanel; ctx.fill()
								ctx.lineWidth = 2; ctx.strokeStyle = node.id === hostWindow.selectedBusId ? hostWindow.colorAccent : hostWindow.colorBlue; ctx.stroke()
								ctx.fillStyle = hostWindow.colorText; ctx.font = "17px sans-serif"; ctx.fillText(node.name || node.id, point.x, point.y, busWidth - 8)
							}
										}
									ctx.fillStyle = hostWindow.colorMuted; ctx.font = "10px sans-serif"; ctx.textAlign = "left"; ctx.fillText("Large network · click a bus to inspect", viewOriginX + 10, viewOriginY + 14)
					if (stressPaintStart) {
						stressPhases.busesMs = Date.now() - stressPhaseStart
						stressPhases.connectionCount = stressConnectionCount
						stressPhases.routedConnectionCount = stressRoutedConnectionCount
						stressPhases.routePointCount = stressRoutePointCount
						stressPaintDurationMs = Date.now() - stressPaintStart
						stressPaintMetrics = stressPhases
					}
										return
									}
									var busesForPaint = hostWindow.applyDragPreview(hostWindow.diagramBuses(), "bus")
									var blocksForPaint = hostWindow.applyDragPreview(hostWindow.componentBlocks(), "component")
									var busesForPaintById = Object.create(null)
									for (var busIndex = 0; busIndex < busesForPaint.length; busIndex++) {
										var indexedBus = busesForPaint[busIndex]
										if (busesForPaintById[indexedBus.id] === undefined)
											busesForPaintById[indexedBus.id] = indexedBus
									}
			var genericTopology = hostWindow.networkConfiguration.genericTopology || {}
								var routesForPaint = hostWindow.isGenericCxxExample() ? (genericTopology.routes || {}) : (hostWindow.networkConfiguration.diagramRoutes || {})
									function busPort(busId, nearX, nearY, explicitPort) {
										var bus = busesForPaintById[busId]
										if (bus) {
				if (hostWindow.isIecSymbolStyle())
									var portSide = explicitPort
									var allowedSides = hostWindow.busPortIndices(bus)
									if (allowedSides.indexOf(portSide) < 0)
										portSide = hostWindow.busPortSide(bus, nearX, nearY)
								var offset = hostWindow.busPortOffset(bus, portSide, hostWindow.canvasGlyphScale())
								return {x: bus.x * sceneWidth + offset.x, y: bus.y * sceneHeight + offset.y, side: portSide}
												var port = explicitPort
												if (port === undefined || port < 0 || port > 3) {
													port = hostWindow.busPortSide(bus, nearX, nearY)
												}
							if (port === 0) return {x:bus.x * sceneWidth - 32, y:bus.y * sceneHeight}
							if (port === 1) return {x:bus.x * sceneWidth + 32, y:bus.y * sceneHeight}
							if (port === 2) return {x:bus.x * sceneWidth, y:bus.y * sceneHeight - 17}
							return {x:bus.x * sceneWidth, y:bus.y * sceneHeight + 17}
						}
										return null
									}
					function cable(a, b, color, route, bus, block, terminal) {
						if (!a || !b) return
						if (route && route.length >= 2) {
							// Keep stored orthogonal bends, but use the router's exact endpoints.
							var firstPoint = route[0]
							a = {x:firstPoint.x * sceneWidth, y:firstPoint.y * sceneHeight}
							var finalPoint = route[route.length - 1]
							b = {x:finalPoint.x * sceneWidth, y:finalPoint.y * sceneHeight}
						}
						ctx.beginPath(); ctx.moveTo(a.x, a.y)
						if (route && route.length >= 2) {
							var routeIndex = 1
							if (hostWindow.isIecSymbolStyle() && bus && route.length > 2) {
								var firstRoutePoint = {x:route[1].x * sceneWidth, y:route[1].y * sceneHeight}
								var busBend = hostWindow.busConnectionBend(bus, a, firstRoutePoint)
								ctx.lineTo(busBend.x, busBend.y)
								ctx.lineTo(firstRoutePoint.x, firstRoutePoint.y)
								routeIndex = 2
							}
							for (var ri = routeIndex; ri < route.length - 1; ri++)
								ctx.lineTo(route[ri].x * sceneWidth, route[ri].y * sceneHeight)
						} else {
							var dx = b.x - a.x, dy = b.y - a.y
							if (hostWindow.isIecSymbolStyle() && bus) {
								var bend = hostWindow.busConnectionBend(bus, a, b)
								ctx.lineTo(bend.x, bend.y)
							} else if (Math.abs(dx) >= Math.abs(dy)) {
								var mx = (a.x + b.x) / 2
								ctx.lineTo(mx, a.y); ctx.lineTo(mx, b.y)
							} else {
								var my = (a.y + b.y) / 2
								ctx.lineTo(a.x, my); ctx.lineTo(b.x, my)
							}
						}
						ctx.lineTo(b.x, b.y); ctx.strokeStyle = color; ctx.stroke()
					}

					function componentPort(block, terminal) {
						var offset = hostWindow.componentPortOffset(block, terminal, hostWindow.canvasGlyphScale())
									return {x:block.x * sceneWidth + offset.x, y:block.y * sceneHeight + offset.y}
									}
									ctx.setLineDash([]); ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor)
									for (var wi = 0; wi < blocksForPaint.length; wi++) {
									var block = blocksForPaint[wi], cx = block.x * sceneWidth, cy = block.y * sceneHeight
										if (hostWindow.isOneTerminalBlock(block)) {
											var endpoint = componentPort(block, 0)
											var busSide = block.busPort === undefined || block.busPort < 0 ? hostWindow.onePortBusSide(block) : block.busPort
							cable(busPort(block.bus, block.x, block.y, busSide), endpoint, block.kind === "source" ? (hostWindow.dark ? "#7eb8ff" : "#286bb4") : (hostWindow.dark ? "#54c8b0" : "#087e70"), hostWindow.routeForPaint(block, block.bus, routesForPaint), hostWindow.findBus(block.bus), block, 0)
										}
										else {
											var color = block.kind === "transformer" ? (hostWindow.dark ? "#7eb8ff" : "#286bb4") : (hostWindow.dark ? "#54c8b0" : "#087e70")
							cable(busPort(block.from, block.x, block.y, block.fromBusPort), componentPort(block, 0), color, hostWindow.routeForPaint(block, block.from, routesForPaint), hostWindow.findBus(block.from), block, 0)
							cable(busPort(block.to, block.x, block.y, block.toBusPort), componentPort(block, 1), color, hostWindow.routeForPaint(block, block.to, routesForPaint), hostWindow.findBus(block.to), block, 1)
												if (block.emt3 && block.connections) {
													for (var terminal = 2; terminal < block.connections.length; terminal++)
														cable(busPort(block.connections[terminal], block.x, block.y), componentPort(block, terminal), color, null, hostWindow.findBus(block.connections[terminal]))
												}
										}
									}
								}
							Repeater {
								model: hostWindow.largeNetworkView() && hostWindow.isIecSymbolStyle() ? hostWindow.networkConfiguration.buses || [] : []
								z: 3.2
								delegate: Loader {
					objectName: "overviewBus-" + bus.id
									property var bus: modelData
						property real glyphScale: hostWindow.canvasGlyphScale() * networkCanvas.scaleFactor
					// The repeater covers the whole network, while only a small slice
					// is visible at the initial zoom. Avoid loading every SVG at once.
					active: networkCanvas.scaleFactor >= 0.08 && x + width >= 0 && y + height >= 0 && x <= canvasViewport.width && y <= canvasViewport.height
					asynchronous: true
						width: hostWindow.busGlyphWidth(bus) * glyphScale
						height: hostWindow.busGlyphHeight(bus) * glyphScale
						x: (bus.x * networkCanvas.sceneWidth - networkCanvas.viewOriginX) * networkCanvas.scaleFactor - width / 2
						y: (bus.y * networkCanvas.sceneHeight - networkCanvas.viewOriginY) * networkCanvas.scaleFactor - height / 2
									sourceComponent: Component {
										Item {
											anchors.fill: parent
											property var bus: parent.bus
											property real glyphScale: parent.glyphScale
						SymbolImage { anchors.centerIn: parent; width: hostWindow.busGlyphWidth(bus) * parent.glyphScale; height: hostWindow.busGlyphHeight(bus) * parent.glyphScale; source: hostWindow.busSymbolUrl(bus); tint: hostWindow.componentSymbolTint("bus") }
										Label { anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; visible: !hostWindow.largeNetworkView() || networkCanvas.scaleFactor >= 0.08; text: bus.name || bus.id; color: hostWindow.colorText; font.pixelSize: hostWindow.largeNetworkView() ? Math.max(9, 12 * hostWindow.canvasFontScale) : 12 * hostWindow.canvasFontScale * parent.glyphScale; font.weight: Font.DemiBold }
										}
									}
								}
							}
							Repeater {
								model: hostWindow.largeNetworkView() && hostWindow.isIecSymbolStyle() ? hostWindow.componentBlocks() : []
								z: 3.3
								delegate: Loader {
					objectName: "overviewComponent-" + block.id
									property var block: modelData
						property real glyphScale: hostWindow.canvasGlyphScale() * networkCanvas.scaleFactor
					// Keep off-screen equipment delegates dormant until the user pans
					// them into view. This is especially important for IEEE118 imports.
					active: networkCanvas.scaleFactor >= 0.08 && x + width >= 0 && y + height >= 0 && x <= canvasViewport.width && y <= canvasViewport.height
					asynchronous: true
									width: hostWindow.componentGlyphWidth(block) * glyphScale
									height: hostWindow.componentGlyphHeight(block) * glyphScale
						x: (block.x * networkCanvas.sceneWidth - networkCanvas.viewOriginX) * networkCanvas.scaleFactor - width / 2
						y: (block.y * networkCanvas.sceneHeight - networkCanvas.viewOriginY) * networkCanvas.scaleFactor - height / 2
									sourceComponent: Component {
										Item {
											anchors.fill: parent
											property var block: parent.block
											property real glyphScale: parent.glyphScale
										SymbolImage { anchors.centerIn: parent; width: hostWindow.componentSymbolImageWidth(block) * hostWindow.blockSizeScale * parent.glyphScale; height: hostWindow.componentSymbolImageHeight(block) * hostWindow.blockSizeScale * parent.glyphScale; source: hostWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block); tint: hostWindow.componentSymbolTint(block.kind, block.title, block.symbolKind); symbolRotation: hostWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind) ? 0 : (block.rotationDeg || 0) }
											Repeater {
												model: hostWindow.isOneTerminalBlock(block) ? 1 : 2
												delegate: Rectangle {
													property var offset: hostWindow.componentPortOffset(block, index, hostWindow.canvasGlyphScale())
													width: Math.max(2, 7 * parent.glyphScale); height: width; radius: width / 2
													x: parent.width / 2 + offset.x * networkCanvas.scaleFactor - width / 2
													y: parent.height / 2 + offset.y * networkCanvas.scaleFactor - height / 2
													color: block.kind === "transformer" || block.kind === "source" ? hostWindow.colorBlue : hostWindow.colorAccent
												}
											}
						Label {
							property bool verticalPorts: hostWindow.componentHasVerticalPorts(block)
							x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
							y: verticalPorts ? (parent.height - height) / 2 : parent.height
							visible: !hostWindow.largeNetworkView() || networkCanvas.scaleFactor >= 0.08
							text: block.title || block.id; color: hostWindow.colorText
							font.pixelSize: hostWindow.largeNetworkView() ? Math.max(9, 11 * hostWindow.canvasFontScale) : 11 * hostWindow.canvasFontScale * parent.glyphScale
							font.weight: Font.DemiBold; elide: Text.ElideRight
							width: Math.max(parent.width, hostWindow.largeNetworkView() ? 88 : 88 * parent.glyphScale)
							horizontalAlignment: Text.AlignHCenter
						}
										}
									}
								}
							}
							Rectangle {
							x: networkCanvas.x; y: networkCanvas.y
								width: networkCanvas.width; height: networkCanvas.height
								z: 6
								visible: hostWindow.isGenericCxxExample() && hostWindow.diagramBuses().length === 0
								color: hostWindow.colorCanvas
								Column {
									anchors.centerIn: parent; width: Math.min(parent.width - 80, 520); spacing: 10
									Label { width: parent.width; text: "Run this C++ example to render its topology"; color: hostWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
									Label { width: parent.width; text: "The GUI will draw its buses, component blocks and connections natively. Examples without a SystemTopology will show no network."; color: hostWindow.colorMuted; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
								}
							}
							Rectangle {
								x: networkCanvas.x; y: networkCanvas.y
								width: networkCanvas.width; height: networkCanvas.height
								z: 7
								visible: hostWindow.isCppReadonly()
								color: hostWindow.colorCanvas
								ColumnLayout {
									anchors.fill: parent; anchors.margins: 18; spacing: 8
									Label {
										Layout.fillWidth: true
										text: (hostWindow.networkConfiguration.demoName || "DPsim C++ source") + " · read-only"
										color: hostWindow.colorText; font.pixelSize: 14; font.weight: Font.DemiBold
									}
									Label {
										Layout.fillWidth: true
										text: hostWindow.networkConfiguration.cppSourcePath || ""
										color: hostWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideMiddle
									}
									ScrollView {
										Layout.fillWidth: true; Layout.fillHeight: true; clip: true
										TextArea {
											objectName: "readOnlyCppSourceView"
											text: hostWindow.networkConfiguration.cppSourceText || ""
											readOnly: true; selectByMouse: true; wrapMode: TextEdit.NoWrap
											font.family: "monospace"; font.pixelSize: 11; color: hostWindow.colorText
										}
									}
								}
							}
								Connections {
									target: hostWindow
									function onDarkChanged() { gridCanvas.requestPaint(); networkCanvas.requestPaint() }
								}
								Connections {
									target: controller
									function onCanvasAppearanceChanged() { networkCanvas.requestPaint() }
								function onConfigurationChanged() {
									hostWindow.networkConfiguration = controller.configuration
									hostWindow.routeBoundsCache = Object.create(null)
					hostWindow.refreshParameterTableData()
									networkCanvas.requestPaint()
									if (hostWindow.selectedComponentId && !hostWindow.isGenericCxxExample() && !hostWindow.selectedComponentData()) {
										hostWindow.selectedComponentId = ""
										hostWindow.selectedComponentKind = ""
									}
								}
									function onTemplateChanged() {
									hostWindow.routeBoundsCache = Object.create(null)
										hostWindow.selectedComponentId = ""
										hostWindow.selectedComponentKind = ""
										hostWindow.pendingWire = null
										if (hostWindow.isCppReadonly()) {
											hostWindow.selectedBusId = ""
											hostWindow.selectedName = hostWindow.networkConfiguration.demoName || "DPsim C++ source"
											networkCanvas.requestPaint()
											return
										}
										if (hostWindow.isGenericCxxExample()) {
											hostWindow.selectedBusId = ""
											hostWindow.selectedName = hostWindow.currentTemplate().name
											networkCanvas.requestPaint()
											return
										}
											if (Number(hostWindow.networkConfiguration.diagramCanvasWidth || 0) > 0 &&
												Number(hostWindow.networkConfiguration.diagramCanvasHeight || 0) > 0)
												hostWindow.applyCanvasViewFit()
											else diagram.scaleFactor = hostWindow.largeNetworkView() ? 0.3 : 0.9
									Qt.callLater(function() { canvasViewport.contentX = 0; canvasViewport.contentY = 0 })
										var availableBuses = hostWindow.networkConfiguration.buses || []
										if (controller.templateId === "ieee9-pf") hostWindow.selectNode("BUS5", "Bus 5")
										else if (availableBuses.length > 0) hostWindow.selectNode(availableBuses[0].id, availableBuses[0].name)
					Qt.callLater(function() {
						if (!hostWindow.isEmtCanvas() && !hostWindow.isGenericCxxExample() && controller.projectPath.length === 0)
							hostWindow.requestTopologyLayout()
					})
										networkCanvas.requestPaint()
									}
								}
								MouseArea {
									objectName: "emptyCanvasContextArea"
									anchors.fill: networkCanvas
									z: 1.5
									acceptedButtons: Qt.RightButton
								onClicked: function(mouse) {
									hostWindow.openCanvasContextMenu(this, mouse.x, mouse.y)
								}
								}
								Repeater {
								objectName: "networkBusRepeater"
								model: hostWindow.largeNetworkView() ? [] : hostWindow.diagramBuses()
									z: 2
									delegate: Item {
										id: nodeDelegate
						objectName: "networkBus-" + bus.id
										property var bus: modelData
										property bool isSelected: hostWindow.selectedBusId === bus.id
						width: hostWindow.busGlyphWidth(bus); height: hostWindow.busGlyphHeight(bus)
							x: networkCanvas.x + bus.x * networkCanvas.sceneWidth - width/2
							y: networkCanvas.y + bus.y * networkCanvas.sceneHeight - height/2
										onXChanged: busMouseArea.updateWirePreview()
										onYChanged: busMouseArea.updateWirePreview()
										Rectangle {
										anchors.centerIn: parent; width: 64 * hostWindow.blockSizeScale; height: 34 * hostWindow.blockSizeScale; radius: 6
									visible: !hostWindow.isIecSymbolStyle()
											color: nodeDelegate.isSelected ? hostWindow.colorAccentSoft : hostWindow.colorPanel
											border.width: hostWindow.hasValidationIssue(bus.id) ? 3 : 2; border.color: hostWindow.hasValidationIssue(bus.id) ? hostWindow.colorWarning : (nodeDelegate.isSelected ? hostWindow.colorAccent : hostWindow.colorBlue)
											Label {
												objectName: "networkBusLabel-" + bus.id
												visible: !hostWindow.isIecSymbolStyle()
												anchors.fill: parent; leftPadding: 13
												z: 2
												text: bus.name || bus.id
												color: hostWindow.colorText
												font.pixelSize: 10 * hostWindow.canvasFontScale; font.weight: Font.DemiBold
												horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
											}
										SymbolImage { visible: !hostWindow.isIecSymbolStyle(); anchors.left: parent.left; anchors.leftMargin: 5; anchors.verticalCenter: parent.verticalCenter; width: 8; height: 22; source: hostWindow.componentSymbolUrl("bus"); tint: hostWindow.componentSymbolTint("bus") }
										}
										SymbolImage {
										visible: hostWindow.isIecSymbolStyle()
										anchors.centerIn: parent; width: 100 * hostWindow.blockSizeScale; height: 100 * hostWindow.blockSizeScale
										source: hostWindow.busSymbolUrl(bus); tint: hostWindow.componentSymbolTint("bus")
								}
									Label {
									visible: hostWindow.isIecSymbolStyle()
									anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top
									width: parent.width; elide: Text.ElideRight
									text: bus.name || bus.id; color: hostWindow.colorText
									font.pixelSize: 9 * hostWindow.canvasFontScale; font.weight: Font.DemiBold
									horizontalAlignment: Text.AlignHCenter
								}
						Repeater {
							model: hostWindow.busPortIndices(bus)
							delegate: Rectangle {
								property int portIndex: modelData
								width: 8; height: 8; radius: 4
									x: hostWindow.busPortMarkerX(bus, portIndex, parent.width) - width / 2
									y: hostWindow.busPortMarkerY(bus, portIndex, parent.height) - height / 2
								color: hostWindow.colorBlue; border.color: hostWindow.colorPanel; z: 4
							}
						}
										MouseArea {
											id: busMouseArea
							objectName: "networkBusDragArea-" + bus.id
							property real pressDelegateX: 0
							property real pressDelegateY: 0
											anchors.fill: parent
											preventStealing: true
										acceptedButtons: Qt.LeftButton | Qt.RightButton
							onPressed: {
								hostWindow.dragCommitInProgress = false
								pressDelegateX = nodeDelegate.x
								pressDelegateY = nodeDelegate.y
							}
													cursorShape: Qt.OpenHandCursor
												drag.target: nodeDelegate
												drag.smoothed: false
												function updateWirePreview() {
												if (pressed && !hostWindow.dragCommitInProgress) {
													var position = hostWindow.normalizedCanvasCenter(nodeDelegate)
													hostWindow.previewDraggedBlock("bus", bus.id, position.x, position.y)
												}
											}
							drag.minimumX: -nodeDelegate.width / 2
							drag.maximumX: networkCanvas.sceneWidth - nodeDelegate.width / 2
							drag.minimumY: -nodeDelegate.height / 2
							drag.maximumY: networkCanvas.sceneHeight - nodeDelegate.height / 2
												onPositionChanged: updateWirePreview()
											onReleased: {
											hostWindow.dragCommitInProgress = true
											hostWindow.finishDraggedBlock()
												if (Math.abs(nodeDelegate.x - pressDelegateX) > 2.0 || Math.abs(nodeDelegate.y - pressDelegateY) > 2.0) {
								var position = hostWindow.normalizedCanvasCenter(nodeDelegate)
													controller.moveBus(bus.id, position.x, position.y)
													}
											}
											onCanceled: hostWindow.finishDraggedBlock()
									onClicked: function(mouse) {
											if (mouse.button === Qt.RightButton) {
												hostWindow.openBusContextMenu(bus.id, bus.name, busMouseArea, mouse.x, mouse.y)
											} else {
												var port = hostWindow.nearestBusPort(bus, mouse.x, mouse.y, nodeDelegate.width, nodeDelegate.height)
												if (port >= 0) {
													if (hostWindow.pendingWire && hostWindow.pendingWire.kind !== "bus") hostWindow.connectPending(bus.id, port)
													else hostWindow.startBusWire(bus.id, port)
												} else hostWindow.selectNode(bus.id, bus.name)
											}
										}
										ToolTip.text: hostWindow.pendingWire ? "Connect here" : bus.name + " · drag to rearrange · right-click to remove added buses"; ToolTip.visible: containsMouse
										}
										Repeater {
							model: hostWindow.busPortIndices(bus)
											delegate: MouseArea {
												property int portIndex: modelData
						width: 24; height: 24; cursorShape: Qt.CrossCursor; z: 10
						x: hostWindow.busPortMarkerX(bus, portIndex, parent.width) - width / 2
						y: hostWindow.busPortMarkerY(bus, portIndex, parent.height) - height / 2
												onClicked: {
													if (hostWindow.pendingWire && hostWindow.pendingWire.kind !== "bus") hostWindow.connectPending(bus.id, portIndex)
													else hostWindow.startBusWire(bus.id, portIndex)
												}
												ToolTip.text: ["Left bus port", "Right bus port", "Top bus port", "Bottom bus port"][portIndex]
												ToolTip.visible: containsMouse
											}
										}
									}
								}
							}
							Repeater {
								objectName: "networkComponentRepeater"
								model: hostWindow.largeNetworkView() ? [] : hostWindow.componentBlocks()
									z: 3
								delegate: Item {
									id: componentDelegate
					objectName: "networkComponent-" + block.id
									property var block: modelData
					width: hostWindow.componentGlyphWidth(block); height: hostWindow.componentGlyphHeight(block)
							x: networkCanvas.x + block.x * networkCanvas.sceneWidth - width / 2
							y: networkCanvas.y + block.y * networkCanvas.sceneHeight - height / 2
									onXChanged: componentMouseArea.updateWirePreview()
									onYChanged: componentMouseArea.updateWirePreview()
										Rectangle {
											visible: !hostWindow.isIecSymbolStyle()
											objectName: "legacyComponentCard-" + block.id
										anchors.centerIn: parent
										width: hostWindow.isIecSymbolStyle() ? parent.width : 76 * hostWindow.blockSizeScale
										height: hostWindow.isIecSymbolStyle() ? parent.height : 38 * hostWindow.blockSizeScale
										radius: 7
										rotation: hostWindow.isIecSymbolStyle() ? 0 : (block.rotationDeg || 0)
										color: hostWindow.pendingWire && hostWindow.pendingWire.id === block.id ? hostWindow.colorAccentSoft : (hostWindow.selectedComponentId === block.id ? hostWindow.colorAccentSoft : (block.kind === "source" ? hostWindow.colorAccentSoft : hostWindow.colorRaised))
										border.width: hostWindow.hasValidationIssue(block.id) ? 3 : 2; border.color: hostWindow.hasValidationIssue(block.id) || hostWindow.selectedComponentId === block.id ? hostWindow.colorWarning : (block.kind === "transformer" ? hostWindow.colorBlue : (block.kind === "source" ? hostWindow.colorBlue : hostWindow.colorAccent))
										Column {
										anchors.centerIn: parent; spacing: 0
										SymbolImage { anchors.horizontalCenter: parent.horizontalCenter; width: 25 * hostWindow.blockSizeScale; height: 16 * hostWindow.blockSizeScale; source: hostWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind); tint: hostWindow.componentSymbolTint(block.kind, block.title, block.symbolKind) }
										Label { anchors.horizontalCenter: parent.horizontalCenter; text: block.title; color: hostWindow.colorText; font.pixelSize: 9 * hostWindow.canvasFontScale; font.weight: Font.DemiBold; elide: Text.ElideRight; width: 72 * hostWindow.blockSizeScale; horizontalAlignment: Text.AlignHCenter }
										Label { width: 72 * hostWindow.blockSizeScale; anchors.horizontalCenter: parent.horizontalCenter; text: block.generic ? block.id : (hostWindow.isOneTerminalBlock(block) ? (block.bus || "connect") : (block.from && block.to ? block.from + " ↔ " + block.to : "connect ports")); color: hostWindow.colorMuted; font.pixelSize: 7 * hostWindow.canvasFontScale; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter }
										}
									}
										SymbolImage {
										visible: hostWindow.isIecSymbolStyle()
										anchors.centerIn: parent; width: hostWindow.componentSymbolImageWidth(block) * hostWindow.blockSizeScale; height: hostWindow.componentSymbolImageHeight(block) * hostWindow.blockSizeScale
										source: hostWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block); tint: hostWindow.componentSymbolTint(block.kind, block.title, block.symbolKind)
										symbolRotation: hostWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind) ? 0 : (block.rotationDeg || 0)
									}
									Label {
										visible: hostWindow.isIecSymbolStyle()
						property bool verticalPorts: hostWindow.componentHasVerticalPorts(block)
						x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
						y: verticalPorts ? (parent.height - height) / 2 : parent.height
										text: block.title || block.id; color: hostWindow.colorText
										font.pixelSize: 8 * hostWindow.canvasFontScale; font.weight: Font.DemiBold
									elide: Text.ElideRight; width: hostWindow.componentLabelWidth(block); horizontalAlignment: Text.AlignHCenter
									}
										Repeater {
										model: hostWindow.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
										delegate: Item {
							objectName: "networkComponentPort-" + block.id + "-" + index
											property int terminal: index
											property var portOffset: hostWindow.componentPortOffset(block, terminal)
											width: 28; height: 28
											x: parent.width / 2 + portOffset.x - width / 2
											y: parent.height / 2 + portOffset.y - height / 2
											z: 5
											Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: block.kind === "transformer" || block.kind === "source" ? hostWindow.colorBlue : hostWindow.colorAccent }
											MouseArea {
								objectName: "networkComponentPortHitArea-" + block.id + "-" + terminal
								anchors.fill: parent; visible: !block.locked; z: 10
												cursorShape: Qt.CrossCursor
												onClicked: hostWindow.handleComponentPort(block, terminal)
												ToolTip.text: "Connect terminal " + (terminal + 1) + " to a bus"; ToolTip.visible: containsMouse
											}
										}
									}
									MouseArea {
										id: componentMouseArea
										objectName: "networkComponentDragArea-" + block.id
						property real pressDelegateX: 0
						property real pressDelegateY: 0
										anchors.fill: parent
										preventStealing: true
										acceptedButtons: Qt.LeftButton | Qt.RightButton
						onPressed: {
							hostWindow.dragCommitInProgress = false
							pressDelegateX = componentDelegate.x
							pressDelegateY = componentDelegate.y
						}
						drag.target: componentDelegate
										drag.smoothed: false
										function updateWirePreview() {
												if (pressed && !hostWindow.dragCommitInProgress) {
													var position = hostWindow.normalizedCanvasCenter(componentDelegate)
													hostWindow.previewDraggedBlock("component", block.id, position.x, position.y)
												}
											}
										drag.minimumX: -componentDelegate.width / 2
									drag.maximumX: networkCanvas.sceneWidth - componentDelegate.width / 2
										drag.minimumY: -componentDelegate.height / 2
									drag.maximumY: networkCanvas.sceneHeight - componentDelegate.height / 2
										onPositionChanged: updateWirePreview()
										onReleased: {
										hostWindow.dragCommitInProgress = true
										hostWindow.finishDraggedBlock()
												if (Math.abs(componentDelegate.x - pressDelegateX) > 2.0 || Math.abs(componentDelegate.y - pressDelegateY) > 2.0) {
								var position = hostWindow.normalizedCanvasCenter(componentDelegate)
													controller.moveComponent(block.kind, block.id, position.x, position.y)
													}
										}
										onCanceled: hostWindow.finishDraggedBlock()
							onClicked: function(mouse) {
							if (mouse.button === Qt.RightButton)
								hostWindow.openComponentContextMenu(block, componentMouseArea, mouse.x, mouse.y)
							else if (mouse.button === Qt.LeftButton) {
												var port = hostWindow.nearestComponentPort(block, mouse.x, mouse.y)
												if (port >= 0) hostWindow.handleComponentPort(block, port)
												else hostWindow.selectComponent(block)
											}
										}
						ToolTip.text: block.removable ? "Drag to move · right-click for actions" : "Drag to move · right-click for actions"; ToolTip.visible: containsMouse
									}
							}
			}
							MouseArea {
				id: largeNetworkHitArea
								objectName: "largeNetworkHitArea"
								x: networkCanvas.x; y: networkCanvas.y
								width: networkCanvas.width; height: networkCanvas.height
								scale: 1 / Math.max(0.01, diagram.scaleFactor)
								transformOrigin: Item.TopLeft
								visible: hostWindow.largeNetworkView(); z: 4
								acceptedButtons: Qt.LeftButton | Qt.RightButton
				preventStealing: true
				property var dragTarget: null
				property real dragPointerX: 0
				property real dragPointerY: 0
				property bool dragMoved: false
				property bool suppressClick: false
				cursorShape: dragTarget ? Qt.ClosedHandCursor : Qt.OpenHandCursor
				onPressed: function(mouse) {
					suppressClick = false
					dragMoved = false
					dragTarget = mouse.button === Qt.LeftButton
						? hostWindow.largeNetworkMovableAt(mouse.x, mouse.y) : null
					var pointer = hostWindow.largeNetworkScenePoint(mouse.x, mouse.y)
					dragPointerX = pointer.x
					dragPointerY = pointer.y
				}
				onPositionChanged: function(mouse) {
					if (!pressed || !dragTarget) return
					var pointer = hostWindow.largeNetworkScenePoint(mouse.x, mouse.y)
					var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
					if (!dragMoved && dx * dx + dy * dy < 25) return
					dragMoved = true
					var nx = dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)
					var ny = dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)
					hostWindow.previewDraggedBlock(dragTarget.kind, dragTarget.id, nx, ny)
				}
				onReleased: function(mouse) {
					if (dragTarget && dragMoved) {
						var pointer = hostWindow.largeNetworkScenePoint(mouse.x, mouse.y)
						var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
						var nx = Math.max(0, Math.min(1, dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)))
						var ny = Math.max(0, Math.min(1, dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)))
						if (dragTarget.kind === "component")
							controller.moveComponent(dragTarget.componentKind, dragTarget.id, nx, ny)
						else controller.moveBus(dragTarget.id, nx, ny)
						hostWindow.finishDraggedBlock()
						suppressClick = true
					}
					dragTarget = null
				}
				onCanceled: { dragTarget = null; dragMoved = false; hostWindow.finishDraggedBlock() }
								onClicked: function(mouse) {
					if (suppressClick) { suppressClick = false; return }
									if (mouse.button === Qt.RightButton) {
										var block = hostWindow.nearestLargeComponent(mouse.x, mouse.y)
										if (block) hostWindow.openComponentContextMenu(block, this, mouse.x, mouse.y)
										else hostWindow.openCanvasContextMenu(this, mouse.x, mouse.y)
										return
									}
					if (!hostWindow.handleLargeNetworkClick(mouse.x, mouse.y)) {
						var component = hostWindow.nearestLargeComponent(mouse.x, mouse.y)
						if (component) hostWindow.selectComponent(component)
						else hostWindow.selectNearestLargeBus(mouse.x, mouse.y)
					}
								}
							}
							Label { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.rightMargin: 12; anchors.bottomMargin: 8
								text: hostWindow.pendingWire ? "Click a matching port to finish · Esc cancels" : "Connect either direction: component port ↔ bus port"; color: hostWindow.colorMuted; font.pixelSize: 9 }
								}
							}
						}
					}
				}
