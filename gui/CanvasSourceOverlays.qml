import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Item {
    id: canvasSourceOverlays
    required property bool genericCxxExample
    required property bool hasDiagramBuses
    required property bool cppReadonly
    required property var networkConfiguration
    required property var canvasItem
    required property color canvasColor
    required property color textColor
    required property color mutedColor

    z: 6
    x: canvasItem.x
    y: canvasItem.y
    width: canvasItem.width
    height: canvasItem.height

    Rectangle {
        z: 6
        anchors.fill: parent
        visible: canvasSourceOverlays.genericCxxExample && !canvasSourceOverlays.hasDiagramBuses
        color: canvasSourceOverlays.canvasColor

        Column {
            anchors.centerIn: parent
            width: Math.min(parent.width - 80, 520)
            spacing: 10

            Label {
                width: parent.width
                text: "Run this C++ example to render its topology"
                color: canvasSourceOverlays.textColor
                font.pixelSize: 15
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            Label {
                width: parent.width
                text: "The GUI will draw its buses, component blocks and connections natively. Examples without a SystemTopology will show no network."
                color: canvasSourceOverlays.mutedColor
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    Rectangle {
        z: 7
        anchors.fill: parent
        visible: canvasSourceOverlays.cppReadonly
        color: canvasSourceOverlays.canvasColor

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: (canvasSourceOverlays.networkConfiguration.demoName || "DPsim C++ source") + " · read-only"
                color: canvasSourceOverlays.textColor
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }

            Label {
                Layout.fillWidth: true
                text: "Source text is embedded in this project."
                color: canvasSourceOverlays.mutedColor
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                TextArea {
                    objectName: "readOnlyCppSourceView"
                    text: canvasSourceOverlays.networkConfiguration.cppSourceText || ""
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.NoWrap
                    font.family: "monospace"
                    font.pixelSize: 11
                    color: canvasSourceOverlays.textColor
                }
            }
        }
    }
}
