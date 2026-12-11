import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Window {
	id: parameterTableWindow
	required property var applicationWindow
	required property var controller
	required property var parameterState
	required property string genericCxxReadOnlyExplanation
	required property color panelColor
	required property color raisedColor
	required property color lineColor
	required property color textColor
	required property color mutedColor
	required property color canvasColor
	required property color accentColor
	signal bulkEditRequested
	objectName: "parameterTableDock"
	title: "DPsim · Parameter Overview"
	visibility: Window.Maximized
	width: Math.min(1600, Screen.width)
	height: Math.min(850, Screen.height)
	minimumWidth: Math.min(900, Screen.width)
	minimumHeight: Math.min(560, Screen.height)
	transientParent: applicationWindow
	modality: Qt.NonModal
	onClosing: parameterState.windowVisible = false
	color: panelColor
	Component.onCompleted: parameterState.scrollView = parameterTableScrollView
	Component.onDestruction: {
		if (parameterState.scrollView === parameterTableScrollView)
			parameterState.scrollView = null;
	}
	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 10
		spacing: 6
		RowLayout {
			Label {
				text: "COMPONENT PARAMETERS"
				color: parameterTableWindow.mutedColor
				font.pixelSize: 10
				font.weight: Font.Bold
				font.letterSpacing: 1
			}
			TextField {
				objectName: "parameterTableSearch"
				Layout.preferredWidth: 190
				implicitHeight: 30
				placeholderText: "Search components"
				text: parameterState.search
				onTextEdited: parameterState.search = text
			}
			Item {
				Layout.fillWidth: true
			}
			Label {
				text: parameterState.selectedParameterTableRows().length + " selected"
				color: parameterTableWindow.mutedColor
				font.pixelSize: 10
			}
			Button {
				objectName: "bulkParameterEditButton"
				text: "Bulk edit…"
				enabled: parameterState.selectedParameterTableRows().length > 0 && !parameterState.genericCxxExample
				onClicked: {
					parameterState.bulkError = "";
					bulkEditRequested();
				}
			}
			ToolButton {
				text: "×"
				Accessible.name: "Close parameter overview"
				onClicked: parameterState.windowVisible = false
			}
		}
		TabBar {
			id: parameterTableTabs
			Layout.fillWidth: true
			currentIndex: parameterState.tabIndex
			onCurrentIndexChanged: if (parameterState.tabIndex !== currentIndex) {
				parameterState.tabIndex = currentIndex;
				parameterState.selection = ({});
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
			color: parameterTableWindow.mutedColor
			font.pixelSize: 11
		}
		Label {
			objectName: "parameterTableCxxReadOnlyNotice"
			visible: parameterState.genericCxxExample
			text: parameterTableWindow.genericCxxReadOnlyExplanation
			color: parameterTableWindow.mutedColor
			font.pixelSize: 11
			wrapMode: Text.WordWrap
			Layout.fillWidth: true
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
					color: parameterTableWindow.raisedColor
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
								Layout.preferredWidth: parameterState.parameterTableMetadataWidth(modelData.key)
								spacing: 0
								Button {
									Layout.fillWidth: true
									implicitHeight: 36
									flat: true
									font.pixelSize: 10
									text: modelData.label + (parameterState.sortKey === modelData.key ? (parameterState.sortAscending ? " ↑" : " ↓") : "")
									onClicked: {
										if (parameterState.sortKey === modelData.key)
											parameterState.sortAscending = !parameterState.sortAscending;
										else {
											parameterState.sortKey = modelData.key;
											parameterState.sortAscending = true;
										}
									}
								}
								Rectangle {
									Layout.preferredWidth: 1
									Layout.fillHeight: true
									color: parameterTableWindow.lineColor
								}
							}
						}
						Repeater {
							model: parameterState.parameterTableColumns()
							delegate: RowLayout {
								Layout.preferredWidth: parameterState.parameterTableNumericColumnWidth()
								spacing: 0
								Label {
									objectName: "parameterTableColumnLabel_" + modelData.key
									Layout.fillWidth: true
									Layout.fillHeight: true
									horizontalAlignment: Text.AlignHCenter
									verticalAlignment: Text.AlignVCenter
									wrapMode: Text.WordWrap
									text: modelData.label
									color: parameterTableWindow.textColor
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
									color: parameterTableWindow.lineColor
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
					model: parameterState.parameterTableRows()
					delegate: ParameterTableRow {
						controller: parameterTableWindow.controller
						parameterState: parameterTableWindow.parameterState
						genericCxxExample: parameterTableWindow.parameterState.genericCxxExample
						panelColor: parameterTableWindow.panelColor
						raisedColor: parameterTableWindow.raisedColor
						lineColor: parameterTableWindow.lineColor
						textColor: parameterTableWindow.textColor
						mutedColor: parameterTableWindow.mutedColor
						canvasColor: parameterTableWindow.canvasColor
						accentColor: parameterTableWindow.accentColor
						rowWidth: ListView.view.width
					}
				}
			}
		}
	}
}
