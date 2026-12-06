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
    property real glyphScale: canvasGlyphScale * canvasItem.scaleFactor

    objectName: "overviewComponent-" + block.id
    // Keep off-screen equipment delegates dormant until the user pans them into
    // view. This is especially important for IEEE118 imports.
    active: canvasItem.scaleFactor >= 0.08 &&
            x + width >= 0 && y + height >= 0 &&
            x <= viewportItem.width && y <= viewportItem.height
    asynchronous: false
    width: geometryState.componentGlyphWidth(block) * glyphScale
    height: geometryState.componentGlyphHeight(block) * glyphScale
    x: (block.x * canvasItem.sceneWidth - canvasItem.viewOriginX) * canvasItem.scaleFactor - width / 2
    y: (block.y * canvasItem.sceneHeight - canvasItem.viewOriginY) * canvasItem.scaleFactor - height / 2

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
                    x: parent.width / 2 + offset.x * canvasItem.scaleFactor - width / 2
                    y: parent.height / 2 + offset.y * canvasItem.scaleFactor - height / 2
                    color: block.kind === "transformer" || block.kind === "source"
                           ? blueColor : accentColor
                }
            }
            Label {
                property bool verticalPorts: geometryState.componentHasVerticalPorts(block)
                x: verticalPorts ? parent.width + 2 : (parent.width - width) / 2
                y: verticalPorts ? (parent.height - height) / 2 : parent.height
                visible: !true || canvasItem.scaleFactor >= 0.08
                text: block.title || block.id
                color: textColor
                font.pixelSize: true
                             ? Math.max(9, 11 * canvasFontScale)
                             : 11 * canvasFontScale * parent.glyphScale
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                width: Math.max(parent.width, true
                                ? 88 : 88 * parent.glyphScale)
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
