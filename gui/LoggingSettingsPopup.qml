import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Popup {
		property var applicationWindow
		property var controller
		property color panelColor
		property color lineColor
		property color textColor
		property color mutedColor
		id: loggingPopup
		objectName: "loggingPopup"
		parent: applicationWindow.contentItem
		x: Math.max(12, applicationWindow.width - width - 16)
		y: 68
		width: Math.min(360, applicationWindow.width - 24)
		height: Math.min(460, applicationWindow.height - 100)
		padding: 16
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: loggingPopup.panelColor; border.color: loggingPopup.lineColor; radius: 8 }
		ColumnLayout {
			anchors.fill: parent; spacing: 8
			RowLayout { Label { text: "Simulation logging"; color: loggingPopup.textColor; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: loggingPopup.close() } }
			Label { Layout.fillWidth: true; text: "Choose which time-series signals to record on the next DP or EMT run. Power-flow initialization results are always saved. In EMT, choose RMS magnitudes, individual phases, or both."; color: loggingPopup.mutedColor; wrapMode: Text.WordWrap }
			CheckBox {
				objectName: "logBusVoltagesCheckBox"
				text: "Bus voltages"
				checked: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("busVoltages", checked)
			}
			CheckBox {
				objectName: "logVoltageRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS voltage magnitudes"
				checked: controller.loggingOptions.voltageRms
				enabled: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("voltageRms", checked)
			}
			CheckBox {
				objectName: "logVoltagePhasesCheckBox"
				leftPadding: 28
				text: "Individual voltage phases"
				checked: controller.loggingOptions.voltagePhases
				enabled: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("voltagePhases", checked)
			}
			CheckBox {
				objectName: "logComponentCurrentsCheckBox"
				text: "Component currents"
				checked: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("componentCurrents", checked)
			}
			CheckBox {
				objectName: "logCurrentRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS current magnitudes"
				checked: controller.loggingOptions.currentRms
				enabled: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("currentRms", checked)
			}
			CheckBox {
				objectName: "logCurrentPhasesCheckBox"
				leftPadding: 28
				text: "Individual current phases"
				checked: controller.loggingOptions.currentPhases
				enabled: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("currentPhases", checked)
			}
			CheckBox {
				objectName: "logPowerCheckBox"
				text: "Active and reactive power"
				checked: controller.loggingOptions.power
				onToggled: controller.setLoggingOption("power", checked)
			}
			CheckBox {
				objectName: "logDeviceStateCheckBox"
				text: "Frequency and device state"
				checked: controller.loggingOptions.deviceState
				onToggled: controller.setLoggingOption("deviceState", checked)
			}
			CheckBox {
				objectName: "logControllerStatesCheckBox"
				text: "GFM/GFL controller states"
				checked: controller.loggingOptions.controllerStates
				onToggled: controller.setLoggingOption("controllerStates", checked)
			}
		}
	}
