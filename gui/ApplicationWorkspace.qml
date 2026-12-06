import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

ColumnLayout {
	id: workspaceRoot
	required property var stateOwner
	required property var theme
	required property var controller
	required property var dialogs
	required property var actions
	required property var shortcutHints
	required property var currentTemplate
	required property var dragLayer
	required property var contextMenus
	required property bool compact
	required property string genericCxxReadOnlyExplanation
	required property real canvasGlyphScale
	signal plotWorkspaceRequested()
	property alias networkCanvas: canvasView.canvasItem
	property alias canvasViewport: canvasView.viewportItem
	property alias diagram: canvasView.diagramItem
	property alias gridCanvas: canvasView.gridCanvasItem
	property alias canvasScene: canvasView.sceneItem
	property alias componentSearchField: canvasView.searchField
	property alias largeNetworkHitArea: canvasView.largeNetworkHitAreaItem
	property alias palettePanel: componentPalettePanel
	property alias paletteDragKind: componentPalettePanel.paletteDragKind
	property alias paletteDragX: componentPalettePanel.paletteDragX
	property alias paletteDragY: componentPalettePanel.paletteDragY
	anchors.fill: parent
	spacing: 0

	ApplicationHeader {
		objectName: "applicationHeader"
		controller: workspaceRoot.controller
		documentActions: workspaceRoot.stateOwner.projectDocumentAction
		runEligibility: workspaceRoot.stateOwner.runEligibility
		networkConfiguration: workspaceRoot.controller.configuration
		compact: workspaceRoot.compact
		dark: workspaceRoot.theme.dark
		genericCxxExample: workspaceRoot.stateOwner.genericCxxExample
		eventsPanelOpen: workspaceRoot.stateOwner.eventsPanelOpen
		settingsPanelOpen: workspaceRoot.stateOwner.settingsPanelOpen
		parameterTableExpanded: workspaceRoot.stateOwner.parameterTableExpanded
		panelColor: workspaceRoot.theme.colorPanel
		lineColor: workspaceRoot.theme.colorLine
		textColor: workspaceRoot.theme.colorText
		mutedColor: workspaceRoot.theme.colorMuted
		accentColor: workspaceRoot.theme.colorAccent
		accentSoftColor: workspaceRoot.theme.colorAccentSoft
		dialogs: workspaceRoot.dialogs
		actions: workspaceRoot.actions
		shortcutHints: workspaceRoot.shortcutHints
		onParameterTableToggleRequested: workspaceRoot.stateOwner.parameterTableExpanded = !workspaceRoot.stateOwner.parameterTableExpanded
	}
	SplitView {
		id: verticalSplit
		visible: true
		Layout.fillWidth: true
		Layout.fillHeight: true
		orientation: Qt.Vertical
		handle: Rectangle { implicitHeight: 6; color: workspaceRoot.theme.colorWindow }
		SplitView {
			id: horizontalSplit
			SplitView.fillWidth: true
			SplitView.fillHeight: true
			orientation: Qt.Horizontal
			handle: Rectangle { implicitWidth: 6; color: workspaceRoot.theme.colorWindow }

			ComponentPalettePanel {
				id: componentPalettePanel
				controller: workspaceRoot.controller
				editingState: workspaceRoot.stateOwner.canvasEditing
				dragLayer: workspaceRoot.dragLayer
				leftPanelExpanded: workspaceRoot.stateOwner.leftPanelExpanded
				cppReadonly: workspaceRoot.controller.templateId === "cpp-readonly"
				genericCxxExample: workspaceRoot.stateOwner.genericCxxExample
				compact: workspaceRoot.compact
				awaitingPaletteComponent: workspaceRoot.stateOwner.awaitingPaletteComponent
				showAdvancedModelVariants: workspaceRoot.stateOwner.showAdvancedModelVariants
				diagramBusCount: workspaceRoot.stateOwner.diagramBusesSnapshot.length
				panelColor: workspaceRoot.theme.colorPanel
				mutedColor: workspaceRoot.theme.colorMuted
				warningColor: workspaceRoot.theme.colorWarning
				accentColor: workspaceRoot.theme.colorAccent
				accentSoftColor: workspaceRoot.theme.colorAccentSoft
				raisedColor: workspaceRoot.theme.colorRaised
				lineColor: workspaceRoot.theme.colorLine
				textColor: workspaceRoot.theme.colorText
				onHideRequested: workspaceRoot.stateOwner.leftPanelExpanded = false
				onAdvancedModelVariantsRequested: function(visible) {
					workspaceRoot.stateOwner.showAdvancedModelVariants = visible
				}
				onPalettePlacementCancelled: workspaceRoot.stateOwner.awaitingPaletteComponent = false
			}
			NetworkCanvasView {
				id: canvasView
				controller: workspaceRoot.controller
				selectionState: workspaceRoot.stateOwner.canvasSelection
				editingState: workspaceRoot.stateOwner.canvasEditing
				geometryState: workspaceRoot.stateOwner.canvasGeometry
				connectionState: workspaceRoot.stateOwner.canvasConnection
				viewportState: workspaceRoot.stateOwner.canvasViewport
				parameterTableState: workspaceRoot.stateOwner.parameterTable
				networkConfiguration: workspaceRoot.controller.configuration
				diagramBuses: workspaceRoot.stateOwner.diagramBusesSnapshot
				componentBlocks: workspaceRoot.stateOwner.componentBlocksSnapshot
				currentTemplate: workspaceRoot.currentTemplate
				compact: workspaceRoot.compact
				darkTheme: workspaceRoot.theme.dark
				largeNetworkView: workspaceRoot.stateOwner.largeNetworkView
				genericCxxExample: workspaceRoot.stateOwner.genericCxxExample
				cppReadonly: workspaceRoot.controller.templateId === "cpp-readonly"
				emtCanvas: workspaceRoot.controller.templateId === "emt3-canvas"
				iecSymbolStyle: (workspaceRoot.controller.symbolStyle === "IEC" || workspaceRoot.controller.symbolStyle === "IEEE")
				canvasGlyphScale: workspaceRoot.canvasGlyphScale
				canvasFontScale: workspaceRoot.controller.canvasFontScale
				blockSizeScale: workspaceRoot.stateOwner.blockSizeScale
				windowColor: workspaceRoot.theme.colorWindow
				canvasColor: workspaceRoot.theme.colorCanvas
				panelColor: workspaceRoot.theme.colorPanel
				lineColor: workspaceRoot.theme.colorLine
				textColor: workspaceRoot.theme.colorText
				mutedColor: workspaceRoot.theme.colorMuted
				accentColor: workspaceRoot.theme.colorAccent
				accentSoftColor: workspaceRoot.theme.colorAccentSoft
				warningColor: workspaceRoot.theme.colorWarning
				blueColor: workspaceRoot.theme.colorBlue
				raisedColor: workspaceRoot.theme.colorRaised
				actions: ({autoLayout: workspaceRoot.actions.autoLayout})
				contextMenus: workspaceRoot.contextMenus
				shortcutHints: ({
					zoomIn: workspaceRoot.shortcutHints.zoomIn,
					zoomOut: workspaceRoot.shortcutHints.zoomOut
				})
			}
			PropertiesEditor {
				workspaceState: workspaceRoot.stateOwner.projectWorkspace
				selectionState: workspaceRoot.stateOwner.canvasSelection
				editorState: workspaceRoot.stateOwner.propertiesEditor
				parameterTableState: workspaceRoot.stateOwner.parameterTable
				controller: workspaceRoot.controller
				networkConfiguration: workspaceRoot.controller.configuration
				currentTemplate: workspaceRoot.currentTemplate
				compact: workspaceRoot.compact
				genericCxxExample: workspaceRoot.stateOwner.genericCxxExample
				panelColor: workspaceRoot.theme.colorPanel
				raisedColor: workspaceRoot.theme.colorRaised
				textColor: workspaceRoot.theme.colorText
				mutedColor: workspaceRoot.theme.colorMuted
				accentColor: workspaceRoot.theme.colorAccent
				accentSoftColor: workspaceRoot.theme.colorAccentSoft
				genericCxxReadOnlyExplanation: workspaceRoot.genericCxxReadOnlyExplanation
			}
		}
		ResultsDock {
			workspaceState: workspaceRoot.stateOwner.projectWorkspace
			documentActionState: workspaceRoot.stateOwner.projectDocumentAction
			canvasSelectionState: workspaceRoot.stateOwner.canvasSelection
			controller: workspaceRoot.controller
			networkConfiguration: workspaceRoot.controller.configuration
			plotResultState: workspaceRoot.stateOwner.plotResult
			plotWorkspaceState: workspaceRoot.stateOwner.plotWorkspace
			compact: workspaceRoot.compact
			panelColor: workspaceRoot.theme.colorPanel
			lineColor: workspaceRoot.theme.colorLine
			textColor: workspaceRoot.theme.colorText
			mutedColor: workspaceRoot.theme.colorMuted
			accentColor: workspaceRoot.theme.colorAccent
			blueColor: workspaceRoot.theme.colorBlue
			canvasColor: workspaceRoot.theme.colorCanvas
			errorColor: workspaceRoot.theme.colorError
			warningColor: workspaceRoot.theme.colorWarning
			onPlotWorkspaceRequested: workspaceRoot.plotWorkspaceRequested()
		}
	}
	Rectangle {
		Layout.fillWidth: true
		Layout.preferredHeight: 28
		color: workspaceRoot.theme.colorPanel
		border.color: workspaceRoot.theme.colorLine
		RowLayout {
			anchors.fill: parent
			anchors.leftMargin: 12
			anchors.rightMargin: 12
			Label {
				text: "●  " + workspaceRoot.controller.status
				color: workspaceRoot.theme.colorMuted
				font.pixelSize: 9
			}
			Item { Layout.fillWidth: true }
			Label {
				text: "DPsim Desktop · experimental"
				color: workspaceRoot.theme.colorMuted
				font.pixelSize: 9
			}
		}
	}

	Connections {
		target: workspaceRoot.networkCanvas
		function onScaleFactorChanged() {
			workspaceRoot.gridCanvas.requestPaint()
			workspaceRoot.networkCanvas.requestPaint()
			workspaceRoot.stateOwner.projectWorkspace.scheduleCanvasPersistence()
		}
	}
	Connections {
		target: workspaceRoot.canvasViewport
		function onContentWidthChanged() {
			workspaceRoot.stateOwner.canvasViewport.centerFittedCanvasViewport()
		}
		function onContentHeightChanged() {
			workspaceRoot.stateOwner.canvasViewport.centerFittedCanvasViewport()
		}
		function onContentXChanged() {
			workspaceRoot.stateOwner.projectWorkspace.scheduleCanvasPersistence()
		}
		function onContentYChanged() {
			workspaceRoot.stateOwner.projectWorkspace.scheduleCanvasPersistence()
		}
	}
}
