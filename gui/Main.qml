import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "EngineeringUnits.js" as EngineeringUnits

ApplicationWindow {
	id: rootWindow
	property alias networkCanvas: applicationWorkspace.networkCanvas
	property alias canvasViewport: applicationWorkspace.canvasViewport
	property alias diagram: applicationWorkspace.diagram
	property alias gridCanvas: applicationWorkspace.gridCanvas
	property alias canvasScene: applicationWorkspace.canvasScene
	property alias componentSearchField: applicationWorkspace.componentSearchField
	property alias largeNetworkHitArea: applicationWorkspace.largeNetworkHitArea
	property alias componentPalettePanel: applicationWorkspace.palettePanel
	property alias parameterTableState: applicationState.parameterTable
	property alias networkDocumentStateOwner: networkDocumentState
	property alias propertiesEditorState: applicationState.propertiesEditor
	property alias plotResultState: applicationState.plotResult
	property alias canvasGeometryState: applicationState.canvasGeometry
	property alias canvasSelectionState: applicationState.canvasSelection
	property alias networkRunEligibility: applicationState.runEligibility
	property alias canvasGlyphScale: applicationState.canvasGlyphScale
	property alias iecSymbolStyle: applicationState.iecSymbolStyle
	property alias canvasConnectionState: applicationState.canvasConnection
	property alias scheduledEventsState: applicationState.scheduledEvents
	property alias plotWorkspaceState: applicationState.plotWorkspace
	property alias projectWorkspaceState: applicationState.projectWorkspace
	property alias projectDocumentActionState: applicationState.projectDocumentAction
	property alias canvasEditingState: applicationState.canvasEditing
	property alias canvasViewportState: applicationState.canvasViewport
	property alias busLookupById: networkDocumentState.busLookupById
	property alias templateById: networkDocumentState.templateById
	property alias largeNetworkViewCached: networkDocumentState.largeNetworkView
	property alias parameterTableScrollView: applicationState.parameterTableScrollView
	property alias parameterTableSearch: applicationState.parameterTableSearch
	property alias parameterTableSortKey: applicationState.parameterTableSortKey
	property alias parameterTableSortAscending: applicationState.parameterTableSortAscending
	property alias parameterTableSelection: applicationState.parameterTableSelection
	property alias parameterTableAllRows: applicationState.parameterTableAllRows
	property alias parameterTableVisibleRows: applicationState.parameterTableVisibleRows
	property alias parameterTableVisibleColumns: applicationState.parameterTableVisibleColumns
	property alias parameterTableDataDirty: applicationState.parameterTableDataDirty
	property alias parameterBulkError: applicationState.parameterBulkError
	property alias plotWorkspaceSyncingX: applicationState.plotWorkspaceSyncingX
	property alias plotWorkspaceCharts: applicationState.plotWorkspaceCharts
	property alias plotRuns: applicationState.plotRuns
	property alias loadingPlotRunIds: applicationState.loadingPlotRunIds
	property alias maximumArchivedPlotRuns: applicationState.maximumArchivedPlotRuns
	property alias plotTileConfigurations: applicationState.plotTileConfigurations
	property alias selectedPlotWorkspaceLayout: applicationState.selectedPlotWorkspaceLayout
	property alias awaitingPaletteComponent: applicationState.awaitingPaletteComponent
	property alias dragPreview: applicationState.dragPreview
	property alias dragCommitInProgress: applicationState.dragCommitInProgress
	property alias fitCanvasAfterLayout: applicationState.fitCanvasAfterLayout
	property alias fitCanvasViewActive: applicationState.fitCanvasViewActive
	property alias canvasViewInteractionGeneration: applicationState.canvasViewInteractionGeneration
	property alias projectDialogView: projectDialogs
	property alias componentContextMenu: canvasContextMenus.componentContextMenu
	property alias busContextMenu: canvasContextMenus.busContextMenu
	property alias canvasContextMenu: canvasContextMenus.canvasContextMenu
	property alias canvasContextMenuState: canvasContextMenus
	property alias dragLayer: dragLayer
	property alias saveProjectAction: applicationActions.saveProjectAction
	property alias openProjectAction: applicationActions.openProjectAction
	property alias networkLibraryAction: applicationActions.networkLibraryAction
	property alias undoAction: applicationActions.undoAction
	property alias redoAction: applicationActions.redoAction
	property alias findComponentAction: applicationActions.findComponentAction
	property alias copyComponentAction: applicationActions.copyComponentAction
	property alias pasteComponentAction: applicationActions.pasteComponentAction
	property alias duplicateComponentAction: applicationActions.duplicateComponentAction
	property alias rotateComponentAction: applicationActions.rotateComponentAction
	property alias deleteSelectedComponentAction: applicationActions.deleteSelectedComponentAction
	property alias deleteSelectedBusAction: applicationActions.deleteSelectedBusAction
	property alias autoLayoutAction: applicationActions.autoLayoutAction
	property alias fitCanvasAction: applicationActions.fitCanvasAction
	property alias resetCanvasZoomAction: applicationActions.resetCanvasZoomAction
	property alias zoomCanvasInAction: applicationActions.zoomCanvasInAction
	property alias zoomCanvasOutAction: applicationActions.zoomCanvasOutAction
	property alias saveShortcutHint: applicationActions.saveShortcutHint
	property alias openShortcutHint: applicationActions.openShortcutHint
	property alias networkLibraryShortcutHint: applicationActions.networkLibraryShortcutHint
	property alias undoShortcutHint: applicationActions.undoShortcutHint
	property alias redoShortcutHint: applicationActions.redoShortcutHint
	property alias findShortcutHint: applicationActions.findShortcutHint
	property alias copyShortcutHint: applicationActions.copyShortcutHint
	property alias pasteShortcutHint: applicationActions.pasteShortcutHint
	property alias duplicateShortcutHint: applicationActions.duplicateShortcutHint
	property alias rotateShortcutHint: applicationActions.rotateShortcutHint
	property alias deleteComponentShortcutHint: applicationActions.deleteComponentShortcutHint
	property alias deleteBusShortcutHint: applicationActions.deleteBusShortcutHint
	property alias fitCanvasShortcutHint: applicationActions.fitCanvasShortcutHint
	property alias resetCanvasZoomShortcutHint: applicationActions.resetCanvasZoomShortcutHint
	property alias zoomCanvasInShortcutHint: applicationActions.zoomCanvasInShortcutHint
	property alias zoomCanvasOutShortcutHint: applicationActions.zoomCanvasOutShortcutHint
	readonly property string primaryShortcutModifier: Qt.platform.os === "osx" ? "Meta+" : "Ctrl+"
	readonly property string genericCxxReadOnlyExplanation:
		"Parameters from loaded C++ examples are read-only because the simulation " +
		"runs the source as authored. Edit the C++ source and reload the example " +
		"to change model values; diagram layout and rotation remain editable and " +
		"save with the project."
	visible: true
	visibility: Window.Maximized
	width: Math.min(1440, Screen.width)
	height: Math.min(900, Screen.height)
	minimumWidth: Math.min(640, Screen.width)
	minimumHeight: Math.min(520, Screen.height)
	title: "DPsim · Power System Studio" + (guiController.modified ? " *" : "")
	onClosing: function(close) {
		close.accepted = projectDocumentActionState.requestWindowClose(
			guiController.projectSaving || guiController.projectLoading ||
			guiController.cimImporting || guiController.cppImporting ||
			guiController.cppExporting || guiController.resultsExporting ||
			guiController.plotWorkspaceCsvExporting ||
			guiController.plotWorkspaceImageExporting ||
			guiController.cimExporting)
	}
	Component.onCompleted: {
		projectWorkspaceState.restore()
		parameterTableState.refreshParameterTableData()
		if (guiController.recoveryAvailable) projectDialogs.recoveryDialog.open()
	}
	onLeftPanelExpandedChanged: projectWorkspaceState.persist()
	onRightPanelExpandedChanged: projectWorkspaceState.persist()
	onResultsExpandedChanged: projectWorkspaceState.persist()
	onParameterTableExpandedChanged: {
		projectWorkspaceState.persist()
		if (parameterTableExpanded) {
			parameterTableState.refreshParameterTableData()
			if (!parameterTableWindow)
				parameterTableWindow = parameterTableWindowComponent.createObject(rootWindow)
			if (parameterTableWindow) {
				parameterTableWindow.showMaximized()
				parameterTableWindow.raise()
				parameterTableWindow.requestActivate()
			}
		} else if (parameterTableWindow) {
			var closingWindow = parameterTableWindow
			parameterTableWindow = null
			closingWindow.hide()
			Qt.callLater(function() { closingWindow.destroy() })
		}
	}
	onParameterTableTabIndexChanged: {
		projectWorkspaceState.persist()
		parameterTableState.refreshParameterTableView()
	}
	onPlotWorkspaceRowsChanged: projectWorkspaceState.persist()
	onPlotWorkspaceColumnsChanged: projectWorkspaceState.persist()
	onPlotWorkspaceSyncXChanged: projectWorkspaceState.persist()
	onPlotWorkspaceMaximizedTileChanged: projectWorkspaceState.persist()
	property bool compact: width < 1000
	property alias leftPanelExpanded: applicationState.leftPanelExpanded
	property alias rightPanelExpanded: applicationState.rightPanelExpanded
	property alias eventsPanelOpen: applicationState.eventsPanelOpen
	property alias settingsPanelOpen: applicationState.settingsPanelOpen
	property alias showAdvancedModelVariants: applicationState.showAdvancedModelVariants
	property bool integrateCppExport: false
	property alias parameterTableExpanded: applicationState.parameterTableExpanded
	property var parameterTableWindow: null
	property alias parameterTableTabIndex: applicationState.parameterTableTabIndex
	property alias resultsExpanded: applicationState.resultsExpanded

	ApplicationState {
		id: applicationState
		controller: guiController
		networkState: networkDocumentState
		networkCanvasItem: applicationWorkspace.networkCanvas
		canvasViewportItem: applicationWorkspace.canvasViewport
		canvasSceneItem: applicationWorkspace.canvasScene
		diagramItem: applicationWorkspace.diagram
		largeNetworkHitArea: applicationWorkspace.largeNetworkHitArea
		dragLayer: dragLayer
		paletteDragX: applicationWorkspace.paletteDragX
		paletteDragY: applicationWorkspace.paletteDragY
		contextCanvasPosition: rootWindow.contextCanvasPosition
		activeFocusItem: rootWindow.activeFocusItem
		blockSizeScale: guiController.blockSizeScale
		colorBlue: applicationTheme.colorBlue
		colorAccent: applicationTheme.colorAccent
	}
	ApplicationControllerBindings {
		controller: guiController
		applicationState: applicationState
		selectionState: applicationState.canvasSelection
		onCanvasFitRequested: applicationState.canvasViewport.fitCanvasView()
		onProjectWorkspaceRestoreRequested: applicationState.projectWorkspace.restore()
		onResultsUpdated: {
			applicationState.plotWorkspace.recordPlotRun()
			if (applicationState.plotResult.genericSeriesList().length > 0) {
				applicationState.plotResult.chooseDefaultGenericPlots()
				if (!guiController.running)
					applicationState.resultsExpanded = true
			}
		}
		onPlotRunSnapshotRequested: function(runId, result, error) {
			applicationState.plotWorkspace.acceptPlotRunSnapshot(runId, result, error)
		}
		onPendingDocumentActionContinuationRequested:
			applicationState.projectDocumentAction.continuePendingDocumentAction()
		onSimulationErrorRequested: simulationErrorDialog.open()
	}
	Connections {
		target: projectDocumentActionState
		function onCloseRequested() { rootWindow.close() }
		function onNetworkLibraryCloseRequested() { networkLibraryWindow.hide() }
		function onSaveDialogRequested() { projectDialogs.saveCaseDialog.open() }
		function onUnsavedChangesDialogRequested() {
			projectDialogs.unsavedChangesDialog.open()
		}
	}

	ApplicationTheme {
		id: applicationTheme
		controller: guiController
	}
	ApplicationActions {
		id: applicationActions
		controller: guiController
		selectionState: applicationState.canvasSelection
		editingState: applicationState.canvasEditing
		documentActionState: applicationState.projectDocumentAction
		projectDialogView: projectDialogs
		networkLibraryWindow: networkLibraryWindow
		componentSearchField: applicationWorkspace.componentSearchField
		connectionState: applicationState.canvasConnection
		viewportState: applicationState.canvasViewport
		emtCanvas: guiController.templateId === "emt3-canvas"
		genericCxxExample: networkDocumentState.genericCxxExample
		primaryShortcutModifier: rootWindow.primaryShortcutModifier
	}
	CanvasContextMenus {
		id: canvasContextMenus
		applicationWindow: rootWindow
		networkCanvas: applicationWorkspace.networkCanvas
		controller: guiController
		selectionState: applicationState.canvasSelection
		editingState: applicationState.canvasEditing
		scheduledEventsState: applicationState.scheduledEvents
		projectWorkspaceState: applicationState.projectWorkspace
		plotResultState: applicationState.plotResult
		settingsPopup: settingsPopup
		genericCxxExample: networkDocumentState.genericCxxExample
		onEventsPanelRequested: {
			applicationState.eventsPanelOpen = true
			eventsPopup.open()
		}
		actions: ({
			copy: copyComponentAction, duplicate: duplicateComponentAction,
			rotate: rotateComponentAction,
			deleteComponent: deleteSelectedComponentAction,
			deleteBus: deleteSelectedBusAction, autoLayout: autoLayoutAction,
			fitCanvas: fitCanvasAction, resetZoom: resetCanvasZoomAction
		})
	}
	property real canvasFontScale: guiController.canvasFontScale
	property real blockSizeScale: guiController.blockSizeScale

	property alias dark: applicationTheme.dark
	property var networkConfiguration: guiController.configuration
	NetworkDocumentState {
		id: networkDocumentState
		controller: guiController
		networkConfiguration: guiController.configuration
	}
	// Diagram routes are immutable members of a configuration snapshot. Drop
	// their derived render geometry whenever the controller replaces that
	// snapshot so edits, layout, undo, and project loads cannot reuse stale bounds.
	onNetworkConfigurationChanged: canvasGeometryState.clearRouteGeometryCache()
	property alias colorWindow: applicationTheme.colorWindow
	property alias colorPanel: applicationTheme.colorPanel
	property alias colorRaised: applicationTheme.colorRaised
	property alias colorCanvas: applicationTheme.colorCanvas
	property alias colorLine: applicationTheme.colorLine
	property alias colorText: applicationTheme.colorText
	property alias colorMuted: applicationTheme.colorMuted
	property alias colorAccent: applicationTheme.colorAccent
	property alias colorAccentSoft: applicationTheme.colorAccentSoft
	property alias colorBlue: applicationTheme.colorBlue
	property alias colorWarning: applicationTheme.colorWarning
	property alias colorError: applicationTheme.colorError
	property alias colorInput: applicationTheme.colorInput
	color: applicationTheme.colorWindow
	palette.window: applicationTheme.colorPanel
	palette.windowText: applicationTheme.colorText
	palette.base: applicationTheme.colorInput
	palette.alternateBase: applicationTheme.colorRaised
	palette.text: applicationTheme.colorText
	palette.button: applicationTheme.colorRaised
	palette.buttonText: applicationTheme.colorText
	palette.highlight: applicationTheme.colorAccent
	palette.highlightedText: "#ffffff"
	palette.placeholderText: applicationTheme.colorMuted
	palette.mid: applicationTheme.colorLine
	palette.midlight: applicationTheme.colorRaised
	palette.dark: applicationTheme.colorWindow
	palette.light: applicationTheme.colorPanel
	palette.toolTipBase: applicationTheme.colorPanel
	palette.toolTipText: applicationTheme.colorText
	palette.brightText: applicationTheme.colorAccent
	property alias selectedName: applicationState.selectedName
	property alias selectedType: applicationState.selectedType
	property alias selectedBusId: applicationState.selectedBusId
	property alias selectedComponentId: applicationState.selectedComponentId
	property alias selectedComponentKind: applicationState.selectedComponentKind
	property alias resultMetric: applicationState.resultMetric
	property alias genericPrimaryIndex: applicationState.genericPrimaryIndex
	property alias genericSecondaryIndex: applicationState.genericSecondaryIndex
	property alias plotWorkspaceVisible: applicationState.plotWorkspaceVisible
	property var plotWorkspaceWindow: plotWorkspaceView
	property alias plotWorkspaceRows: applicationState.plotWorkspaceRows
	property alias plotWorkspaceColumns: applicationState.plotWorkspaceColumns
	property alias plotWorkspaceMaximizedTile: applicationState.plotWorkspaceMaximizedTile
	property alias plotWorkspaceSyncX: applicationState.plotWorkspaceSyncX
	property alias plotWorkspaceExportPath: applicationState.plotWorkspaceExportPath
	property alias plotWorkspaceSavedLayouts: applicationState.plotWorkspaceSavedLayouts
	property alias plotWorkspaceLayoutName: applicationState.plotWorkspaceLayoutName
	property alias workspaceStateReady: applicationState.workspaceStateReady
	property alias applyingWorkspaceState: applicationState.applyingWorkspaceState
	property alias persistingWorkspaceState: applicationState.persistingWorkspaceState
	property alias pendingDocumentAction: applicationState.pendingDocumentAction
	property alias pendingDocumentUrl: applicationState.pendingDocumentUrl
	property alias pendingCimFiles: applicationState.pendingCimFiles
	property alias pendingTemplateId: applicationState.pendingTemplateId
	property alias caseLoading: applicationState.caseLoading
	property alias caseLoadingMessage: applicationState.caseLoadingMessage
	property alias allowCloseWithoutSave: applicationState.allowCloseWithoutSave
	property alias contextComponent: applicationState.contextComponent
	property alias contextBusId: applicationState.contextBusId
	property alias copiedComponentId: applicationState.copiedComponentId
	property point contextCanvasPosition: Qt.point(0.5, 0.5)
	property alias pendingWire: applicationState.pendingWire
	property alias paletteDragKind: applicationWorkspace.paletteDragKind
	property alias paletteDragX: applicationWorkspace.paletteDragX
	property alias paletteDragY: applicationWorkspace.paletteDragY
	onParameterTableSearchChanged: parameterTableState.refreshParameterTableView()
	onParameterTableSortKeyChanged: parameterTableState.refreshParameterTableView()
	onParameterTableSortAscendingChanged: parameterTableState.refreshParameterTableView()
	// Native EMT component parameters are stored in SI. Scale only their
	// presentation; writes convert back through displayFactor before reaching
	// the model. Benchmark data already expressed in kW/MW stays untouched.
	function engineeringParameterView(key, value, label) {
		return EngineeringUnits.parameterView(key, value, label)
	}
	function engineeringPlotScale(values, unit, overlays) {
		return EngineeringUnits.plotScale(values, unit, overlays || [])
	}

	function openPlotWorkspace() {
		plotWorkspaceState.recordPlotRun()
		plotWorkspaceVisible = true
		plotWorkspaceWindow.showMaximized()
		plotWorkspaceWindow.raise()
	}
	onPlotWorkspaceVisibleChanged: {
		if (plotWorkspaceVisible)
			plotWorkspaceState.requestVisibleWorkspaceRunSnapshots()
	}

	ApplicationWorkspace {
		id: applicationWorkspace
		stateOwner: applicationState
		theme: applicationTheme
		controller: guiController
		currentTemplate: networkDocumentState.currentTemplate
		dragLayer: dragLayer
		contextMenus: canvasContextMenus
		compact: rootWindow.compact
		genericCxxReadOnlyExplanation: rootWindow.genericCxxReadOnlyExplanation
		dialogs: ({
			saveAs: projectDialogs.saveCaseDialog, openProject: projectDialogs.openCaseDialog,
			exportCpp: exportCppOptionsDialog, importCim: projectDialogs.importCimDialog,
			importCpp: projectDialogs.importDpsimCppDialog, exportCim: projectDialogs.exportCimDialog,
			networkLibrary: networkLibraryWindow, events: eventsPopup,
			settings: settingsPopup, logging: loggingPopup
		})
		actions: ({
			save: saveProjectAction, open: openProjectAction,
			networkLibrary: networkLibraryAction,
			undo: undoAction, redo: redoAction, find: findComponentAction,
			copy: copyComponentAction, paste: pasteComponentAction,
			duplicate: duplicateComponentAction, rotate: rotateComponentAction,
			deleteComponent: deleteSelectedComponentAction,
			deleteBus: deleteSelectedBusAction, autoLayout: autoLayoutAction,
			fitCanvas: fitCanvasAction, resetZoom: resetCanvasZoomAction,
			zoomIn: zoomCanvasInAction, zoomOut: zoomCanvasOutAction
		})
		shortcutHints: ({
			save: saveShortcutHint, open: openShortcutHint,
			networkLibrary: networkLibraryShortcutHint,
			undo: undoShortcutHint, redo: redoShortcutHint,
			find: findShortcutHint, copy: copyShortcutHint,
			paste: pasteShortcutHint, duplicate: duplicateShortcutHint,
			rotate: rotateShortcutHint,
			deleteComponent: deleteComponentShortcutHint,
			deleteBus: deleteBusShortcutHint, fitCanvas: fitCanvasShortcutHint,
			resetZoom: resetCanvasZoomShortcutHint,
			zoomIn: zoomCanvasInShortcutHint, zoomOut: zoomCanvasOutShortcutHint
		})
		onPlotWorkspaceRequested: rootWindow.openPlotWorkspace()
	}


	NetworkLibraryWindow {
		id: networkLibraryWindow
		applicationWindow: rootWindow
		controller: guiController
		windowColor: applicationTheme.colorWindow
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		lineColor: applicationTheme.colorLine
		panelColor: applicationTheme.colorPanel
		accentColor: applicationTheme.colorAccent
		onOpenEntryRequested: projectDocumentActionState.openNetworkLibraryEntry(entry)
		onOpenProjectRequested: projectDialogs.openCaseDialog.open()
		onImportCimRequested: projectDialogs.importCimDialog.open()
	}

	Component {
		id: parameterTableWindowComponent
		ParameterTableWindow {
			applicationWindow: rootWindow
			controller: guiController
			parameterState: parameterTableState
			genericCxxReadOnlyExplanation: rootWindow.genericCxxReadOnlyExplanation
			panelColor: applicationTheme.colorPanel
			raisedColor: applicationTheme.colorRaised
			lineColor: applicationTheme.colorLine
			textColor: applicationTheme.colorText
			mutedColor: applicationTheme.colorMuted
			canvasColor: applicationTheme.colorCanvas
			accentColor: applicationTheme.colorAccent
			onBulkEditRequested: parameterBulkDialog.open()
		}
	}


	ScheduledEventsPopup {
		id: eventsPopup
		applicationWindow: rootWindow
		controller: guiController
		eventsState: applicationState.scheduledEvents
		panelColor: applicationTheme.colorPanel
		lineColor: applicationTheme.colorLine
		raisedColor: applicationTheme.colorRaised
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		warningColor: applicationTheme.colorWarning
		onEventsVisibilityChanged: applicationState.eventsPanelOpen = visible
	}

	PlotWorkspaceWindow {
		id: plotWorkspaceView
		controller: guiController
		plotState: plotWorkspaceState
		plotResultState: plotResultState
		windowColor: applicationTheme.colorWindow
		canvasColor: applicationTheme.colorCanvas
		lineColor: applicationTheme.colorLine
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		panelColor: applicationTheme.colorPanel
		warningColor: applicationTheme.colorWarning
	}
	LoggingSettingsPopup {
		id: loggingPopup
		applicationWindow: rootWindow
		controller: guiController
		panelColor: applicationTheme.colorPanel
		lineColor: applicationTheme.colorLine
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		accentColor: applicationTheme.colorAccent
	}

	SimulationSettingsPopup {
		id: settingsPopup
		applicationWindow: rootWindow
		controller: guiController
		panelColor: applicationTheme.colorPanel
		lineColor: applicationTheme.colorLine
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		iecSymbolStyle: applicationState.iecSymbolStyle
		onSettingsVisibilityChanged: applicationState.settingsPanelOpen = visible
	}

	ParameterBulkEditDialog {
		id: parameterBulkDialog
		applicationWindow: rootWindow
		parameterState: parameterTableState
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		errorColor: applicationTheme.colorError
	}

	Item {
		id: dragLayer
		anchors.fill: parent
		z: 10000
		Rectangle {
			visible: applicationWorkspace.paletteDragKind !== ""
			enabled: false
			width: 96; height: 40
			x: applicationWorkspace.paletteDragX - width / 2
			y: applicationWorkspace.paletteDragY - height / 2
			radius: 7
			color: applicationTheme.colorRaised
			border.width: 2; border.color: applicationTheme.colorAccent
			Label {
				anchors.centerIn: parent
			text: componentPalettePanel.paletteTitleForKind(applicationWorkspace.paletteDragKind)
				color: applicationTheme.colorText; font.pixelSize: 10; font.weight: Font.DemiBold
			}
		}
	}

	ProjectDialogs {
		id: projectDialogs
		applicationWindow: rootWindow
		controller: guiController
		documentActions: projectDocumentActionState
		workspaceState: projectWorkspaceState
		selectionState: canvasSelectionState
		integrateCppExport: rootWindow.integrateCppExport
		textColor: applicationTheme.colorText
	}
	CppExportOptionsDialog {
		id: exportCppOptionsDialog
		controller: guiController
		applicationWindow: rootWindow
		projectDialogs: projectDialogs
		integrationEnabled: rootWindow.integrateCppExport
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
		onIntegrationChanged: rootWindow.integrateCppExport = enabled
	}
	SimulationErrorDialog {
		id: simulationErrorDialog
		controller: guiController
		applicationWindow: rootWindow
		textColor: applicationTheme.colorText
		canvasColor: applicationTheme.colorCanvas
		mutedColor: applicationTheme.colorMuted
	}
	CaseLoadingOverlay {
		loading: rootWindow.caseLoading
		message: rootWindow.caseLoadingMessage
		overlayColor: applicationTheme.dark ? "#b810151d" : "#b8edf1f5"
		textColor: applicationTheme.colorText
		mutedColor: applicationTheme.colorMuted
	}
}
