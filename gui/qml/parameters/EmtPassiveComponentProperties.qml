import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

ColumnLayout {
	property var controller
	property var selectionState
	property var propertiesState
	property color mutedColor
	Layout.fillWidth: true
	spacing: 12

	Label {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "rx-line" || selectionState.selectedComponentKind === "resistor" || selectionState.selectedComponentKind === "series-resistor")
		text: "Resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "rx-line" || selectionState.selectedComponentKind === "resistor" || selectionState.selectedComponentKind === "series-resistor")
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("resistanceOhm", (selectionState.selectedComponentKind === "resistor" || selectionState.selectedComponentKind === "series-resistor") ? 10 : 0.01))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "rx-line" || selectionState.selectedComponentKind === "inductor")
		text: "Inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "rx-line" || selectionState.selectedComponentKind === "inductor")
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inductanceH", selectionState.selectedComponentKind === "inductor" ? 0.01 : 0.1e-3))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		text: "Unsaturated inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inductanceH", 0.01))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		text: "Saturation knee current · A"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("kneeCurrentA", 100))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "kneeCurrentA", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		text: "Saturation current · A"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("saturationCurrentA", 200))
		validator: DecimalDoubleValidator {
			bottom: 0.000002
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "saturationCurrentA", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		text: "Saturated inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "piecewise-linear-inductor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("saturationInductanceH", 0.001))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "saturationInductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-inductor"
		text: "SSN inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-inductor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inductanceH", 0.5))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-capacitor"
		text: "SSN capacitance · F"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-capacitor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("capacitanceF", 10e-6))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "capacitanceF", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "capacitor"
		text: "Capacitance · F"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "capacitor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("capacitanceF", 1e-6))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "capacitanceF", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "shunt"
		text: "Conductance · S"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "shunt"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("conductanceS", 1e-6))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "conductanceS", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "shunt"
		text: "Susceptance · S"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "shunt"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("susceptanceS", 0))
		validator: DecimalDoubleValidator {
			bottom: -1e6
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "susceptanceS", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		text: "Switch state"
		color: mutedColor
		font.pixelSize: 10
	}
	Switch {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		text: checked ? "Closed" : "Open"
		checked: Boolean(propertiesState.selectedComponentValue("closed", true))
		onToggled: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "closed", checked ? 1 : 0)
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		text: "Open resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("openResistanceOhm", 1e6))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "openResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		text: "Closed resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && (selectionState.selectedComponentKind === "series-switch" || selectionState.selectedComponentKind === "switch")
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("closedResistanceOhm", 1e-3))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e12
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "closedResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
}
