import QtQuick
import QtQuick.Controls.Fusion
import DPsim.Gui

Item {
    id: componentDelegate

    required property var geometryState
    required property var connectionState
    required property var contextMenus
    required property var controller
    required property var selectionState
    required property var editingState
    required property var canvasItem
    required property var modelData
    readonly property var block: modelData
    property real blockSizeScale: 1
    property real canvasFontScale: 1
    property color accentSoftColor
    property color raisedColor
    property color warningColor
    property color blueColor
    property color accentColor
    property color textColor
    property color mutedColor

    objectName: "networkComponent-" + block.id
    width: geometryState.componentGlyphWidth(block)
    height: geometryState.componentGlyphHeight(block)
    x: canvasItem.x + block.x * canvasItem.sceneWidth - width / 2
    y: canvasItem.y + block.y * canvasItem.sceneHeight - height / 2

    onXChanged: componentMouseArea.updateWirePreview()
    onYChanged: componentMouseArea.updateWirePreview()

    Rectangle {
        visible: !geometryState.iecSymbolStyle
        objectName: "legacyComponentCard-" + block.id
        anchors.centerIn: parent
        width: geometryState.iecSymbolStyle ? parent.width : 76 * blockSizeScale
        height: geometryState.iecSymbolStyle ? parent.height : 38 * blockSizeScale
        radius: 7
        rotation: geometryState.iecSymbolStyle ? 0 : (block.rotationDeg || 0)
        color: connectionState.pendingWire && connectionState.pendingWire.id === block.id
               ? accentSoftColor
               : (selectionState.selectedComponentId === block.id
                  ? accentSoftColor
                  : (block.kind === "source" ? accentSoftColor : raisedColor))
        border.width: controller.validationComponentIds.indexOf(block.id) >= 0 ? 3 : 2
        border.color: controller.validationComponentIds.indexOf(block.id) >= 0 || selectionState.selectedComponentId === block.id
                      ? warningColor
                      : (block.kind === "transformer" || block.kind === "source"
                         ? blueColor : accentColor)

        Column {
            anchors.centerIn: parent
            spacing: 0
            SymbolImage {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 25 * blockSizeScale
                height: 16 * blockSizeScale
                source: geometryState.componentSymbolUrl(block.kind, block.title, block.symbolKind)
                tint: geometryState.componentSymbolTint(block.kind, block.title, block.symbolKind)
                scale: block.flipHorizontal ? -1 : 1
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: block.title
                color: textColor
                font.pixelSize: 9 * canvasFontScale
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                width: 72 * blockSizeScale
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                width: 72 * blockSizeScale
                anchors.horizontalCenter: parent.horizontalCenter
                text: block.generic ? block.id
                     : (geometryState.isOneTerminalBlock(block)
                        ? (block.bus || "connect")
                        : (block.from && block.to ? block.from + " ↔ " + block.to : "connect ports"))
                color: mutedColor
                font.pixelSize: 7 * canvasFontScale
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }

    SymbolImage {
        visible: geometryState.iecSymbolStyle
        anchors.centerIn: parent
        width: geometryState.componentSymbolImageWidth(block) * blockSizeScale
        height: geometryState.componentSymbolImageHeight(block) * blockSizeScale
        source: geometryState.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block)
        tint: geometryState.componentSymbolTint(block.kind, block.title, block.symbolKind)
		scale: block.flipHorizontal ? -1 : 1
		symbolRotation: geometryState.componentSymbolRotation(
			block.kind, block.title, block.symbolKind, block.rotationDeg)
    }

    Label {
        visible: geometryState.iecSymbolStyle
        property bool verticalPorts: geometryState.componentHasVerticalPorts(block)
        x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
        y: verticalPorts ? (parent.height - height) / 2 : parent.height
        text: block.title || block.id
        color: textColor
        font.pixelSize: 8 * canvasFontScale
        font.weight: Font.DemiBold
        elide: Text.ElideRight
        width: geometryState.componentLabelWidth(block)
        horizontalAlignment: Text.AlignHCenter
    }

    Repeater {
        model: geometryState.isOneTerminalBlock(block) ? 1 : Math.max(2, Number(block.terminalCount || 0))
        delegate: Item {
            objectName: "networkComponentPort-" + block.id + "-" + index
            property int terminal: index
            property var portOffset: geometryState.componentPortOffset(block, terminal)
            width: 28
            height: 28
            x: parent.width / 2 + portOffset.x - width / 2
            y: parent.height / 2 + portOffset.y - height / 2
            z: 5

            Rectangle {
                anchors.centerIn: parent
                width: 8
                height: 8
                radius: 4
                color: block.kind === "transformer" || block.kind === "source"
                       ? blueColor : accentColor
            }
            Label {
				visible: !!block.mmcStation && terminal > 0
                text: block.portLabels && block.portLabels[terminal]
                      ? block.portLabels[terminal] : (terminal === 1 ? "+" : "−")
                color: textColor
                font.pixelSize: 9 * canvasFontScale
                font.weight: Font.Bold
                x: Math.abs(portOffset.x) >= Math.abs(portOffset.y)
                   ? (portOffset.x < 0 ? -width - 5 : 5) : -width / 2
                y: Math.abs(portOffset.y) > Math.abs(portOffset.x)
                   ? (portOffset.y < 0 ? -height - 4 : 4) : -height / 2
                z: 6
            }
            MouseArea {
                objectName: "networkComponentPortHitArea-" + block.id + "-" + terminal
                anchors.fill: parent
                visible: !block.locked
                z: 10
                cursorShape: Qt.CrossCursor
                onClicked: connectionState.handleComponentPort(block, terminal)
                ToolTip.text: "Connect terminal " + (terminal + 1) + " to a bus"
                ToolTip.visible: containsMouse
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
            editingState.dragCommitInProgress = false
            pressDelegateX = componentDelegate.x
            pressDelegateY = componentDelegate.y
        }
        drag.target: componentDelegate
        drag.smoothed: false
        function updateWirePreview() {
            if (pressed && !editingState.dragCommitInProgress) {
                var position = editingState.normalizedCanvasCenter(componentDelegate)
                editingState.previewDraggedBlock("component", block.id, position.x, position.y)
            }
        }
        drag.minimumX: -componentDelegate.width / 2
        drag.maximumX: canvasItem.sceneWidth - componentDelegate.width / 2
        drag.minimumY: -componentDelegate.height / 2
        drag.maximumY: canvasItem.sceneHeight - componentDelegate.height / 2
        onPositionChanged: updateWirePreview()
        onReleased: {
            editingState.dragCommitInProgress = true
            editingState.finishDraggedBlock()
            if (Math.abs(componentDelegate.x - pressDelegateX) > 2.0 ||
                    Math.abs(componentDelegate.y - pressDelegateY) > 2.0) {
                var position = editingState.normalizedCanvasCenter(componentDelegate)
                controller.moveComponent(block.kind, block.id, position.x, position.y)
            }
        }
        onCanceled: editingState.finishDraggedBlock()
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton)
                contextMenus.openComponentContextMenu(block, componentMouseArea, mouse.x, mouse.y)
            else if (mouse.button === Qt.LeftButton) {
                var port = connectionState.nearestComponentPort(block, mouse.x, mouse.y)
                if (port >= 0)
                    connectionState.handleComponentPort(block, port)
                else
                    selectionState.selectComponent(block)
            }
        }
        ToolTip.text: "Drag to move · right-click for actions"
        ToolTip.visible: containsMouse
    }
}
