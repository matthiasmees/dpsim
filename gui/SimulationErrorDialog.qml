import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Dialog {
    id: errorDialog

    required property var controller
    required property var applicationWindow
    required property color textColor
    required property color canvasColor
    required property color mutedColor
    property bool errorDetailsExpanded: false

    objectName: "simulationErrorDialog"
    title: controller.errorTitle
    modal: true
    width: Math.min(560, applicationWindow.width - 40)
    height: errorDetailsExpanded ? Math.min(470, applicationWindow.height - 60) : implicitHeight
    anchors.centerIn: parent
    standardButtons: Dialog.Ok
    onClosed: controller.clearError()

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: errorDialog.controller.errorGuidance
            wrapMode: Text.WordWrap
            color: errorDialog.textColor
        }

        RowLayout {
            Button {
                objectName: "errorDetailsToggle"
                text: errorDialog.errorDetailsExpanded ? "Hide technical details" : "Show technical details"
                onClicked: errorDialog.errorDetailsExpanded = !errorDialog.errorDetailsExpanded
            }
            Item { Layout.fillWidth: true }
            Button {
                visible: errorDialog.errorDetailsExpanded
                text: "Copy"
                onClicked: {
                    errorDetailsText.selectAll()
                    errorDetailsText.copy()
                    errorDetailsText.deselect()
                }
            }
        }

        ScrollView {
            visible: errorDialog.errorDetailsExpanded
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 230 : 0
            clip: true

            TextArea {
                id: errorDetailsText
                objectName: "simulationErrorDetails"
                readOnly: true
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                text: errorDialog.controller.errorDetails
                color: errorDialog.textColor
                background: Rectangle {
                    color: errorDialog.canvasColor
                    radius: 4
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: "The full error was also added to Activity in Results & Logs."
            color: errorDialog.mutedColor
            font.pixelSize: 10
            wrapMode: Text.WordWrap
        }
    }
}
