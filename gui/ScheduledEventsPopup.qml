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
				Button { text: "+ Add event"; enabled: eventsPopup.eventsState.eventSupportAvailable(); onClicked: eventsPopup.eventsState.addEvent(newEventType.currentText) }
				Label { visible: !eventsPopup.eventsState.eventSupportAvailable(); text: "Load steps and switch actions are supported on editable networks. EMT supports P/Q setpoint steps on VSI average dq inverters and mechanical-power steps on dynamic synchronous generators in canvas cases. Standalone C++ examples keep their authored setup."; color: eventsPopup.warningColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
				Label { visible: eventsPopup.eventsState.eventSupportAvailable() && (eventsPopup.controller.mode === "PF" || eventsPopup.controller.mode === "SP"); text: eventsPopup.controller.mode === "PF" ? "PF calculates the pre-event operating point; timed actions are ignored." : "Scheduled events run in DP or EMT mode."; color: eventsPopup.warningColor }
			}
			Label { visible: eventsPopup.eventsState.eventSupportAvailable() && (eventsPopup.eventsState.networkConfiguration.events || []).length === 0; text: "No events yet. Choose an event type and add one."; color: eventsPopup.mutedColor }
			ListView {
				visible: eventsPopup.eventsState.eventSupportAvailable()
				Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
				model: eventsPopup.eventsState.networkConfiguration.events || []
				ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
				delegate: Rectangle {
					width: ListView.view.width; height: timeErrorVisible ? 80 : 64; radius: 7; color: eventsPopup.raisedColor; border.color: eventsPopup.lineColor
					property string eventType: modelData.type
					property int eventIndex: index
					property var eventModel: modelData
					property var eventState: eventsPopup.eventsState
					property string timeEditError: ""
					property real runDuration: Number(eventsPopup.eventsState.networkConfiguration.simulationTimeSeconds || 0)
					property bool eventTimeOutOfRange: Number(modelData.timeSeconds) <= 0 || runDuration <= 0 || Number(modelData.timeSeconds) >= runDuration
					property bool timeErrorVisible: timeEditError.length > 0 || eventTimeOutOfRange
					property var eventValueView: eventsPopup.eventsState.eventValueDisplay(eventType, modelData.target,
						modelData.parameter, Number(modelData.value), modelData.displayUnit || "")
					RowLayout {
						anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
						anchors.margins: 8; height: 48; spacing: 6
						property int eventIndex: parent.eventIndex
						property string eventType: parent.eventType
						property var eventModel: parent.eventModel
						property var eventState: parent.eventState
						property var eventValueView: parent.eventValueView
						Label { text: eventType === "switch" ? "Switch" : (eventType === "setpoint" ? "Setpoint" : "Load step"); color: eventsPopup.textColor; Layout.preferredWidth: 66 }
						TextField {
							id: eventTimeField
							objectName: "canvasEventTime_" + index
							Layout.preferredWidth: 100
							placeholderText: "Time · s"
							property string committedTime: String(modelData.timeSeconds)
							property string draftTime: committedTime
							property bool committingTime: false
							text: draftTime
							onTextEdited: draftTime = text
							function commitEventTime() {
								if (committingTime) return
								committingTime = true
								var requestedTime = Number(draftTime)
								var applied = parent.eventState.applyEventValue(parent.eventIndex, "timeSeconds", requestedTime)
								parent.parent.timeEditError = applied ? "" : "Event time must be greater than zero and earlier than the simulation end (" + parent.parent.runDuration + " s)."
								committedTime = applied ? String(requestedTime) : committedTime
								draftTime = committedTime
								Qt.callLater(function() { committingTime = false })
							}
							Keys.priority: Keys.BeforeItem
							Keys.onEscapePressed: function(event) {
								event.accepted = true
								draftTime = committedTime
								focus = false
							}
							onEditingFinished: commitEventTime()
							onAccepted: { commitEventTime(); focus = false }
						}
						ComboBox {
							objectName: "canvasEventTarget_" + index
							Layout.preferredWidth: 145
							model: eventsPopup.eventsState.eventTargets(eventType)
							textRole: "name"
							currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].id === modelData.target) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventState.applyEventValue(parent.eventIndex, "target", model[currentIndex].id)
								parent.eventState.applyEventValue(parent.eventIndex, "parameter", model[currentIndex].parameter)
							}
						}
						ComboBox { objectName: "canvasEventParameter_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 205; model: modelData.parameter === "voltageV" ? [{key:"voltageV",label:"Final voltage setpoint after event"}] : eventsPopup.eventsState.eventParameters(eventType, modelData.target); textRole: "label"; currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].key === modelData.parameter) return i; return 0 }
							onActivated: function(activatedIndex) {
								parent.eventState.applyEventValue(parent.eventIndex, "parameter", model[currentIndex].key)
								var unit = parent.eventState.eventDisplayUnit(model[currentIndex].key, Number(parent.eventModel.value), "")
								parent.eventState.applyEventValue(parent.eventIndex, "displayUnit", unit)
							}
						}
						ComboBox { objectName: "canvasEventUnit_" + index; visible: eventType !== "switch"; Layout.preferredWidth: 68; model: eventsPopup.eventsState.eventUnits(modelData.parameter); textRole: "label"; currentIndex: { var a = model; var unit = eventValueView ? eventValueView.unit : ""; for (var i = 0; i < a.length; i++) if (a[i].key === unit) return i; return 0 }
							onActivated: function(activatedIndex) { parent.eventState.applyEventValue(parent.eventIndex, "displayUnit", model[currentIndex].key) } }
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
						CheckBox { objectName: "canvasEventSwitch_" + index; visible: eventType === "switch"; text: "Closed"; checked: modelData.value; onToggled: parent.eventState.applyEventValue(parent.eventIndex, "value", checked) }
						Item { Layout.fillWidth: true }
						Button { text: "Remove"; onClicked: eventState.removeEvent(index) }
					}
					Label {
						anchors.left: parent.left; anchors.leftMargin: 14
						anchors.bottom: parent.bottom; anchors.bottomMargin: 3
						visible: parent.timeErrorVisible
						text: parent.timeEditError.length > 0 ? parent.timeEditError : "Event time must be earlier than the simulation end (" + parent.runDuration + " s)."
						color: eventsPopup.warningColor; font.pixelSize: 10
					}
				}
			}
		}
	}
