import QtQuick
import QtQuick.Window
import QtQuick.Controls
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
		if (rootWindow.allowCloseWithoutSave) {
			rootWindow.allowCloseWithoutSave = false
			return
		}
		if (!guiController.modified) return
		close.accepted = false
		rootWindow.pendingDocumentAction = "close"
		unsavedChangesDialog.open()
	}
	Component.onCompleted: rootWindow.restoreProjectWorkspaceState()
	onLeftPanelExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onRightPanelExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onResultsExpandedChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceRowsChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceColumnsChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceSyncXChanged: rootWindow.persistProjectWorkspaceState()
	onPlotWorkspaceMaximizedTileChanged: rootWindow.persistProjectWorkspaceState()
	property bool compact: width < 1000
	property bool leftPanelExpanded: true
	property bool rightPanelExpanded: true
	property bool eventsPanelOpen: false
	property bool settingsPanelOpen: false
	property bool resultsExpanded: true
	property real canvasFontScale: guiController.canvasFontScale
	property real blockSizeScale: guiController.blockSizeScale
	function isIecSymbolStyle() { return guiController.symbolStyle === "IEC" || guiController.symbolStyle === "IEEE" }

	property bool dark: guiController.theme === "Dark" ||
		(guiController.theme === "System" && Qt.styleHints.colorScheme === Qt.Dark)
	property color colorWindow: dark ? "#10151d" : "#edf1f5"
	property color colorPanel: dark ? "#171e28" : "#ffffff"
	property color colorRaised: dark ? "#202a36" : "#f5f7f9"
	property color colorCanvas: dark ? "#111923" : "#f8fafc"
	property color colorLine: dark ? "#2b3745" : "#d8dfe7"
	property color colorText: dark ? "#e7edf4" : "#202a35"
	property color colorMuted: dark ? "#92a0af" : "#687687"
	property color colorAccent: dark ? "#54c8b0" : "#087e70"
	property color colorAccentSoft: dark ? "#1b403e" : "#dff2ed"
	property color colorBlue: dark ? "#7eb8ff" : "#286bb4"
	property color colorWarning: dark ? "#e8bd69" : "#98701d"
	property color colorError: dark ? "#ff7777" : "#a32127"
	property color colorInput: dark ? "#111923" : "#ffffff"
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
	property string pendingDocumentAction: ""
	property url pendingDocumentUrl
	property var pendingCimFiles: []
	property string pendingTemplateId: ""
	property bool allowCloseWithoutSave: false
	property var contextComponent: null
	property string contextBusId: ""
	property string copiedComponentId: ""
	property point contextCanvasPosition: Qt.point(0.5, 0.5)
	property bool awaitingPaletteComponent: false
	property string layoutMode: "Quadratic"
	property var pendingWire: null
	property string paletteDragKind: ""
	property real paletteDragX: 0
	property real paletteDragY: 0
	property var dragPreview: null
	property bool dragCommitInProgress: false
	property var pendingComponentEdit: null

	function scheduleComponentValue(kind, id, key, value) {
		pendingComponentEdit = {action: "component", kind: kind, id: id, key: key, value: value}
		autoApplyComponentValue.restart()
	}
	function applyComponentValue(kind, id, key, value) {
		autoApplyComponentValue.stop()
		pendingComponentEdit = null
		guiController.setComponentValue(kind, id, key, value)
	}
	function scheduleConfigurationValue(key, value) {
		pendingComponentEdit = {action: "configuration", key: key, value: value}
		autoApplyComponentValue.restart()
	}
	function applyConfigurationValue(key, value) {
		autoApplyComponentValue.stop()
		pendingComponentEdit = null
		guiController.setConfigurationValue(key, value)
	}
	function scheduleCanvasEvent(index, key, value) {
		pendingComponentEdit = {action: "event", index: index, key: key, value: value}
		autoApplyComponentValue.restart()
	}
	function applyCanvasEvent(index, key, value) {
		autoApplyComponentValue.stop()
		pendingComponentEdit = null
		guiController.updateCanvasEvent(index, key, value)
	}
	function scheduleComponentName(id, name) {
		pendingComponentEdit = {action: "name", id: id, value: name}
		autoApplyComponentValue.restart()
	}
	function applyComponentName(id, name) {
		autoApplyComponentValue.stop()
		pendingComponentEdit = null
		guiController.setComponentName(id, name)
	}

	Timer {
		id: autoApplyComponentValue
		interval: 450
		repeat: false
		onTriggered: {
			var edit = rootWindow.pendingComponentEdit
			rootWindow.pendingComponentEdit = null
			if (!edit) return
			if (edit.action === "component") guiController.setComponentValue(edit.kind, edit.id, edit.key, edit.value)
			else if (edit.action === "configuration") guiController.setConfigurationValue(edit.key, edit.value)
			else if (edit.action === "event") guiController.updateCanvasEvent(edit.index, edit.key, edit.value)
			else if (edit.action === "name") guiController.setComponentName(edit.id, edit.value)
		}
	}

	Connections {
		target: guiController
		function onWorkspaceStateChanged() { rootWindow.restoreProjectWorkspaceState() }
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
		function onScaleFactorChanged() { rootWindow.persistProjectWorkspaceState() }
	}
	Connections {
		target: canvasViewport
		function onContentXChanged() { rootWindow.persistProjectWorkspaceState() }
		function onContentYChanged() { rootWindow.persistProjectWorkspaceState() }
	}

	Shortcut {
		sequence: "Escape"
		context: Qt.ApplicationShortcut
		enabled: rootWindow.pendingWire !== null
		onActivated: {
			rootWindow.pendingWire = null
			guiController.appendLog("Canceled the pending connection.")
		}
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
			var topology = guiController.configuration.genericTopology || guiController.results.topology || {}
			buses = topology.buses || []
		} else {
			buses = guiController.templateId === "ieee9-pf" ? guiController.configuration.layoutBuses : guiController.configuration.buses
		}
		return buses
	}

	function diagramBuses() {
		return storedDiagramBuses()
	}

	function centerCanvasPoint(x, y) {
		var targetX = canvasScene.x + x * networkCanvas.width * networkCanvas.scaleFactor
		var targetY = canvasScene.y + y * networkCanvas.height * networkCanvas.scaleFactor
		canvasViewport.contentX = Math.max(0, Math.min(canvasViewport.contentWidth - canvasViewport.width,
			targetX - canvasViewport.width / 2))
		canvasViewport.contentY = Math.max(0, Math.min(canvasViewport.contentHeight - canvasViewport.height,
			targetY - canvasViewport.height / 2))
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

	function finishDraggedBlock() {
		dragPreview = null
		dragCommitInProgress = true
		networkCanvas.requestPaint()
	}

	function currentTemplate() {
		var templates = guiController.templates
		for (var i = 0; i < templates.length; i++)
			if (templates[i].id === guiController.templateId) return templates[i]
		return null
	}

	function isGenericCxxExample() {
		var entry = currentTemplate()
		return entry && entry.executionKind === "standalone-cxx"
	}

	function isEmtCanvas() { return guiController.templateId === "emt3-canvas" }
	function hasValidationIssue(id) { return guiController.validationComponentIds.indexOf(id) >= 0 }
	function eventSupportAvailable() {
		return ["emt3-canvas", "ieee9-pf", "ieee39", "ieee118", "cim-import", "slack-piline-load"].includes(guiController.templateId)
	}
	function largeNetworkView() {
		var id = guiController.templateId
		return !rootWindow.isGenericCxxExample() &&
			((guiController.configuration.buses || []).length > 40 || id === "ieee39" || id === "ieee118")
	}
	function canvasGlyphScale() {
		// Large benchmark layouts are zoomed out to fit their bus rows. Keep
		// symbols and labels at a useful screen size so IEC artwork does not
		// collapse into tiny, line-like marks at the overview zoom.
		return largeNetworkView() ? Math.max(1, 1 / Math.max(networkCanvas.scaleFactor, 0.25)) : 1
	}
	function selectNearestLargeBus(x, y) {
		var blocks = rootWindow.componentBlocks(), nearestBlock = null, nearestBlockDistance = Infinity
		for (var ci = 0; ci < blocks.length; ci++) {
			var block = blocks[ci]
			var cdx = block.x * networkCanvas.width - x
			var cdy = block.y * networkCanvas.height - y
			var distance = cdx * cdx + cdy * cdy
			if (distance < nearestBlockDistance) { nearestBlock = block; nearestBlockDistance = distance }
		}
		// Canvas blocks are 88×50 scene pixels. Select them before the wider bus
		// hit area so benchmark components can expose their parameters too.
		if (nearestBlock && nearestBlockDistance <= 48 * 48) {
			rootWindow.selectComponent(nearestBlock)
			return
		}
		var buses = guiController.configuration.buses || [], best = null, bestDistance = Infinity
		for (var i = 0; i < buses.length; i++) {
			var bus = buses[i]
			var dx = bus.x * networkCanvas.width - x
			var dy = bus.y * networkCanvas.height - y
			var distance = dx * dx + dy * dy
			if (distance < bestDistance) { best = bus; bestDistance = distance }
		}
		if (best) rootWindow.selectNode(best.id, best.name || best.id)
	}
	function nearestLargeComponent(x, y) {
		var blocks = rootWindow.componentBlocks(), nearest = null, nearestDistance = Infinity
		for (var i = 0; i < blocks.length; i++) {
			var block = blocks[i]
			var dx = block.x * networkCanvas.width - x
			var dy = block.y * networkCanvas.height - y
			var distance = dx * dx + dy * dy
			if (distance < nearestDistance) { nearest = block; nearestDistance = distance }
		}
		return nearest && nearestDistance <= 48 * 48 ? nearest : null
	}

	function selectTopologyLayout(mode) {
		layoutMode = mode
		if (isEmtCanvas()) return
		if (isGenericCxxExample()) {
			if (!guiController.running) guiController.setGenericTopologyLayout(mode)
			return
		}
		guiController.autoLayoutAsync(layoutMode, networkCanvas.width, networkCanvas.height)
	}
	function performAutoLayout() {
		if (isGenericCxxExample()) guiController.setGenericTopologyLayout(layoutMode)
		else guiController.autoLayoutAsync(layoutMode, networkCanvas.width, networkCanvas.height)
	}

	function finishPaletteDrop(kind) {
		var point = networkCanvas.mapFromItem(dragLayer, paletteDragX, paletteDragY)
		if (point.x < 0 || point.y < 0 || point.x > networkCanvas.width || point.y > networkCanvas.height)
			return
		var newId = guiController.createComponent(kind, point.x / networkCanvas.width, point.y / networkCanvas.height)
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
			var nativeComponents = guiController.configuration.emt3Components || []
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
			var topology = guiController.configuration.genericTopology || guiController.results.topology || {}
			var generic = topology.components || []
			var rendered = []
			for (var gi = 0; gi < generic.length; gi++) {
				var part = generic[gi]
				var title = part.title || part.id
				if (part.kind === "source") title = "Source"
				else if (part.kind === "load") title = "Load"
				else if (part.kind === "line") title = "Line"
				else if (part.kind === "transformer") title = "Transformer"
				rendered.push({kind:part.kind, id:part.id, x:part.x, y:part.y, generic:true,
					from:part.from || "", to:part.to || "", bus:part.bus || "",
					terminalCount:part.terminalCount,
					fromBusPort:-1, toBusPort:-1, busPort:-1, title:title,
					locked:true, removable:false})
			}
			return rendered
		}
		var config = guiController.configuration
		var blocks = []
		var isIeee9 = guiController.templateId === "ieee9-pf"
		var buses = storedDiagramBuses()
		function busById(id) {
			for (var i = 0; i < buses.length; i++) if (buses[i].id === id) return buses[i]
			return null
		}
		function append(items, kind, key) {
			for (var j = 0; j < items.length; j++) {
				var item = items[j]
				var a = busById(item.from || item.bus)
				var b = busById(item.to)
				var defaultX = a && b ? (a.x + b.x) / 2 : (a ? Math.max(0.07, Math.min(0.93, a.x + (a.x > 0.5 ? 0.11 : -0.11))) : 0.5)
				var defaultY = a && b ? (a.y + b.y) / 2 : (a ? a.y : 0.5)
				blocks.push({kind: kind, id: item.id, x: item.x === undefined ? defaultX : item.x,
					y: item.y === undefined ? defaultY : item.y, from: item.from || "", to: item.to || "",
					rotationDeg: item.rotationDeg || 0,
					bus: item.bus || "", fromBusPort: item.fromBusPort === undefined ? -1 : item.fromBusPort,
					toBusPort: item.toBusPort === undefined ? -1 : item.toBusPort,
					busPort: item.busPort === undefined ? -1 : item.busPort,
					// Keep the model's semantic artwork explicit on every block so
					// canvas rendering never has to infer a PiLine or other symbol
					// from a display name.
					symbolKind: key || kind,
					title: item.name || (kind === "line" ? "PiLine" : (kind === "transformer" ? "Transformer" : (kind === "source" ? "Generator" : "PQ Load"))), locked: kind === "source", removable: kind !== "source", editable: kind !== "source"})
			}
		}
		function addLineBlock(id, from, to, kind, title, offsetX, offsetY, fromPort, toPort) {
			var a = busById(from), b = busById(to)
			if (!a || !b) return
			blocks.push({kind:kind, symbolKind:kind, id:id, x:(a.x+b.x)/2+(offsetX||0), y:(a.y+b.y)/2+(offsetY||0), from:from, to:to, fromBusPort:fromPort, toBusPort:toPort, bus:"", title:title, locked:true, removable:false})
		}
		function addDeviceBlock(id, kind, title, busId, dx, dy) {
			var bus = busById(busId)
			if (bus) blocks.push({kind:kind, symbolKind:kind === "source" ? "generator" : kind, id:id, x:Math.max(0.06,Math.min(0.94,bus.x+dx)), y:Math.max(0.08,Math.min(0.92,bus.y+dy)), bus:busId, from:"", to:"", title:title, locked:true, removable:false})
		}
		append(isIeee9 ? (config.extraLines || []) : (config.lines || []), "line")
		if (isIeee9) {
							addLineBlock("baseLine54","BUS5","BUS4","line","PiLine",0,-0.11,0,1)
							addLineBlock("baseLine64","BUS6","BUS4","line","PiLine",0.085,0.13,0,0)
							addLineBlock("baseLine75","BUS7","BUS5","line","PiLine",-0.105,0.005,1,2)
							addLineBlock("baseLine96","BUS9","BUS6","line","PiLine",0.02,0.005,1,3)
							addLineBlock("baseLine78","BUS7","BUS8","line","PiLine",0.005,-0.10,3,0)
							addLineBlock("baseLine89","BUS8","BUS9","line","PiLine",0.005,-0.10,1,0)
							addLineBlock("baseTransformer14","BUS1","BUS4","transformer","Transformer",-0.095,0.035,3,2)
							addLineBlock("baseTransformer27","BUS2","BUS7","transformer","Transformer",0.225,-0.14,3,2)
							addLineBlock("baseTransformer39","BUS3","BUS9","transformer","Transformer",-0.04,-0.12,3,2)
			addDeviceBlock("baseGenerator1","source","Generator","BUS1",0,-0.14)
			addDeviceBlock("baseGenerator2","source","Generator","BUS2",0,-0.14)
			addDeviceBlock("baseGenerator3","source","Generator","BUS3",0,-0.14)
							addDeviceBlock("baseLoad5","load","PQ Load","BUS5",0.12,0)
							addDeviceBlock("baseLoad6","load","PQ Load","BUS6",0.15,0)
							addDeviceBlock("baseLoad8","load","PQ Load","BUS8",0.12,0.10)
			append(config.extraTransformers || [], "transformer")
		} else {
			var sourceBus = busById(config.sourceBus)
			if (sourceBus) blocks.push({kind:"source", symbolKind:"source", id:"source", x:Math.max(0.06,sourceBus.x-0.17), y:sourceBus.y-0.08, bus:config.sourceBus, title:"Slack source", locked:true, removable:false})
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
			if (saved) { blocks[oi].x = saved.x; blocks[oi].y = saved.y }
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
		var resolved = componentSymbolName(kind, title)
		var hint = String(symbolKind || "").toLowerCase()
		var knownArtwork = ["bus", "capacitor", "converter", "generator", "inductor", "line", "load", "motor", "resistor", "source", "switch", "transformer"]
		// CIM import may normalize a synchronous machine to a generic source
		// model. Keep that explicit semantic hint, but never let an unrelated
		// hint replace a recognized electrical model (for example a transformer
		// whose display name happens to contain "line").
		if (resolved === "source" && hint === "generator") return "generator"
		if (!resolved && knownArtwork.indexOf(hint) >= 0) return hint
		return resolved
	}
	function componentSymbolUrl(kind, title, symbolKind) {
		return componentArtworkName(kind, title, symbolKind)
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

	function connectPending(busId, busPort) {
		if (!pendingWire) return
		if (pendingWire.kind === "bus") return
		guiController.connectComponent(pendingWire.kind, pendingWire.id, busId, pendingWire.port, busPort)
		pendingWire = null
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
			guiController.loadCimDemo(rootWindow.pendingTemplateId)
			rootWindow.pendingTemplateId = ""
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "cim-import") {
			guiController.importCimFiles(rootWindow.pendingCimFiles)
			rootWindow.pendingCimFiles = []
			rootWindow.selectedComponentId = ""
			rootWindow.selectedBusId = ""
		} else if (action === "close") {
			rootWindow.allowCloseWithoutSave = true
			rootWindow.close()
		}
	}

	function saveAndContinue() {
		if (guiController.projectPath.length > 0) {
			if (guiController.saveCurrentProject()) rootWindow.continuePendingDocumentAction()
		} else {
			saveCaseDialog.open()
		}
	}

	function requestNewModel(starter) {
		rootWindow.pendingDocumentAction = starter ? "starter" : "new"
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestTemplateChange(templateId) {
		if (templateId === guiController.templateId) return
		rootWindow.pendingDocumentAction = "template"
		rootWindow.pendingTemplateId = templateId
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestCimDemoLoad(demoId) {
		rootWindow.pendingDocumentAction = "cim-demo"
		rootWindow.pendingTemplateId = demoId
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	function requestCimImport(files) {
		rootWindow.pendingDocumentAction = "cim-import"
		rootWindow.pendingCimFiles = files
		if (guiController.modified) unsavedChangesDialog.open()
		else rootWindow.continuePendingDocumentAction()
	}

	Shortcut {
		sequences: [StandardKey.Save]
		context: Qt.ApplicationShortcut
		onActivated: rootWindow.saveAndContinue()
	}
	Shortcut {
		sequences: [StandardKey.Open]
		context: Qt.ApplicationShortcut
		onActivated: openCaseDialog.open()
	}
	Shortcut {
		sequences: [StandardKey.Undo]
		context: Qt.ApplicationShortcut
		enabled: guiController.canUndo
		onActivated: guiController.undo()
	}
	Shortcut {
		sequences: [StandardKey.Find]
		 onActivated: {
			componentSearchField.forceActiveFocus()
			componentSearchField.selectAll()
		}
	}
	Shortcut {
		sequences: [StandardKey.Redo]
		context: Qt.ApplicationShortcut
		enabled: guiController.canRedo
		onActivated: guiController.redo()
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

	function startBusWire(busId, busPort) {
		pendingWire = {kind:"bus", id:busId, busPort:busPort}
	}

	function handleComponentPort(block, port) {
		if (pendingWire && pendingWire.kind === "bus") {
			guiController.connectComponent(block.kind, block.id, pendingWire.id, port, pendingWire.busPort)
			pendingWire = null
		} else {
			startWire(block, port)
		}
	}

	function canRunCase() {
		if (guiController.running) return false
		if (rootWindow.isGenericCxxExample()) return true
		var config = guiController.configuration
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
		var buses = diagramBuses()
		for (var i = 0; i < buses.length; i++) if (buses[i].id === busId) return buses[i]
		return null
	}

	function isOneTerminalBlock(block) {
		return block.kind === "load" || block.kind === "source" || block.terminalCount === 1
	}

	function onePortSide(block) {
		var bus = findBus(block.bus)
		if (!isIecSymbolStyle()) {
			if (!bus) return 0
			var dx = (bus.x - block.x) * networkCanvas.width
			var dy = (bus.y - block.y) * networkCanvas.height
			var side = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
			return rotatePortSide(side, block.rotationDeg || 0)
		}
		var busDx = bus ? (bus.x - block.x) * networkCanvas.width : -1
		var busDy = bus ? (bus.y - block.y) * networkCanvas.height : 1
		var axis = componentSymbolPortAxis(block)
		var rotationSteps = ((Math.round((block.rotationDeg || 0) / 90) % 4) + 4) % 4
		if (rotationSteps % 2) axis = axis === "horizontal" ? "vertical" : "horizontal"
		// A one-terminal model still uses an actual end of its IEC glyph. Keep
		// that terminal on the glyph's axis so a 90° rotation moves the port
		// from left/right to top/bottom with the symbol.
		if (axis === "horizontal") return busDx <= 0 ? 0 : 1
		return busDy <= 0 ? 2 : 3
	}

	function componentSymbolPortAxis(block) {
		var artwork = componentArtworkName(block.kind, block.title, block.symbolKind)
		return artwork === "source" || artwork === "generator" ? "vertical" : "horizontal"
	}

	function componentSymbolTerminalReach(block) {
		var artwork = componentArtworkName(block.kind, block.title, block.symbolKind)
		if (artwork === "source" || artwork === "generator") return 24.49
		if (artwork === "resistor" || artwork === "load" || artwork === "capacitor" || artwork === "inductor") return 35.9
		if (artwork === "switch") return 38.82
		if (artwork === "line") return 40.48
		// The square transformer asset scales to 60×60 scene pixels. Its left
		// and right winding leads end 20/49 of that width from the center.
		if (artwork === "transformer") return 24.49
		return 30
	}

	function componentPortOffset(block, port, additionalScale) {
		var side = isOneTerminalBlock(block) ? onePortSide(block) : componentPortSide(block, port)
		var reach = isIecSymbolStyle() ? componentSymbolTerminalReach(block) : (side === 0 || side === 1 ? 43 : 25)
		reach *= blockSizeScale * (additionalScale === undefined ? 1 : additionalScale)
		if (side === 0) return Qt.point(-reach, 0)
		if (side === 1) return Qt.point(reach, 0)
		if (side === 2) return Qt.point(0, -reach)
		return Qt.point(0, reach)
	}

	function componentPortPosition(block, port, additionalScale) {
		var offset = componentPortOffset(block, port, additionalScale)
		return Qt.point(block.x * networkCanvas.width + offset.x,
			block.y * networkCanvas.height + offset.y)
	}

	function componentGlyphWidth(block) {
		if (!isIecSymbolStyle()) return 88 * blockSizeScale
		var steps = ((Math.round((block.rotationDeg || 0) / 90) % 4) + 4) % 4
		return (steps % 2 ? 60 : 88) * blockSizeScale
	}

	function componentGlyphHeight(block) {
		if (!isIecSymbolStyle()) return 50 * blockSizeScale
		var steps = ((Math.round((block.rotationDeg || 0) / 90) % 4) + 4) % 4
		return (steps % 2 ? 88 : 60) * blockSizeScale
	}

	function rotatePortSide(side, rotationDeg) {
		var steps = ((Math.round(rotationDeg / 90) % 4) + 4) % 4
		for (var i = 0; i < steps; ++i) side = [2, 3, 1, 0][side]
		return side
	}

	function onePortBusSide(block) {
		var side = onePortSide(block)
		return [1, 0, 3, 2][side]
	}

	function componentPortSide(block, port) {
		if (block.terminalCount > 2) return rotatePortSide(port % 4, block.rotationDeg || 0)
		if (isIecSymbolStyle()) {
			var firstSide = componentSymbolPortAxis(block) === "vertical" ? 2 : 0
			var side = port === 0 ? firstSide : [1, 0, 3, 2][firstSide]
			return rotatePortSide(side, block.rotationDeg || 0)
		}
		var busId = isOneTerminalBlock(block) ? block.bus : (block.connections ? block.connections[0] : block.from)
		var bus = findBus(busId)
		var firstSide = 0
		if (bus) {
			var dx = (bus.x - block.x) * networkCanvas.width
			var dy = (bus.y - block.y) * networkCanvas.height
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
		var focused = activeFocusItem
		while (focused) {
			if (focused instanceof TextField || focused instanceof TextArea ||
				focused instanceof TextInput || focused instanceof SpinBox ||
				focused instanceof ComboBox)
				return false
			focused = focused.parent
		}
		return true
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
		contextCanvasPosition = Qt.point(x / Math.max(1, networkCanvas.width), y / Math.max(1, networkCanvas.height))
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

	function fitCanvasView() {
		networkCanvas.scaleFactor = rootWindow.largeNetworkView() ? 0.3 : 0.9
		Qt.callLater(function() { canvasViewport.contentX = 0; canvasViewport.contentY = 0 })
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
		var config = guiController.configuration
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
		var nativeComponents = guiController.configuration.emt3Components || [], isNative = false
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
	function themePaletteSnapshot() {
		return {window: palette.window, base: palette.base, text: palette.text,
			button: palette.button, buttonText: palette.buttonText,
			busSymbol: componentSymbolTint("bus"), loadSymbol: componentSymbolTint("load"),
			highlight: palette.highlight, placeholder: palette.placeholderText}
	}

	function selectedComponentTitle() {
		if (!selectedComponentId) return ""
		var components = guiController.configuration.emt3Components || []
		for (var i = 0; i < components.length; i++)
			if (components[i].id === selectedComponentId) return components[i].title || components[i].kind
		return ""
	}

	function paletteGroupCollapsed(group) { return collapsedPaletteGroups[group] === undefined ? true : !!collapsedPaletteGroups[group] }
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
		if (guiController.mode === "PF") return resultMetric === "Reactive power" ? "Mvar" : "MW"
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
	function genericSeries(index) {
		var list = genericSeriesList()
		return index >= 0 && index < list.length ? list[index] : ({name:"Logged signal", unit:"", values:[], times:[]})
	}
	function recordPlotRun() {
		var result = guiController.results || {}
		var runId = result.runId || ""
		if (!runId || (!((result.plotSeries || []).length) && !((result.voltagePu || []).length)) ||
			(plotRuns.length > 0 && plotRuns[0].runId === runId)) return
		var previousRuns = plotRuns.slice(0)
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
		var remappedConfigurations = plotTileConfigurations.slice(0)
		for (var ci = 0; ci < remappedConfigurations.length; ci++) {
			if (!remappedConfigurations[ci]) continue
			var config = remappedConfigurations[ci], remapped = {}
			for (var key in config) remapped[key] = config[key]
			for (var ri = 0; ri < 2; ri++) {
				var runKey = ri === 0 ? "run" : "compareRun"
				if (remapped[runKey] === undefined) continue
				var oldIndex = Number(remapped[runKey])
				if (oldIndex < 0 || oldIndex >= previousRuns.length) continue
				var previousRunId = previousRuns[oldIndex].runId, newIndex = -1
				for (var ui = 0; ui < updated.length; ui++)
					if (updated[ui].runId === previousRunId) { newIndex = ui; break }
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
			plotRuns: savedRuns,
			maximizedTile: plotWorkspaceMaximizedTile,
			leftPanelExpanded: leftPanelExpanded, rightPanelExpanded: rightPanelExpanded,
			resultsExpanded: resultsExpanded, canvasScale: networkCanvas.scaleFactor,
			canvasX: canvasViewport.contentX, canvasY: canvasViewport.contentY}
	}
	function persistProjectWorkspaceState() {
		if (!workspaceStateReady || applyingWorkspaceState) return
		guiController.setWorkspaceState(currentProjectWorkspaceState())
	}
	function restoreProjectWorkspaceState() {
		var state = guiController.workspaceState || {}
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
		if (state.tiles instanceof Array) plotTileConfigurations = state.tiles
		if (state.syncX !== undefined) plotWorkspaceSyncX = !!state.syncX
		if (state.maximizedTile !== undefined && isFinite(Number(state.maximizedTile)))
			plotWorkspaceMaximizedTile = Math.max(-1, Math.min(plotWorkspaceRows * plotWorkspaceColumns - 1, Number(state.maximizedTile)))
		if (state.leftPanelExpanded !== undefined) leftPanelExpanded = !!state.leftPanelExpanded
		if (state.rightPanelExpanded !== undefined) rightPanelExpanded = !!state.rightPanelExpanded
		if (state.resultsExpanded !== undefined) resultsExpanded = !!state.resultsExpanded
		Qt.callLater(function() {
			if (state.canvasScale !== undefined && isFinite(Number(state.canvasScale))) networkCanvas.scaleFactor = Math.max(0.25, Math.min(2.0, Number(state.canvasScale)))
			if (state.canvasX !== undefined && isFinite(Number(state.canvasX))) canvasViewport.contentX = Math.max(0, Number(state.canvasX))
			if (state.canvasY !== undefined && isFinite(Number(state.canvasY))) canvasViewport.contentY = Math.max(0, Number(state.canvasY))
			rootWindow.applyingWorkspaceState = false
			rootWindow.workspaceStateReady = true
		})
	}
	function workspaceRunLabels() {
		var labels = []
		for (var i = 0; i < plotRuns.length; i++)
			labels.push("Run " + plotRuns[i].sequence + " · " + plotRuns[i].mode)
		return labels
	}
	function workspaceRunResult(index) {
		if (index >= 0 && index < plotRuns.length) {
			var run = plotRuns[index]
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
		return index >= 0 && index < plotRuns.length ? plotRuns[index].mode : guiController.mode
	}
	function workspaceSignals(index) {
		var result = workspaceRunResult(index), mode = workspaceRunMode(index), list = []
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
		if (!plotRuns.length) return "Run a simulation to populate the workspace"
		var runIndex = tileConfiguration(index).run
		if (runIndex >= 0 && runIndex < plotRuns.length && !plotRuns[runIndex].available)
			return "Archived results are unavailable. Run the simulation again."
		if (runIndex >= 0 && runIndex < plotRuns.length && !plotRuns[runIndex].loaded)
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
		if (config.compareRun >= 0 && config.compareRun < plotRuns.length &&
			!primary.barProfile && config.compareRun !== config.run) {
			var compareSignals = workspaceSignals(config.compareRun), match = -1
			for (var i = 0; i < compareSignals.length; i++)
				if (compareSignals[i].name === primary.name && compareSignals[i].unit === primary.unit) { match = i; break }
			if (match >= 0) overlays.push({name: "Run " + plotRuns[config.compareRun].sequence,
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
		var list = [], seen = {}, config = guiController.configuration, buses = {}
		var busList = config.buses || []
		for (var bi = 0; bi < busList.length; bi++) buses[busList[bi].id] = true
		function supportsMechanicalGeneratorSetpoint(kind) {
			return ["synchronous-generator-transient-stability", "synchronous-generator-3vbr",
				"synchronous-generator-4vbr", "synchronous-generator-5vbr",
				"synchronous-generator-6avbr", "synchronous-generator-6bvbr",
				"synchronous-generator-vbr", "synchronous-generator-dq-ode",
				"synchronous-generator-dq-trapezoidal", "synchronous-generator-4pcm"].includes(kind)
		}
		function add(component, kind, category) {
			var id = component.id || ""
			var connections = component.connections || []
			var isSwitch = kind === "switch" || kind === "series-switch"
			var isLoad = kind === "load" || kind === "pq-load" || kind === "rx-load"
			var isSetpointInverter = ["vsi-average-dq", "ssn-gfm"].includes(kind) && guiController.mode === "EMT"
			var isSetpointGenerator = guiController.templateId === "emt3-canvas" && guiController.mode === "EMT" && supportsMechanicalGeneratorSetpoint(kind)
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
		if (type === "setpoint" && guiController.mode === "EMT") {
			var generators = config.generators || []
			for (var g = 0; g < generators.length; g++) {
				if (generators[g].modelKind === "ssn-gfm")
					add(generators[g], "ssn-gfm")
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
			if (targets[i].kind === "generator") return [{key:"activePowerW", label:"Mechanical power setpoint · W"}]
			if (targets[i].kind === "inverter") return [{key:"activePowerW", label:"Active power · W"},{key:"reactivePowerVar", label:"Reactive power · var"}]
		}
		return [{key:"activePowerW",label:"Active power · W"},{key:"reactivePowerVar",label:"Reactive power · var"}]
	}
	function eventValueLabel(type, targetId, parameter) {
		if (parameter === "voltageV") return "Voltage setpoint · V"
		var options = eventParameters(type, targetId)
		for (var i = 0; i < options.length; i++)
			if (options[i].key === parameter) return options[i].label
		return parameter === "reactivePowerVar" ? "Reactive power · var" : "Active power · W"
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
						MenuItem { text: "Open…"; onTriggered: openCaseDialog.open() }
						MenuItem { text: "Save"; onTriggered: rootWindow.saveAndContinue() }
						MenuItem { text: "Save As…"; onTriggered: saveCaseDialog.open() }
					}
				}
				ToolButton {
					objectName: "editMenuButton"
					text: "Edit ▾"
					onClicked: editMenuPopup.open()
					Menu {
						id: editMenuPopup
						objectName: "editMenu"
						MenuItem { text: "Undo"; enabled: guiController.canUndo; onTriggered: guiController.undo() }
						MenuItem { text: "Redo"; enabled: guiController.canRedo; onTriggered: guiController.redo() }
				}
				}
				ToolButton {
					objectName: "viewMenuButton"
					text: "View ▾"
					onClicked: viewMenuPopup.open()
					Menu {
						id: viewMenuPopup
						objectName: "viewMenu"
						Menu {
							title: "Layout"
							objectName: "viewLayoutMenu"
							MenuItem { objectName: "viewLayoutQuadratic"; text: "Quadratic"; checkable: true; checked: rootWindow.layoutMode === "Quadratic"; onTriggered: rootWindow.selectTopologyLayout("Quadratic") }
							MenuItem { objectName: "viewLayoutLeftToRight"; text: "Left to right"; checkable: true; checked: rootWindow.layoutMode === "Left to right"; onTriggered: rootWindow.selectTopologyLayout("Left to right") }
							MenuItem { objectName: "viewLayoutTopToBottom"; text: "Top to bottom"; checkable: true; checked: rootWindow.layoutMode === "Top to bottom"; onTriggered: rootWindow.selectTopologyLayout("Top to bottom") }
						}
						MenuItem { text: "Auto layout"; enabled: !guiController.layouting && !rootWindow.isEmtCanvas() && (!guiController.running || !rootWindow.isGenericCxxExample()); onTriggered: rootWindow.performAutoLayout() }
						MenuSeparator {}
						MenuItem { text: "Fit to view"; onTriggered: rootWindow.fitCanvasView() }
						MenuItem { text: "Reset zoom"; onTriggered: { networkCanvas.scaleFactor = 1.0; canvasViewport.contentX = 0; canvasViewport.contentY = 0 } }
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
							title: "Load built-in CIM demo"
							MenuItem { text: "IEEE 9-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee9") }
							MenuItem { text: "IEEE 39-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee39") }
							MenuItem { text: "IEEE 118-bus"; onTriggered: rootWindow.requestCimDemoLoad("ieee118") }
						}
						MenuSeparator {}
						MenuItem { text: "Import CIM network…"; onTriggered: importCimDialog.open() }
						MenuItem { text: "Export current network as CIM…"; onTriggered: exportCimDialog.open() }
					}
				}
				Button { objectName: "eventsPanelButton"; text: "Events"; highlighted: rootWindow.eventsPanelOpen; onClicked: { if (eventsPopup.visible) eventsPopup.close(); else { settingsPopup.close(); eventsPopup.open() } } }
				Button { objectName: "settingsPanelButton"; text: "Settings"; highlighted: rootWindow.settingsPanelOpen; onClicked: { if (settingsPopup.visible) settingsPopup.close(); else { eventsPopup.close(); settingsPopup.open() } } }
				ComboBox {
					id: modeBox
					visible: !rootWindow.isGenericCxxExample()
					Layout.preferredWidth: rootWindow.compact ? 80 : 138
					model: ["PF", "DP", "EMT"]
					currentIndex: model.indexOf(guiController.mode)
					onActivated: guiController.mode = currentText
					ToolTip.text: "Choose the intended simulation domain"
					ToolTip.visible: hovered
				}
				Label { visible: !rootWindow.compact; text: "C++ case"; color: rootWindow.colorMuted; font.pixelSize: 10 }
				ComboBox {
					id: templateBox
					Layout.preferredWidth: rootWindow.compact ? 130 : 230
					model: guiController.templates.filter(function(item) { return item.pickerVisible !== false })
					textRole: "name"
					currentIndex: {
						for (var i = 0; i < model.length; i++)
							if (model[i].id === guiController.templateId) return i
						return 0
					}
					onActivated: rootWindow.requestTemplateChange(model[currentIndex].id)
					ToolTip.text: "C++ source: " + (currentIndex >= 0 ? model[currentIndex].source : "")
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
						text: String(guiController.configuration.timeStepSeconds || (guiController.mode === "DP" ? 0.001 : 0.00005))
						validator: DoubleValidator { bottom: 0.000000001; top: 10; decimals: 9 }
						Accessible.name: "Simulation time step in seconds"
						ToolTip.text: "Simulation time step in seconds"; ToolTip.visible: hovered
						onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("timeStepSeconds", Number(text))
						onEditingFinished: rootWindow.applyConfigurationValue("timeStepSeconds", Number(text))
						onAccepted: focus = false
					}
					Label {
						text: "Runtime"; color: rootWindow.colorMuted; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationDurationInput"
						Layout.preferredWidth: rootWindow.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String(guiController.configuration.simulationTimeSeconds || 0.1)
						validator: DoubleValidator { bottom: 0.000000001; top: 100000; decimals: 9 }
						Accessible.name: "Simulation duration in seconds"
						ToolTip.text: "Simulation duration in seconds"; ToolTip.visible: hovered
						onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("simulationTimeSeconds", Number(text))
						onEditingFinished: rootWindow.applyConfigurationValue("simulationTimeSeconds", Number(text))
						onAccepted: focus = false
					}
				}
				Item { visible: !rootWindow.compact; Layout.fillWidth: true }
				Rectangle {
					visible: !rootWindow.compact
					Layout.preferredWidth: 120; Layout.preferredHeight: 28; radius: 6
					color: rootWindow.colorAccentSoft
					RowLayout { anchors.centerIn: parent; spacing: 6
						Rectangle { width: 6; height: 6; radius: 3; color: rootWindow.colorAccent }
							Label { text: "DPSIM"; color: rootWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.5 }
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
					visible: rootWindow.leftPanelExpanded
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
						ListView {
							objectName: "componentPaletteRepeater"
							visible: !rootWindow.isGenericCxxExample()
							Layout.fillWidth: true; Layout.fillHeight: true
							clip: true; spacing: 0
							ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
							model: [{kind:"bus", title:"Bus", mark:"B", group:"Network"}].concat(guiController.emt3Components)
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
									Label { text: modelData.title; color: rootWindow.colorText; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight; ToolTip.text: modelData.model || modelData.title }
									Label { text: "⠿"; color: rootWindow.colorMuted; font.pixelSize: 16 }
								}
								MouseArea {
									anchors.fill: parent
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
							Label { text: rootWindow.isEmtCanvas() ? "Blank 3-phase EMT network" : (rootWindow.isGenericCxxExample() ? rootWindow.currentTemplate().name : (guiController.templateId === "ieee9-pf" ? "IEEE 9-bus network" : (guiController.templateId === "cim-import" ? (guiController.configuration.demoName || "Imported CIM demo network") : "Editable network"))); color: rootWindow.colorText; font.pixelSize: 15; font.weight: Font.DemiBold }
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
							Button { text: "−"; onClicked: networkCanvas.scaleFactor = Math.max(0.25, networkCanvas.scaleFactor - 0.1) }
							Label { text: Math.round(networkCanvas.scaleFactor * 100) + "%"; color: rootWindow.colorMuted; font.pixelSize: 10 }
							Button { text: "+"; onClicked: networkCanvas.scaleFactor = Math.min(2.0, networkCanvas.scaleFactor + 0.1) }
						}
						Rectangle {
							id: diagram
							Layout.fillWidth: true; Layout.fillHeight: true; radius: 10
							color: rootWindow.colorPanel; border.color: rootWindow.colorLine
							property real scaleFactor: 0.9
				property int overviewBusCount: (guiController.configuration.buses || []).length
				property int overviewColumns: Math.max(1, Math.ceil(Math.sqrt(overviewBusCount)))
				property int overviewRows: Math.max(1, Math.ceil(overviewBusCount / overviewColumns))
				property real layoutWidth: rootWindow.largeNetworkView() ? Math.max(canvasViewport.width, overviewColumns * 520, guiController.configuration.diagramCanvasWidth || 0) : Math.max(1600, canvasViewport.width)
				property real layoutHeight: rootWindow.largeNetworkView() ? Math.max(canvasViewport.height, overviewRows * 360, guiController.configuration.diagramCanvasHeight || 0) : Math.max(900, canvasViewport.height)
				Component.onCompleted: {
					if (rootWindow.largeNetworkView()) scaleFactor = 0.3
					if (!rootWindow.isEmtCanvas()) guiController.autoLayoutAsync(rootWindow.layoutMode, networkCanvas.width, networkCanvas.height)
				}
							Flickable {
								id: canvasViewport
				objectName: "canvasViewport"
								anchors.fill: parent; anchors.margins: 12
								clip: true
								boundsBehavior: Flickable.StopAtBounds
								flickableDirection: Flickable.HorizontalAndVerticalFlick
								contentWidth: Math.max(width, diagram.layoutWidth * diagram.scaleFactor)
								contentHeight: Math.max(height, diagram.layoutHeight * diagram.scaleFactor)
								ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
								ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
								Item {
									id: canvasScene
									width: diagram.layoutWidth; height: diagram.layoutHeight
									scale: diagram.scaleFactor
									transformOrigin: Item.TopLeft
									x: Math.max(0, (canvasViewport.contentWidth - width * scale) / 2)
									y: Math.max(0, (canvasViewport.contentHeight - height * scale) / 2)
									Canvas {
										id: gridCanvas
										x: 0; y: 0; width: canvasScene.width; height: canvasScene.height
										onPaint: {
											var ctx = getContext("2d"); ctx.reset()
											ctx.setLineDash([3, 7]); ctx.lineWidth = 1
											ctx.strokeStyle = rootWindow.dark ? "#273442" : "#e4e9ef"
											for (var gx = 18; gx < width; gx += 28) { ctx.beginPath(); ctx.moveTo(gx, 0); ctx.lineTo(gx, height); ctx.stroke() }
											for (var gy = 10; gy < height; gy += 28) { ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(width, gy); ctx.stroke() }
										}
										onWidthChanged: requestPaint()
										onHeightChanged: requestPaint()
									}
							Canvas {
								id: networkCanvas
								objectName: "networkCanvas"
				property int overviewBusCount: rootWindow.largeNetworkView() ? rootWindow.diagramBuses().length : 0
				property int overviewComponentCount: rootWindow.largeNetworkView() ? rootWindow.componentBlocks().length : 0
								x: 0; y: 0; width: canvasScene.width; height: canvasScene.height
								z: 1
								property alias scaleFactor: diagram.scaleFactor
								onPaint: {
									var ctx = getContext("2d"); ctx.reset()
									if (rootWindow.largeNetworkView()) {
										var cfg = guiController.configuration
										var buses = cfg.buses || [], points = {}
									var blocks = rootWindow.componentBlocks(), centers = {}
										for (var bi = 0; bi < buses.length; bi++) points[buses[bi].id] = {x:buses[bi].x * width, y:buses[bi].y * height}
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
											centers[block.id] = {x:block.x * width, y:block.y * height}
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
											var color = block.kind === "transformer" || block.kind === "source"
												? (rootWindow.dark ? "#6398d7" : "#467fc2")
												: (rootWindow.dark ? "#3d9f91" : "#188b7c")
							var glyphScale = rootWindow.canvasGlyphScale()
							var start
							if (rootWindow.isIecSymbolStyle()) {
								// The IEC bus is a horizontal bar. Every connection lands on
								// its visible line instead of an invisible top/bottom box edge.
								var barHalfWidth = 32 * glyphScale * rootWindow.blockSizeScale
								start = {x: busPoint.x + Math.max(-barHalfWidth,
									Math.min(barHalfWidth, componentPoint.x - busPoint.x)), y: busPoint.y}
							} else start = rectangleEdge(busPoint, componentPoint, 56, 26)
							var end = rootWindow.isIecSymbolStyle()
								? rootWindow.componentPortPosition(block, terminal, glyphScale)
								: rectangleEdge(componentPoint, busPoint, 43, 20)
											var route = routes[block.id + "|" + busId]
											ctx.beginPath(); ctx.moveTo(start.x, start.y)
											if (route && route.length >= 2) {
												for (var ri = 0; ri < route.length; ri++)
													ctx.lineTo(route[ri].x * width, route[ri].y * height)
											} else {
												var midX = (start.x + end.x) / 2
												ctx.lineTo(midX, start.y); ctx.lineTo(midX, end.y)
											}
											ctx.lineTo(end.x, end.y); ctx.strokeStyle = color
											ctx.lineWidth = 1.5; ctx.setLineDash(block.kind === "transformer" ? [6, 4] : []); ctx.stroke(); ctx.setLineDash([])
										}
										for (var wi = 0; wi < blocks.length; wi++) {
											var wiredBlock = blocks[wi]
											if (wiredBlock.from && wiredBlock.to) {
								drawConnection(wiredBlock, wiredBlock.from, 0)
								drawConnection(wiredBlock, wiredBlock.to, 1)
							} else if (wiredBlock.bus) drawConnection(wiredBlock, wiredBlock.bus, 0)
										}
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ci2 = 0; ci2 < blocks.length; ci2++) {
											var component = blocks[ci2], componentCenter = centers[component.id]
											if (!componentCenter) continue
											var componentWidth = 86, componentHeight = 40
											var componentColor = component.kind === "source" || component.kind === "transformer"
												? (rootWindow.dark ? "#6398d7" : "#467fc2")
												: (rootWindow.dark ? "#3d9f91" : "#188b7c")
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
										ctx.textAlign = "center"; ctx.textBaseline = "middle"
										for (var ni = 0; ni < buses.length; ni++) {
											var node = buses[ni], point = points[node.id]
											var busWidth = 112, busHeight = 52
							if (!rootWindow.isIecSymbolStyle()) {
								roundedRect(point.x - busWidth / 2, point.y - busHeight / 2, busWidth, busHeight, 6)
								ctx.fillStyle = node.id === rootWindow.selectedBusId ? rootWindow.colorAccentSoft : rootWindow.colorPanel; ctx.fill()
								ctx.lineWidth = 2; ctx.strokeStyle = node.id === rootWindow.selectedBusId ? rootWindow.colorAccent : rootWindow.colorBlue; ctx.stroke()
								ctx.fillStyle = rootWindow.colorText; ctx.font = "17px sans-serif"; ctx.fillText(node.name || node.id, point.x, point.y, busWidth - 8)
							}
										}
										ctx.fillStyle = rootWindow.colorMuted; ctx.font = "10px sans-serif"; ctx.textAlign = "left"; ctx.fillText("Large network · click a bus to inspect", 10, 14)
										return
									}
									var busesForPaint = rootWindow.applyDragPreview(rootWindow.diagramBuses(), "bus")
									var blocksForPaint = rootWindow.applyDragPreview(rootWindow.componentBlocks(), "component")
										var genericTopology = guiController.configuration.genericTopology || guiController.results.topology || {}
									var routesForPaint = rootWindow.dragPreview ? {} : (rootWindow.isGenericCxxExample() ? (genericTopology.routes || {}) : (guiController.configuration.diagramRoutes || {}))
									function busPort(busId, nearX, nearY, explicitPort) {
										for (var bi = 0; bi < busesForPaint.length; bi++) {
											var bus = busesForPaint[bi]
											if (bus.id === busId) {
								if (rootWindow.isIecSymbolStyle()) {
									var barHalfWidth = 32 * rootWindow.blockSizeScale
									var projectedX = nearX * width
									return {x: Math.max(bus.x * width - barHalfWidth,
										Math.min(bus.x * width + barHalfWidth, projectedX)), y: bus.y * height}
								}
												var port = explicitPort
												if (port === undefined || port < 0 || port > 3) {
									var dx = (nearX - bus.x) * width, dy = (nearY - bus.y) * height
													port = Math.abs(dx) >= Math.abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3)
												}
								if (port === 0) return {x:bus.x * width - 32, y:bus.y * height}
								if (port === 1) return {x:bus.x * width + 32, y:bus.y * height}
								if (port === 2) return {x:bus.x * width, y:bus.y * height - 17}
								return {x:bus.x * width, y:bus.y * height + 17}
											}
										}
										return null
									}
									function cable(a, b, color, route) {
										if (!a || !b) return
										ctx.beginPath(); ctx.moveTo(a.x, a.y)
						if (route && route.length >= 2) {
							// Preserve the renderer's orthogonal bends and connect them
							// to the GUI's movable component and bus ports.
							for (var ri = 0; ri < route.length; ri++) ctx.lineTo(route[ri].x * width, route[ri].y * height)
										} else {
											var dx = b.x - a.x, dy = b.y - a.y
											if (Math.abs(dx) >= Math.abs(dy)) {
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
						var offset = rootWindow.componentPortOffset(block, terminal)
						return {x:block.x * width + offset.x, y:block.y * height + offset.y}
									}
									ctx.setLineDash([]); ctx.lineWidth = 1.5
									for (var wi = 0; wi < blocksForPaint.length; wi++) {
										var block = blocksForPaint[wi], cx = block.x * width, cy = block.y * height
										if (rootWindow.isOneTerminalBlock(block)) {
											var endpoint = componentPort(block, 0)
											var busSide = block.busPort === undefined || block.busPort < 0 ? rootWindow.onePortBusSide(block) : block.busPort
												cable(busPort(block.bus, block.x, block.y, busSide), endpoint, block.kind === "source" ? (rootWindow.dark ? "#7eb8ff" : "#286bb4") : (rootWindow.dark ? "#54c8b0" : "#087e70"), routesForPaint[block.id + "|" + block.bus])
										}
										else {
											var color = block.kind === "transformer" ? (rootWindow.dark ? "#7eb8ff" : "#286bb4") : (rootWindow.dark ? "#54c8b0" : "#087e70")
										cable(busPort(block.from, block.x, block.y, block.fromBusPort), componentPort(block, 0), color, routesForPaint[block.id + "|" + block.from])
												cable(busPort(block.to, block.x, block.y, block.toBusPort), componentPort(block, 1), color, routesForPaint[block.id + "|" + block.to])
												if (block.emt3 && block.connections) {
													for (var terminal = 2; terminal < block.connections.length; terminal++)
														cable(busPort(block.connections[terminal], block.x, block.y), componentPort(block, terminal), color, null)
												}
										}
									}
								}
							Repeater {
								model: rootWindow.largeNetworkView() && rootWindow.isIecSymbolStyle() ? guiController.configuration.buses || [] : []
								z: 3.2
								delegate: Item {
									property var bus: modelData
									property real glyphScale: rootWindow.canvasGlyphScale()
									width: 88 * glyphScale; height: 54 * glyphScale
									x: networkCanvas.x + bus.x * networkCanvas.width - width / 2
									y: networkCanvas.y + bus.y * networkCanvas.height - height / 2
									SymbolImage { anchors.centerIn: parent; width: 88 * parent.glyphScale; height: 54 * parent.glyphScale; source: rootWindow.componentSymbolUrl("bus"); tint: rootWindow.componentSymbolTint("bus") }
									Label { anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; text: bus.name || bus.id; color: rootWindow.colorText; font.pixelSize: 12 * rootWindow.canvasFontScale * parent.glyphScale; font.weight: Font.DemiBold }
								}
							}
							Repeater {
								model: rootWindow.largeNetworkView() && rootWindow.isIecSymbolStyle() ? rootWindow.componentBlocks() : []
								z: 3.3
								delegate: Item {
									property var block: modelData
									property real glyphScale: rootWindow.canvasGlyphScale()
									width: rootWindow.componentGlyphWidth(block) * glyphScale
									height: rootWindow.componentGlyphHeight(block) * glyphScale
									x: networkCanvas.x + block.x * networkCanvas.width - width / 2
									y: networkCanvas.y + block.y * networkCanvas.height - height / 2
										SymbolImage { anchors.centerIn: parent; width: 88 * rootWindow.blockSizeScale * parent.glyphScale; height: 60 * rootWindow.blockSizeScale * parent.glyphScale; source: rootWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind); tint: rootWindow.componentSymbolTint(block.kind, block.title, block.symbolKind); symbolRotation: block.rotationDeg || 0 }
										Label { anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.bottom; text: block.title || block.id; color: rootWindow.colorText; font.pixelSize: 11 * rootWindow.canvasFontScale * parent.glyphScale; font.weight: Font.DemiBold; elide: Text.ElideRight; width: Math.max(parent.width, 88 * parent.glyphScale); horizontalAlignment: Text.AlignHCenter }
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
								Connections {
									target: rootWindow
									function onDarkChanged() { gridCanvas.requestPaint(); networkCanvas.requestPaint() }
								}
								Connections {
									target: guiController
									function onCanvasAppearanceChanged() { networkCanvas.requestPaint() }
								function onConfigurationChanged() {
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
										if (rootWindow.isGenericCxxExample()) {
											rootWindow.selectedBusId = ""
											rootWindow.selectedName = rootWindow.currentTemplate().name
											networkCanvas.requestPaint()
											return
										}
												diagram.scaleFactor = rootWindow.largeNetworkView() ? 0.3 : 0.9
									Qt.callLater(function() { canvasViewport.contentX = 0; canvasViewport.contentY = 0 })
										if (guiController.templateId !== "ieee9-pf") rootWindow.selectNode(guiController.configuration.buses[0].id, guiController.configuration.buses[0].name)
										else rootWindow.selectNode("BUS5", "Bus 5")
					Qt.callLater(function() {
						if (!rootWindow.isEmtCanvas() && !rootWindow.isGenericCxxExample())
							guiController.autoLayoutAsync(rootWindow.layoutMode, networkCanvas.width, networkCanvas.height)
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
										width: 76 * rootWindow.blockSizeScale; height: 46 * rootWindow.blockSizeScale
						x: networkCanvas.x + bus.x * networkCanvas.width - width/2
						y: networkCanvas.y + bus.y * networkCanvas.height - height/2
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
									anchors.centerIn: parent; width: 88 * rootWindow.blockSizeScale; height: 54 * rootWindow.blockSizeScale
									source: rootWindow.componentSymbolUrl("bus"); tint: rootWindow.componentSymbolTint("bus")
								}
									Label {
									visible: rootWindow.isIecSymbolStyle()
									anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top
									text: bus.name || bus.id; color: rootWindow.colorText
									font.pixelSize: 9 * rootWindow.canvasFontScale; font.weight: Font.DemiBold
								}
										Rectangle { x: 2; anchors.verticalCenter: parent.verticalCenter; width: 8; height: 8; radius: 4; color: rootWindow.colorBlue; border.color: rootWindow.colorPanel; z: 4 }
										Rectangle { x: parent.width - 10; anchors.verticalCenter: parent.verticalCenter; width: 8; height: 8; radius: 4; color: rootWindow.colorBlue; border.color: rootWindow.colorPanel; z: 4 }
										Rectangle { visible: !rootWindow.isIecSymbolStyle(); anchors.horizontalCenter: parent.horizontalCenter; y: 2; width: 8; height: 8; radius: 4; color: rootWindow.colorBlue; border.color: rootWindow.colorPanel; z: 4 }
										Rectangle { visible: !rootWindow.isIecSymbolStyle(); anchors.horizontalCenter: parent.horizontalCenter; y: parent.height - 10; width: 8; height: 8; radius: 4; color: rootWindow.colorBlue; border.color: rootWindow.colorPanel; z: 4 }
										MouseArea {
											id: busMouseArea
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
													if (pressed && !rootWindow.dragCommitInProgress) rootWindow.previewDraggedBlock("bus", bus.id,
														(nodeDelegate.x + nodeDelegate.width / 2 - networkCanvas.x) / networkCanvas.width,
														(nodeDelegate.y + nodeDelegate.height / 2 - networkCanvas.y) / networkCanvas.height)
												}
							drag.minimumX: -nodeDelegate.width / 2
							drag.maximumX: networkCanvas.width - nodeDelegate.width / 2
							drag.minimumY: -nodeDelegate.height / 2
							drag.maximumY: networkCanvas.height - nodeDelegate.height / 2
												onPositionChanged: updateWirePreview()
											onReleased: {
											rootWindow.dragCommitInProgress = true
											rootWindow.finishDraggedBlock()
							if (Math.abs(nodeDelegate.x - pressDelegateX) > 2.0 || Math.abs(nodeDelegate.y - pressDelegateY) > 2.0)
								guiController.moveBus(bus.id, (nodeDelegate.x + nodeDelegate.width / 2 - networkCanvas.x) / networkCanvas.width,
									(nodeDelegate.y + nodeDelegate.height / 2 - networkCanvas.y) / networkCanvas.height)
											}
											onCanceled: rootWindow.finishDraggedBlock()
									onClicked: function(mouse) {
											if (mouse.button === Qt.RightButton) {
												rootWindow.openBusContextMenu(bus.id, bus.name, busMouseArea, mouse.x, mouse.y)
											} else rootWindow.selectNode(bus.id, bus.name)
										}
										ToolTip.text: rootWindow.pendingWire ? "Connect here" : bus.name + " · drag to rearrange · right-click to remove added buses"; ToolTip.visible: containsMouse
										}
										Repeater {
											model: rootWindow.isIecSymbolStyle() ? [0, 1] : [0, 1, 2, 3]
											delegate: MouseArea {
												property int portIndex: modelData
												width: 20; height: 20; cursorShape: Qt.CrossCursor
												x: portIndex === 0 ? -4 : (portIndex === 1 ? parent.width - 16 : parent.width / 2 - 10)
												y: portIndex === 2 ? -4 : (portIndex === 3 ? parent.height - 16 : parent.height / 2 - 10)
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
						x: networkCanvas.x + block.x * networkCanvas.width - width / 2
						y: networkCanvas.y + block.y * networkCanvas.height - height / 2
									onXChanged: componentMouseArea.updateWirePreview()
									onYChanged: componentMouseArea.updateWirePreview()
										Rectangle {
										anchors.centerIn: parent; width: 76 * rootWindow.blockSizeScale; height: 38 * rootWindow.blockSizeScale; radius: 7
									visible: !rootWindow.isIecSymbolStyle()
										rotation: block.rotationDeg || 0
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
												anchors.centerIn: parent; width: 88 * rootWindow.blockSizeScale; height: 60 * rootWindow.blockSizeScale
										source: rootWindow.componentSymbolUrl(block.kind, block.title, block.symbolKind); tint: rootWindow.componentSymbolTint(block.kind, block.title, block.symbolKind)
										symbolRotation: block.rotationDeg || 0
									}
									Label {
										visible: rootWindow.isIecSymbolStyle()
										anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.bottom
										text: block.title || block.id; color: rootWindow.colorText
										font.pixelSize: 8 * rootWindow.canvasFontScale; font.weight: Font.DemiBold
										elide: Text.ElideRight; width: parent.width; horizontalAlignment: Text.AlignHCenter
									}
										Repeater {
										model: rootWindow.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
										delegate: Item {
											property int terminal: index
											property var portOffset: rootWindow.componentPortOffset(block, terminal)
											width: 28; height: 28
											x: parent.width / 2 + portOffset.x - width / 2
											y: parent.height / 2 + portOffset.y - height / 2
											z: 5
											Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: block.kind === "transformer" || block.kind === "source" ? rootWindow.colorBlue : rootWindow.colorAccent }
											MouseArea {
												anchors.fill: parent; visible: !block.locked
												cursorShape: Qt.CrossCursor
												onClicked: rootWindow.handleComponentPort(block, terminal)
												ToolTip.text: "Connect terminal " + (terminal + 1) + " to a bus"; ToolTip.visible: containsMouse
											}
										}
									}
									MouseArea {
										id: componentMouseArea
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
											if (pressed && !rootWindow.dragCommitInProgress) rootWindow.previewDraggedBlock("component", block.id,
												(componentDelegate.x + componentDelegate.width/2 - networkCanvas.x) / networkCanvas.width,
												(componentDelegate.y + componentDelegate.height/2 - networkCanvas.y) / networkCanvas.height)
										}
										drag.minimumX: -componentDelegate.width / 2
										drag.maximumX: networkCanvas.width - componentDelegate.width / 2
										drag.minimumY: -componentDelegate.height / 2
										drag.maximumY: networkCanvas.height - componentDelegate.height / 2
										onPositionChanged: updateWirePreview()
										onReleased: {
										rootWindow.dragCommitInProgress = true
										rootWindow.finishDraggedBlock()
							if (Math.abs(componentDelegate.x - pressDelegateX) > 2.0 || Math.abs(componentDelegate.y - pressDelegateY) > 2.0)
								guiController.moveComponent(block.kind, block.id,
									(componentDelegate.x + componentDelegate.width/2 - networkCanvas.x) / networkCanvas.width,
									(componentDelegate.y + componentDelegate.height/2 - networkCanvas.y) / networkCanvas.height)
										}
										onCanceled: rootWindow.finishDraggedBlock()
							onClicked: function(mouse) {
							if (mouse.button === Qt.RightButton)
								rootWindow.openComponentContextMenu(block, componentMouseArea, mouse.x, mouse.y)
							else if (mouse.button === Qt.LeftButton) rootWindow.selectComponent(block)
										}
						ToolTip.text: block.removable ? "Drag to move · right-click for actions" : "Drag to move · right-click for actions"; ToolTip.visible: containsMouse
									}
							}
			}
							MouseArea {
								objectName: "largeNetworkHitArea"
								x: networkCanvas.x; y: networkCanvas.y
								width: networkCanvas.width; height: networkCanvas.height
								visible: rootWindow.largeNetworkView(); z: 4
								acceptedButtons: Qt.LeftButton | Qt.RightButton
								onClicked: function(mouse) {
									if (mouse.button === Qt.RightButton) {
										var block = rootWindow.nearestLargeComponent(mouse.x, mouse.y)
										if (block) rootWindow.openComponentContextMenu(block, this, mouse.x, mouse.y)
										else rootWindow.openCanvasContextMenu(this, mouse.x, mouse.y)
										return
									}
									rootWindow.selectNearestLargeBus(mouse.x, mouse.y)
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
					visible: rootWindow.rightPanelExpanded
					SplitView.preferredWidth: rootWindow.compact ? 200 : 246; SplitView.minimumWidth: rootWindow.compact ? 180 : 190; SplitView.maximumWidth: 360
					color: rootWindow.colorPanel
					ScrollView {
						anchors.fill: parent
						clip: true
						contentWidth: availableWidth
						ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
						ColumnLayout {
							width: parent.width; spacing: 12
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
						Label { visible: rootWindow.selectedComponentId !== "" && ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId); text: "Component parameters and setpoints"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 3 }
						Repeater {
							model: rootWindow.selectedComponentId !== "" && ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(guiController.templateId) ? rootWindow.selectedParameterRows() : []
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
									onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, Number(text) / modelData.displayFactor)
									onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, Number(text) / modelData.displayFactor)
									onAccepted: focus = false
								}
								Label { visible: !modelData.editable && !modelData.booleanValue; Layout.fillWidth: true; text: modelData.displayValue; color: rootWindow.colorText; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
							}
						}
						Label { visible: rootWindow.isGenericCxxExample(); text: rootWindow.selectedComponentId ? "Selected native block" : "C++ source example"; color: rootWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: rootWindow.isGenericCxxExample(); text: rootWindow.currentTemplate() ? rootWindow.currentTemplate().source : ""; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
						Label { visible: rootWindow.isGenericCxxExample(); text: "This executable keeps its original simulation setup. PF/DP/EMT selection and model editing are currently supported by the editable GUI templates."; color: rootWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Label { visible: rootWindow.isEmtCanvas(); text: "Blank 3-phase EMT case"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold }
						Label { visible: rootWindow.isEmtCanvas(); text: "Frequency · Hz"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(guiController.configuration.frequencyHz || 50)
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("frequencyHz", Number(text))
							onEditingFinished: rootWindow.applyConfigurationValue("frequencyHz", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas(); text: "Nominal bus voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(guiController.configuration.nominalVoltageV || 400)
							validator: DoubleValidator { bottom: 0.000001; top: 1000000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("nominalVoltageV", Number(text))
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
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentName(rootWindow.selectedComponentId, text)
							onEditingFinished: rootWindow.applyComponentName(rootWindow.selectedComponentId, text)
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(rootWindow.selectedComponentKind); text: "Line voltage · V RMS"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("voltageV", guiController.configuration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "voltageV", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "voltageV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "voltage-source-norton"; text: "Norton source resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "voltage-source-norton"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", 0.1))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratedApparentPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedApparentPowerVA", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedApparentPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Active power setpoint · W"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("activePowerW", 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Voltage setpoint · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("voltageV", guiController.configuration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "voltageV", Number(text))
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
									onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, modelData.key, Number(text))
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
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "poleNumber", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "poleNumber", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Nominal field current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalFieldCurrentA", 1300))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalFieldCurrentA", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalFieldCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Stator resistance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorResistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistancePu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind); text: "Leakage inductance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("leakageInductancePu", 0.15))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "leakageInductancePu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "leakageInductancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "Inertia constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 10000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis inductance · pu" : "Synchronous d-axis reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis inductance · pu" : "Synchronous q-axis reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(rootWindow.selectedComponentKind); text: "Zero-sequence reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("x0Pu", 0.1))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "x0Pu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "x0Pu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis transient inductance · pu" : "d-axis transient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis transient inductance · pu" : "q-axis transient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "d-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "q-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "d-axis subtransient inductance · pu" : "d-axis subtransient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdSubtransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(rootWindow.selectedComponentKind) ? "q-axis subtransient inductance · pu" : "q-axis subtransient reactance · pu"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqSubtransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "d-axis subtransient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0SubtransientSeconds", 0.03))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0SubtransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); text: "q-axis subtransient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0SubtransientSeconds", 0.05))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0SubtransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Inertia constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 1e4; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Armature resistance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistancePu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "synchronous-generator-transient-stability"; text: "Transient reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "synchronous-generator-transient-stability"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("transientReactancePu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "transientReactancePu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "transientReactancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient d-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient q-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous d-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous q-axis reactance · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "d-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "q-axis transient time constant · s"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind); text: "Mechanical damping · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(rootWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("dampingPu", 1.0))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "dampingPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "dampingPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Primary nominal voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalVoltagePrimaryV", guiController.configuration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltagePrimaryV", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltagePrimaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Secondary nominal voltage · V"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("nominalVoltageSecondaryV", guiController.configuration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltageSecondaryV", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "nominalVoltageSecondaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratedPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedPowerVA", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratedPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Turns ratio magnitude"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("ratioAbs", 1))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratioAbs", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "ratioAbs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Phase shift · rad (EMT supports 0)"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("phaseShiftRad", 0))
							validator: DoubleValidator { bottom: -6.283185; top: 6.283185; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "phaseShiftRad", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "phaseShiftRad", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Series resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", 0.01))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); text: "Leakage inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; text: "No-load current · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("noLoadCurrentPu", 0.01))
							validator: DoubleValidator { bottom: 0.000001; top: 10; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadCurrentPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadCurrentPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; text: "No-load loss · pu"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("noLoadLossPu", 0.001))
							validator: DoubleValidator { bottom: 0.000001; top: 1; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadLossPu", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "noLoadLossPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", rootWindow.selectedComponentKind === "half-decoupling-line" ? 0.5 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 10 : 0.05)))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", rootWindow.selectedComponentKind === "half-decoupling-line" ? 0.01 : (rootWindow.selectedComponentKind === "ssn-pi-line" ? 0.0001 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 0.05 : 0.1))))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); text: "Capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", rootWindow.selectedComponentKind === "half-decoupling-line" ? 1e-4 : (rootWindow.selectedComponentKind === "ssn-rlc" ? 15e-6 : 1e-7)))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); text: "Active power · W"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("activePowerW", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind) ? 10000 : 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); text: "Reactive power · var"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("reactivePowerVar", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(rootWindow.selectedComponentKind) ? 5000 : 15000))
							validator: DoubleValidator { bottom: -1e12; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "reactivePowerVar", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "reactivePowerVar", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Pole pairs"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("polePairs", 2))
							validator: IntValidator { bottom: 1; top: 100 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "polePairs", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "polePairs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorResistanceOhm", 2.0))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorResistanceOhm", 1.5))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorResistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("statorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorInductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "statorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mutual inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("mutualInductanceH", 0.15))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mutualInductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mutualInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inertia · kg m²"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("rotorInertiaKgM2", 0.05))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInertiaKgM2", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "rotorInertiaKgM2", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mechanical damping · N m s/rad"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("mechanicalDampingNmS", 0.00318309886184))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mechanicalDampingNmS", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "mechanicalDampingNmS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterInductanceH", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 100e-6 : 2e-3))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterInductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterCapacitanceF", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.5e-3 : 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterCapacitanceF", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterCapacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Filter resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("filterResistanceOhm", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.07e-3 : 0.2))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterResistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "filterResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); text: "Coupling resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(rootWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("couplingResistanceOhm", rootWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 10e-6 : 0.2))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "couplingResistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "couplingResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor"); text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("resistanceOhm", (rootWindow.selectedComponentKind === "resistor" || rootWindow.selectedComponentKind === "series-resistor") ? 10 : 0.01))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "inductor"); text: "Inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "rx-line" || rootWindow.selectedComponentKind === "inductor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", rootWindow.selectedComponentKind === "inductor" ? 0.01 : 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Unsaturated inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.01))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation knee current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("kneeCurrentA", 100))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "kneeCurrentA", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "kneeCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation current · A"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("saturationCurrentA", 200))
							validator: DoubleValidator { bottom: 0.000002; top: 1e9; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationCurrentA", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturated inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("saturationInductanceH", 0.001))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationInductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "saturationInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-inductor"; text: "SSN inductance · H"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("inductanceH", 0.5))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-capacitor"; text: "SSN capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "ssn-capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "capacitor"; text: "Capacitance · F"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("capacitanceF", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; text: "Conductance · S"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("conductanceS", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "conductanceS", Number(text))
							onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "conductanceS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; text: "Susceptance · S"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: rootWindow.isEmtCanvas() && rootWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(rootWindow.selectedComponentValue("susceptanceS", 0))
							validator: DoubleValidator { bottom: -1e6; top: 1e6; decimals: 12 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "susceptanceS", Number(text))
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
						onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "openResistanceOhm", Number(text))
						onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "openResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); text: "Closed resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
					TextField {
							visible: rootWindow.isEmtCanvas() && (rootWindow.selectedComponentKind === "series-switch" || rootWindow.selectedComponentKind === "switch"); Layout.fillWidth: true; implicitHeight: 32
						text: String(rootWindow.selectedComponentValue("closedResistanceOhm", 1e-3))
						validator: DoubleValidator { bottom: 0.000001; top: 1e12; decimals: 9 }
						onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "closedResistanceOhm", Number(text))
						onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "closedResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: rootWindow.selectedComponentId !== ""; text: rootWindow.selectedName; color: rootWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; text: "Active power · " + (guiController.templateId === "ieee9-pf" ? "MW" : "kW"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue(guiController.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", guiController.templateId === "ieee9-pf" ? 10 : guiController.configuration.loadActiveKw))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", Number(text))
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; text: "Reactive power · " + (guiController.templateId === "ieee9-pf" ? "Mvar" : "kvar"); color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue(guiController.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", guiController.templateId === "ieee9-pf" ? 5 : guiController.configuration.loadReactiveKvar))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", Number(text))
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, guiController.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; text: "Resistance · Ω"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: rootWindow.selectedComponentId !== "" && rootWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(rootWindow.selectedComponentValue("resistanceOhm", guiController.configuration.lineResistance || 0.05))
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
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
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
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
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "capacitanceF", Number(text))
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
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "resistanceOhm", Number(text))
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
								onTextEdited: if (acceptableInput) rootWindow.scheduleComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
								onEditingFinished: rootWindow.applyComponentValue(rootWindow.selectedComponentKind, rootWindow.selectedComponentId, "inductanceH", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Case parameters · used by solver"; color: rootWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 4 }
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Slack source bus"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						ComboBox {
							visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""
							Layout.fillWidth: true
							model: guiController.configuration.buses || []
							textRole: "name"
							currentIndex: {
								var buses = guiController.configuration.buses || []
								for (var i = 0; i < buses.length; i++) if (buses[i].id === guiController.configuration.sourceBus) return i
								return 0
							}
							onActivated: function(index) { guiController.setConfigurationString("sourceBus", model[index].id) }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Source voltage"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(guiController.configuration.sourceVoltageKv === undefined ? 20 : guiController.configuration.sourceVoltageKv); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 1; top: 1000; decimals: 3 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("sourceVoltageKv", Number(text))
								onEditingFinished: rootWindow.applyConfigurationValue("sourceVoltageKv", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kV"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default load active power"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(guiController.configuration.loadActiveKw === undefined ? 100 : guiController.configuration.loadActiveKw); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("loadActiveKw", Number(text))
								onEditingFinished: rootWindow.applyConfigurationValue("loadActiveKw", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kW"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default load reactive power"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(guiController.configuration.loadReactiveKvar === undefined ? 50 : guiController.configuration.loadReactiveKvar); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("loadReactiveKvar", Number(text))
								onEditingFinished: rootWindow.applyConfigurationValue("loadReactiveKvar", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kvar"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; text: "Default line resistance"; color: rootWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: guiController.templateId === "slack-piline-load" && rootWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(guiController.configuration.lineResistance === undefined ? 0.05 : guiController.configuration.lineResistance); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onTextEdited: if (acceptableInput) rootWindow.scheduleConfigurationValue("lineResistance", Number(text))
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
							visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: rootWindow.genericSeriesLabels()
							currentIndex: Math.min(rootWindow.genericPrimaryIndex, Math.max(0, model.length - 1))
							onActivated: rootWindow.genericPrimaryIndex = currentIndex
						}
						Label { visible: rootWindow.resultsExpanded && !rootWindow.compact && !rootWindow.usesLoggedSignalPlots(); text: "Second plot"; color: rootWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							visible: rootWindow.resultsExpanded && !rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 145; Layout.preferredHeight: 30
							model: guiController.mode === "PF" ? ["Active power", "Reactive power", "Load consumption"] : ["Current", "Active power", "Reactive power", "Frequency"]
							currentIndex: Math.max(0, model.indexOf(rootWindow.resultMetric))
							onModelChanged: if (model.indexOf(rootWindow.resultMetric) < 0) rootWindow.resultMetric = guiController.mode === "PF" ? "Active power" : "Current"
							onActivated: rootWindow.resultMetric = currentText
						}
						Label { visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots(); text: "Plot 2"; color: rootWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							visible: rootWindow.resultsExpanded && rootWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: rootWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: rootWindow.genericSeriesLabels()
							currentIndex: Math.min(rootWindow.genericSecondaryIndex, Math.max(0, model.length - 1))
							onActivated: rootWindow.genericSecondaryIndex = currentIndex
						}
						ComboBox {
							visible: rootWindow.resultsExpanded && !rootWindow.usesLoggedSignalPlots() && guiController.mode !== "PF" && rootWindow.resultMetric === "Current"
							Layout.preferredWidth: rootWindow.compact ? 105 : 175; Layout.preferredHeight: 30
							model: rootWindow.lineChoices()
							textRole: "label"
							currentIndex: {
								var choices = rootWindow.lineChoices()
								for (var i = 0; i < choices.length; i++)
									if (choices[i].id === guiController.configuration.plotLine) return i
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
			Label { Layout.fillWidth: true; text: "Add and edit timed actions while keeping the network canvas in view."; color: rootWindow.colorMuted; wrapMode: Text.WordWrap }
			RowLayout {
				ComboBox { id: newEventType; Layout.preferredWidth: 190; model: ["load-step", "setpoint", "switch"]; currentIndex: 0 }
				Button { text: "+ Add event"; enabled: rootWindow.eventSupportAvailable(); onClicked: guiController.addCanvasEvent(newEventType.currentText) }
				Label { visible: !rootWindow.eventSupportAvailable(); text: "Load steps and switch actions are supported on editable networks. EMT supports P/Q setpoint steps on VSI average dq inverters and mechanical-power steps on dynamic synchronous generators in canvas cases. Standalone C++ examples keep their authored setup."; color: rootWindow.colorWarning; wrapMode: Text.WordWrap; Layout.fillWidth: true }
				Label { visible: rootWindow.eventSupportAvailable() && guiController.mode === "PF"; text: "Scheduled events run in DP or EMT mode."; color: rootWindow.colorWarning }
			}
			Label { visible: rootWindow.eventSupportAvailable() && (guiController.configuration.events || []).length === 0; text: "No events yet. Choose an event type and add one."; color: rootWindow.colorMuted }
			ListView {
				visible: rootWindow.eventSupportAvailable()
				Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
				model: guiController.configuration.events || []
				ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
				delegate: Rectangle {
					width: ListView.view.width; height: 64; radius: 7; color: rootWindow.colorRaised; border.color: rootWindow.colorLine
					property string eventType: modelData.type
					property var eventValueView: rootWindow.engineeringParameterView(modelData.parameter,
						Number(modelData.value), rootWindow.eventValueLabel(eventType, modelData.target, modelData.parameter))
					RowLayout {
						anchors.fill: parent; anchors.margins: 8; spacing: 6
						Label { text: eventType === "switch" ? "Switch" : (eventType === "setpoint" ? "Setpoint" : "Load step"); color: rootWindow.colorText; Layout.preferredWidth: 66 }
						TextField { Layout.preferredWidth: 100; text: String(modelData.timeSeconds); placeholderText: "Time · s"; validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleCanvasEvent(index, "timeSeconds", Number(text))
							onEditingFinished: rootWindow.applyCanvasEvent(index, "timeSeconds", Number(text))
							onAccepted: focus = false }
						ComboBox { Layout.preferredWidth: 145; model: rootWindow.eventTargets(eventType); textRole: "name"; currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].id === modelData.target) return i; return 0 }
							onActivated: { guiController.updateCanvasEvent(index, "target", model[currentIndex].id); guiController.updateCanvasEvent(index, "parameter", model[currentIndex].parameter) } }
						ComboBox { visible: eventType !== "switch"; Layout.preferredWidth: 190; model: modelData.parameter === "voltageV" ? [{key:"voltageV",label:"Voltage setpoint · V"}] : rootWindow.eventParameters(eventType, modelData.target); textRole: "label"; currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].key === modelData.parameter) return i; return 0 }
							onActivated: guiController.updateCanvasEvent(index, "parameter", model[currentIndex].key) }
						TextField { visible: eventType !== "switch"; Layout.preferredWidth: 105; text: eventValueView ? eventValueView.value : String(modelData.value); placeholderText: eventValueView ? eventValueView.label : "Value"; validator: DoubleValidator { bottom: modelData.parameter === "reactivePowerVar" ? -1e12 : 0; top: 1e12; decimals: 6 }
							onTextEdited: if (acceptableInput) rootWindow.scheduleCanvasEvent(index, "value", Number(text) / (eventValueView ? eventValueView.factor : 1))
							onEditingFinished: rootWindow.applyCanvasEvent(index, "value", Number(text) / (eventValueView ? eventValueView.factor : 1))
							onAccepted: focus = false }
						CheckBox { visible: eventType === "switch"; text: "Closed"; checked: modelData.value; onToggled: guiController.updateCanvasEvent(index, "value", checked) }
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
					enabled: rootWindow.plotRuns.length > 0 || rootWindow.genericSeriesList().length > 0
					ToolTip.text: "PNG, PDF and SVG snapshots; CSV exports selected plot data. PDF/SVG are raster snapshots."
					ToolTip.visible: hovered
					onClicked: plotWorkspaceExportDialog.open()
				}
				Button { text: "Close"; onClicked: plotWorkspaceWindow.hide() }
			}
			Label {
				Layout.fillWidth: true
				text: rootWindow.plotRuns.length > 1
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
									Layout.fillWidth: true
									model: workspaceTile.tileSignals.map(function(signal) { return signal.name + (signal.unit ? " (" + signal.unit + ")" : "") })
									currentIndex: workspaceTile.tileSignals.length ? Math.max(0, Math.min(workspaceTile.tileConfig.signal, workspaceTile.tileSignals.length - 1)) : -1
									enabled: model.length > 0
									onActivated: function(selected) {
										rootWindow.setTileConfiguration(index, "signal", selected)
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
									model: rootWindow.tileOverlayOptions(index).map(function(option) {
										var signals = workspaceTile.tileSignals || []
										var signal = signals[option.index]
										return option.name + (signal && signal.unit ? " (" + signal.unit + ")" : "")
									})
									enabled: model.length > 0
									Accessible.name: "Choose another signal to overlay"
								}
								Button {
									text: "Add"
									enabled: overlaySignalPicker.enabled && overlaySignalPicker.currentIndex >= 0
									onClicked: {
										var options = rootWindow.tileOverlayOptions(index)
										if (overlaySignalPicker.currentIndex < options.length)
											rootWindow.addTileOverlay(index, options[overlaySignalPicker.currentIndex].index)
									}
								}
								Label { text: "Compare"; color: rootWindow.colorMuted; font.pixelSize: 10 }
								ComboBox {
									Layout.preferredWidth: 135
									model: ["None"].concat(rootWindow.workspaceRunLabels())
									currentIndex: workspaceTile.tileConfig.compareRun < 0 ? 0 : Math.min(workspaceTile.tileConfig.compareRun + 1, model.length - 1)
									enabled: !workspaceTile.tileSignal.barProfile && rootWindow.plotRuns.length > 1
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
				text: rootWindow.paletteDragKind === "bus" ? "Bus" : (rootWindow.paletteDragKind === "line" ? "PiLine" : (rootWindow.paletteDragKind === "load" ? "PQ Load" : "Transformer"))
				color: rootWindow.colorText; font.pixelSize: 10; font.weight: Font.DemiBold
			}
		}
	}

	FileDialog {
		id: openCaseDialog
		title: "Open DPsim case"
		fileMode: FileDialog.OpenFile
		nameFilters: ["DPsim cases (*.dpsim.json)", "JSON files (*.json)"]
		onAccepted: {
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
		id: exportCimDialog
		title: "Export current network as CIM RDF/XML"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "xml"
		nameFilters: ["CIM RDF/XML (*.xml)"]
		onAccepted: guiController.exportCim(selectedFile)
	}
	FileDialog {
		id: saveCaseDialog
		title: "Save DPsim case"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "dpsim.json"
		nameFilters: ["DPsim case (*.dpsim.json)"]
		onAccepted: {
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
			enabled: rootWindow.contextComponent && rootWindow.contextComponent.emt3
			onTriggered: rootWindow.copiedComponentId = rootWindow.contextComponent.id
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
			enabled: rootWindow.contextComponent && rootWindow.contextComponent.emt3
			onTriggered: {
				var block = rootWindow.contextComponent
				var copyId = guiController.duplicateComponent(block.id, block.x + 0.045, block.y + 0.045)
				var blocks = rootWindow.componentBlocks()
				for (var i = 0; i < blocks.length; ++i) if (blocks[i].id === copyId) rootWindow.selectComponent(blocks[i])
			}
		}
		MenuItem {
			text: "Rotate 90°"
			enabled: rootWindow.contextComponent && rootWindow.contextComponent.removable && rootWindow.contextComponent.emt3
			onTriggered: guiController.rotateComponent(rootWindow.contextComponent.id)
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
			enabled: rootWindow.copiedComponentId !== ""
			onTriggered: rootWindow.pasteCopiedComponentAt(rootWindow.contextCanvasPosition.x, rootWindow.contextCanvasPosition.y)
		}
		MenuItem { text: "Show component palette"; onTriggered: rootWindow.leftPanelExpanded = true }
		MenuSeparator {}
		Menu {
			title: "Layout"
			objectName: "canvasLayoutMenu"
			MenuItem { objectName: "canvasLayoutQuadratic"; text: "Quadratic"; checkable: true; checked: rootWindow.layoutMode === "Quadratic"; onTriggered: rootWindow.selectTopologyLayout("Quadratic") }
			MenuItem { objectName: "canvasLayoutLeftToRight"; text: "Left to right"; checkable: true; checked: rootWindow.layoutMode === "Left to right"; onTriggered: rootWindow.selectTopologyLayout("Left to right") }
			MenuItem { objectName: "canvasLayoutTopToBottom"; text: "Top to bottom"; checkable: true; checked: rootWindow.layoutMode === "Top to bottom"; onTriggered: rootWindow.selectTopologyLayout("Top to bottom") }
		}
		MenuItem {
			text: "Auto layout"
			enabled: !guiController.layouting && !rootWindow.isEmtCanvas() && (!guiController.running || !rootWindow.isGenericCxxExample())
			onTriggered: rootWindow.performAutoLayout()
		}
		MenuItem { text: "Fit to view"; onTriggered: rootWindow.fitCanvasView() }
		MenuItem { text: "Reset zoom"; onTriggered: { networkCanvas.scaleFactor = 1.0; canvasViewport.contentX = 0; canvasViewport.contentY = 0 } }
	}
	Dialog {
		id: unsavedChangesDialog
		objectName: "unsavedChangesDialog"
		title: "Save changes?"
		modal: true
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
}
