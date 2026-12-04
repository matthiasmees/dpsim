import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import QtQuick.Dialogs
import DPsim.Gui

Window {
	id: plotWorkspaceWindow
	property var hostWindow
	property var controller
	function grabWorkspaceImage(callback) {
		return plotWorkspaceContent.grabToImage(callback)
	}
	objectName: "plotWorkspaceWindow"
	title: "DPsim · Plot Workspace"
	visible: false
	width: Math.min(1280, Screen.width)
	height: Math.min(820, Screen.height)
	minimumWidth: 760
	minimumHeight: 520
	color: hostWindow.colorWindow
	onClosing: function(close) {
		if (controller.plotWorkspaceCsvExporting ||
			controller.plotWorkspaceImageExporting)
			close.accepted = false
		else
			hostWindow.plotWorkspaceVisible = false
	}
	modality: Qt.NonModal
	property url exportUrl
	ColumnLayout {
		id: plotWorkspaceContent
		anchors.fill: parent
		anchors.margins: 14
		spacing: 10
		RowLayout {
			Layout.fillWidth: true
			Label {
				text: "Plot Workspace"
				color: hostWindow.colorText
				font.pixelSize: 18
				font.weight: Font.DemiBold
			}
			Item {
				Layout.fillWidth: true
			}
			Label {
				text: "Rows"
				color: hostWindow.colorMuted
			}
			SpinBox {
				from: 1
				to: 6
				value: hostWindow.plotWorkspaceRows
				onValueModified: hostWindow.plotWorkspaceRows = value
			}
			Label {
				text: "Columns"
				color: hostWindow.colorMuted
			}
			SpinBox {
				from: 1
				to: 6
				value: hostWindow.plotWorkspaceColumns
				onValueModified: hostWindow.plotWorkspaceColumns = value
			}
			TextField {
				Layout.preferredWidth: 130
				placeholderText: "Layout name"
				text: hostWindow.plotWorkspaceLayoutName
				onTextEdited: hostWindow.plotWorkspaceLayoutName = text
			}
			Button {
				text: "Save layout"
				enabled: hostWindow.plotWorkspaceLayoutName.trim().length > 0
				onClicked: hostWindow.saveCurrentPlotWorkspaceLayout()
			}
			ComboBox {
				Layout.preferredWidth: 145
				model: hostWindow.plotWorkspaceSavedLayouts
				currentIndex: hostWindow.plotWorkspaceSavedLayouts.indexOf(hostWindow.selectedPlotWorkspaceLayout)
				onActivated: hostWindow.selectedPlotWorkspaceLayout = currentText
			}
			Button {
				text: "Load"
				enabled: hostWindow.selectedPlotWorkspaceLayout.length > 0
				onClicked: hostWindow.loadSelectedPlotWorkspaceLayout()
			}
			Button {
				text: "Delete"
				enabled: hostWindow.selectedPlotWorkspaceLayout.length > 0
				onClicked: hostWindow.removeSelectedPlotWorkspaceLayout()
			}
			Button {
				text: "Export…"
				enabled: hostWindow.workspaceRunAssets().length > 0 || hostWindow.genericSeriesList().length > 0
				ToolTip.text: "PNG, PDF and SVG snapshots; CSV exports selected plot data. PDF/SVG are raster snapshots."
				ToolTip.visible: hovered
				onClicked: plotWorkspaceExportDialog.open()
			}
			Button {
				text: "Close"
				onClicked: plotWorkspaceWindow.hide()
			}
		}
		Label {
			Layout.fillWidth: true
			text: hostWindow.workspaceRunAssets().length > 1 ? "Choose a signal for each subplot; select another run to compare it as an overlay. The newest 10 runs are retained." : "Choose a signal for each subplot. Run another case to add run comparisons; the newest 10 runs are retained."
			color: hostWindow.colorMuted
			wrapMode: Text.WordWrap
		}
		CheckBox {
			text: "Synchronize X axes"
			checked: hostWindow.plotWorkspaceSyncX
			onToggled: hostWindow.plotWorkspaceSyncX = checked
		}
		GridLayout {
			id: plotWorkspaceGrid
			Layout.fillWidth: true
			Layout.fillHeight: true
			columns: hostWindow.plotWorkspaceColumns
			rowSpacing: 10
			columnSpacing: 10
			Repeater {
				model: hostWindow.plotWorkspaceRows * hostWindow.plotWorkspaceColumns
				delegate: Rectangle {
					id: workspaceTile
					objectName: "plotWorkspaceTile_" + index
					Layout.row: Math.floor(index / hostWindow.plotWorkspaceColumns)
					Layout.column: index % hostWindow.plotWorkspaceColumns
					Layout.fillWidth: true
					Layout.fillHeight: true
					Layout.minimumWidth: 300
					Layout.minimumHeight: 220
					visible: hostWindow.plotWorkspaceMaximizedTile < 0 || hostWindow.plotWorkspaceMaximizedTile === index
					radius: 7
					color: hostWindow.colorCanvas
					border.color: hostWindow.colorLine
					property string timeRangeError: ""
					property var tileConfig: hostWindow.tileConfiguration(index)
					property var tileSignal: hostWindow.tileSignal(index)
					property var tileSignals: hostWindow.workspaceSignals(tileConfig.run)
					ColumnLayout {
						anchors.fill: parent
						anchors.margins: 8
						spacing: 6
						RowLayout {
							Layout.fillWidth: true
							Label {
								text: "Run"
								color: hostWindow.colorMuted
								font.pixelSize: 10
							}
							ComboBox {
								Layout.preferredWidth: 120
								model: hostWindow.workspaceRunLabels()
								currentIndex: Math.max(0, Math.min(workspaceTile.tileConfig.run, model.length - 1))
								enabled: model.length > 0
								onActivated: function (selected) {
									hostWindow.setTileConfiguration(index, "run", selected);
									hostWindow.setTileConfiguration(index, "signal", 0);
									hostWindow.setTileConfiguration(index, "overlay", -1);
									hostWindow.setTileConfiguration(index, "overlaySignals", []);
									hostWindow.setTileConfiguration(index, "overlayColors", ({}));
									hostWindow.setTileConfiguration(index, "timeRangeStart", null);
									hostWindow.setTileConfiguration(index, "timeRangeEnd", null);
									workspaceTile.timeRangeError = "";
									workspaceChart.resetView();
								}
							}
							Label {
								text: "Signal"
								color: hostWindow.colorMuted
								font.pixelSize: 10
							}
							ComboBox {
								id: workspaceSignalPicker
								objectName: "workspaceSignalPicker_" + index
								Layout.fillWidth: true
								model: hostWindow.workspaceSignalPickerModel(workspaceTile.tileConfig.run)
								textRole: "label"
								currentIndex: hostWindow.signalPickerIndex(model, workspaceTile.tileConfig.signal)
								displayText: workspaceTile.tileSignal.name + (workspaceTile.tileSignal.unit ? " (" + workspaceTile.tileSignal.unit + ")" : "")
								enabled: workspaceTile.tileSignals.length > 0
								delegate: ItemDelegate {
									required property var modelData
									width: workspaceSignalPicker.width
									enabled: modelData.kind === "signal"
									text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
									font.pixelSize: modelData.kind === "category" ? 11 : 10
									font.bold: modelData.kind !== "signal"
								}
								onActivated: function (selected) {
									var signalIndex = hostWindow.pickerSignalIndex(model, selected);
									if (signalIndex < 0)
										return;
									hostWindow.setTileConfiguration(index, "signal", signalIndex);
									hostWindow.clearTileTimeRange(index, workspaceChart);
									workspaceTile.timeRangeError = "";
								}
							}
							ToolButton {
								text: hostWindow.plotWorkspaceMaximizedTile === index ? "⤢" : "⛶"
								Accessible.name: hostWindow.plotWorkspaceMaximizedTile === index ? "Restore subplot grid" : "Maximize subplot"
								ToolTip.text: Accessible.name
								ToolTip.visible: hovered
								onClicked: hostWindow.plotWorkspaceMaximizedTile = hostWindow.plotWorkspaceMaximizedTile === index ? -1 : index
							}
						}
						RowLayout {
							Layout.fillWidth: true
							Label {
								text: "Add signal"
								color: hostWindow.colorMuted
								font.pixelSize: 10
							}
							ComboBox {
								id: overlaySignalPicker
								Layout.fillWidth: true
								objectName: "workspaceOverlaySignalPicker_" + index
								model: hostWindow.workspaceOverlayPickerModel(index)
								textRole: "label"
								currentIndex: hostWindow.firstSignalPickerIndex(model)
								displayText: "Select signal…"
								enabled: model.length > 0
								delegate: ItemDelegate {
									required property var modelData
									width: overlaySignalPicker.width
									enabled: modelData.kind === "signal"
									text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
									font.pixelSize: modelData.kind === "category" ? 11 : 10
									font.bold: modelData.kind !== "signal"
								}
								Accessible.name: "Choose another signal to overlay"
							}
							Button {
								text: "Add"
								enabled: overlaySignalPicker.enabled && overlaySignalPicker.currentIndex >= 0
								onClicked: {
									var signalIndex = hostWindow.pickerSignalIndex(overlaySignalPicker.model, overlaySignalPicker.currentIndex);
									if (signalIndex >= 0)
										hostWindow.addTileOverlay(index, signalIndex);
								}
							}
							Label {
								text: "Compare"
								color: hostWindow.colorMuted
								font.pixelSize: 10
							}
							ComboBox {
								Layout.preferredWidth: 135
								model: ["None"].concat(hostWindow.workspaceRunLabels())
								currentIndex: workspaceTile.tileConfig.compareRun < 0 ? 0 : Math.min(workspaceTile.tileConfig.compareRun + 1, model.length - 1)
								enabled: !workspaceTile.tileSignal.barProfile && hostWindow.workspaceRunAssets().length > 1
								onActivated: function (selected) {
									hostWindow.setTileConfiguration(index, "compareRun", selected - 1);
								}
							}
							TextField {
								Layout.preferredWidth: 145
								placeholderText: "Plot title"
								text: workspaceTile.tileConfig.title || ""
								onEditingFinished: hostWindow.setTileConfiguration(index, "title", text.trim())
							}
						}
						Flow {
							Layout.fillWidth: true
							spacing: 4
							Repeater {
								model: hostWindow.tileOverlaySignalIndices(index)
								delegate: RowLayout {
									property int signalIndex: Number(modelData)
									property var signalData: signalIndex >= 0 && signalIndex < workspaceTile.tileSignals.length ? workspaceTile.tileSignals[signalIndex] : ({
											name: "Unavailable signal",
											unit: ""
										})
									spacing: 2
									Label {
										text: parent.signalData.name
										color: hostWindow.colorText
										font.pixelSize: 9
									}
									ComboBox {
										Layout.preferredWidth: 82
										model: ["Orange", "Purple", "Blue", "Green", "Accent"]
										currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColors ? workspaceTile.tileConfig.overlayColors[String(parent.signalIndex)] : "Orange"))
										onActivated: hostWindow.setTileOverlayColor(index, parent.signalIndex, currentText)
									}
									ToolButton {
										text: "×"
										Accessible.name: "Remove " + parent.signalData.name + " overlay"
										ToolTip.text: Accessible.name
										ToolTip.visible: hovered
										onClicked: hostWindow.removeTileOverlay(index, parent.signalIndex)
									}
								}
							}
						}
						RowLayout {
							Layout.fillWidth: true
							spacing: 4
							ToolButton {
								text: "X+"
								enabled: !workspaceTile.tileSignal.barProfile
								ToolTip.text: "Zoom X axis"
								ToolTip.visible: hovered
								onClicked: workspaceChart.zoomX(1.5)
							}
							ToolButton {
								text: "X−"
								enabled: !workspaceTile.tileSignal.barProfile
								ToolTip.text: "Zoom out X axis"
								ToolTip.visible: hovered
								onClicked: workspaceChart.zoomX(1 / 1.5)
							}
							ToolButton {
								text: "Y+"
								enabled: !workspaceTile.tileSignal.barProfile
								ToolTip.text: "Zoom Y axis"
								ToolTip.visible: hovered
								onClicked: workspaceChart.zoomY(1.5)
							}
							ToolButton {
								text: "Y−"
								enabled: !workspaceTile.tileSignal.barProfile
								ToolTip.text: "Zoom out Y axis"
								ToolTip.visible: hovered
								onClicked: workspaceChart.zoomY(1 / 1.5)
							}
							ToolButton {
								text: "Reset"
								ToolTip.text: "Reset plot zoom"
								ToolTip.visible: hovered
								onClicked: {
									hostWindow.clearTileTimeRange(index, workspaceChart);
									workspaceTile.timeRangeError = "";
								}
							}
							Label {
								text: "Line"
								color: hostWindow.colorMuted
								font.pixelSize: 9
							}
							ComboBox {
								Layout.preferredWidth: 88
								model: ["Accent", "Blue", "Orange", "Purple", "Green"]
								currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.plotColor || "Accent"))
								onActivated: hostWindow.setTileConfiguration(index, "plotColor", currentText)
							}
							Label {
								text: "Overlay"
								color: hostWindow.colorMuted
								font.pixelSize: 9
							}
							ComboBox {
								Layout.preferredWidth: 88
								model: ["Orange", "Purple", "Blue", "Green", "Accent"]
								currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColor || "Orange"))
								onActivated: hostWindow.setTileConfiguration(index, "overlayColor", currentText)
							}
							Label {
								Layout.fillWidth: true
								text: "Drag to zoom · middle drag to pan"
								color: hostWindow.colorMuted
								font.pixelSize: 9
								horizontalAlignment: Text.AlignRight
							}
						}
						RowLayout {
							Layout.fillWidth: true
							visible: hostWindow.signalTimeBounds(workspaceTile.tileSignal).valid && !workspaceTile.tileSignal.barProfile
							Label {
								text: "Time range (s)"
								color: hostWindow.colorMuted
								font.pixelSize: 9
							}
							TextField {
								id: plotTimeStartField
								objectName: "plotWorkspaceTimeStart_" + index
								Layout.preferredWidth: 96
								text: hostWindow.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, false)
								validator: DoubleValidator {
									notation: DoubleValidator.ScientificNotation
									decimals: 12
								}
								Accessible.name: "Plot start time in seconds"
							}
							Label {
								text: "to"
								color: hostWindow.colorMuted
								font.pixelSize: 9
							}
							TextField {
								id: plotTimeEndField
								objectName: "plotWorkspaceTimeEnd_" + index
								Layout.preferredWidth: 96
								text: hostWindow.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, true)
								validator: DoubleValidator {
									notation: DoubleValidator.ScientificNotation
									decimals: 12
								}
								Accessible.name: "Plot end time in seconds"
							}
							Button {
								objectName: "plotWorkspaceApplyTimeRange_" + index
								text: "Apply"
								ToolTip.text: "Show only this transient time range"
								ToolTip.visible: hovered
								onClicked: {
									if (hostWindow.applyTileTimeRange(index, workspaceChart, plotTimeStartField.text, plotTimeEndField.text))
										workspaceTile.timeRangeError = "";
									else
										workspaceTile.timeRangeError = "Choose an increasing range within the run duration.";
								}
							}
							Label {
								Layout.fillWidth: true
								text: "Set both endpoints within the run duration"
								color: hostWindow.colorMuted
								font.pixelSize: 9
								horizontalAlignment: Text.AlignRight
							}
						}
						Label {
							Layout.fillWidth: true
							visible: workspaceTile.timeRangeError.length > 0
							text: workspaceTile.timeRangeError
							color: hostWindow.colorWarning
							font.pixelSize: 9
						}
						ResultPlot {
							id: workspaceChart
							objectName: "plotWorkspaceResult_" + index
							Layout.fillWidth: true
							Layout.fillHeight: true
							title: workspaceTile.tileConfig.title || workspaceTile.tileSignal.name
							unit: workspaceTile.tileSignal.unit || ""
							values: workspaceTile.tileSignal.values || []
							times: workspaceTile.tileSignal.times || []
							labels: workspaceTile.tileSignal.labels || []
							barProfile: !!workspaceTile.tileSignal.barProfile
							busProfile: !!workspaceTile.tileSignal.busProfile
							mode: hostWindow.workspaceRunMode(workspaceTile.tileConfig.run)
							emptyMessage: hostWindow.tileEmptyMessage(index)
							overlays: hostWindow.tileOverlays(index)
							plotColor: hostWindow.plotColorValue(workspaceTile.tileConfig.plotColor || "Accent")
							textColor: hostWindow.colorMuted
							gridColor: hostWindow.colorLine
							backgroundColor: hostWindow.colorCanvas
							tooltipBackgroundColor: hostWindow.colorPanel
							Component.onCompleted: hostWindow.restoreTileTimeRange(index, workspaceChart)
						}
						Connections {
							target: workspaceChart
							function onXViewStartChanged() {
								hostWindow.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd);
							}
							function onXViewEndChanged() {
								hostWindow.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd);
							}
						}
						Component.onCompleted: hostWindow.registerWorkspaceChart(index, workspaceChart)
						Component.onDestruction: hostWindow.registerWorkspaceChart(index, null)
					}
				}
			}
		}
	}
	Rectangle {
		anchors.fill: parent
		visible: controller.plotWorkspaceCsvExporting ||
			controller.plotWorkspaceImageExporting
		color: "#99000000"
		z: 1000
		MouseArea { anchors.fill: parent }
		Column {
			anchors.centerIn: parent
			spacing: 12
			BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: true }
			Label {
				anchors.horizontalCenter: parent.horizontalCenter
				text: controller.plotWorkspaceCsvExporting
					? "Exporting CSV…" : "Exporting image…"
				color: "white"
			}
		}
	}
	FileDialog {
		id: plotWorkspaceExportDialog
		title: "Export Plot Workspace"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "png"
		nameFilters: ["PNG image (*.png)", "PDF document (*.pdf)", "SVG image (*.svg)", "CSV data (*.csv)"]
		onAccepted: {
			plotWorkspaceWindow.exportUrl = selectedFile;
			var path = plotWorkspaceWindow.exportUrl.toLocalFile();
			if (!/\.[a-z0-9]+$/i.test(path)) {
				var suffix = selectedNameFilter.indexOf("PDF") >= 0 ? "pdf" : (selectedNameFilter.indexOf("SVG") >= 0 ? "svg" : (selectedNameFilter.indexOf("CSV") >= 0 ? "csv" : "png"));
				path += "." + suffix;
			}
			hostWindow.exportPlotWorkspace(path);
		}
	}
}
