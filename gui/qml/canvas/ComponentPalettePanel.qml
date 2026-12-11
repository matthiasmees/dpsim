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
	signal palettePlacementCancelled

	visible: leftPanelExpanded && !cppReadonly
	color: panelColor

	function paletteGroupCollapsed(group) {
		if (collapsedGroups[group] !== undefined) return !!collapsedGroups[group]
		return false
	}
	function isDcMode() { return controller.mode === "EMT-DC" || controller.mode === "DP-DC" }
	function paletteModeHint() {
		if (controller.mode === "EMT-DC" || controller.mode === "DP-DC")
			return "DC components · purple badges"
		if (controller.mode === "SP")
			return "Single-phase components"
		return "Three-phase components for DP and EMT"
	}
	function isPhysicalPaletteEntry(component) {
		return !!component.primaryPalette ||
			component.kind === "pq-load" ||
			component.kind === "rx-load"
	}
	function dcPaletteComponents(mode) {
		var components = controller.emt3Components || []
		return components.filter(function(component) {
			if (!isPhysicalPaletteEntry(component))
				return false
			if (mode === "EMT-DC") return !!component.dcSsnModel
			if (mode === "DP-DC") return !!component.dpDcSsnModel
			return !!component.dcSsnModel || !!component.dpDcSsnModel
		}).map(function(component) {
			var dcComponent = {}
			for (var key in component) dcComponent[key] = component[key]
			dcComponent.group = "DC"
			dcComponent.dcPaletteEntry = true
			return dcComponent
		})
	}
	function paletteComponents(mode) {
		if (mode === undefined) mode = controller.mode
		var components = controller.emt3Components || []
		if (mode === "SP")
			return components.filter(function(component) {
				return !!component.spSsnModel && isPhysicalPaletteEntry(component)
			})
		if (mode === "EMT-DC")
			return dcPaletteComponents(mode)
		if (mode === "DP-DC")
			return dcPaletteComponents(mode)
		if (mode === "EMT")
			return components.filter(function(component) {
				return !!component.emtSsnModel && component.initiallyRunnable !== false &&
					isPhysicalPaletteEntry(component)
			})
		if (mode === "DP")
			return components.filter(function(component) {
				return !!component.dpSsnModel && isPhysicalPaletteEntry(component)
			})
		components = components.filter(function(component) {
			return !!component.dpSsnModel && !!component.emtSsnModel &&
				component.initiallyRunnable !== false &&
				isPhysicalPaletteEntry(component)
		})
		// Show one canonical block per supported physical implementation. Legacy
		// aliases and alternate converter implementations stay available to file
		// import and older projects without cluttering the component picker.
		return components.filter(isPhysicalPaletteEntry)
	}
	function refreshPaletteComponents() {
		var bus = {kind:"bus", title:"Bus", physicalType:"Bus", mark:"B", group:"Network", primaryPalette:true}
		var activeComponents = paletteComponents(controller.mode)
		if (controller.mode === "EMT-DC" || controller.mode === "DP-DC") {
			visiblePaletteComponents = [bus].concat(activeComponents)
		} else {
			visiblePaletteComponents = [bus].concat(activeComponents)
				.concat(dcPaletteComponents())
		}
		// A mode switch can replace a long list while the user is scrolled deep
		// in the previous mode. Return to the top so the currently supported SSN
		// blocks are immediately visible.
		Qt.callLater(function() {
			if (paletteList.count > 0) paletteList.positionViewAtBeginning()
		})
	}
	function paletteTitleForKind(kind) {
		if (kind === "bus") return "Bus"
		var items = paletteComponents(controller.mode)
		for (var i = 0; i < items.length; i++)
			if (items[i].kind === kind) return items[i].title || kind
		return kind || "Component"
	}
	function togglePaletteGroup(group) {
		var key = String(group), state = {}
		for (var existing in collapsedGroups)
			state[existing] = collapsedGroups[existing]
		state[key] = !paletteGroupCollapsed(key)
		collapsedGroups = state
	}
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
				width: ListView.view.width; height: palettePanel.paletteGroupCollapsed(modelData.group || "Network") ? 0 : (componentKind === "piecewise-linear-inductor" ? 52 : 44); radius: 7
				color: palettePanel.paletteDragKind === componentKind ? palettePanel.accentSoftColor : palettePanel.raisedColor
				visible: height > 0
				border.color: palettePanel.lineColor
				RowLayout { anchors.fill: parent; anchors.margins: 6; spacing: 8
						Rectangle { width: 22; height: 22; radius: 5; color: (palettePanel.isDcMode() || modelData.dcPaletteEntry) ? "#3b2b51" : palettePanel.accentSoftColor
							Label { anchors.centerIn: parent; text: (palettePanel.isDcMode() || modelData.dcPaletteEntry) ? "DC" : (modelData.mark || (modelData.group === "Sources" ? "S" : (modelData.group === "Loads" ? "P/Q" : (modelData.group === "Lines" ? "L" : "E")))); color: (palettePanel.isDcMode() || modelData.dcPaletteEntry) ? "#c69bff" : palettePanel.accentColor; font.pixelSize: 9; font.weight: Font.Bold }
					}
					Label { text: modelData.title || modelData.physicalType || componentKind; color: palettePanel.textColor; font.pixelSize: 10; Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; elide: componentKind === "piecewise-linear-inductor" ? Text.ElideNone : Text.ElideRight; verticalAlignment: Text.AlignVCenter }
					Label { text: "⠿"; color: palettePanel.mutedColor; font.pixelSize: 14 }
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
