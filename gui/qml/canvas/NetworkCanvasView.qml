import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui

Rectangle {
	id: networkCanvasView
	property var controller
	property var selectionState
	property var editingState
	required property var geometryState
	required property var connectionState
	required property var viewportState
	required property var parameterTableState
	required property var networkConfiguration
	required property var diagramBuses
	required property var componentBlocks
	required property var currentTemplate
	required property bool compact
	required property bool darkTheme
	required property bool largeNetworkView
	required property bool genericCxxExample
	required property bool cppReadonly
	required property bool emtCanvas
	required property bool iecSymbolStyle
	required property real canvasGlyphScale
	required property real canvasFontScale
	required property real blockSizeScale
	required property color windowColor
	required property color canvasColor
	required property color panelColor
	required property color lineColor
	required property color textColor
	required property color mutedColor
	required property color accentColor
	required property color accentSoftColor
	required property color warningColor
	required property color blueColor
	required property color raisedColor
	property var actions: ({})
	property bool freshCimImportNeedsLayout: controller.templateId === "cim-import" &&
		controller.projectPath.length === 0 && !networkConfiguration.demoName &&
		!controller.layouting &&
		Object.keys(networkConfiguration.diagramPositions || {}).length === 0
	property var contextMenus
	property var shortcutHints: ({})
	property alias canvasItem: networkCanvas
	property alias viewportItem: canvasViewport
	property alias diagramItem: diagram
	property alias gridCanvasItem: gridCanvas
	property alias sceneItem: canvasScene
	property alias searchField: canvasToolbar.searchField
	property alias largeNetworkHitAreaItem: largeNetworkHitArea

	function requestInitialCimLayoutIfNeeded() {
		if (!freshCimImportNeedsLayout)
			return
		var savedPositions = networkConfiguration.diagramPositions || {}
		var hasExplicitLayout = Object.keys(savedPositions).some(function(id) {
			var position = savedPositions[id] || {}
			return position.x !== undefined || position.y !== undefined
		})
		if (!hasExplicitLayout)
			editingState.requestTopologyLayout()
	}

	onNetworkConfigurationChanged: Qt.callLater(function() {
		requestInitialCimLayoutIfNeeded()
	})

	onDarkThemeChanged: {
		gridCanvas.requestPaint();
		networkCanvas.requestPaint();
	}

	SplitView.fillWidth: true
	SplitView.fillHeight: true
	SplitView.minimumWidth: networkCanvasView.compact ? 300 : 360
	color: networkCanvasView.canvasColor
	ColumnLayout {
		anchors.fill: parent
		anchors.margins: networkCanvasView.compact ? 7 : 16
		spacing: networkCanvasView.compact ? 5 : 10
		CanvasToolbar {
			id: canvasToolbar
			Layout.fillWidth: true
			controller: networkCanvasView.controller
			projectWorkspaceState: networkCanvasView.viewportState.projectWorkspaceState
			canvasSelectionState: networkCanvasView.selectionState
			canvasViewportState: networkCanvasView.viewportState
			networkConfiguration: networkCanvasView.networkConfiguration
			currentTemplate: networkCanvasView.currentTemplate
			compact: networkCanvasView.compact
			genericCxxExample: networkCanvasView.genericCxxExample
			textColor: networkCanvasView.textColor
			mutedColor: networkCanvasView.mutedColor
			actions: networkCanvasView.actions
			shortcutHints: networkCanvasView.shortcutHints
			scaleFactor: networkCanvas.scaleFactor
		}
		Rectangle {
			id: diagram
			Layout.fillWidth: true
			Layout.fillHeight: true
			radius: 10
			color: networkCanvasView.panelColor
			border.color: networkCanvasView.lineColor
			property real scaleFactor: 0.9
			property int overviewBusCount: networkCanvasView.diagramBuses.length
			property int overviewColumns: Math.max(1, Math.ceil(Math.sqrt(overviewBusCount)))
			property int overviewRows: Math.max(1, Math.ceil(overviewBusCount / overviewColumns))
			property real layoutWidth: networkCanvasView.largeNetworkView ? Math.max(canvasViewport.width,
																					 overviewColumns * 520, networkCanvasView.networkConfiguration.diagramCanvasWidth || 0, (
																						 networkCanvasView.networkConfiguration.genericTopology || {}).canvasWidth || 0) :
																			Math.max(1600, canvasViewport.width,
																					 networkCanvasView.networkConfiguration.diagramCanvasWidth || 0, (
																						 networkCanvasView.networkConfiguration.genericTopology || {}).canvasWidth || 0)
			property real layoutHeight: networkCanvasView.largeNetworkView ? Math.max(canvasViewport.height,
																					  overviewRows * 360, networkCanvasView.networkConfiguration.diagramCanvasHeight || 0, (
																						  networkCanvasView.networkConfiguration.genericTopology || {}).canvasHeight || 0) :
																			 Math.max(900, canvasViewport.height,
																					  networkCanvasView.networkConfiguration.diagramCanvasHeight || 0, (
																						  networkCanvasView.networkConfiguration.genericTopology || {}).canvasHeight || 0)
			Component.onCompleted: {
				if (networkCanvasView.largeNetworkView)
					scaleFactor = 0.3;
				networkCanvasView.requestInitialCimLayoutIfNeeded()
			}
			Flickable {
				id: canvasViewport
				objectName: "canvasViewport"
				anchors.fill: parent
				anchors.margins: 12
				clip: true
				boundsBehavior: Flickable.StopAtBounds
				flickableDirection: Flickable.HorizontalAndVerticalFlick
				onMovementStarted: networkCanvasView.viewportState.cancelCanvasAutoFit()
				contentWidth: Math.max(width, diagram.layoutWidth * diagram.scaleFactor)
				contentHeight: Math.max(height, diagram.layoutHeight * diagram.scaleFactor)
				ScrollBar.horizontal: ScrollBar {
					policy: ScrollBar.AsNeeded
				}
				ScrollBar.vertical: ScrollBar {
					policy: ScrollBar.AsNeeded
				}
				CanvasPanHandler {
					objectName: "canvasPanHandler"
					viewport: canvasViewport
					onPanStarted: networkCanvasView.viewportState.cancelCanvasAutoFit()
				}
				Item {
					id: canvasScene
					objectName: "canvasScene"
					width: diagram.layoutWidth
					height: diagram.layoutHeight
					scale: diagram.scaleFactor
					transformOrigin: Item.TopLeft
					x: Math.max(0, (canvasViewport.contentWidth - width * scale) / 2)
					y: Math.max(0, (canvasViewport.contentHeight - height * scale) / 2)
					CanvasGrid {
						id: gridCanvas
						tiledViewport: networkCanvasView.largeNetworkView
						darkTheme: networkCanvasView.darkTheme
						diagram: diagram
						canvasViewport: canvasViewport
						canvasScene: canvasScene
					}
					NetworkCanvasRenderer {
						id: networkCanvas
						geometryState: networkCanvasView.geometryState
						editingState: networkCanvasView.editingState
						selectionState: networkCanvasView.selectionState
						networkConfiguration: networkCanvasView.networkConfiguration
						diagramBuses: networkCanvasView.diagramBuses
						componentBlocks: networkCanvasView.componentBlocks
						diagram: diagram
						canvasViewport: canvasViewport
						canvasScene: canvasScene
						gridCanvas: gridCanvas
						darkTheme: networkCanvasView.darkTheme
						largeNetworkView: networkCanvasView.largeNetworkView
						genericCxxExample: networkCanvasView.genericCxxExample
						iecSymbolStyle: networkCanvasView.iecSymbolStyle
						canvasGlyphScale: networkCanvasView.canvasGlyphScale
						accentColor: networkCanvasView.accentColor
						accentSoftColor: networkCanvasView.accentSoftColor
						blueColor: networkCanvasView.blueColor
						mutedColor: networkCanvasView.mutedColor
						panelColor: networkCanvasView.panelColor
						raisedColor: networkCanvasView.raisedColor
						textColor: networkCanvasView.textColor
						warningColor: networkCanvasView.warningColor
					}
					Repeater {
						model: networkCanvasView.largeNetworkView && networkCanvasView.iecSymbolStyle
							   ? networkCanvasView.networkConfiguration.buses || [] : []
						z: 3.2
						delegate: LargeNetworkBusSymbolDelegate {
							geometryState: networkCanvasView.geometryState
							canvasGlyphScale: networkCanvasView.canvasGlyphScale
							canvasFontScale: networkCanvasView.canvasFontScale
							textColor: networkCanvasView.textColor
							canvasItem: networkCanvas
							viewportItem: canvasViewport
						}
					}
					Repeater {
						model: networkCanvasView.largeNetworkView && networkCanvasView.iecSymbolStyle
							   ? networkCanvasView.componentBlocks : []
						z: 3.3
						delegate: LargeNetworkComponentSymbolDelegate {
							geometryState: networkCanvasView.geometryState
							canvasGlyphScale: networkCanvasView.canvasGlyphScale
							canvasFontScale: networkCanvasView.canvasFontScale
							blueColor: networkCanvasView.blueColor
							accentColor: networkCanvasView.accentColor
							textColor: networkCanvasView.textColor
							canvasItem: networkCanvas
							viewportItem: canvasViewport
						}
					}
					CanvasSourceOverlays {
						genericCxxExample: networkCanvasView.genericCxxExample
						hasDiagramBuses: networkCanvasView.diagramBuses.length > 0
						cppReadonly: networkCanvasView.cppReadonly
						networkConfiguration: networkCanvasView.networkConfiguration
						canvasColor: networkCanvasView.canvasColor
						textColor: networkCanvasView.textColor
						mutedColor: networkCanvasView.mutedColor
						canvasItem: networkCanvas
					}
					Connections {
						target: controller
						function onCanvasAppearanceChanged() {
							networkCanvas.requestPaint();
						}
						function onConfigurationChanged() {
							networkCanvasView.geometryState.clearRouteGeometryCache();
							networkCanvasView.parameterTableState.refreshParameterTableData();
							networkCanvas.requestPaint();
							var selectedComponentExists = networkCanvasView.componentBlocks.some(function (block) {
								return block.id === selectionState.selectedComponentId;
							});
							if (selectionState.selectedComponentId && !networkCanvasView.genericCxxExample &&
									!selectedComponentExists) {
								selectionState.selectedComponentId = "";
								selectionState.selectedComponentKind = "";
							}
						}
						function onTemplateChanged() {
							networkCanvasView.geometryState.clearRouteGeometryCache();
							selectionState.clearSelection();
							networkCanvasView.connectionState.pendingWire = null;
							if (networkCanvasView.cppReadonly) {
								selectionState.selectedBusId = "";
								selectionState.selectedName = networkCanvasView.networkConfiguration.demoName || "DPsim C++ source";
								networkCanvas.requestPaint();
								return;
							}
							if (networkCanvasView.genericCxxExample) {
								selectionState.selectedBusId = "";
								selectionState.selectedName = networkCanvasView.currentTemplate.name;
								networkCanvas.requestPaint();
								return;
							}
							if (Number(networkCanvasView.networkConfiguration.diagramCanvasWidth || 0) > 0 && Number(
										networkCanvasView.networkConfiguration.diagramCanvasHeight || 0) > 0)
								networkCanvasView.viewportState.applyCanvasViewFit();
							else
								diagram.scaleFactor = networkCanvasView.largeNetworkView ? 0.3 : 0.9;
							Qt.callLater(function () {
								canvasViewport.contentX = 0;
								canvasViewport.contentY = 0;
							});
							var availableBuses = networkCanvasView.networkConfiguration.buses || [];
							if (controller.templateId === "ieee9-pf")
								selectionState.selectNode("BUS5", "Bus 5");
							else if (availableBuses.length > 0)
								selectionState.selectNode(availableBuses[0].id, availableBuses[0].name);
			Qt.callLater(function () {
				networkCanvasView.requestInitialCimLayoutIfNeeded()
			});
							networkCanvas.requestPaint();
						}
					}
					MouseArea {
						objectName: "emptyCanvasContextArea"
						anchors.fill: networkCanvas
						z: 1.5
						acceptedButtons: Qt.RightButton
						onClicked: function (mouse) {
							var point = canvasScene.mapFromItem(this, mouse.x, mouse.y)
							var target = networkCanvasView.selectionState.contextTargetAtScenePoint(point.x, point.y)
							if (target && target.kind === "component")
								networkCanvasView.contextMenus.openComponentContextMenu(target.item, this, mouse.x, mouse.y)
							else if (target && target.kind === "bus")
								networkCanvasView.contextMenus.openBusContextMenu(target.item.id, target.item.name || target.item.id, this, mouse.x, mouse.y)
							else
								networkCanvasView.contextMenus.openCanvasContextMenu(this, mouse.x, mouse.y)
						}
					}
					Repeater {
						objectName: "networkBusRepeater"
						model: networkCanvasView.largeNetworkView ? [] : networkCanvasView.diagramBuses
						z: 2
						delegate: NetworkBusDelegate {
							geometryState: networkCanvasView.geometryState
							connectionState: networkCanvasView.connectionState
							contextMenus: networkCanvasView.contextMenus
							controller: networkCanvasView.controller
							selectionState: networkCanvasView.selectionState
							editingState: networkCanvasView.editingState
							canvasItem: networkCanvas
							blockSizeScale: networkCanvasView.blockSizeScale
							canvasFontScale: networkCanvasView.canvasFontScale
							accentSoftColor: networkCanvasView.accentSoftColor
							panelColor: networkCanvasView.panelColor
							warningColor: networkCanvasView.warningColor
							accentColor: networkCanvasView.accentColor
							blueColor: networkCanvasView.blueColor
							textColor: networkCanvasView.textColor
						}
					}
					Repeater {
						objectName: "networkComponentRepeater"
						model: networkCanvasView.largeNetworkView ? [] : networkCanvasView.componentBlocks
						z: 3
						delegate: NetworkComponentDelegate {
							geometryState: networkCanvasView.geometryState
							connectionState: networkCanvasView.connectionState
							contextMenus: networkCanvasView.contextMenus
							controller: networkCanvasView.controller
							selectionState: networkCanvasView.selectionState
							editingState: networkCanvasView.editingState
							canvasItem: networkCanvas
							blockSizeScale: networkCanvasView.blockSizeScale
							canvasFontScale: networkCanvasView.canvasFontScale
							accentSoftColor: networkCanvasView.accentSoftColor
							raisedColor: networkCanvasView.raisedColor
							warningColor: networkCanvasView.warningColor
							blueColor: networkCanvasView.blueColor
							accentColor: networkCanvasView.accentColor
							textColor: networkCanvasView.textColor
							mutedColor: networkCanvasView.mutedColor
						}
					}
					CanvasLargeNetworkInteraction {
						id: largeNetworkHitArea
						controller: networkCanvasView.controller
						selectionState: networkCanvasView.selectionState
						editingState: networkCanvasView.editingState
						connectionState: networkCanvasView.connectionState
						contextMenus: networkCanvasView.contextMenus
						networkCanvas: networkCanvas
						largeNetworkView: networkCanvasView.largeNetworkView
					}
					Label {
						anchors.right: parent.right
						anchors.bottom: parent.bottom
						anchors.rightMargin: 12
						anchors.bottomMargin: 8
						text: networkCanvasView.connectionState.pendingWire ? "Click a matching port to finish · Esc cancels" :
																			  "Connect either direction: component port ↔ bus port"
						color: networkCanvasView.mutedColor
						font.pixelSize: 9
					}
				}
			}
		}
	}
}
