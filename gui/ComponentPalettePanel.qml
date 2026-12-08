import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Rectangle {
	id: palettePanel
	required property var controller
	required property var editingState
	required property var dragLayer
	required property bool leftPanelExpanded
	required property bool cppReadonly
	required property bool genericCxxExample
	required property bool compact
	required property bool awaitingPaletteComponent
	required property bool showAdvancedModelVariants
	required property int diagramBusCount
	required property color panelColor
	required property color mutedColor
	required property color warningColor
	required property color accentColor
	required property color accentSoftColor
	required property color raisedColor
	required property color lineColor
	required property color textColor
	property var collapsedGroups: ({})
	property var visiblePaletteComponents: []
	property string paletteDragKind: ""
	property real paletteDragX: 0
	property real paletteDragY: 0
	signal hideRequested
	signal advancedModelVariantsRequested(bool visible)
	signal palettePlacementCancelled

	visible: leftPanelExpanded && !cppReadonly
	color: panelColor

	function paletteGroupCollapsed(group) {
		if (collapsedGroups[group] !== undefined) return !!collapsedGroups[group]
		return group !== "SSN" && !isDcMode() && controller.mode !== "SP"
	}
	function isDcMode() { return controller.mode === "EMT-DC" || controller.mode === "DP-DC" }
	function paletteModeHint() {
		if (controller.mode === "EMT-DC" || controller.mode === "DP-DC")
			return "DC SSN blocks · purple badges"
		if (controller.mode === "SP")
			return "Single-phase SP SSN blocks"
		return "Three-phase SSN blocks for DP and EMT"
	}
	function paletteComponents(mode, showAdvanced) {
		if (mode === undefined) mode = controller.mode
		if (showAdvanced === undefined) showAdvanced = showAdvancedModelVariants
		var components = controller.emt3Components || []
		if (mode === "SP")
			return domainSsnPaletteComponents(components.filter(function(component) { return !!component.spSsnModel }))
		if (mode === "EMT-DC")
			return domainSsnPaletteComponents(components.filter(function(component) {
				return !!component.dcSsnModel &&
					(component.primaryPalette || component.kind === "pq-load")
			}))
		if (mode === "DP-DC")
			return domainSsnPaletteComponents(components.filter(function(component) {
				return !!component.dpDcSsnModel &&
					(component.primaryPalette || component.kind === "pq-load")
			}))
		components = components.filter(function(component) {
			return !!component.dpSsnModel && !!component.emtSsnModel
		})
		if (showAdvanced) {
			// Keep new blocks on explicitly registered SSN implementations. Some
			// legacy generator catalog entries still map to the shared 4th-order
			// SSN runner for project compatibility, but their names imply models
			// that the canvas does not actually simulate. Gather all available
			// SSN-backed physical blocks and their named variants into one expanded
			// SSN folder so new models are discoverable without scrolling through
			// unrelated legacy physical-type folders.
			return domainSsnPaletteComponents(components.filter(function(component) {
				return !!component.primaryPalette ||
					component.kind.indexOf("ssn-") === 0 ||
					component.kind === "vsi-state-space"
			}))
		}
		return components.filter(function(component) { return !!component.primaryPalette })
	}
	function domainSsnPaletteComponents(components) {
		// Group SSN-backed blocks together so the available models are obvious at
		// the top of the palette rather than scattered through physical folders.
		var result = components.map(function(component) {
			var copy = {}
			for (var key in component) copy[key] = component[key]
			copy.group = "SSN"
			return copy
		})
		result.sort(function(a, b) {
			if (a.kind === "network-injection") return -1
			if (b.kind === "network-injection") return 1
			return (a.title || a.kind).localeCompare(b.title || b.kind)
		})
		return result
	}
	function refreshPaletteComponents() {
		visiblePaletteComponents = [{kind:"bus", title:"Bus", physicalType:"Bus", mark:"B", group:"Network", primaryPalette:true}]
			.concat(paletteComponents(controller.mode, showAdvancedModelVariants))
		// A mode switch can replace a long list while the user is scrolled deep
		// in the previous mode. Return to the top so the currently supported SSN
		// blocks are immediately visible.
		Qt.callLater(function() {
			if (paletteList.count > 0) paletteList.positionViewAtBeginning()
		})
	}
	function paletteTitleForKind(kind) {
		if (kind === "bus") return "Bus"
		var items = paletteComponents(controller.mode, showAdvancedModelVariants)
		for (var i = 0; i < items.length; i++)
			if (items[i].kind === kind) return isDcMode() ? "DC " + (items[i].title || kind) : (items[i].title || kind)
		return kind || "Component"
	}
	function togglePaletteGroup(group) {
		var key = String(group), state = {}
		for (var existing in collapsedGroups)
			state[existing] = collapsedGroups[existing]
		state[key] = !paletteGroupCollapsed(key)
		collapsedGroups = state
	}
	function setAdvancedPaletteVisible(visible) {
		advancedModelVariantsRequested(!!visible)
	}
	onShowAdvancedModelVariantsChanged: refreshPaletteComponents()
	Component.onCompleted: refreshPaletteComponents()
	Connections {
		target: palettePanel.controller
		function onModeChanged() { palettePanel.refreshPaletteComponents() }
	}

	SplitView.preferredWidth: compact ? 150 : 218
	SplitView.minimumWidth: compact ? 130 : 170
	SplitView.maximumWidth: compact ? 180 : 330

	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 14
		spacing: 10
		RowLayout {
			Label { text: "COMPONENTS"; color: palettePanel.mutedColor; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
			ToolButton {
				text: "‹"; font.pixelSize: 20; padding: 2
				Accessible.name: "Hide component library"
				ToolTip.text: "Hide component library"; ToolTip.visible: hovered
				onClicked: palettePanel.hideRequested()
			}
			Item { Layout.fillWidth: true }
			Label { text: palettePanel.diagramBusCount + " buses"; color: palettePanel.mutedColor; font.pixelSize: 10 }
		}
		Label { visible: !palettePanel.genericCxxExample; text: "DRAG BLOCKS TO CANVAS"; color: palettePanel.mutedColor; font.pixelSize: 9; font.weight: Font.DemiBold; topPadding: 5 }
		Label { visible: !palettePanel.compact && !palettePanel.genericCxxExample; text: "Drop a component, then wire its ports to bus blocks."; color: palettePanel.mutedColor; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Label { objectName: "componentPaletteModeHint"; visible: !palettePanel.genericCxxExample; text: palettePanel.paletteModeHint(); color: palettePanel.accentColor; font.pixelSize: 9; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Label { visible: palettePanel.awaitingPaletteComponent; text: "Choose a component to place it at the selected canvas position."; color: palettePanel.warningColor; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Label { visible: palettePanel.genericCxxExample; text: "Run the example to render its network as native, movable blocks."; color: palettePanel.mutedColor; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Switch {
			objectName: "advancedModelVariantsSwitch"
			visible: !palettePanel.genericCxxExample
			Layout.fillWidth: true
			text: "Show SSN components"
			font.pixelSize: 10
			checked: palettePanel.showAdvancedModelVariants
			onToggled: palettePanel.setAdvancedPaletteVisible(checked)
		}
		ListView {
			id: paletteList
			objectName: "componentPaletteRepeater"
			visible: !palettePanel.genericCxxExample
			Layout.fillWidth: true; Layout.fillHeight: true
			clip: true; spacing: 0
			ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
			model: palettePanel.visiblePaletteComponents
			section.property: "group"
			section.criteria: ViewSection.FullString
			section.delegate: Rectangle {
				objectName: "componentPaletteFolder-" + section.toString()
				width: ListView.view.width; height: 28; color: "transparent"
				RowLayout { anchors.fill: parent; anchors.leftMargin: 3; anchors.rightMargin: 3
					Label { text: palettePanel.paletteGroupCollapsed(section) ? "▸" : "▾"; color: palettePanel.accentColor; font.pixelSize: 11 }
					Label { text: section.toUpperCase(); color: palettePanel.mutedColor; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.6; Layout.fillWidth: true }
					Label { text: "folder"; color: palettePanel.mutedColor; font.pixelSize: 8 }
				}
				MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: palettePanel.togglePaletteGroup(section) }
			}
			delegate: Rectangle {
				id: paletteBlock
				objectName: "componentPaletteBlock-" + componentKind
				property string componentKind: modelData.kind
				width: ListView.view.width; height: palettePanel.paletteGroupCollapsed(modelData.group || "Network") ? 0 : 52; radius: 7
				color: palettePanel.paletteDragKind === componentKind ? palettePanel.accentSoftColor : palettePanel.raisedColor
				visible: height > 0
				border.color: palettePanel.lineColor
				RowLayout { anchors.fill: parent; anchors.margins: 8; spacing: 10
						Rectangle { width: 28; height: 28; radius: 5; color: palettePanel.isDcMode() ? "#3b2b51" : palettePanel.accentSoftColor
							Label { anchors.centerIn: parent; text: palettePanel.isDcMode() ? "DC" : (modelData.mark || (modelData.group === "Sources" ? "S" : (modelData.group === "Loads" ? "P/Q" : (modelData.group === "Lines" ? "L" : "E")))); color: palettePanel.isDcMode() ? "#c69bff" : palettePanel.accentColor; font.pixelSize: 9; font.weight: Font.Bold }
					}
					Label { text: palettePanel.isDcMode() ? "DC " + (modelData.title || modelData.physicalType) : (palettePanel.showAdvancedModelVariants ? modelData.title : (modelData.physicalType || modelData.title)); color: palettePanel.textColor; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight; ToolTip.text: (modelData.physicalType || modelData.title) + "\nSP SSN: " + (modelData.spSsnModel || "unsupported") + "\nDP SSN: " + (modelData.dpSsnModel || "unsupported") + "\nEMT SSN: " + (modelData.emtSsnModel || "unsupported") + "\nDP DC SSN: " + (modelData.dpDcSsnModel || "unsupported") + "\nEMT DC SSN: " + (modelData.dcSsnModel || "unsupported") }
					Label { text: "⠿"; color: palettePanel.mutedColor; font.pixelSize: 16 }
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
						var position = paletteBlock.mapToItem(palettePanel.dragLayer, mouse.x, mouse.y)
						startX = position.x
						startY = position.y
						palettePanel.paletteDragKind = ""
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
					}
					onPositionChanged: function(mouse) {
						if (!trackingPaletteDrag) return
						var position = paletteBlock.mapToItem(palettePanel.dragLayer, mouse.x, mouse.y)
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
						if (palettePanel.paletteDragKind === "" && Math.hypot(position.x - startX, position.y - startY) >= 8)
							palettePanel.paletteDragKind = componentKind
					}
					onReleased: function(mouse) {
						var position = paletteBlock.mapToItem(palettePanel.dragLayer, mouse.x, mouse.y)
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
						if (palettePanel.paletteDragKind === componentKind)
							editingState.finishPaletteDrop(componentKind)
						if (palettePanel.awaitingPaletteComponent) {
							if (palettePanel.paletteDragKind === "")
								editingState.finishPalettePlacementAtContext(componentKind)
							else palettePanel.palettePlacementCancelled()
						}
						palettePanel.paletteDragKind = ""
						trackingPaletteDrag = false
					}
				}
			}
		}
	}
}
