import QtQuick

Item {
    id: stateRoot
	visible: false
    property var controller
	required property var networkState
	property var networkCanvasItem
	property var canvasViewportItem
	property var canvasSceneItem
	property var diagramItem
	property var largeNetworkHitArea
	property var dragLayer
	property var paletteDragX
	property var paletteDragY
	property point contextCanvasPosition: Qt.point(0.5, 0.5)
	property var activeFocusItem
	property var componentBlocksSnapshot: networkState.componentBlocksSnapshot
	property var diagramBusesSnapshot: networkState.diagramBusesSnapshot
	property var busLookupById: networkState.busLookupById
	property bool genericCxxExample: networkState.genericCxxExample
	property bool largeNetworkView: networkState.largeNetworkView
	// SSN models are the application's standard component set. Keep their
	// explicit names visible on first launch so newly implemented blocks do not
	// look like the legacy model variants they replace.
	property bool showAdvancedModelVariants: true
	// SVG symbols share the same scene transform as their connection geometry.
	// Keep one scene-space size in every canvas mode; viewport zoom then scales
	// symbols, ports, and wires together instead of pinning overview glyphs.
	readonly property real canvasGlyphScale: 1
	property real blockSizeScale: 1
	readonly property bool iecSymbolStyle: controller &&
		(controller.symbolStyle === "IEC" || controller.symbolStyle === "IEEE")
	property color colorBlue: "#3b82f6"
	property color colorAccent: "#64748b"
	property bool eventsPanelOpen: false
	property bool settingsPanelOpen: false
	property alias parameterTable: parameterTableState
	property alias parameterTableExpanded: parameterTableState.windowVisible
	property alias parameterTableTabIndex: parameterTableState.tabIndex
	property alias propertiesEditor: propertiesEditorState
	property alias plotResult: plotResultState
	property alias resultMetric: plotResultState.resultMetric
	property alias genericPrimaryIndex: plotResultState.genericPrimaryIndex
	property alias genericSecondaryIndex: plotResultState.genericSecondaryIndex
	property alias canvasGeometry: canvasGeometryState
	property alias canvasSelection: canvasSelectionState
	property alias contextComponent: canvasSelectionState.contextComponent
	property alias contextBusId: canvasSelectionState.contextBusId
	property alias selectedName: canvasSelectionState.selectedName
	property alias selectedType: canvasSelectionState.selectedType
	property alias selectedBusId: canvasSelectionState.selectedBusId
	property alias selectedComponentId: canvasSelectionState.selectedComponentId
	property alias selectedComponentKind: canvasSelectionState.selectedComponentKind
	property alias copiedComponentId: canvasSelectionState.copiedComponentId
	property alias runEligibility: networkRunEligibility
	property alias canvasConnection: canvasConnectionState
	property alias pendingWire: canvasConnectionState.pendingWire
	property alias scheduledEvents: scheduledEventsState
	property alias plotWorkspace: plotWorkspaceState
	property alias plotWorkspaceVisible: plotWorkspaceState.workspaceVisible
	property alias plotWorkspaceRows: plotWorkspaceState.rows
	property alias plotWorkspaceColumns: plotWorkspaceState.columns
	property alias plotWorkspaceMaximizedTile: plotWorkspaceState.maximizedTile
	property alias plotWorkspaceSyncX: plotWorkspaceState.syncX
	property alias plotWorkspaceExportPath: plotWorkspaceState.exportPath
	property alias plotWorkspaceSavedLayouts: plotWorkspaceState.savedLayouts
	property alias plotWorkspaceLayoutName: plotWorkspaceState.layoutName
	property alias projectWorkspace: projectWorkspaceState
	property alias leftPanelExpanded: projectWorkspaceState.leftPanelExpanded
	property alias rightPanelExpanded: projectWorkspaceState.rightPanelExpanded
	property alias resultsExpanded: projectWorkspaceState.resultsExpanded
	property alias workspaceStateReady: projectWorkspaceState.ready
	property alias applyingWorkspaceState: projectWorkspaceState.applying
	property alias persistingWorkspaceState: projectWorkspaceState.persisting
	property alias projectDocumentAction: projectDocumentActionState
	property alias pendingDocumentAction: projectDocumentActionState.pendingDocumentAction
	property alias pendingDocumentUrl: projectDocumentActionState.pendingDocumentUrl
	property alias pendingCimFiles: projectDocumentActionState.pendingCimFiles
	property alias pendingTemplateId: projectDocumentActionState.pendingTemplateId
	property alias caseLoading: projectDocumentActionState.caseLoading
	property alias caseLoadingMessage: projectDocumentActionState.caseLoadingMessage
	property alias allowCloseWithoutSave: projectDocumentActionState.allowCloseWithoutSave
	property alias canvasEditing: canvasEditingState
	property alias canvasViewport: canvasViewportState
	property alias parameterTableScrollView: parameterTableState.scrollView
	property alias parameterTableSearch: parameterTableState.search
	property alias parameterTableSortKey: parameterTableState.sortKey
	property alias parameterTableSortAscending: parameterTableState.sortAscending
	property alias parameterTableSelection: parameterTableState.selection
	property alias parameterTableAllRows: parameterTableState.allRows
	property alias parameterTableVisibleRows: parameterTableState.visibleRows
	property alias parameterTableVisibleColumns: parameterTableState.visibleColumns
	property alias parameterTableDataDirty: parameterTableState.dataDirty
	property alias parameterBulkError: parameterTableState.bulkError
	property alias plotWorkspaceSyncingX: plotWorkspaceState.syncingX
	property alias plotWorkspaceCharts: plotWorkspaceState.charts
	property alias plotRuns: plotWorkspaceState.runs
	property alias loadingPlotRunIds: plotWorkspaceState.loadingRunIds
	property alias maximumArchivedPlotRuns: plotWorkspaceState.maximumRuns
	property alias plotTileConfigurations: plotWorkspaceState.tileConfigurations
	property alias selectedPlotWorkspaceLayout: plotWorkspaceState.selectedLayout
	property alias awaitingPaletteComponent: canvasEditingState.awaitingPaletteComponent
	property alias dragPreview: canvasEditingState.dragPreview
	property alias dragCommitInProgress: canvasEditingState.dragCommitInProgress
	property alias fitCanvasAfterLayout: canvasViewportState.fitCanvasAfterLayout
	property alias fitCanvasViewActive: canvasViewportState.fitCanvasViewActive
	property alias canvasViewInteractionGeneration: canvasViewportState.interactionGeneration

	ParameterTableState {
		id: parameterTableState
		controller: stateRoot.controller
		networkConfiguration: stateRoot.controller.configuration
		genericCxxExample: stateRoot.genericCxxExample
	}

	PropertiesEditorState {
		id: propertiesEditorState
		controller: stateRoot.controller
		networkConfiguration: stateRoot.controller.configuration
		selectedComponentId: stateRoot.canvasSelection.selectedComponentId
		selectedComponentKind: stateRoot.canvasSelection.selectedComponentKind
		genericCxxExample: stateRoot.genericCxxExample
	}

	PlotResultState {
		id: plotResultState
		controller: stateRoot.controller
		genericCxxExample: stateRoot.genericCxxExample
	}

	CanvasGeometryState {
		id: canvasGeometryState
		objectName: "canvasGeometryState"
		controller: stateRoot.controller
		networkCanvas: stateRoot.networkCanvasItem
		networkConfiguration: stateRoot.controller.configuration
		busLookupById: stateRoot.busLookupById
		dragPreview: stateRoot.dragPreview
		genericCxxExample: stateRoot.genericCxxExample
		blockSizeScale: stateRoot.blockSizeScale
		iecSymbolStyle: stateRoot.iecSymbolStyle
		colorBlue: stateRoot.colorBlue
		colorAccent: stateRoot.colorAccent
	}

	CanvasSelectionState {
		id: canvasSelectionState
		controller: stateRoot.controller
		networkCanvas: stateRoot.networkCanvasItem
		canvasViewport: stateRoot.canvasViewportItem
		canvasScene: stateRoot.canvasSceneItem
		viewportState: stateRoot.canvasViewport
		networkConfiguration: stateRoot.controller.configuration
		componentBlocksSnapshot: stateRoot.networkState.componentBlocksSnapshot
		diagramBusesSnapshot: stateRoot.networkState.diagramBusesSnapshot
		activeFocusItem: stateRoot.activeFocusItem
		genericCxxExample: stateRoot.genericCxxExample
	}

	NetworkRunEligibility {
		id: networkRunEligibility
		controller: stateRoot.controller
		genericCxxExample: stateRoot.genericCxxExample
	}

	CanvasConnectionState {
		id: canvasConnectionState
		controller: stateRoot.controller
		networkCanvas: stateRoot.networkCanvasItem
		geometryState: stateRoot.canvasGeometry
		selectionState: stateRoot.canvasSelection
		componentBlocksSnapshot: stateRoot.componentBlocksSnapshot
		diagramBusesSnapshot: stateRoot.canvasSelection.diagramBusesSnapshot
		glyphScale: stateRoot.canvasGlyphScale
	}

	ScheduledEventsState {
		id: scheduledEventsState
		controller: stateRoot.controller
	}

	PlotWorkspaceState {
		id: plotWorkspaceState
		controller: stateRoot.controller
		projectWorkspaceState: stateRoot.projectWorkspace
		colorBlue: stateRoot.colorBlue
		colorAccent: stateRoot.colorAccent
	}

	ProjectWorkspaceState {
		id: projectWorkspaceState
		controller: stateRoot.controller
		plotWorkspaceState: stateRoot.plotWorkspace
		parameterTableState: stateRoot.parameterTable
		canvasViewportState: stateRoot.canvasViewport
		networkCanvas: stateRoot.networkCanvasItem
		canvasViewport: stateRoot.canvasViewportItem
	}

	ProjectDocumentActionState {
		id: projectDocumentActionState
		controller: stateRoot.controller
		selectionState: stateRoot.canvasSelection
		projectWorkspaceState: stateRoot.projectWorkspace
	}

	CanvasEditingState {
		id: canvasEditingState
		controller: stateRoot.controller
		networkCanvas: stateRoot.networkCanvasItem
		canvasScene: stateRoot.canvasSceneItem
		largeNetworkHitArea: stateRoot.largeNetworkHitArea
		selectionState: stateRoot.canvasSelection
		viewportState: stateRoot.canvasViewport
		projectWorkspaceState: stateRoot.projectWorkspace
		dragLayer: stateRoot.dragLayer
		paletteDragX: stateRoot.paletteDragX
		paletteDragY: stateRoot.paletteDragY
		contextCanvasPosition: stateRoot.contextCanvasPosition
		diagramBusesSnapshot: stateRoot.canvasSelection.diagramBusesSnapshot
	}

	CanvasViewportState {
		id: canvasViewportState
		canvasScene: stateRoot.canvasSceneItem
		networkCanvas: stateRoot.networkCanvasItem
		canvasViewport: stateRoot.canvasViewportItem
		diagram: stateRoot.diagramItem
		diagramBusesSnapshot: stateRoot.canvasSelection.diagramBusesSnapshot
		projectWorkspaceState: stateRoot.projectWorkspace
	}
}
