import QtQuick
import QtQuick.Controls.Fusion
import DPsim.Gui

Item {
    id: nodeDelegate

    required property var geometryState
    required property var connectionState
    required property var contextMenus
    required property var controller
    required property var selectionState
    required property var editingState
    required property var canvasItem
    required property var modelData
    readonly property var bus: modelData
    property bool isSelected: selectionState.selectedBusId === bus.id
    property real blockSizeScale: 1
    property real canvasFontScale: 1
    property color accentSoftColor
    property color panelColor
    property color warningColor
    property color accentColor
    property color blueColor
    property color textColor

    objectName: "networkBus-" + bus.id
    width: geometryState.busGlyphWidth(bus)
    height: geometryState.busGlyphHeight(bus)
    x: canvasItem.x + bus.x * canvasItem.sceneWidth - width / 2
    y: canvasItem.y + bus.y * canvasItem.sceneHeight - height / 2

    onXChanged: busMouseArea.updateWirePreview()
    onYChanged: busMouseArea.updateWirePreview()

    Rectangle {
        anchors.centerIn: parent
        width: 64 * blockSizeScale
        height: 34 * blockSizeScale
        radius: 6
        visible: !geometryState.iecSymbolStyle
        rotation: geometryState.iecSymbolStyle ? 0 : (bus.rotationDeg || 0)
        color: nodeDelegate.isSelected ? accentSoftColor : panelColor
        border.width: controller.validationComponentIds.indexOf(bus.id) >= 0 ? 3 : 2
        border.color: controller.validationComponentIds.indexOf(bus.id) >= 0
                      ? warningColor
                      : (nodeDelegate.isSelected ? accentColor : blueColor)

        Label {
            objectName: "networkBusLabel-" + bus.id
            visible: !geometryState.iecSymbolStyle
            anchors.fill: parent
            leftPadding: 13
            z: 2
            text: bus.name || bus.id
            color: textColor
            font.pixelSize: 10 * canvasFontScale
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        SymbolImage {
            visible: !geometryState.iecSymbolStyle
            anchors.left: parent.left
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: 8
            height: 22
            source: geometryState.componentSymbolUrl("bus")
            tint: geometryState.componentSymbolTint("bus")
        }
    }

    SymbolImage {
        visible: geometryState.iecSymbolStyle
        anchors.centerIn: parent
        width: 100 * blockSizeScale
        height: 100 * blockSizeScale
        source: geometryState.busSymbolUrl(bus)
        tint: geometryState.componentSymbolTint("bus")
    }
    Label {
        visible: geometryState.iecSymbolStyle
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        width: parent.width
        elide: Text.ElideRight
        text: bus.name || bus.id
        color: textColor
        font.pixelSize: 9 * canvasFontScale
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
    }

    Repeater {
        model: geometryState.busPortIndices(bus)
        delegate: Rectangle {
            property int portIndex: modelData
            width: 8
            height: 8
            radius: 4
            x: geometryState.busPortMarkerX(bus, portIndex, parent.width) - width / 2
            y: geometryState.busPortMarkerY(bus, portIndex, parent.height) - height / 2
            color: blueColor
            border.color: panelColor
            z: 4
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
            editingState.dragCommitInProgress = false
            pressDelegateX = nodeDelegate.x
            pressDelegateY = nodeDelegate.y
        }
        cursorShape: Qt.OpenHandCursor
        drag.target: bus.locked ? null : nodeDelegate
        drag.smoothed: false
        function updateWirePreview() {
            if (pressed && !editingState.dragCommitInProgress) {
                var position = editingState.normalizedCanvasCenter(nodeDelegate)
                editingState.previewDraggedBlock("bus", bus.id, position.x, position.y)
            }
        }
        drag.minimumX: -nodeDelegate.width / 2
        drag.maximumX: canvasItem.sceneWidth - nodeDelegate.width / 2
        drag.minimumY: -nodeDelegate.height / 2
        drag.maximumY: canvasItem.sceneHeight - nodeDelegate.height / 2
        onPositionChanged: updateWirePreview()
        onReleased: {
            editingState.dragCommitInProgress = true
            editingState.finishDraggedBlock()
            if (Math.abs(nodeDelegate.x - pressDelegateX) > 2.0 ||
                    Math.abs(nodeDelegate.y - pressDelegateY) > 2.0) {
                var position = editingState.normalizedCanvasCenter(nodeDelegate)
                controller.moveBus(bus.id, position.x, position.y)
            }
        }
        onCanceled: editingState.finishDraggedBlock()
        onClicked: function(mouse) {
            if (bus.locked) {
                if (mouse.button === Qt.LeftButton)
                    selectionState.selectNode(bus.id, bus.name)
                return
            }
            if (mouse.button === Qt.RightButton) {
                contextMenus.openBusContextMenu(bus.id, bus.name, busMouseArea, mouse.x, mouse.y)
                return
            }
            var port = connectionState.nearestBusPort(bus, mouse.x, mouse.y, nodeDelegate.width, nodeDelegate.height)
            if (port >= 0) {
                if (connectionState.pendingWire && connectionState.pendingWire.kind !== "bus")
                    connectionState.connectPending(bus.id, port)
                else
                    connectionState.startBusWire(bus.id, port)
            } else {
                selectionState.selectNode(bus.id, bus.name)
            }
        }
        ToolTip.text: connectionState.pendingWire
                       ? "Connect here"
                       : bus.name + " · drag to rearrange · right-click to remove added buses"
        ToolTip.visible: containsMouse
    }

    Repeater {
        model: geometryState.busPortIndices(bus)
        delegate: MouseArea {
            property int portIndex: modelData
            width: 24
            height: 24
            cursorShape: Qt.CrossCursor
            z: 10
            x: geometryState.busPortMarkerX(bus, portIndex, parent.width) - width / 2
            y: geometryState.busPortMarkerY(bus, portIndex, parent.height) - height / 2
            onClicked: {
                if (connectionState.pendingWire && connectionState.pendingWire.kind !== "bus")
                    connectionState.connectPending(bus.id, portIndex)
                else
                    connectionState.startBusWire(bus.id, portIndex)
            }
            ToolTip.text: ["Left bus port", "Right bus port", "Top bus port", "Bottom bus port"][portIndex]
            ToolTip.visible: containsMouse
        }
    }
}
