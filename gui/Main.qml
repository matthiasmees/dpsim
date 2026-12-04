import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import QtQuick.Dialogs
import DPsim.Gui
import "EngineeringUnits.js" as EngineeringUnits

ApplicationWindow {
	id: rootWindow
	visible: true
	visibility: Window.Maximized
	width: Math.min(1440, Screen.width)
	height: Math.min(900, Screen.height)
	minimumWidth: Math.min(640, Screen.width)
	minimumHeight: Math.min(520, Screen.height)
	title: "DPsim · Power System Studio" + (guiController.modified ? " *" : "")
	onClosing: function(close) {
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
	property string networkLibraryCategory: "Examples"
	property string networkLibrarySearch: ""
	property string networkLibraryModeFilter: "Any mode"
	property var networkLibraryModel: []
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
	property string caseLoadingName: ""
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
		id: caseLoadingDismissTimer
		interval: 450
		repeat: false
		onTriggered: rootWindow.caseLoading = false
	}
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
	function refreshNetworkLibrary() {
		networkLibraryModel = guiController.networkLibraryEntries()
	}
	function filteredNetworkLibraryEntries() {
		var items = networkLibraryModel || [], result = [], needle = networkLibrarySearch.trim().toLowerCase()
		for (var i = 0; i < items.length; i++) {
			var entry = items[i]
			if (entry.category !== networkLibraryCategory) continue
			if (needle && String(entry.name + " " + entry.description).toLowerCase().indexOf(needle) < 0) continue
			if (networkLibraryModeFilter !== "Any mode" && (entry.availableModes || []).indexOf(networkLibraryModeFilter) < 0) continue
			result.push(entry)
		}
		return result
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
		shortcut: "Ctrl+D"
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
		id: fitCanvasAction
		text: "Fit to view"
		shortcut: "F"
		enabled: !rootWindow.textEditorHasFocus()
		onTriggered: rootWindow.fitCanvasView()
	}
	Action {
		id: resetCanvasZoomAction
		text: "Reset zoom"
		shortcut: "Ctrl+0"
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
	Shortcut { id: saveShortcutHint; sequence: saveProjectAction.shortcut; enabled: false }
	Shortcut { id: openShortcutHint; sequence: openProjectAction.shortcut; enabled: false }
	Shortcut { id: undoShortcutHint; sequence: undoAction.shortcut; enabled: false }
	Shortcut { id: redoShortcutHint; sequence: redoAction.shortcut; enabled: false }
	Shortcut { id: findShortcutHint; sequence: findComponentAction.shortcut; enabled: false }
	Shortcut { id: copyShortcutHint; sequence: copyComponentAction.shortcut; enabled: false }
	Shortcut { id: pasteShortcutHint; sequence: pasteComponentAction.shortcut; enabled: false }
	Shortcut { id: duplicateShortcutHint; sequence: duplicateComponentAction.shortcut; enabled: false }
	Shortcut { id: rotateShortcutHint; sequence: rotateComponentAction.shortcut; enabled: false }
	Shortcut { id: fitCanvasShortcutHint; sequence: fitCanvasAction.shortcut; enabled: false }
	Shortcut { id: resetCanvasZoomShortcutHint; sequence: resetCanvasZoomAction.shortcut; enabled: false }
	Shortcut { id: zoomCanvasInShortcutHint; sequence: zoomCanvasInAction.shortcut; enabled: false }
	Shortcut { id: zoomCanvasOutShortcutHint; sequence: zoomCanvasOutAction.shortcut; enabled: false }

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
		sequences: ["Ctrl++", "Ctrl+=", "Ctrl+Shift+=", "Ctrl+Shift+Plus", "Ctrl+Shift+Equal", "Ctrl+Plus", "Ctrl+KP_Add"]
		context: Qt.ApplicationShortcut
		enabled: zoomCanvasInAction.enabled
		onActivated: zoomCanvasInAction.trigger()
	}
	Shortcut {
		objectName: "canvasZoomOutShortcut"
		sequences: ["Ctrl+-", "Ctrl+Minus", "Ctrl+KP_Subtract"]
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
		var result = []
		for (var i = 0; i < items.length; i++) {
			var item = items[i]
			var copy = {}
			for (var key in item) copy[key] = item[key]
			if (copy.id === preview.id) { copy.x = preview.x; copy.y = preview.y }
			result.push(copy)
		}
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
		if (rootWindow.isEmtCanvas()) {
			var nativeComponents = rootWindow.networkConfiguration.emt3Components || []
			var nativeBlocks = []
			for (var ni = 0; ni < nativeComponents.length; ni++) {
				var native = nativeComponents[ni]
				var ends = native.connections || []
				var oneTerminal = Number(native.terminalCount) === 1
				nativeBlocks.push({kind:native.kind, id:native.id, x:native.x, y:native.y,
					title:native.title || native.kind, terminalCount:native.terminalCount, rotationDeg:native.rotationDeg || 0,
					connections:ends, bus:oneTerminal ? (ends[0] || "") : "",
					from:!oneTerminal ? (ends[0] || "") : "", to:!oneTerminal ? (ends[1] || "") : "",
					fromBusPort:-1, toBusPort:-1, busPort:-1, removable:true, editable:true, emt3:true})
			}
			return nativeBlocks
		}
		if (rootWindow.isGenericCxxExample()) {
			var topology = rootWindow.networkConfiguration.genericTopology || {}
			var generic = topology.components || []
			var rendered = []
			for (var gi = 0; gi < generic.length; gi++) {
				var part = generic[gi]
				var title = part.title || part.name || part.id
				var modelTypeLower = String(part.modelType || "").toLowerCase()
				var identityLower = modelTypeLower + " " + String(part.name || part.title || part.id || "").toLowerCase()
				var symbolKind = part.kind || "component"
				if (part.kind === "source") title = "Source"
				else if (part.kind === "load") title = "Load"
				else if (part.kind === "line") title = "Line"
				else if (part.kind === "transformer") title = "Transformer"
				if (/(generator|synchron|syn.?gen|machine|networkinjection)/.test(identityLower) ||
					/(^|[^a-z])gen([0-9]*|erator)([^a-z]|$)/.test(identityLower)) {
					symbolKind = "generator"
					title = "Generator"
				}
				rendered.push({kind:part.kind, id:part.id, x:part.x, y:part.y,
					rotationDeg:part.rotationDeg || 0, symbolKind:symbolKind,
					name:part.name || part.title || part.id, modelType:part.modelType || "", parameters:part.parameters || {}, generic:true,
					from:part.from || "", to:part.to || "", bus:part.bus || "",
					terminalCount:part.terminalCount,
					fromBusPort:-1, toBusPort:-1, busPort:-1, title:title,
					locked:true, removable:false})
			}
			return rendered
		}
		var config = rootWindow.networkConfiguration
		var blocks = []
		var isIeee9 = guiController.templateId === "ieee9-pf"
		var buses = storedDiagramBuses()
		var busesById = Object.create(null)
		for (var bi = 0; bi < buses.length; bi++) busesById[buses[bi].id] = buses[bi]
		function busById(id) {
			return busesById[id] || null
		}
		function append(items, kind, key, lockedOverride) {
			for (var j = 0; j < items.length; j++) {
				var item = items[j]
				var itemKind = item.kind || kind
				var a = busById(item.from || item.bus)
				var b = busById(item.to)
				var defaultX = a && b ? (a.x + b.x) / 2 : (a ? Math.max(0.07, Math.min(0.93, a.x + (a.x > 0.5 ? 0.11 : -0.11))) : 0.5)
				var defaultY = a && b ? (a.y + b.y) / 2 : (a ? a.y : 0.5)
				blocks.push({kind: itemKind, id: item.id, x: item.x === undefined ? defaultX : item.x,
					y: item.y === undefined ? defaultY : item.y, from: item.from || "", to: item.to || "",
					rotationDeg: item.rotationDeg || 0, bus: item.bus || "",
					fromBusPort: item.fromBusPort === undefined ? -1 : item.fromBusPort,
					toBusPort: item.toBusPort === undefined ? -1 : item.toBusPort,
					busPort: item.busPort === undefined ? -1 : item.busPort,
					symbolKind: item.symbolKind || key || (itemKind === "source" ? "generator" : itemKind),
					title: item.name || (itemKind === "line" ? "PiLine" : (itemKind === "transformer" ? "Transformer" : (itemKind === "source" ? "Generator" : "PQ Load"))),
					locked: lockedOverride === true || itemKind === "source", removable: lockedOverride !== true && itemKind !== "source", editable: lockedOverride !== true && itemKind !== "source"})
			}
		}
		if (isIeee9) {
			append(config.baseComponents || [], "component", "", true)
			append(config.extraLines || [], "line")
			append(config.extraTransformers || [], "transformer")
		} else {
			var sourceBus = busById(config.sourceBus)
			if (sourceBus) blocks.push({kind:"source", symbolKind:"source", id:"source", x:Math.max(0.06,sourceBus.x-0.17), y:sourceBus.y-0.08, bus:config.sourceBus, title:"Slack source", locked:true, removable:false})
			append(config.lines || [], "line")
			append(config.transformers || [], "transformer")
			append(config.generators || [], "source", "generator")
		}
		append(isIeee9 ? (config.extraLoads || []) : (config.loads || []), "load")
		var addedComponents = config.emt3Components || []
		for (var ai = 0; ai < addedComponents.length; ai++) {
			var added = addedComponents[ai], addedEnds = added.connections || []
			var oneEnd = Number(added.terminalCount) === 1
			var firstBus = addedEnds.length > 0 ? busById(addedEnds[0]) : null
			var secondBus = addedEnds.length > 1 ? busById(addedEnds[1]) : null
			blocks.push({kind:added.kind, id:added.id, x:added.x === undefined ? (firstBus && secondBus ? (firstBus.x + secondBus.x) / 2 : (firstBus ? firstBus.x : 0.5)) : added.x,
				y:added.y === undefined ? (firstBus && secondBus ? (firstBus.y + secondBus.y) / 2 : (firstBus ? firstBus.y : 0.5)) : added.y, rotationDeg:added.rotationDeg || 0,
				terminalCount:added.terminalCount, connections:addedEnds,
				bus:oneEnd ? (addedEnds[0] || "") : "", from:!oneEnd ? (addedEnds[0] || "") : "", to:!oneEnd ? (addedEnds[1] || "") : "",
				fromBusPort:-1, toBusPort:-1, busPort:-1, title:added.title || added.kind, removable:true, editable:true, emt3:true})
		}
		var overrides = config.diagramPositions || {}
		for (var oi = 0; oi < blocks.length; oi++) {
			var saved = overrides[blocks[oi].id]
			if (saved) { blocks[oi].x = saved.x; blocks[oi].y = saved.y; blocks[oi].rotationDeg = saved.rotationDeg || 0 }
		}
		return blocks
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
			if (guiController.loadCase(url)) {
				rootWindow.selectedComponentId = ""
				rootWindow.selectedBusId = ""
			}
		} else if (action === "template") {
			guiController.templateId = rootWindow.pendingTemplateId
			rootWindow.pendingTemplateId = ""
		} else if (action === "cim-demo") {
			var demoId = rootWindow.pendingTemplateId
			rootWindow.pendingTemplateId = ""
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
			rootWindow.caseLoadingName = demoId === "ieee118" ? "IEEE 118-bus" : (demoId === "ieee39" ? "IEEE 39-bus" : "IEEE 9-bus")
			rootWindow.caseLoading = true
			Qt.callLater(function() {
				guiController.loadCimDemo(demoId)
				rootWindow.fitCanvasView()
				caseLoadingDismissTimer.restart()
			})
		} else if (action === "cim-import") {
			guiController.importCimFiles(rootWindow.pendingCimFiles)
			rootWindow.pendingCimFiles = []
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "dpsim-cpp-import") {
			guiController.importDpsimCpp(url)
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
			if (guiController.saveCurrentProject()) rootWindow.continuePendingDocumentAction()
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
		enabled: rootWindow.canDeleteSelectedComponent()
		onActivated: rootWindow.deleteSelectedComponent()
	}
	Shortcut {
		sequence: "Delete"
		context: Qt.ApplicationShortcut
		enabled: rootWindow.canDeleteSelectedComponent()
		onActivated: rootWindow.deleteSelectedComponent()
	}
	Shortcut {
		sequence: "Backspace"
		context: Qt.ApplicationShortcut
		enabled: rootWindow.canDeleteSelectedBus()
		onActivated: rootWindow.deleteSelectedBus()
	}
	Shortcut {
		sequence: "Delete"
		context: Qt.ApplicationShortcut
		enabled: rootWindow.canDeleteSelectedBus()
		onActivated: rootWindow.deleteSelectedBus()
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
	function parameterTableCategory(kind) {
		var value = String(kind || "").toLowerCase()
		if (value.indexOf("bus") >= 0) return 0
		if (value.indexOf("transformer") >= 0) return 1
		if (value.indexOf("line") >= 0 || value.indexOf("rlc") >= 0 ||
			["resistor", "series-resistor", "inductor", "ssn-inductor", "capacitor", "ssn-capacitor", "shunt"].includes(value)) return 2
		if (value.indexOf("load") >= 0) return 3
		if (value.indexOf("generator") >= 0 || value === "source") return 4
		if (["converter", "gfm", "gfl", "vsi", "mmc", "hvdc"].some(function(part) { return value.indexOf(part) >= 0 })) return 5
		if (value.indexOf("switch") >= 0) return 6
		return 7
	}
	function parameterTableKind(item, listKey) {
		if (item.kind) return String(item.kind)
		if (listKey.indexOf("Transformer") >= 0 || listKey.indexOf("transformer") >= 0) return "transformer"
		if (listKey.indexOf("Line") >= 0 || listKey === "lines") return "line"
		if (listKey.indexOf("Load") >= 0 || listKey === "loads") return "load"
		if (listKey === "generators") return item.modelKind || "source"
		if (listKey === "switches") return "switch"
		return "bus"
	}
	function parameterBusDisplayName(id, config) {
		var buses = config.buses && config.buses.length ? config.buses : (config.layoutBuses || [])
		for (var i = 0; i < buses.length; i++)
			if (String(buses[i].id || "") === String(id || ""))
				return String(buses[i].displayName || buses[i].name || ("Bus " + (i + 1)))
		return String(id || "")
	}
	function parameterModelLabel(kind) {
		var known = {"network-injection":"Grid source · SSN", "ssn-pi-line":"AC line · SSN",
			"ssn-rlc":"Series RLC line · SSN", "ssn-transformer":"Transformer · SSN",
			"ssn-impedance-load":"Impedance load · SSN", "ssn-gfm":"Grid-forming converter · SSN",
			"ssn-gfl":"Grid-following converter · SSN", "ssn-gfl-split":"Grid-following converter · SSN",
			"ssn-synchronous-generator":"Synchronous generator · SSN",
			"ssn-induction-motor":"Induction motor · SSN"}
		if (known[kind]) return known[kind]
		return String(kind || "Other").replace(/-/g, " ").replace(/\\b\\w/g, function(letter) { return letter.toUpperCase() })
	}
	function parameterDisplayName(kind, item, index, config) {
		var id = String(item.id || ""), chosen = String(item.title || item.displayName || item.name || "")
		if (chosen && chosen !== id && !/^[0-9a-f-]{30,}$/i.test(chosen)) return chosen
		var bus = parameterBusDisplayName(item.bus || item.from, config)
		var otherBus = parameterBusDisplayName(item.to, config)
		if (kind.indexOf("bus") >= 0) return "Bus " + (index + 1)
		if (kind.indexOf("line") >= 0 || kind.indexOf("rlc") >= 0) return "Line " + bus + "–" + otherBus
		if (kind.indexOf("transformer") >= 0) return "Transformer " + bus + "–" + otherBus
		if (kind.indexOf("load") >= 0) return "Load @ " + bus
		if (kind.indexOf("generator") >= 0 || kind === "source") return "Generator @ " + bus
		if (kind.indexOf("switch") >= 0) return "Switch " + bus + "–" + otherBus
		if (kind.indexOf("capacitor") >= 0) return "Capacitor @ " + bus
		if (kind.indexOf("inductor") >= 0) return "Inductor @ " + bus
		if (kind.indexOf("resistor") >= 0) return "Resistor · " + (bus && otherBus ? bus + "–" + otherBus : bus)
		if (kind.indexOf("network-injection") >= 0) return "Grid source"
		return parameterModelLabel(kind) + " " + (index + 1)
	}
	function parameterValueLabel(key) {
		var known = {activePowerW:"Active power · W", activePowerKw:"Active power · kW", activePowerMw:"Active power · MW",
			activePowerSetpointW:"Active power setpoint · W", reactivePowerSetpointVar:"Reactive power setpoint · var",
			reactivePowerVar:"Reactive power · var", reactivePowerKvar:"Reactive power · kvar", reactivePowerMvar:"Reactive power · Mvar",
			voltageV:"Voltage · V", nominalVoltagePrimaryV:"Primary voltage · V", nominalVoltageSecondaryV:"Secondary voltage · V",
			nominalVoltageV:"Nominal voltage · V", voltageSetpointV:"Voltage setpoint · V",
			ratedPowerVA:"Rated apparent power · VA", ratedPowerKVA:"Rated apparent power · kVA", ratedPowerMVA:"Rated apparent power · MVA", resistanceOhm:"Resistance · Ω",
			inductanceH:"Inductance · H", capacitanceF:"Capacitance · F", conductanceS:"Conductance · S", susceptanceS:"Susceptance · S",
			filterInductanceH:"Filter inductance · H", filterCapacitanceF:"Filter capacitance · F", filterResistanceOhm:"Filter resistance · Ω", couplingResistanceOhm:"Coupling resistance · Ω",
			nominalAngularFrequencyRadPerS:"Nominal angular frequency · rad/s", virtualInertiaS:"Virtual inertia · s", dampingCoefficient:"Damping coefficient",
			voltageDroopGain:"Voltage droop gain", reactiveIntegralGain:"Reactive integral gain", voltageControllerKp:"Voltage controller Kp", voltageControllerKi:"Voltage controller Ki",
			currentControllerKp:"Current controller Kp", currentControllerKi:"Current controller Ki", activeDampingGain:"Active damping gain",
			powerFilterCutoffHz:"Power filter cutoff · Hz", delayBandwidthHz:"Delay bandwidth · Hz", virtualResistanceOhm:"Virtual resistance · Ω", virtualReactanceOhm:"Virtual reactance · Ω",
			gridCurrentFeedforward:"Grid current feedforward", reactivePowerDroopGain:"Reactive power droop gain", reactiveDroopCutoffRadPerS:"Reactive droop cutoff · rad/s",
			ratioAbs:"Turns ratio", phaseShiftRad:"Phase shift · rad", inertiaSeconds:"Inertia · s", virtualInertia:"Virtual inertia · s",
			activePowerSetpointW:"Active power setpoint · W", activePowerSetpointKw:"Active power setpoint · kW", activePowerSetpointMw:"Active power setpoint · MW",
			reactivePowerSetpointVar:"Reactive power setpoint · var", reactivePowerSetpointKvar:"Reactive power setpoint · kvar", reactivePowerSetpointMvar:"Reactive power setpoint · Mvar",
			voltageSetpointV:"Voltage setpoint · V", reactanceOhm:"Reactance · Ω", reactancePu:"Reactance · pu",
			reactanceXOhm:"Reactance · Ω", impedanceOhm:"Impedance · Ω",
			openResistanceOhm:"Open resistance · Ω", closedResistanceOhm:"Closed resistance · Ω",
			noLoadCurrentPu:"No-load current · pu", noLoadLossPu:"No-load loss · pu",
			resistancePu:"Resistance · pu", statorResistancePu:"Stator resistance · pu",
			dampingPu:"Damping · pu", dampingCoefficient:"Damping coefficient",
			transientReactancePu:"Transient reactance · pu", xdPu:"d-axis synchronous reactance · pu",
			xqPu:"q-axis synchronous reactance · pu", x0Pu:"Zero-sequence reactance · pu",
			xdTransientPu:"d-axis transient reactance · pu", xqTransientPu:"q-axis transient reactance · pu",
			xdSubtransientPu:"d-axis subtransient reactance · pu", xqSubtransientPu:"q-axis subtransient reactance · pu",
			td0TransientSeconds:"d-axis open-circuit transient time constant · s",
			tq0TransientSeconds:"q-axis open-circuit transient time constant · s",
			td0SubtransientSeconds:"d-axis open-circuit subtransient time constant · s",
			tq0SubtransientSeconds:"q-axis open-circuit subtransient time constant · s",
			poleNumber:"Pole count", polePairs:"Pole pairs", nominalFieldCurrentA:"Nominal field current · A",
			leakageInductancePu:"Leakage inductance · pu", kneeCurrentA:"Saturation knee current · A",
			saturationCurrentA:"Saturation current · A", saturationInductanceH:"Saturated inductance · H",
			voltageDroopGain:"Voltage droop gain",
			reactiveIntegralGain:"Reactive integral gain", reactivePowerDroopGain:"Reactive power droop gain",
			reactiveDroopCutoffHz:"Reactive droop cutoff · Hz", pllKp:"PLL proportional gain",
			pllKi:"PLL integral gain", powerFilterCutoffHz:"Power filter cutoff · Hz",
			powerKp:"Power-loop proportional gain", powerKi:"Power-loop integral gain",
			currentKp:"Current-loop proportional gain", currentKi:"Current-loop integral gain",
			filterInductanceH:"Filter inductance · H", filterCapacitanceF:"Filter capacitance · F",
			filterResistanceOhm:"Filter resistance · Ω", couplingResistanceOhm:"Coupling resistance · Ω",
			statorResistanceOhm:"Stator resistance · Ω", rotorResistanceOhm:"Rotor resistance · Ω",
			statorInductanceH:"Stator inductance · H", rotorInductanceH:"Rotor inductance · H",
			mutualInductanceH:"Mutual inductance · H", rotorInertiaKgM2:"Rotor inertia · kg·m²",
			mechanicalDampingNmS:"Mechanical damping · N·m·s"}
		if (known[key]) return known[key]
		return String(key || "Parameter").replace(/([A-Z])/g, " $1").replace(/^./, function(first) { return first.toUpperCase() })
	}
	function parameterTableDisplayValue(value) {
		var number = Number(value)
		if (!isFinite(number) || number === 0) return String(value)
		return Number(number.toPrecision(5)).toString()
	}
	function buildParameterTableRows() {
		var config = rootWindow.networkConfiguration, rows = [], seen = ({}),
			keys = ["buses", "extraBuses", "layoutBuses", "emt3Components", "baseComponents",
				"lines", "extraLines", "transformers", "extraTransformers", "loads", "extraLoads", "generators", "switches"]
		if (rootWindow.isGenericCxxExample()) {
			var topology = config.genericTopology || {}
			config = Object.assign({}, config, {buses:topology.buses || [], baseComponents:topology.components || []})
			// The previous benchmark configuration may remain in memory while a
			// C++ example's native topology is discovered. Only show rows from the
			// selected C++ topology in its parameter overview.
			keys = ["buses", "baseComponents"]
		}
		for (var k = 0; k < keys.length; k++) {
			var listKey = keys[k], items = config[listKey] || []
			for (var i = 0; i < items.length; i++) {
				var item = items[i] || {}, id = String(item.id || "")
				if (!id || seen[id]) continue
				seen[id] = true
				var kind = parameterTableKind(item, listKey), parameters = item.parameters || item
				var connected = item.bus || item.busId || item.from || ""
				if (item.to) connected = connected ? connected + " ↔ " + item.to : item.to
				if (item.connections && item.connections.length) connected = item.connections.filter(function(bus) { return !!bus }).join(" ↔ ")
				connected = String(connected).split(" ↔ ").filter(function(bus) { return !!bus }).map(function(bus) { return rootWindow.parameterBusDisplayName(bus, config) }).join(" ↔ ")
				var editable = []
				var importedCxx = rootWindow.isGenericCxxExample() && listKey === "baseComponents"
				for (var key in parameters) {
					var val = parameters[key]
					if ((typeof val !== "number" && !(importedCxx && typeof val === "string")) || ["x", "y", "rotation"].includes(key)) continue
					if (importedCxx) {
						editable.push({key:key, value:val, label:rootWindow.parameterValueLabel(key), displayLabel:rootWindow.parameterValueLabel(key), displayValue:String(val), displayFactor:1, editable:false})
						continue
					}
					var isNative = listKey === "emt3Components"
					var baseEditable = (kind === "load" && ["activePowerW", "activePowerKw", "activePowerMw", "reactivePowerVar", "reactivePowerKvar", "reactivePowerMvar", "resistanceOhm", "reactanceOhm", "impedanceOhm"].includes(key)) ||
						(kind === "line" && ["resistanceOhm", "inductanceH", "capacitanceF", "conductanceS"].includes(key)) ||
						(kind === "transformer" && ["resistanceOhm", "inductanceH", "nominalVoltagePrimaryV", "nominalVoltageSecondaryV", "ratioAbs"].includes(key)) ||
						(kind === "source" && ["activePowerW", "activePowerKw", "activePowerMw", "reactivePowerVar", "reactivePowerKvar", "reactivePowerMvar", "activePowerSetpointW", "activePowerSetpointKw", "activePowerSetpointMw", "reactivePowerSetpointVar", "reactivePowerSetpointKvar", "reactivePowerSetpointMvar", "voltageV", "voltageSetpointV", "ratedPowerVA", "ratedPowerKVA", "ratedPowerMVA", "resistanceOhm", "reactanceOhm", "reactancePu"].includes(key))
					var canvasEditable = isNative && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line", "rx-line", "resistor", "series-resistor", "transformer", "ssn-transformer", "inductor", "piecewise-linear-inductor", "ssn-inductor", "ssn-capacitor", "capacitor", "shunt", "series-switch", "switch", "synchronous-generator-ideal", "synchronous-generator-transient-stability", "ssn-synchronous-generator", "ssn-gfm", "ssn-induction-motor", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space", "vsi-voltage-control-vco", "pq-load", "rx-load", "current-source", "controlled-current-source", "ssn-impedance-load", "network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(kind)
					if ((isNative && canvasEditable) || baseEditable) {
						var label = rootWindow.parameterValueLabel(key)
						editable.push({key:key, value:val, label:label,
							displayLabel:label,
							displayValue:rootWindow.parameterTableDisplayValue(val),
							displayFactor:1})
					}
				}
				rows.push({id:id, name:rootWindow.parameterDisplayName(kind, item, i, config), connected:String(connected), kind:kind,
					modelLabel:importedCxx ? (item.modelType || rootWindow.parameterModelLabel(kind)) : rootWindow.parameterModelLabel(kind),
					category:parameterTableCategory(kind), editable:editable, listKey:listKey})
			}
		}
		return rows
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
			return rows.every(function(row) { return row.editable.some(function(candidate) { return candidate.key === parameter.key }) })
		}).map(function(parameter) { return parameter.key })
	}
	function applyParameterBulk(key, operation, amount) {
		var rows = selectedParameterTableRows(), edits = [], error = ""
		if (!rows.length || !isFinite(amount)) error = "Select components and enter a valid numeric change."
		for (var i = 0; !error && i < rows.length; i++) {
			var row = rows[i], found = row.editable.find(function(parameter) { return parameter.key === key })
			if (!found) { error = "The selected components do not share this parameter."; break }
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
			if (plotWorkspaceVisible && run.available && run.resultReference &&
				!loadingPlotRunIds[run.runId]) {
				var loading = {}
				for (var runId in loadingPlotRunIds) loading[runId] = loadingPlotRunIds[runId]
				loading[run.runId] = true
				loadingPlotRunIds = loading
				guiController.loadPlotRunSnapshotAsync(run.runId, run.resultReference)
			}
			return {}
		}
		return guiController.results || {}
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
			return guiController.exportPlotWorkspaceCsv(path, plotWorkspaceCsvColumns())
		var imagePath = guiController.temporaryPlotWorkspaceImagePath()
		plotWorkspaceContent.grabToImage(function(result) {
			if (!result.saveToFile(imagePath)) {
				guiController.removeTemporaryPlotWorkspaceImage(imagePath)
				guiController.appendLog("Could not render the Plot Workspace export image.")
				return
			}
			guiController.exportPlotWorkspaceImage(imagePath, path)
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
		function supportsMechanicalGeneratorSetpoint(kind) {
			return ["synchronous-generator-ideal", "synchronous-generator-transient-stability", "synchronous-generator-3vbr",
				"synchronous-generator-4vbr", "synchronous-generator-5vbr",
				"synchronous-generator-6avbr", "synchronous-generator-6bvbr",
				"synchronous-generator-vbr", "synchronous-generator-dq-ode",
				"synchronous-generator-dq-trapezoidal", "synchronous-generator-4pcm",
				"ssn-synchronous-generator"].includes(kind)
		}
		function add(component, kind, category) {
			var id = component.id || ""
			var connections = component.connections || []
			var isSwitch = kind === "switch" || kind === "series-switch"
			var isLoad = kind === "load" || kind === "pq-load" || kind === "rx-load"
			var isSetpointInverter = ["vsi-average-dq", "ssn-gfm"].includes(kind) && guiController.mode === "EMT"
			var generatorEventWorkflow = ["emt3-canvas", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId)
			var isSetpointGenerator = generatorEventWorkflow && ["DP", "EMT"].includes(guiController.mode) && supportsMechanicalGeneratorSetpoint(kind)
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
				} else if (supportsMechanicalGeneratorSetpoint(kind)) {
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

		// Application header and simulation controls
		Rectangle {
			Layout.fillWidth: true
			Layout.preferredHeight: 62
			color: rootWindow.colorPanel
			border.color: rootWindow.colorLine
			RowLayout {
				anchors.fill: parent
				anchors.leftMargin: 18
				anchors.rightMargin: 16
				spacing: rootWindow.compact ? 5 : 12
				Image {
					objectName: "dpsimBrandIcon"
					Layout.preferredWidth: rootWindow.compact ? 28 : 36
					Layout.preferredHeight: rootWindow.compact ? 28 : 36
					source: rootWindow.dark ? "assets/dpsim_icon_dark.png" : "assets/dpsim_icon_light.png"
					sourceSize.width: 72
					sourceSize.height: 72
					smooth: true
					antialiasing: true
				}
				ColumnLayout {
					spacing: 1
					Label { text: "DPsim"; color: rootWindow.colorText; font.pixelSize: rootWindow.compact ? 14 : 18; font.weight: Font.DemiBold }
					Label { visible: !rootWindow.compact; text: "POWER SYSTEM STUDIO"; color: rootWindow.colorMuted; font.pixelSize: 9; font.letterSpacing: 1.4 }
				}
				Rectangle { visible: !rootWindow.compact; Layout.preferredWidth: 1; Layout.preferredHeight: 30; color: rootWindow.colorLine; Layout.leftMargin: 8; Layout.rightMargin: 4 }
				ToolButton {
					objectName: "fileMenuButton"
					text: "File ▾"
					onClicked: fileMenuPopup.open()
					Menu {
						id: fileMenuPopup
						objectName: "fileMenu"
						MenuItem { text: "New blank model"; onTriggered: rootWindow.requestNewModel(false) }
						MenuItem { text: "New guided starter circuit"; onTriggered: rootWindow.requestNewModel(true) }
						MenuSeparator {}
						MenuItem { action: openProjectAction; text: openProjectAction.text + "\t" + openShortcutHint.nativeText }
						MenuItem { objectName: "networkLibraryMenuItem"; text: "Network Library…"; onTriggered: { rootWindow.refreshNetworkLibrary(); networkLibraryWindow.show(); networkLibraryWindow.raise(); networkLibraryWindow.requestActivate() } }
						MenuItem { action: saveProjectAction; text: saveProjectAction.text + "\t" + saveShortcutHint.nativeText }
						MenuItem { text: "Save As…"; onTriggered: saveCaseDialog.open() }
						MenuSeparator {}
						MenuItem { objectName: "exportCppMenuItem"; text: "Export to C++…"; onTriggered: exportCppOptionsDialog.open() }
					}
				}
				ToolButton {
					objectName: "editMenuButton"
					text: "Edit ▾"
					onClicked: editMenuPopup.open()
					Menu {
						id: editMenuPopup
						objectName: "editMenu"
						MenuItem { action: undoAction; text: undoAction.text + "\t" + undoShortcutHint.nativeText }
						MenuItem { action: redoAction; text: redoAction.text + "\t" + redoShortcutHint.nativeText }
						MenuItem { action: findComponentAction; text: "Find component\t" + findShortcutHint.nativeText }
						MenuSeparator {}
						MenuItem { action: copyComponentAction; text: copyComponentAction.text + "\t" + copyShortcutHint.nativeText }
						MenuItem { action: pasteComponentAction; text: pasteComponentAction.text + "\t" + pasteShortcutHint.nativeText }
						MenuItem { action: duplicateComponentAction; text: duplicateComponentAction.text + "\t" + duplicateShortcutHint.nativeText }
						MenuItem { action: rotateComponentAction; text: rotateComponentAction.text + "\t" + rotateShortcutHint.nativeText }
				}
				}
				ToolButton {
					objectName: "viewMenuButton"
					text: "View ▾"
					onClicked: viewMenuPopup.open()
					Menu {
						id: viewMenuPopup
						objectName: "viewMenu"
						MenuItem { objectName: "viewAutoLayoutAction"; text: "Auto layout"; enabled: !guiController.layouting && !rootWindow.isEmtCanvas() && (!guiController.running || !rootWindow.isGenericCxxExample()); onTriggered: rootWindow.performAutoLayout() }
						MenuSeparator {}
						MenuItem { action: fitCanvasAction; text: fitCanvasAction.text + "\t" + fitCanvasShortcutHint.nativeText }
						MenuItem { action: zoomCanvasInAction; text: zoomCanvasInAction.text + "\t" + zoomCanvasInShortcutHint.nativeText }
						MenuItem { action: zoomCanvasOutAction; text: zoomCanvasOutAction.text + "\t" + zoomCanvasOutShortcutHint.nativeText }
						MenuItem { action: resetCanvasZoomAction; text: resetCanvasZoomAction.text + "\t" + resetCanvasZoomShortcutHint.nativeText }
					}
				}
				ToolButton {
					objectName: "simulationMenuButton"
					text: "Simulation ▾"
					onClicked: simulationMenuPopup.open()
					Menu {
						id: simulationMenuPopup
						objectName: "simulationMenu"
						Menu {
							objectName: "loadBuiltInMenu"
							title: "Load built-in"
							MenuItem { text: "IEEE 9-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee9") }
							MenuItem { text: "IEEE 39-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee39") }
							MenuItem { text: "IEEE 118-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee118") }
						}
						MenuSeparator {}
						MenuItem { objectName: "importGridMenuItem"; text: "Import grid…"; onTriggered: importCimDialog.open() }
						MenuItem { objectName: "importDpsimCppMenuItem"; text: "Import DPsim C++…"; onTriggered: importDpsimCppDialog.open() }
						MenuItem { text: "Export current network as CIM…"; onTriggered: exportCimDialog.open() }
					}
				}
				Button { objectName: "eventsPanelButton"; text: "Events"; highlighted: rootWindow.eventsPanelOpen; onClicked: { if (eventsPopup.visible) eventsPopup.close(); else { settingsPopup.close(); loggingPopup.close(); eventsPopup.open() } } }
				Button { objectName: "loggingMenuButton"; text: "Logging ▾"; highlighted: loggingPopup.visible; onClicked: { if (loggingPopup.visible) loggingPopup.close(); else { settingsPopup.close(); eventsPopup.close(); loggingPopup.open() } } }
				Button { objectName: "settingsPanelButton"; text: "Settings"; highlighted: rootWindow.settingsPanelOpen; onClicked: { if (settingsPopup.visible) settingsPopup.close(); else { eventsPopup.close(); loggingPopup.close(); settingsPopup.open() } } }
				Button { objectName: "parameterTableButton"; text: "Parameters"; highlighted: rootWindow.parameterTableExpanded; onClicked: rootWindow.parameterTableExpanded = !rootWindow.parameterTableExpanded }
				ComboBox {
					id: modeBox
					visible: !rootWindow.isGenericCxxExample()
					Layout.preferredWidth: rootWindow.compact ? 80 : 138
					model: {
						for (var i = 0; i < guiController.templates.length; ++i) {
							var entry = guiController.templates[i]
							if (entry.id === guiController.templateId && entry.modes)
								return entry.modes
						}
						return ["PF", "DP", "EMT"]
					}
					currentIndex: model.indexOf(guiController.mode)
					onActivated: guiController.mode = currentText
					ToolTip.text: "Choose the intended simulation domain"
					ToolTip.visible: hovered
				}
				Button {
					text: guiController.previewing ? (rootWindow.compact ? "…" : "Preparing…") : (guiController.running ? (rootWindow.compact ? "…" : "Running…") : (rootWindow.compact ? "▶ Run" : (rootWindow.isGenericCxxExample() ? "▶   Run example" : "▶   Run " + guiController.mode)))
					highlighted: true
					enabled: !guiController.previewing && rootWindow.canRunCase()
					onClicked: guiController.runSimulation()
					ToolTip.text: rootWindow.isGenericCxxExample() ? "Build if needed and run this C++ example as authored" : "Run the selected C++ case in " + guiController.mode + " mode"
					ToolTip.visible: hovered
				}
				Button { text: rootWindow.compact ? "■" : "■   Stop"; enabled: guiController.running && (rootWindow.isGenericCxxExample() || guiController.mode !== "PF"); onClicked: guiController.stopPreview(); ToolTip.text: rootWindow.isGenericCxxExample() ? "Stop the standalone C++ example" : "Stop DP/EMT at the next simulation step"; ToolTip.visible: hovered }
				ProgressBar {
					id: runProgress
					visible: guiController.running
					Layout.preferredWidth: rootWindow.compact ? 52 : 88
					from: 0; to: 1
					value: guiController.progress
					indeterminate: guiController.progressIndeterminate
					Accessible.name: guiController.progressIndeterminate ? "Simulation in progress" : "Simulation progress"
					ToolTip.text: guiController.progressIndeterminate ? "The solver is working; percentage progress is unavailable for this run type" : Math.round(guiController.progress * 100) + "% complete"
					ToolTip.visible: hovered
				}
				Label {
					visible: guiController.running && !rootWindow.compact
					text: guiController.progressIndeterminate ? "Working…" : Math.round(guiController.progress * 100) + "%"
					color: rootWindow.colorMuted
					font.pixelSize: 10
				}
				RowLayout {
					visible: !rootWindow.isGenericCxxExample()
					spacing: 3
					Label {
						text: "Timestep"; color: rootWindow.colorMuted; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationTimeStepInput"
						Layout.preferredWidth: rootWindow.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String((rootWindow.networkConfiguration.timeStepSeconds || 0.00005) * 1000000)
						validator: DoubleValidator { bottom: 0.001; top: 10000000; decimals: 3 }
						Accessible.name: "Simulation time step in microseconds"
						ToolTip.text: "Simulation time step in microseconds"; ToolTip.visible: hovered
						onEditingFinished: rootWindow.applyConfigurationValue("timeStepSeconds", Number(text) / 1000000)
						onAccepted: focus = false
					}
					Label { text: "µs"; color: rootWindow.colorMuted; font.pixelSize: 11 }
					Label {
						text: "Runtime"; color: rootWindow.colorMuted; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationDurationInput"
						Layout.preferredWidth: rootWindow.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String(rootWindow.networkConfiguration.simulationTimeSeconds || 0.1)
						validator: DoubleValidator { bottom: 0.000000001; top: 100000; decimals: 9 }
						Accessible.name: "Simulation duration in seconds"
						ToolTip.text: "Simulation duration in seconds"; ToolTip.visible: hovered
						onEditingFinished: rootWindow.applyConfigurationValue("simulationTimeSeconds", Number(text))
						onAccepted: focus = false
					}
					Label { text: "s"; color: rootWindow.colorMuted; font.pixelSize: 11 }
				}
				Item { visible: !rootWindow.compact; Layout.fillWidth: true }
				Rectangle {
					visible: !rootWindow.compact
					Layout.preferredWidth: 190; Layout.preferredHeight: 28; radius: 6
					color: rootWindow.colorAccentSoft
					ToolTip.visible: buildStatusHover.hovered
					ToolTip.text: guiController.buildDetails
					ToolTip.delay: 350
					HoverHandler { id: buildStatusHover }
					RowLayout { anchors.centerIn: parent; spacing: 6
						Rectangle { width: 6; height: 6; radius: 3; color: rootWindow.colorAccent }
						Label {
							text: guiController.buildLabel
							color: rootWindow.colorAccent
							font.pixelSize: 9
							font.weight: Font.Bold
							elide: Text.ElideRight
						}
					}
				}
			}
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
				Rectangle {
					SplitView.fillWidth: true; SplitView.fillHeight: true; SplitView.minimumWidth: rootWindow.compact ? 300 : 360
					color: rootWindow.colorCanvas
					ColumnLayout {
						anchors.fill: parent; anchors.margins: rootWindow.compact ? 7 : 16; spacing: rootWindow.compact ? 5 : 10
						RowLayout {
							spacing: rootWindow.compact ? 4 : 12
							ToolButton {
								visible: !rootWindow.leftPanelExpanded
								text: "›"; font.pixelSize: 20; padding: 2
								Accessible.name: "Show component library"
								ToolTip.text: "Show component library"; ToolTip.visible: hovered
								onClicked: rootWindow.leftPanelExpanded = true
							}
							ColumnLayout { spacing: 2
							Label { text: rootWindow.isEmtCanvas() ? "Blank 3-phase EMT network" : (rootWindow.isGenericCxxExample() ? rootWindow.currentTemplate().name : (guiController.templateId === "ieee9-pf" ? "IEEE 9-bus network" : (guiController.templateId === "cim-import" ? (rootWindow.networkConfiguration.demoName || "Imported CIM demo network") : "Editable network"))); color: rootWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold }
								Label {
									visible: !rootWindow.compact
									text: ["ieee9-pf", "ieee39", "ieee118", "cim-import"].indexOf(guiController.templateId) >= 0
										? "Demo case · changes reset when reopened; Save As keeps a copy"
										: (rootWindow.currentTemplate() ? rootWindow.currentTemplate().source : "DPsim C++ case")
									color: rootWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideRight
								}
							}
							Item { Layout.fillWidth: true }
							ToolButton {
								visible: !rootWindow.rightPanelExpanded
								text: "‹"; font.pixelSize: 20; padding: 2
								Accessible.name: "Show properties panel"
								ToolTip.text: "Show properties panel"; ToolTip.visible: hovered
								onClicked: rootWindow.rightPanelExpanded = true
							}
							Button {
								objectName: "canvasAutoLayoutButton"
								visible: !rootWindow.isEmtCanvas()
								text: guiController.layouting ? (rootWindow.compact ? "…" : "Arranging…") : (rootWindow.compact ? "Auto" : "Auto layout")
								enabled: !guiController.layouting && (!guiController.running || !rootWindow.isGenericCxxExample())
								onClicked: rootWindow.performAutoLayout()
								ToolTip.text: "Arrange buses and connected blocks"
								ToolTip.visible: hovered
							}
							TextField {
								id: componentSearchField
								objectName: "componentSearchField"
								visible: !rootWindow.isEmtCanvas() && !rootWindow.isGenericCxxExample()
								Layout.preferredWidth: rootWindow.compact ? 105 : 160
								placeholderText: "Find bus or component"
								Accessible.name: "Find a bus or component"
								font.pixelSize: 11
								onAccepted: {
									rootWindow.findCanvasComponent(text)
								}
							}
							Button { objectName: "canvasZoomOutButton"; text: "−"; onClicked: rootWindow.zoomCanvas(1 / 1.2); ToolTip.text: "Zoom out · " + zoomCanvasOutShortcutHint.nativeText; ToolTip.visible: hovered }
							Label { text: Math.round(networkCanvas.scaleFactor * 100) + "%"; color: rootWindow.colorMuted; font.pixelSize: 10 }
							Button { objectName: "canvasZoomInButton"; text: "+"; onClicked: rootWindow.zoomCanvas(1.2); ToolTip.text: "Zoom in · " + zoomCanvasInShortcutHint.nativeText; ToolTip.visible: hovered }
						}
						Rectangle {
							id: diagram
							Layout.fillWidth: true; Layout.fillHeight: true; radius: 10
							color: rootWindow.colorPanel; border.color: rootWindow.colorLine
							property real scaleFactor: 0.9
				property int overviewBusCount: rootWindow.diagramBuses().length
				property int overviewColumns: Math.max(1, Math.ceil(Math.sqrt(overviewBusCount)))
				property int overviewRows: Math.max(1, Math.ceil(overviewBusCount / overviewColumns))
				property real layoutWidth: rootWindow.largeNetworkView() ? Math.max(canvasViewport.width, overviewColumns * 520, rootWindow.networkConfiguration.diagramCanvasWidth || 0, (rootWindow.networkConfiguration.genericTopology || {}).canvasWidth || 0) : Math.max(1600, canvasViewport.width, rootWindow.networkConfiguration.diagramCanvasWidth || 0, (rootWindow.networkConfiguration.genericTopology || {}).canvasWidth || 0)
				property real layoutHeight: rootWindow.largeNetworkView() ? Math.max(canvasViewport.height, overviewRows * 360, rootWindow.networkConfiguration.diagramCanvasHeight || 0, (rootWindow.networkConfiguration.genericTopology || {}).canvasHeight || 0) : Math.max(900, canvasViewport.height, rootWindow.networkConfiguration.diagramCanvasHeight || 0, (rootWindow.networkConfiguration.genericTopology || {}).canvasHeight || 0)
				Component.onCompleted: {
					if (rootWindow.largeNetworkView()) scaleFactor = 0.3
					if (!rootWindow.isEmtCanvas() && guiController.projectPath.length === 0)
						rootWindow.requestTopologyLayout()
				}
							Flickable {
								id: canvasViewport
				objectName: "canvasViewport"
								anchors.fill: parent; anchors.margins: 12
								clip: true
								boundsBehavior: Flickable.StopAtBounds
								flickableDirection: Flickable.HorizontalAndVerticalFlick
								onMovementStarted: rootWindow.cancelCanvasAutoFit()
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
						property bool viewportTiled: rootWindow.largeNetworkView()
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
											ctx.strokeStyle = rootWindow.dark ? "#273442" : "#dedcd5"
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
				property int overviewBusCount: rootWindow.largeNetworkView() ? rootWindow.diagramBuses().length : 0
				property int overviewComponentCount: rootWindow.largeNetworkView() ? rootWindow.componentBlocks().length : 0
							property real sceneWidth: canvasScene.width
							property real sceneHeight: canvasScene.height
							property bool viewportTiled: rootWindow.largeNetworkView()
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
									if (rootWindow.largeNetworkView()) {
										var cfg = rootWindow.networkConfiguration
									var buses = rootWindow.applyDragPreview(cfg.buses || [], "bus"), points = {}
									var blocks = rootWindow.applyDragPreview(rootWindow.componentBlocks(), "component"), centers = {}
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
						function drawConnection(block, busId, terminal) {
											var busPoint = points[busId], componentPoint = centers[block.id]
											if (!busPoint || !componentPoint) return
									if (stressPaintStart) stressConnectionCount++
							var color = block.kind === "transformer" || block.kind === "source"
								? (rootWindow.dark ? "#6398d7" : "#467fc2")
								: (rootWindow.dark ? "#3d9f91" : "#188b7c")
				// One-terminal assets can switch between horizontal and vertical
				// artwork as the bus moves, so their short connections are rebuilt
				// from the live ports instead of a layout-time route.
				var route = rootWindow.isOneTerminalBlock(block) ? null : rootWindow.routeForPaint(block, busId, routes)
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
				} else {
					var glyphScale = rootWindow.canvasGlyphScale()
					if (rootWindow.isIecSymbolStyle()) {
						var bus = rootWindow.findBus(busId)
						var side = rootWindow.busPortSide(bus, block.x, block.y)
						var offset = rootWindow.busPortOffset(bus, side, glyphScale)
						start = {x: busPoint.x + offset.x, y: busPoint.y + offset.y}
						end = rootWindow.componentPortPosition(block, terminal, glyphScale)
					} else {
					start = rectangleEdge(busPoint, componentPoint, 56, 26)
					end = rectangleEdge(componentPoint, busPoint, 43, 20)
				}
				}
										ctx.beginPath(); ctx.moveTo(start.x, start.y)
										if (hasRoute) {
											for (var ri = 1; ri < route.length - 1; ri++)
												ctx.lineTo(route[ri].x * sceneWidth, route[ri].y * sceneHeight)
								} else if (rootWindow.isIecSymbolStyle()) {
									// Follow the rotated symbol axis with a single local elbow.
									var side = rootWindow.componentPortSide(block, terminal)
									if (side === 0 || side === 1) ctx.lineTo(start.x, end.y)
									else ctx.lineTo(end.x, start.y)
								} else {
									var midX = (start.x + end.x) / 2
									ctx.lineTo(midX, start.y); ctx.lineTo(midX, end.y)
								}
										ctx.lineTo(end.x, end.y); ctx.strokeStyle = color
										ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor); ctx.setLineDash(block.kind === "transformer" ? [6 / Math.max(0.01, diagram.scaleFactor), 4 / Math.max(0.01, diagram.scaleFactor)] : []); ctx.stroke(); ctx.setLineDash([])
										}
										for (var wi = 0; wi < blocks.length; wi++) {
											var wiredBlock = blocks[wi]
											if (wiredBlock.from && wiredBlock.to) {
								drawConnection(wiredBlock, wiredBlock.from, 0)
								drawConnection(wiredBlock, wiredBlock.to, 1)
							} else if (wiredBlock.bus) drawConnection(wiredBlock, wiredBlock.bus, 0)
										}
						if (stressPaintStart) {
							stressPhases.connectionsMs = Date.now() - stressPhaseStart
							stressPhaseStart = Date.now()
						}
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ci2 = 0; ci2 < blocks.length; ci2++) {
											var component = blocks[ci2], componentCenter = centers[component.id]
											if (!componentCenter) continue
											var componentWidth = 86, componentHeight = 40
											var componentColor = component.kind === "source" || component.kind === "transformer"
												? (rootWindow.dark ? "#6398d7" : "#467fc2")
												: (rootWindow.dark ? "#3d9f91" : "#188b7c")
											if (rootWindow.isIecSymbolStyle() && diagram.scaleFactor < 0.08) {
												ctx.beginPath()
												ctx.arc(componentCenter.x, componentCenter.y, 2.5 / Math.max(0.02, diagram.scaleFactor), 0, Math.PI * 2)
												ctx.fillStyle = componentColor; ctx.fill()
												continue
											}
							if (!rootWindow.isIecSymbolStyle()) {
								roundedRect(componentCenter.x - componentWidth / 2, componentCenter.y - componentHeight / 2, componentWidth, componentHeight, 5)
								ctx.fillStyle = component.kind === "source" ? rootWindow.colorAccentSoft : rootWindow.colorRaised; ctx.fill()
								ctx.lineWidth = component.id === rootWindow.selectedComponentId ? 3 : 1.5
								ctx.strokeStyle = component.id === rootWindow.selectedComponentId ? rootWindow.colorWarning : componentColor; ctx.stroke()
							}
											var componentLabel = component.title || component.id
											if (componentLabel === "PiLine") componentLabel = "Line " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "Transformer") componentLabel = "Transformer " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "PQ Load") componentLabel = "Load " + (component.id.match(/\d+$/) || [""])[0]
											else if (componentLabel === "Generator") componentLabel = "Generator " + (component.id.match(/\d+$/) || [""])[0]
							if (!rootWindow.isIecSymbolStyle()) {
								ctx.fillStyle = rootWindow.colorText; ctx.font = "13px sans-serif"; ctx.fillText(componentLabel, componentCenter.x, componentCenter.y, componentWidth - 8)
							}
										}
						if (stressPaintStart) {
							stressPhases.componentsMs = Date.now() - stressPhaseStart
							stressPhaseStart = Date.now()
						}
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ni = 0; ni < buses.length; ni++) {
											var node = buses[ni], point = points[node.id]
											var busWidth = 112, busHeight = 52
												if (rootWindow.isIecSymbolStyle() && diagram.scaleFactor < 0.08) {
													var busHalfLength = Math.max(50, Number(node.busbarLength || 100)) / 2
													ctx.beginPath()
														if (rootWindow.busRotationSteps(node) % 2) {
														ctx.moveTo(point.x, point.y - busHalfLength); ctx.lineTo(point.x, point.y + busHalfLength)
													} else {
														ctx.moveTo(point.x - busHalfLength, point.y); ctx.lineTo(point.x + busHalfLength, point.y)
													}
													ctx.strokeStyle = node.id === rootWindow.selectedBusId ? rootWindow.colorAccent : rootWindow.colorBlue
													ctx.lineWidth = 2 / Math.max(0.02, diagram.scaleFactor); ctx.stroke()
													continue
												}
							if (!rootWindow.isIecSymbolStyle()) {
								roundedRect(point.x - busWidth / 2, point.y - busHeight / 2, busWidth, busHeight, 6)
								ctx.fillStyle = node.id === rootWindow.selectedBusId ? rootWindow.colorAccentSoft : rootWindow.colorPanel; ctx.fill()
								ctx.lineWidth = 2; ctx.strokeStyle = node.id === rootWindow.selectedBusId ? rootWindow.colorAccent : rootWindow.colorBlue; ctx.stroke()
								ctx.fillStyle = rootWindow.colorText; ctx.font = "17px sans-serif"; ctx.fillText(node.name || node.id, point.x, point.y, busWidth - 8)
							}
										}
									ctx.fillStyle = rootWindow.colorMuted; ctx.font = "10px sans-serif"; ctx.textAlign = "left"; ctx.fillText("Large network · click a bus to inspect", viewOriginX + 10, viewOriginY + 14)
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
									var busesForPaint = rootWindow.applyDragPreview(rootWindow.diagramBuses(), "bus")
									var blocksForPaint = rootWindow.applyDragPreview(rootWindow.componentBlocks(), "component")
			var genericTopology = rootWindow.networkConfiguration.genericTopology || {}
								var routesForPaint = rootWindow.isGenericCxxExample() ? (genericTopology.routes || {}) : (rootWindow.networkConfiguration.diagramRoutes || {})
									function busPort(busId, nearX, nearY, explicitPort) {
										for (var bi = 0; bi < busesForPaint.length; bi++) {
											var bus = busesForPaint[bi]
											if (bus.id === busId) {
				if (rootWindow.isIecSymbolStyle())
									var portSide = explicitPort
									var allowedSides = rootWindow.busPortIndices(bus)
									if (allowedSides.indexOf(portSide) < 0)
										portSide = rootWindow.busPortSide(bus, nearX, nearY)
								var offset = rootWindow.busPortOffset(bus, portSide, rootWindow.canvasGlyphScale())
								return {x: bus.x * sceneWidth + offset.x, y: bus.y * sceneHeight + offset.y, side: portSide}
												var port = explicitPort
												if (port === undefined || port < 0 || port > 3) {
													port = rootWindow.busPortSide(bus, nearX, nearY)
												}
							if (port === 0) return {x:bus.x * sceneWidth - 32, y:bus.y * sceneHeight}
							if (port === 1) return {x:bus.x * sceneWidth + 32, y:bus.y * sceneHeight}
							if (port === 2) return {x:bus.x * sceneWidth, y:bus.y * sceneHeight - 17}
							return {x:bus.x * sceneWidth, y:bus.y * sceneHeight + 17}
											}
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
							if (rootWindow.isIecSymbolStyle() && bus && route.length > 2) {
								var firstRoutePoint = {x:route[1].x * sceneWidth, y:route[1].y * sceneHeight}
								var busBend = rootWindow.busConnectionBend(bus, a, firstRoutePoint)
								ctx.lineTo(busBend.x, busBend.y)
								ctx.lineTo(firstRoutePoint.x, firstRoutePoint.y)
								routeIndex = 2
							}
							for (var ri = routeIndex; ri < route.length - 1; ri++)
								ctx.lineTo(route[ri].x * sceneWidth, route[ri].y * sceneHeight)
						} else {
							var dx = b.x - a.x, dy = b.y - a.y
							if (rootWindow.isIecSymbolStyle() && bus) {
								var bend = rootWindow.busConnectionBend(bus, a, b)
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
						var offset = rootWindow.componentPortOffset(block, terminal, rootWindow.canvasGlyphScale())
									return {x:block.x * sceneWidth + offset.x, y:block.y * sceneHeight + offset.y}
									}
									ctx.setLineDash([]); ctx.lineWidth = 1.5 / Math.max(0.01, diagram.scaleFactor)
									for (var wi = 0; wi < blocksForPaint.length; wi++) {
									var block = blocksForPaint[wi], cx = block.x * sceneWidth, cy = block.y * sceneHeight
										if (rootWindow.isOneTerminalBlock(block)) {
											var endpoint = componentPort(block, 0)
											var busSide = block.busPort === undefined || block.busPort < 0 ? rootWindow.onePortBusSide(block) : block.busPort
							cable(busPort(block.bus, block.x, block.y, busSide), endpoint, block.kind === "source" ? (rootWindow.dark ? "#7eb8ff" : "#286bb4") : (rootWindow.dark ? "#54c8b0" : "#087e70"), rootWindow.routeForPaint(block, block.bus, routesForPaint), rootWindow.findBus(block.bus), block, 0)
										}
										else {
											var color = block.kind === "transformer" ? (rootWindow.dark ? "#7eb8ff" : "#286bb4") : (rootWindow.dark ? "#54c8b0" : "#087e70")
							cable(busPort(block.from, block.x, block.y, block.fromBusPort), componentPort(block, 0), color, rootWindow.routeForPaint(block, block.from, routesForPaint), rootWindow.findBus(block.from), block, 0)
							cable(busPort(block.to, block.x, block.y, block.toBusPort), componentPort(block, 1), color, rootWindow.routeForPaint(block, block.to, routesForPaint), rootWindow.findBus(block.to), block, 1)
												if (block.emt3 && block.connections) {
													for (var terminal = 2; terminal < block.connections.length; terminal++)
														cable(busPort(block.connections[terminal], block.x, block.y), componentPort(block, terminal), color, null, rootWindow.findBus(block.connections[terminal]))
												}
										}
									}
								}
							Repeater {
								model: rootWindow.largeNetworkView() && rootWindow.isIecSymbolStyle() ? rootWindow.networkConfiguration.buses || [] : []
								z: 3.2
								delegate: Loader {
					objectName: "overviewBus-" + bus.id
									property var bus: modelData
						property real glyphScale: rootWindow.canvasGlyphScale() * networkCanvas.scaleFactor
					// The repeater covers the whole network, while only a small slice
					// is visible at the initial zoom. Avoid loading every SVG at once.
					active: networkCanvas.scaleFactor >= 0.08 && x + width >= 0 && y + height >= 0 && x <= canvasViewport.width && y <= canvasViewport.height
					asynchronous: true
						width: rootWindow.busGlyphWidth(bus) * glyphScale
						height: rootWindow.busGlyphHeight(bus) * glyphScale
						x: (bus.x * networkCanvas.sceneWidth - networkCanvas.viewOriginX) * networkCanvas.scaleFactor - width / 2
						y: (bus.y * networkCanvas.sceneHeight - networkCanvas.viewOriginY) * networkCanvas.scaleFactor - height / 2
									sourceComponent: Component {
										Item {
											anchors.fill: parent
											property var bus: parent.bus
											property real glyphScale: parent.glyphScale
						SymbolImage { anchors.centerIn: parent; width: rootWindow.busGlyphWidth(bus) * parent.glyphScale; height: rootWindow.busGlyphHeight(bus) * parent.glyphScale; source: rootWindow.busSymbolUrl(bus); tint: rootWindow.componentSymbolTint("bus") }
										Label { anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; visible: !rootWindow.largeNetworkView() || networkCanvas.scaleFactor >= 0.08; text: bus.name || bus.id; color: rootWindow.colorText; font.pixelSize: rootWindow.largeNetworkView() ? Math.max(9, 12 * rootWindow.canvasFontScale) : 12 * rootWindow.canvasFontScale * parent.glyphScale; font.weight: Font.DemiBold }
										}
									}
								}
							}
							Repeater {
								model: rootWindow.largeNetworkView() && rootWindow.isIecSymbolStyle() ? rootWindow.componentBlocks() : []
								z: 3.3
								delegate: Loader {
					objectName: "overviewComponent-" + block.id
									property var block: modelData
						property real glyphScale: rootWindow.canvasGlyphScale() * networkCanvas.scaleFactor
					// Keep off-screen equipment delegates dormant until the user pans
					// them into view. This is especially important for IEEE118 imports.
					active: networkCanvas.scaleFactor >= 0.08 && x + width >= 0 && y + height >= 0 && x <= canvasViewport.width && y <= canvasViewport.height
					asynchronous: true
									width: rootWindow.componentGlyphWidth(block) * glyphScale
									height: rootWindow.componentGlyphHeight(block) * glyphScale
						x: (block.x * networkCanvas.sceneWidth - networkCanvas.viewOriginX) * networkCanvas.scaleFactor - width / 2
						y: (block.y * networkCanvas.sceneHeight - networkCanvas.viewOriginY) * networkCanvas.scaleFactor - height / 2
									sourceComponent: Component {
										Item {
											anchors.fill: parent
											property var block: parent.block
											property real glyphScale: parent.glyphScale
										SymbolImage { anchors.centerIn: parent; width: rootWindow.componentSymbolImageWidth(block) * rootWindow.blockSizeScale * parent.glyphScale; height: rootWindow.componentSymbolImageHeight(block) * rootWindow.blockSizeScale * parent.glyphScale; source: rootWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block); tint: rootWindow.componentSymbolTint(block.kind, block.title, block.symbolKind); symbolRotation: rootWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind) ? 0 : (block.rotationDeg || 0) }
											Repeater {
												model: rootWindow.isOneTerminalBlock(block) ? 1 : 2
												delegate: Rectangle {
													property var offset: rootWindow.componentPortOffset(block, index, rootWindow.canvasGlyphScale())
													width: Math.max(2, 7 * parent.glyphScale); height: width; radius: width / 2
													x: parent.width / 2 + offset.x * networkCanvas.scaleFactor - width / 2
													y: parent.height / 2 + offset.y * networkCanvas.scaleFactor - height / 2
													color: block.kind === "transformer" || block.kind === "source" ? rootWindow.colorBlue : rootWindow.colorAccent
												}
											}
						Label {
							property bool verticalPorts: rootWindow.componentHasVerticalPorts(block)
							x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
							y: verticalPorts ? (parent.height - height) / 2 : parent.height
							visible: !rootWindow.largeNetworkView() || networkCanvas.scaleFactor >= 0.08
							text: block.title || block.id; color: rootWindow.colorText
							font.pixelSize: rootWindow.largeNetworkView() ? Math.max(9, 11 * rootWindow.canvasFontScale) : 11 * rootWindow.canvasFontScale * parent.glyphScale
							font.weight: Font.DemiBold; elide: Text.ElideRight
							width: Math.max(parent.width, rootWindow.largeNetworkView() ? 88 : 88 * parent.glyphScale)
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
								visible: rootWindow.isGenericCxxExample() && rootWindow.diagramBuses().length === 0
								color: rootWindow.colorCanvas
								Column {
									anchors.centerIn: parent; width: Math.min(parent.width - 80, 520); spacing: 10
									Label { width: parent.width; text: "Run this C++ example to render its topology"; color: rootWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
									Label { width: parent.width; text: "The GUI will draw its buses, component blocks and connections natively. Examples without a SystemTopology will show no network."; color: rootWindow.colorMuted; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
								}
							}
							Rectangle {
								x: networkCanvas.x; y: networkCanvas.y
								width: networkCanvas.width; height: networkCanvas.height
								z: 7
								visible: rootWindow.isCppReadonly()
								color: rootWindow.colorCanvas
								ColumnLayout {
									anchors.fill: parent; anchors.margins: 18; spacing: 8
									Label {
										Layout.fillWidth: true
										text: (rootWindow.networkConfiguration.demoName || "DPsim C++ source") + " · read-only"
										color: rootWindow.colorText; font.pixelSize: 14; font.weight: Font.DemiBold
									}
									Label {
										Layout.fillWidth: true
										text: rootWindow.networkConfiguration.cppSourcePath || ""
										color: rootWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideMiddle
									}
									ScrollView {
										Layout.fillWidth: true; Layout.fillHeight: true; clip: true
										TextArea {
											objectName: "readOnlyCppSourceView"
											text: rootWindow.networkConfiguration.cppSourceText || ""
											readOnly: true; selectByMouse: true; wrapMode: TextEdit.NoWrap
											font.family: "monospace"; font.pixelSize: 11; color: rootWindow.colorText
										}
									}
								}
							}
								Connections {
									target: rootWindow
									function onDarkChanged() { gridCanvas.requestPaint(); networkCanvas.requestPaint() }
								}
								Connections {
									target: guiController
									function onCanvasAppearanceChanged() { networkCanvas.requestPaint() }
								function onConfigurationChanged() {
									rootWindow.networkConfiguration = guiController.configuration
					rootWindow.refreshParameterTableData()
									networkCanvas.requestPaint()
									if (rootWindow.selectedComponentId && !rootWindow.isGenericCxxExample() && !rootWindow.selectedComponentData()) {
										rootWindow.selectedComponentId = ""
										rootWindow.selectedComponentKind = ""
									}
								}
									function onTemplateChanged() {
										rootWindow.selectedComponentId = ""
										rootWindow.selectedComponentKind = ""
										rootWindow.pendingWire = null
										if (rootWindow.isCppReadonly()) {
											rootWindow.selectedBusId = ""
											rootWindow.selectedName = rootWindow.networkConfiguration.demoName || "DPsim C++ source"
											networkCanvas.requestPaint()
											return
										}
										if (rootWindow.isGenericCxxExample()) {
											rootWindow.selectedBusId = ""
											rootWindow.selectedName = rootWindow.currentTemplate().name
											networkCanvas.requestPaint()
											return
										}
											if (Number(rootWindow.networkConfiguration.diagramCanvasWidth || 0) > 0 &&
												Number(rootWindow.networkConfiguration.diagramCanvasHeight || 0) > 0)
												rootWindow.applyCanvasViewFit()
											else diagram.scaleFactor = rootWindow.largeNetworkView() ? 0.3 : 0.9
									Qt.callLater(function() { canvasViewport.contentX = 0; canvasViewport.contentY = 0 })
										var availableBuses = rootWindow.networkConfiguration.buses || []
										if (guiController.templateId === "ieee9-pf") rootWindow.selectNode("BUS5", "Bus 5")
										else if (availableBuses.length > 0) rootWindow.selectNode(availableBuses[0].id, availableBuses[0].name)
					Qt.callLater(function() {
						if (!rootWindow.isEmtCanvas() && !rootWindow.isGenericCxxExample() && guiController.projectPath.length === 0)
							rootWindow.requestTopologyLayout()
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
									rootWindow.openCanvasContextMenu(this, mouse.x, mouse.y)
								}
								}
								Repeater {
								objectName: "networkBusRepeater"
								model: rootWindow.largeNetworkView() ? [] : rootWindow.diagramBuses()
									z: 2
									delegate: Item {
										id: nodeDelegate
						objectName: "networkBus-" + bus.id
										property var bus: modelData
										property bool isSelected: rootWindow.selectedBusId === bus.id
						width: rootWindow.busGlyphWidth(bus); height: rootWindow.busGlyphHeight(bus)
							x: networkCanvas.x + bus.x * networkCanvas.sceneWidth - width/2
							y: networkCanvas.y + bus.y * networkCanvas.sceneHeight - height/2
										onXChanged: busMouseArea.updateWirePreview()
										onYChanged: busMouseArea.updateWirePreview()
										Rectangle {
										anchors.centerIn: parent; width: 64 * rootWindow.blockSizeScale; height: 34 * rootWindow.blockSizeScale; radius: 6
									visible: !rootWindow.isIecSymbolStyle()
											color: nodeDelegate.isSelected ? rootWindow.colorAccentSoft : rootWindow.colorPanel
											border.width: rootWindow.hasValidationIssue(bus.id) ? 3 : 2; border.color: rootWindow.hasValidationIssue(bus.id) ? rootWindow.colorWarning : (nodeDelegate.isSelected ? rootWindow.colorAccent : rootWindow.colorBlue)
											Label {
												objectName: "networkBusLabel-" + bus.id
												visible: !rootWindow.isIecSymbolStyle()
												anchors.fill: parent; leftPadding: 13
												z: 2
												text: bus.name || bus.id
												color: rootWindow.colorText
												font.pixelSize: 10 * rootWindow.canvasFontScale; font.weight: Font.DemiBold
												horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
											}
										SymbolImage { visible: !rootWindow.isIecSymbolStyle(); anchors.left: parent.left; anchors.leftMargin: 5; anchors.verticalCenter: parent.verticalCenter; width: 8; height: 22; source: rootWindow.componentSymbolUrl("bus"); tint: rootWindow.componentSymbolTint("bus") }
										}
										SymbolImage {
										visible: rootWindow.isIecSymbolStyle()
										anchors.centerIn: parent; width: 100 * rootWindow.blockSizeScale; height: 100 * rootWindow.blockSizeScale
										source: rootWindow.busSymbolUrl(bus); tint: rootWindow.componentSymbolTint("bus")
								}
									Label {
									visible: rootWindow.isIecSymbolStyle()
									anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top
									width: parent.width; elide: Text.ElideRight
									text: bus.name || bus.id; color: rootWindow.colorText
									font.pixelSize: 9 * rootWindow.canvasFontScale; font.weight: Font.DemiBold
									horizontalAlignment: Text.AlignHCenter
								}
						Repeater {
							model: rootWindow.busPortIndices(bus)
							delegate: Rectangle {
								property int portIndex: modelData
								width: 8; height: 8; radius: 4
									x: rootWindow.busPortMarkerX(bus, portIndex, parent.width) - width / 2
									y: rootWindow.busPortMarkerY(bus, portIndex, parent.height) - height / 2
								color: rootWindow.colorBlue; border.color: rootWindow.colorPanel; z: 4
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
								rootWindow.dragCommitInProgress = false
								pressDelegateX = nodeDelegate.x
								pressDelegateY = nodeDelegate.y
							}
													cursorShape: Qt.OpenHandCursor
												drag.target: nodeDelegate
												drag.smoothed: false
												function updateWirePreview() {
												if (pressed && !rootWindow.dragCommitInProgress) {
													var position = rootWindow.normalizedCanvasCenter(nodeDelegate)
													rootWindow.previewDraggedBlock("bus", bus.id, position.x, position.y)
												}
											}
							drag.minimumX: -nodeDelegate.width / 2
							drag.maximumX: networkCanvas.sceneWidth - nodeDelegate.width / 2
							drag.minimumY: -nodeDelegate.height / 2
							drag.maximumY: networkCanvas.sceneHeight - nodeDelegate.height / 2
												onPositionChanged: updateWirePreview()
											onReleased: {
											rootWindow.dragCommitInProgress = true
											rootWindow.finishDraggedBlock()
												if (Math.abs(nodeDelegate.x - pressDelegateX) > 2.0 || Math.abs(nodeDelegate.y - pressDelegateY) > 2.0) {
								var position = rootWindow.normalizedCanvasCenter(nodeDelegate)
													guiController.moveBus(bus.id, position.x, position.y)
													}
											}
											onCanceled: rootWindow.finishDraggedBlock()
									onClicked: function(mouse) {
											if (mouse.button === Qt.RightButton) {
												rootWindow.openBusContextMenu(bus.id, bus.name, busMouseArea, mouse.x, mouse.y)
											} else {
												var port = rootWindow.nearestBusPort(bus, mouse.x, mouse.y, nodeDelegate.width, nodeDelegate.height)
												if (port >= 0) {
													if (rootWindow.pendingWire && rootWindow.pendingWire.kind !== "bus") rootWindow.connectPending(bus.id, port)
													else rootWindow.startBusWire(bus.id, port)
												} else rootWindow.selectNode(bus.id, bus.name)
											}
										}
										ToolTip.text: rootWindow.pendingWire ? "Connect here" : bus.name + " · drag to rearrange · right-click to remove added buses"; ToolTip.visible: containsMouse
										}
										Repeater {
							model: rootWindow.busPortIndices(bus)
											delegate: MouseArea {
												property int portIndex: modelData
						width: 24; height: 24; cursorShape: Qt.CrossCursor; z: 10
						x: rootWindow.busPortMarkerX(bus, portIndex, parent.width) - width / 2
						y: rootWindow.busPortMarkerY(bus, portIndex, parent.height) - height / 2
												onClicked: {
													if (rootWindow.pendingWire && rootWindow.pendingWire.kind !== "bus") rootWindow.connectPending(bus.id, portIndex)
													else rootWindow.startBusWire(bus.id, portIndex)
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
								model: rootWindow.largeNetworkView() ? [] : rootWindow.componentBlocks()
									z: 3
								delegate: Item {
									id: componentDelegate
					objectName: "networkComponent-" + block.id
									property var block: modelData
					width: rootWindow.componentGlyphWidth(block); height: rootWindow.componentGlyphHeight(block)
							x: networkCanvas.x + block.x * networkCanvas.sceneWidth - width / 2
							y: networkCanvas.y + block.y * networkCanvas.sceneHeight - height / 2
									onXChanged: componentMouseArea.updateWirePreview()
									onYChanged: componentMouseArea.updateWirePreview()
										Rectangle {
											visible: !rootWindow.isIecSymbolStyle()
											objectName: "legacyComponentCard-" + block.id
										anchors.centerIn: parent
										width: rootWindow.isIecSymbolStyle() ? parent.width : 76 * rootWindow.blockSizeScale
										height: rootWindow.isIecSymbolStyle() ? parent.height : 38 * rootWindow.blockSizeScale
										radius: 7
										rotation: rootWindow.isIecSymbolStyle() ? 0 : (block.rotationDeg || 0)
										color: rootWindow.pendingWire && rootWindow.pendingWire.id === block.id ? rootWindow.colorAccentSoft : (rootWindow.selectedComponentId === block.id ? rootWindow.colorAccentSoft : (block.kind === "source" ? rootWindow.colorAccentSoft : rootWindow.colorRaised))
										border.width: rootWindow.hasValidationIssue(block.id) ? 3 : 2; border.color: rootWindow.hasValidationIssue(block.id) || rootWindow.selectedComponentId === block.id ? rootWindow.colorWarning : (block.kind === "transformer" ? rootWindow.colorBlue : (block.kind === "source" ? rootWindow.colorBlue : rootWindow.colorAccent))
										Column {
										anchors.centerIn: parent; spacing: 0
										SymbolImage { anchors.horizontalCenter: parent.horizontalCenter; width: 25 * rootWindow.blockSizeScale; height: 16 * rootWindow.blockSizeScale; source: rootWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind); tint: rootWindow.componentSymbolTint(block.kind, block.title, block.symbolKind) }
										Label { anchors.horizontalCenter: parent.horizontalCenter; text: block.title; color: rootWindow.colorText; font.pixelSize: 9 * rootWindow.canvasFontScale; font.weight: Font.DemiBold; elide: Text.ElideRight; width: 72 * rootWindow.blockSizeScale; horizontalAlignment: Text.AlignHCenter }
										Label { width: 72 * rootWindow.blockSizeScale; anchors.horizontalCenter: parent.horizontalCenter; text: block.generic ? block.id : (rootWindow.isOneTerminalBlock(block) ? (block.bus || "connect") : (block.from && block.to ? block.from + " ↔ " + block.to : "connect ports")); color: rootWindow.colorMuted; font.pixelSize: 7 * rootWindow.canvasFontScale; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter }
										}
									}
										SymbolImage {
										visible: rootWindow.isIecSymbolStyle()
										anchors.centerIn: parent; width: rootWindow.componentSymbolImageWidth(block) * rootWindow.blockSizeScale; height: rootWindow.componentSymbolImageHeight(block) * rootWindow.blockSizeScale
										source: rootWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block); tint: rootWindow.componentSymbolTint(block.kind, block.title, block.symbolKind)
										symbolRotation: rootWindow.usesOrientedSymbolAsset(block.kind, block.title, block.symbolKind) ? 0 : (block.rotationDeg || 0)
									}
									Label {
										visible: rootWindow.isIecSymbolStyle()
						property bool verticalPorts: rootWindow.componentHasVerticalPorts(block)
						x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
						y: verticalPorts ? (parent.height - height) / 2 : parent.height
										text: block.title || block.id; color: rootWindow.colorText
										font.pixelSize: 8 * rootWindow.canvasFontScale; font.weight: Font.DemiBold
									elide: Text.ElideRight; width: rootWindow.componentLabelWidth(block); horizontalAlignment: Text.AlignHCenter
									}
										Repeater {
										model: rootWindow.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
										delegate: Item {
							objectName: "networkComponentPort-" + block.id + "-" + index
											property int terminal: index
											property var portOffset: rootWindow.componentPortOffset(block, terminal)
											width: 28; height: 28
											x: parent.width / 2 + portOffset.x - width / 2
											y: parent.height / 2 + portOffset.y - height / 2
											z: 5
											Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: block.kind === "transformer" || block.kind === "source" ? rootWindow.colorBlue : rootWindow.colorAccent }
											MouseArea {
								objectName: "networkComponentPortHitArea-" + block.id + "-" + terminal
								anchors.fill: parent; visible: !block.locked; z: 10
												cursorShape: Qt.CrossCursor
												onClicked: rootWindow.handleComponentPort(block, terminal)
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
							rootWindow.dragCommitInProgress = false
							pressDelegateX = componentDelegate.x
							pressDelegateY = componentDelegate.y
						}
						drag.target: componentDelegate
										drag.smoothed: false
										function updateWirePreview() {
												if (pressed && !rootWindow.dragCommitInProgress) {
													var position = rootWindow.normalizedCanvasCenter(componentDelegate)
													rootWindow.previewDraggedBlock("component", block.id, position.x, position.y)
												}
											}
										drag.minimumX: -componentDelegate.width / 2
									drag.maximumX: networkCanvas.sceneWidth - componentDelegate.width / 2
										drag.minimumY: -componentDelegate.height / 2
									drag.maximumY: networkCanvas.sceneHeight - componentDelegate.height / 2
										onPositionChanged: updateWirePreview()
										onReleased: {
										rootWindow.dragCommitInProgress = true
										rootWindow.finishDraggedBlock()
												if (Math.abs(componentDelegate.x - pressDelegateX) > 2.0 || Math.abs(componentDelegate.y - pressDelegateY) > 2.0) {
								var position = rootWindow.normalizedCanvasCenter(componentDelegate)
													guiController.moveComponent(block.kind, block.id, position.x, position.y)
													}
										}
										onCanceled: rootWindow.finishDraggedBlock()
							onClicked: function(mouse) {
							if (mouse.button === Qt.RightButton)
								rootWindow.openComponentContextMenu(block, componentMouseArea, mouse.x, mouse.y)
							else if (mouse.button === Qt.LeftButton) {
												var port = rootWindow.nearestComponentPort(block, mouse.x, mouse.y)
												if (port >= 0) rootWindow.handleComponentPort(block, port)
												else rootWindow.selectComponent(block)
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
								visible: rootWindow.largeNetworkView(); z: 4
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
						? rootWindow.largeNetworkMovableAt(mouse.x, mouse.y) : null
					var pointer = rootWindow.largeNetworkScenePoint(mouse.x, mouse.y)
					dragPointerX = pointer.x
					dragPointerY = pointer.y
				}
				onPositionChanged: function(mouse) {
					if (!pressed || !dragTarget) return
					var pointer = rootWindow.largeNetworkScenePoint(mouse.x, mouse.y)
					var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
					if (!dragMoved && dx * dx + dy * dy < 25) return
					dragMoved = true
					var nx = dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)
					var ny = dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)
					rootWindow.previewDraggedBlock(dragTarget.kind, dragTarget.id, nx, ny)
				}
				onReleased: function(mouse) {
					if (dragTarget && dragMoved) {
						var pointer = rootWindow.largeNetworkScenePoint(mouse.x, mouse.y)
						var dx = pointer.x - dragPointerX, dy = pointer.y - dragPointerY
						var nx = Math.max(0, Math.min(1, dragTarget.x + dx / Math.max(1, networkCanvas.sceneWidth)))
						var ny = Math.max(0, Math.min(1, dragTarget.y + dy / Math.max(1, networkCanvas.sceneHeight)))
						if (dragTarget.kind === "component")
							guiController.moveComponent(dragTarget.componentKind, dragTarget.id, nx, ny)
						else guiController.moveBus(dragTarget.id, nx, ny)
						rootWindow.finishDraggedBlock()
						suppressClick = true
					}
					dragTarget = null
				}
				onCanceled: { dragTarget = null; dragMoved = false; rootWindow.finishDraggedBlock() }
								onClicked: function(mouse) {
					if (suppressClick) { suppressClick = false; return }
									if (mouse.button === Qt.RightButton) {
										var block = rootWindow.nearestLargeComponent(mouse.x, mouse.y)
										if (block) rootWindow.openComponentContextMenu(block, this, mouse.x, mouse.y)
										else rootWindow.openCanvasContextMenu(this, mouse.x, mouse.y)
										return
									}
					if (!rootWindow.handleLargeNetworkClick(mouse.x, mouse.y)) {
						var component = rootWindow.nearestLargeComponent(mouse.x, mouse.y)
						if (component) rootWindow.selectComponent(component)
						else rootWindow.selectNearestLargeBus(mouse.x, mouse.y)
					}
								}
							}
							Label { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.rightMargin: 12; anchors.bottomMargin: 8
								text: rootWindow.pendingWire ? "Click a matching port to finish · Esc cancels" : "Connect either direction: component port ↔ bus port"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								}
							}
						}
					}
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

			Window {
				id: networkLibraryWindow
				objectName: "networkLibraryWindow"
				title: "DPsim · Network Library"
				visible: false
				width: Math.min(1120, Screen.width)
				height: Math.min(760, Screen.height)
				minimumWidth: Math.min(780, Screen.width)
				minimumHeight: Math.min(520, Screen.height)
				transientParent: rootWindow
				modality: Qt.NonModal
				color: rootWindow.colorWindow
				onVisibleChanged: if (visible) rootWindow.refreshNetworkLibrary()
				ColumnLayout {
					anchors.fill: parent; anchors.margins: 16; spacing: 12
					RowLayout {
						Layout.fillWidth: true
						ColumnLayout {
							spacing: 2
							Label { text: "Network Library"; color: rootWindow.colorText; font.pixelSize: 21; font.weight: Font.DemiBold }
							Label { text: "Reference cases, saved projects, and imported CGMES networks"; color: rootWindow.colorMuted; font.pixelSize: 11 }
						}
						Item { Layout.fillWidth: true }
						TextField { objectName: "networkLibrarySearch"; Layout.preferredWidth: 250; placeholderText: "Search networks"; text: rootWindow.networkLibrarySearch; onTextEdited: rootWindow.networkLibrarySearch = text }
						ComboBox { objectName: "networkLibraryModeFilter"; model: ["Any mode", "PF", "DP", "EMT"]; currentIndex: model.indexOf(rootWindow.networkLibraryModeFilter); onActivated: rootWindow.networkLibraryModeFilter = currentText }
					}
					RowLayout {
						Layout.fillWidth: true; spacing: 14
						ColumnLayout {
							Layout.preferredWidth: 190; Layout.fillHeight: true; spacing: 6
							Repeater {
								model: ["Examples", "My Networks", "Imported Networks"]
								delegate: Button {
									Layout.fillWidth: true; implicitHeight: 40
									text: modelData
									highlighted: rootWindow.networkLibraryCategory === modelData
									onClicked: rootWindow.networkLibraryCategory = modelData
								}
							}
							Item { Layout.fillHeight: true }
							Button { text: "Open project…"; Layout.fillWidth: true; onClicked: openCaseDialog.open() }
							Button { text: "Import CGMES…"; Layout.fillWidth: true; onClicked: importCimDialog.open() }
						}
						Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: rootWindow.colorLine }
						ColumnLayout {
							Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8
							Label {
								Layout.fillWidth: true; color: rootWindow.colorMuted; wrapMode: Text.WordWrap
								text: rootWindow.networkLibraryCategory === "Examples" ? "Built-in reference and starter networks" : (rootWindow.networkLibraryCategory === "My Networks" ? "Saved .sim projects opened or created on this computer" : "Networks imported from CGMES profiles")
							}
							Label { visible: rootWindow.filteredNetworkLibraryEntries().length === 0; Layout.fillWidth: true; Layout.fillHeight: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; text: rootWindow.networkLibrarySearch.length ? "No networks match this search." : (rootWindow.networkLibraryCategory === "Examples" ? "No example networks are available." : "Saved networks will appear here after you save or open a .sim project."); color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
							ListView {
								objectName: "networkLibraryList"
								Layout.fillWidth: true; Layout.fillHeight: true; spacing: 9; clip: true
								visible: rootWindow.filteredNetworkLibraryEntries().length > 0
								model: rootWindow.filteredNetworkLibraryEntries()
								ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
								delegate: Rectangle {
									objectName: "networkLibraryEntry_" + modelData.category.replace(/[^A-Za-z0-9]/g, "") + "_" + index
									width: ListView.view.width; height: 132; radius: 8; color: rootWindow.colorPanel; border.color: rootWindow.colorLine
									RowLayout {
										anchors.fill: parent; anchors.margins: 10; spacing: 12
										Canvas {
											objectName: "networkLibraryPreview_" + index
											Layout.preferredWidth: 150; Layout.fillHeight: true
											property var networkEntry: modelData
											onPaint: {
												var ctx = getContext("2d"), buses = networkEntry.previewBuses || [], lines = (networkEntry.previewLines || []).concat(networkEntry.previewTransformers || [])
												ctx.clearRect(0, 0, width, height); ctx.strokeStyle = rootWindow.colorLine; ctx.lineWidth = 1.5
												var positions = []
												for (var i = 0; i < buses.length; i++) {
													var bus = buses[i], x = Number(bus.x), y = Number(bus.y)
													if (!isFinite(x) || !isFinite(y) || x < 0 || x > 1 || y < 0 || y > 1) { var angle = 2 * Math.PI * i / Math.max(1, buses.length); x = 0.5 + 0.42 * Math.cos(angle); y = 0.5 + 0.42 * Math.sin(angle) }
													positions.push({id: bus.id, x: 9 + x * (width - 18), y: 9 + y * (height - 18)})
												}
												var edgeCount = 0
												for (var j = 0; j < lines.length; j++) {
													var edge = lines[j], from = edge.from || (edge.connections || [])[0], to = edge.to || (edge.connections || [])[1], a = -1, b = -1
													for (var k = 0; k < positions.length; k++) { if (positions[k].id === from) a = k; if (positions[k].id === to) b = k }
													if (a < 0 || b < 0) continue
													ctx.beginPath(); ctx.moveTo(positions[a].x, positions[a].y); ctx.lineTo(positions[b].x, positions[b].y); ctx.stroke(); edgeCount++
												}
												if (edgeCount === 0 && positions.length > 1) for (var p = 0; p < positions.length - 1; p++) { ctx.beginPath(); ctx.moveTo(positions[p].x, positions[p].y); ctx.lineTo(positions[p + 1].x, positions[p + 1].y); ctx.stroke() }
												ctx.fillStyle = rootWindow.colorAccent
												for (var n = 0; n < positions.length; n++) { ctx.beginPath(); ctx.arc(positions[n].x, positions[n].y, buses.length > 60 ? 2 : 3.2, 0, 2 * Math.PI); ctx.fill() }
											}
											Component.onCompleted: requestPaint()
											Connections { target: rootWindow; function onNetworkLibraryModelChanged() { parent.requestPaint() } }
										}
									ColumnLayout {
										Layout.fillWidth: true; Layout.fillHeight: true; spacing: 5
										RowLayout { Layout.fillWidth: true; Label { Layout.fillWidth: true; text: modelData.name; color: rootWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight } Label { text: modelData.category === "Examples" ? "EXAMPLE" : (modelData.category === "Imported Networks" ? "IMPORTED" : "SAVED"); color: rootWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold } }
										Label { Layout.fillWidth: true; text: modelData.description || ""; color: rootWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideMiddle }
										Label { Layout.fillWidth: true; text: modelData.busCount + " buses · " + modelData.componentCount + " components · available: " + (modelData.availableModes || []).join(" / "); color: rootWindow.colorText; font.pixelSize: 10; elide: Text.ElideRight }
										Label { Layout.fillWidth: true; text: "Validated: " + ((modelData.validatedModes || []).length ? modelData.validatedModes.join(" / ") : "—") + "   Last status: " + (modelData.validationStatus || "Not run"); color: rootWindow.colorMuted; font.pixelSize: 10; elide: Text.ElideRight }
									}
									Button { text: modelData.current ? "Open" : "Open"; enabled: !modelData.current; highlighted: !modelData.current; onClicked: rootWindow.openNetworkLibraryEntry(modelData) }
									}
								}
							}
						}
					}
					RowLayout {
						Layout.fillWidth: true
						Label { Layout.fillWidth: true; text: "Saved projects are indexed locally from .sim files you open or save. Imported networks remain editable and can be saved as portable .sim projects."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap }
						Button { text: "Close"; onClicked: networkLibraryWindow.hide() }
					}
				}
			}

			Component {
				id: parameterTableWindowComponent
				Window {
				objectName: "parameterTableDock"
				title: "DPsim · Parameter Overview"
				visibility: Window.Maximized
				width: Math.min(1600, Screen.width)
				height: Math.min(850, Screen.height)
				minimumWidth: Math.min(900, Screen.width)
				minimumHeight: Math.min(560, Screen.height)
				transientParent: rootWindow
				modality: Qt.NonModal
				onClosing: rootWindow.parameterTableExpanded = false
				color: rootWindow.colorPanel
				Component.onCompleted: rootWindow.parameterTableScrollView = parameterTableScrollView
				Component.onDestruction: {
					if (rootWindow.parameterTableScrollView === parameterTableScrollView)
						rootWindow.parameterTableScrollView = null
				}
				ColumnLayout {
					anchors.fill: parent; anchors.margins: 10; spacing: 6
					RowLayout {
						Label { text: "COMPONENT PARAMETERS"; color: rootWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
						TextField {
							objectName: "parameterTableSearch"
							Layout.preferredWidth: 190; implicitHeight: 30
							placeholderText: "Search components"
							text: rootWindow.parameterTableSearch
						onTextEdited: rootWindow.parameterTableSearch = text
						}
						Item { Layout.fillWidth: true }
						Label { text: rootWindow.selectedParameterTableRows().length + " selected"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						Button {
							objectName: "bulkParameterEditButton"
							text: "Bulk edit…"; enabled: rootWindow.selectedParameterTableRows().length > 0 && !rootWindow.isGenericCxxExample()
							onClicked: { rootWindow.parameterBulkError = ""; parameterBulkDialog.open() }
						}
							ToolButton { text: "×"; Accessible.name: "Close parameter overview"; onClicked: rootWindow.parameterTableExpanded = false }
					}
					TabBar {
						id: parameterTableTabs
						Layout.fillWidth: true
						currentIndex: rootWindow.parameterTableTabIndex
						onCurrentIndexChanged: if (rootWindow.parameterTableTabIndex !== currentIndex) { rootWindow.parameterTableTabIndex = currentIndex; rootWindow.parameterTableSelection = ({}) }
						Repeater {
							model: ["Buses", "Transformers", "Lines", "Loads", "Generators", "Converters", "Switches", "Other"]
							TabButton { text: modelData; font.pixelSize: 10 }
						}
					}
					Label { text: "Rounded for display · hover over a value to see its exact stored value"; color: rootWindow.colorMuted; font.pixelSize: 11 }
						ScrollView {
							id: parameterTableScrollView
						objectName: "parameterTableScrollView"
						Layout.fillWidth: true; Layout.fillHeight: true; clip: true
							contentWidth: availableWidth
						ScrollBar.vertical: ScrollBar { policy: ScrollBar.AlwaysOff }
						ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AlwaysOff }
						ColumnLayout {
								width: parameterTableScrollView.availableWidth; height: parameterTableScrollView.availableHeight; spacing: 0
							Rectangle {
								Layout.fillWidth: true; implicitHeight: 44; color: rootWindow.colorRaised
								RowLayout {
									anchors.fill: parent; spacing: 0
									Item { Layout.preferredWidth: 32 }
									Repeater {
										model: [{key:"name", label:"Name"}, {key:"id", label:"Stable ID"}, {key:"kind", label:"Model"}, {key:"connected", label:"Connected to"}]
										delegate: RowLayout {
											Layout.preferredWidth: rootWindow.parameterTableMetadataWidth(modelData.key); spacing: 0
											Button {
												Layout.fillWidth: true; implicitHeight: 36; flat: true; font.pixelSize: 10
												text: modelData.label + (rootWindow.parameterTableSortKey === modelData.key ? (rootWindow.parameterTableSortAscending ? " ↑" : " ↓") : "")
												onClicked: { if (rootWindow.parameterTableSortKey === modelData.key) rootWindow.parameterTableSortAscending = !rootWindow.parameterTableSortAscending; else { rootWindow.parameterTableSortKey = modelData.key; rootWindow.parameterTableSortAscending = true } }
											}
											Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										}
									}
									Repeater {
										model: rootWindow.parameterTableColumns()
										delegate: RowLayout {
											Layout.preferredWidth: rootWindow.parameterTableNumericColumnWidth(); spacing: 0
											Label {
												objectName: "parameterTableColumnLabel_" + modelData.key
												Layout.fillWidth: true; Layout.fillHeight: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap
													text: modelData.label; color: rootWindow.colorText; font.pixelSize: 9; font.weight: Font.DemiBold
												ToolTip.text: modelData.label; ToolTip.visible: columnHeaderHover.hovered
												HoverHandler { id: columnHeaderHover }
											}
											Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										}
									}
								}
							}
							ListView {
								objectName: "parameterTableRowsRepeater"
								Layout.fillWidth: true; Layout.fillHeight: true
								clip: true; reuseItems: true
								ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
								model: rootWindow.parameterTableRows()
								delegate: Rectangle {
									id: parameterRowDelegate
									property var rowModel: modelData
									objectName: "parameterTableRow_" + modelData.id
									width: ListView.view.width; height: 48
									color: index % 2 ? rootWindow.colorRaised : rootWindow.colorPanel
									RowLayout {
										anchors.fill: parent; spacing: 0
										CheckBox {
											Layout.preferredWidth: 32
							enabled: !rootWindow.isGenericCxxExample()
											checked: !!rootWindow.parameterTableSelection[modelData.id]
											onToggled: rootWindow.toggleParameterTableSelection(modelData.id, checked)
										}
										Item {
										Layout.preferredWidth: rootWindow.parameterTableMetadataWidth("name"); Layout.fillHeight: true
											TextField {
												objectName: "parameterTableName_" + modelData.id
											anchors.fill: parent; anchors.margins: 3; font.pixelSize: 11
								readOnly: rootWindow.isGenericCxxExample()
												text: modelData.name; property string editStartText: ""; property string fullNameTooltipText: modelData.name
												onActiveFocusChanged: if (activeFocus) editStartText = text
												Keys.onEscapePressed: function(event) { event.accepted = true; text = Qt.binding(function() { return parameterRowDelegate.rowModel.name }); focus = false }
												ToolTip.text: fullNameTooltipText; ToolTip.visible: hovered
												onEditingFinished: guiController.setComponentName(modelData.id, text)
											}
										}
										Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										Label {
											text: modelData.id; Layout.preferredWidth: rootWindow.parameterTableMetadataWidth("id"); Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter; leftPadding: 5; color: rootWindow.colorMuted; font.pixelSize: 9; elide: Text.ElideRight
											ToolTip.text: modelData.id; ToolTip.visible: stableIdHover.hovered
											HoverHandler { id: stableIdHover }
									}
										Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										Label {
										text: modelData.modelLabel || rootWindow.parameterModelLabel(modelData.kind); Layout.preferredWidth: rootWindow.parameterTableMetadataWidth("kind"); Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter; leftPadding: 5; color: rootWindow.colorText; font.pixelSize: 9; elide: Text.ElideRight
										ToolTip.text: modelData.modelLabel || modelData.kind; ToolTip.visible: modelKindHover.hovered
											HoverHandler { id: modelKindHover }
									}
										Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										Label {
											text: modelData.connected || "—"; Layout.preferredWidth: rootWindow.parameterTableMetadataWidth("connected"); Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter; leftPadding: 5; color: rootWindow.colorMuted; font.pixelSize: 9; elide: Text.ElideRight
											ToolTip.text: modelData.connected || "—"; ToolTip.visible: connectedBusesHover.hovered
											HoverHandler { id: connectedBusesHover }
									}
										Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: rootWindow.colorLine }
										Repeater {
											model: rootWindow.parameterTableColumns()
											delegate: Item {
												id: parameterCell
												objectName: "parameterTableCell_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
												property var parameterValue: rootWindow.parameterTableColumnValue(parameterRowDelegate.rowModel, modelData.key)
												property var appWindow: rootWindow
												property bool editing: false
													Layout.preferredWidth: rootWindow.parameterTableNumericColumnWidth(); Layout.fillHeight: true
									Label {
										objectName: "parameterTableDisplay_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
														anchors.fill: parent; anchors.margins: 3
										visible: parameterCell.parameterValue !== null && !parameterCell.editing
										text: {
											if (!parameterCell.parameterValue) return ""
											var raw = parameterCell.parameterValue.value
											return typeof raw === "number" ? rootWindow.parameterTableDisplayValue(raw * Number(modelData.factor)) : String(raw)
										}
														color: rootWindow.colorText; font.pixelSize: 11; font.family: "monospace"
										fontSizeMode: Text.HorizontalFit; minimumPixelSize: 10
										padding: 4; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
										ToolTip.text: parameterCell.parameterValue ? modelData.label + ": " + text + " [exact: " + String(parameterCell.parameterValue.value) + "]" : ""
										ToolTip.visible: displayHover.hovered
										HoverHandler { id: displayHover }
										MouseArea {
											anchors.fill: parent; enabled: !!parameterCell.parameterValue && parameterCell.parameterValue.editable !== false; acceptedButtons: Qt.LeftButton; cursorShape: enabled ? Qt.IBeamCursor : Qt.ArrowCursor
											onDoubleClicked: {
												if (!parameterCell.parameterValue || parameterCell.parameterValue.editable === false) return
												parameterCell.editing = true
												valueEditor.forceActiveFocus()
												valueEditor.selectAll()
											}
										}
									}
									TextField {
										id: valueEditor
													objectName: "parameterTableValue_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
										anchors.fill: parent; anchors.margins: 5; visible: parameterCell.parameterValue !== null && parameterCell.parameterValue.editable !== false && parameterCell.editing; font.pixelSize: 13; font.family: "monospace"; horizontalAlignment: TextInput.AlignRight; selectByMouse: true
													text: parameterCell.parameterValue ? Number((Number(parameterCell.parameterValue.value) * Number(modelData.factor)).toPrecision(5)).toString() : ""
													property string editStartText: ""
													property string fullValueTooltipText: parameterCell.parameterValue ? modelData.label + ": " + text + " [exact: " + String(parameterCell.parameterValue.value) + "]" : ""
													onActiveFocusChanged: if (activeFocus) editStartText = text
													validator: DoubleValidator { bottom: modelData.key === "susceptanceS" ? -1e12 : 0; top: 1e12; decimals: 9 }
													ToolTip.text: fullValueTooltipText; ToolTip.visible: hovered
										background: Rectangle { color: rootWindow.colorCanvas; border.color: rootWindow.colorAccent; radius: 3 }
													onEditingFinished: {
														var row = parameterRowDelegate.rowModel
														if (!row || !row.id) { parameterCell.editing = false; return }
														var componentId = row.id
														var componentKind = row.kind
														var parameterKey = modelData.key
														var displayFactor = Number(modelData.factor || 1)
														if (parameterCell.parameterValue && text !== editStartText)
																parent.appWindow.applyComponentValue(componentKind, componentId, parameterKey, Number(text) / displayFactor)
														var storedValue = parent.appWindow.parameterTableValueForComponent(componentId, parameterKey)
														if (storedValue !== undefined)
																text = Number((Number(storedValue) * displayFactor).toPrecision(5)).toString()
														parameterCell.editing = false
													}
									Keys.onEscapePressed: function(event) { event.accepted = true; text = Number((Number(parameterCell.parameterValue.value) * Number(modelData.factor || 1)).toPrecision(5)).toString(); parameterCell.editing = false; focus = false }
												}
												Label {
													anchors.fill: parent; anchors.margins: 8
													visible: parameterCell.parameterValue === null
													text: "—"; color: rootWindow.colorMuted; font.pixelSize: 12
													horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
												}
												Rectangle { anchors.right: parent.right; width: 2; height: parent.height; color: rootWindow.colorLine }
											}
										}
									}
								}
							}
						}
					}
				}
			}
			}

			// Results / logs dock
			Rectangle {
				objectName: "resultsDock"
				SplitView.preferredHeight: rootWindow.resultsExpanded ? 330 : 34; SplitView.minimumHeight: rootWindow.resultsExpanded ? 230 : 34; SplitView.maximumHeight: 560
				color: rootWindow.colorPanel
				ColumnLayout {
						anchors.fill: parent; anchors.margins: rootWindow.resultsExpanded ? (rootWindow.compact ? 7 : 14) : 3; spacing: rootWindow.compact ? 5 : 8
					RowLayout {
						ToolButton {
							text: rootWindow.resultsExpanded ? "⌄" : "⌃"; font.pixelSize: 18; padding: 2
							Accessible.name: rootWindow.resultsExpanded ? "Hide results panel" : "Show results panel"
							ToolTip.text: Accessible.name; ToolTip.visible: hovered
							onClicked: rootWindow.resultsExpanded = !rootWindow.resultsExpanded
						}
						Label { text: rootWindow.compact ? "RESULTS" : "RESULTS & LOGS"; color: rootWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
						Rectangle { visible: rootWindow.resultsExpanded; width: 1; height: 16; color: rootWindow.colorLine }
						Label { visible: rootWindow.resultsExpanded && !rootWindow.usesLoggedSignalPlots(); text: "Voltage"; color: rootWindow.colorText; font.pixelSize: 10 }
						Label { visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots(); text: "Plot 1"; color: rootWindow.colorText; font.pixelSize: 10 }
						ComboBox {
							id: genericPrimarySignalPicker
							objectName: "genericPrimarySignalPicker"
							visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: rootWindow.signalPickerModel(rootWindow.genericSeriesList())
							textRole: "label"
							currentIndex: rootWindow.signalPickerIndex(model, rootWindow.genericPrimaryIndex)
							displayText: rootWindow.genericSeries(rootWindow.genericPrimaryIndex).name + (rootWindow.genericSeries(rootWindow.genericPrimaryIndex).unit ? " (" + rootWindow.genericSeries(rootWindow.genericPrimaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericPrimarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = rootWindow.pickerSignalIndex(model, selected); if (signalIndex >= 0) rootWindow.genericPrimaryIndex = signalIndex }
						}
						Label { visible: rootWindow.resultsExpanded && !rootWindow.compact && !rootWindow.usesLoggedSignalPlots(); text: "Second plot"; color: rootWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							visible: rootWindow.resultsExpanded && !rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 145; Layout.preferredHeight: 30
							objectName: "secondaryMetricPicker"
							model: guiController.mode === "PF" ? ["Active power", "Reactive power", "Load consumption", "Voltage angle"] : ["Current", "Active power", "Reactive power", "Frequency"]
							currentIndex: Math.max(0, model.indexOf(rootWindow.resultMetric))
							onModelChanged: if (model.indexOf(rootWindow.resultMetric) < 0) rootWindow.resultMetric = guiController.mode === "PF" ? "Active power" : "Current"
							onActivated: rootWindow.resultMetric = currentText
						}
						Label { visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots(); text: "Plot 2"; color: rootWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							id: genericSecondarySignalPicker
							objectName: "genericSecondarySignalPicker"
							visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: rootWindow.signalPickerModel(rootWindow.genericSeriesList())
							textRole: "label"
							currentIndex: rootWindow.signalPickerIndex(model, rootWindow.genericSecondaryIndex)
							displayText: rootWindow.genericSeries(rootWindow.genericSecondaryIndex).name + (rootWindow.genericSeries(rootWindow.genericSecondaryIndex).unit ? " (" + rootWindow.genericSeries(rootWindow.genericSecondaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericSecondarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = rootWindow.pickerSignalIndex(model, selected); if (signalIndex >= 0) rootWindow.genericSecondaryIndex = signalIndex }
						}
						ComboBox {
							visible: rootWindow.resultsExpanded && !rootWindow.usesLoggedSignalPlots() && guiController.mode !== "PF" && rootWindow.resultMetric === "Current"
							Layout.preferredWidth: rootWindow.compact ? 105 : 175; Layout.preferredHeight: 30
							model: rootWindow.lineChoices()
							textRole: "label"
							currentIndex: {
								var choices = rootWindow.lineChoices()
								for (var i = 0; i < choices.length; i++)
									if (choices[i].id === rootWindow.networkConfiguration.plotLine) return i
								return choices.length ? 0 : -1
							}
							enabled: !guiController.running && model.length > 0
							onActivated: function(index) {
								guiController.setConfigurationString("plotLine", model[index].id)
								guiController.runSimulation()
							}
						}
						Button {
							visible: rootWindow.resultsExpanded
							text: "Save Run as CSV"
							enabled: !guiController.running && (guiController.mode === "PF"
								? (guiController.results.voltagePu || []).length > 0
								: (guiController.results.plotSeries || []).length > 0 || (guiController.results.time || []).length > 0)
							onClicked: guiController.saveResultsCsv()
						}
						Button {
							objectName: "plotWorkspaceButton"
							visible: rootWindow.resultsExpanded
							text: "Plot workspace"
							onClicked: rootWindow.openPlotWorkspace()
						}
						Item { visible: rootWindow.resultsExpanded; Layout.fillWidth: true }
						Label {
							visible: rootWindow.resultsExpanded && guiController.results.runSequence > 0
							text: "Run " + guiController.results.runSequence
							color: rootWindow.colorMuted
							font.pixelSize: 10
							ToolTip.text: guiController.results.runId || ""
							ToolTip.visible: runSequenceHover.hovered
							HoverHandler { id: runSequenceHover }
						}
						Label { visible: rootWindow.resultsExpanded && !rootWindow.compact; text: guiController.status; color: guiController.running ? rootWindow.colorWarning : rootWindow.colorMuted; font.pixelSize: 10 }
					}
					RowLayout {
						visible: rootWindow.resultsExpanded
						Layout.fillWidth: true; Layout.fillHeight: true; spacing: rootWindow.compact ? 6 : 14
						ResultPlot {
							objectName: "compactPrimaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericPrimaryIndex).name : (guiController.mode === "PF" ? "Voltage magnitude" : "Voltage · " + (guiController.results.plotBusName || "selected bus")); unit: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericPrimaryIndex).unit : (guiController.mode === "PF" ? "pu" : (guiController.mode === "EMT" ? "V" : "V rms"))
							values: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericPrimaryIndex).values : (guiController.mode === "PF" ? (guiController.results.voltagePu || []) : (guiController.results.voltage || []))
							labels: guiController.results.labels || []
							times: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericPrimaryIndex).times : (guiController.results.time || []); busProfile: !rootWindow.usesLoggedSignalPlots() && guiController.mode === "PF"
							emptyMessage: rootWindow.usesLoggedSignalPlots() ? "No time-series CSV was produced by this example" : "Run a case to calculate results"
							mode: guiController.mode; barProfile: !rootWindow.usesLoggedSignalPlots() && guiController.mode === "PF"; plotColor: rootWindow.colorAccent; textColor: rootWindow.colorMuted; gridColor: rootWindow.colorLine; backgroundColor: rootWindow.colorCanvas; tooltipBackgroundColor: rootWindow.colorPanel
						}
						ResultPlot {
							objectName: "compactSecondaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericSecondaryIndex).name : (rootWindow.resultMetric === "Current" && guiController.results.plotLineName ? "Current · " + guiController.results.plotLineName : rootWindow.resultMetric); unit: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericSecondaryIndex).unit : rootWindow.secondaryUnit(); values: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericSecondaryIndex).values : rootWindow.secondarySeries()
							labels: guiController.results.labels || []
							times: rootWindow.usesLoggedSignalPlots() ? rootWindow.genericSeries(rootWindow.genericSecondaryIndex).times : (guiController.results.time || []); busProfile: !rootWindow.usesLoggedSignalPlots() && guiController.mode === "PF"
							emptyMessage: rootWindow.usesLoggedSignalPlots() ? "Choose a logged signal to plot" : "Run a case to calculate results"
							mode: guiController.mode; barProfile: !rootWindow.usesLoggedSignalPlots() && guiController.mode === "PF"; plotColor: rootWindow.colorBlue; textColor: rootWindow.colorMuted; gridColor: rootWindow.colorLine; backgroundColor: rootWindow.colorCanvas; tooltipBackgroundColor: rootWindow.colorPanel
						}
						Rectangle {
							Layout.preferredWidth: rootWindow.compact ? 180 : 300; Layout.fillHeight: true; radius: 7; color: rootWindow.colorCanvas; border.color: rootWindow.colorLine
							ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 4
								Label { text: "Activity"; color: rootWindow.colorMuted; font.pixelSize: 9; font.weight: Font.DemiBold }
								ListView {
									Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: guiController.logEntries; spacing: 5
									delegate: RowLayout {
										width: ListView.view.width; spacing: 6
										property string severity: modelData.severity || "activity"
										Label {
											Layout.preferredWidth: 52; Layout.alignment: Qt.AlignTop
											text: parent.severity === "error" ? "ERROR" : (parent.severity === "warning" ? "WARN" : "INFO")
											color: parent.severity === "error" ? rootWindow.colorError : (parent.severity === "warning" ? rootWindow.colorWarning : rootWindow.colorBlue)
											font.pixelSize: 8; font.weight: Font.DemiBold
										}
										Label {
											Layout.fillWidth: true; text: modelData.message || ""; color: parent.severity === "error" ? rootWindow.colorError : rootWindow.colorText
											font.pixelSize: 9; wrapMode: Text.WordWrap
										}
									}
								}
							}
						}
					}
				}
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


	Popup {
		id: eventsPopup
		objectName: "eventsPopup"
		parent: rootWindow.contentItem
		x: Math.max(12, rootWindow.width - width - 16)
		y: 68
		width: Math.min(900, rootWindow.width - 24)
		height: Math.min(520, rootWindow.height - 100)
		padding: 14
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: rootWindow.colorPanel; border.color: rootWindow.colorLine; radius: 8 }
		onOpened: rootWindow.eventsPanelOpen = true
		onClosed: rootWindow.eventsPanelOpen = false
		ColumnLayout {
			anchors.fill: parent
			spacing: 10
			RowLayout {
				Label { text: "Scheduled events"; color: rootWindow.colorText; font.pixelSize: 18; font.weight: Font.DemiBold }
				Item { Layout.fillWidth: true }
				Button { text: "Close"; onClicked: eventsPopup.close() }
			}
			Label { Layout.fillWidth: true; text: "Add and edit timed actions while keeping the network canvas in view. Power values are the final values after the event time, not the amount of the change."; color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
			RowLayout {
				ComboBox { id: newEventType; Layout.preferredWidth: 190; model: ["load-step", "setpoint", "switch"]; currentIndex: 0 }
				Button { text: "+ Add event"; enabled: rootWindow.eventSupportAvailable(); onClicked: guiController.addCanvasEvent(newEventType.currentText) }
				Label { visible: !rootWindow.eventSupportAvailable(); text: "Load steps and switch actions are supported on editable networks. EMT supports P/Q setpoint steps on VSI average dq inverters and mechanical-power steps on dynamic synchronous generators in canvas cases. Standalone C++ examples keep their authored setup."; color: rootWindow.colorWarning; wrapMode: Text.WordWrap; Layout.fillWidth: true }
				Label { visible: rootWindow.eventSupportAvailable() && guiController.mode === "PF"; text: "Scheduled events run in DP or EMT mode."; color: rootWindow.colorWarning }
			}
			Label { visible: rootWindow.eventSupportAvailable() && (rootWindow.networkConfiguration.events || []).length === 0; text: "No events yet. Choose an event type and add one."; color: rootWindow.colorMuted }
			ListView {
				visible: rootWindow.eventSupportAvailable()
				Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
				model: rootWindow.networkConfiguration.events || []
				ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
				delegate: Rectangle {
					width: ListView.view.width; height: 64; radius: 7; color: rootWindow.colorRaised; border.color: rootWindow.colorLine
					property string eventType: modelData.type
					property int eventIndex: index
					property var eventModel: modelData
					property var eventRootWindow: rootWindow
					property var eventController: guiController
					property var eventValueView: rootWindow.eventValueDisplay(eventType, modelData.target,
						modelData.parameter, Number(modelData.value), modelData.displayUnit || "")
					RowLayout {
						anchors.fill: parent; anchors.margins: 8; spacing: 6
						property int eventIndex: parent.eventIndex
						property string eventType: parent.eventType
						property var eventModel: parent.eventModel
						property var eventRootWindow: parent.eventRootWindow
						property var eventController: parent.eventController
						property var eventValueView: parent.eventValueView
						Label { text: eventType === "switch" ? "Switch" : (eventType === "setpoint" ? "Setpoint" : "Load step"); color: rootWindow.colorText; Layout.preferredWidth: 66 }
						TextField { objectName: "canvasEventTime_" + index; Layout.preferredWidth: 100; text: String(modelData.timeSeconds); placeholderText: "Time · s"; validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onEditingFinished: {
								parent.eventRootWindow.applyCanvasEvent(parent.eventIndex, "timeSeconds", Number(text))
								var currentTime = parent.eventRootWindow.canvasEventValue(parent.eventIndex, "timeSeconds")
								if (currentTime !== undefined) text = String(currentTime)
							}
							onAccepted: focus = false }
						ComboBox {
							objectName: "canvasEventTarget_" + index
							Layout.preferredWidth: 145
							model: rootWindow.eventTargets(eventType)
							textRole: "name"
							currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].id === modelData.target) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventController.updateCanvasEvent(parent.eventIndex, "target", model[currentIndex].id)
								parent.eventController.updateCanvasEvent(parent.eventIndex, "parameter", model[currentIndex].parameter)
							}
						}
						ComboBox { objectName: "canvasEventParameter_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 205; model: modelData.parameter === "voltageV" ? [{key:"voltageV",label:"Final voltage setpoint after event"}] : rootWindow.eventParameters(eventType, modelData.target); textRole: "label"; currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].key === modelData.parameter) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventController.updateCanvasEvent(parent.eventIndex, "parameter", model[currentIndex].key)
								var unit = parent.eventRootWindow.eventDisplayUnit(model[currentIndex].key, Number(parent.eventModel.value), "")
								parent.eventController.updateCanvasEvent(parent.eventIndex, "displayUnit", unit)
							}
						}
						ComboBox { objectName: "canvasEventUnit_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 68; model: rootWindow.eventUnits(modelData.parameter); textRole: "label"; currentIndex: { var a = model; var unit = eventValueView ? eventValueView.unit : ""; for (var i = 0; i < a.length; i++) if (a[i].key === unit) return i; return 0 }
							onActivated: function(activatedIndex) { parent.eventController.updateCanvasEvent(parent.eventIndex, "displayUnit", model[currentIndex].key) } }
						TextField { objectName: "canvasEventValue_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 105; text: eventValueView ? eventValueView.value : String(modelData.value); placeholderText: eventValueView ? eventValueView.label : "Final value"; validator: DoubleValidator { bottom: modelData.parameter === "reactivePowerVar" ? -1e12 : 0; top: 1e12; decimals: 6 }
							onEditingFinished: {
								var requested = Number(text) * (parent.eventValueView ? parent.eventValueView.factor : 1)
								parent.eventRootWindow.applyCanvasEvent(parent.eventIndex, "value", requested)
								var currentValue = parent.eventRootWindow.canvasEventValue(parent.eventIndex, "value")
								if (currentValue !== undefined) {
									var currentEvent = parent.eventModel
									var currentView = parent.eventRootWindow.eventValueDisplay(parent.eventType, currentEvent.target, currentEvent.parameter, Number(currentValue), currentEvent.displayUnit || "")
									text = String(currentView.value)
								}
							}
							onAccepted: focus = false }
						CheckBox { objectName: "canvasEventSwitch_" + index; visible: eventType === "switch"; text: "Closed"; checked: modelData.value; onToggled: parent.eventController.updateCanvasEvent(parent.eventIndex, "value", checked) }
						Item { Layout.fillWidth: true }
						Button { text: "Remove"; onClicked: guiController.removeCanvasEvent(index) }
					}
				}
			}
		}
	}

	Window {
		id: plotWorkspaceWindow
		objectName: "plotWorkspaceWindow"
		title: "DPsim · Plot Workspace"
		visible: false
		width: Math.min(1280, Screen.width)
		height: Math.min(820, Screen.height)
		minimumWidth: 760
		minimumHeight: 520
		color: rootWindow.colorWindow
		modality: Qt.NonModal
		property url exportUrl
		ColumnLayout {
			id: plotWorkspaceContent
			anchors.fill: parent
			anchors.margins: 14
			spacing: 10
			RowLayout {
				Layout.fillWidth: true
				Label { text: "Plot Workspace"; color: rootWindow.colorText; font.pixelSize: 18; font.weight: Font.DemiBold }
				Item { Layout.fillWidth: true }
				Label { text: "Rows"; color: rootWindow.colorMuted }
				SpinBox { from: 1; to: 6; value: rootWindow.plotWorkspaceRows; onValueModified: rootWindow.plotWorkspaceRows = value }
				Label { text: "Columns"; color: rootWindow.colorMuted }
				SpinBox { from: 1; to: 6; value: rootWindow.plotWorkspaceColumns; onValueModified: rootWindow.plotWorkspaceColumns = value }
				TextField {
					Layout.preferredWidth: 130
					placeholderText: "Layout name"
					text: rootWindow.plotWorkspaceLayoutName
					onTextEdited: rootWindow.plotWorkspaceLayoutName = text
				}
				Button { text: "Save layout"; enabled: rootWindow.plotWorkspaceLayoutName.trim().length > 0; onClicked: rootWindow.saveCurrentPlotWorkspaceLayout() }
				ComboBox {
					Layout.preferredWidth: 145
					model: rootWindow.plotWorkspaceSavedLayouts
					currentIndex: rootWindow.plotWorkspaceSavedLayouts.indexOf(rootWindow.selectedPlotWorkspaceLayout)
					onActivated: rootWindow.selectedPlotWorkspaceLayout = currentText
				}
				Button { text: "Load"; enabled: rootWindow.selectedPlotWorkspaceLayout.length > 0; onClicked: rootWindow.loadSelectedPlotWorkspaceLayout() }
				Button { text: "Delete"; enabled: rootWindow.selectedPlotWorkspaceLayout.length > 0; onClicked: rootWindow.removeSelectedPlotWorkspaceLayout() }
				Button {
					text: "Export…"
					enabled: rootWindow.workspaceRunAssets().length > 0 || rootWindow.genericSeriesList().length > 0
					ToolTip.text: "PNG, PDF and SVG snapshots; CSV exports selected plot data. PDF/SVG are raster snapshots."
					ToolTip.visible: hovered
					onClicked: plotWorkspaceExportDialog.open()
				}
				Button { text: "Close"; onClicked: plotWorkspaceWindow.hide() }
			}
			Label {
				Layout.fillWidth: true
				text: rootWindow.workspaceRunAssets().length > 1
					? "Choose a signal for each subplot; select another run to compare it as an overlay. The newest 10 runs are retained."
					: "Choose a signal for each subplot. Run another case to add run comparisons; the newest 10 runs are retained."
				color: rootWindow.colorMuted; wrapMode: Text.WordWrap
			}
			CheckBox { text: "Synchronize X axes"; checked: rootWindow.plotWorkspaceSyncX; onToggled: rootWindow.plotWorkspaceSyncX = checked }
			GridLayout {
				id: plotWorkspaceGrid
				Layout.fillWidth: true; Layout.fillHeight: true
				columns: rootWindow.plotWorkspaceColumns
				rowSpacing: 10; columnSpacing: 10
				Repeater {
					model: rootWindow.plotWorkspaceRows * rootWindow.plotWorkspaceColumns
					delegate: Rectangle {
						id: workspaceTile
						objectName: "plotWorkspaceTile_" + index
						Layout.row: Math.floor(index / rootWindow.plotWorkspaceColumns)
						Layout.column: index % rootWindow.plotWorkspaceColumns
						Layout.fillWidth: true; Layout.fillHeight: true
						Layout.minimumWidth: 300; Layout.minimumHeight: 220
						visible: rootWindow.plotWorkspaceMaximizedTile < 0 || rootWindow.plotWorkspaceMaximizedTile === index
						radius: 7; color: rootWindow.colorCanvas; border.color: rootWindow.colorLine
										property string timeRangeError: ""
						property var tileConfig: rootWindow.tileConfiguration(index)
						property var tileSignal: rootWindow.tileSignal(index)
						property var tileSignals: rootWindow.workspaceSignals(tileConfig.run)
						ColumnLayout {
							anchors.fill: parent; anchors.margins: 8; spacing: 6
							RowLayout {
								Layout.fillWidth: true
								Label { text: "Run"; color: rootWindow.colorMuted; font.pixelSize: 10 }
								ComboBox {
									Layout.preferredWidth: 120
									model: rootWindow.workspaceRunLabels()
									currentIndex: Math.max(0, Math.min(workspaceTile.tileConfig.run, model.length - 1))
									enabled: model.length > 0
									onActivated: function(selected) {
										rootWindow.setTileConfiguration(index, "run", selected)
										rootWindow.setTileConfiguration(index, "signal", 0)
										rootWindow.setTileConfiguration(index, "overlay", -1)
										rootWindow.setTileConfiguration(index, "overlaySignals", [])
										rootWindow.setTileConfiguration(index, "overlayColors", ({}))
											rootWindow.setTileConfiguration(index, "timeRangeStart", null)
											rootWindow.setTileConfiguration(index, "timeRangeEnd", null)
										workspaceTile.timeRangeError = ""
											workspaceChart.resetView()
									}
								}
								Label { text: "Signal"; color: rootWindow.colorMuted; font.pixelSize: 10 }
								ComboBox {
									id: workspaceSignalPicker
									objectName: "workspaceSignalPicker_" + index
									Layout.fillWidth: true
									model: rootWindow.workspaceSignalPickerModel(workspaceTile.tileConfig.run)
									textRole: "label"
									currentIndex: rootWindow.signalPickerIndex(model, workspaceTile.tileConfig.signal)
									displayText: workspaceTile.tileSignal.name + (workspaceTile.tileSignal.unit ? " (" + workspaceTile.tileSignal.unit + ")" : "")
									enabled: workspaceTile.tileSignals.length > 0
									delegate: ItemDelegate {
										required property var modelData
										width: workspaceSignalPicker.width
										enabled: modelData.kind === "signal"
										text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
										font.pixelSize: modelData.kind === "category" ? 11 : 10
										font.bold: modelData.kind !== "signal"
									}
									onActivated: function(selected) {
										var signalIndex = rootWindow.pickerSignalIndex(model, selected)
										if (signalIndex < 0) return
										rootWindow.setTileConfiguration(index, "signal", signalIndex)
										rootWindow.clearTileTimeRange(index, workspaceChart)
										workspaceTile.timeRangeError = ""
									}
								}
								ToolButton {
									text: rootWindow.plotWorkspaceMaximizedTile === index ? "⤢" : "⛶"
									Accessible.name: rootWindow.plotWorkspaceMaximizedTile === index ? "Restore subplot grid" : "Maximize subplot"
									ToolTip.text: Accessible.name; ToolTip.visible: hovered
									onClicked: rootWindow.plotWorkspaceMaximizedTile = rootWindow.plotWorkspaceMaximizedTile === index ? -1 : index
								}
							}
							RowLayout {
								Layout.fillWidth: true
								Label { text: "Add signal"; color: rootWindow.colorMuted; font.pixelSize: 10 }
								ComboBox {
									id: overlaySignalPicker
									Layout.fillWidth: true
									objectName: "workspaceOverlaySignalPicker_" + index
									model: rootWindow.workspaceOverlayPickerModel(index)
									textRole: "label"
									currentIndex: rootWindow.firstSignalPickerIndex(model)
									displayText: "Select signal…"
									enabled: model.length > 0
									delegate: ItemDelegate {
										required property var modelData
										width: overlaySignalPicker.width
										enabled: modelData.kind === "signal"
										text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
										font.pixelSize: modelData.kind === "category" ? 11 : 10
										font.bold: modelData.kind !== "signal"
									}
									Accessible.name: "Choose another signal to overlay"
								}
								Button {
									text: "Add"
									enabled: overlaySignalPicker.enabled && overlaySignalPicker.currentIndex >= 0
									onClicked: {
										var signalIndex = rootWindow.pickerSignalIndex(overlaySignalPicker.model, overlaySignalPicker.currentIndex)
										if (signalIndex >= 0)
											rootWindow.addTileOverlay(index, signalIndex)
									}
								}
								Label { text: "Compare"; color: rootWindow.colorMuted; font.pixelSize: 10 }
								ComboBox {
									Layout.preferredWidth: 135
									model: ["None"].concat(rootWindow.workspaceRunLabels())
									currentIndex: workspaceTile.tileConfig.compareRun < 0 ? 0 : Math.min(workspaceTile.tileConfig.compareRun + 1, model.length - 1)
									enabled: !workspaceTile.tileSignal.barProfile && rootWindow.workspaceRunAssets().length > 1
									onActivated: function(selected) { rootWindow.setTileConfiguration(index, "compareRun", selected - 1) }
								}
								TextField {
									Layout.preferredWidth: 145
									placeholderText: "Plot title"
									text: workspaceTile.tileConfig.title || ""
									onEditingFinished: rootWindow.setTileConfiguration(index, "title", text.trim())
								}
							}
							Flow {
								Layout.fillWidth: true
								spacing: 4
								Repeater {
									model: rootWindow.tileOverlaySignalIndices(index)
									delegate: RowLayout {
										property int signalIndex: Number(modelData)
										property var signalData: signalIndex >= 0 && signalIndex < workspaceTile.tileSignals.length
											? workspaceTile.tileSignals[signalIndex] : ({name: "Unavailable signal", unit: ""})
										spacing: 2
										Label { text: parent.signalData.name; color: rootWindow.colorText; font.pixelSize: 9 }
										ComboBox {
										Layout.preferredWidth: 82
										model: ["Orange", "Purple", "Blue", "Green", "Accent"]
										currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColors
											? workspaceTile.tileConfig.overlayColors[String(parent.signalIndex)]
											: "Orange"))
										onActivated: rootWindow.setTileOverlayColor(index, parent.signalIndex, currentText)
									}
										ToolButton {
										text: "×"
										Accessible.name: "Remove " + parent.signalData.name + " overlay"
										ToolTip.text: Accessible.name; ToolTip.visible: hovered
										onClicked: rootWindow.removeTileOverlay(index, parent.signalIndex)
									}
									}
								}
							}
							RowLayout {
								Layout.fillWidth: true; spacing: 4
								ToolButton { text: "X+"; enabled: !workspaceTile.tileSignal.barProfile; ToolTip.text: "Zoom X axis"; ToolTip.visible: hovered; onClicked: workspaceChart.zoomX(1.5) }
								ToolButton { text: "X−"; enabled: !workspaceTile.tileSignal.barProfile; ToolTip.text: "Zoom out X axis"; ToolTip.visible: hovered; onClicked: workspaceChart.zoomX(1 / 1.5) }
								ToolButton { text: "Y+"; enabled: !workspaceTile.tileSignal.barProfile; ToolTip.text: "Zoom Y axis"; ToolTip.visible: hovered; onClicked: workspaceChart.zoomY(1.5) }
								ToolButton { text: "Y−"; enabled: !workspaceTile.tileSignal.barProfile; ToolTip.text: "Zoom out Y axis"; ToolTip.visible: hovered; onClicked: workspaceChart.zoomY(1 / 1.5) }
										ToolButton { text: "Reset"; ToolTip.text: "Reset plot zoom"; ToolTip.visible: hovered; onClicked: { rootWindow.clearTileTimeRange(index, workspaceChart); workspaceTile.timeRangeError = "" } }
								Label { text: "Line"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								ComboBox {
									Layout.preferredWidth: 88
									model: ["Accent", "Blue", "Orange", "Purple", "Green"]
									currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.plotColor || "Accent"))
									onActivated: rootWindow.setTileConfiguration(index, "plotColor", currentText)
								}
								Label { text: "Overlay"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								ComboBox {
									Layout.preferredWidth: 88
									model: ["Orange", "Purple", "Blue", "Green", "Accent"]
									currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColor || "Orange"))
									onActivated: rootWindow.setTileConfiguration(index, "overlayColor", currentText)
								}
								Label { Layout.fillWidth: true; text: "Drag to zoom · middle drag to pan"; color: rootWindow.colorMuted; font.pixelSize: 9; horizontalAlignment: Text.AlignRight }
							}
							RowLayout {
								Layout.fillWidth: true
								visible: rootWindow.signalTimeBounds(workspaceTile.tileSignal).valid && !workspaceTile.tileSignal.barProfile
								Label { text: "Time range (s)"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								TextField {
									id: plotTimeStartField
									objectName: "plotWorkspaceTimeStart_" + index
									Layout.preferredWidth: 96
									text: rootWindow.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, false)
									validator: DoubleValidator { notation: DoubleValidator.ScientificNotation; decimals: 12 }
									Accessible.name: "Plot start time in seconds"
								}
								Label { text: "to"; color: rootWindow.colorMuted; font.pixelSize: 9 }
								TextField {
									id: plotTimeEndField
									objectName: "plotWorkspaceTimeEnd_" + index
									Layout.preferredWidth: 96
									text: rootWindow.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, true)
									validator: DoubleValidator { notation: DoubleValidator.ScientificNotation; decimals: 12 }
									Accessible.name: "Plot end time in seconds"
								}
								Button {
									objectName: "plotWorkspaceApplyTimeRange_" + index
									text: "Apply"
									ToolTip.text: "Show only this transient time range"; ToolTip.visible: hovered
											onClicked: {
											if (rootWindow.applyTileTimeRange(index, workspaceChart, plotTimeStartField.text, plotTimeEndField.text))
												workspaceTile.timeRangeError = ""
											else workspaceTile.timeRangeError = "Choose an increasing range within the run duration."
										}
								}
								Label { Layout.fillWidth: true; text: "Set both endpoints within the run duration"; color: rootWindow.colorMuted; font.pixelSize: 9; horizontalAlignment: Text.AlignRight }
							}
								Label {
									Layout.fillWidth: true
									visible: workspaceTile.timeRangeError.length > 0
									text: workspaceTile.timeRangeError
									color: rootWindow.colorWarning; font.pixelSize: 9
								}
							ResultPlot {
								id: workspaceChart
								objectName: "plotWorkspaceResult_" + index
								Layout.fillWidth: true; Layout.fillHeight: true
								title: workspaceTile.tileConfig.title || workspaceTile.tileSignal.name
								unit: workspaceTile.tileSignal.unit || ""
								values: workspaceTile.tileSignal.values || []
								times: workspaceTile.tileSignal.times || []
								labels: workspaceTile.tileSignal.labels || []
								barProfile: !!workspaceTile.tileSignal.barProfile
								busProfile: !!workspaceTile.tileSignal.busProfile
								mode: rootWindow.workspaceRunMode(workspaceTile.tileConfig.run)
								emptyMessage: rootWindow.tileEmptyMessage(index)
								overlays: rootWindow.tileOverlays(index)
								plotColor: rootWindow.plotColorValue(workspaceTile.tileConfig.plotColor || "Accent"); textColor: rootWindow.colorMuted
								gridColor: rootWindow.colorLine; backgroundColor: rootWindow.colorCanvas
								tooltipBackgroundColor: rootWindow.colorPanel
								Component.onCompleted: rootWindow.restoreTileTimeRange(index, workspaceChart)
							}
							Connections {
								target: workspaceChart
								function onXViewStartChanged() { rootWindow.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd) }
								function onXViewEndChanged() { rootWindow.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd) }
							}
							Component.onCompleted: rootWindow.registerWorkspaceChart(index, workspaceChart)
							Component.onDestruction: rootWindow.registerWorkspaceChart(index, null)
						}
					}
				}
			}
		}
		FileDialog {
			id: plotWorkspaceExportDialog
			title: "Export Plot Workspace"
			fileMode: FileDialog.SaveFile
			defaultSuffix: "png"
			nameFilters: ["PNG image (*.png)", "PDF document (*.pdf)", "SVG image (*.svg)", "CSV data (*.csv)"]
			onAccepted: {
				plotWorkspaceWindow.exportUrl = selectedFile
				var path = plotWorkspaceWindow.exportUrl.toLocalFile()
				if (!/\.[a-z0-9]+$/i.test(path)) {
					var suffix = selectedNameFilter.indexOf("PDF") >= 0 ? "pdf" :
						(selectedNameFilter.indexOf("SVG") >= 0 ? "svg" :
						(selectedNameFilter.indexOf("CSV") >= 0 ? "csv" : "png"))
					path += "." + suffix
				}
				rootWindow.exportPlotWorkspace(path)
			}
		}
	}

	Popup {
		id: loggingPopup
		objectName: "loggingPopup"
		parent: rootWindow.contentItem
		x: Math.max(12, rootWindow.width - width - 16)
		y: 68
		width: Math.min(360, rootWindow.width - 24)
		height: Math.min(460, rootWindow.height - 100)
		padding: 16
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: rootWindow.colorPanel; border.color: rootWindow.colorLine; radius: 8 }
		ColumnLayout {
			anchors.fill: parent; spacing: 8
			RowLayout { Label { text: "Simulation logging"; color: rootWindow.colorText; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: loggingPopup.close() } }
			Label { Layout.fillWidth: true; text: "Choose which time-series signals to record on the next DP or EMT run. Power-flow initialization results are always saved. In EMT, choose RMS magnitudes, individual phases, or both."; color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
			CheckBox {
				objectName: "logBusVoltagesCheckBox"
				text: "Bus voltages"
				checked: guiController.loggingOptions.busVoltages
				onToggled: guiController.setLoggingOption("busVoltages", checked)
			}
			CheckBox {
				objectName: "logVoltageRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS voltage magnitudes"
				checked: guiController.loggingOptions.voltageRms
				enabled: guiController.loggingOptions.busVoltages
				onToggled: guiController.setLoggingOption("voltageRms", checked)
			}
			CheckBox {
				objectName: "logVoltagePhasesCheckBox"
				leftPadding: 28
				text: "Individual voltage phases"
				checked: guiController.loggingOptions.voltagePhases
				enabled: guiController.loggingOptions.busVoltages
				onToggled: guiController.setLoggingOption("voltagePhases", checked)
			}
			CheckBox {
				objectName: "logComponentCurrentsCheckBox"
				text: "Component currents"
				checked: guiController.loggingOptions.componentCurrents
				onToggled: guiController.setLoggingOption("componentCurrents", checked)
			}
			CheckBox {
				objectName: "logCurrentRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS current magnitudes"
				checked: guiController.loggingOptions.currentRms
				enabled: guiController.loggingOptions.componentCurrents
				onToggled: guiController.setLoggingOption("currentRms", checked)
			}
			CheckBox {
				objectName: "logCurrentPhasesCheckBox"
				leftPadding: 28
				text: "Individual current phases"
				checked: guiController.loggingOptions.currentPhases
				enabled: guiController.loggingOptions.componentCurrents
				onToggled: guiController.setLoggingOption("currentPhases", checked)
			}
			CheckBox {
				objectName: "logPowerCheckBox"
				text: "Active and reactive power"
				checked: guiController.loggingOptions.power
				onToggled: guiController.setLoggingOption("power", checked)
			}
			CheckBox {
				objectName: "logDeviceStateCheckBox"
				text: "Frequency and device state"
				checked: guiController.loggingOptions.deviceState
				onToggled: guiController.setLoggingOption("deviceState", checked)
			}
			CheckBox {
				objectName: "logControllerStatesCheckBox"
				text: "GFM/GFL controller states"
				checked: guiController.loggingOptions.controllerStates
				onToggled: guiController.setLoggingOption("controllerStates", checked)
			}
		}
	}

	Popup {
		id: settingsPopup
		objectName: "settingsPopup"
		parent: rootWindow.contentItem
		x: Math.max(12, rootWindow.width - width - 16)
		y: 68
		width: Math.min(430, rootWindow.width - 24)
		height: Math.min(520, rootWindow.height - 100)
		padding: 16
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: rootWindow.colorPanel; border.color: rootWindow.colorLine; radius: 8 }
		onOpened: rootWindow.settingsPanelOpen = true
		onClosed: rootWindow.settingsPanelOpen = false
		ColumnLayout {
			anchors.fill: parent; spacing: 10
			RowLayout { Label { text: "Simulation & canvas settings"; color: rootWindow.colorText; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: settingsPopup.close() } }
			Label { Layout.fillWidth: true; text: "Time step and duration are always available beside Run and Stop. Solver choice is determined by the simulation domain and model."; color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
			Label { text: "Canvas label size · " + Math.round(guiController.canvasFontScale * 100) + "%"; color: rootWindow.colorText }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: guiController.canvasFontScale; onMoved: guiController.setCanvasFontScale(value) }
			Label { text: "Component size · " + Math.round(guiController.blockSizeScale * 100) + "%"; color: rootWindow.colorText }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: guiController.blockSizeScale; onMoved: guiController.setBlockSizeScale(value) }
			RowLayout { Label { text: "Appearance"; color: rootWindow.colorText } ComboBox { model: ["System", "Light", "Dark"]; currentIndex: model.indexOf(guiController.theme); onActivated: guiController.theme = currentText } }
			RowLayout {
				Label { text: "Canvas symbols"; color: rootWindow.colorText }
				ComboBox {
					model: ["Rectangle blocks", "IEC teaching symbols"]
					currentIndex: rootWindow.isIecSymbolStyle() ? 1 : 0
					onActivated: guiController.setSymbolStyle(currentIndex === 1 ? "IEC" : "Rectangle")
				}
			}
			Item { Layout.fillHeight: true }
			Button { text: "Reset canvas sizes"; onClicked: { guiController.setCanvasFontScale(1.0); guiController.setBlockSizeScale(1.0) } }
		}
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
				guiController.loadCase(selectedFile)
				rootWindow.selectedComponentId = ""
				rootWindow.selectedBusId = ""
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
		onAccepted: guiController.exportCpp(selectedFile, rootWindow.integrateCppExport)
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
		onAccepted: guiController.exportCim(selectedFile)
	}
	FileDialog {
		id: saveCaseDialog
		title: "Save DPsim project"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "sim"
		nameFilters: ["DPsim project (*.sim)", "Legacy DPsim case (*.dpsim.json)"]
		onAccepted: {
			rootWindow.persistProjectWorkspaceState()
			if (guiController.saveCase(selectedFile) && rootWindow.pendingDocumentAction.length > 0)
				Qt.callLater(rootWindow.continuePendingDocumentAction)
		}
		onRejected: {
			rootWindow.pendingDocumentAction = ""
			rootWindow.pendingDocumentUrl = ""
			rootWindow.pendingTemplateId = ""
			rootWindow.pendingCimFiles = []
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
			text: "Remove component"
			enabled: rootWindow.contextComponent && rootWindow.contextComponent.removable
			onTriggered: rootWindow.removeContextComponent()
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
			text: "Auto layout"
			enabled: !guiController.layouting && !rootWindow.isEmtCanvas() && (!guiController.running || !rootWindow.isGenericCxxExample())
			onTriggered: rootWindow.performAutoLayout()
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
			Label { text: "Loading " + rootWindow.caseLoadingName + " grid…"; color: rootWindow.colorText; font.pixelSize: 16; font.weight: Font.DemiBold }
			Label { anchors.horizontalCenter: parent.horizontalCenter; text: "Preparing the network canvas"; color: rootWindow.colorMuted; font.pixelSize: 12 }
		}
	}
}
