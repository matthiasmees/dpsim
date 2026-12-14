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
		property color accentColor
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
		ScrollView {
			id: loggingScrollView
			anchors.fill: parent
			clip: true
			contentWidth: availableWidth
			ColumnLayout {
				width: loggingScrollView.availableWidth
				spacing: 5
			RowLayout { Label { text: "Simulation logging"; color: loggingPopup.textColor; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: loggingPopup.close() } }
			Label { Layout.fillWidth: true; text: "Choose which time-series signals to record on the next DP or EMT run. Power-flow initialization results are always saved. In EMT, choose RMS magnitudes, individual phases, or both."; color: loggingPopup.mutedColor; wrapMode: Text.WordWrap }
			CheckBox {
				id: logBusVoltagesCheckBox
				objectName: "logBusVoltagesCheckBox"
				text: "Bus voltages"
				palette.text: loggingPopup.textColor
				indicator: Rectangle {
					implicitWidth: 16; implicitHeight: 16
					x: logBusVoltagesCheckBox.leftPadding
					y: (logBusVoltagesCheckBox.height - height) / 2
					radius: 3
					color: logBusVoltagesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor
					border.color: logBusVoltagesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor
					Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logBusVoltagesCheckBox.checked; font.pixelSize: 12; font.bold: true }
				}
				contentItem: Text { text: logBusVoltagesCheckBox.text; color: logBusVoltagesCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logBusVoltagesCheckBox.indicator.width + logBusVoltagesCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("busVoltages", checked)
			}
			CheckBox {
				id: logVoltageRmsCheckBox
				objectName: "logVoltageRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS voltage magnitudes"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logVoltageRmsCheckBox.leftPadding; y: (logVoltageRmsCheckBox.height-height)/2; radius: 3; color: logVoltageRmsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logVoltageRmsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logVoltageRmsCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logVoltageRmsCheckBox.text; color: logVoltageRmsCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logVoltageRmsCheckBox.indicator.width + logVoltageRmsCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.voltageRms
				enabled: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("voltageRms", checked)
			}
			CheckBox {
				id: logVoltagePhasesCheckBox
				objectName: "logVoltagePhasesCheckBox"
				leftPadding: 28
				text: "Individual voltage phases"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logVoltagePhasesCheckBox.leftPadding; y: (logVoltagePhasesCheckBox.height-height)/2; radius: 3; color: logVoltagePhasesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logVoltagePhasesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logVoltagePhasesCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logVoltagePhasesCheckBox.text; color: logVoltagePhasesCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logVoltagePhasesCheckBox.indicator.width + logVoltagePhasesCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.voltagePhases
				enabled: controller.loggingOptions.busVoltages
				onToggled: controller.setLoggingOption("voltagePhases", checked)
			}
			CheckBox {
				id: logComponentCurrentsCheckBox
				objectName: "logComponentCurrentsCheckBox"
				text: "Component currents"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logComponentCurrentsCheckBox.leftPadding; y: (logComponentCurrentsCheckBox.height-height)/2; radius: 3; color: logComponentCurrentsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logComponentCurrentsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logComponentCurrentsCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logComponentCurrentsCheckBox.text; color: logComponentCurrentsCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logComponentCurrentsCheckBox.indicator.width + logComponentCurrentsCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("componentCurrents", checked)
			}
			CheckBox {
				id: logCurrentRmsCheckBox
				objectName: "logCurrentRmsCheckBox"
				leftPadding: 28
				text: "Three-phase RMS current magnitudes"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logCurrentRmsCheckBox.leftPadding; y: (logCurrentRmsCheckBox.height-height)/2; radius: 3; color: logCurrentRmsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logCurrentRmsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logCurrentRmsCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logCurrentRmsCheckBox.text; color: logCurrentRmsCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logCurrentRmsCheckBox.indicator.width + logCurrentRmsCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.currentRms
				enabled: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("currentRms", checked)
			}
			CheckBox {
				id: logCurrentPhasesCheckBox
				objectName: "logCurrentPhasesCheckBox"
				leftPadding: 28
				text: "Individual current phases"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logCurrentPhasesCheckBox.leftPadding; y: (logCurrentPhasesCheckBox.height-height)/2; radius: 3; color: logCurrentPhasesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logCurrentPhasesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logCurrentPhasesCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logCurrentPhasesCheckBox.text; color: logCurrentPhasesCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logCurrentPhasesCheckBox.indicator.width + logCurrentPhasesCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.currentPhases
				enabled: controller.loggingOptions.componentCurrents
				onToggled: controller.setLoggingOption("currentPhases", checked)
			}
			CheckBox {
				id: logPowerCheckBox
				objectName: "logPowerCheckBox"
				text: "Active and reactive power"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logPowerCheckBox.leftPadding; y: (logPowerCheckBox.height-height)/2; radius: 3; color: logPowerCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logPowerCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logPowerCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logPowerCheckBox.text; color: logPowerCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logPowerCheckBox.indicator.width + logPowerCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.power
				onToggled: controller.setLoggingOption("power", checked)
			}
			CheckBox {
				id: logPowerSetpointsCheckBox
				objectName: "logPowerSetpointsCheckBox"
				leftPadding: 28
				text: "Power setpoints"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logPowerSetpointsCheckBox.leftPadding; y: (logPowerSetpointsCheckBox.height-height)/2; radius: 3; color: logPowerSetpointsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logPowerSetpointsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logPowerSetpointsCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logPowerSetpointsCheckBox.text; color: logPowerSetpointsCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logPowerSetpointsCheckBox.indicator.width + logPowerSetpointsCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.powerSetpoints
				enabled: controller.loggingOptions.power
				onToggled: controller.setLoggingOption("powerSetpoints", checked)
			}
			CheckBox {
				id: logPowerMeasurementsCheckBox
				objectName: "logPowerMeasurementsCheckBox"
				leftPadding: 28
				text: "Power measurements"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logPowerMeasurementsCheckBox.leftPadding; y: (logPowerMeasurementsCheckBox.height-height)/2; radius: 3; color: logPowerMeasurementsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logPowerMeasurementsCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logPowerMeasurementsCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logPowerMeasurementsCheckBox.text; color: logPowerMeasurementsCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logPowerMeasurementsCheckBox.indicator.width + logPowerMeasurementsCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.powerMeasurements
				enabled: controller.loggingOptions.power
				onToggled: controller.setLoggingOption("powerMeasurements", checked)
			}
			CheckBox {
				id: logDeviceStateCheckBox
				objectName: "logDeviceStateCheckBox"
				text: "Frequency and device state"
				palette.text: loggingPopup.textColor
			indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logDeviceStateCheckBox.leftPadding; y: (logDeviceStateCheckBox.height-height)/2; radius: 3; color: logDeviceStateCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logDeviceStateCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logDeviceStateCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logDeviceStateCheckBox.text; color: logDeviceStateCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logDeviceStateCheckBox.indicator.width + logDeviceStateCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.deviceState
				onToggled: controller.setLoggingOption("deviceState", checked)
			}
			CheckBox {
				id: logControllerStatesCheckBox
				objectName: "logControllerStatesCheckBox"
				text: "GFM/GFL controller states"
				palette.text: loggingPopup.textColor
				indicator: Rectangle { implicitWidth: 16; implicitHeight: 16; x: logControllerStatesCheckBox.leftPadding; y: (logControllerStatesCheckBox.height-height)/2; radius: 3; color: logControllerStatesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.panelColor; border.color: logControllerStatesCheckBox.checked ? loggingPopup.accentColor : loggingPopup.mutedColor; Text { anchors.centerIn: parent; text: "✓"; color: "#101820"; visible: logControllerStatesCheckBox.checked; font.pixelSize: 12; font.bold: true } }
				contentItem: Text { text: logControllerStatesCheckBox.text; color: logControllerStatesCheckBox.enabled ? loggingPopup.textColor : loggingPopup.mutedColor; verticalAlignment: Text.AlignVCenter; leftPadding: logControllerStatesCheckBox.indicator.width + logControllerStatesCheckBox.spacing; wrapMode: Text.WordWrap }
				checked: controller.loggingOptions.controllerStates
				onToggled: controller.setLoggingOption("controllerStates", checked)
			}
		}
		}
	}
