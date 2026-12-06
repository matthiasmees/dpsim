import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Dialogs
import QtQuick.Layouts

Dialog {
    id: dialog

    required property var controller
    required property var applicationWindow
    required property var projectDialogs
    required property bool integrationEnabled
    required property color textColor
    required property color mutedColor

    signal integrationChanged(bool enabled)

    objectName: "exportCppOptionsDialog"
    title: "Export to DPsim C++"
    modal: true
    anchors.centerIn: parent
    width: Math.min(440, applicationWindow.width - 40)
    standardButtons: Dialog.NoButton

    contentItem: ColumnLayout {
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: "Export this model as a standalone DPsim C++ example."
            wrapMode: Text.WordWrap
            color: dialog.textColor
        }

        CheckBox {
            id: integrateCheckBox
            objectName: "integrateCppExportCheckBox"
            text: "Integrate to DPsim"
            checked: dialog.integrationEnabled
            onToggled: dialog.integrationChanged(checked)
        }

        RowLayout {
            Layout.fillWidth: true
            visible: integrateCheckBox.checked
            Label { text: "DPsim source:"; color: dialog.mutedColor }
            TextField {
                objectName: "dpsimSourceRootField"
                Layout.fillWidth: true
                readOnly: true
                text: dialog.controller.dpsimSourceRoot
                selectByMouse: true
            }
            Button {
                objectName: "chooseDpsimSourceRootButton"
                text: "Browse…"
                onClicked: sourceRootDialog.open()
            }
        }

        Label {
            Layout.fillWidth: true
            visible: integrateCheckBox.checked
            text: "Adds the source to the selected checkout’s dpsim/examples/cxx/Imported folder and registers a build target."
            wrapMode: Text.WordWrap
            color: dialog.mutedColor
        }
    }

    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            text: "Cancel"
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        Button {
            objectName: "exportCppChooseFileButton"
            text: "Choose file…"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    onRejected: dialog.close()
    onAccepted: {
        dialog.close()
        dialog.projectDialogs.exportCppDialog.open()
    }

    FolderDialog {
        id: sourceRootDialog
        title: "Choose DPsim source checkout"
        onAccepted: dialog.controller.setDpsimSourceRoot(selectedFolder.toLocalFile())
    }
}
