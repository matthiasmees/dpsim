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
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		text: "Resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("resistanceOhm", selectionState.selectedComponentKind === "half-decoupling-line" ? 0.5 : (selectionState.selectedComponentKind === "ssn-rlc" ? 10 : 0.05)))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		text: "Inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inductanceH", selectionState.selectedComponentKind === "half-decoupling-line" ? 0.01 : (selectionState.selectedComponentKind === "ssn-pi-line" ? 0.0001 : (selectionState.selectedComponentKind === "ssn-rlc" ? 0.05 : 0.1))))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		text: "Capacitance · F"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("capacitanceF", selectionState.selectedComponentKind === "half-decoupling-line" ? 1e-4 : (selectionState.selectedComponentKind === "ssn-rlc" ? 15e-6 : 1e-7)))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "capacitanceF", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind)
		text: "Active power · W"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("activePowerW", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind) ? 10000 : 30000))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "activePowerW", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind)
		text: "Reactive power · var"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("reactivePowerVar", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(selectionState.selectedComponentKind) ? 5000 : 15000))
		validator: DecimalDoubleValidator {
			bottom: -1e12
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "reactivePowerVar", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Pole pairs"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("polePairs", 2))
		validator: IntValidator {
			bottom: 1
			top: 100
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "polePairs", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Stator resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("statorResistanceOhm", 2.0))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "statorResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Rotor resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("rotorResistanceOhm", 1.5))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "rotorResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Stator inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("statorInductanceH", 0.16))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "statorInductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Rotor inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("rotorInductanceH", 0.16))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "rotorInductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Mutual inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("mutualInductanceH", 0.15))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "mutualInductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Rotor inertia · kg m²"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("rotorInertiaKgM2", 0.05))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1e6
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "rotorInertiaKgM2", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		text: "Mechanical damping · N m s/rad"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-induction-motor"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("mechanicalDampingNmS", 0.00318309886184))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "mechanicalDampingNmS", DecimalInput.parse(text))
		onAccepted: focus = false
	}
}
