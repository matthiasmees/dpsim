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
    property real glyphScale: canvasGlyphScale * canvasItem.scaleFactor

    objectName: "overviewBus-" + bus.id
    active: canvasItem.scaleFactor >= 0.08 &&
            x + width >= 0 && y + height >= 0 &&
            x <= viewportItem.width && y <= viewportItem.height
    asynchronous: false
    width: geometryState.busGlyphWidth(bus) * glyphScale
    height: geometryState.busGlyphHeight(bus) * glyphScale
    x: (bus.x * canvasItem.sceneWidth - canvasItem.viewOriginX) * canvasItem.scaleFactor - width / 2
    y: (bus.y * canvasItem.sceneHeight - canvasItem.viewOriginY) * canvasItem.scaleFactor - height / 2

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
                visible: !true || canvasItem.scaleFactor >= 0.08
                text: bus.name || bus.id
                color: textColor
                font.pixelSize: true
                             ? Math.max(9, 12 * canvasFontScale)
                             : 12 * canvasFontScale * parent.glyphScale
                font.weight: Font.DemiBold
            }
        }
    }
}
