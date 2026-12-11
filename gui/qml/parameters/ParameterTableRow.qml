import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui
import "DecimalInput.js" as DecimalInput

Rectangle {
	id: parameterRowDelegate
	required property var modelData
	required property int index
	required property var parameterState
	required property var controller
	property var rowModel: modelData
	required property bool genericCxxExample
	required property color panelColor
	required property color raisedColor
	required property color lineColor
	required property color textColor
	required property color mutedColor
	required property color canvasColor
	required property color accentColor
	property int rowIndex: index
	property real rowWidth: 0
	objectName: "parameterTableRow_" + rowModel.id
	width: rowWidth
	height: 48
	color: rowIndex % 2 ? raisedColor : panelColor
	RowLayout {
		anchors.fill: parent
		spacing: 0
		CheckBox {
			Layout.preferredWidth: 32
			enabled: !parameterRowDelegate.genericCxxExample
			checked: !!parameterRowDelegate.parameterState.selection[rowModel.id]
			onToggled: parameterRowDelegate.parameterState.toggleParameterTableSelection(rowModel.id, checked)
		}
		Item {
		Layout.preferredWidth: parameterRowDelegate.parameterState.parameterTableMetadataWidth("name")
			Layout.fillHeight: true
			TextField {
				objectName: "parameterTableName_" + rowModel.id
				anchors.fill: parent
				anchors.margins: 3
				font.pixelSize: 11
				readOnly: parameterRowDelegate.genericCxxExample
				text: rowModel.name
				property string editStartText: ""
				property string fullNameTooltipText: rowModel.name
				onActiveFocusChanged: if (activeFocus)
					editStartText = text
				Keys.onEscapePressed: function (event) {
					event.accepted = true;
					text = Qt.binding(function () {
						return parameterRowDelegate.rowModel.name;
					});
					focus = false;
				}
				ToolTip.text: fullNameTooltipText
				ToolTip.visible: hovered
				onEditingFinished: controller.setComponentName(rowModel.id, text)
			}
		}
		Rectangle {
			Layout.preferredWidth: 1
			Layout.fillHeight: true
			color: parameterRowDelegate.lineColor
		}
		Label {
			text: rowModel.id
		Layout.preferredWidth: parameterRowDelegate.parameterState.parameterTableMetadataWidth("id")
			Layout.fillHeight: true
			verticalAlignment: Text.AlignVCenter
			leftPadding: 5
		color: parameterRowDelegate.mutedColor
			font.pixelSize: 9
			elide: Text.ElideRight
			ToolTip.text: rowModel.id
			ToolTip.visible: stableIdHover.hovered
			HoverHandler {
				id: stableIdHover
			}
		}
		Rectangle {
			Layout.preferredWidth: 1
			Layout.fillHeight: true
			color: parameterRowDelegate.lineColor
		}
		Label {
		text: rowModel.modelLabel || parameterRowDelegate.parameterState.parameterModelLabel(rowModel.kind)
		Layout.preferredWidth: parameterRowDelegate.parameterState.parameterTableMetadataWidth("kind")
			Layout.fillHeight: true
			verticalAlignment: Text.AlignVCenter
			leftPadding: 5
		color: parameterRowDelegate.textColor
			font.pixelSize: 9
			elide: Text.ElideRight
			ToolTip.text: rowModel.modelLabel || rowModel.kind
			ToolTip.visible: modelKindHover.hovered
			HoverHandler {
				id: modelKindHover
			}
		}
		Rectangle {
			Layout.preferredWidth: 1
			Layout.fillHeight: true
			color: parameterRowDelegate.lineColor
		}
		Label {
			text: rowModel.connected || "—"
		Layout.preferredWidth: parameterRowDelegate.parameterState.parameterTableMetadataWidth("connected")
			Layout.fillHeight: true
			verticalAlignment: Text.AlignVCenter
			leftPadding: 5
		color: parameterRowDelegate.mutedColor
			font.pixelSize: 9
			elide: Text.ElideRight
			ToolTip.text: rowModel.connected || "—"
			ToolTip.visible: connectedBusesHover.hovered
			HoverHandler {
				id: connectedBusesHover
			}
		}
		Rectangle {
			Layout.preferredWidth: 1
			Layout.fillHeight: true
			color: parameterRowDelegate.lineColor
		}
		Repeater {
			model: parameterRowDelegate.parameterState.parameterTableColumns()
			delegate: Item {
				id: parameterCell
				objectName: "parameterTableCell_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
				property var parameterValue: parameterRowDelegate.parameterState.parameterTableColumnValue(parameterRowDelegate.rowModel, modelData.key)
				property bool editing: false
				Layout.preferredWidth: parameterRowDelegate.parameterState.parameterTableNumericColumnWidth()
				Layout.fillHeight: true
				Label {
					objectName: "parameterTableDisplay_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
					anchors.fill: parent
					anchors.margins: 3
					visible: parameterCell.parameterValue !== null && !parameterCell.editing
					text: {
						if (!parameterCell.parameterValue)
							return "";
						var raw = parameterCell.parameterValue.value;
						return typeof raw === "number" ? parameterRowDelegate.parameterState.parameterTableDisplayValue(raw * Number(modelData.factor)) : String(raw);
					}
					color: parameterRowDelegate.textColor
					font.pixelSize: 11
					font.family: "monospace"
					fontSizeMode: Text.HorizontalFit
					minimumPixelSize: 10
					padding: 4
					horizontalAlignment: Text.AlignRight
					verticalAlignment: Text.AlignVCenter
					ToolTip.text: parameterCell.parameterValue ? modelData.label + ": " + text + " [exact: " + String(parameterCell.parameterValue.value) + "]" : ""
					ToolTip.visible: displayHover.hovered
					HoverHandler {
						id: displayHover
					}
					MouseArea {
						anchors.fill: parent
						enabled: !!parameterCell.parameterValue && parameterCell.parameterValue.editable !== false
						acceptedButtons: Qt.LeftButton
						cursorShape: enabled ? Qt.IBeamCursor : Qt.ArrowCursor
						onDoubleClicked: {
							if (!parameterCell.parameterValue || parameterCell.parameterValue.editable === false)
								return;
							parameterCell.editing = true;
							valueEditor.forceActiveFocus();
							valueEditor.selectAll();
						}
					}
				}
				TextField {
					id: valueEditor
					objectName: "parameterTableValue_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
					anchors.fill: parent
					anchors.margins: 5
					visible: parameterCell.parameterValue !== null && parameterCell.parameterValue.editable !== false && parameterCell.editing
					font.pixelSize: 13
					font.family: "monospace"
					horizontalAlignment: TextInput.AlignRight
					selectByMouse: true
					text: parameterCell.parameterValue ? Number((Number(parameterCell.parameterValue.value) * Number(modelData.factor)).toPrecision(5)).toString() : ""
					property string editStartText: ""
					property var parameterStateOwner: parameterRowDelegate.parameterState
					property string fullValueTooltipText: parameterCell.parameterValue ? modelData.label + ": " + text + " [exact: " + String(parameterCell.parameterValue.value) + "]" : ""
					onActiveFocusChanged: if (activeFocus)
						editStartText = text
					validator: DecimalDoubleValidator {
					bottom: parameterRowDelegate.parameterState.componentParameterAllowsNegative(modelData.key) ? -1e12 : 0
						top: 1e12
						decimals: 9
					}
					ToolTip.text: fullValueTooltipText
					ToolTip.visible: hovered
					background: Rectangle {
						color: parameterRowDelegate.canvasColor
						border.color: parameterRowDelegate.accentColor
						radius: 3
					}
					onEditingFinished: {
						var row = parameterRowDelegate.rowModel;
						if (!row || !row.id) {
							parameterCell.editing = false;
							return;
						}
						var componentId = row.id;
						var componentKind = row.kind;
						var parameterKey = modelData.key;
						var displayFactor = Number(modelData.factor || 1);
						if (parameterCell.parameterValue && text !== editStartText)
							controller.setComponentValue(componentKind, componentId, parameterKey, DecimalInput.parse(text) / displayFactor);
						var storedValue = parameterStateOwner.parameterTableValueForComponent(componentId, parameterKey);
						if (storedValue !== undefined)
							text = Number((Number(storedValue) * displayFactor).toPrecision(5)).toString();
						parameterCell.editing = false;
					}
					Keys.onEscapePressed: function (event) {
						event.accepted = true;
						text = Number((Number(parameterCell.parameterValue.value) * Number(modelData.factor || 1)).toPrecision(5)).toString();
						parameterCell.editing = false;
						focus = false;
					}
				}
				Label {
					anchors.fill: parent
					anchors.margins: 8
					visible: parameterCell.parameterValue === null
					text: "—"
					color: parameterRowDelegate.mutedColor
					font.pixelSize: 12
					horizontalAlignment: Text.AlignHCenter
					verticalAlignment: Text.AlignVCenter
				}
				Rectangle {
					anchors.right: parent.right
					width: 2
					height: parent.height
				color: parameterRowDelegate.lineColor
				}
			}
		}
	}
}
