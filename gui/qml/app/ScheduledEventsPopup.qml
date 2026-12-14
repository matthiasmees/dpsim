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
	closePolicy: Popup.CloseOnPressOutside
	background: Rectangle { color: eventsPopup.panelColor; border.color: eventsPopup.lineColor; radius: 8 }
	onOpened: eventsVisibilityChanged(true)
	onClosed: {
		eventsState.flushPendingEventTimes()
		controller.flushCanvasEventEdits()
		eventsVisibilityChanged(false)
	}

	ColumnLayout {
		anchors.fill: parent
		spacing: 10
		RowLayout {
			Label { text: "Scheduled events"; color: eventsPopup.textColor; font.pixelSize: 18; font.weight: Font.DemiBold }
			Item { Layout.fillWidth: true }
			Button { text: "Close"; onClicked: eventsPopup.close() }
		}
		Label {
			Layout.fillWidth: true
			text: "Set the operating point before the event and the target setpoint after it."
			color: eventsPopup.mutedColor
			wrapMode: Text.WordWrap
		}
		RowLayout {
			ComboBox { id: newEventType; Layout.preferredWidth: 190; model: ["load-step", "setpoint", "switch"]; currentIndex: 0 }
			Button { text: "+ Add event"; enabled: eventsPopup.eventsState.eventSupportAvailable(); onClicked: eventsPopup.eventsState.addEvent(newEventType.currentText) }
			Label {
				visible: !eventsPopup.eventsState.eventSupportAvailable()
				text: "Scheduled events are not available for this network."
				color: eventsPopup.warningColor; wrapMode: Text.WordWrap; Layout.fillWidth: true
			}
			Label {
				visible: eventsPopup.eventsState.eventSupportAvailable() && (eventsPopup.controller.mode === "PF" || eventsPopup.controller.mode === "SP")
				text: eventsPopup.controller.mode === "PF" ? "PF calculates the pre-event operating point; timed actions are ignored." : "Scheduled events run in DP or EMT mode."
				color: eventsPopup.warningColor; wrapMode: Text.WordWrap; Layout.fillWidth: true
			}
		}
		Label { visible: eventsPopup.eventsState.eventSupportAvailable() && (eventsPopup.eventsState.networkConfiguration.events || []).length === 0; text: "No events yet. Choose an event type and add one."; color: eventsPopup.mutedColor }
		ListView {
			visible: eventsPopup.eventsState.eventSupportAvailable()
			Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
			model: eventsPopup.eventsState.networkConfiguration.events || []
			ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
			delegate: Rectangle {
				width: ListView.view.width
				height: timeErrorVisible ? 124 : 102
				radius: 7; color: eventsPopup.raisedColor; border.color: eventsPopup.lineColor
				property string eventType: modelData.type
				property int eventIndex: index
				property var eventModel: modelData
				property var eventState: eventsPopup.eventsState
				property string timeEditError: ""
				property real runDuration: Number(eventsPopup.eventsState.networkConfiguration.simulationTimeSeconds || 0)
				property bool eventTimeOutOfRange: Number(modelData.timeSeconds) <= 0 || runDuration <= 0 || Number(modelData.timeSeconds) >= runDuration
				property bool timeErrorVisible: timeEditError.length > 0 || eventTimeOutOfRange
				property var preEventValueView: eventsPopup.eventsState.eventPreValueDisplay(eventIndex)
				property var eventValueView: eventsPopup.eventsState.eventValueDisplay(eventType, modelData.target,
					modelData.parameter, Number(modelData.value), modelData.displayUnit || "")
				ColumnLayout {
					anchors.fill: parent; anchors.margins: 8; spacing: 4
					RowLayout {
						Layout.fillWidth: true; Layout.preferredHeight: 34; spacing: 6
						property int eventIndex: parent.eventIndex
						property string eventType: parent.eventType
						property var eventState: parent.eventState
						Label { text: eventType === "switch" ? "Switch" : (eventType === "setpoint" ? "Setpoint" : "Load step"); color: eventsPopup.textColor; Layout.preferredWidth: 66 }
						TextField {
							id: eventTimeField
							objectName: "canvasEventTime_" + index
							property int eventIndex: index
							property var eventState: eventsPopup.eventsState
							Layout.preferredWidth: 95
							placeholderText: "Time · s"
							property string committedTime: String(modelData.timeSeconds)
							property string draftTime: committedTime
							property bool cancelTimeEdit: false
							text: draftTime
							onActiveFocusChanged: if (activeFocus) cancelTimeEdit = false
							onTextChanged: {
								if (text === committedTime) {
									eventState.clearPendingEventTime(eventIndex)
									draftTime = committedTime
								}
							}
							onTextEdited: {
								draftTime = text
								eventState.setPendingEventTime(eventIndex, text)
							}
							function commitEventTime() {
								var eventRow = parent.parent.parent
								var requestedTime = eventState.parseNumericInput(draftTime)
								var duration = Number(eventRow.runDuration)
								if (!isFinite(requestedTime) || requestedTime <= 0 || duration <= 0 || requestedTime >= duration) {
									eventRow.timeEditError = "Event time must be greater than zero and earlier than the simulation end (" + duration + " s)."
									eventState.clearPendingEventTime(eventIndex)
									draftTime = committedTime
									return
								}
								if (requestedTime === Number(committedTime)) {
									eventState.clearPendingEventTime(eventIndex)
									eventRow.timeEditError = ""
									return
								}
								var previousTime = committedTime
								committedTime = String(requestedTime)
								draftTime = committedTime
								eventRow.timeEditError = ""
								var timeApplied = eventState.applyEventValue(eventIndex, "timeSeconds", requestedTime)
								if (!timeApplied) {
									eventState.clearPendingEventTime(eventIndex)
									committedTime = previousTime
									draftTime = committedTime
									eventRow.timeEditError = "Event time must align to a timestep and remain earlier than the simulation end (" + duration + " s)."
								}
							}
							Keys.priority: Keys.BeforeItem
							Keys.onPressed: function(event) {
								if (event.key !== Qt.Key_Escape) return
								event.accepted = true
								cancelTimeEdit = true
								eventState.clearPendingEventTime(eventIndex)
								draftTime = committedTime
								focus = false
							}
							onEditingFinished: if (!cancelTimeEdit) commitEventTime()
							onAccepted: {
								commitEventTime()
								focus = false
							}
						}
						ComboBox {
							objectName: "canvasEventTarget_" + index
							Layout.fillWidth: true
							model: eventsPopup.eventsState.eventTargets(eventType)
							textRole: "name"
							currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].id === modelData.target) return i; return 0 }
							onActivated: function(activatedIndex) {
								var target = model[activatedIndex]
								parent.eventState.applyEventValue(parent.eventIndex, "target", target.id)
								parent.eventState.applyEventValue(parent.eventIndex, "parameter", target.parameter)
							}
						}
						Item { Layout.fillWidth: true }
						Button { text: "Remove"; onClicked: eventState.removeEvent(index) }
					}
					RowLayout {
						Layout.fillWidth: true; Layout.preferredHeight: 42; spacing: 6
						property int eventIndex: parent.eventIndex
						property string eventType: parent.eventType
						property var eventModel: parent.eventModel
						property var eventState: parent.eventState
						property var preEventValueView: parent.preEventValueView
						property var eventValueView: parent.eventValueView
						ComboBox {
							objectName: "canvasEventParameter_" + index
							visible: eventType !== "switch"
							Layout.preferredWidth: 190
							model: eventModel.parameter === "voltageV" ? [{key:"voltageV",label:"Voltage setpoint"}] : eventsPopup.eventsState.eventParameters(eventType, eventModel.target)
							textRole: "label"
							currentIndex: { var a = model; for (var i = 0; i < a.length; i++) if (a[i].key === eventModel.parameter) return i; return 0 }
							onActivated: function(activatedIndex) {
								var parameter = model[activatedIndex].key
								eventState.applyEventValue(eventIndex, "parameter", parameter)
								var initial = eventState.eventPreValue(eventIndex)
								var unit = eventState.eventDisplayUnit(parameter, initial, "")
								eventState.applyEventValue(eventIndex, "displayUnit", unit)
							}
						}
						Label {
							visible: eventType !== "switch"
							Layout.preferredWidth: 120
							text: "Before " + (preEventValueView ? preEventValueView.value + " " + preEventValueView.unit : "")
							color: eventsPopup.mutedColor; font.pixelSize: 11; elide: Text.ElideRight
							ToolTip.visible: hovered
							ToolTip.text: "Initial active power from the network configuration"
							ToolTip.delay: 500
						}
						ComboBox {
							objectName: "canvasEventUnit_" + index
							visible: eventType !== "switch"; Layout.preferredWidth: 68
							model: eventsPopup.eventsState.eventUnits(modelData.parameter); textRole: "label"
							currentIndex: { var a = model; var unit = eventValueView ? eventValueView.unit : ""; for (var i = 0; i < a.length; i++) if (a[i].key === unit) return i; return 0 }
							onActivated: function(activatedIndex) { eventState.applyEventValue(eventIndex, "displayUnit", model[activatedIndex].key) }
						}
						Label { visible: eventType !== "switch"; text: "After"; color: eventsPopup.mutedColor }
						TextField {
							objectName: "canvasEventValue_" + index
							property int eventIndex: index
							property var eventState: eventsPopup.eventsState
							visible: eventType !== "switch"; Layout.fillWidth: true; Layout.minimumWidth: 90
							text: eventValueView ? eventValueView.value : String(modelData.value)
							placeholderText: "Post-event setpoint"
							onTextEdited: eventState.commitPendingEventTime(eventIndex)
							onEditingFinished: {
								var parsed = eventState.parseNumericInput(text)
								if (isFinite(parsed)) {
									var requested = parsed * (eventValueView ? eventValueView.factor : 1)
									eventState.applyEventValue(eventIndex, "value", requested)
								}
								var current = eventState.eventValue(eventIndex, "value")
								if (current !== undefined) {
									var view = eventState.eventValueDisplay(eventType, eventModel.target, eventModel.parameter, Number(current), eventModel.displayUnit || "")
									text = String(view.value)
								}
							}
							onAccepted: focus = false
						}
						CheckBox { objectName: "canvasEventSwitch_" + index; visible: eventType === "switch"; text: "Closed"; checked: modelData.value; onToggled: eventState.applyEventValue(eventIndex, "value", checked) }
					}
					Label {
						Layout.fillWidth: true
						visible: parent.timeErrorVisible
						text: parent.timeEditError.length > 0 ? parent.timeEditError : "Event time must be earlier than the simulation end (" + parent.runDuration + " s)."
						color: eventsPopup.warningColor; font.pixelSize: 10
					}
				}
			}
		}
	}
}
