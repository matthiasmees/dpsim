import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

Rectangle {
	id: propertiesEditorRoot
	property var workspaceState
	property var selectionState
	property var editorState
	property var parameterTableState
	property var controller
	property var networkConfiguration: ({})
	property var currentTemplate: null
	property bool compact: false
	property bool genericCxxExample: false
	property color panelColor
	property color raisedColor
	property color textColor
	property color mutedColor
	property color accentColor
	property color accentSoftColor
	property string genericCxxReadOnlyExplanation: ""

	visible: workspaceState.rightPanelExpanded && controller.templateId !== "cpp-readonly"
	SplitView.preferredWidth: compact ? 200 : 246
	SplitView.minimumWidth: compact ? 180 : 190
	SplitView.maximumWidth: 360
	color: panelColor
	ScrollView {
		id: propertiesScrollView
		anchors.fill: parent
		clip: true
		contentWidth: availableWidth
		ScrollBar.vertical: ScrollBar {
			policy: ScrollBar.AsNeeded
		}
		ColumnLayout {
			width: propertiesScrollView.availableWidth
			spacing: 12
			RowLayout {
				Layout.fillWidth: true
				Label {
					text: "PROPERTIES"
					color: mutedColor
					font.pixelSize: 10
					font.weight: Font.Bold
					font.letterSpacing: 1
					Layout.fillWidth: true
				}
				ToolButton {
					text: "›"
					font.pixelSize: 20
					padding: 2
					Accessible.name: "Hide properties panel"
					ToolTip.text: "Hide properties panel"
					ToolTip.visible: hovered
					onClicked: workspaceState.rightPanelExpanded = false
				}
			}
			Rectangle {
				Layout.fillWidth: true
				implicitHeight: 58
				radius: 8
				color: raisedColor
				RowLayout {
					anchors.fill: parent
					anchors.margins: 10
					Rectangle {
						width: 32
						height: 32
						radius: 7
						color: accentSoftColor
						Label {
							anchors.centerIn: parent
							text: "C++"
							color: accentColor
							font.pixelSize: 9
							font.weight: Font.Bold
						}
					}
					ColumnLayout {
						spacing: 2
						Label {
							text: currentTemplate ? currentTemplate.name : "DPsim case"
							color: textColor
							font.pixelSize: 11
							font.weight: Font.DemiBold
						}
						Label {
							text: genericCxxExample ? "Runs as authored" : controller.mode + " simulation template"
							color: mutedColor
							font.pixelSize: 9
						}
					}
				}
			}
			Label {
				visible: !genericCxxExample
				text: selectionState.selectedComponentId ? "Selected component" : "Selected bus: "
														   + selectionState.selectedName
				color: mutedColor
				font.pixelSize: 10
			}
			Label {
				visible: selectionState.selectedComponentId !== "" && (genericCxxExample || ["ieee9-pf",
															 "ieee39", "ieee118", "cim-import", "hvdc-transmission"].includes(controller.templateId))
				text: genericCxxExample ? "Parameters from C++ model" : "Component parameters and setpoints"
				color: textColor
				font.pixelSize: 11
				font.weight: Font.DemiBold
				topPadding: 3
			}
			Repeater {
				model: selectionState.selectedComponentId !== "" && (genericCxxExample || ["ieee9-pf", "ieee39",
															   "ieee118", "cim-import", "hvdc-transmission"].includes(controller.templateId))
					   ? editorState.selectedParameterRows() : []
				delegate: ColumnLayout {
					Layout.fillWidth: true
					spacing: 3
					Label {
						Layout.fillWidth: true
						text: modelData.label
						color: mutedColor
						font.pixelSize: 10
						wrapMode: Text.WrapAnywhere
					}
					CheckBox {
						visible: modelData.booleanValue === true
						text: modelData.value === "true" ? "Closed" : "Open"
						checked: modelData.value === "true"
						onToggled: controller.setComponentValue(selectionState.selectedComponentKind,
																selectionState.selectedComponentId, modelData.key, checked ? 1 : 0)
					}
					TextField {
						visible: modelData.editable && !modelData.booleanValue
						Layout.fillWidth: true
						implicitHeight: 32
						text: modelData.displayValue
						validator: DecimalDoubleValidator {
							bottom: parameterTableState.componentParameterAllowsNegative(modelData.key) ? -1e12 : 0
							top: 1e12
							decimals: 8
						}
						onEditingFinished: controller.setComponentValue(selectionState.selectedComponentKind,
																		selectionState.selectedComponentId, modelData.key, DecimalInput.parse(text)
																		/ modelData.displayFactor)
						onAccepted: focus = false
					}
					Label {
						visible: !modelData.editable && !modelData.booleanValue
						Layout.fillWidth: true
						text: modelData.displayValue
						color: textColor
						font.pixelSize: 10
						wrapMode: Text.WrapAnywhere
					}
				}
			}
			Label {
				visible: genericCxxExample
				text: selectionState.selectedComponentId ? "Selected native block" : "C++ source example"
				color: textColor
				font.pixelSize: 12
				font.weight: Font.DemiBold
			}
			Label {
				visible: genericCxxExample
				text: currentTemplate ? currentTemplate.source : ""
				color: mutedColor
				font.pixelSize: 10
				wrapMode: Text.WrapAnywhere
				Layout.fillWidth: true
			}
			Label {
				objectName: "cxxParameterReadOnlyNotice"
				visible: genericCxxExample
				text: genericCxxReadOnlyExplanation
				color: mutedColor
				font.pixelSize: 10
				wrapMode: Text.WordWrap
				Layout.fillWidth: true
			}
			Label {
				visible: controller.templateId === "emt3-canvas"
				text: "Blank 3-phase EMT case"
				color: textColor
				font.pixelSize: 11
				font.weight: Font.DemiBold
			}
			Label {
				visible: controller.templateId === "emt3-canvas" && controller.mode !== "EMT-DC" && controller.mode !== "DP-DC"
				text: "Frequency · Hz"
				color: mutedColor
				font.pixelSize: 10
			}
			TextField {
				objectName: "canvasFrequencyInput"
				visible: controller.templateId === "emt3-canvas" && controller.mode !== "EMT-DC" && controller.mode !== "DP-DC"
				Layout.fillWidth: true
				implicitHeight: 32
				text: String(networkConfiguration.frequencyHz || 50)
				validator: DecimalDoubleValidator {
					bottom: 0.000001
					top: 100000
					decimals: 6
				}
				onEditingFinished: controller.setConfigurationValue("frequencyHz", DecimalInput.parse(text))
				onAccepted: focus = false
			}
			Label {
				visible: controller.templateId === "emt3-canvas"
				text: "Nominal bus voltage · V"
				color: mutedColor
				font.pixelSize: 10
			}
			TextField {
				visible: controller.templateId === "emt3-canvas"
				Layout.fillWidth: true
				implicitHeight: 32
				text: String(networkConfiguration.nominalVoltageV || 400)
				validator: DecimalDoubleValidator {
					bottom: 0.000001
					top: 1000000
					decimals: 6
				}
				onEditingFinished: controller.setConfigurationValue("nominalVoltageV", DecimalInput.parse(text))
				onAccepted: focus = false
			}
			Label {
				visible: editorState.selectedComponentTitle() !== ""
				text: "Component parameters"
				color: textColor
				font.pixelSize: 11
				font.weight: Font.DemiBold
				topPadding: 4
			}
			Label {
				visible: editorState.selectedComponentTitle() !== ""
				text: "Component name"
				color: mutedColor
				font.pixelSize: 10
			}
			TextField {
				objectName: "componentDisplayNameInput"
				visible: editorState.selectedComponentTitle() !== ""
				Layout.fillWidth: true
				implicitHeight: 32
				text: editorState.selectedComponentTitle()
				placeholderText: "Component name"
				onEditingFinished: controller.setComponentName(selectionState.selectedComponentId, text)
				onAccepted: focus = false
			}
			EmtCanvasProperties {
				controller: propertiesEditorRoot.controller
				selectionState: propertiesEditorRoot.selectionState
				propertiesState: propertiesEditorRoot.editorState
				networkConfiguration: propertiesEditorRoot.networkConfiguration
				mutedColor: propertiesEditorRoot.mutedColor
				Layout.fillWidth: true
			}
			Label {
				visible: selectionState.selectedComponentId !== ""
				text: selectionState.selectedName
				color: textColor
				font.pixelSize: 12
				font.weight: Font.DemiBold
			}
			EditableComponentProperties {
				selectionState: propertiesEditorRoot.selectionState
				editorState: propertiesEditorRoot.editorState
				controller: propertiesEditorRoot.controller
				networkConfiguration: propertiesEditorRoot.networkConfiguration
				mutedColor: propertiesEditorRoot.mutedColor
				Layout.fillWidth: true
			}
			EditableCaseProperties {
				selectionState: propertiesEditorRoot.selectionState
				controller: propertiesEditorRoot.controller
				networkConfiguration: propertiesEditorRoot.networkConfiguration
				textColor: propertiesEditorRoot.textColor
				mutedColor: propertiesEditorRoot.mutedColor
				Layout.fillWidth: true
			}
			Item {
				Layout.preferredHeight: 12
			}
		}
	}
}
