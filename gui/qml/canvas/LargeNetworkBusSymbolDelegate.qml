import QtQuick
import QtQuick.Controls.Fusion
import DPsim.Gui

Loader {
    required property var geometryState
    required property real canvasGlyphScale
    required property real canvasFontScale
    required property color textColor
    required property var canvasItem
    required property var viewportItem
    required property var modelData
    readonly property var bus: modelData
    // canvasScene already applies diagram.scaleFactor to this delegate.
    property real glyphScale: canvasGlyphScale
    property real viewportScale: canvasItem.scaleFactor
    property point viewportPosition: Qt.point(
        canvasItem.parent.x - viewportItem.contentX + x * viewportScale,
        canvasItem.parent.y - viewportItem.contentY + y * viewportScale)

    objectName: "overviewBus-" + bus.id
    // Below 8% the canvas renderer draws a compact busbar stroke instead.
    active: viewportScale >= 0.08 &&
            viewportPosition.x + width * viewportScale >= 0 &&
            viewportPosition.y + height * viewportScale >= 0 &&
            viewportPosition.x <= viewportItem.width &&
            viewportPosition.y <= viewportItem.height
    asynchronous: false
    width: geometryState.busGlyphWidth(bus) * glyphScale
    height: geometryState.busGlyphHeight(bus) * glyphScale
    x: bus.x * canvasItem.sceneWidth - width / 2
    y: bus.y * canvasItem.sceneHeight - height / 2

    sourceComponent: Component {
        Item {
            anchors.fill: parent
            property var bus: parent.bus
            property real glyphScale: parent.glyphScale

            SymbolImage {
                anchors.centerIn: parent
                width: geometryState.busGlyphWidth(bus) * parent.glyphScale
                height: geometryState.busGlyphHeight(bus) * parent.glyphScale
                source: geometryState.busSymbolUrl(bus)
                tint: geometryState.componentSymbolTint("bus")
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                visible: canvasItem.scaleFactor >= 0.08
                text: bus.name || bus.id
                color: textColor
                font.pixelSize: Math.max(9, 12 * canvasFontScale)
                font.weight: Font.DemiBold
            }
        }
    }
}
