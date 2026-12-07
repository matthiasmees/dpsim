import QtQuick
import QtQuick.Controls.Fusion
import DPsim.Gui

Loader {
    required property var geometryState
    required property real canvasGlyphScale
    required property real canvasFontScale
    required property color blueColor
    required property color accentColor
    required property color textColor
    required property var canvasItem
    required property var viewportItem
    required property var modelData
    readonly property var block: modelData
    // This delegate is parented to canvasScene, which already applies the
    // diagram zoom. Keep its geometry in scene coordinates and let that one
    // parent transform perform the zoom.
    property real glyphScale: canvasGlyphScale
    property real viewportScale: canvasItem.scaleFactor
    property point viewportPosition: Qt.point(
        canvasItem.parent.x - viewportItem.contentX + x * viewportScale,
        canvasItem.parent.y - viewportItem.contentY + y * viewportScale)

    objectName: "overviewComponent-" + block.id
    // The canvas renderer switches to compact dots below this scale. Keep the
    // SVG delegates inactive there so the detailed symbols are not overdrawn.
    active: viewportScale >= 0.08 &&
            viewportPosition.x + width * viewportScale >= 0 &&
            viewportPosition.y + height * viewportScale >= 0 &&
            viewportPosition.x <= viewportItem.width &&
            viewportPosition.y <= viewportItem.height
    asynchronous: false
    width: geometryState.componentGlyphWidth(block) * glyphScale
    height: geometryState.componentGlyphHeight(block) * glyphScale
    x: block.x * canvasItem.sceneWidth - width / 2
    y: block.y * canvasItem.sceneHeight - height / 2

    sourceComponent: Component {
        Item {
            anchors.fill: parent
            property var block: parent.block
            property real glyphScale: parent.glyphScale

            SymbolImage {
                anchors.centerIn: parent
                width: geometryState.componentSymbolImageWidth(block) * geometryState.blockSizeScale * parent.glyphScale
                height: geometryState.componentSymbolImageHeight(block) * geometryState.blockSizeScale * parent.glyphScale
                source: geometryState.componentSymbolUrl(block.kind, block.title, block.symbolKind, block.rotationDeg, block)
                tint: geometryState.componentSymbolTint(block.kind, block.title, block.symbolKind)
                symbolRotation: geometryState.componentSymbolRotation(
                    block.kind, block.title, block.symbolKind, block.rotationDeg)
            }
            Repeater {
                model: geometryState.isOneTerminalBlock(block) ? 1 : 2
                delegate: Rectangle {
                    property var offset: geometryState.componentPortOffset(block, index, canvasGlyphScale)
                    width: Math.max(2, 7 * parent.glyphScale)
                    height: width
                    radius: width / 2
                    x: parent.width / 2 + offset.x - width / 2
                    y: parent.height / 2 + offset.y - height / 2
                    color: block.kind === "transformer" || block.kind === "source"
                           ? blueColor : accentColor
                }
            }
            Label {
                property bool verticalPorts: geometryState.componentHasVerticalPorts(block)
                x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
                y: verticalPorts ? (parent.height - height) / 2 : parent.height
                visible: canvasItem.scaleFactor >= 0.08
                text: block.title || block.id
                color: textColor
                font.pixelSize: Math.max(9, 11 * canvasFontScale)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                width: Math.max(parent.width, 88 * parent.glyphScale)
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
