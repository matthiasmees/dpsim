import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

	Popup {
		property var applicationWindow
		property var controller
		property var eventsState
		property color panelColor
		property color lineColor
		property color raisedColor
		property color textColor
		property color mutedColor
		property color warningColor
		signal eventsVisibilityChanged(bool visible)
		id: eventsPopup
		objectName: "eventsPopup"
		parent: applicationWindow.contentItem
		x: Math.max(12, applicationWindow.width - width - 16)
		y: 68
		width: Math.min(900, applicationWindow.width - 24)
		height: Math.min(520, applicationWindow.height - 100)
		padding: 14
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: eventsPopup.panelColor; border.color: eventsPopup.lineColor; radius: 8 }
		onOpened: eventsVisibilityChanged(true)
		onClosed: eventsVisibilityChanged(false)
		ColumnLayout {
			anchors.fill: parent
			spacing: 10
			RowLayout {
				Label { text: "Scheduled events"; color: eventsPopup.textColor; font.pixelSize: 18; font.weight: Font.DemiBold }
				Item { Layout.fillWidth: true }
				Button { text: "Close"; onClicked: eventsPopup.close() }
			}
			Label { Layout.fillWidth: true; text: "Add and edit timed actions while keeping the network canvas in view. Power values are the final values after the event time, not the amount of the change."; color: eventsPopup.mutedColor; wrapMode: Text.WordWrap }
			RowLayout {
				ComboBox { id: newEventType; Layout.preferredWidth: 190; model: ["load-step", "setpoint", "switch"]; currentIndex: 0 }
				Button { text: "+ Add event"; enabled: eventsPopup.eventsState.eventSupportAvailable(); onClicked: eventsPopup.controller.addCanvasEvent(newEventType.currentText) }
				Label { visible: !eventsPopup.eventsState.eventSupportAvailable(); text: "Load steps and switch actions are supported on editable networks. EMT supports P/Q setpoint steps on VSI average dq inverters and mechanical-power steps on dynamic synchronous generators in canvas cases. Standalone C++ examples keep their authored setup."; color: eventsPopup.warningColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
				Label { visible: eventsPopup.eventsState.eventSupportAvailable() && eventsPopup.controller.mode === "PF"; text: "Scheduled events run in DP or EMT mode."; color: eventsPopup.warningColor }
			}
			Label { visible: eventsPopup.eventsState.eventSupportAvailable() && (eventsPopup.eventsState.networkConfiguration.events || []).length === 0; text: "No events yet. Choose an event type and add one."; color: eventsPopup.mutedColor }
			ListView {
				visible: eventsPopup.eventsState.eventSupportAvailable()
				Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
				model: eventsPopup.eventsState.networkConfiguration.events || []
				ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
				delegate: Rectangle {
					width: ListView.view.width; height: 64; radius: 7; color: eventsPopup.raisedColor; border.color: eventsPopup.lineColor
					property string eventType: modelData.type
					property int eventIndex: index
					property var eventModel: modelData
					property var eventState: eventsPopup.eventsState
					property var eventController: guiController
					property var eventValueView: eventsPopup.eventsState.eventValueDisplay(eventType, modelData.target,
						modelData.parameter, Number(modelData.value), modelData.displayUnit || "")
					RowLayout {
						anchors.fill: parent; anchors.margins: 8; spacing: 6
						property int eventIndex: parent.eventIndex
						property string eventType: parent.eventType
						property var eventModel: parent.eventModel
						property var eventState: parent.eventState
						property var eventController: parent.eventController
						property var eventValueView: parent.eventValueView
						Label { text: eventType === "switch" ? "Switch" : (eventType === "setpoint" ? "Setpoint" : "Load step"); color: eventsPopup.textColor; Layout.preferredWidth: 66 }
						TextField { objectName: "canvasEventTime_" + index; Layout.preferredWidth: 100; text: String(modelData.timeSeconds); placeholderText: "Time · s"; validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onEditingFinished: {
								parent.eventState.applyEventValue(parent.eventIndex, "timeSeconds", Number(text))
								var currentTime = parent.eventState.eventValue(parent.eventIndex, "timeSeconds")
								if (currentTime !== undefined) text = String(currentTime)
							}
							onAccepted: focus = false }
						ComboBox {
							objectName: "canvasEventTarget_" + index
							Layout.preferredWidth: 145
							model: eventsPopup.eventsState.eventTargets(eventType)
							textRole: "name"
							currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].id === modelData.target) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventController.updateCanvasEvent(parent.eventIndex, "target", model[currentIndex].id)
								parent.eventController.updateCanvasEvent(parent.eventIndex, "parameter", model[currentIndex].parameter)
							}
						}
						ComboBox { objectName: "canvasEventParameter_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 205; model: modelData.parameter === "voltageV" ? [{key:"voltageV",label:"Final voltage setpoint after event"}] : eventsPopup.eventsState.eventParameters(eventType, modelData.target); textRole: "label"; currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].key === modelData.parameter) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventController.updateCanvasEvent(parent.eventIndex, "parameter", model[currentIndex].key)
								var unit = parent.eventState.eventDisplayUnit(model[currentIndex].key, Number(parent.eventModel.value), "")
								parent.eventController.updateCanvasEvent(parent.eventIndex, "displayUnit", unit)
							}
						}
						ComboBox { objectName: "canvasEventUnit_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 68; model: eventsPopup.eventsState.eventUnits(modelData.parameter); textRole: "label"; currentIndex: { var a = model; var unit = eventValueView ? eventValueView.unit : ""; for (var i = 0; i < a.length; i++) if (a[i].key === unit) return i; return 0 }
							onActivated: function(activatedIndex) { parent.eventController.updateCanvasEvent(parent.eventIndex, "displayUnit", model[currentIndex].key) } }
						TextField { objectName: "canvasEventValue_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 105; text: eventValueView ? eventValueView.value : String(modelData.value); placeholderText: eventValueView ? eventValueView.label : "Final value"; validator: DoubleValidator { bottom: modelData.parameter === "reactivePowerVar" ? -1e12 : 0; top: 1e12; decimals: 6 }
							onEditingFinished: {
								var requested = Number(text) * (parent.eventValueView ? parent.eventValueView.factor : 1)
								parent.eventState.applyEventValue(parent.eventIndex, "value", requested)
								var currentValue = parent.eventState.eventValue(parent.eventIndex, "value")
								if (currentValue !== undefined) {
									var currentEvent = parent.eventModel
									var currentView = parent.eventState.eventValueDisplay(parent.eventType, currentEvent.target, currentEvent.parameter, Number(currentValue), currentEvent.displayUnit || "")
									text = String(currentView.value)
								}
							}
							onAccepted: focus = false }
						CheckBox { objectName: "canvasEventSwitch_" + index; visible: eventType === "switch"; text: "Closed"; checked: modelData.value; onToggled: parent.eventController.updateCanvasEvent(parent.eventIndex, "value", checked) }
						Item { Layout.fillWidth: true }
						Button { text: "Remove"; onClicked: controller.removeCanvasEvent(index) }
					}
				}
			}
		}
	}
