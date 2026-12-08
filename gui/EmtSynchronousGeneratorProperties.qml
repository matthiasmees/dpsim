import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

ColumnLayout {
	property var controller
	property var selectionState
	property var propertiesState
	property color mutedColor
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
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "poleNumber", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "nominalFieldCurrentA", Number(text))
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
		validator: DoubleValidator {
			bottom: 0
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "statorResistancePu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "leakageInductancePu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 10000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inertiaSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "x0Pu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdTransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqTransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0TransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0TransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdSubtransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqSubtransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0SubtransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0SubtransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 1e4
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inertiaSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0
			top: 100
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistancePu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "transientReactancePu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdTransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqTransientPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xdPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 100
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "xqPu", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 1e5
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "td0TransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0.000001
			top: 1e5
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "tq0TransientSeconds", Number(text))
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
		validator: DoubleValidator {
			bottom: 0
			top: 1000
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "dampingPu", Number(text))
		onAccepted: focus = false
	}
	CheckBox {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator"
		text: "Enable turbine and governor"
		checked: Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		onToggled: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorEnabled", checked)
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Governor droop · pu speed / pu power"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("governorDroop", 0.05))
		validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorDroop", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Governor time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("governorTimeConstantSeconds", 0.2))
		validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "governorTimeConstantSeconds", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		text: "Turbine time constant · s"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-synchronous-generator" && Boolean(propertiesState.selectedComponentValue("governorEnabled", false))
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("turbineTimeConstantSeconds", 0.5))
		validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "turbineTimeConstantSeconds", Number(text))
		onAccepted: focus = false
	}
}
