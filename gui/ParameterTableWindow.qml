import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Window {
	id: parameterTableWindow
	property var hostWindow
	property var controller
	signal bulkEditRequested
	objectName: "parameterTableDock"
	title: "DPsim · Parameter Overview"
	visibility: Window.Maximized
	width: Math.min(1600, Screen.width)
	height: Math.min(850, Screen.height)
	minimumWidth: Math.min(900, Screen.width)
	minimumHeight: Math.min(560, Screen.height)
	transientParent: hostWindow
	modality: Qt.NonModal
	onClosing: hostWindow.parameterTableExpanded = false
	color: hostWindow.colorPanel
	Component.onCompleted: hostWindow.parameterTableScrollView = parameterTableScrollView
	Component.onDestruction: {
		if (hostWindow.parameterTableScrollView === parameterTableScrollView)
			hostWindow.parameterTableScrollView = null;
	}
	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 10
		spacing: 6
		RowLayout {
			Label {
				text: "COMPONENT PARAMETERS"
				color: hostWindow.colorMuted
				font.pixelSize: 10
				font.weight: Font.Bold
				font.letterSpacing: 1
			}
			TextField {
				objectName: "parameterTableSearch"
				Layout.preferredWidth: 190
				implicitHeight: 30
				placeholderText: "Search components"
				text: hostWindow.parameterTableSearch
				onTextEdited: hostWindow.parameterTableSearch = text
			}
			Item {
				Layout.fillWidth: true
			}
			Label {
				text: hostWindow.selectedParameterTableRows().length + " selected"
				color: hostWindow.colorMuted
				font.pixelSize: 10
			}
			Button {
				objectName: "bulkParameterEditButton"
				text: "Bulk edit…"
				enabled: hostWindow.selectedParameterTableRows().length > 0 && !hostWindow.isGenericCxxExample()
				onClicked: {
					hostWindow.parameterBulkError = "";
					bulkEditRequested();
				}
			}
			ToolButton {
				text: "×"
				Accessible.name: "Close parameter overview"
				onClicked: hostWindow.parameterTableExpanded = false
			}
		}
		TabBar {
			id: parameterTableTabs
			Layout.fillWidth: true
			currentIndex: hostWindow.parameterTableTabIndex
			onCurrentIndexChanged: if (hostWindow.parameterTableTabIndex !== currentIndex) {
				hostWindow.parameterTableTabIndex = currentIndex;
				hostWindow.parameterTableSelection = ({});
			}
			Repeater {
				model: ["Buses", "Transformers", "Lines", "Loads", "Generators", "Converters", "Switches", "Other"]
				TabButton {
					text: modelData
					font.pixelSize: 10
				}
			}
		}
		Label {
			text: "Rounded for display · hover over a value to see its exact stored value"
			color: hostWindow.colorMuted
			font.pixelSize: 11
		}
		ScrollView {
			id: parameterTableScrollView
			objectName: "parameterTableScrollView"
			Layout.fillWidth: true
			Layout.fillHeight: true
			clip: true
			contentWidth: availableWidth
			ScrollBar.vertical: ScrollBar {
				policy: ScrollBar.AlwaysOff
			}
			ScrollBar.horizontal: ScrollBar {
				policy: ScrollBar.AlwaysOff
			}
			ColumnLayout {
				width: parameterTableScrollView.availableWidth
				height: parameterTableScrollView.availableHeight
				spacing: 0
				Rectangle {
					Layout.fillWidth: true
					implicitHeight: 44
					color: hostWindow.colorRaised
					RowLayout {
						anchors.fill: parent
						spacing: 0
						Item {
							Layout.preferredWidth: 32
						}
						Repeater {
							model: [
								{
									key: "name",
									label: "Name"
								},
								{
									key: "id",
									label: "Stable ID"
								},
								{
									key: "kind",
									label: "Model"
								},
								{
									key: "connected",
									label: "Connected to"
								}
							]
							delegate: RowLayout {
								Layout.preferredWidth: hostWindow.parameterTableMetadataWidth(modelData.key)
								spacing: 0
								Button {
									Layout.fillWidth: true
									implicitHeight: 36
									flat: true
									font.pixelSize: 10
									text: modelData.label + (hostWindow.parameterTableSortKey === modelData.key ? (hostWindow.parameterTableSortAscending ? " ↑" : " ↓") : "")
									onClicked: {
										if (hostWindow.parameterTableSortKey === modelData.key)
											hostWindow.parameterTableSortAscending = !hostWindow.parameterTableSortAscending;
										else {
											hostWindow.parameterTableSortKey = modelData.key;
											hostWindow.parameterTableSortAscending = true;
										}
									}
								}
								Rectangle {
									Layout.preferredWidth: 1
									Layout.fillHeight: true
									color: hostWindow.colorLine
								}
							}
						}
						Repeater {
							model: hostWindow.parameterTableColumns()
							delegate: RowLayout {
								Layout.preferredWidth: hostWindow.parameterTableNumericColumnWidth()
								spacing: 0
								Label {
									objectName: "parameterTableColumnLabel_" + modelData.key
									Layout.fillWidth: true
									Layout.fillHeight: true
									horizontalAlignment: Text.AlignHCenter
									verticalAlignment: Text.AlignVCenter
									wrapMode: Text.WordWrap
									text: modelData.label
									color: hostWindow.colorText
									font.pixelSize: 9
									font.weight: Font.DemiBold
									ToolTip.text: modelData.label
									ToolTip.visible: columnHeaderHover.hovered
									HoverHandler {
										id: columnHeaderHover
									}
								}
								Rectangle {
									Layout.preferredWidth: 1
									Layout.fillHeight: true
									color: hostWindow.colorLine
								}
							}
						}
					}
				}
				ListView {
					objectName: "parameterTableRowsRepeater"
					Layout.fillWidth: true
					Layout.fillHeight: true
					clip: true
					reuseItems: true
					ScrollBar.vertical: ScrollBar {
						policy: ScrollBar.AsNeeded
					}
					model: hostWindow.parameterTableRows()
					delegate: Rectangle {
						id: parameterRowDelegate
						property var rowModel: modelData
						objectName: "parameterTableRow_" + modelData.id
						width: ListView.view.width
						height: 48
						color: index % 2 ? hostWindow.colorRaised : hostWindow.colorPanel
						RowLayout {
							anchors.fill: parent
							spacing: 0
							CheckBox {
								Layout.preferredWidth: 32
								enabled: !hostWindow.isGenericCxxExample()
								checked: !!hostWindow.parameterTableSelection[modelData.id]
								onToggled: hostWindow.toggleParameterTableSelection(modelData.id, checked)
							}
							Item {
								Layout.preferredWidth: hostWindow.parameterTableMetadataWidth("name")
								Layout.fillHeight: true
								TextField {
									objectName: "parameterTableName_" + modelData.id
									anchors.fill: parent
									anchors.margins: 3
									font.pixelSize: 11
									readOnly: hostWindow.isGenericCxxExample()
									text: modelData.name
									property string editStartText: ""
									property string fullNameTooltipText: modelData.name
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
									onEditingFinished: controller.setComponentName(modelData.id, text)
								}
							}
							Rectangle {
								Layout.preferredWidth: 1
								Layout.fillHeight: true
								color: hostWindow.colorLine
							}
							Label {
								text: modelData.id
								Layout.preferredWidth: hostWindow.parameterTableMetadataWidth("id")
								Layout.fillHeight: true
								verticalAlignment: Text.AlignVCenter
								leftPadding: 5
								color: hostWindow.colorMuted
								font.pixelSize: 9
								elide: Text.ElideRight
								ToolTip.text: modelData.id
								ToolTip.visible: stableIdHover.hovered
								HoverHandler {
									id: stableIdHover
								}
							}
							Rectangle {
								Layout.preferredWidth: 1
								Layout.fillHeight: true
								color: hostWindow.colorLine
							}
							Label {
								text: modelData.modelLabel || hostWindow.parameterModelLabel(modelData.kind)
								Layout.preferredWidth: hostWindow.parameterTableMetadataWidth("kind")
								Layout.fillHeight: true
								verticalAlignment: Text.AlignVCenter
								leftPadding: 5
								color: hostWindow.colorText
								font.pixelSize: 9
								elide: Text.ElideRight
								ToolTip.text: modelData.modelLabel || modelData.kind
								ToolTip.visible: modelKindHover.hovered
								HoverHandler {
									id: modelKindHover
								}
							}
							Rectangle {
								Layout.preferredWidth: 1
								Layout.fillHeight: true
								color: hostWindow.colorLine
							}
							Label {
								text: modelData.connected || "—"
								Layout.preferredWidth: hostWindow.parameterTableMetadataWidth("connected")
								Layout.fillHeight: true
								verticalAlignment: Text.AlignVCenter
								leftPadding: 5
								color: hostWindow.colorMuted
								font.pixelSize: 9
								elide: Text.ElideRight
								ToolTip.text: modelData.connected || "—"
								ToolTip.visible: connectedBusesHover.hovered
								HoverHandler {
									id: connectedBusesHover
								}
							}
							Rectangle {
								Layout.preferredWidth: 1
								Layout.fillHeight: true
								color: hostWindow.colorLine
							}
							Repeater {
								model: hostWindow.parameterTableColumns()
								delegate: Item {
									id: parameterCell
									objectName: "parameterTableCell_" + parameterRowDelegate.rowModel.id + "_" + modelData.key
									property var parameterValue: hostWindow.parameterTableColumnValue(parameterRowDelegate.rowModel, modelData.key)
									property var appWindow: hostWindow
									property bool editing: false
									Layout.preferredWidth: hostWindow.parameterTableNumericColumnWidth()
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
											return typeof raw === "number" ? hostWindow.parameterTableDisplayValue(raw * Number(modelData.factor)) : String(raw);
										}
										color: hostWindow.colorText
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
										property string fullValueTooltipText: parameterCell.parameterValue ? modelData.label + ": " + text + " [exact: " + String(parameterCell.parameterValue.value) + "]" : ""
										onActiveFocusChanged: if (activeFocus)
											editStartText = text
										validator: DoubleValidator {
											bottom: modelData.key === "susceptanceS" ? -1e12 : 0
											top: 1e12
											decimals: 9
										}
										ToolTip.text: fullValueTooltipText
										ToolTip.visible: hovered
										background: Rectangle {
											color: hostWindow.colorCanvas
											border.color: hostWindow.colorAccent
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
												parent.appWindow.applyComponentValue(componentKind, componentId, parameterKey, Number(text) / displayFactor);
											var storedValue = parent.appWindow.parameterTableValueForComponent(componentId, parameterKey);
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
										color: hostWindow.colorMuted
										font.pixelSize: 12
										horizontalAlignment: Text.AlignHCenter
										verticalAlignment: Text.AlignVCenter
									}
									Rectangle {
										anchors.right: parent.right
										width: 2
										height: parent.height
										color: hostWindow.colorLine
									}
								}
							}
						}
					}
				}
			}
		}
	}
}
