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
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		text: "Filter inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("filterInductanceH", selectionState.selectedComponentKind === "vsi-voltage-control-vco" ? 100e-6 : 2e-3))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1000
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "filterInductanceH", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		text: "Filter capacitance · F"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("filterCapacitanceF", selectionState.selectedComponentKind === "vsi-voltage-control-vco" ? 2.5e-3 : 10e-6))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1000
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "filterCapacitanceF", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		text: "Filter resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("filterResistanceOhm", selectionState.selectedComponentKind === "vsi-voltage-control-vco" ? 2.07e-3 : 0.2))
		validator: DecimalDoubleValidator {
			bottom: 0
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "filterResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		text: "Coupling resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["vsi-state-space", "vsi-voltage-control-vco"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("couplingResistanceOhm", selectionState.selectedComponentKind === "vsi-voltage-control-vco" ? 10e-6 : 0.2))
		validator: DecimalDoubleValidator {
			bottom: 0.000000001
			top: 1000000
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "couplingResistanceOhm", DecimalInput.parse(text))
		onAccepted: focus = false
	}
}
