import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

ColumnLayout {
	property var controller
	property var selectionState
	property var propertiesState
	property var networkConfiguration: ({})
	property color mutedColor
	Layout.fillWidth: true
	spacing: 12

	Label {
		visible: controller.templateId === "emt3-canvas" && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(selectionState.selectedComponentKind)
		text: "Line voltage · V RMS"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("voltageV", networkConfiguration.nominalVoltageV || 400))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "voltageV", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "voltage-source-norton"
		text: "Norton source resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "voltage-source-norton"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("resistanceOhm", 0.1))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e9
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		text: "Rated apparent power · VA"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("ratedApparentPowerVA", 100000))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "ratedApparentPowerVA", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		text: "Active power setpoint · W"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("activePowerW", 30000))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "activePowerW", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		text: "Voltage setpoint · V"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && propertiesState.selectedComponentSupportsSetpoints()
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("voltageV", networkConfiguration.nominalVoltageV || 400))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "voltageV", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Repeater {
		model: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-gfm" ? [
			{
				key: "virtualInertia",
				label: "Virtual inertia · s",
				value: 0.2
			},
			{
				key: "dampingCoefficient",
				label: "Damping coefficient",
				value: 25.0
			},
			{
				key: "voltageDroopGain",
				label: "PCC voltage droop gain",
				value: 1.0 / 15.0
			},
			{
				key: "reactiveIntegralGain",
				label: "Reactive power integral gain",
				value: 0.3
			},
			{
				key: "reactivePowerDroopGain",
				label: "Reactive power droop · pu/pu",
				value: 1.0 / 15.0
			},
			{
				key: "reactiveDroopCutoffHz",
				label: "Reactive droop cutoff · Hz",
				value: 10.0
			},
			{
				key: "activeDampingGain",
				label: "Active damping gain",
				value: 0.0
			},
			{
				key: "powerFilterCutoffHz",
				label: "Power filter cutoff · Hz",
				value: 100.0 / (2.0 * Math.PI),
				minimum: 0.000001
			},
			{
				key: "gridCurrentFeedforward",
				label: "Grid current feedforward",
				value: 0.0,
				minimum: -1e9
			},
			{
				key: "virtualResistanceOhm",
				label: "Virtual resistance · Ω",
				value: 0.0
			},
			{
				key: "virtualReactanceOhm",
				label: "Virtual reactance · Ω",
				value: 0.0,
				minimum: -1e9
			}
		] : []
		delegate: ColumnLayout {
			required property var modelData
			Layout.fillWidth: true
			spacing: 4
			Label {
				text: modelData.label
				color: mutedColor
				font.pixelSize: 10
			}
			TextField {
				objectName: "gfmParameter_" + modelData.key
				Layout.fillWidth: true
				implicitHeight: 32
				text: String(propertiesState.selectedComponentValue(modelData.key, modelData.value))
				validator: DecimalDoubleValidator {
					bottom: modelData.minimum === undefined ? 0 : modelData.minimum
					top: 1e9
					decimals: 9
				}
				onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, modelData.key, DecimalInput.parse(text))
				onAccepted: focus = false
			}
		}
	}
}
