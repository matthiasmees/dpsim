import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

ColumnLayout {
    id: caseProperties
    property var selectionState
    property var controller
    property var networkConfiguration: ({})
    property color textColor
    property color mutedColor

    Layout.fillWidth: true
    visible: controller.templateId === "slack-piline-load" &&
             selectionState.selectedComponentId === ""

    Label {
        text: "Case parameters · used by solver"
        color: caseProperties.textColor
        font.pixelSize: 11
        font.weight: Font.DemiBold
        topPadding: 4
    }
    Label { text: "Slack source bus"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    ComboBox {
        objectName: "editableCaseSourceBus"
        Layout.fillWidth: true
        model: networkConfiguration.buses || []
        textRole: "name"
        currentIndex: {
            var buses = networkConfiguration.buses || []
            for (var i = 0; i < buses.length; i++)
                if (buses[i].id === networkConfiguration.sourceBus)
                    return i
            return 0
        }
        onActivated: function(index) {
            controller.setConfigurationString("sourceBus", model[index].id)
        }
    }
    Label { text: "Source voltage"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            objectName: "editableCaseSourceVoltage"
            text: String(networkConfiguration.sourceVoltageKv === undefined ? 20 : networkConfiguration.sourceVoltageKv)
            Layout.fillWidth: true
            implicitHeight: 32
            horizontalAlignment: TextInput.AlignRight
            validator: DecimalDoubleValidator { bottom: 1; top: 1000; decimals: 3 }
            onEditingFinished: controller.setConfigurationValue("sourceVoltageKv", DecimalInput.parse(text))
            onAccepted: focus = false
        }
        Label { text: "kV"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    }
    Label { text: "Default load active power"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            text: String(networkConfiguration.loadActiveKw === undefined ? 100 : networkConfiguration.loadActiveKw)
            Layout.fillWidth: true
            implicitHeight: 32
            horizontalAlignment: TextInput.AlignRight
            validator: DecimalDoubleValidator { bottom: 0; top: 100000; decimals: 3 }
            onEditingFinished: controller.setConfigurationValue("loadActiveKw", DecimalInput.parse(text))
            onAccepted: focus = false
        }
        Label { text: "kW"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    }
    Label { text: "Default load reactive power"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            text: String(networkConfiguration.loadReactiveKvar === undefined ? 50 : networkConfiguration.loadReactiveKvar)
            Layout.fillWidth: true
            implicitHeight: 32
            horizontalAlignment: TextInput.AlignRight
            validator: DecimalDoubleValidator { bottom: 0; top: 100000; decimals: 3 }
            onEditingFinished: controller.setConfigurationValue("loadReactiveKvar", DecimalInput.parse(text))
            onAccepted: focus = false
        }
        Label { text: "kvar"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    }
    Label { text: "Default line resistance"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            text: String(networkConfiguration.lineResistance === undefined ? 0.05 : networkConfiguration.lineResistance)
            Layout.fillWidth: true
            implicitHeight: 32
            horizontalAlignment: TextInput.AlignRight
            validator: DecimalDoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
            onEditingFinished: controller.setConfigurationValue("lineResistance", DecimalInput.parse(text))
            onAccepted: focus = false
        }
        Label { text: "Ω"; color: caseProperties.mutedColor; font.pixelSize: 10 }
    }
}
