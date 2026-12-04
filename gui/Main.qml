import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import QtQuick.Dialogs
import DPsim.Gui
import "EngineeringUnits.js" as EngineeringUnits
import "ParameterTableModel.js" as ParameterTableModel
import "CanvasModel.js" as CanvasModel

ApplicationWindow {
	id: rootWindow
	property alias networkCanvas: canvasView.canvasItem
	property alias canvasViewport: canvasView.viewportItem
	property alias diagram: canvasView.diagramItem
	property alias gridCanvas: canvasView.gridCanvasItem
	property alias canvasScene: canvasView.sceneItem
	property alias componentSearchField: canvasView.searchField
	readonly property string primaryShortcutModifier: Qt.platform.os === "osx" ? "Meta+" : "Ctrl+"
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
		unsavedChangesDialog.open()
	}
	Component.onCompleted: {
		rootWindow.restoreProjectWorkspaceState()
		rootWindow.refreshParameterTableData()
		if (guiController.recoveryAvailable) recoveryDialog.open()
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
	property bool leftPanelExpanded: true
	property bool rightPanelExpanded: true
	property bool eventsPanelOpen: false
	property bool settingsPanelOpen: false
	property bool showAdvancedModelVariants: false
	property bool integrateCppExport: false
	property bool parameterTableExpanded: false
	property var parameterTableWindow: null
	property var parameterTableScrollView: null
	property int parameterTableTabIndex: 0
	property string parameterTableSearch: ""
	property string parameterTableSortKey: "name"
	property bool parameterTableSortAscending: true
	property var parameterTableSelection: ({})
	property var parameterTableAllRows: []
	property var parameterTableVisibleRows: []
	property var parameterTableVisibleColumns: []
	property bool parameterTableDataDirty: true
	property string parameterBulkError: ""
	property bool resultsExpanded: true
	property real canvasFontScale: guiController.canvasFontScale
	property real blockSizeScale: guiController.blockSizeScale
	function isIecSymbolStyle() { return guiController.symbolStyle === "IEC" || guiController.symbolStyle === "IEEE" }

	property bool dark: guiController.theme === "Dark" ||
		(guiController.theme === "System" && Qt.styleHints.colorScheme === Qt.Dark)
	property var networkConfiguration: guiController.configuration
	// Rebuild each index only when its input changes. Bindings that read the
	// indexes during rendering never mutate them.
	readonly property var busLookupById: {
		var buses = diagramBuses()
		var lookup = Object.create(null)
		for (var i = 0; i < buses.length; i++)
			if (lookup[buses[i].id] === undefined)
				lookup[buses[i].id] = buses[i]
		return lookup
	}
	readonly property var templateById: {
		var templates = guiController.templates
		var lookup = Object.create(null)
		for (var i = 0; i < templates.length; i++) lookup[templates[i].id] = templates[i]
		return lookup
	}
	// Template and canvas classifications are read by many bindings in the
	// overview delegates. Keep the derived values in the QML binding graph so
	// repeated reads do not rebuild template or bus-list state.
	readonly property bool genericCxxExampleCached: {
		var entry = currentTemplate()
		return !!entry && entry.executionKind === "standalone-cxx"
	}
	// CanvasModel creates a projected block record for each component. Keep one
	// projection per configuration/template so paint, hit testing, and selection
	// do not each rebuild the same network records independently.
	readonly property var componentBlockSnapshot: CanvasModel.componentBlocks(
		guiController.templateId, networkConfiguration, genericCxxExampleCached,
		busLookupById)
	readonly property bool largeNetworkViewCached: {
		var id = guiController.templateId
		var busCount = diagramBuses().length
		var config = networkConfiguration
		var topology = config.genericTopology || {}
		var sceneWidth = Number(config.diagramCanvasWidth || topology.canvasWidth || 0)
		var sceneHeight = Number(config.diagramCanvasHeight || topology.canvasHeight || 0)
		return busCount > 32 || sceneWidth > 3200 || sceneHeight > 2400 ||
			(!genericCxxExampleCached && (id === "ieee39" || id === "ieee118"))
	}
	// This cache is deliberately plain JavaScript state. Updating a QML property
	// from componentArtworkName while a delegate binding is evaluating causes
	// QML to invalidate that same binding and report a binding loop.
	property var componentArtworkCacheState: ({values:Object.create(null), size:0})
	property var routeBoundsCache: Object.create(null)
	property color colorWindow: dark ? "#10151d" : "#e5e3de"
	property color colorPanel: dark ? "#171e28" : "#efeee9"
	property color colorRaised: dark ? "#202a36" : "#e7e5df"
	property color colorCanvas: dark ? "#111923" : "#f2f1ec"
	property color colorLine: dark ? "#2b3745" : "#d0cec6"
	property color colorText: dark ? "#e7edf4" : "#252b32"
	property color colorMuted: dark ? "#92a0af" : "#626b74"
	property color colorAccent: dark ? "#54c8b0" : "#087e70"
	property color colorAccentSoft: dark ? "#1b403e" : "#dff2ed"
	property color colorBlue: dark ? "#7eb8ff" : "#286bb4"
	property color colorWarning: dark ? "#e8bd69" : "#98701d"
	property color colorError: dark ? "#ff7777" : "#a32127"
	property color colorInput: dark ? "#111923" : "#f4f3ee"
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
	property string selectedName: "Bus 5"
	property string selectedType: "Bus"
	property string selectedBusId: "BUS5"
	property string selectedComponentId: ""
	property string selectedComponentKind: ""
	property var collapsedPaletteGroups: ({})
	property string resultMetric: "Active power"
	property int genericPrimaryIndex: 0
	property int genericSecondaryIndex: 2
	property bool plotWorkspaceVisible: false
	property var plotWorkspaceWindow: plotWorkspaceView
	property int plotWorkspaceRows: 2
	property int plotWorkspaceColumns: 2
	property int plotWorkspaceMaximizedTile: -1
	property bool plotWorkspaceSyncX: false
	property bool plotWorkspaceSyncingX: false
	property var plotWorkspaceCharts: []
	property var plotRuns: []
	property var loadingPlotRunIds: ({})
	property int maximumArchivedPlotRuns: 10
	property var plotTileConfigurations: []
	property url plotWorkspaceExportPath
	property var plotWorkspaceSavedLayouts: guiController.plotWorkspaceLayoutNames()
	property string plotWorkspaceLayoutName: ""
	property string selectedPlotWorkspaceLayout: ""
	property bool workspaceStateReady: false
	property bool applyingWorkspaceState: false
	property bool persistingWorkspaceState: false
	property string pendingDocumentAction: ""
	property url pendingDocumentUrl
	property var pendingCimFiles: []
	property string pendingTemplateId: ""
	property bool caseLoading: false
	property string caseLoadingMessage: ""
	property bool allowCloseWithoutSave: false
	property var contextComponent: null
	property string contextBusId: ""
	property string copiedComponentId: ""
	property point contextCanvasPosition: Qt.point(0.5, 0.5)
	property bool awaitingPaletteComponent: false
	property var pendingWire: null
	property string paletteDragKind: ""
	property real paletteDragX: 0
	property real paletteDragY: 0
	property var dragPreview: null
	property bool dragCommitInProgress: false
	property bool fitCanvasAfterLayout: false
	property bool fitCanvasViewActive: false
	property int canvasViewInteractionGeneration: 0
	Timer {
		id: canvasWorkspacePersistTimer
		interval: 60
		repeat: false
		onTriggered: rootWindow.persistProjectWorkspaceState()
	}
	onParameterTableSearchChanged: refreshParameterTableView()
	onParameterTableSortKeyChanged: refreshParameterTableView()
	onParameterTableSortAscendingChanged: refreshParameterTableView()
	Timer {
		id: fitCanvasTimer
		interval: 100
		repeat: false
		onTriggered: rootWindow.applyCanvasViewFit()
	}
	Timer {
		interval: 30000
		repeat: true
		running: rootWindow.workspaceStateReady
		onTriggered: guiController.autosaveRecoverySnapshot()
	}
	function applyComponentValue(kind, id, key, value) {
		var numeric = Number(value)
		var requiresPositive = key.endsWith("Ohm") || key.endsWith("H") || key === "ratioAbs" ||
			(kind === "ssn-rlc" && key === "capacitanceF")
		if (!isFinite(numeric) || numeric > 1e12 || numeric < -1e12 ||
			(key !== "susceptanceS" && numeric < 0) || (requiresPositive && numeric <= 0))
			return false
		guiController.setComponentValue(kind, id, key, value)
		return true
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
		if (guiController.modified) unsavedChangesDialog.open()
		else continuePendingDocumentAction()
	}

	Connections {
		target: guiController
		function onCimImportingChanged() {
			if (!guiController.cimImporting && rootWindow.caseLoading) {
				rootWindow.caseLoading = false
				rootWindow.fitCanvasView()
			}
		}
		function onCppImportingChanged() {
			if (!guiController.cppImporting && rootWindow.caseLoading)
				rootWindow.caseLoading = false
		}
		function onCppExportingChanged() {
			if (!guiController.cppExporting && rootWindow.caseLoading)
				rootWindow.caseLoading = false
		}
		function onResultsExportingChanged() {
			if (!guiController.resultsExporting && rootWindow.caseLoading)
				rootWindow.caseLoading = false
		}
		function onWorkspaceStateChanged() {
			if (!rootWindow.persistingWorkspaceState)
				rootWindow.restoreProjectWorkspaceState()
		}
		function onLayoutingChanged() {
			if (!guiController.layouting && rootWindow.fitCanvasAfterLayout) {
				rootWindow.fitCanvasAfterLayout = false
				var fitGeneration = rootWindow.canvasViewInteractionGeneration
				Qt.callLater(function() {
					Qt.callLater(function() {
						if (rootWindow.canvasViewInteractionGeneration === fitGeneration)
							rootWindow.fitCanvasView()
					})
				})
			}
		}
		function onResultsChanged() {
			rootWindow.recordPlotRun()
			if (rootWindow.genericSeriesList().length > 0) {
				rootWindow.chooseDefaultGenericPlots()
				if (!guiController.running) rootWindow.resultsExpanded = true
			}
		}
		function onPlotRunSnapshotLoaded(runId, result, error) {
			rootWindow.acceptPlotRunSnapshot(runId, result, error)
		}
		function onProjectSaveFinished(success) {
			if (success && rootWindow.pendingDocumentAction.length > 0)
				rootWindow.continuePendingDocumentAction()
		}
		function onProjectLoadFinished(success) {
			if (success) {
				rootWindow.selectedComponentId = ""
				rootWindow.selectedBusId = ""
			}
		}
	}
	Connections {
		target: networkCanvas
		function onScaleFactorChanged() {
			gridCanvas.requestPaint()
			networkCanvas.requestPaint()
			rootWindow.scheduleCanvasWorkspacePersistence()
		}
	}
	Connections {
		target: canvasViewport
		function onContentWidthChanged() { rootWindow.centerFittedCanvasViewport() }
		function onContentHeightChanged() { rootWindow.centerFittedCanvasViewport() }
		function onContentXChanged() { rootWindow.scheduleCanvasWorkspacePersistence() }
		function onContentYChanged() { rootWindow.scheduleCanvasWorkspacePersistence() }
	}
	Action {
		id: saveProjectAction
		text: "Save"
		shortcut: StandardKey.Save
		onTriggered: rootWindow.saveAndContinue()
	}
	Action {
		id: openProjectAction
		text: "Open…"
		shortcut: StandardKey.Open
		onTriggered: openCaseDialog.open()
	}
	Action {
		id: undoAction
		text: "Undo"
		shortcut: StandardKey.Undo
		enabled: guiController.canUndo && !rootWindow.textEditorHasFocus()
		onTriggered: guiController.undo()
	}
	Action {
		id: redoAction
		text: "Redo"
		shortcut: StandardKey.Redo
		enabled: guiController.canRedo && !rootWindow.textEditorHasFocus()
		onTriggered: guiController.redo()
	}
	Action {
		id: findComponentAction
		shortcut: StandardKey.Find
		onTriggered: {
			componentSearchField.forceActiveFocus()
			componentSearchField.selectAll()
		}
	}
	Action {
		id: copyComponentAction
		text: "Copy component"
		shortcut: StandardKey.Copy
		enabled: rootWindow.canCopySelectedComponent()
		onTriggered: rootWindow.copySelectedComponent()
	}
	Action {
		id: pasteComponentAction
		text: "Paste component"
		shortcut: StandardKey.Paste
		enabled: rootWindow.copiedComponentId !== "" &&
			!rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.pasteCopiedComponentAtViewCenter()
	}
	Action {
		id: duplicateComponentAction
		text: "Duplicate component"
		shortcut: rootWindow.primaryShortcutModifier + "D"
		enabled: !!rootWindow.selectedComponentBlock() &&
			rootWindow.selectedComponentBlock().emt3 &&
			!rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.duplicateSelectedComponent()
	}
	Action {
		id: rotateComponentAction
		text: "Rotate 90°"
		shortcut: "R"
		enabled: rootWindow.canRotateSelectedComponent()
		onTriggered: rootWindow.rotateSelectedComponent()
	}
	Action {
		id: deleteSelectedComponentAction
		text: "Remove component"
		shortcut: "Delete"
		enabled: rootWindow.canDeleteSelectedComponent()
		onTriggered: rootWindow.deleteSelectedComponent()
	}
	Action {
		id: deleteSelectedBusAction
		text: "Remove bus"
		shortcut: "Delete"
		enabled: rootWindow.canDeleteSelectedBus()
		onTriggered: rootWindow.deleteSelectedBus()
	}
	Action {
		id: autoLayoutAction
		text: "Auto layout"
		enabled: !guiController.layouting && !rootWindow.isEmtCanvas() &&
			(!guiController.running || !rootWindow.isGenericCxxExample())
		onTriggered: rootWindow.performAutoLayout()
	}
	Action {
		id: fitCanvasAction
		text: "Fit to view"
		shortcut: "F"
		enabled: !rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.fitCanvasView()
	}
	Action {
		id: resetCanvasZoomAction
		text: "Reset zoom"
		shortcut: rootWindow.primaryShortcutModifier + "0"
		enabled: !rootWindow.textEditorHasFocus()
		onTriggered: {
			networkCanvas.scaleFactor = 1.0
			canvasViewport.contentX = 0
			canvasViewport.contentY = 0
		}
	}
	Action {
		id: zoomCanvasInAction
		text: "Zoom in"
		shortcut: StandardKey.ZoomIn
		enabled: !rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.zoomCanvas(1.2)
	}
	Action {
		id: zoomCanvasOutAction
		text: "Zoom out"
		shortcut: StandardKey.ZoomOut
		enabled: !rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.zoomCanvas(1 / 1.2)
	}
	// Keep the menu labels and button tooltips tied to the same resolved,
	// platform-native key sequences as the actions above.
	Shortcut { id: saveShortcutHint; sequences: [saveProjectAction.shortcut]; enabled: false }
	Shortcut { id: openShortcutHint; sequences: [openProjectAction.shortcut]; enabled: false }
	Shortcut { id: undoShortcutHint; sequences: [undoAction.shortcut]; enabled: false }
	Shortcut { id: redoShortcutHint; sequences: [redoAction.shortcut]; enabled: false }
	Shortcut { id: findShortcutHint; sequences: [findComponentAction.shortcut]; enabled: false }
	Shortcut { id: copyShortcutHint; sequences: [copyComponentAction.shortcut]; enabled: false }
	Shortcut { id: pasteShortcutHint; sequences: [pasteComponentAction.shortcut]; enabled: false }
	Shortcut { id: duplicateShortcutHint; sequences: [duplicateComponentAction.shortcut]; enabled: false }
	Shortcut { id: rotateShortcutHint; sequences: [rotateComponentAction.shortcut]; enabled: false }
	Shortcut { id: deleteComponentShortcutHint; sequences: [deleteSelectedComponentAction.shortcut]; enabled: false }
	Shortcut { id: deleteBusShortcutHint; sequences: [deleteSelectedBusAction.shortcut]; enabled: false }
	Shortcut { id: fitCanvasShortcutHint; sequences: [fitCanvasAction.shortcut]; enabled: false }
	Shortcut { id: resetCanvasZoomShortcutHint; sequences: [resetCanvasZoomAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasInShortcutHint; sequences: [zoomCanvasInAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasOutShortcutHint; sequences: [zoomCanvasOutAction.shortcut]; enabled: false }

	Shortcut {
		sequence: "Escape"
		context: Qt.ApplicationShortcut
		enabled: rootWindow.pendingWire !== null
		onActivated: {
			rootWindow.pendingWire = null
			guiController.appendLog("Canceled the pending connection.")
		}
	}
	Shortcut {
		objectName: "canvasZoomInShortcut"
		sequences: [
			rootWindow.primaryShortcutModifier + "+",
			rootWindow.primaryShortcutModifier + "=",
			rootWindow.primaryShortcutModifier + "Shift+=",
			rootWindow.primaryShortcutModifier + "Shift+Plus",
			rootWindow.primaryShortcutModifier + "Shift+Equal",
			rootWindow.primaryShortcutModifier + "Plus",
			rootWindow.primaryShortcutModifier + "KP_Add"]
		context: Qt.ApplicationShortcut
		enabled: zoomCanvasInAction.enabled
		onActivated: zoomCanvasInAction.trigger()
	}
	Shortcut {
		objectName: "canvasZoomOutShortcut"
		sequences: [
			rootWindow.primaryShortcutModifier + "-",
			rootWindow.primaryShortcutModifier + "Minus",
			rootWindow.primaryShortcutModifier + "KP_Subtract"]
		context: Qt.ApplicationShortcut
		enabled: zoomCanvasOutAction.enabled
		onActivated: zoomCanvasOutAction.trigger()
	}
	property var ieee9Buses: [
		({id:"BUS1", name:"Bus 1", x:0.12, y:0.26}), ({id:"BUS2", name:"Bus 2", x:0.35, y:0.26}),
		({id:"BUS3", name:"Bus 3", x:0.62, y:0.26}), ({id:"BUS4", name:"Bus 4", x:0.23, y:0.51}),
		({id:"BUS5", name:"Bus 5", x:0.49, y:0.51}), ({id:"BUS6", name:"Bus 6", x:0.76, y:0.51}),
		({id:"BUS7", name:"Bus 7", x:0.12, y:0.76}), ({id:"BUS8", name:"Bus 8", x:0.49, y:0.76}),
		({id:"BUS9", name:"Bus 9", x:0.82, y:0.76})
	]

	function storedDiagramBuses() {
		var buses
		if (rootWindow.isGenericCxxExample()) {
			var topology = rootWindow.networkConfiguration.genericTopology || {}
			buses = topology.buses || []
		} else {
			buses = guiController.templateId === "ieee9-pf" ? rootWindow.networkConfiguration.layoutBuses : rootWindow.networkConfiguration.buses
		}
		return buses
	}

	function diagramBuses() {
		return storedDiagramBuses()
	}

	function busRotationSteps(bus) {
		return guiController.rotationSteps(Number(bus && bus.rotationDeg || 0))
	}

	function busGlyphWidth(bus) {
		if (!isIecSymbolStyle()) return 76 * blockSizeScale
		var longSide = Math.max(100, Number(bus.busbarLength || 100))
		return (busRotationSteps(bus) % 2 ? 100 : longSide) * blockSizeScale
	}

	function busGlyphHeight(bus) {
		if (!isIecSymbolStyle()) return 46 * blockSizeScale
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
		return guiController.busbarPortOffset(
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
		if (!isIecSymbolStyle()) return Qt.point(nextPoint.x, busPoint.y)
		return busRotationSteps(bus) % 2
			? Qt.point(nextPoint.x, busPoint.y)
			: Qt.point(busPoint.x, nextPoint.y)
	}

	function busPortIndices(bus) {
		if (!isIecSymbolStyle()) return [0, 1, 2, 3]
		// Connections attach at the midpoint of the long edge: a vertical bar
		// exposes left/right ports, and a horizontal bar exposes top/bottom.
		return busRotationSteps(bus) % 2 ? [0, 1] : [2, 3]
	}

	function busPortSide(bus, nearX, nearY) {
		if (!bus) return 2
		var dx = (nearX - bus.x) * networkCanvas.sceneWidth
		var dy = (nearY - bus.y) * networkCanvas.sceneHeight
		if (isIecSymbolStyle())
			return busRotationSteps(bus) % 2 ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
		return Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
	}

	function centerCanvasPoint(x, y) {
		var targetX = canvasScene.x + x * networkCanvas.sceneWidth * networkCanvas.scaleFactor
		var targetY = canvasScene.y + y * networkCanvas.sceneHeight * networkCanvas.scaleFactor
		canvasViewport.contentX = Math.max(0, Math.min(canvasViewport.contentWidth - canvasViewport.width,
			targetX - canvasViewport.width / 2))
		canvasViewport.contentY = Math.max(0, Math.min(canvasViewport.contentHeight - canvasViewport.height,
			targetY - canvasViewport.height / 2))
	}

	function zoomCanvas(factor) {
		// The initial-fit content-size handlers must not recenter on this scale
		// change; zoomCanvas restores the point under the viewport center below.
		cancelCanvasAutoFit()
		var oldScale = Math.max(0.01, networkCanvas.scaleFactor)
		var centerX = (canvasViewport.contentX + canvasViewport.width / 2 - canvasScene.x) / oldScale
		var centerY = (canvasViewport.contentY + canvasViewport.height / 2 - canvasScene.y) / oldScale
		networkCanvas.scaleFactor = Math.max(0.02, Math.min(2.0, oldScale * factor))
		Qt.callLater(function() {
			rootWindow.centerCanvasPoint(centerX / Math.max(1, networkCanvas.sceneWidth),
				centerY / Math.max(1, networkCanvas.sceneHeight))
		})
	}

	function findCanvasComponent(query) {
		var needle = String(query || "").trim().toLowerCase()
		if (!needle) return false
		var buses = diagramBuses()
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			if (String(bus.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(bus.name || "").toLowerCase().indexOf(needle) >= 0) {
				selectNode(bus.id, bus.name || bus.id)
				centerCanvasPoint(Number(bus.x), Number(bus.y))
				networkCanvas.requestPaint()
				return true
			}
		}
		var blocks = componentBlocks()
		for (var j = 0; j < blocks.length; j++) {
			var block = blocks[j]
			if (String(block.id || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.title || "").toLowerCase().indexOf(needle) >= 0 ||
				String(block.kind || "").toLowerCase().indexOf(needle) >= 0) {
				selectComponent(block)
				centerCanvasPoint(Number(block.x), Number(block.y))
				networkCanvas.requestPaint()
				return true
			}
		}
		guiController.appendLog("No bus or component matches ‘" + query + "’.")
		return false
	}

	function applyDragPreview(items, kind) {
		var preview = dragPreview
		if (!preview || preview.kind !== kind) return items
		var previewIndex = -1
		for (var i = 0; i < items.length; i++) {
			if (items[i].id === preview.id) {
				previewIndex = i
				break
			}
		}
		if (previewIndex < 0) return items

		// A pointer move repaints the whole canvas. Preserve untouched model
		// objects and copy only the item whose position is being previewed.
		var result = items.slice(0)
		var source = items[previewIndex], copy = {}
		for (var key in source) copy[key] = source[key]
		copy.x = preview.x
		copy.y = preview.y
		result[previewIndex] = copy
		return result
	}

	function previewDraggedBlock(kind, id, x, y) {
		if (dragCommitInProgress) return
		dragPreview = {kind: kind, id: id, x: x, y: y}
		networkCanvas.requestPaint()
	}

	function largeNetworkScenePoint(x, y) {
		var point = largeNetworkHitArea.mapToItem(canvasScene, x, y)
		return {x: point.x, y: point.y}
	}
	function largeNetworkMovableAt(x, y) {
		var point = rootWindow.largeNetworkScenePoint(x, y)
		var blocks = rootWindow.componentBlocks(), nearest = null, nearestDistance = Infinity
		for (var i = 0; i < blocks.length; i++) {
			var block = blocks[i]
			var dx = block.x * networkCanvas.sceneWidth - point.x
			var dy = block.y * networkCanvas.sceneHeight - point.y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = block; nearestDistance = distance }
		}
		if (nearest && nearestDistance <= 64 * 64)
			return {kind: "component", componentKind: nearest.kind, id: nearest.id, x: nearest.x, y: nearest.y}
		var buses = rootWindow.diagramBuses()
		nearest = null; nearestDistance = Infinity
		for (var j = 0; j < buses.length; j++) {
			var bus = buses[j]
			var bx = bus.x * networkCanvas.sceneWidth - point.x
			var by = bus.y * networkCanvas.sceneHeight - point.y
			var busDistance = bx * bx + by * by
			if (busDistance < nearestDistance) { nearest = bus; nearestDistance = busDistance }
		}
		return nearest && nearestDistance <= 76 * 76
			? {kind: "bus", componentKind: "", id: nearest.id, x: nearest.x, y: nearest.y} : null
	}

	function normalizedCanvasCenter(item) {
		var center = canvasScene.mapFromItem(item, item.width / 2, item.height / 2)
		return {x: center.x / Math.max(1, networkCanvas.sceneWidth),
			y: center.y / Math.max(1, networkCanvas.sceneHeight)}
	}

	function routeForPaint(block, busId, routes) {
		if (dragPreview &&
			((dragPreview.kind === "component" && dragPreview.id === block.id) ||
			 (dragPreview.kind === "bus" && dragPreview.id === busId)))
			return null
		// The native C++ SystemTopology SVG is a preview image with its own
		// Graphviz routing. Those paths do not terminate at the IEC ports used by
		// this canvas, and may be curved. Use the orthogonal native routes only
		// after our IEC-aware auto-layout has generated them.
		if (rootWindow.isGenericCxxExample() &&
			!(rootWindow.networkConfiguration.genericTopology || {}).routesUseIecPorts)
			return null
		return routes[block.id + "|" + busId]
	}
	function routeBoundsForPaint(componentId, busId, route) {
		var key = componentId + "|" + busId
		var cached = routeBoundsCache[key]
		if (cached && cached.pointCount === route.length) return cached
		var first = route[0]
		var bounds = {
			pointCount:route.length,
			minX:Number(first.x), maxX:Number(first.x),
			minY:Number(first.y), maxY:Number(first.y)
		}
		for (var i = 1; i < route.length; i++) {
			var point = route[i]
			var x = Number(point.x), y = Number(point.y)
			bounds.minX = Math.min(bounds.minX, x)
			bounds.maxX = Math.max(bounds.maxX, x)
			bounds.minY = Math.min(bounds.minY, y)
			bounds.maxY = Math.max(bounds.maxY, y)
		}
		routeBoundsCache[key] = bounds
		return bounds
	}

	function finishDraggedBlock() {
		dragPreview = null
		dragCommitInProgress = true
		networkCanvas.requestPaint()
	}

	function currentTemplate() {
		return templateById[guiController.templateId] || null
	}

	function isGenericCxxExample() {
		return genericCxxExampleCached
	}
	function isCppReadonly() { return guiController.templateId === "cpp-readonly" }
	function paletteTitleForKind(kind) {
		var names = {bus:"Bus", line:"PiLine", "pi-line":"PiLine", "network-injection":"Network injection",
			"voltage-source":"Voltage source", "controlled-voltage-source":"Controlled voltage source",
			"synchronous-generator-ideal":"Ideal synchronous generator", "ssn-synchronous-generator":"SSN synchronous generator",
			"synchronous-generator-transient-stability":"Transient-stability generator", "ssn-gfm":"Grid-forming inverter",
			load:"PQ Load", "pq-load":"PQ Load", transformer:"Transformer", "rx-line":"RX line",
			resistor:"Resistor", capacitor:"Capacitor", inductor:"Inductor", "current-source":"Current source"}
		if (names[kind]) return names[kind]
		var items = paletteComponents()
		for (var i = 0; i < items.length; i++) if (items[i].kind === kind) return items[i].title || kind
		return kind || "Component"
	}
	function contextComponentCanSetPowerFlowRole() {
		if (!contextComponent) return false
		var kind = String(contextComponent.kind || "")
		return kind.indexOf("synchronous-generator") === 0 || kind === "ssn-synchronous-generator" || kind === "ssn-gfm"
	}

	function isEmtCanvas() { return guiController.templateId === "emt3-canvas" }
	function hasValidationIssue(id) { return guiController.validationComponentIds.indexOf(id) >= 0 }
	function eventSupportAvailable() {
		return ["emt3-canvas", "ieee9-pf", "ieee39", "ieee118", "cim-import", "slack-piline-load"].includes(guiController.templateId)
	}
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
		var scale = Math.max(0.01, networkCanvas.scaleFactor)
		x = networkCanvas.viewOriginX + x / scale
		y = networkCanvas.viewOriginY + y / scale
		var blocks = rootWindow.componentBlocks(), nearestBlock = null, nearestBlockDistance = Infinity
		for (var ci = 0; ci < blocks.length; ci++) {
			var block = blocks[ci]
			var cdx = block.x * networkCanvas.sceneWidth - x
			var cdy = block.y * networkCanvas.sceneHeight - y
			var distance = cdx * cdx + cdy * cdy
			if (distance < nearestBlockDistance) { nearestBlock = block; nearestBlockDistance = distance }
		}
		// Canvas blocks are 88×50 scene pixels. Select them before the wider bus
		// hit area so benchmark components can expose their parameters too.
		if (nearestBlock && nearestBlockDistance <= 48 * 48) {
			rootWindow.selectComponent(nearestBlock)
			return
		}
		var buses = rootWindow.networkConfiguration.buses || [], best = null, bestDistance = Infinity
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			var dx = bus.x * networkCanvas.sceneWidth - x
			var dy = bus.y * networkCanvas.sceneHeight - y
			var distance = dx * dx + dy * dy
			if (distance < bestDistance) { best = bus; bestDistance = distance }
		}
		if (best) rootWindow.selectNode(best.id, best.name || best.id)
	}
	function nearestLargeComponent(x, y) {
		var scale = Math.max(0.01, networkCanvas.scaleFactor)
		x = networkCanvas.viewOriginX + x / scale
		y = networkCanvas.viewOriginY + y / scale
		var blocks = rootWindow.componentBlocks(), nearest = null, nearestDistance = Infinity
		for (var i = 0; i < blocks.length; i++) {
			var block = blocks[i]
			var dx = block.x * networkCanvas.sceneWidth - x
			var dy = block.y * networkCanvas.sceneHeight - y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = block; nearestDistance = distance }
		}
		return nearest && nearestDistance <= 48 * 48 ? nearest : null
	}

	function performAutoLayout() {
		rootWindow.requestTopologyLayout()
	}
	function requestTopologyLayout() {
		fitCanvasAfterLayout = diagramBuses().length > 0
		guiController.autoLayoutAsync("", networkCanvas.sceneWidth, networkCanvas.sceneHeight)
		// Very large editable networks use a synchronous grid fallback.
		if (fitCanvasAfterLayout && !guiController.layouting) {
			fitCanvasAfterLayout = false
			var fitGeneration = canvasViewInteractionGeneration
			Qt.callLater(function() {
				if (canvasViewInteractionGeneration === fitGeneration)
					rootWindow.fitCanvasView()
			})
		}
	}

	function finishPaletteDrop(kind) {
		var point = networkCanvas.mapFromItem(dragLayer, paletteDragX, paletteDragY)
		point.x += networkCanvas.viewOriginX
		point.y += networkCanvas.viewOriginY
		if (point.x < 0 || point.y < 0 || point.x > networkCanvas.sceneWidth || point.y > networkCanvas.sceneHeight)
			return
		var newId = guiController.createComponent(kind, point.x / networkCanvas.sceneWidth, point.y / networkCanvas.sceneHeight)
		if (newId && kind !== "bus") {
			selectedComponentId = newId
			selectedComponentKind = kind
			selectedBusId = ""
			selectedName = kind + " · " + newId
		}
		if (!newId) guiController.appendLog("Could not add the dropped " + kind + " block here.")
	}

	function beginPalettePlacementAtContext() {
		awaitingPaletteComponent = true
		leftPanelExpanded = true
		guiController.appendLog("Choose a component in the library to place it at the selected canvas position.")
	}

	function finishPalettePlacementAtContext(kind) {
		var position = contextCanvasPosition
		awaitingPaletteComponent = false
		var newId = guiController.createComponent(kind, position.x, position.y)
		if (newId && kind !== "bus") {
			selectedComponentId = newId
			selectedComponentKind = kind
			selectedBusId = ""
			selectedName = kind + " · " + newId
		}
		if (!newId) guiController.appendLog("Could not add the selected " + kind + " block here.")
		return newId
	}

	function componentBlocks() {
		return componentBlockSnapshot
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
		var cacheState = componentArtworkCacheState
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
		var steps = guiController.rotationSteps(Number(rotationDeg || 0))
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
		if (!isIecSymbolStyle()) return artwork
		if (artwork === "bus") return "iec_busbar_vertical"
		var stem = componentAssetStem(kind, title, symbolKind)
		if (stem) return "iec_" + stem + "_" + componentSymbolOrientation(kind, title, symbolKind, rotationDeg, block)
		return artwork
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
		var key = String(kind || "").toLowerCase()
		var label = String(title || "").toLowerCase()
		var artwork = componentArtworkName(kind, title, symbolKind)
		if (key === "bus" || artwork === "generator" || key.indexOf("source") >= 0 || key.indexOf("injection") >= 0 || key.indexOf("motor") >= 0 || label.indexOf("generator") >= 0 || key.indexOf("transformer") >= 0)
			return colorBlue
		return colorAccent
	}

	function startWire(block, port) {
		pendingWire = {kind: block.kind, id: block.id, port: port}
	}

	function hasPendingWire() { return pendingWire !== null }
	function pendingWireComponentId() { return pendingWire ? pendingWire.id : "" }

	function connectPending(busId, busPort) {
		if (!pendingWire) return
		if (pendingWire.kind === "bus") return
		guiController.connectComponent(pendingWire.kind, pendingWire.id, busId, pendingWire.port, busPort)
		if (connectionWasApplied(pendingWire.kind, pendingWire.id, busId, pendingWire.port))
			pendingWire = null
	}

	function connectionWasApplied(kind, componentId, busId, port) {
		var config = guiController.configuration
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

	function continuePendingDocumentAction() {
		var action = rootWindow.pendingDocumentAction
		var url = rootWindow.pendingDocumentUrl
		rootWindow.pendingDocumentAction = ""
		rootWindow.pendingDocumentUrl = ""
		if (action === "new") {
			guiController.createNewModel()
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "starter") {
			guiController.createStarterModel()
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "open" && url) {
			guiController.loadCaseAsync(url)
		} else if (action === "template") {
			guiController.templateId = rootWindow.pendingTemplateId
			rootWindow.pendingTemplateId = ""
		} else if (action === "cim-demo") {
			var demoId = rootWindow.pendingTemplateId
			rootWindow.pendingTemplateId = ""
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
			var demoName = demoId === "ieee118" ? "IEEE 118-bus" : (demoId === "ieee39" ? "IEEE 39-bus" : "IEEE 9-bus")
			rootWindow.caseLoadingMessage = "Loading " + demoName + " grid…"
			rootWindow.caseLoading = true
			Qt.callLater(function() {
				if (!guiController.loadCimDemoAsync(demoId))
					rootWindow.caseLoading = false
			})
		} else if (action === "cim-import") {
			guiController.importCimFilesAsync(rootWindow.pendingCimFiles)
			rootWindow.pendingCimFiles = []
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "dpsim-cpp-import") {
			rootWindow.caseLoadingMessage = "Opening DPsim C++ source…"
			rootWindow.caseLoading = true
			Qt.callLater(function() {
				if (!guiController.importDpsimCppAsync(url))
					rootWindow.caseLoading = false
			})
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "close") {
			rootWindow.allowCloseWithoutSave = true
			rootWindow.close()
		}
	}

	function saveAndContinue() {
		rootWindow.persistProjectWorkspaceState()
		if (guiController.projectPath.length > 0) {
			guiController.saveCurrentProjectAsync()
		} else {
			saveCaseDialog.open()
		}
	}

	function requestNewModel(starter) {
		rootWindow.persistProjectWorkspaceState()
		rootWindow.pendingDocumentAction = starter ? "starter" : "new"
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestTemplateChange(templateId) {
		if (templateId === guiController.templateId) return
		rootWindow.persistProjectWorkspaceState()
		rootWindow.pendingDocumentAction = "template"
		rootWindow.pendingTemplateId = templateId
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestCimDemoLoad(demoId) {
		rootWindow.persistProjectWorkspaceState()
		rootWindow.pendingDocumentAction = "cim-demo"
		rootWindow.pendingTemplateId = demoId
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestCimImport(files) {
		rootWindow.persistProjectWorkspaceState()
		rootWindow.pendingDocumentAction = "cim-import"
		rootWindow.pendingCimFiles = files
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestDpsimCppImport(url) {
		rootWindow.persistProjectWorkspaceState()
		rootWindow.pendingDocumentAction = "dpsim-cpp-import"
		rootWindow.pendingDocumentUrl = url
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	Shortcut {
		sequence: "Backspace"
		context: Qt.ApplicationShortcut
		enabled: deleteSelectedComponentAction.enabled
		onActivated: deleteSelectedComponentAction.trigger()
	}
	Shortcut {
		sequence: "Backspace"
		context: Qt.ApplicationShortcut
		enabled: deleteSelectedBusAction.enabled
		onActivated: deleteSelectedBusAction.trigger()
	}

	function startBusWire(busId, busPort) {
		pendingWire = {kind:"bus", id:busId, busPort:busPort}
	}

	function handleComponentPort(block, port) {
		if (block.generic) {
			selectComponent(block)
			return
		}
		if (pendingWire && pendingWire.kind === "bus") {
			guiController.connectComponent(block.kind, block.id, pendingWire.id, port, pendingWire.busPort)
			if (connectionWasApplied(block.kind, block.id, pendingWire.id, port))
				pendingWire = null
		} else {
			selectComponent(block)
			startWire(block, port)
		}
	}

	function nearestComponentPort(block, x, y) {
		var count = isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
		var nearest = -1, nearestDistance = Infinity
		for (var port = 0; port < count; port++) {
			var offset = componentPortOffset(block, port, 1)
			var dx = x - componentGlyphWidth(block) / 2 - offset.x
			var dy = y - componentGlyphHeight(block) / 2 - offset.y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = port; nearestDistance = distance }
		}
		return nearestDistance <= 18 * 18 ? nearest : -1
	}

	function nearestBusPort(bus, x, y, width, height) {
		var ports = busPortIndices(bus), nearest = -1, nearestDistance = Infinity
		for (var i = 0; i < ports.length; i++) {
			var side = ports[i]
			var dx = x - busPortMarkerX(bus, side, width)
			var dy = y - busPortMarkerY(bus, side, height)
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = side; nearestDistance = distance }
		}
		return nearestDistance <= 20 * 20 ? nearest : -1
	}

	function handleLargeNetworkClick(x, y) {
		var scale = Math.max(0.01, networkCanvas.scaleFactor)
		var sceneX = networkCanvas.viewOriginX + x / scale
		var sceneY = networkCanvas.viewOriginY + y / scale
		var blocks = componentBlocks()
		var radiusSquared = Math.pow(18 / scale, 2)
		function hitComponentPort() {
			var nearestBlock = null, nearestPort = -1, nearestDistance = radiusSquared
			for (var i = 0; i < blocks.length; i++) {
				var block = blocks[i]
				var count = isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
				for (var port = 0; port < count; port++) {
					var offset = componentPortOffset(block, port, canvasGlyphScale())
					var dx = sceneX - (block.x * networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (block.y * networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBlock = block
						nearestPort = port
						nearestDistance = distance
					}
				}
			}
			if (!nearestBlock) return false
			handleComponentPort(nearestBlock, nearestPort)
			return true
		}
		function hitBusPort() {
			var buses = diagramBuses(), nearestBus = null, nearestPort = -1
			var nearestDistance = radiusSquared
			for (var i = 0; i < buses.length; i++) {
				var bus = buses[i]
				var ports = busPortIndices(bus)
				for (var pi = 0; pi < ports.length; pi++) {
					var side = ports[pi]
					var offset = busPortOffset(bus, side, canvasGlyphScale())
					var dx = sceneX - (bus.x * networkCanvas.sceneWidth + offset.x)
					var dy = sceneY - (bus.y * networkCanvas.sceneHeight + offset.y)
					var distance = dx * dx + dy * dy
					if (distance <= nearestDistance) {
						nearestBus = bus
						nearestPort = side
						nearestDistance = distance
					}
				}
			}
			if (!nearestBus) return false
			if (pendingWire && pendingWire.kind !== "bus") connectPending(nearestBus.id, nearestPort)
			else startBusWire(nearestBus.id, nearestPort)
			return true
		}
		// The large-network hit layer sits above the symbol delegates. Route the
		// click to the opposite endpoint type first so connection attempts work
		// identically at overview zoom and at normal canvas zoom.
		if (pendingWire && pendingWire.kind === "bus")
			return hitComponentPort()
		if (pendingWire)
			return hitBusPort()
		return hitComponentPort() || hitBusPort()
	}

	function canRunCase() {
		if (guiController.running || guiController.previewing || guiController.layouting) return false
		if (rootWindow.isCppReadonly()) return false
		if (rootWindow.isGenericCxxExample()) return true
		var config = rootWindow.networkConfiguration
		if (rootWindow.isEmtCanvas()) {
			var nativeBuses = config.buses || [], nativeComponents = config.emt3Components || []
			return nativeBuses.length > 0 && nativeComponents.length > 0
		}
		if (guiController.templateId === "ieee39" || guiController.templateId === "ieee118" || guiController.templateId === "cim-import") return true
		var isIeee9 = guiController.templateId === "ieee9-pf"
		var loads = isIeee9 ? (config.extraLoads || []) : (config.loads || [])
		var lines = isIeee9 ? (config.extraLines || []) : (config.lines || [])
		var transformers = isIeee9 ? (config.extraTransformers || []) : []
		for (var i = 0; i < loads.length; i++) if (!loads[i].bus) return false
		for (var j = 0; j < lines.length; j++) if (!lines[j].from || !lines[j].to) return false
		for (var k = 0; k < transformers.length; k++) if (!transformers[k].from || !transformers[k].to) return false
		if (!isIeee9) {
			var buses = config.buses || [], seen = {}, stack = [config.sourceBus]
			while (stack.length) {
				var current = stack.pop()
				if (seen[current]) continue
				seen[current] = true
				for (var edge = 0; edge < lines.length; edge++) {
					if (lines[edge].from === current && !seen[lines[edge].to]) stack.push(lines[edge].to)
					if (lines[edge].to === current && !seen[lines[edge].from]) stack.push(lines[edge].from)
				}
			}
			for (var b = 0; b < buses.length; b++) if (!seen[buses[b].id]) return false
		} else {
			var ieeeBuses = config.layoutBuses || [], extraLines = config.extraLines || [], extraTransformers = config.extraTransformers || []
			var connected = {}, ieeeStack = ["BUS1"]
			var edges = [["BUS5","BUS4"],["BUS6","BUS4"],["BUS7","BUS5"],["BUS9","BUS6"],["BUS7","BUS8"],["BUS8","BUS9"],["BUS1","BUS4"],["BUS2","BUS7"],["BUS3","BUS9"]]
			for (var el = 0; el < extraLines.length; el++) edges.push([extraLines[el].from, extraLines[el].to])
			for (var et = 0; et < extraTransformers.length; et++) edges.push([extraTransformers[et].from, extraTransformers[et].to])
			while (ieeeStack.length) {
				var here = ieeeStack.pop()
				if (connected[here]) continue
				connected[here] = true
				for (var ie = 0; ie < edges.length; ie++) {
					if (edges[ie][0] === here && !connected[edges[ie][1]]) ieeeStack.push(edges[ie][1])
					if (edges[ie][1] === here && !connected[edges[ie][0]]) ieeeStack.push(edges[ie][0])
				}
			}
			for (var eb = 0; eb < ieeeBuses.length; eb++) if (!connected[ieeeBuses[eb].id]) return false
		}
		return true
	}

	function findBus(busId) {
		return busLookupById[busId] || null
	}

	function isOneTerminalBlock(block) {
		if (block.terminalCount !== undefined && block.terminalCount !== null)
			return Number(block.terminalCount) === 1
		return block.kind === "load" || block.kind === "source"
	}

	function onePortSide(block) {
		var bus = findBus(block.bus)
		if (!isIecSymbolStyle()) {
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
		if (Math.abs(busDx) >= Math.abs(busDy)) return busDx <= 0 ? 0 : 1
		return busDy <= 0 ? 2 : 3
	}

	function componentSymbolPortAxis(block) {
		var artwork = componentArtworkName(block.kind, block.title, block.symbolKind)
		return artwork === "source" || artwork === "generator" ? "vertical" : "horizontal"
	}

	function componentPortOffset(block, port, additionalScale, forcedSide) {
		var side = forcedSide === undefined
			? componentPortSide(block, port)
			: forcedSide
		return guiController.componentPortOffset(
			isIecSymbolStyle(),
			isIecSymbolStyle() && usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind),
			Number(block.rotationDeg || 0), side,
			additionalScale === undefined ? 1 : additionalScale)
	}

	function componentPortPosition(block, port, additionalScale) {
		var offset = componentPortOffset(block, port, additionalScale)
		return Qt.point(block.x * networkCanvas.sceneWidth + offset.x,
			block.y * networkCanvas.sceneHeight + offset.y)
	}

	function componentGlyphWidth(block) {
		if (!isIecSymbolStyle()) return 88 * blockSizeScale
		if (usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return componentSymbolImageWidth(block) * blockSizeScale
		var steps = guiController.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 60 : 88) * blockSizeScale
	}

	function componentGlyphHeight(block) {
		if (!isIecSymbolStyle()) return 50 * blockSizeScale
		if (usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind)) return componentSymbolImageHeight(block) * blockSizeScale
		var steps = guiController.rotationSteps(Number(block.rotationDeg || 0))
		return (steps % 2 ? 88 : 60) * blockSizeScale
	}

	function componentLabelWidth(block) {
		var label = String(block.title || block.id || "")
		var readableWidth = Math.max(60, Math.min(180, label.length * 6)) * blockSizeScale
		return Math.max(componentGlyphWidth(block), readableWidth)
	}

	function rotatePortSide(side, rotationDeg) {
		return guiController.rotatePortSide(side, rotationDeg)
	}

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
		if (isIecSymbolStyle()) {
			var endpointBusId = port === 0 ? block.from : block.to
			var endpointBus = findBus(endpointBusId)
			if (endpointBus) {
				var dx = (endpointBus.x - block.x) * networkCanvas.sceneWidth
				var dy = (endpointBus.y - block.y) * networkCanvas.sceneHeight
				var baseAxis = componentSymbolPortAxis(block)
				var verticalAxis = guiController.componentPortsAreVertical(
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

	function selectNode(busId, name) {
		selectedComponentId = ""
		selectedComponentKind = ""
		selectedBusId = busId
		selectedName = name
		selectedType = "Bus"
		networkCanvas.requestPaint()
	}

	function lineChoices() {
		var blocks = componentBlocks(), choices = []
		for (var i = 0; i < blocks.length; i++)
			if (blocks[i].kind === "line")
				choices.push({id: blocks[i].id, label: blocks[i].title + " · " + blocks[i].id})
		return choices
	}

	function selectComponent(block) {
		selectedComponentId = block.id
		selectedComponentKind = block.kind
		selectedBusId = ""
		selectedName = block.title + " · " + block.id
		selectedType = block.kind
	}

	function textEditorHasFocus() {
		var focused = activeFocusItem
		while (focused) {
			if (focused instanceof TextField || focused instanceof TextArea ||
				focused instanceof TextEdit || focused instanceof TextInput ||
				focused instanceof SpinBox ||
				focused instanceof ComboBox)
				return true
			focused = focused.parent
		}
		return false
	}

	function selectedComponentBlock() {
		if (!selectedComponentId) return null
		var blocks = componentBlocks()
		for (var i = 0; i < blocks.length; ++i)
			if (blocks[i].id === selectedComponentId) return blocks[i]
		return null
	}

	function canCopySelectedComponent() {
		var block = selectedComponentBlock()
		return !textEditorHasFocus() && block && block.emt3
	}

	function copySelectedComponent() {
		if (!canCopySelectedComponent()) return false
		copiedComponentId = selectedComponentId
		return true
	}

	function duplicateSelectedComponent() {
		var block = selectedComponentBlock()
		if (textEditorHasFocus() || !block || !block.emt3) return ""
		var copyId = guiController.duplicateComponent(block.id,
			block.x + 0.045, block.y + 0.045)
		if (!copyId) return ""
		var blocks = componentBlocks()
		for (var i = 0; i < blocks.length; ++i)
			if (blocks[i].id === copyId) { selectComponent(blocks[i]); break }
		return copyId
	}

	function canRotateSelectedComponent() {
		var block = selectedComponentBlock()
		return !textEditorHasFocus() && block && block.emt3 && block.removable
	}

	function rotateSelectedComponent() {
		if (!canRotateSelectedComponent()) return false
		guiController.rotateComponent(selectedComponentId)
		return true
	}

	function pasteCopiedComponentAtViewCenter() {
		if (textEditorHasFocus() || !copiedComponentId) return ""
		var center = canvasScene.mapFromItem(canvasViewport,
			canvasViewport.width / 2, canvasViewport.height / 2)
		return pasteCopiedComponentAt(
			center.x / Math.max(1, networkCanvas.sceneWidth),
			center.y / Math.max(1, networkCanvas.sceneHeight))
	}

	function canDeleteSelectedComponent() {
		if (!selectedComponentId) return false
		var blocks = componentBlocks(), removable = false
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === selectedComponentId) {
				removable = !!blocks[i].removable
				break
			}
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedComponent() {
		if (!canDeleteSelectedComponent()) return false
		guiController.deleteComponent(selectedComponentKind, selectedComponentId)
		selectedComponentId = ""
		selectedComponentKind = ""
		selectedName = ""
		selectedType = ""
		contextComponent = null
		return true
	}

	function canDeleteSelectedBus() {
		if (!selectedBusId || isGenericCxxExample()) return false
		var config = networkConfiguration
		var buses = guiController.templateId === "ieee9-pf" ? (config.extraBuses || []) : (config.buses || [])
		var removable = false
		for (var i = 0; i < buses.length; i++) {
			if (buses[i].id !== selectedBusId) continue
			if (guiController.templateId === "ieee9-pf")
				removable = i === buses.length - 1
			else
				removable = guiController.templateId === "emt3-canvas"
					? buses.length > 2
					: buses.length > 2 && selectedBusId !== config.sourceBus
			break
		}
		if (!removable) return false
		return !textEditorHasFocus()
	}

	function deleteSelectedBus() {
		if (!canDeleteSelectedBus()) return false
		guiController.deleteComponent("bus", selectedBusId)
		selectedBusId = ""
		selectedName = ""
		selectedType = ""
		return true
	}

	function removeContextComponent() {
		if (!contextComponent || !contextComponent.removable) return false
		var id = contextComponent.id
		guiController.deleteComponent(contextComponent.kind, id)
		if (selectedComponentId === id) {
			selectedComponentId = ""
			selectedComponentKind = ""
			selectedName = ""
			selectedType = ""
		}
		contextComponent = null
		return true
	}

	function openComponentContextMenu(block, mouseArea, x, y) {
		canvasContextMenu.close()
		busContextMenu.close()
		contextComponent = block
		selectComponent(block)
		var pointInContent = mouseArea.mapToItem(rootWindow.contentItem, x, y)
		componentContextMenu.parent = rootWindow.contentItem
		componentContextMenu.x = pointInContent.x
		componentContextMenu.y = pointInContent.y
		componentContextMenu.open()
	}

	function addEventForContextComponent(type) {
		if (!contextComponent) return
		var eventIndex = guiController.addCanvasEvent(type)
		if (eventIndex < 0) return
		guiController.updateCanvasEvent(eventIndex, "target", contextComponent.id)
		settingsPopup.close()
		eventsPanelOpen = true
		eventsPopup.open()
	}

	function showContextComponentResults() {
		if (!contextComponent) return
		resultsExpanded = true
		var series = guiController.results.plotSeries || []
		for (var i = 0; i < series.length; ++i) {
			if ((series[i].name || "").indexOf(contextComponent.id) >= 0) {
				genericPrimaryIndex = i
				break
			}
		}
	}

	function pasteCopiedComponentAt(x, y) {
		if (!copiedComponentId) return ""
		var newId = guiController.duplicateComponent(copiedComponentId, x, y)
		if (!newId) {
			guiController.appendLog("Could not paste the copied component here.")
			return ""
		}
		var blocks = componentBlocks()
		for (var i = 0; i < blocks.length; ++i) {
			if (blocks[i].id === newId) {
				selectComponent(blocks[i])
				break
			}
		}
		return newId
	}

	function openCanvasContextMenu(mouseArea, x, y) {
		componentContextMenu.close()
		busContextMenu.close()
		contextCanvasPosition = Qt.point((x + networkCanvas.viewOriginX) / Math.max(1, networkCanvas.sceneWidth),
			(y + networkCanvas.viewOriginY) / Math.max(1, networkCanvas.sceneHeight))
		var pointInContent = mouseArea.mapToItem(rootWindow.contentItem, x, y)
		canvasContextMenu.parent = rootWindow.contentItem
		canvasContextMenu.x = pointInContent.x
		canvasContextMenu.y = pointInContent.y
		canvasContextMenu.open()
	}

	function openBusContextMenu(busId, busName, mouseArea, x, y) {
		componentContextMenu.close()
		canvasContextMenu.close()
		contextBusId = busId
		selectNode(busId, busName)
		var pointInContent = mouseArea.mapToItem(rootWindow.contentItem, x, y)
		busContextMenu.parent = rootWindow.contentItem
		busContextMenu.x = pointInContent.x
		busContextMenu.y = pointInContent.y
		busContextMenu.open()
	}

	function fitCanvasView() { fitCanvasTimer.restart() }
	function cancelCanvasAutoFit() {
		canvasViewInteractionGeneration += 1
		fitCanvasAfterLayout = false
		fitCanvasViewActive = false
		fitCanvasTimer.stop()
	}
	function applyCanvasViewFit() {
		applyingWorkspaceState = true
		fitCanvasViewActive = rootWindow.diagramBuses().length > 0
		var safeWidth = Math.max(120, canvasViewport.width - 24)
		var safeHeight = Math.max(120, canvasViewport.height - 24)
		var fitScale = Math.min(safeWidth / diagram.layoutWidth,
			 safeHeight / diagram.layoutHeight)
		if (rootWindow.largeNetworkView()) {
			// Fit the full generated bounds on first open. Symbols retain a
			// readable minimum screen size through canvasGlyphScale and can be
			// enlarged with the normal zoom controls.
			networkCanvas.scaleFactor = Math.max(0.05, Math.min(0.5, fitScale))
		} else networkCanvas.scaleFactor = Math.max(0.05, Math.min(0.9, fitScale))
		rootWindow.centerFittedCanvasViewport()
		Qt.callLater(function() { rootWindow.centerFittedCanvasViewport() })
	}
	function centerFittedCanvasViewport() {
		if (!fitCanvasViewActive) return
		applyingWorkspaceState = true
		canvasViewport.contentX = Math.max(0,
			(canvasViewport.contentWidth - canvasViewport.width) / 2)
		canvasViewport.contentY = Math.max(0,
			(canvasViewport.contentHeight - canvasViewport.height) / 2)
		applyingWorkspaceState = false
		persistProjectWorkspaceState()
	}

	function contextComponentIsLoad() {
		return contextComponentSupportsEvent("load-step")
	}

	function contextComponentIsSwitch() {
		return contextComponentSupportsEvent("switch")
	}

	function contextComponentSupportsEvent(type) {
		if (!contextComponent || !contextComponent.id) return false
		var targets = eventTargets(type)
		for (var i = 0; i < targets.length; ++i)
			if (targets[i].id === contextComponent.id) return true
		return false
	}

	function selectedComponentData() {
		if (!selectedComponentId) return null
		var config = rootWindow.networkConfiguration
		if (rootWindow.isGenericCxxExample()) {
			var imported = config.genericTopology || {}, importedComponents = imported.components || []
			for (var ci = 0; ci < importedComponents.length; ci++)
				if (importedComponents[ci].id === selectedComponentId) return importedComponents[ci].parameters || {}
			return null
		}
		var native = config.emt3Components || []
		for (var ni = 0; ni < native.length; ni++)
			if (native[ni].id === selectedComponentId) return native[ni].parameters || {}
		var keys = ["baseComponents", "loads", "extraLoads", "generators", "transformers", "extraTransformers", "lines", "extraLines"]
		for (var k = 0; k < keys.length; k++) {
			var items = config[keys[k]] || []
			for (var i = 0; i < items.length; i++) if (items[i].id === selectedComponentId) return items[i]
		}
		return null
	}

	function selectedParameterRows() {
		var item = selectedComponentData(), rows = []
		if (!item) return rows
		if (rootWindow.isGenericCxxExample()) {
			var imported = rootWindow.networkConfiguration.genericTopology || {}
			for (var ci = 0; ci < (imported.components || []).length; ci++) {
				var component = imported.components[ci]
				if (component.id !== selectedComponentId) continue
				rows.push({label:"Model type", value:component.modelType || component.kind, displayValue:component.modelType || component.kind, key:"modelType", editable:false})
				var values = component.parameters || {}
				for (var parameter in values) rows.push({label:rootWindow.parameterValueLabel(parameter), value:String(values[parameter]), displayValue:String(values[parameter]), key:parameter, editable:false})
				return rows
			}
			return rows
		}
		var nativeComponents = rootWindow.networkConfiguration.emt3Components || [], isNative = false
		for (var ni = 0; ni < nativeComponents.length; ni++)
			if (nativeComponents[ni].id === selectedComponentId) { isNative = true; break }
		var labels = {id:"Component ID", bus:"Connected bus", from:"From bus", to:"To bus",
			activePowerKw:"Active power · kW", reactivePowerKvar:"Reactive power · kvar",
			activePowerMw:"Active power · MW", reactivePowerMvar:"Reactive power · Mvar",
			voltageV:"Voltage setpoint · V", ratedPowerKVA:"Rated power · kVA",
			nominalVoltagePrimaryV:"Primary voltage · V", nominalVoltageSecondaryV:"Secondary voltage · V",
			ratedPowerVA:"Rated power · VA", resistanceOhm:"Resistance · Ω", inductanceH:"Inductance · H",
			capacitanceF:"Capacitance · F", ratioAbs:"Turns ratio", phaseShiftRad:"Phase shift · rad",
			noLoadCurrentPu:"No-load current · pu", noLoadLossPu:"No-load loss · pu"}
		for (var key in item) {
			if (key === "x" || key === "y" || (key === "name" && isNative) || key === "fromBusPort" || key === "toBusPort" || key === "busPort") continue
			var label = labels[key] || key.replace(/([A-Z])/g, " $1").replace(/^./, function(c) { return c.toUpperCase() })
			var generatorSetpoint = selectedComponentKind === "source" &&
				["voltageV", "ratedPowerKVA"].includes(key)
			if (selectedComponentKind === "source" && key === "activePowerKw" && item.busType !== "Slack")
				generatorSetpoint = true
			if (selectedComponentKind === "source" && key === "activePowerKw" && item.busType === "Slack")
				label = "Initial active power · kW (slack output is calculated)"
			var unitView = engineeringParameterView(key, Number(item[key]), label)
			if (unitView) label = unitView.label
			var benchmarkEditable = false
			if (!isNative) {
				var isIeee9BaseComponent = guiController.templateId === "ieee9-pf" && String(item.id || "").indexOf("base") === 0
				if (selectedComponentKind === "load")
					benchmarkEditable = ["activePowerMw", "reactivePowerMvar", "activePowerKw", "reactivePowerKvar"].includes(key)
				else if (selectedComponentKind === "line")
					benchmarkEditable = ["resistanceOhm", "inductanceH", "capacitanceF"].includes(key) || (isIeee9BaseComponent && key === "conductanceS")
				else if (selectedComponentKind === "transformer" && guiController.templateId === "ieee9-pf")
					benchmarkEditable = ["resistanceOhm", "inductanceH"].includes(key) || (isIeee9BaseComponent && ["nominalVoltagePrimaryV", "nominalVoltageSecondaryV", "ratioAbs"].includes(key))
			}
			rows.push({label:label, value:String(item[key]), displayValue:unitView ? unitView.value : String(item[key]),
				displayFactor:unitView ? unitView.factor : 1, key:key,
				editable:generatorSetpoint || benchmarkEditable || (isNative && typeof item[key] === "number"),
				booleanValue:isNative && typeof item[key] === "boolean"})
		}
		return rows
	}

	// Native EMT component parameters are stored in SI. Scale only their
	// presentation; writes convert back through displayFactor before reaching
	// the model. Benchmark data already expressed in kW/MW stays untouched.
	function engineeringParameterView(key, value, label) {
		return EngineeringUnits.parameterView(key, value, label)
	}
	function engineeringPlotScale(values, unit, overlays) {
		return EngineeringUnits.plotScale(values, unit, overlays || [])
	}
	function parameterTableCategory(kind) { return ParameterTableModel.parameterTableCategory(kind) }
	function parameterTableKind(item, listKey) { return ParameterTableModel.parameterTableKind(item, listKey) }
	function parameterBusDisplayName(id, config) { return ParameterTableModel.parameterBusDisplayName(id, config) }
	function parameterModelLabel(kind) { return guiController.componentModelDisplayLabel(kind) || ParameterTableModel.parameterModelLabel(kind) }
	function parameterDisplayName(kind, item, index, config) { return ParameterTableModel.parameterDisplayName(kind, item, index, config, guiController.componentModelDisplayLabel(kind)) }
	function parameterValueLabel(key) { return ParameterTableModel.parameterValueLabel(key) }
	function parameterTableDisplayValue(value) { return ParameterTableModel.parameterTableDisplayValue(value) }
	function buildParameterTableRows() {
		return ParameterTableModel.buildRows(rootWindow.networkConfiguration, {
			genericCxx: rootWindow.isGenericCxxExample(),
			templateId: guiController.templateId,
			modelLabel: function(kind) { return guiController.componentModelDisplayLabel(kind) },
			isEditable: function(id, key) { return guiController.isComponentParameterEditable(id, key) },
			isDisplayable: function(id, key, kind, listKey) { return guiController.isComponentParameterDisplayable(id, key, kind, listKey) }
		})
	}
	function allParameterTableRows() {
		if (parameterTableDataDirty) {
			parameterTableAllRows = buildParameterTableRows()
			parameterTableDataDirty = false
		}
		return parameterTableAllRows
	}
	function refreshParameterTableData() {
		parameterTableDataDirty = true
		if (parameterTableExpanded) {
			// C++ topology imports expose parameters on components, not bus rows.
			// Open the first category that actually has model data so the overview
			// does not appear blank on its default Buses tab.
			parameterTableAllRows = buildParameterTableRows()
			parameterTableDataDirty = false
			if (rootWindow.isGenericCxxExample()) {
				var currentHasValues = false
				for (var i = 0; i < parameterTableAllRows.length; i++) {
					var row = parameterTableAllRows[i]
					if (row.category === parameterTableTabIndex && row.editable.length > 0) {
						currentHasValues = true
						break
					}
				}
				if (!currentHasValues) {
					for (var category = 0; category < 8; category++) {
						var hasValues = false
						for (var rowIndex = 0; rowIndex < parameterTableAllRows.length; rowIndex++) {
							var candidate = parameterTableAllRows[rowIndex]
							if (candidate.category === category && candidate.editable.length > 0) {
								hasValues = true
								break
							}
						}
						if (hasValues) {
							parameterTableTabIndex = category
							break
						}
					}
				}
			}
			refreshParameterTableView()
		}
	}
	function refreshParameterTableView() {
		if (parameterTableDataDirty) {
			parameterTableAllRows = buildParameterTableRows()
			parameterTableDataDirty = false
		}
		var query = parameterTableSearch.trim().toLowerCase()
		var rows = parameterTableAllRows.filter(function(row) {
			return row.category === parameterTableTabIndex && (!query ||
				[row.name, row.id, row.kind, row.connected].join(" ").toLowerCase().indexOf(query) >= 0)
		})
		var key = parameterTableSortKey, ascending = parameterTableSortAscending
		rows.sort(function(a, b) {
			if (query) {
				var aExact = String(a.id || "").toLowerCase() === query ||
					String(a.name || "").toLowerCase() === query
				var bExact = String(b.id || "").toLowerCase() === query ||
					String(b.name || "").toLowerCase() === query
				if (aExact !== bExact) return aExact ? -1 : 1
			}
			var av = String(a[key] || "").toLowerCase(), bv = String(b[key] || "").toLowerCase()
			return (av < bv ? -1 : (av > bv ? 1 : 0)) * (ascending ? 1 : -1)
		})
		parameterTableVisibleRows = rows
		var columns = ({}), result = []
		for (var i = 0; i < rows.length; i++)
			for (var p = 0; p < rows[i].editable.length; p++) {
				var parameter = rows[i].editable[p]
				if (!columns[parameter.key]) columns[parameter.key] = {key:parameter.key, label:parameter.label, maxValue:0}
				var numericValue = Number(parameter.value)
				if (isFinite(numericValue)) columns[parameter.key].maxValue = Math.max(columns[parameter.key].maxValue, Math.abs(numericValue))
			}
		for (var columnKey in columns) {
			var column = columns[columnKey]
			var view = rootWindow.engineeringParameterView(columnKey, column.maxValue, column.label)
			column.factor = view ? view.factor : 1
			column.label = view ? view.label : column.label
			result.push(column)
		}
		result.sort(function(a, b) {
			var left = String(a.label).toLowerCase(), right = String(b.label).toLowerCase()
			return left < right ? -1 : (left > right ? 1 : a.key.localeCompare(b.key))
		})
		parameterTableVisibleColumns = result
	}
	function parameterTableValueForComponent(id, key) {
		var rows = allParameterTableRows()
		for (var i = 0; i < rows.length; i++) {
			if (rows[i].id !== id) continue
			for (var p = 0; p < rows[i].editable.length; p++)
				if (rows[i].editable[p].key === key) return rows[i].editable[p].value
		}
		return undefined
	}
	function parameterTableRows() {
		return parameterTableVisibleRows
	}
	function parameterTableColumns() {
		return parameterTableVisibleColumns
	}
	function parameterTableColumnValue(row, key) {
		for (var i = 0; i < row.editable.length; i++)
			if (row.editable[i].key === key) return row.editable[i]
		return null
	}
	function parameterTableContentWidth() {
		return Math.max(0, parameterTableScrollView ? parameterTableScrollView.availableWidth : 0)
	}
	function parameterTableColumnUnit() {
		var columns = parameterTableColumns().length
		var available = Math.max(0, (parameterTableScrollView ? parameterTableScrollView.availableWidth : 0) - 36 - columns)
		return available / (3.9 + columns)
	}
	function parameterTableMetadataWidth(key) {
		var weights = {name: 1.05, id: 0.9, kind: 0.8, connected: 1.15}
		return parameterTableColumnUnit() * (weights[key] || 1)
	}
	function parameterTableNumericColumnWidth() {
		return parameterTableColumnUnit()
	}
	function toggleParameterTableSelection(id, checked) {
		var next = ({})
		for (var key in parameterTableSelection) if (parameterTableSelection[key]) next[key] = true
		if (checked) next[id] = true
		else delete next[id]
		parameterTableSelection = next
	}
	function selectedParameterTableRows() {
		return parameterTableAllRows.filter(function(row) { return !!parameterTableSelection[row.id] })
	}
	function selectedParameterBulkKeys() {
		var rows = selectedParameterTableRows()
		if (!rows.length) return []
		return rows[0].editable.filter(function(parameter) {
			return parameter.editable !== false && rows.every(function(row) {
				return row.editable.some(function(candidate) {
					return candidate.key === parameter.key && candidate.editable !== false
				})
			})
		}).map(function(parameter) { return parameter.key })
	}
	function applyParameterBulk(key, operation, amount) {
		var rows = selectedParameterTableRows(), edits = [], error = ""
		if (!rows.length || !isFinite(amount)) error = "Select components and enter a valid numeric change."
		for (var i = 0; !error && i < rows.length; i++) {
			var row = rows[i], found = row.editable.find(function(parameter) { return parameter.key === key })
			if (!found || found.editable === false) { error = "The selected components do not share an editable version of this parameter."; break }
			var current = Number(found.value), value = operation === "Increase by %" ? current * (1 + amount / 100) : (operation === "Add value" ? current + amount : amount)
			if (!isFinite(value) || (value < 0 && key !== "susceptanceS") || value > 1e12 ||
				((key.endsWith("Ohm") || key.endsWith("H") || key === "ratioAbs" || (row.kind === "ssn-rlc" && key === "capacitanceF")) && value <= 0)) {
				error = "The preview contains a value outside the supported range for " + row.name + "."; break
			}
			edits.push({kind:row.kind, id:row.id, key:key, value:value})
		}
		if (error) { parameterBulkError = error; return false }
		if (!guiController.setComponentValues(edits)) { parameterBulkError = "The change was rejected. Check component support and parameter ranges."; return false }
		parameterBulkError = ""
		return true
	}
	function themePaletteSnapshot() {
		return {window: palette.window, base: palette.base, text: palette.text,
			button: palette.button, buttonText: palette.buttonText,
			busSymbol: componentSymbolTint("bus"), loadSymbol: componentSymbolTint("load"),
			highlight: palette.highlight, placeholder: palette.placeholderText}
	}

	function selectedComponentTitle() {
		if (!selectedComponentId) return ""
		var components = rootWindow.networkConfiguration.emt3Components || []
		for (var i = 0; i < components.length; i++)
			if (components[i].id === selectedComponentId) return components[i].title || components[i].kind
		return ""
	}

	function paletteGroupCollapsed(group) { return collapsedPaletteGroups[group] === undefined ? true : !!collapsedPaletteGroups[group] }
	function setAdvancedPaletteVisible(visible) { showAdvancedModelVariants = !!visible }
	function paletteComponents() {
		var components = guiController.emt3Components || []
		components = components.filter(function(component) {
			return !!component.dpSsnModel && !!component.emtSsnModel
		})
		if (showAdvancedModelVariants) return components
		return components.filter(function(component) { return !!component.primaryPalette })
	}
	function togglePaletteGroup(group) {
		var key = String(group), state = {}
		for (var existing in collapsedPaletteGroups)
			state[existing] = collapsedPaletteGroups[existing]
		state[key] = !paletteGroupCollapsed(key)
		collapsedPaletteGroups = state
	}

	function selectedComponentValue(key, fallback) {
		var item = selectedComponentData()
		return item && item[key] !== undefined ? item[key] : fallback
	}

	function currentSeries() {
		var r = guiController.results
		if (guiController.mode === "PF") {
			if (resultMetric === "Active power") return r.activePowerMw || []
			if (resultMetric === "Reactive power") return r.reactivePowerMvar || []
			return r.voltagePu || []
		}
		if (resultMetric === "Current") return r.current || []
		if (resultMetric === "Active power") return r.activePower || []
		if (resultMetric === "Reactive power") return r.reactivePower || []
		if (resultMetric === "Frequency") return r.frequency || []
		return r.voltage || []
	}

	function currentUnit() {
		if (guiController.mode !== "PF") {
			if (resultMetric === "Current") return "A"
			if (resultMetric === "Active power") return "MW"
			if (resultMetric === "Reactive power") return "Mvar"
			if (resultMetric === "Frequency") return "Hz"
			return guiController.mode === "EMT" ? "V" : "V rms"
		}
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		return "pu"
	}

	function currentRange(values) {
		if (guiController.mode === "PF" && resultMetric === "Voltage magnitude") return [0.9, 1.1]
		if (!values || values.length === 0) return [-1, 1]
		var low = Number(values[0]), high = Number(values[0])
		for (var i = 1; i < values.length; i++) {
			low = Math.min(low, Number(values[i]))
			high = Math.max(high, Number(values[i]))
		}
		var pad = (high - low) * 0.12
		if (pad === 0) pad = Math.max(Math.abs(high) * 0.1, 1)
		return [low - pad, high + pad]
	}

	function secondarySeries() {
		var r = guiController.results
		if (guiController.mode === "PF") {
			if (resultMetric === "Voltage angle") return r.voltageAngleDeg || []
			if (resultMetric === "Reactive power") return r.reactivePowerMvar || []
			if (resultMetric === "Load consumption") return r.loadConsumptionMw || []
			return r.activePowerMw || []
		}
		if (resultMetric === "Current") return r.current || []
		if (resultMetric === "Active power") return r.activePower || []
		if (resultMetric === "Reactive power") return r.reactivePower || []
		if (resultMetric === "Frequency") return r.frequency || []
		return r.current || []
	}

	function secondaryUnit() {
		if (guiController.mode === "PF") {
			if (resultMetric === "Voltage angle") return "deg"
			return resultMetric === "Reactive power" ? "Mvar" : "MW"
		}
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		if (resultMetric === "Frequency") return "Hz"
		return "A"
	}

	function genericSeriesList() { return guiController.results.plotSeries || [] }
	function usesLoggedSignalPlots() { return isGenericCxxExample() || genericSeriesList().length > 0 }
	function genericSeriesLabels() {
		var list = genericSeriesList(), labels = []
		for (var i = 0; i < list.length; i++) labels.push(list[i].name)
		return labels
	}
	function signalCategory(signal) {
		var name = String(signal.name || "").toLowerCase()
		var unit = String(signal.unit || "").toLowerCase()
		if (/frequency|rotor speed|speed ·|slip|angle|pll|delta/.test(name)) return "Frequency & Dynamics"
		if (/reactive power|reactive ·/.test(name)) return "Reactive Power"
		if (/active power|active ·/.test(name)) return "Active Power"
		if (/current|current magnitude/.test(name) || ["a", "ka", "ma"].includes(unit)) return "Currents"
		if (/voltage|voltage magnitude/.test(name) || ["v", "kv", "mv", "pu"].includes(unit)) return "Voltages"
		return "Other"
	}
	function signalGroup(signal) {
		var signalName = String(signal.name || "")
		if (/^Voltage RMS · pu · Node \d+$/.test(signalName)) return "RMS voltages (pu)"
		var parts = signalName.split(" · ")
		if (parts.length > 1) return parts.slice(1).join(" · ").trim() || "Network"
		var name = String(signal.name || "").trim()
		var atIndex = name.lastIndexOf(" @ ")
		return atIndex >= 0 ? name.slice(atIndex + 3).trim() : "Network"
	}
	function signalPickerLabel(signal) {
		var name = String(signal.name || "")
		var match = name.match(/^Voltage RMS · pu · Node (\d+)$/)
		return match ? "Node " + match[1] : name
	}
	function signalPickerModel(signals, allowedIndices) {
		var source = signals || [], categories = ["Voltages", "Currents", "Active Power", "Reactive Power", "Frequency & Dynamics", "Other"]
		var selected = null
		if (allowedIndices instanceof Array) {
			selected = ({})
			for (var ai = 0; ai < allowedIndices.length; ai++) selected[String(allowedIndices[ai])] = true
		}
		var result = []
		for (var ci = 0; ci < categories.length; ci++) {
			var category = categories[ci], groups = ({}), groupNames = []
			for (var si = 0; si < source.length; si++) {
				if (selected && !selected[String(si)]) continue
				if (rootWindow.signalCategory(source[si]) !== category) continue
				var group = rootWindow.signalGroup(source[si])
				if (!groups[group]) { groups[group] = []; groupNames.push(group) }
				groups[group].push({signalIndex:si, signal:source[si]})
			}
			if (!groupNames.length) continue
			result.push({kind:"category", label:category})
			groupNames.sort(function(a, b) { return a.localeCompare(b) })
			for (var gi = 0; gi < groupNames.length; gi++) {
				var groupName = groupNames[gi]
				result.push({kind:"group", label:groupName})
				var entries = groups[groupName]
				if (groupName === "RMS voltages (pu)")
					entries.sort(function(a, b) {
						var an = Number((String(a.signal.name).match(/Node (\d+)$/) || [0, 0])[1])
						var bn = Number((String(b.signal.name).match(/Node (\d+)$/) || [0, 0])[1])
						return an - bn
					})
				for (var ei = 0; ei < entries.length; ei++) {
					var entry = entries[ei], signal = entry.signal
					result.push({kind:"signal", signalIndex:entry.signalIndex,
						label:rootWindow.signalPickerLabel(signal) || ("Signal " + (entry.signalIndex + 1)),
						unit:String(signal.unit || "")})
				}
			}
		}
		return result
	}
	function signalPickerIndex(items, signalIndex) {
		for (var i = 0; i < (items || []).length; i++)
			if (items[i].kind === "signal" && Number(items[i].signalIndex) === Number(signalIndex)) return i
		return -1
	}
	function firstSignalPickerIndex(items) {
		for (var i = 0; i < (items || []).length; i++)
			if (items[i].kind === "signal") return i
		return -1
	}
	function workspaceSignalPickerModel(runIndex) { return rootWindow.signalPickerModel(rootWindow.workspaceSignals(runIndex)) }
	function workspaceOverlayPickerModel(tileIndex) {
		var config = rootWindow.tileConfiguration(tileIndex)
		return rootWindow.signalPickerModel(rootWindow.workspaceSignals(config.run), rootWindow.tileOverlayOptions(tileIndex).map(function(option) { return option.index }))
	}
	function pickerSignalIndex(items, pickerIndex) {
		return pickerIndex >= 0 && pickerIndex < (items || []).length && items[pickerIndex].kind === "signal"
			? Number(items[pickerIndex].signalIndex) : -1
	}
	function genericSeries(index) {
		var list = genericSeriesList()
		return index >= 0 && index < list.length ? list[index] : ({name:"Logged signal", unit:"", values:[], times:[]})
	}
	function recordPlotRun() {
		var result = guiController.results || {}
		var runId = result.runId || ""
		var initResult = result.powerFlowInitialization || {}
		if (!runId || (!((result.plotSeries || []).length) && !((result.voltagePu || []).length) &&
			!((initResult.voltagePu || []).length)) ||
			(plotRuns.length > 0 && plotRuns[0].runId === runId)) return
		var previousRuns = plotRuns.slice(0)
		var previousAssets = workspaceRunAssetsFor(previousRuns)
		var resultReference = guiController.archivePlotRunSnapshot(runId, result)
		var updated = [{runId: runId, sequence: result.runSequence || 0,
			mode: guiController.mode, templateId: guiController.templateId,
			resultReference: resultReference, available: true, loaded: true, result: result}]
		for (var i = 0; i < previousRuns.length && updated.length < maximumArchivedPlotRuns; i++) {
			if (previousRuns[i].runId === runId) continue
			var previous = previousRuns[i]
			if (previous.resultReference) {
				updated.push({runId: previous.runId, sequence: previous.sequence,
					mode: previous.mode, templateId: previous.templateId,
					resultReference: previous.resultReference, available: previous.available,
					loaded: false, result: {}})
			} else updated.push(previous)
		}
		var updatedAssets = workspaceRunAssetsFor(updated)
		var remappedConfigurations = plotTileConfigurations.slice(0)
		for (var ci = 0; ci < remappedConfigurations.length; ci++) {
			if (!remappedConfigurations[ci]) continue
			var config = remappedConfigurations[ci], remapped = {}
			for (var key in config) remapped[key] = config[key]
			for (var ri = 0; ri < 2; ri++) {
				var runKey = ri === 0 ? "run" : "compareRun"
				if (remapped[runKey] === undefined) continue
				var oldIndex = Number(remapped[runKey])
				if (oldIndex < 0 || oldIndex >= previousAssets.length) continue
				var oldAsset = previousAssets[oldIndex], newIndex = -1
				if (oldAsset) {
					var previousRunId = previousRuns[oldAsset.runIndex].runId
					for (var ui = 0; ui < updatedAssets.length; ui++) {
						var candidate = updatedAssets[ui]
						if (candidate.kind === oldAsset.kind &&
							updated[candidate.runIndex].runId === previousRunId) { newIndex = ui; break }
					}
				}
				remapped[runKey] = newIndex >= 0 ? newIndex : (runKey === "compareRun" ? -1 : 0)
			}
			remappedConfigurations[ci] = remapped
		}
		plotRuns = updated
		loadingPlotRunIds = ({})
		plotTileConfigurations = remappedConfigurations
		persistProjectWorkspaceState()
	}
	function currentProjectWorkspaceState() {
		var savedRuns = []
		for (var i = 0; i < plotRuns.length; i++) {
			var run = plotRuns[i]
			savedRuns.push({runId: run.runId, sequence: run.sequence, mode: run.mode,
				templateId: run.templateId, resultReference: run.resultReference || ""})
		}
		return {rows: plotWorkspaceRows, columns: plotWorkspaceColumns,
			tiles: plotTileConfigurations, syncX: plotWorkspaceSyncX,
			plotAssetLayoutVersion: 2,
			plotRuns: savedRuns,
			maximizedTile: plotWorkspaceMaximizedTile,
			leftPanelExpanded: leftPanelExpanded, rightPanelExpanded: rightPanelExpanded,
			resultsExpanded: resultsExpanded,
			parameterTableExpanded: parameterTableExpanded,
			parameterTableTabIndex: parameterTableTabIndex,
			canvasScale: networkCanvas.scaleFactor,
			canvasX: canvasViewport.contentX, canvasY: canvasViewport.contentY}
	}
	function persistProjectWorkspaceState() {
		canvasWorkspacePersistTimer.stop()
		if (!workspaceStateReady || applyingWorkspaceState) return
		persistingWorkspaceState = true
		guiController.setWorkspaceState(currentProjectWorkspaceState())
		persistingWorkspaceState = false
	}
	function scheduleCanvasWorkspacePersistence() {
		if (!workspaceStateReady || applyingWorkspaceState) return
		// Zoom emits scale and viewport changes together. Persist their final
		// snapshot once after the interaction settles instead of fingerprinting
		// the full project for every intermediate coordinate.
		canvasWorkspacePersistTimer.restart()
	}
	function restoreProjectWorkspaceState() {
		var state = guiController.workspaceState || {}
		// The parameter overview is an auxiliary window, not a restored app
		// window. Always start each workspace restore with it closed.
		parameterTableExpanded = false
		fitCanvasViewActive = false
		applyingWorkspaceState = true
		var existingRuns = plotRuns, restoredRuns = [], restoredLoadingIds = ({})
		if (state.plotRuns instanceof Array) {
			for (var i = 0; i < state.plotRuns.length && i < maximumArchivedPlotRuns; i++) {
				var savedRun = state.plotRuns[i]
				var runId = savedRun.runId || "", reference = savedRun.resultReference || ""
				var existing = null
				for (var existingIndex = 0; existingIndex < existingRuns.length; existingIndex++) {
					if (existingRuns[existingIndex].runId === runId &&
						existingRuns[existingIndex].resultReference === reference) {
						existing = existingRuns[existingIndex]
						break
					}
				}
				if (existing) {
					restoredRuns.push(existing)
					if (loadingPlotRunIds[runId]) restoredLoadingIds[runId] = true
				} else restoredRuns.push({runId: runId, sequence: savedRun.sequence || 0,
					mode: savedRun.mode || "", templateId: savedRun.templateId || "",
					resultReference: reference,
					available: !!savedRun.resultReference, loaded: false, result: {}})
			}
		}
		plotRuns = restoredRuns
		loadingPlotRunIds = restoredLoadingIds
		var rows = Number(state.rows), columns = Number(state.columns)
		if (state.rows !== undefined && isFinite(rows)) plotWorkspaceRows = Math.max(1, Math.min(6, rows))
		if (state.columns !== undefined && isFinite(columns)) plotWorkspaceColumns = Math.max(1, Math.min(6, columns))
		if (state.tiles instanceof Array) {
			plotTileConfigurations = state.tiles
			if (Number(state.plotAssetLayoutVersion || 1) < 2) {
				var migratedTiles = plotTileConfigurations.slice(0)
				var assets = workspaceRunAssets()
				for (var ti = 0; ti < migratedTiles.length; ti++) {
					if (!migratedTiles[ti]) continue
					var migrated = {}, oldConfig = migratedTiles[ti]
					for (var oldKey in oldConfig) migrated[oldKey] = oldConfig[oldKey]
					for (var ri = 0; ri < 2; ri++) {
						var key = ri === 0 ? "run" : "compareRun"
						if (migrated[key] === undefined || Number(migrated[key]) < 0) continue
						var oldRunIndex = Number(migrated[key]), mapped = -1
						for (var ai = 0; ai < assets.length; ai++)
							if (assets[ai].runIndex === oldRunIndex && assets[ai].kind === "main") { mapped = ai; break }
						migrated[key] = mapped >= 0 ? mapped : (key === "compareRun" ? -1 : 0)
					}
					migratedTiles[ti] = migrated
				}
				plotTileConfigurations = migratedTiles
			}
		}
		if (state.syncX !== undefined) plotWorkspaceSyncX = !!state.syncX
		if (state.maximizedTile !== undefined && isFinite(Number(state.maximizedTile)))
			plotWorkspaceMaximizedTile = Math.max(-1, Math.min(plotWorkspaceRows * plotWorkspaceColumns - 1, Number(state.maximizedTile)))
		if (state.leftPanelExpanded !== undefined) leftPanelExpanded = !!state.leftPanelExpanded
		if (state.rightPanelExpanded !== undefined) rightPanelExpanded = !!state.rightPanelExpanded
		if (state.resultsExpanded !== undefined) resultsExpanded = !!state.resultsExpanded
		if (state.parameterTableTabIndex !== undefined && isFinite(Number(state.parameterTableTabIndex)))
			parameterTableTabIndex = Math.max(0, Math.min(7, Number(state.parameterTableTabIndex)))
		Qt.callLater(function() {
			if (state.canvasScale !== undefined && isFinite(Number(state.canvasScale))) networkCanvas.scaleFactor = Math.max(0.02, Math.min(2.0, Number(state.canvasScale)))
			if (state.canvasX !== undefined && isFinite(Number(state.canvasX))) canvasViewport.contentX = Math.max(0, Number(state.canvasX))
			if (state.canvasY !== undefined && isFinite(Number(state.canvasY))) canvasViewport.contentY = Math.max(0, Number(state.canvasY))
			rootWindow.applyingWorkspaceState = false
			rootWindow.workspaceStateReady = true
			if (rootWindow.plotWorkspaceVisible)
				rootWindow.requestVisibleWorkspaceRunSnapshots()
		})
	}
	function workspaceRunLabels() {
		var labels = [], assets = workspaceRunAssets()
		for (var i = 0; i < assets.length; i++) labels.push(assets[i].label)
		return labels
	}
	function workspaceRunAssetsFor(runs) {
		var assets = []
		for (var i = 0; i < runs.length; i++) {
			var run = runs[i], prefix = "Run " + run.sequence
			if (run.mode === "DP" || run.mode === "EMT")
				assets.push({runIndex:i, kind:"pf-init", mode:"PF", label:prefix + " - PF Init"})
			assets.push({runIndex:i, kind:"main", mode:run.mode,
				label:prefix + " - " + run.mode})
		}
		return assets
	}
	function workspaceRunAssets() { return workspaceRunAssetsFor(plotRuns) }
	function workspaceRunResult(index) {
		var assets = workspaceRunAssets()
		if (index >= 0 && index < assets.length) {
			var asset = assets[index], run = plotRuns[asset.runIndex]
			if (run.loaded) return run.result || {}
			return {}
		}
		return guiController.results || {}
	}
	function requestWorkspaceRunSnapshot(index) {
		var assets = workspaceRunAssets()
		if (!plotWorkspaceVisible || index < 0 || index >= assets.length) return
		var asset = assets[index], run = plotRuns[asset.runIndex]
		if (!run || run.loaded || !run.available || !run.resultReference ||
			loadingPlotRunIds[run.runId]) return
		var loading = {}
		for (var runId in loadingPlotRunIds) loading[runId] = loadingPlotRunIds[runId]
		loading[run.runId] = true
		loadingPlotRunIds = loading
		guiController.loadPlotRunSnapshotAsync(run.runId, run.resultReference)
	}
	function requestVisibleWorkspaceRunSnapshots() {
		var count = plotWorkspaceRows * plotWorkspaceColumns
		for (var tileIndex = 0; tileIndex < count; tileIndex++) {
			var config = tileConfiguration(tileIndex)
			requestWorkspaceRunSnapshot(config.run)
			if (config.compareRun >= 0)
				requestWorkspaceRunSnapshot(config.compareRun)
		}
	}
	function acceptPlotRunSnapshot(runId, result, error) {
		var updated = plotRuns.slice(0), found = false
		var loading = {}
		for (var id in loadingPlotRunIds) loading[id] = loadingPlotRunIds[id]
		delete loading[runId]
		loadingPlotRunIds = loading
		for (var i = 0; i < updated.length; i++) {
			if (updated[i].runId !== runId) continue
			var restored = updated[i]
			var valid = result && result.runId === runId
			updated[i] = {runId: restored.runId, sequence: restored.sequence,
				mode: restored.mode, templateId: restored.templateId,
				resultReference: restored.resultReference, available: valid,
				loaded: true, result: valid ? result : ({})}
			found = true
			break
		}
		if (!found) return
		plotRuns = updated
		if (error) guiController.appendLog(error)
		if (!updated[i].available)
			guiController.appendLog("Archived plot data for run " + runId + " did not match its saved run ID.")
	}
	function workspaceRunMode(index) {
		var assets = workspaceRunAssets()
		return index >= 0 && index < assets.length ? assets[index].mode : guiController.mode
	}
	function workspaceSignals(index) {
		var result = workspaceRunResult(index), mode = workspaceRunMode(index), list = []
		var assets = workspaceRunAssets()
		if (index >= 0 && index < assets.length && assets[index].kind === "pf-init")
			result = result.powerFlowInitialization || {}
		if (mode === "PF") {
			var labels = result.labels || []
			function add(name, unit, key, bars) {
				var values = result[key] || []
				if (!values.length) return
				list.push({name: name, unit: unit, values: values, times: [], labels: labels,
					barProfile: !!bars, busProfile: true})
			}
			add("Voltage magnitude", "pu", "voltagePu", true)
			add("Active power", "MW", "activePowerMw", true)
			add("Reactive power", "Mvar", "reactivePowerMvar", true)
			add("Load consumption", "MW", "loadConsumptionMw", true)
			return list
		}
		var series = result.plotSeries || []
		for (var s = 0; s < series.length; s++) {
			var item = series[s]
			list.push({name: item.name || ("Signal " + (s + 1)), unit: item.unit || "",
				values: item.values || [], times: item.times || [], labels: [],
				barProfile: false, busProfile: false})
		}
		return list
	}
	function tileConfiguration(index) {
		if (index < plotTileConfigurations.length && plotTileConfigurations[index])
			return plotTileConfigurations[index]
		return {run: 0, signal: index, overlay: -1, compareRun: -1, title: ""}
	}
	function setTileConfiguration(index, key, value) {
		var updated = plotTileConfigurations.slice(0)
		while (updated.length <= index) updated.push(null)
		var config = tileConfiguration(index), copy = {}
		for (var existingKey in config) copy[existingKey] = config[existingKey]
		copy[key] = value
		updated[index] = copy
		plotTileConfigurations = updated
		if (key === "run" || key === "compareRun")
			requestWorkspaceRunSnapshot(Number(value))
		persistProjectWorkspaceState()
	}
	function tileSignal(index) {
		var config = tileConfiguration(index), signals = workspaceSignals(config.run)
		return config.signal >= 0 && config.signal < signals.length ? signals[config.signal]
			: {name: "Simulation output", unit: "", values: [], times: [], labels: [], barProfile: false, busProfile: false}
	}
	function tileOverlayOptions(index) {
		var config = tileConfiguration(index), signals = workspaceSignals(config.run)
		var primary = tileSignal(index), options = []
		if (primary.barProfile) return options
		for (var i = 0; i < signals.length; i++)
			if (i !== config.signal && signals[i].unit === primary.unit && !signals[i].barProfile)
				options.push({index: i, name: signals[i].name})
		return options
	}
	function tileOverlaySignalIndices(index) {
		var config = tileConfiguration(index)
		if (config.overlaySignals instanceof Array) return config.overlaySignals.slice(0)
		return config.overlay >= 0 ? [config.overlay] : []
	}
	function addTileOverlay(index, signalIndex) {
		var options = tileOverlayOptions(index), isAvailable = false
		for (var i = 0; i < options.length; i++)
			if (options[i].index === signalIndex) isAvailable = true
		if (!isAvailable) return false
		var selected = tileOverlaySignalIndices(index)
		if (selected.indexOf(signalIndex) >= 0) return false
		selected.push(signalIndex)
		setTileConfiguration(index, "overlaySignals", selected)
		setTileConfiguration(index, "overlay", -1)
		return true
	}
	function removeTileOverlay(index, signalIndex) {
		var selected = tileOverlaySignalIndices(index), position = selected.indexOf(signalIndex)
		if (position < 0) return
		selected.splice(position, 1)
		setTileConfiguration(index, "overlaySignals", selected)
	}
	function setTileOverlayColor(index, signalIndex, color) {
		var colors = tileConfiguration(index).overlayColors || {}, updatedColors = {}
		for (var key in colors) updatedColors[key] = colors[key]
		updatedColors[String(signalIndex)] = color
		setTileConfiguration(index, "overlayColors", updatedColors)
	}
	function tileOverlayColorName(index, signalIndex) {
		var config = tileConfiguration(index), colors = config.overlayColors || {}
		if (colors[String(signalIndex)]) return colors[String(signalIndex)]
		var selected = tileOverlaySignalIndices(index), position = selected.indexOf(signalIndex)
		if (position <= 0) return config.overlayColor || "Orange"
		return ["Orange", "Purple", "Blue", "Green", "Accent"][position % 5]
	}
	function signalTimeBounds(signal) {
		var times = signal ? signal.times || [] : []
		if (times.length < 2) return {valid: false, start: 0, end: 0}
		var first = Number(times[0]), last = Number(times[times.length - 1])
		if (!isFinite(first) || !isFinite(last) || last <= first)
			return {valid: false, start: 0, end: 0}
		return {valid: true, start: first, end: last}
	}
	function normalizedTimeRange(signal, startTime, endTime) {
		var bounds = signalTimeBounds(signal), start = Number(startTime), end = Number(endTime)
		if (!bounds.valid || !isFinite(start) || !isFinite(end) || start >= end ||
			start < bounds.start || end > bounds.end) return {valid: false, start: 0, end: 1}
		var span = bounds.end - bounds.start
		return {valid: true, start: (start - bounds.start) / span, end: (end - bounds.start) / span}
	}
	function plotTimeAtView(chart, signal, isEnd) {
		var bounds = signalTimeBounds(signal)
		if (!bounds.valid) return ""
		var fraction = isEnd ? chart.xViewEnd : chart.xViewStart
		var value = bounds.start + fraction * (bounds.end - bounds.start)
		return Number(value.toPrecision(6)).toString()
	}
	function applyTileTimeRange(index, chart, startTime, endTime) {
		var range = normalizedTimeRange(tileSignal(index), startTime, endTime)
		if (!range.valid) return false
		chart.xViewStart = range.start
		chart.xViewEnd = range.end
		setTileConfiguration(index, "timeRangeStart", Number(startTime))
		setTileConfiguration(index, "timeRangeEnd", Number(endTime))
		return true
	}
	function restoreTileTimeRange(index, chart) {
		var config = tileConfiguration(index)
		if (config.timeRangeStart === undefined || config.timeRangeEnd === undefined) return
		var range = normalizedTimeRange(tileSignal(index), config.timeRangeStart, config.timeRangeEnd)
		if (range.valid) { chart.xViewStart = range.start; chart.xViewEnd = range.end }
		else chart.resetView()
	}
	function clearTileTimeRange(index, chart) {
		setTileConfiguration(index, "timeRangeStart", null)
		setTileConfiguration(index, "timeRangeEnd", null)
		chart.resetView()
	}
	function tileEmptyMessage(index) {
		var assets = workspaceRunAssets()
		if (!assets.length) return "Run a simulation to populate the workspace"
		var runIndex = tileConfiguration(index).run
		var asset = runIndex >= 0 && runIndex < assets.length ? assets[runIndex] : null
		var run = asset ? plotRuns[asset.runIndex] : null
		if (run && !run.available)
			return "Archived results are unavailable. Run the simulation again."
		if (run && !run.loaded)
			return "Loading saved run…"
		return "No data for this signal"
	}
	function plotColorValue(name) {
		if (name === "Blue") return colorBlue
		if (name === "Orange") return "#d98b32"
		if (name === "Purple") return "#a65ad1"
		if (name === "Green") return "#28a86b"
		return colorAccent
	}
	function tileOverlays(index) {
		var config = tileConfiguration(index), primary = tileSignal(index), overlays = []
		var signals = workspaceSignals(config.run)
		var overlaySignals = tileOverlaySignalIndices(index)
		for (var selectedIndex = 0; selectedIndex < overlaySignals.length; selectedIndex++) {
			var signalIndex = Number(overlaySignals[selectedIndex])
			if (signalIndex < 0 || signalIndex >= signals.length || primary.barProfile ||
				signalIndex === config.signal || signals[signalIndex].unit !== primary.unit ||
				 signals[signalIndex].barProfile) continue
			var overlaySignal = signals[signalIndex]
			var colorName = tileOverlayColorName(index, signalIndex)
			overlays.push({name: overlaySignal.name, unit: overlaySignal.unit,
				values: overlaySignal.values, times: overlaySignal.times,
				labels: overlaySignal.labels || [], runIndex: config.run,
				color: plotColorValue(colorName)})
		}
		if (config.compareRun >= 0 && config.compareRun < workspaceRunAssets().length &&
			!primary.barProfile && config.compareRun !== config.run) {
			var compareSignals = workspaceSignals(config.compareRun), match = -1
			for (var i = 0; i < compareSignals.length; i++)
				if (compareSignals[i].name === primary.name && compareSignals[i].unit === primary.unit) { match = i; break }
			if (match >= 0) overlays.push({name: workspaceRunLabels()[config.compareRun],
				unit: compareSignals[match].unit, values: compareSignals[match].values,
				times: compareSignals[match].times, labels: compareSignals[match].labels || [],
				runIndex: config.compareRun,
				color: plotColorValue(config.compareColor || "Green")})
		}
		return overlays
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
	function plotWorkspaceCsvColumns() {
		var columns = [], count = plotWorkspaceRows * plotWorkspaceColumns
		var runLabels = workspaceRunLabels()
		for (var i = 0; i < count; i++) {
			var config = tileConfiguration(i), signal = tileSignal(i)
			if (!signal.values || !signal.values.length) continue
			var runName = config.run >= 0 && config.run < runLabels.length ? runLabels[config.run] : "Current run"
			var title = config.title || signal.name
			columns.push({run: runName, plot: title + " · " + signal.name, unit: signal.unit,
				values: signal.values, times: signal.times || [], labels: signal.labels || []})
			var overlays = tileOverlays(i)
			for (var oi = 0; oi < overlays.length; oi++) {
				var overlay = overlays[oi]
				var overlayRun = overlay.runIndex >= 0 && overlay.runIndex < runLabels.length ? runLabels[overlay.runIndex] : runName
				columns.push({run: overlayRun, plot: title + " · " + overlay.name, unit: overlay.unit,
					values: overlay.values, times: overlay.times || [], labels: overlay.labels || []})
			}
		}
		return columns
	}
	function exportPlotWorkspace(fileUrl) {
		var path = String(fileUrl)
		if (path.toLowerCase().endsWith(".csv"))
			return guiController.exportPlotWorkspaceCsvAsync(path, plotWorkspaceCsvColumns())
		var imagePath = guiController.temporaryPlotWorkspaceImagePath()
		plotWorkspaceWindow.grabWorkspaceImage(function(result) {
			if (!result.saveToFile(imagePath)) {
				guiController.removeTemporaryPlotWorkspaceImage(imagePath)
				guiController.appendLog("Could not render the Plot Workspace export image.")
				return
			}
			if (!guiController.exportPlotWorkspaceImageAsync(imagePath, path))
				guiController.removeTemporaryPlotWorkspaceImage(imagePath)
		})
		return true
	}
	function saveCurrentPlotWorkspaceLayout() {
		var name = plotWorkspaceLayoutName.trim()
		if (!name) return
		var tiles = []
		for (var i = 0; i < plotWorkspaceRows * plotWorkspaceColumns; i++) {
			var config = tileConfiguration(i), copy = {}
			for (var key in config) copy[key] = config[key]
			tiles.push(copy)
		}
		guiController.savePlotWorkspaceLayout(name, {
			rows: plotWorkspaceRows, columns: plotWorkspaceColumns,
			tiles: tiles
		})
		plotWorkspaceSavedLayouts = guiController.plotWorkspaceLayoutNames()
		selectedPlotWorkspaceLayout = name
	}
	function loadSelectedPlotWorkspaceLayout() {
		if (!selectedPlotWorkspaceLayout) return
		var saved = guiController.plotWorkspaceLayout(selectedPlotWorkspaceLayout)
		if (!saved || !saved.rows || !saved.columns) return
		plotWorkspaceRows = Math.max(1, Math.min(6, Number(saved.rows)))
		plotWorkspaceColumns = Math.max(1, Math.min(6, Number(saved.columns)))
		plotTileConfigurations = saved.tiles || []
		plotWorkspaceMaximizedTile = -1
		persistProjectWorkspaceState()
	}
	function removeSelectedPlotWorkspaceLayout() {
		if (!selectedPlotWorkspaceLayout) return
		guiController.removePlotWorkspaceLayout(selectedPlotWorkspaceLayout)
		plotWorkspaceSavedLayouts = guiController.plotWorkspaceLayoutNames()
		selectedPlotWorkspaceLayout = plotWorkspaceSavedLayouts.length ? plotWorkspaceSavedLayouts[0] : ""
	}
	function registerWorkspaceChart(index, chart) {
		var updated = plotWorkspaceCharts.slice(0)
		while (updated.length <= index) updated.push(null)
		updated[index] = chart
		plotWorkspaceCharts = updated
	}
	function syncWorkspaceXRange(source, start, end) {
		if (!plotWorkspaceSyncX || plotWorkspaceSyncingX) return
		plotWorkspaceSyncingX = true
		for (var i = 0; i < plotWorkspaceCharts.length; i++) {
			var chart = plotWorkspaceCharts[i]
			if (!chart || chart === source) continue
			chart.xViewStart = start
			chart.xViewEnd = end
		}
		plotWorkspaceSyncingX = false
	}
	function eventTargets(type) {
		var list = [], seen = {}, config = rootWindow.networkConfiguration, buses = {}
		var busList = config.buses || []
		for (var bi = 0; bi < busList.length; bi++) buses[busList[bi].id] = true
		function add(component, kind, category) {
			var id = component.id || ""
			var connections = component.connections || []
			var isSwitch = kind === "switch" || kind === "series-switch"
			var isLoad = kind === "load" || kind === "pq-load" || kind === "rx-load"
			var isSetpointInverter = ["vsi-average-dq", "ssn-gfm"].includes(kind) && guiController.mode === "EMT"
			var generatorEventWorkflow = ["emt3-canvas", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId)
			var isSetpointGenerator = generatorEventWorkflow && guiController.supportsMechanicalPowerEvent(kind)
			var bus = component.bus || component.busId || (connections[0] || "")
			var allowed = type === "switch" ? isSwitch : (type === "load-step" ? isLoad : (isLoad || isSetpointInverter || isSetpointGenerator))
			var toBus = component.to || component.toBus || (connections[1] || "")
			if (!id || seen[id] || !allowed || (busList.length && ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator) && !bus)) || (busList.length && bus && !buses[bus]) || (type === "switch" && busList.length && (!toBus || !buses[toBus]))) return
			seen[id] = true
			list.push({id:id, kind:isSwitch ? "switch" : (isSetpointGenerator ? "generator" : (isSetpointInverter ? "inverter" : "load")), parameter:"activePowerW", name:(component.name || component.title || id) + (bus ? " · " + bus : "")})
		}
		var base = config.baseComponents || []
		for (var b = 0; b < base.length; b++) add(base[b], base[b].kind)
		var loads = config.loads || []
		if (guiController.templateId === "ieee9-pf") loads = loads.concat(config.extraLoads || [])
		for (var l = 0; l < loads.length; l++) add(loads[l], "load")
		var switches = config.switches || []
		for (var s = 0; s < switches.length; s++) add(switches[s], "switch")
		if (type === "setpoint" && ["DP", "EMT"].includes(guiController.mode) && ["emt3-canvas", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId)) {
			var generators = config.generators || []
			for (var g = 0; g < generators.length; g++) {
				var kind = generators[g].modelKind || "synchronous-generator-ideal"
				if (kind === "ssn-gfm") {
					if (guiController.mode === "EMT") add(generators[g], kind)
				} else if (guiController.supportsMechanicalPowerEvent(kind)) {
					add(generators[g], kind)
				}
			}
		}
		var components = config.emt3Components || []
		for (var i = 0; i < components.length; i++) add(components[i], components[i].kind)
		return list
	}
	function eventParameters(type, targetId) {
		var targets = eventTargets(type)
		for (var i = 0; i < targets.length; i++) {
			if (targets[i].id !== targetId) continue
			if (targets[i].kind === "generator") return [{key:"activePowerW", label:"Final mechanical power after event"}]
			if (targets[i].kind === "inverter") return [{key:"activePowerW", label:"Final active power after event"},{key:"reactivePowerVar", label:"Final reactive power after event"}]
		}
		return [{key:"activePowerW",label:"Final active power after step"},{key:"reactivePowerVar",label:"Final reactive power after step"}]
	}
	function eventValueLabel(type, targetId, parameter) {
		var options = eventParameters(type, targetId)
		for (var i = 0; i < options.length; i++)
			if (options[i].key === parameter) return options[i].label
		if (parameter === "voltageV") return "Final voltage setpoint after event"
		return parameter === "reactivePowerVar" ? "Final reactive power after event" : "Final active power after event"
	}
	function eventUnits(parameter) {
		if (parameter === "reactivePowerVar") return [{key:"var",label:"var"},{key:"kvar",label:"kvar"},{key:"Mvar",label:"Mvar"}]
		if (parameter === "voltageV") return [{key:"V",label:"V"}]
		return [{key:"W",label:"W"},{key:"kW",label:"kW"},{key:"MW",label:"MW"}]
	}
	function eventUnitFactor(unit) {
		return ({W:1,kW:1e3,MW:1e6,var:1,kvar:1e3,Mvar:1e6,V:1})[String(unit)] || 1
	}
	function eventDisplayUnit(parameter, value, storedUnit) {
		var units = eventUnits(parameter)
		for (var i = 0; i < units.length; i++)
			if (units[i].key === storedUnit) return storedUnit
		var magnitude = Math.abs(Number(value))
		var base = parameter === "reactivePowerVar" ? ["var","kvar","Mvar"] : ["W","kW","MW"]
		return magnitude >= 1e6 ? base[2] : (magnitude >= 1e3 ? base[1] : base[0])
	}
	function eventValueDisplay(type, targetId, parameter, value, storedUnit) {
		var unit = eventDisplayUnit(parameter, value, storedUnit)
		var factor = eventUnitFactor(unit)
		var shown = Number(value) / factor
		return {unit:unit, factor:factor, value:Number(shown.toPrecision(6)).toString(),
			label:eventValueLabel(type, targetId, parameter) + " · " + unit}
	}
	function chooseDefaultGenericPlots() {
		var signals = genericSeriesList(), voltage = -1, current = -1
		for (var i = 0; i < signals.length; i++) {
			if (voltage < 0 && signals[i].unit === "V") voltage = i
			if (current < 0 && signals[i].unit === "A") current = i
		}
		rootWindow.genericPrimaryIndex = voltage >= 0 ? voltage : 0
		rootWindow.genericSecondaryIndex = current >= 0 ? current : Math.min(1, Math.max(0, signals.length - 1))
	}

	ColumnLayout {
		anchors.fill: parent
		spacing: 0

		ApplicationHeader {
			objectName: "applicationHeader"
			hostWindow: rootWindow
			controller: guiController
			dialogs: ({
				saveAs: saveCaseDialog, openProject: openCaseDialog,
				exportCpp: exportCppOptionsDialog, importCim: importCimDialog,
				importCpp: importDpsimCppDialog, exportCim: exportCimDialog,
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
		}
		SplitView {
			id: verticalSplit
			visible: true
			Layout.fillWidth: true
			Layout.fillHeight: true
			orientation: Qt.Vertical
			handle: Rectangle { implicitHeight: 6; color: rootWindow.colorWindow }
			SplitView {
				id: horizontalSplit
				SplitView.fillWidth: true
				SplitView.fillHeight: true
				orientation: Qt.Horizontal
				handle: Rectangle { implicitWidth: 6; color: rootWindow.colorWindow }

				// Component library
				Rectangle {
					visible: rootWindow.leftPanelExpanded && !rootWindow.isCppReadonly()
					SplitView.preferredWidth: rootWindow.compact ? 150 : 218; SplitView.minimumWidth: rootWindow.compact ? 130 : 170; SplitView.maximumWidth: rootWindow.compact ? 180 : 330
					color: rootWindow.colorPanel
					ColumnLayout {
						anchors.fill: parent; anchors.margins: 14; spacing: 10
						RowLayout {
							Label { text: "COMPONENTS"; color: rootWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
							ToolButton {
								text: "‹"; font.pixelSize: 20; padding: 2
								Accessible.name: "Hide component library"
								ToolTip.text: "Hide component library"; ToolTip.visible: hovered
								onClicked: rootWindow.leftPanelExpanded = false
							}
							Item { Layout.fillWidth: true }
							Label { text: rootWindow.diagramBuses().length + " buses"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: !rootWindow.isGenericCxxExample(); text: "DRAG BLOCKS TO CANVAS"; color: rootWindow.colorMuted; font.pixelSize: 9; font.weight: Font.DemiBold; topPadding: 5 }
						Label { visible: !rootWindow.compact && !rootWindow.isGenericCxxExample(); text: "Drop a component, then wire its ports to bus blocks."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Label { visible: rootWindow.awaitingPaletteComponent; text: "Choose a component to place it at the selected canvas position."; color: rootWindow.colorWarning; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Label { visible: rootWindow.isGenericCxxExample(); text: "Run the example to render its network as native, movable blocks."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Switch {
							objectName: "advancedModelVariantsSwitch"
							visible: !rootWindow.isGenericCxxExample()
							Layout.fillWidth: true
							text: "SSN model variants"
							font.pixelSize: 10
							checked: rootWindow.showAdvancedModelVariants
							onToggled: rootWindow.setAdvancedPaletteVisible(checked)
						}
						ListView {
							objectName: "componentPaletteRepeater"
							visible: !rootWindow.isGenericCxxExample()
							Layout.fillWidth: true; Layout.fillHeight: true
							clip: true; spacing: 0
							ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
							model: [{kind:"bus", title:"Bus", physicalType:"Bus", mark:"B", group:"Network", primaryPalette:true}].concat(rootWindow.paletteComponents())
							section.property: "group"
							section.criteria: ViewSection.FullString
							section.delegate: Rectangle {
								objectName: "componentPaletteFolder-" + section.toString()
								width: ListView.view.width; height: 28; color: "transparent"
								RowLayout { anchors.fill: parent; anchors.leftMargin: 3; anchors.rightMargin: 3
									Label { text: rootWindow.paletteGroupCollapsed(section) ? "▸" : "▾"; color: rootWindow.colorAccent; font.pixelSize: 11 }
									Label { text: section.toUpperCase(); color: rootWindow.colorMuted; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.6; Layout.fillWidth: true }
									Label { text: "folder"; color: rootWindow.colorMuted; font.pixelSize: 8 }
								}
								MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: rootWindow.togglePaletteGroup(section) }
							}
							delegate: Rectangle {
								id: paletteBlock
								objectName: "componentPaletteBlock-" + componentKind
								property string componentKind: modelData.kind
								width: ListView.view.width; height: rootWindow.paletteGroupCollapsed(modelData.group || "Network") ? 0 : 52; radius: 7
										color: rootWindow.paletteDragKind === componentKind ? rootWindow.colorAccentSoft : rootWindow.colorRaised
								visible: height > 0
								border.color: rootWindow.colorLine
								RowLayout { anchors.fill: parent; anchors.margins: 8; spacing: 10
									Rectangle { width: 28; height: 28; radius: 5; color: rootWindow.colorAccentSoft
										Label { anchors.centerIn: parent; text: modelData.mark || (modelData.group === "Sources" ? "S" : (modelData.group === "Loads" ? "P/Q" : (modelData.group === "Lines" ? "L" : "E"))); color: rootWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold }
									}
									Label { text: rootWindow.showAdvancedModelVariants ? modelData.title : (modelData.physicalType || modelData.title); color: rootWindow.colorText; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight; ToolTip.text: (modelData.physicalType || modelData.title) + "\nPF: " + (modelData.pfModel || "unsupported") + "\nDP SSN: " + (modelData.dpSsnModel || "unsupported") + "\nEMT SSN: " + (modelData.emtSsnModel || "unsupported") }
									Label { text: "⠿"; color: rootWindow.colorMuted; font.pixelSize: 16 }
								}
								MouseArea {
									anchors.fill: parent
									objectName: "componentPaletteDragArea-" + componentKind
									preventStealing: true
									cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
									property bool trackingPaletteDrag: false
									property real startX: 0
									property real startY: 0
									onPressed: function(mouse) {
										trackingPaletteDrag = true
										var position = paletteBlock.mapToItem(dragLayer, mouse.x, mouse.y)
										startX = position.x
										startY = position.y
										rootWindow.paletteDragKind = ""
										rootWindow.paletteDragX = position.x
										rootWindow.paletteDragY = position.y
									}
									onPositionChanged: function(mouse) {
										if (!trackingPaletteDrag) return
										var position = paletteBlock.mapToItem(dragLayer, mouse.x, mouse.y)
										rootWindow.paletteDragX = position.x
										rootWindow.paletteDragY = position.y
										if (rootWindow.paletteDragKind === "" && Math.hypot(position.x - startX, position.y - startY) >= 8)
											rootWindow.paletteDragKind = componentKind
									}
									onReleased: function(mouse) {
										var position = paletteBlock.mapToItem(dragLayer, mouse.x, mouse.y)
										rootWindow.paletteDragX = position.x
										rootWindow.paletteDragY = position.y
										if (rootWindow.paletteDragKind === componentKind)
											rootWindow.finishPaletteDrop(componentKind)
										if (rootWindow.awaitingPaletteComponent) {
											if (rootWindow.paletteDragKind === "")
												rootWindow.finishPalettePlacementAtContext(componentKind)
											else rootWindow.awaitingPaletteComponent = false
										}
										rootWindow.paletteDragKind = ""
										trackingPaletteDrag = false
									}
								}
							}
						}
					}
				}

				// Interactive single-line diagram
				NetworkCanvasView {
				id: canvasView
				hostWindow: rootWindow
				controller: guiController
				actions: ({autoLayout: autoLayoutAction})
				shortcutHints: ({zoomIn: zoomCanvasInShortcutHint, zoomOut: zoomCanvasOutShortcutHint})
			}

				// Properties editor
				Rectangle {
					visible: rootWindow.rightPanelExpanded && !rootWindow.isCppReadonly()
					SplitView.preferredWidth: rootWindow.compact ? 200 : 246; SplitView.minimumWidth: rootWindow.compact ? 180 : 190; SplitView.maximumWidth: 360
					color: rootWindow.colorPanel
					ScrollView {
						id: propertiesScrollView
						anchors.fill: parent
						clip: true
						contentWidth: availableWidth
						ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
						ColumnLayout {
							width: propertiesScrollView.availableWidth; spacing: 12
							RowLayout {
								Layout.fillWidth: true
								Label { text: "PROPERTIES"; color: rootWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1; Layout.fillWidth: true }
								ToolButton {
									text: "›"; font.pixelSize: 20; padding: 2
									Accessible.name: "Hide properties panel"
									ToolTip.text: "Hide properties panel"; ToolTip.visible: hovered
									onClicked: rootWindow.rightPanelExpanded = false
								}
							}
						Rectangle {
							Layout.fillWidth: true; implicitHeight: 58; radius: 8; color: rootWindow.colorRaised
							RowLayout { anchors.fill: parent; anchors.margins: 10
								Rectangle { width: 32; height: 32; radius: 7; color: rootWindow.colorAccentSoft
									Label { anchors.centerIn: parent; text: "C++"; color: rootWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold }
								}
								ColumnLayout { spacing: 2
										Label { text: rootWindow.currentTemplate() ? rootWindow.currentTemplate().name : "DPsim case"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold }
										Label { text: rootWindow.isGenericCxxExample() ? "Runs as authored" : guiController.mode + " simulation template"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								}
							}
						}
						Label { visible: !rootWindow.isGenericCxxExample(); text: rootWindow.selectedComponentId ? "Selected component" : "Selected bus: " + rootWindow.selectedName; color: rootWindow.colorMuted; font.pixelSize: 10 }
						Label { visible: rootWindow.selectedComponentId !== "" && (rootWindow.isGenericCxxExample() || ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId)); text: rootWindow.isGenericCxxExample() ? "Parameters from C++ model" : "Component parameters and setpoints"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 3 }
						Repeater {
							model: rootWindow.selectedComponentId !== "" && (rootWindow.isGenericCxxExample() || ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId)) ? rootWindow.selectedParameterRows() : []
							delegate: ColumnLayout {
								Layout.fillWidth: true
								spacing: 3
								Label { Layout.fillWidth: true; text: modelData.label; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
								CheckBox {
									visible: modelData.booleanValue
								text: modelData.value === "true" ? "Closed" : "Open"
								checked: modelData.value === "true"
								onToggled: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, checked ? 1 : 0)
								}
								TextField {
									visible: modelData.editable && !modelData.booleanValue; Layout.fillWidth: true; implicitHeight: 32
									text: modelData.displayValue
									validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 8 }
									onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, Number(text) / modelData.displayFactor)
									onAccepted: focus = false
								}
								Label { visible: !modelData.editable && !modelData.booleanValue; Layout.fillWidth: true; text: modelData.displayValue; color: rootWindow.colorText; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
							}
						}
						Label { visible: rootWindow.isGenericCxxExample(); text: rootWindow.selectedComponentId ? "Selected native block" : "C++ source example"; color: rootWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: rootWindow.isGenericCxxExample(); text: rootWindow.currentTemplate() ? rootWindow.currentTemplate().source : ""; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
						Label { visible: rootWindow.isGenericCxxExample(); text: "Parameter values are read from the C++ model. Auto layout and moving blocks change the diagram; Run example keeps the source model as authored."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Label { visible: rootWindow.isEmtCanvas(); text: "Blank 3-phase EMT case"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold }
						Label { visible: rootWindow.isEmtCanvas(); text: "Frequency · Hz"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
			objectName: "canvasFrequencyInput"
			visible: rootWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.networkConfiguration.frequencyHz || 50)
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: rootWindow.applyConfigurationValue("frequencyHz", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas(); text: "Nominal bus voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.networkConfiguration.nominalVoltageV || 400)
							validator: DoubleValidator { bottom: 0.000001; top: 1000000; decimals: 6 }
							onEditingFinished: rootWindow.applyConfigurationValue("nominalVoltageV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.selectedComponentTitle() !== ""; text: "Component parameters"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 4 }
						Label { visible: rootWindow.selectedComponentTitle() !== ""; text: "Component name"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							objectName: "componentDisplayNameInput"
							visible: rootWindow.selectedComponentTitle() !== ""; Layout.fillWidth: true; implicitHeight: 32
							text: rootWindow.selectedComponentTitle()
							placeholderText: "Component name"
							onEditingFinished: rootWindow.applyComponentName(rootWindow.selectedComponentId, text)
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(rootWindow.selectedComponentKind); text: "Line voltage · V RMS"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("voltageV", rootWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "voltageV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "voltage-source-norton"; text: "Norton source resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "voltage-source-norton"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", 0.1))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratedApparentPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedApparentPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Active power setpoint · W"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("activePowerW", 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Voltage setpoint · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("voltageV", rootWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "voltageV", Number(text))
							onAccepted: focus = false
						}
						Repeater {
							model: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-gfm" ? [
								{ key: "virtualInertia", label: "Virtual inertia · s", value: 0.2 },
								{ key: "dampingCoefficient", label: "Damping coefficient", value: 25.0 },
								{ key: "voltageDroopGain", label: "PCC voltage droop gain", value: 1.0 / 15.0 },
								{ key: "reactiveIntegralGain", label: "Reactive power integral gain", value: 0.3 },
								{ key: "reactivePowerDroopGain", label: "Reactive power droop · pu/pu", value: 1.0 / 15.0 },
								{ key: "reactiveDroopCutoffHz", label: "Reactive droop cutoff · Hz", value: 10.0 }
							] : []
							delegate: ColumnLayout {
								required property var modelData
								Layout.fillWidth: true
								spacing: 4
								Label { text: modelData.label; color: rootWindow.colorMuted; font.pixelSize: 10 }
								TextField {
									objectName: "gfmParameter_" + modelData.key
									Layout.fillWidth: true; implicitHeight: 32
									text: String(rootWindow.selectedComponentValue(modelData.key, modelData.value))
									validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
									onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, Number(text))
									onAccepted: focus = false
								}
							}
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Pole count"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("poleNumber", 2))
							validator: IntValidator { bottom: 1; top: 100 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "poleNumber", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Nominal field current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalFieldCurrentA", 1300))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalFieldCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Stator resistance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorResistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Leakage inductance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("leakageInductancePu", 0.15))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "leakageInductancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "Inertia constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 10000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis inductance · pu" : "Synchronous d-axis reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis inductance · pu" : "Synchronous q-axis reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(rootWindow.selectedComponentKind); text: "Zero-sequence reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("x0Pu", 0.1))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "x0Pu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis transient inductance · pu" : "d-axis transient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis transient inductance · pu" : "q-axis transient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "d-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "q-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis subtransient inductance · pu" : "d-axis subtransient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis subtransient inductance · pu" : "q-axis subtransient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "d-axis subtransient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0SubtransientSeconds", 0.03))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "q-axis subtransient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0SubtransientSeconds", 0.05))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Inertia constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 1e4; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Armature resistance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "synchronous-generator-transient-stability"; text: "Transient reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "synchronous-generator-transient-stability"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("transientReactancePu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "transientReactancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient d-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient q-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous d-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous q-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "d-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "q-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Mechanical damping · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("dampingPu", 1.0))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "dampingPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Primary nominal voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalVoltagePrimaryV", rootWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltagePrimaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Secondary nominal voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalVoltageSecondaryV", rootWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltageSecondaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratedPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Turns ratio magnitude"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratioAbs", 1))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratioAbs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Phase shift · rad (EMT supports 0)"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("phaseShiftRad", 0))
							validator: DoubleValidator { bottom: -6.283185; top: 6.283185; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "phaseShiftRad", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Series resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", 0.01))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Leakage inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; text: "No-load current · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("noLoadCurrentPu", 0.01))
							validator: DoubleValidator { bottom: 0.000001; top: 10; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadCurrentPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; text: "No-load loss · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("noLoadLossPu", 0.001))
							validator: DoubleValidator { bottom: 0.000001; top: 1; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadLossPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", rootWindow.selectedComponentKind === "half-decoupling-line" ? 0.5 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 10 : 0.05)))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", rootWindow.selectedComponentKind === "half-decoupling-line" ? 0.01 : (rootWindow.selectedComponentKind === "ssn-pi-line" ? 0.0001 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 0.05 : 0.1))))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", rootWindow.selectedComponentKind === "half-decoupling-line" ? 1e-4 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 15e-6 : 1e-7)))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); text: "Active power · W"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("activePowerW", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind) ? 10000 : 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); text: "Reactive power · var"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("reactivePowerVar", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind) ? 5000 : 15000))
							validator: DoubleValidator { bottom: -1e12; top: 1e12; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "reactivePowerVar", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Pole pairs"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("polePairs", 2))
							validator: IntValidator { bottom: 1; top: 100 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "polePairs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorResistanceOhm", 2.0))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorResistanceOhm", 1.5))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mutual inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("mutualInductanceH", 0.15))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mutualInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inertia · kg m²"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorInertiaKgM2", 0.05))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInertiaKgM2", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mechanical damping · N m s/rad"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("mechanicalDampingNmS", 0.00318309886184))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mechanicalDampingNmS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterInductanceH", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 100e-6 : 2e-3))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterCapacitanceF", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.5e-3 : 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterCapacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterResistanceOhm", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.07e-3 : 0.2))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Coupling resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("couplingResistanceOhm", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 10e-6 : 0.2))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "couplingResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor"); text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", (rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor") ? 10 : 0.01))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "inductor"); text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "inductor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", rootWindow.selectedComponentKind === "inductor" ? 0.01 : 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Unsaturated inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.01))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation knee current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("kneeCurrentA", 100))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "kneeCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("saturationCurrentA", 200))
							validator: DoubleValidator { bottom: 0.000002; top: 1e9; decimals: 6 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturated inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("saturationInductanceH", 0.001))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-inductor"; text: "SSN inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.5))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-capacitor"; text: "SSN capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "capacitor"; text: "Capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; text: "Conductance · S"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("conductanceS", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "conductanceS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; text: "Susceptance · S"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("susceptanceS", 0))
							validator: DoubleValidator { bottom: -1e6; top: 1e6; decimals: 12 }
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "susceptanceS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); text: "Switch state"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						Switch {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch")
							text: checked ? "Closed" : "Open"
							checked: Boolean(rootWindow.selectedComponentValue("closed", true))
							onToggled: guiController.setComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "closed", checked ? 1 : 0)
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); text: "Open resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
					TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); Layout.fillWidth: true; implicitHeight: 32
						text: String(rootWindow.selectedComponentValue("openResistanceOhm", 1e6))
						validator: DoubleValidator { bottom: 0.000001; top: 1e12; decimals: 6 }
						onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "openResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); text: "Closed resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
					TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); Layout.fillWidth: true; implicitHeight: 32
						text: String(rootWindow.selectedComponentValue("closedResistanceOhm", 1e-3))
						validator: DoubleValidator { bottom: 0.000001; top: 1e12; decimals: 9 }
						onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "closedResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: rootWindow.selectedComponentId !== ""; text: rootWindow.selectedName; color: rootWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; text: "Active power · " + (guiController.templateId === "ieee9-pf" ? "MW" : "kW"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue(guiController.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", guiController.templateId === "ieee9-pf" ? 10 : rootWindow.networkConfiguration.loadActiveKw))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; text: "Reactive power · " + (guiController.templateId === "ieee9-pf" ? "Mvar" : "kvar"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue(guiController.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", guiController.templateId === "ieee9-pf" ? 5 : rootWindow.networkConfiguration.loadReactiveKvar))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("resistanceOhm", rootWindow.networkConfiguration.lineResistance || 0.05))
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("inductanceH", 0.1))
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; text: "Capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("capacitanceF", 0.1e-6))
								validator: DoubleValidator { bottom: 0; top: 1; decimals: 9 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("resistanceOhm", 0))
								validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("inductanceH", 0.0808))
								validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Case parameters · used by solver"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 4 }
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Slack source bus"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						ComboBox {
							visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""
							Layout.fillWidth: true
							model: rootWindow.networkConfiguration.buses || []
							textRole: "name"
							currentIndex: {
								var buses = rootWindow.networkConfiguration.buses || []
								for (var i = 0; i < buses.length; i++) if (buses[i].id === rootWindow.networkConfiguration.sourceBus) return i
								return 0
							}
							onActivated: function(index) { guiController.setConfigurationString("sourceBus", model[index].id) }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Source voltage"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(rootWindow.networkConfiguration.sourceVoltageKv === undefined ? 20 : rootWindow.networkConfiguration.sourceVoltageKv); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 1; top: 1000; decimals: 3 }
								onEditingFinished: rootWindow.applyConfigurationValue("sourceVoltageKv", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kV"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default load active power"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(rootWindow.networkConfiguration.loadActiveKw === undefined ? 100 : rootWindow.networkConfiguration.loadActiveKw); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onEditingFinished: rootWindow.applyConfigurationValue("loadActiveKw", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kW"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default load reactive power"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(rootWindow.networkConfiguration.loadReactiveKvar === undefined ? 50 : rootWindow.networkConfiguration.loadReactiveKvar); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onEditingFinished: rootWindow.applyConfigurationValue("loadReactiveKvar", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kvar"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default line resistance"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(rootWindow.networkConfiguration.lineResistance === undefined ? 0.05 : rootWindow.networkConfiguration.lineResistance); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: rootWindow.applyConfigurationValue("lineResistance", Number(text))
								onAccepted: focus = false
							}
							Label { text: "Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Item { Layout.preferredHeight: 12 }
						}
				}
			}
		}

			NetworkLibraryWindow {
				id: networkLibraryWindow
				hostWindow: rootWindow
				controller: guiController
				windowColor: rootWindow.colorWindow
				textColor: rootWindow.colorText
				mutedColor: rootWindow.colorMuted
				lineColor: rootWindow.colorLine
				panelColor: rootWindow.colorPanel
				accentColor: rootWindow.colorAccent
				onOpenEntryRequested: rootWindow.openNetworkLibraryEntry(entry)
				onOpenProjectRequested: openCaseDialog.open()
				onImportCimRequested: importCimDialog.open()
			}

			Component {
				id: parameterTableWindowComponent
				ParameterTableWindow {
					hostWindow: rootWindow
					controller: guiController
					onBulkEditRequested: parameterBulkDialog.open()
				}
			}
			ResultsDock {
                hostWindow: rootWindow
                controller: guiController
            }
		}

		Rectangle {
			Layout.fillWidth: true; Layout.preferredHeight: 28
			color: rootWindow.colorPanel; border.color: rootWindow.colorLine
			RowLayout { anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
				Label { text: "●  " + guiController.status; color: rootWindow.colorMuted; font.pixelSize: 9 }
				Item { Layout.fillWidth: true }
				Label { text: "DPsim Desktop · experimental"; color: rootWindow.colorMuted; font.pixelSize: 9 }
			}
		}
	}


	ScheduledEventsPopup {
		id: eventsPopup
		hostWindow: rootWindow
		controller: guiController
	}

	PlotWorkspaceWindow {
		id: plotWorkspaceView
		hostWindow: rootWindow
		controller: guiController
	}
	LoggingSettingsPopup {
		id: loggingPopup
		hostWindow: rootWindow
		controller: guiController
	}

	SimulationSettingsPopup {
		id: settingsPopup
		hostWindow: rootWindow
		controller: guiController
	}

	Dialog {
		id: parameterBulkDialog
		objectName: "parameterBulkEditDialog"
		title: "Bulk parameter edit"
		modal: true
		anchors.centerIn: Overlay.overlay
		width: Math.min(460, rootWindow.width - 32)
		standardButtons: Dialog.NoButton
		ColumnLayout {
			width: parent.width; spacing: 10
			Label { Layout.fillWidth: true; text: "Apply one validated change to " + rootWindow.selectedParameterTableRows().length + " selected components. Preview the resulting values before applying."; color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
			RowLayout {
				Label { text: "Parameter"; color: rootWindow.colorText }
				ComboBox { id: bulkParameterBox; Layout.fillWidth: true; model: rootWindow.selectedParameterBulkKeys(); currentIndex: 0 }
			}
			RowLayout {
				Label { text: "Change"; color: rootWindow.colorText }
				ComboBox { id: bulkOperationBox; model: ["Set value", "Increase by %", "Add value"]; currentIndex: 0 }
				TextField { id: bulkAmountField; objectName: "bulkParameterAmount"; Layout.preferredWidth: 135; placeholderText: "Value"; text: "10"; validator: DoubleValidator { bottom: -1e12; top: 1e12; decimals: 8 } }
			}
			Label {
				objectName: "bulkParameterPreview"
				Layout.fillWidth: true; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap
				text: {
					var key = bulkParameterBox.currentText, operation = bulkOperationBox.currentText, amount = Number(bulkAmountField.text), rows = rootWindow.selectedParameterTableRows(), preview = []
					if (!key || !isFinite(amount)) return "Enter a valid numeric value to preview the change."
					for (var i = 0; i < rows.length && i < 5; i++) {
						var parameter = rows[i].editable.find(function(candidate) { return candidate.key === key })
						if (!parameter) continue
						var current = Number(parameter.value), next = operation === "Increase by %" ? current * (1 + amount / 100) : (operation === "Add value" ? current + amount : amount)
						preview.push(rows[i].name + ": " + current + " → " + next)
					}
					return preview.length ? "Preview\n" + preview.join("\n") + (rows.length > preview.length ? "\n…and " + (rows.length - preview.length) + " more" : "") : "No compatible parameter is shared by the selected components."
				}
			}
			Label { visible: rootWindow.parameterBulkError !== ""; Layout.fillWidth: true; text: rootWindow.parameterBulkError; color: rootWindow.colorError; wrapMode: Text.WordWrap }
			RowLayout {
				Item { Layout.fillWidth: true }
				Button { text: "Cancel"; onClicked: parameterBulkDialog.close() }
				Button {
					objectName: "applyBulkParameterEdit"
					text: "Apply"; highlighted: true; enabled: bulkParameterBox.currentText !== "" && bulkAmountField.acceptableInput
					onClicked: if (rootWindow.applyParameterBulk(bulkParameterBox.currentText, bulkOperationBox.currentText, Number(bulkAmountField.text))) parameterBulkDialog.close()
				}
			}
		}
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

	FileDialog {
		id: openCaseDialog
		title: "Open DPsim project"
		fileMode: FileDialog.OpenFile
		nameFilters: ["DPsim projects (*.sim)", "Legacy DPsim cases (*.dpsim.json)", "JSON files (*.json)"]
		onAccepted: {
			rootWindow.persistProjectWorkspaceState()
			if (guiController.modified) {
				rootWindow.pendingDocumentAction = "open"
				rootWindow.pendingDocumentUrl = selectedFile
				unsavedChangesDialog.open()
			} else {
				guiController.loadCaseAsync(selectedFile)
			}
		}
	}
	FileDialog {
		id: importCimDialog
		title: "Import CIM / CGMES network profiles"
		fileMode: FileDialog.OpenFiles
		nameFilters: ["CIM demo packages (*.zip)", "CIM RDF/XML (*.xml *.rdf)", "XML files (*.xml)", "All files (*)"]
		onAccepted: rootWindow.requestCimImport(selectedFiles)
	}
	FileDialog {
		id: importDpsimCppDialog
		title: "Import DPsim C++ example"
		fileMode: FileDialog.OpenFile
		nameFilters: ["C++ source files (*.cpp)", "All files (*)"]
		onAccepted: rootWindow.requestDpsimCppImport(selectedFile)
	}
	FileDialog {
		id: exportCppDialog
		title: "Export to DPsim C++"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "cpp"
		nameFilters: ["DPsim C++ source (*.cpp)"]
		onAccepted: {
			rootWindow.caseLoadingMessage = "Exporting DPsim C++ source…"
			rootWindow.caseLoading = true
			Qt.callLater(function() {
				if (!guiController.exportCppAsync(selectedFile, rootWindow.integrateCppExport))
					rootWindow.caseLoading = false
			})
		}
	}
	Dialog {
		id: exportCppOptionsDialog
		objectName: "exportCppOptionsDialog"
		title: "Export to DPsim C++"
		modal: true
		anchors.centerIn: parent
		width: Math.min(440, rootWindow.width - 40)
		standardButtons: Dialog.NoButton
		contentItem: ColumnLayout {
			spacing: 12
			Label {
				Layout.fillWidth: true
				text: "Export this model as a standalone DPsim C++ example."
				wrapMode: Text.WordWrap
				color: rootWindow.colorText
			}
			CheckBox {
				id: integrateCppExportCheckBox
				objectName: "integrateCppExportCheckBox"
				text: "Integrate to DPsim"
				checked: rootWindow.integrateCppExport
				onToggled: rootWindow.integrateCppExport = checked
			}
			RowLayout {
				Layout.fillWidth: true
				visible: integrateCppExportCheckBox.checked
				Label { text: "DPsim source:"; color: rootWindow.colorMuted }
				TextField {
					id: dpsimSourceRootField
					objectName: "dpsimSourceRootField"
					Layout.fillWidth: true
					readOnly: true
					text: guiController.dpsimSourceRoot
					selectByMouse: true
				}
				Button {
					objectName: "chooseDpsimSourceRootButton"
					text: "Browse…"
					onClicked: dpsimSourceRootDialog.open()
				}
			}
			Label {
				Layout.fillWidth: true
				visible: integrateCppExportCheckBox.checked
				text: "Adds the source to the selected checkout’s dpsim/examples/cxx/Imported folder and registers a build target."
				wrapMode: Text.WordWrap
				color: rootWindow.colorMuted
			}
		}
		footer: DialogButtonBox {
			alignment: Qt.AlignRight
			Button {
				text: "Cancel"
				DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
			}
			Button {
				objectName: "exportCppChooseFileButton"
				text: "Choose file…"
				DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
			}
		}
		onRejected: exportCppOptionsDialog.close()
		onAccepted: {
			exportCppOptionsDialog.close()
			exportCppDialog.open()
		}
	}
	FolderDialog {
		id: dpsimSourceRootDialog
		title: "Choose DPsim source checkout"
		onAccepted: guiController.setDpsimSourceRoot(selectedFolder.toLocalFile())
	}
	FileDialog {
		id: exportCimDialog
		title: "Export current network as CIM RDF/XML"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "xml"
		nameFilters: ["CIM RDF/XML (*.xml)"]
		onAccepted: guiController.exportCimAsync(selectedFile)
	}
	FileDialog {
		id: saveCaseDialog
		title: "Save DPsim project"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "sim"
		nameFilters: ["DPsim project (*.sim)", "Legacy DPsim case (*.dpsim.json)"]
		onAccepted: {
			rootWindow.persistProjectWorkspaceState()
			guiController.saveCaseAsync(selectedFile)
		}
		onRejected: {
			rootWindow.pendingDocumentAction = ""
			rootWindow.pendingDocumentUrl = ""
			rootWindow.pendingTemplateId = ""
			rootWindow.pendingCimFiles = []
		}
	}
	Dialog {
		id: projectSavingDialog
		objectName: "projectSavingDialog"
		title: "Saving project"
		visible: guiController.projectSaving
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: Overlay.overlay
		width: Math.min(360, rootWindow.width - 40)
		standardButtons: Dialog.NoButton
		ColumnLayout {
			width: parent.width
			BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: guiController.projectSaving }
			Label {
				Layout.fillWidth: true
				text: "Packaging results and saving the project…"
				color: rootWindow.colorText
				wrapMode: Text.WordWrap
				horizontalAlignment: Text.AlignHCenter
			}
		}
	}
	Dialog {
		id: projectLoadingDialog
		objectName: "projectLoadingDialog"
		title: "Opening project"
		visible: guiController.projectLoading
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: Overlay.overlay
		width: Math.min(360, rootWindow.width - 40)
		standardButtons: Dialog.NoButton
		ColumnLayout {
			width: parent.width
			BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: guiController.projectLoading }
			Label {
				Layout.fillWidth: true
				text: "Validating project and restoring result attachments…"
				color: rootWindow.colorText
				wrapMode: Text.WordWrap
				horizontalAlignment: Text.AlignHCenter
			}
		}
	}
	Menu {
		id: componentContextMenu
		objectName: "componentContextMenu"
		MenuItem {
			text: "Edit properties"
			onTriggered: if (rootWindow.contextComponent) rootWindow.selectComponent(rootWindow.contextComponent)
		}
		MenuItem {
			text: "Copy"
			objectName: "contextCopyComponentAction"
			action: copyComponentAction
		}
		MenuItem {
			text: "Paste beside component"
			objectName: "contextPasteComponentAction"
			visible: rootWindow.copiedComponentId !== ""
			enabled: rootWindow.contextComponent && rootWindow.contextComponent.emt3
			onTriggered: {
				var block = rootWindow.contextComponent
				rootWindow.pasteCopiedComponentAt(block.x + 0.055, block.y + 0.055)
			}
		}
		MenuItem {
			text: "Duplicate"
			action: duplicateComponentAction
		}
		MenuItem { objectName: "contextPowerFlowPQAction"; text: "Set as PQ node"; visible: rootWindow.contextComponentCanSetPowerFlowRole(); onTriggered: guiController.setComponentPowerFlowRole(rootWindow.contextComponent.id, "PQ") }
		MenuItem { objectName: "contextPowerFlowPVAction"; text: "Set as PV node"; visible: rootWindow.contextComponentCanSetPowerFlowRole(); onTriggered: guiController.setComponentPowerFlowRole(rootWindow.contextComponent.id, "PV") }
		MenuItem { objectName: "contextPowerFlowVDAction"; text: "Set as VD / reference node"; visible: rootWindow.contextComponentCanSetPowerFlowRole(); onTriggered: guiController.setComponentPowerFlowRole(rootWindow.contextComponent.id, "VD") }
		MenuItem {
			objectName: "contextRotateComponentAction"
			action: rotateComponentAction
		}
		MenuSeparator {}
		MenuItem { objectName: "contextAddLoadStepEventAction"; text: "Add load step event"; visible: rootWindow.contextComponentIsLoad(); onTriggered: rootWindow.addEventForContextComponent("load-step") }
		MenuItem { objectName: "contextAddSetpointEventAction"; text: "Add setpoint change"; visible: rootWindow.contextComponentSupportsEvent("setpoint"); onTriggered: rootWindow.addEventForContextComponent("setpoint") }
		MenuItem { objectName: "contextAddSwitchEventAction"; text: "Add switch event"; visible: rootWindow.contextComponentIsSwitch(); onTriggered: rootWindow.addEventForContextComponent("switch") }
		MenuItem { text: "Show results"; onTriggered: rootWindow.showContextComponentResults() }
		MenuSeparator {}
		MenuItem {
			objectName: "contextDeleteComponentAction"
			action: deleteSelectedComponentAction
		}
	}
	Menu {
		id: busContextMenu
		objectName: "busContextMenu"
		MenuItem {
			text: "Edit bus properties"
			onTriggered: rootWindow.selectNode(rootWindow.contextBusId, rootWindow.selectedName)
		}
		MenuItem {
			text: "Show results"
			onTriggered: rootWindow.resultsExpanded = true
		}
		MenuItem {
			objectName: "contextDeleteBusAction"
			action: deleteSelectedBusAction
		}
	}
	Menu {
		id: canvasContextMenu
		objectName: "canvasContextMenu"
		MenuItem {
			objectName: "canvasAddComponentAction"
			text: "Add component at this position…"
			visible: !rootWindow.isGenericCxxExample()
			onTriggered: rootWindow.beginPalettePlacementAtContext()
		}
		MenuItem {
			text: "Add bus"
			visible: !rootWindow.isGenericCxxExample()
			onTriggered: guiController.createComponent("bus", rootWindow.contextCanvasPosition.x, rootWindow.contextCanvasPosition.y)
		}
		MenuItem {
			text: "Paste component"
			objectName: "canvasPasteComponentAction"
			enabled: rootWindow.copiedComponentId !== "" && !rootWindow.textEditorHasFocus()
			onTriggered: rootWindow.pasteCopiedComponentAt(rootWindow.contextCanvasPosition.x, rootWindow.contextCanvasPosition.y)
		}
		MenuItem { text: "Show component palette"; onTriggered: rootWindow.leftPanelExpanded = true }
		MenuSeparator {}
		MenuItem {
			objectName: "canvasAutoLayoutAction"
			action: autoLayoutAction
		}
		MenuItem { action: fitCanvasAction }
		MenuItem { action: resetCanvasZoomAction }
	}
	Dialog {
		id: unsavedChangesDialog
		objectName: "unsavedChangesDialog"
		title: "Save changes?"
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: parent
		width: Math.min(420, rootWindow.width - 40)
		standardButtons: Dialog.NoButton
		contentItem: ColumnLayout {
			spacing: 14
			Label {
				Layout.fillWidth: true
				text: "This model has unsaved changes. Save them before continuing?"
				wrapMode: Text.WordWrap
				color: rootWindow.colorText
			}
			RowLayout {
				Layout.fillWidth: true
				Item { Layout.fillWidth: true }
				Button {
					text: "Cancel"
					onClicked: {
						var wasTemplateChange = rootWindow.pendingDocumentAction === "template"
						rootWindow.pendingDocumentAction = ""
						rootWindow.pendingDocumentUrl = ""
						rootWindow.pendingTemplateId = ""
						if (wasTemplateChange) {
							for (var i = 0; i < templateBox.model.length; ++i) {
								if (templateBox.model[i].id === guiController.templateId) {
									templateBox.currentIndex = i
									break
								}
							}
						}
						unsavedChangesDialog.close()
					}
				}
				Button {
					text: "Don't Save"
					onClicked: {
						guiController.discardRecoverySnapshot()
						unsavedChangesDialog.close()
						rootWindow.continuePendingDocumentAction()
					}
				}
				Button {
					text: "Save"
					highlighted: true
					onClicked: {
						unsavedChangesDialog.close()
						rootWindow.saveAndContinue()
					}
				}
			}
		}
	}
	Dialog {
		id: recoveryDialog
		objectName: "recoveryDialog"
		title: "Recover unsaved work?"
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: parent
		width: Math.min(440, rootWindow.width - 40)
		standardButtons: Dialog.NoButton
		contentItem: ColumnLayout {
			spacing: 14
			Label {
				Layout.fillWidth: true
				text: "An autosaved draft from an earlier session is available. Restore it as an unsaved project, or discard the recovery copy."
				wrapMode: Text.WordWrap
				color: rootWindow.colorText
			}
			RowLayout {
				Layout.fillWidth: true
				Item { Layout.fillWidth: true }
				Button {
					text: "Discard recovery"
					onClicked: {
						guiController.discardRecoverySnapshot()
						recoveryDialog.close()
					}
				}
				Button {
					text: "Restore draft"
					highlighted: true
					onClicked: {
						if (guiController.restoreRecoverySnapshot()) {
							rootWindow.selectedComponentId = ""
							rootWindow.selectedBusId = ""
							recoveryDialog.close()
						}
					}
				}
			}
		}
	}
	Connections {
		target: guiController
		function onModeChanged() { rootWindow.resultMetric = guiController.mode === "PF" ? "Active power" : "Current" }
		function onErrorRaised() { simulationErrorDialog.open() }
	}
	Dialog {
		id: simulationErrorDialog
		objectName: "simulationErrorDialog"
		title: guiController.errorTitle
		modal: true
		width: Math.min(560, rootWindow.width - 40)
		height: errorDetailsExpanded ? Math.min(470, rootWindow.height - 60) : implicitHeight
		property bool errorDetailsExpanded: false
		anchors.centerIn: parent
		standardButtons: Dialog.Ok
		onClosed: guiController.clearError()
		contentItem: ColumnLayout {
			spacing: 10
			Label { Layout.fillWidth: true; text: guiController.errorGuidance; wrapMode: Text.WordWrap; color: rootWindow.colorText }
			RowLayout {
				Button { objectName: "errorDetailsToggle"; text: simulationErrorDialog.errorDetailsExpanded ? "Hide technical details" : "Show technical details"; onClicked: simulationErrorDialog.errorDetailsExpanded = !simulationErrorDialog.errorDetailsExpanded }
				Item { Layout.fillWidth: true }
				Button { visible: simulationErrorDialog.errorDetailsExpanded; text: "Copy"; onClicked: { errorDetailsText.selectAll(); errorDetailsText.copy(); errorDetailsText.deselect() } }
			}
			ScrollView {
				visible: simulationErrorDialog.errorDetailsExpanded
				Layout.fillWidth: true; Layout.preferredHeight: visible ? 230 : 0; clip: true
				TextArea { id: errorDetailsText; objectName: "simulationErrorDetails"; readOnly: true; wrapMode: TextEdit.Wrap; selectByMouse: true; text: guiController.errorDetails; color: rootWindow.colorText; background: Rectangle { color: rootWindow.colorCanvas; radius: 4 } }
			}
			Label { Layout.fillWidth: true; text: "The full error was also added to Activity in Results & Logs."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap }
		}
	}
	Rectangle {
		anchors.fill: parent
		z: 1000
		visible: rootWindow.caseLoading
		color: rootWindow.dark ? "#b810151d" : "#b8edf1f5"
		Column {
			anchors.centerIn: parent
			spacing: 12
			BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: rootWindow.caseLoading; width: 48; height: 48 }
			Label { text: rootWindow.caseLoadingMessage; color: rootWindow.colorText; font.pixelSize: 16; font.weight: Font.DemiBold }
			Label { anchors.horizontalCenter: parent.horizontalCenter; text: "Preparing the document"; color: rootWindow.colorMuted; font.pixelSize: 12 }
		}
	}
}
