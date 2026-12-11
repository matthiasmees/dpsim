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
	property bool selectedSupportsSsnGovernor: ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
	Layout.fillWidth: true
	spacing: 12

	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Pole count"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("poleNumber", 2))
		validator: IntValidator {
			bottom: 1
			top: 100
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "poleNumber", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Nominal field current · A"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("nominalFieldCurrentA", 1300))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "nominalFieldCurrentA", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind)
		text: "Stator resistance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("statorResistancePu", 0.003))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "statorResistancePu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Leakage inductance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("leakageInductancePu", 0.15))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "leakageInductancePu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: "Inertia constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inertiaSeconds", 3.5))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 10000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inertiaSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "d-axis inductance · pu" : "Synchronous d-axis reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xdPu", 1.8))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "q-axis inductance · pu" : "Synchronous q-axis reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xqPu", 1.7))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(selectionState.selectedComponentKind)
		text: "Zero-sequence reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("x0Pu", 0.1))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "x0Pu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "d-axis transient inductance · pu" : "d-axis transient reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xdTransientPu", 0.3))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdTransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "q-axis transient inductance · pu" : "q-axis transient reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xqTransientPu", 0.55))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqTransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: "d-axis transient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("td0TransientSeconds", 8.0))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0TransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: "q-axis transient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("tq0TransientSeconds", 0.4))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0TransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "d-axis subtransient inductance · pu" : "d-axis subtransient reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xdSubtransientPu", 0.2))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdSubtransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(selectionState.selectedComponentKind) ? "q-axis subtransient inductance · pu" : "q-axis subtransient reactance · pu")
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xqSubtransientPu", 0.2))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqSubtransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: "d-axis subtransient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("td0SubtransientSeconds", 0.03))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0SubtransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		text: "q-axis subtransient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "ssn-synchronous-generator-full-order", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("tq0SubtransientSeconds", 0.05))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0SubtransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		text: "Inertia constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inertiaSeconds", 3.5))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e4
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inertiaSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		text: "Armature resistance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("resistancePu", 0.003))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 100
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistancePu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "synchronous-generator-transient-stability"
		text: "Transient reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "synchronous-generator-transient-stability"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("transientReactancePu", 0.3))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "transientReactancePu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Transient d-axis reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xdTransientPu", 0.3))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdTransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Transient q-axis reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xqTransientPu", 0.55))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqTransientPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Synchronous d-axis reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xdPu", 1.8))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "Synchronous q-axis reactance · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("xqPu", 1.7))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "d-axis transient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("td0TransientSeconds", 8.0))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e5
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0TransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		text: "q-axis transient time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("tq0TransientSeconds", 0.4))
		validator: DecimalDoubleValidator {
			bottom: 0.000001
			top: 1e5
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0TransientSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		text: "Mechanical damping · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["ssn-synchronous-generator", "ssn-synchronous-generator-full-order", "synchronous-generator-transient-stability"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("dampingPu", 1.0))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "dampingPu", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	CheckBox {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor
		text: "Enable turbine and governor"
		checked: Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		onToggled: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorEnabled", checked)
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Governor droop · pu speed / pu power"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("governorDroop", 0.05))
		validator: DecimalDoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorDroop", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Governor time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("governorTimeConstantSeconds", 0.2))
		validator: DecimalDoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorTimeConstantSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Turbine time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectedSupportsSsnGovernor && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("turbineTimeConstantSeconds", 0.5))
		validator: DecimalDoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "turbineTimeConstantSeconds", DecimalInput.parse(text))
		onAccepted: focus = false
	}
}
