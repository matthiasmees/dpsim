import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

ColumnLayout {
    id: parameterField
    property var controller
    property var editorState
    property color mutedColor
    property string componentKind
    property string componentId
    property string label
    property string parameterKey
    property real defaultValue: 0
    property real minimumValue: 0
    property real maximumValue: 1e12
    property int decimals: 8

    Layout.fillWidth: true
    spacing: 3

    Label {
        Layout.fillWidth: true
        text: parameterField.label
        color: parameterField.mutedColor
        font.pixelSize: 10
        wrapMode: Text.WrapAnywhere
    }
    TextField {
        objectName: "editableParameter_" + parameterField.parameterKey
        Layout.fillWidth: true
        implicitHeight: 32
        horizontalAlignment: TextInput.AlignRight
        text: String(parameterField.editorState.selectedComponentValue(
                         parameterField.parameterKey,
                         parameterField.defaultValue))
        validator: DecimalDoubleValidator {
            bottom: parameterField.minimumValue
            top: parameterField.maximumValue
            decimals: parameterField.decimals
        }
        onEditingFinished: parameterField.controller.setComponentValue(
                               parameterField.componentKind, parameterField.componentId,
                               parameterField.parameterKey, DecimalInput.parse(text))
        onAccepted: focus = false
    }
}
