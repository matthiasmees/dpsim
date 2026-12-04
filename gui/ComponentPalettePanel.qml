import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Rectangle {
	id: palettePanel
	property var hostWindow
	property var controller
	property var collapsedGroups: ({})
	property string paletteDragKind: ""
	property real paletteDragX: 0
	property real paletteDragY: 0

	visible: hostWindow.leftPanelExpanded && !hostWindow.isCppReadonly()
	color: hostWindow.colorPanel

	function paletteGroupCollapsed(group) {
		return collapsedGroups[group] === undefined ? true : !!collapsedGroups[group]
	}
	function paletteComponents() {
		var components = controller.emt3Components || []
		components = components.filter(function(component) {
			return !!component.dpSsnModel && !!component.emtSsnModel
		})
		if (hostWindow.showAdvancedModelVariants) return components
		return components.filter(function(component) { return !!component.primaryPalette })
	}
	function togglePaletteGroup(group) {
		var key = String(group), state = {}
		for (var existing in collapsedGroups)
			state[existing] = collapsedGroups[existing]
		state[key] = !paletteGroupCollapsed(key)
		collapsedGroups = state
	}
	function setAdvancedPaletteVisible(visible) {
		hostWindow.showAdvancedModelVariants = !!visible
	}

	SplitView.preferredWidth: hostWindow.compact ? 150 : 218
	SplitView.minimumWidth: hostWindow.compact ? 130 : 170
	SplitView.maximumWidth: hostWindow.compact ? 180 : 330

	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 14
		spacing: 10
		RowLayout {
			Label { text: "COMPONENTS"; color: hostWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
			ToolButton {
				text: "‹"; font.pixelSize: 20; padding: 2
				Accessible.name: "Hide component library"
				ToolTip.text: "Hide component library"; ToolTip.visible: hovered
				onClicked: hostWindow.leftPanelExpanded = false
			}
			Item { Layout.fillWidth: true }
			Label { text: hostWindow.diagramBuses().length + " buses"; color: hostWindow.colorMuted; font.pixelSize: 10 }
		}
		Label { visible: !hostWindow.isGenericCxxExample(); text: "DRAG BLOCKS TO CANVAS"; color: hostWindow.colorMuted; font.pixelSize: 9; font.weight: Font.DemiBold; topPadding: 5 }
		Label { visible: !hostWindow.compact && !hostWindow.isGenericCxxExample(); text: "Drop a component, then wire its ports to bus blocks."; color: hostWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Label { visible: hostWindow.awaitingPaletteComponent; text: "Choose a component to place it at the selected canvas position."; color: hostWindow.colorWarning; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Label { visible: hostWindow.isGenericCxxExample(); text: "Run the example to render its network as native, movable blocks."; color: hostWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
		Switch {
			objectName: "advancedModelVariantsSwitch"
			visible: !hostWindow.isGenericCxxExample()
			Layout.fillWidth: true
			text: "SSN model variants"
			font.pixelSize: 10
			checked: hostWindow.showAdvancedModelVariants
			onToggled: palettePanel.setAdvancedPaletteVisible(checked)
		}
		ListView {
			objectName: "componentPaletteRepeater"
			visible: !hostWindow.isGenericCxxExample()
			Layout.fillWidth: true; Layout.fillHeight: true
			clip: true; spacing: 0
			ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
			model: [{kind:"bus", title:"Bus", physicalType:"Bus", mark:"B", group:"Network", primaryPalette:true}].concat(palettePanel.paletteComponents())
			section.property: "group"
			section.criteria: ViewSection.FullString
			section.delegate: Rectangle {
				objectName: "componentPaletteFolder-" + section.toString()
				width: ListView.view.width; height: 28; color: "transparent"
				RowLayout { anchors.fill: parent; anchors.leftMargin: 3; anchors.rightMargin: 3
					Label { text: palettePanel.paletteGroupCollapsed(section) ? "▸" : "▾"; color: hostWindow.colorAccent; font.pixelSize: 11 }
					Label { text: section.toUpperCase(); color: hostWindow.colorMuted; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.6; Layout.fillWidth: true }
					Label { text: "folder"; color: hostWindow.colorMuted; font.pixelSize: 8 }
				}
				MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: palettePanel.togglePaletteGroup(section) }
			}
			delegate: Rectangle {
				id: paletteBlock
				objectName: "componentPaletteBlock-" + componentKind
				property string componentKind: modelData.kind
				width: ListView.view.width; height: palettePanel.paletteGroupCollapsed(modelData.group || "Network") ? 0 : 52; radius: 7
				color: palettePanel.paletteDragKind === componentKind ? hostWindow.colorAccentSoft : hostWindow.colorRaised
				visible: height > 0
				border.color: hostWindow.colorLine
				RowLayout { anchors.fill: parent; anchors.margins: 8; spacing: 10
					Rectangle { width: 28; height: 28; radius: 5; color: hostWindow.colorAccentSoft
						Label { anchors.centerIn: parent; text: modelData.mark || (modelData.group === "Sources" ? "S" : (modelData.group === "Loads" ? "P/Q" : (modelData.group === "Lines" ? "L" : "E"))); color: hostWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold }
					}
					Label { text: hostWindow.showAdvancedModelVariants ? modelData.title : (modelData.physicalType || modelData.title); color: hostWindow.colorText; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight; ToolTip.text: (modelData.physicalType || modelData.title) + "\nPF: " + (modelData.pfModel || "unsupported") + "\nDP SSN: " + (modelData.dpSsnModel || "unsupported") + "\nEMT SSN: " + (modelData.emtSsnModel || "unsupported") }
					Label { text: "⠿"; color: hostWindow.colorMuted; font.pixelSize: 16 }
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
						var position = paletteBlock.mapToItem(hostWindow.dragLayer, mouse.x, mouse.y)
						startX = position.x
						startY = position.y
						palettePanel.paletteDragKind = ""
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
					}
					onPositionChanged: function(mouse) {
						if (!trackingPaletteDrag) return
						var position = paletteBlock.mapToItem(hostWindow.dragLayer, mouse.x, mouse.y)
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
						if (palettePanel.paletteDragKind === "" && Math.hypot(position.x - startX, position.y - startY) >= 8)
							palettePanel.paletteDragKind = componentKind
					}
					onReleased: function(mouse) {
						var position = paletteBlock.mapToItem(hostWindow.dragLayer, mouse.x, mouse.y)
						palettePanel.paletteDragX = position.x
						palettePanel.paletteDragY = position.y
						if (palettePanel.paletteDragKind === componentKind)
							hostWindow.finishPaletteDrop(componentKind)
						if (hostWindow.awaitingPaletteComponent) {
							if (palettePanel.paletteDragKind === "")
								hostWindow.finishPalettePlacementAtContext(componentKind)
							else hostWindow.awaitingPaletteComponent = false
						}
						palettePanel.paletteDragKind = ""
						trackingPaletteDrag = false
					}
				}
			}
		}
	}
}
