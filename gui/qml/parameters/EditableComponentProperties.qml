import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: componentProperties
    objectName: "editableComponentProperties"
    property var selectionState
    property var editorState
    property var controller
    property var networkConfiguration: ({})
    property color mutedColor
    readonly property bool loadSelected: selectionState.selectedComponentKind === "load"
    readonly property bool lineSelected: selectionState.selectedComponentKind === "line"
    readonly property bool transformerSelected:
        ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
    readonly property var parameterFields: {
        if (loadSelected) {
            var activePowerKey = controller.templateId === "ieee9-pf"
                    ? "activePowerMw" : "activePowerKw"
            var reactivePowerKey = controller.templateId === "ieee9-pf"
                    ? "reactivePowerMvar" : "reactivePowerKvar"
            return [
                {
                    label: "Active power · " + (controller.templateId === "ieee9-pf" ? "MW" : "kW"),
                    key: activePowerKey,
                    defaultValue: controller.templateId === "ieee9-pf"
                            ? 10 : Number(networkConfiguration.loadActiveKw || 0),
                    minimumValue: 0,
                    maximumValue: 100000000,
                    decimals: 4
                },
                {
                    label: "Reactive power · " + (controller.templateId === "ieee9-pf" ? "Mvar" : "kvar"),
                    key: reactivePowerKey,
                    defaultValue: controller.templateId === "ieee9-pf"
                            ? 5 : Number(networkConfiguration.loadReactiveKvar || 0),
                    minimumValue: 0,
                    maximumValue: 100000000,
                    decimals: 4
                }
            ]
        }
        if (lineSelected) {
            return [
                {label: "Resistance · Ω", key: "resistanceOhm", defaultValue: networkConfiguration.lineResistance || 0.05, minimumValue: 0.000001, maximumValue: 1000, decimals: 6},
                {label: "Inductance · H", key: "inductanceH", defaultValue: 0.1, minimumValue: 0.000001, maximumValue: 1000, decimals: 6},
                {label: "Capacitance · F", key: "capacitanceF", defaultValue: 0.1e-6, minimumValue: 0, maximumValue: 1, decimals: 9}
            ]
        }
        if (transformerSelected) {
            return [
                {label: "Resistance · Ω", key: "resistanceOhm", defaultValue: 0, minimumValue: 0, maximumValue: 1000, decimals: 6},
                {label: "Inductance · H", key: "inductanceH", defaultValue: 0.0808, minimumValue: 0, maximumValue: 1000, decimals: 6}
            ]
        }
        return []
    }

    Layout.fillWidth: true
    visible: controller.templateId === "slack-piline-load" &&
             selectionState.selectedComponentId !== "" &&
             parameterFields.length > 0
    spacing: 3

    Repeater {
        model: componentProperties.parameterFields
        delegate: EditableComponentParameter {
            required property var modelData
            controller: componentProperties.controller
            editorState: componentProperties.editorState
            mutedColor: componentProperties.mutedColor
            componentKind: componentProperties.selectionState.selectedComponentKind
            componentId: componentProperties.selectionState.selectedComponentId
            label: modelData.label
            parameterKey: modelData.key
            defaultValue: modelData.defaultValue
            minimumValue: modelData.minimumValue
            maximumValue: modelData.maximumValue
            decimals: modelData.decimals
        }
    }
}
