import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

ColumnLayout {
	property var controller
	property var selectionState
	property var propertiesState
	property var networkConfiguration: ({})
	property color mutedColor
	Layout.fillWidth: true
	spacing: 12

	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Primary nominal voltage · V"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("nominalVoltagePrimaryV", networkConfiguration.nominalVoltageV || 400))
		validator: DoubleValidator {
			bottom: 0
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "nominalVoltagePrimaryV", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Secondary nominal voltage · V"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("nominalVoltageSecondaryV", networkConfiguration.nominalVoltageV || 400))
		validator: DoubleValidator {
			bottom: 0
			top: 1e9
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "nominalVoltageSecondaryV", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Rated apparent power · VA"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("ratedPowerVA", 100000))
		validator: DoubleValidator {
			bottom: 0
			top: 1e12
			decimals: 6
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "ratedPowerVA", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Turns ratio magnitude"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("ratioAbs", 1))
		validator: DoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "ratioAbs", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Phase shift · rad (PF/DP; EMT requires 0)"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("phaseShiftRad", 0))
		validator: DoubleValidator {
			bottom: -6.283185
			top: 6.283185
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "phaseShiftRad", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Series resistance · Ω"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("resistanceOhm", 0.01))
		validator: DoubleValidator {
			bottom: 0
			top: 1e9
			decimals: 9
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "resistanceOhm", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		text: "Leakage inductance · H"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && ["transformer", "ssn-transformer"].includes(selectionState.selectedComponentKind)
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("inductanceH", 0.1e-3))
		validator: DoubleValidator {
			bottom: 0
			top: 1e6
			decimals: 12
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "inductanceH", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-transformer"
		text: "No-load current · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-transformer"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("noLoadCurrentPu", 0.01))
		validator: DoubleValidator {
			bottom: 0.000001
			top: 10
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "noLoadCurrentPu", Number(text))
		onAccepted: focus = false
	}
	Label {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-transformer"
		text: "No-load loss · pu"
		color: mutedColor
		font.pixelSize: 10
	}
	TextField {
		visible: controller.templateId === "emt3-canvas" && selectionState.selectedComponentKind === "ssn-transformer"
		Layout.fillWidth: true
		implicitHeight: 32
		text: String(propertiesState.selectedComponentValue("noLoadLossPu", 0.001))
		validator: DoubleValidator {
			bottom: 0.000001
			top: 1
			decimals: 8
		}
		onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind, selectionState.selectedComponentId, "noLoadLossPu", Number(text))
		onAccepted: focus = false
	}
}
