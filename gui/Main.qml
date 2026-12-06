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
	property alias propertiesEditorState: applicationState.propertiesEditor
	property alias plotResultState: applicationState.plotResult
	property alias canvasGeometryState: applicationState.canvasGeometry
	property alias canvasSelectionState: applicationState.canvasSelection
	property alias networkRunEligibility: applicationState.runEligibility
	property alias canvasConnectionState: applicationState.canvasConnection
	property alias scheduledEventsState: applicationState.scheduledEvents
	property alias plotWorkspaceState: applicationState.plotWorkspace
	property alias projectWorkspaceState: applicationState.projectWorkspace
	property alias projectDocumentActionState: applicationState.projectDocumentAction
	property alias canvasEditingState: applicationState.canvasEditing
	property alias canvasViewportState: applicationState.canvasViewport
	property alias busLookupById: networkDocumentState.busLookupById
	property alias templateById: networkDocumentState.templateById
	property alias genericCxxExampleCached: networkDocumentState.genericCxxExample
	property alias componentBlockSnapshot: networkDocumentState.componentBlocksSnapshot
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
		if (guiController.projectSaving || guiController.projectLoading ||
			guiController.cimImporting || guiController.cppImporting ||
			guiController.cppExporting || guiController.resultsExporting ||
			guiController.plotWorkspaceCsvExporting ||
			guiController.plotWorkspaceImageExporting ||
			guiController.cimExporting) {
			close.accepted = false
			return
		}
		rootWindow.persistProjectWorkspaceState()
		if (rootWindow.allowCloseWithoutSave) {
			rootWindow.allowCloseWithoutSave = false
			return
		}
		if (!guiController.modified) return
		close.accepted = false
		rootWindow.pendingDocumentAction = "close"
		projectDialogs.unsavedChangesDialog.open()
	}
	Component.onCompleted: {
		rootWindow.restoreProjectWorkspaceState()
		rootWindow.refreshParameterTableData()
		if (guiController.recoveryAvailable) projectDialogs.recoveryDialog.open()
	}
	onLeftPanelExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onRightPanelExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onResultsExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onParameterTableExpandedChanged: {
		rootWindow.persistProjectWorkspaceState()
		if (parameterTableExpanded) {
			rootWindow.refreshParameterTableData()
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
		rootWindow.persistProjectWorkspaceState()
		rootWindow.refreshParameterTableView()
	}
	onPlotWorkspaceRowsChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceColumnsChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceSyncXChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceMaximizedTileChanged: rootWindow.persistProjectWorkspaceState()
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
		networkCanvasItem: rootWindow.networkCanvas
		canvasViewportItem: rootWindow.canvasViewport
		canvasSceneItem: rootWindow.canvasScene
		diagramItem: rootWindow.diagram
		largeNetworkHitArea: rootWindow.largeNetworkHitArea
		dragLayer: rootWindow.dragLayer
		paletteDragX: rootWindow.paletteDragX
		paletteDragY: rootWindow.paletteDragY
		contextCanvasPosition: rootWindow.contextCanvasPosition
		activeFocusItem: rootWindow.activeFocusItem
		canvasGlyphScale: rootWindow.canvasGlyphScale()
		blockSizeScale: rootWindow.blockSizeScale
		iecSymbolStyle: rootWindow.isIecSymbolStyle()
		colorBlue: rootWindow.colorBlue
		colorAccent: rootWindow.colorAccent
	}
	ApplicationControllerBindings {
		controller: guiController
		applicationState: applicationState
		selectionState: canvasSelectionState
		onCanvasFitRequested: rootWindow.fitCanvasView()
		onProjectWorkspaceRestoreRequested: rootWindow.restoreProjectWorkspaceState()
		onResultsUpdated: {
			rootWindow.recordPlotRun()
			if (rootWindow.genericSeriesList().length > 0) {
				applicationState.plotResult.chooseDefaultGenericPlots()
				if (!guiController.running)
					applicationState.resultsExpanded = true
			}
		}
		onPlotRunSnapshotRequested: function(runId, result, error) {
			rootWindow.acceptPlotRunSnapshot(runId, result, error)
		}
		onPendingDocumentActionContinuationRequested:
			rootWindow.continuePendingDocumentAction()
		onSimulationErrorRequested: simulationErrorDialog.open()
	}
	Connections {
		target: projectDocumentActionState
		function onCloseRequested() { rootWindow.close() }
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
		selectionState: canvasSelectionState
		editingState: canvasEditingState
		documentActionState: projectDocumentActionState
		projectDialogView: projectDialogs
		componentSearchField: rootWindow.componentSearchField
		connectionState: canvasConnectionState
		viewportState: canvasViewportState
		emtCanvas: guiController.templateId === "emt3-canvas"
		genericCxxExample: rootWindow.genericCxxExampleCached
		primaryShortcutModifier: rootWindow.primaryShortcutModifier
	}
	CanvasContextMenus {
		id: canvasContextMenus
		applicationWindow: rootWindow
		networkCanvas: rootWindow.networkCanvas
		controller: guiController
		selectionState: canvasSelectionState
		editingState: canvasEditingState
		scheduledEventsState: rootWindow.scheduledEventsState
		projectWorkspaceState: projectWorkspaceState
		plotResultState: rootWindow.plotResultState
		settingsPopup: settingsPopup
		genericCxxExample: rootWindow.genericCxxExampleCached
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
	function isIecSymbolStyle() { return guiController.symbolStyle === "IEC" || guiController.symbolStyle === "IEEE" }

	property alias dark: applicationTheme.dark
	property var networkConfiguration: guiController.configuration
	NetworkDocumentState {
		id: networkDocumentState
		controller: guiController
		networkConfiguration: rootWindow.networkConfiguration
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
	color: rootWindow.colorWindow
	palette.window: rootWindow.colorPanel
	palette.windowText: rootWindow.colorText
	palette.base: rootWindow.colorInput
	palette.alternateBase: rootWindow.colorRaised
	palette.text: rootWindow.colorText
	palette.button: rootWindow.colorRaised
	palette.buttonText: rootWindow.colorText
	palette.highlight: rootWindow.colorAccent
	palette.highlightedText: "#ffffff"
	palette.placeholderText: rootWindow.colorMuted
	palette.mid: rootWindow.colorLine
	palette.midlight: rootWindow.colorRaised
	palette.dark: rootWindow.colorWindow
	palette.light: rootWindow.colorPanel
	palette.toolTipBase: rootWindow.colorPanel
	palette.toolTipText: rootWindow.colorText
	palette.brightText: rootWindow.colorAccent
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
	onParameterTableSearchChanged: refreshParameterTableView()
	onParameterTableSortKeyChanged: refreshParameterTableView()
	onParameterTableSortAscendingChanged: refreshParameterTableView()
	Timer {
		interval: 30000
		repeat: true
		running: rootWindow.workspaceStateReady
		onTriggered: guiController.autosaveRecoverySnapshot()
	}
	function applyComponentValue(kind, id, key, value) {
		var numeric = Number(value)
		return guiController.setComponentValue(kind, id, key, numeric)
	}
	function componentParameterAllowsNegative(key) {
		return parameterTableState.componentParameterAllowsNegative(key)
	}
	function applyConfigurationValue(key, value) {
		guiController.setConfigurationValue(key, value)
	}
	function applyCanvasEvent(index, key, value) {
		guiController.updateCanvasEvent(index, key, value)
		var events = rootWindow.networkConfiguration.events || []
		if (index < 0 || index >= events.length || events[index][key] === undefined) return false
		return Number(events[index][key]) === Number(value)
	}
	function canvasEventValue(index, key) {
		var events = rootWindow.networkConfiguration.events || []
		return index >= 0 && index < events.length ? events[index][key] : undefined
	}
	function applyComponentName(id, name) {
		guiController.setComponentName(id, name)
	}
	function openNetworkLibraryEntry(entry) {
		networkLibraryWindow.hide()
		if (entry.current) return
		if (entry.category === "Examples") {
			if (entry.templateId === "emt3-canvas") requestNewModel(false)
			else requestTemplateChange(entry.templateId)
			return
		}
		if (!entry.fileUrl) return
		rootWindow.persistProjectWorkspaceState()
		pendingDocumentAction = "open"
		pendingDocumentUrl = entry.fileUrl
		if (guiController.modified) projectDialogs.unsavedChangesDialog.open()
		else continuePendingDocumentAction()
	}

	function diagramBuses() {
		return networkDocumentState.diagramBuses()
	}

	function busRotationSteps(bus) { return canvasGeometryState.busRotationSteps(bus) }
	function busGlyphWidth(bus) { return canvasGeometryState.busGlyphWidth(bus) }
	function busGlyphHeight(bus) { return canvasGeometryState.busGlyphHeight(bus) }
	function busSymbolUrl(bus) { return canvasGeometryState.busSymbolUrl(bus) }
	function busPortOffset(bus, side, scale) { return canvasGeometryState.busPortOffset(bus, side, scale) }
	function busPortMarkerX(bus, side, width) { return canvasGeometryState.busPortMarkerX(bus, side, width) }
	function busPortMarkerY(bus, side, height) { return canvasGeometryState.busPortMarkerY(bus, side, height) }
	function busConnectionBend(bus, busPoint, nextPoint) { return canvasGeometryState.busConnectionBend(bus, busPoint, nextPoint) }
	function busPortIndices(bus) { return canvasGeometryState.busPortIndices(bus) }
	function busPortSide(bus, nearX, nearY) { return canvasGeometryState.busPortSide(bus, nearX, nearY) }

	function centerCanvasPoint(x, y) {
		canvasViewportState.centerCanvasPoint(x, y)
	}

	function zoomCanvas(factor) {
		canvasViewportState.zoomCanvas(factor)
	}

	function findCanvasComponent(query) {
		return canvasSelectionState.findCanvasComponent(query)
	}

	function applyDragPreview(items, kind) {
		return canvasEditingState.applyDragPreview(items, kind)
	}

	function previewDraggedBlock(kind, id, x, y) {
		canvasEditingState.previewDraggedBlock(kind, id, x, y)
	}

	function largeNetworkScenePoint(x, y) {
		return canvasEditingState.largeNetworkScenePoint(x, y)
	}
	function largeNetworkMovableAt(x, y) {
		return canvasEditingState.largeNetworkMovableAt(x, y)
	}

	function normalizedCanvasCenter(item) {
		return canvasEditingState.normalizedCanvasCenter(item)
	}

	function routeForPaint(block, busId, routes) {
		return canvasGeometryState.routeForPaint(block, busId, routes)
	}
	function clearCanvasSelection() {
		canvasSelectionState.clearSelection()
	}
	function clearRouteGeometryCache() {
		canvasGeometryState.clearRouteGeometryCache()
	}
	function routeGeometryForPaint(componentId, busId, route, sceneWidth, sceneHeight) {
		return canvasGeometryState.routeGeometryForPaint(
			componentId, busId, route, sceneWidth, sceneHeight)
	}

	function finishDraggedBlock() {
		canvasEditingState.finishDraggedBlock()
	}

	function currentTemplate() {
		return networkDocumentState.currentTemplate
	}

	function isGenericCxxExample() {
		return genericCxxExampleCached
	}
	function isCppReadonly() { return guiController.templateId === "cpp-readonly" }
	function paletteTitleForKind(kind) {
		if (kind === "bus") return "Bus"
		var items = paletteComponents()
		for (var i = 0; i < items.length; i++) if (items[i].kind === kind) return items[i].title || kind
		return kind || "Component"
	}
	function isEmtCanvas() { return guiController.templateId === "emt3-canvas" }
	function hasValidationIssue(id) { return guiController.validationComponentIds.indexOf(id) >= 0 }
	function largeNetworkView() {
		return largeNetworkViewCached
	}
	function canvasGlyphScale() {
		// Large benchmark layouts are zoomed out to fit their bus rows. Keep
		// symbols and labels at a useful screen size so IEC artwork does not
		// collapse into tiny, line-like marks at the overview zoom.
		return largeNetworkView() ? Math.min(1.8, 1 / Math.max(networkCanvas.scaleFactor, 0.25)) : 1
	}
	function selectNearestLargeBus(x, y) {
		canvasSelectionState.selectNearestLargeBus(x, y)
	}
	function nearestLargeComponent(x, y) {
		return canvasSelectionState.nearestLargeComponent(x, y)
	}
	function nearestLargeComponentAtScenePoint(x, y, radius) {
		return canvasSelectionState.nearestLargeComponentAtScenePoint(x, y, radius)
	}
	function nearestLargeBusAtScenePoint(x, y, radius) {
		return canvasSelectionState.nearestLargeBusAtScenePoint(x, y, radius)
	}

	function performAutoLayout() {
		canvasEditingState.performAutoLayout()
	}
	function requestTopologyLayout() {
		canvasEditingState.requestTopologyLayout()
	}

	function finishPaletteDrop(kind) {
		canvasEditingState.finishPaletteDrop(kind)
	}

	function beginPalettePlacementAtContext() {
		canvasEditingState.beginPalettePlacementAtContext()
	}

	function finishPalettePlacementAtContext(kind) {
		return canvasEditingState.finishPalettePlacementAtContext(kind)
	}

	function componentBlocks() {
		return componentBlockSnapshot
	}

	function componentSymbolName(kind, title) { return canvasGeometryState.componentSymbolName(kind, title) }
	function componentArtworkName(kind, title, symbolKind) { return canvasGeometryState.componentArtworkName(kind, title, symbolKind) }
	function componentAssetStem(kind, title, symbolKind) { return canvasGeometryState.componentAssetStem(kind, title, symbolKind) }
	function componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block) { return canvasGeometryState.componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block) }
	function componentHasVerticalPorts(block) { return canvasGeometryState.componentHasVerticalPorts(block) }
	function usesOrientedSymbolAsset(kind, title, symbolKind) { return canvasGeometryState.usesOrientedSymbolAsset(kind, title, symbolKind) }
	function componentSymbolUrl(kind, title, symbolKind, rotationDeg, block) { return canvasGeometryState.componentSymbolUrl(kind, title, symbolKind, rotationDeg, block) }
	function componentSymbolRotation(kind, title, symbolKind, rotationDeg) { return canvasGeometryState.componentSymbolRotation(kind, title, symbolKind, rotationDeg) }
	function componentSymbolImageWidth(block) { return canvasGeometryState.componentSymbolImageWidth(block) }
	function componentSymbolImageHeight(block) { return canvasGeometryState.componentSymbolImageHeight(block) }
	function componentSymbolTint(kind, title, symbolKind) { return canvasGeometryState.componentSymbolTint(kind, title, symbolKind) }

	function startWire(block, port) {
		canvasConnectionState.startWire(block, port)
	}

	function hasPendingWire() { return canvasConnectionState.hasPendingWire() }
	function pendingWireComponentId() { return canvasConnectionState.pendingWireComponentId() }

	function connectPending(busId, busPort) {
		canvasConnectionState.connectPending(busId, busPort)
	}

	function connectionWasApplied(kind, componentId, busId, port) {
		return canvasConnectionState.connectionWasApplied(kind, componentId, busId, port)
	}

	function continuePendingDocumentAction() {
		projectDocumentActionState.continuePendingDocumentAction()
	}

	function saveAndContinue() {
		projectDocumentActionState.saveAndContinue()
	}

	function showUnsavedChangesDialog() {
		projectDocumentActionState.showUnsavedChangesDialog()
	}

	function openProjectFile(url) {
		projectDocumentActionState.openProjectFile(url)
	}

	function cancelPendingDocumentAction() {
		projectDocumentActionState.cancelPendingDocumentAction()
	}

	function cancelUnsavedChangeAction() {
		projectDocumentActionState.cancelUnsavedChangeAction()
	}

	function requestNewModel(starter) {
		projectDocumentActionState.requestNewModel(starter)
	}

	function requestTemplateChange(templateId) {
		projectDocumentActionState.requestTemplateChange(templateId)
	}

	function requestCimDemoLoad(demoId) {
		projectDocumentActionState.requestCimDemoLoad(demoId)
	}

	function requestCimImport(files) {
		projectDocumentActionState.requestCimImport(files)
	}

	function requestDpsimCppImport(url) {
		projectDocumentActionState.requestDpsimCppImport(url)
	}

	function startBusWire(busId, busPort) {
		canvasConnectionState.startBusWire(busId, busPort)
	}

	function handleComponentPort(block, port) {
		canvasConnectionState.handleComponentPort(block, port)
	}

	function nearestComponentPort(block, x, y) {
		return canvasConnectionState.nearestComponentPort(block, x, y)
	}

	function nearestBusPort(bus, x, y, width, height) {
		return canvasConnectionState.nearestBusPort(bus, x, y, width, height)
	}

	function handleLargeNetworkClick(x, y) {
		return canvasConnectionState.handleLargeNetworkClick(x, y)
	}

	function canRunCase() { return networkRunEligibility.canRunCase() }

	function findBus(busId) {
		return networkDocumentState.findBus(busId)
	}

	function isOneTerminalBlock(block) { return canvasGeometryState.isOneTerminalBlock(block) }
	function onePortSide(block) { return canvasGeometryState.onePortSide(block) }
	function componentSymbolPortAxis(block) { return canvasGeometryState.componentSymbolPortAxis(block) }
	function componentPortOffset(block, port, additionalScale, forcedSide) { return canvasGeometryState.componentPortOffset(block, port, additionalScale, forcedSide) }
	function componentPortPosition(block, port, additionalScale) { return canvasGeometryState.componentPortPosition(block, port, additionalScale) }
	function componentGlyphWidth(block) { return canvasGeometryState.componentGlyphWidth(block) }
	function componentGlyphHeight(block) { return canvasGeometryState.componentGlyphHeight(block) }
	function componentLabelWidth(block) { return canvasGeometryState.componentLabelWidth(block) }
	function rotatePortSide(side, rotationDeg) { return canvasGeometryState.rotatePortSide(side, rotationDeg) }
	function onePortBusSide(block) { return canvasGeometryState.onePortBusSide(block) }
	function componentPortSide(block, port) { return canvasGeometryState.componentPortSide(block, port) }

	function selectNode(busId, name) { canvasSelectionState.selectNode(busId, name) }
	function lineChoices() { return canvasSelectionState.lineChoices() }
	function selectComponent(block) { canvasSelectionState.selectComponent(block) }
	function textEditorHasFocus() { return canvasSelectionState.textEditorHasFocus() }
	function selectedComponentBlock() { return canvasSelectionState.selectedComponentBlock() }
	function canCopySelectedComponent() { return canvasSelectionState.canCopySelectedComponent() }
	function copySelectedComponent() { return canvasSelectionState.copySelectedComponent() }
	function duplicateSelectedComponent() { return canvasSelectionState.duplicateSelectedComponent() }
	function canRotateSelectedComponent() { return canvasSelectionState.canRotateSelectedComponent() }
	function rotateSelectedComponent() { return canvasSelectionState.rotateSelectedComponent() }
	function pasteCopiedComponentAtViewCenter() { return canvasSelectionState.pasteCopiedComponentAtViewCenter() }
	function canDeleteSelectedComponent() { return canvasSelectionState.canDeleteSelectedComponent() }
	function deleteSelectedComponent() { return canvasSelectionState.deleteSelectedComponent() }
	function canDeleteSelectedBus() { return canvasSelectionState.canDeleteSelectedBus() }
	function deleteSelectedBus() { return canvasSelectionState.deleteSelectedBus() }

	function removeContextComponent() {
		return canvasSelectionState.removeContextComponent()
	}

	function openComponentContextMenu(block, mouseArea, x, y) {
		canvasContextMenus.openComponentContextMenu(block, mouseArea, x, y)
	}

	function addEventForContextComponent(type) {
		return canvasContextMenus.addEventForContextComponent(type)
	}

	function showContextComponentResults() {
		return canvasContextMenus.showContextComponentResults()
	}

	function pasteCopiedComponentAt(x, y) {
		return canvasSelectionState.pasteCopiedComponentAt(x, y)
	}

	function openCanvasContextMenu(mouseArea, x, y) {
		canvasContextMenus.openCanvasContextMenu(mouseArea, x, y)
	}

	function openBusContextMenu(busId, busName, mouseArea, x, y) {
		canvasContextMenus.openBusContextMenu(busId, busName, mouseArea, x, y)
	}

	function fitCanvasView() { canvasViewportState.fitCanvasView() }
	function cancelCanvasAutoFit() {
		canvasViewportState.cancelCanvasAutoFit()
	}
	function applyCanvasViewFit() {
		canvasViewportState.applyCanvasViewFit()
	}
	function centerFittedCanvasViewport() {
		canvasViewportState.centerFittedCanvasViewport()
	}

	function contextComponentSupportsEvent(type) {
		return canvasContextMenus.contextComponentSupportsEvent(type)
	}

	function selectedComponentData() { return propertiesEditorState.selectedComponentData() }
	function selectedParameterRows() { return propertiesEditorState.selectedParameterRows() }
	function selectedComponentSupportsSetpoints() { return propertiesEditorState.selectedComponentSupportsSetpoints() }

	// Native EMT component parameters are stored in SI. Scale only their
	// presentation; writes convert back through displayFactor before reaching
	// the model. Benchmark data already expressed in kW/MW stays untouched.
	function engineeringParameterView(key, value, label) {
		return EngineeringUnits.parameterView(key, value, label)
	}
	function engineeringPlotScale(values, unit, overlays) {
		return EngineeringUnits.plotScale(values, unit, overlays || [])
	}
	function parameterTableCategory(kind) { return parameterTableState.parameterTableCategory(kind) }
	function parameterTableKind(item, listKey) { return parameterTableState.parameterTableKind(item, listKey) }
	function parameterBusDisplayName(id, config) { return parameterTableState.parameterBusDisplayName(id, config) }
	function parameterModelLabel(kind) { return parameterTableState.parameterModelLabel(kind) }
	function parameterDisplayName(kind, item, index, config) { return parameterTableState.parameterDisplayName(kind, item, index, config) }
	function parameterValueLabel(key) { return parameterTableState.parameterValueLabel(key) }
	function parameterTableDisplayValue(value) { return parameterTableState.parameterTableDisplayValue(value) }
	function buildParameterTableRows() { return parameterTableState.buildParameterTableRows() }
	function allParameterTableRows() { return parameterTableState.allParameterTableRows() }
	function refreshParameterTableData() { parameterTableState.refreshParameterTableData() }
	function refreshParameterTableView() { parameterTableState.refreshParameterTableView() }
	function parameterTableValueForComponent(id, key) { return parameterTableState.parameterTableValueForComponent(id, key) }
	function parameterTableRows() { return parameterTableState.parameterTableRows() }
	function parameterTableColumns() { return parameterTableState.parameterTableColumns() }
	function parameterTableColumnValue(row, key) { return parameterTableState.parameterTableColumnValue(row, key) }
	function parameterTableContentWidth() { return parameterTableState.parameterTableContentWidth() }
	function parameterTableColumnUnit() { return parameterTableState.parameterTableColumnUnit() }
	function parameterTableMetadataWidth(key) { return parameterTableState.parameterTableMetadataWidth(key) }
	function parameterTableNumericColumnWidth() { return parameterTableState.parameterTableNumericColumnWidth() }
	function toggleParameterTableSelection(id, checked) { parameterTableState.toggleParameterTableSelection(id, checked) }
	function selectedParameterTableRows() { return parameterTableState.selectedParameterTableRows() }
	function selectedParameterBulkKeys() { return parameterTableState.selectedParameterBulkKeys() }
	function parameterBulkUnitLabel(key) { return parameterTableState.parameterBulkUnitLabel(key) }
	function parameterBulkDisplayValue(value, key) { return parameterTableState.parameterBulkDisplayValue(value, key) }
	function applyParameterBulk(key, operation, amount) { return parameterTableState.applyParameterBulk(key, operation, amount) }

	function themePaletteSnapshot() {
		return {window: palette.window, base: palette.base, text: palette.text,
			button: palette.button, buttonText: palette.buttonText,
			busSymbol: componentSymbolTint("bus"), loadSymbol: componentSymbolTint("load"),
			highlight: palette.highlight, placeholder: palette.placeholderText}
	}

	function selectedComponentTitle() { return propertiesEditorState.selectedComponentTitle() }

	function paletteGroupCollapsed(group) { return componentPalettePanel.paletteGroupCollapsed(group) }
	function setAdvancedPaletteVisible(visible) { componentPalettePanel.setAdvancedPaletteVisible(visible) }
	function paletteComponents() { return componentPalettePanel.paletteComponents() }
	function togglePaletteGroup(group) { componentPalettePanel.togglePaletteGroup(group) }

	function selectedComponentValue(key, fallback) { return propertiesEditorState.selectedComponentValue(key, fallback) }

	function currentSeries() { return plotResultState.currentSeries() }
	function currentUnit() { return plotResultState.currentUnit() }
	function currentRange(values) { return plotResultState.currentRange(values) }
	function secondarySeries() { return plotResultState.secondarySeries() }
	function secondaryUnit() { return plotResultState.secondaryUnit() }
	function genericSeriesList() { return plotResultState.genericSeriesList() }
	function usesLoggedSignalPlots() { return plotResultState.usesLoggedSignalPlots() }
	function genericSeriesLabels() { return plotResultState.genericSeriesLabels() }
	function genericSeries(index) { return plotResultState.genericSeries(index) }

	function signalCategory(signal) { return plotWorkspaceState.signalCategory(signal) }
	function signalGroup(signal) { return plotWorkspaceState.signalGroup(signal) }
	function signalPickerLabel(signal) { return plotWorkspaceState.signalPickerLabel(signal) }
	function signalPickerModel(signals, allowedIndices) { return plotWorkspaceState.signalPickerModel(signals, allowedIndices) }
	function signalPickerIndex(items, signalIndex) { return plotWorkspaceState.signalPickerIndex(items, signalIndex) }
	function firstSignalPickerIndex(items) { return plotWorkspaceState.firstSignalPickerIndex(items) }
	function workspaceSignalPickerModel(runIndex) { return plotWorkspaceState.workspaceSignalPickerModel(runIndex) }
	function workspaceOverlayPickerModel(tileIndex) { return plotWorkspaceState.workspaceOverlayPickerModel(tileIndex) }
	function pickerSignalIndex(items, pickerIndex) { return plotWorkspaceState.pickerSignalIndex(items, pickerIndex) }
	function recordPlotRun() { return plotWorkspaceState.recordPlotRun() }
	function workspaceRunLabels() { return plotWorkspaceState.workspaceRunLabels() }
	function workspaceRunAssetsFor(runs) { return plotWorkspaceState.workspaceRunAssetsFor(runs) }
	function workspaceRunAssets() { return plotWorkspaceState.workspaceRunAssets() }
	function workspaceRunResult(index) { return plotWorkspaceState.workspaceRunResult(index) }
	function requestWorkspaceRunSnapshot(index) { return plotWorkspaceState.requestWorkspaceRunSnapshot(index) }
	function requestVisibleWorkspaceRunSnapshots() { return plotWorkspaceState.requestVisibleWorkspaceRunSnapshots() }
	function acceptPlotRunSnapshot(runId, result, error) { return plotWorkspaceState.acceptPlotRunSnapshot(runId, result, error) }
	function workspaceRunMode(index) { return plotWorkspaceState.workspaceRunMode(index) }
	function workspaceSignals(index) { return plotWorkspaceState.workspaceSignals(index) }
	function tileConfiguration(index) { return plotWorkspaceState.tileConfiguration(index) }
	function setTileConfiguration(index, key, value) { return plotWorkspaceState.setTileConfiguration(index, key, value) }
	function tileSignal(index) { return plotWorkspaceState.tileSignal(index) }
	function tileOverlayOptions(index) { return plotWorkspaceState.tileOverlayOptions(index) }
	function tileOverlaySignalIndices(index) { return plotWorkspaceState.tileOverlaySignalIndices(index) }
	function addTileOverlay(index, signalIndex) { return plotWorkspaceState.addTileOverlay(index, signalIndex) }
	function removeTileOverlay(index, signalIndex) { return plotWorkspaceState.removeTileOverlay(index, signalIndex) }
	function setTileOverlayColor(index, signalIndex, color) { return plotWorkspaceState.setTileOverlayColor(index, signalIndex, color) }
	function tileOverlayColorName(index, signalIndex) { return plotWorkspaceState.tileOverlayColorName(index, signalIndex) }
	function signalTimeBounds(signal) { return plotWorkspaceState.signalTimeBounds(signal) }
	function normalizedTimeRange(signal, startTime, endTime) { return plotWorkspaceState.normalizedTimeRange(signal, startTime, endTime) }
	function plotTimeAtView(chart, signal, isEnd) { return plotWorkspaceState.plotTimeAtView(chart, signal, isEnd) }
	function applyTileTimeRange(index, chart, startTime, endTime) { return plotWorkspaceState.applyTileTimeRange(index, chart, startTime, endTime) }
	function restoreTileTimeRange(index, chart) { return plotWorkspaceState.restoreTileTimeRange(index, chart) }
	function clearTileTimeRange(index, chart) { return plotWorkspaceState.clearTileTimeRange(index, chart) }
	function tileEmptyMessage(index) { return plotWorkspaceState.tileEmptyMessage(index) }
	function plotColorValue(name) { return plotWorkspaceState.plotColorValue(name) }
	function tileOverlays(index) { return plotWorkspaceState.tileOverlays(index) }
	function saveCurrentPlotWorkspaceLayout() { return plotWorkspaceState.saveCurrentPlotWorkspaceLayout() }
	function loadSelectedPlotWorkspaceLayout() { return plotWorkspaceState.loadSelectedPlotWorkspaceLayout() }
	function removeSelectedPlotWorkspaceLayout() { return plotWorkspaceState.removeSelectedPlotWorkspaceLayout() }
	function registerWorkspaceChart(index, chart) { return plotWorkspaceState.registerWorkspaceChart(index, chart) }
	function syncWorkspaceXRange(source, start, end) { return plotWorkspaceState.syncWorkspaceXRange(source, start, end) }

	function currentProjectWorkspaceState() {
		return projectWorkspaceState.currentState()
	}
	function persistProjectWorkspaceState() {
		projectWorkspaceState.persist()
	}
	function scheduleCanvasWorkspacePersistence() {
		projectWorkspaceState.scheduleCanvasPersistence()
	}
	function restoreProjectWorkspaceState() {
		projectWorkspaceState.restore()
	}
	function openPlotWorkspace() {
		rootWindow.recordPlotRun()
		plotWorkspaceVisible = true
		plotWorkspaceWindow.show()
		plotWorkspaceWindow.raise()
	}
	onPlotWorkspaceVisibleChanged: {
		if (plotWorkspaceVisible)
			requestVisibleWorkspaceRunSnapshots()
	}
	function plotWorkspaceCsvColumns() { return plotWorkspaceState.csvColumns() }
	function exportPlotWorkspace(fileUrl) {
		return plotWorkspaceState.exportWorkspace(fileUrl)
	}

	function eventTargets(type) { return scheduledEventsState.eventTargets(type) }

	ApplicationWorkspace {
		id: applicationWorkspace
		stateOwner: applicationState
		theme: applicationTheme
		controller: guiController
		currentTemplate: rootWindow.currentTemplate()
		dragLayer: dragLayer
		contextMenus: canvasContextMenus
		compact: rootWindow.compact
		genericCxxReadOnlyExplanation: rootWindow.genericCxxReadOnlyExplanation
		canvasGlyphScale: rootWindow.canvasGlyphScale()
		dialogs: ({
			saveAs: projectDialogs.saveCaseDialog, openProject: projectDialogs.openCaseDialog,
			exportCpp: exportCppOptionsDialog, importCim: projectDialogs.importCimDialog,
			importCpp: projectDialogs.importDpsimCppDialog, exportCim: projectDialogs.exportCimDialog,
			networkLibrary: networkLibraryWindow, events: eventsPopup,
			settings: settingsPopup, logging: loggingPopup
		})
		actions: ({
			save: saveProjectAction, open: openProjectAction,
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
		windowColor: rootWindow.colorWindow
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		lineColor: rootWindow.colorLine
		panelColor: rootWindow.colorPanel
		accentColor: rootWindow.colorAccent
		onOpenEntryRequested: rootWindow.openNetworkLibraryEntry(entry)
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
			panelColor: rootWindow.colorPanel
			raisedColor: rootWindow.colorRaised
			lineColor: rootWindow.colorLine
			textColor: rootWindow.colorText
			mutedColor: rootWindow.colorMuted
			canvasColor: rootWindow.colorCanvas
			accentColor: rootWindow.colorAccent
			onBulkEditRequested: parameterBulkDialog.open()
		}
	}


	ScheduledEventsPopup {
		id: eventsPopup
		applicationWindow: rootWindow
		controller: guiController
		eventsState: rootWindow.scheduledEventsState
		panelColor: rootWindow.colorPanel
		lineColor: rootWindow.colorLine
		raisedColor: rootWindow.colorRaised
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		warningColor: rootWindow.colorWarning
		onEventsVisibilityChanged: applicationState.eventsPanelOpen = visible
	}

	PlotWorkspaceWindow {
		id: plotWorkspaceView
		controller: guiController
		plotState: plotWorkspaceState
		plotResultState: plotResultState
		windowColor: rootWindow.colorWindow
		canvasColor: rootWindow.colorCanvas
		lineColor: rootWindow.colorLine
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		panelColor: rootWindow.colorPanel
		warningColor: rootWindow.colorWarning
	}
	LoggingSettingsPopup {
		id: loggingPopup
		applicationWindow: rootWindow
		controller: guiController
		panelColor: rootWindow.colorPanel
		lineColor: rootWindow.colorLine
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
	}

	SimulationSettingsPopup {
		id: settingsPopup
		applicationWindow: rootWindow
		controller: guiController
		panelColor: rootWindow.colorPanel
		lineColor: rootWindow.colorLine
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		iecSymbolStyle: rootWindow.isIecSymbolStyle()
		onSettingsVisibilityChanged: applicationState.settingsPanelOpen = visible
	}

	ParameterBulkEditDialog {
		id: parameterBulkDialog
		applicationWindow: rootWindow
		parameterState: parameterTableState
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		errorColor: rootWindow.colorError
	}

	Item {
		id: dragLayer
		anchors.fill: parent
		z: 10000
		Rectangle {
			visible: rootWindow.paletteDragKind !== ""
			enabled: false
			width: 96; height: 40
			x: rootWindow.paletteDragX - width / 2
			y: rootWindow.paletteDragY - height / 2
			radius: 7
			color: rootWindow.colorRaised
			border.width: 2; border.color: rootWindow.colorAccent
			Label {
				anchors.centerIn: parent
			text: rootWindow.paletteTitleForKind(rootWindow.paletteDragKind)
				color: rootWindow.colorText; font.pixelSize: 10; font.weight: Font.DemiBold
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
		textColor: rootWindow.colorText
	}
	CppExportOptionsDialog {
		id: exportCppOptionsDialog
		controller: guiController
		applicationWindow: rootWindow
		projectDialogs: projectDialogs
		integrationEnabled: rootWindow.integrateCppExport
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
		onIntegrationChanged: rootWindow.integrateCppExport = enabled
	}
	SimulationErrorDialog {
		id: simulationErrorDialog
		controller: guiController
		applicationWindow: rootWindow
		textColor: rootWindow.colorText
		canvasColor: rootWindow.colorCanvas
		mutedColor: rootWindow.colorMuted
	}
	CaseLoadingOverlay {
		loading: rootWindow.caseLoading
		message: rootWindow.caseLoadingMessage
		overlayColor: rootWindow.dark ? "#b810151d" : "#b8edf1f5"
		textColor: rootWindow.colorText
		mutedColor: rootWindow.colorMuted
	}
}
