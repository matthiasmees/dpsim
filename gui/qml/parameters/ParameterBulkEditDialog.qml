import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

Dialog {
    id: dialog

    required property var applicationWindow
    required property var parameterState
    required property color textColor
    required property color mutedColor
    required property color errorColor

    objectName: "parameterBulkEditDialog"
    title: "Bulk parameter edit"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, applicationWindow.width - 32)
    standardButtons: Dialog.NoButton

    ColumnLayout {
        width: parent.width
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: "Apply one validated change to " + dialog.parameterState.selectedParameterTableRows().length + " selected components. Preview the resulting values before applying."
            color: dialog.mutedColor
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Label { text: "Parameter"; color: dialog.textColor }
            ComboBox {
                id: parameterBox
                objectName: "bulkParameterKey"
                Layout.fillWidth: true
                model: dialog.parameterState.selectedParameterBulkKeys()
                currentIndex: 0
            }
        }

        RowLayout {
            Label { text: "Change"; color: dialog.textColor }
            ComboBox {
                id: operationBox
                objectName: "bulkParameterOperation"
                model: ["Set value", "Increase by %", "Add value"]
                currentIndex: 0
            }
            TextField {
                id: amountField
                objectName: "bulkParameterAmount"
                Layout.preferredWidth: 110
                placeholderText: operationBox.currentText === "Increase by %" ? "%" : dialog.parameterState.parameterBulkUnitLabel(parameterBox.currentText)
                text: "10"
                validator: DecimalDoubleValidator { bottom: -1e12; top: 1e12; decimals: 8 }
            }
        }

        Label {
            objectName: "bulkParameterPreview"
            Layout.fillWidth: true
            color: dialog.mutedColor
            font.pixelSize: 10
            wrapMode: Text.WordWrap
            text: {
                const key = parameterBox.currentText
                const operation = operationBox.currentText
                const amount = DecimalInput.parse(amountField.text)
                const rows = dialog.parameterState.selectedParameterTableRows()
                const preview = []
                if (!key || !isFinite(amount))
                    return "Enter a valid numeric value to preview the change."
                const unitLabel = operation === "Increase by %" ? "%" : dialog.parameterState.parameterBulkUnitLabel(key)
                for (let i = 0; i < rows.length && i < 5; ++i) {
                    const parameter = rows[i].editable.find(candidate => candidate.key === key)
                    if (!parameter)
                        continue
                    const current = Number(parameter.value)
                    const currentDisplay = Number(dialog.parameterState.parameterBulkDisplayValue(current, key))
                    const nextDisplay = operation === "Increase by %"
                        ? currentDisplay * (1 + amount / 100)
                        : (operation === "Add value" ? currentDisplay + amount : amount)
                    preview.push(rows[i].name + ": " + dialog.parameterState.parameterTableDisplayValue(currentDisplay) + " → " + dialog.parameterState.parameterTableDisplayValue(nextDisplay) + " " + unitLabel)
                }
                return preview.length
                    ? "Preview\n" + preview.join("\n") + (rows.length > preview.length ? "\n…and " + (rows.length - preview.length) + " more" : "")
                    : "No compatible parameter is shared by the selected components."
            }
        }

        Label {
            visible: dialog.parameterState.bulkError !== ""
            Layout.fillWidth: true
            text: dialog.parameterState.bulkError
            color: dialog.errorColor
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Item { Layout.fillWidth: true }
            Button { text: "Cancel"; onClicked: dialog.close() }
            Button {
                objectName: "applyBulkParameterEdit"
                text: "Apply"
                highlighted: true
                enabled: parameterBox.currentText !== "" && amountField.acceptableInput
                onClicked: {
                    if (dialog.parameterState.applyParameterBulk(parameterBox.currentText, operationBox.currentText, DecimalInput.parse(amountField.text)))
                        dialog.close()
                }
            }
        }
    }
}
