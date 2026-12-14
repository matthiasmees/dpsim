import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui

Rectangle {
	id: workspaceTile
	required property int index
	required property var plotState
	required property color canvasColor
	required property color lineColor
	required property color textColor
	required property color mutedColor
	required property color warningColor
	required property color panelColor
	property int tileIndex: index
	objectName: "plotWorkspaceTile_" + tileIndex
	Layout.row: Math.floor(tileIndex / plotState.columns)
	Layout.column: tileIndex % plotState.columns
	Layout.fillWidth: true
	Layout.fillHeight: true
	Layout.minimumWidth: 300
	Layout.minimumHeight: 220
	visible: plotState.maximizedTile < 0 || plotState.maximizedTile === tileIndex
	radius: 7
	color: canvasColor
	border.color: lineColor
	property string timeRangeError: ""
	property var tileConfig: plotState.tileConfiguration(tileIndex)
	property var tileSignal: plotState.tileSignal(tileIndex)
	property var tileSignals: plotState.workspaceSignals(tileConfig.run)
	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 8
		spacing: 6
		RowLayout {
			Layout.fillWidth: true
			Label {
				text: "Run"
				color: workspaceTile.mutedColor
				font.pixelSize: 10
			}
			ComboBox {
				Layout.preferredWidth: 120
				model: plotState.workspaceRunLabels()
				currentIndex: Math.max(0, Math.min(workspaceTile.tileConfig.run, model.length - 1))
				enabled: model.length > 0
				onActivated: function (selected) {
					plotState.setTileConfiguration(tileIndex, "run", selected);
					plotState.setTileConfiguration(tileIndex, "signal", 0);
					plotState.setTileConfiguration(tileIndex, "overlay", -1);
					plotState.setTileConfiguration(tileIndex, "overlaySignals", []);
					plotState.setTileConfiguration(tileIndex, "overlayColors", ({}));
					overlaySignalPicker.retainedSignalIndex = -1;
					plotState.setTileConfiguration(tileIndex, "timeRangeStart", null);
					plotState.setTileConfiguration(tileIndex, "timeRangeEnd", null);
					workspaceTile.timeRangeError = "";
					workspaceChart.resetView();
				}
			}
			Label {
				text: "Signal"
				color: workspaceTile.mutedColor
				font.pixelSize: 10
			}
			PlotSignalPicker {
				id: workspaceSignalPicker
				objectName: "workspaceSignalPicker_" + tileIndex
				Layout.fillWidth: true
				plotState: workspaceTile.plotState
				pickerScope: "tile-" + tileIndex + "-primary"
				pickerModel: plotState.workspaceSignalPickerModel(workspaceTile.tileConfig.run, pickerScope)
				signalIndex: plotState.tileSignalIndex(tileIndex)
				selectedSignalText: workspaceTile.tileSignal.name + (workspaceTile.tileSignal.unit ? " (" + workspaceTile.tileSignal.unit + ")" : "")
				enabled: workspaceTile.tileSignals.length > 0
				onSignalChosen: function (selectedSignal) {
					plotState.setTileConfiguration(tileIndex, "signal", selectedSignal);
					plotState.clearTileTimeRange(tileIndex, workspaceChart);
					workspaceTile.timeRangeError = "";
				}
			}
			ToolButton {
				text: plotState.maximizedTile === tileIndex ? "⤢" : "⛶"
				Accessible.name: plotState.maximizedTile === tileIndex ? "Restore subplot grid" : "Maximize subplot"
				ToolTip.text: Accessible.name
				ToolTip.visible: hovered
				onClicked: plotState.maximizedTile = plotState.maximizedTile === tileIndex ? -1 : tileIndex
			}
		}
		RowLayout {
			Layout.fillWidth: true
			Label {
				text: "Add signal"
				color: workspaceTile.mutedColor
				font.pixelSize: 10
			}
			PlotSignalPicker {
				id: overlaySignalPicker
				Layout.fillWidth: true
				objectName: "workspaceOverlaySignalPicker_" + tileIndex
				plotState: workspaceTile.plotState
				pickerScope: "tile-" + tileIndex + "-overlay"
				pickerModel: plotState.workspaceOverlayPickerModel(tileIndex)
				retainSelectionInternally: true
				placeholderText: "Select signal…"
				selectedSignalText: ""
				Accessible.name: "Choose another signal to overlay"
			}
			Button {
				text: "Add"
				enabled: overlaySignalPicker.enabled && overlaySignalPicker.selectedSignalIndex >= 0
				onClicked: {
					if (overlaySignalPicker.selectedSignalIndex >= 0)
						plotState.addTileOverlay(tileIndex, overlaySignalPicker.selectedSignalIndex);
					overlaySignalPicker.retainedSignalIndex = -1;
				}
			}
			Label {
				text: "Compare"
				color: workspaceTile.mutedColor
				font.pixelSize: 10
			}
			ComboBox {
				Layout.preferredWidth: 135
				model: ["None"].concat(plotState.workspaceRunLabels())
				currentIndex: workspaceTile.tileConfig.compareRun < 0 ? 0 : Math.min(workspaceTile.tileConfig.compareRun + 1, model.length - 1)
				enabled: !workspaceTile.tileSignal.barProfile && plotState.workspaceRunAssets().length > 1
				onActivated: function (selected) {
					plotState.setTileConfiguration(tileIndex, "compareRun", selected - 1);
				}
			}
			TextField {
				Layout.preferredWidth: 145
				placeholderText: "Plot title"
				text: workspaceTile.tileConfig.title || ""
				onEditingFinished: plotState.setTileConfiguration(tileIndex, "title", text.trim())
			}
		}
		Flow {
			Layout.fillWidth: true
			spacing: 4
			Repeater {
				model: plotState.tileOverlaySignalIndices(tileIndex)
				delegate: RowLayout {
					property int signalIndex: Number(modelData)
					property var signalData: signalIndex >= 0 && signalIndex < workspaceTile.tileSignals.length ? workspaceTile.tileSignals[signalIndex] : ({
							name: "Unavailable signal",
							unit: ""
						})
					spacing: 2
					Label {
						text: parent.signalData.name
						color: workspaceTile.textColor
						font.pixelSize: 9
					}
					ComboBox {
						objectName: "workspaceOverlayColor_" + tileIndex + "_" + index
						Layout.preferredWidth: 82
						model: ["Orange", "Purple", "Blue", "Green", "Accent"]
						currentIndex: Math.max(0, model.indexOf(plotState.tileOverlayColorName(tileIndex, parent.signalIndex)))
						onActivated: plotState.setTileOverlayColor(tileIndex, parent.signalIndex, currentText)
					}
					ToolButton {
						objectName: "workspaceRemoveOverlay_" + tileIndex + "_" + index
						text: "×"
						Accessible.name: "Remove " + parent.signalData.name + " overlay"
						ToolTip.text: Accessible.name
						ToolTip.visible: hovered
						onClicked: plotState.removeTileOverlay(tileIndex, parent.signalIndex)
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
						plotState.resetTileZoom(tileIndex, workspaceChart);
					workspaceTile.timeRangeError = "";
				}
			}
			CheckBox {
				id: plotXGridCheckBox
				objectName: "plotWorkspaceXGrid_" + tileIndex
				text: "X-axis grid"
				font.pixelSize: 10
				palette.text: workspaceTile.textColor
				Accessible.name: "Show numeric x-axis ticks and vertical grid lines"
				ToolTip.text: "Show numeric x-axis ticks and vertical grid lines"
				ToolTip.visible: hovered
				checked: workspaceTile.tileConfig.xGrid === true
				enabled: !workspaceTile.tileSignal.barProfile && !workspaceTile.tileSignal.busProfile
				indicator: Rectangle {
					implicitWidth: 16
					implicitHeight: 16
					x: plotXGridCheckBox.leftPadding
					y: (plotXGridCheckBox.height - height) / 2
					radius: 3
					color: plotXGridCheckBox.checked ? workspaceTile.textColor : workspaceTile.panelColor
					border.color: plotXGridCheckBox.checked ? workspaceTile.textColor : workspaceTile.mutedColor
					Text {
						anchors.centerIn: parent
						text: "✓"
						color: workspaceTile.canvasColor
						visible: plotXGridCheckBox.checked
						font.pixelSize: 12
						font.bold: true
					}
				}
				onToggled: plotState.setTileConfiguration(tileIndex, "xGrid", checked)
			}
			Label {
				text: "Line"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
			}
			ComboBox {
				Layout.preferredWidth: 88
				model: ["Accent", "Blue", "Orange", "Purple", "Green"]
				currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.plotColor || "Accent"))
				onActivated: plotState.setTileConfiguration(tileIndex, "plotColor", currentText)
			}
			Label {
				text: "Overlay"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
			}
			ComboBox {
				Layout.preferredWidth: 88
				model: ["Orange", "Purple", "Blue", "Green", "Accent"]
				currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColor || "Orange"))
				onActivated: plotState.setTileConfiguration(tileIndex, "overlayColor", currentText)
			}
			Label {
				Layout.fillWidth: true
				text: "Drag to zoom · middle drag to pan"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
				horizontalAlignment: Text.AlignRight
			}
		}
		RowLayout {
			Layout.fillWidth: true
			visible: plotState.signalTimeBounds(workspaceTile.tileSignal).valid && !workspaceTile.tileSignal.barProfile
			Label {
				text: "Time range (s)"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
			}
			TextField {
				id: plotTimeStartField
				objectName: "plotWorkspaceTimeStart_" + tileIndex
				Layout.preferredWidth: 96
				text: plotState.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, false)
				validator: DoubleValidator {
					notation: DoubleValidator.ScientificNotation
					decimals: 12
				}
				Accessible.name: "Plot start time in seconds"
			}
			Label {
				text: "to"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
			}
			TextField {
				id: plotTimeEndField
				objectName: "plotWorkspaceTimeEnd_" + tileIndex
				Layout.preferredWidth: 96
				text: plotState.plotTimeAtView(workspaceChart, workspaceTile.tileSignal, true)
				validator: DoubleValidator {
					notation: DoubleValidator.ScientificNotation
					decimals: 12
				}
				Accessible.name: "Plot end time in seconds"
			}
			Button {
				objectName: "plotWorkspaceApplyTimeRange_" + tileIndex
				text: "Apply"
				ToolTip.text: "Show only this transient time range"
				ToolTip.visible: hovered
				onClicked: {
					if (plotState.applyTileTimeRange(tileIndex, workspaceChart, plotTimeStartField.text, plotTimeEndField.text))
						workspaceTile.timeRangeError = "";
					else
						workspaceTile.timeRangeError = "Choose an increasing range within the run duration.";
				}
			}
			Label {
				Layout.fillWidth: true
				text: "Set both endpoints within the run duration"
				color: workspaceTile.mutedColor
				font.pixelSize: 9
				horizontalAlignment: Text.AlignRight
			}
		}
		Label {
			Layout.fillWidth: true
			visible: workspaceTile.timeRangeError.length > 0
			text: workspaceTile.timeRangeError
			color: workspaceTile.warningColor
			font.pixelSize: 9
		}
		ResultPlot {
			id: workspaceChart
			objectName: "plotWorkspaceResult_" + tileIndex
			Layout.fillWidth: true
			Layout.fillHeight: true
			title: workspaceTile.tileConfig.title || workspaceTile.tileSignal.name
			primaryLegendName: workspaceTile.tileSignal.name || ""
			unit: workspaceTile.tileSignal.unit || ""
			values: workspaceTile.tileSignal.values || []
			times: workspaceTile.tileSignal.times || []
			timeDomainStart: Number(workspaceTile.tileSignal.timeStart)
			timeDomainEnd: Number(workspaceTile.tileSignal.timeEnd)
			labels: workspaceTile.tileSignal.labels || []
			barProfile: !!workspaceTile.tileSignal.barProfile
			busProfile: !!workspaceTile.tileSignal.busProfile
			xGridEnabled: workspaceTile.tileConfig.xGrid === true
			mode: plotState.workspaceRunMode(workspaceTile.tileConfig.run)
			emptyMessage: plotState.tileEmptyMessage(tileIndex)
			overlays: plotState.tileOverlays(tileIndex)
			plotColor: plotState.plotColorValue(workspaceTile.tileConfig.plotColor || "Accent")
			textColor: workspaceTile.mutedColor
			gridColor: workspaceTile.lineColor
			backgroundColor: workspaceTile.canvasColor
			tooltipBackgroundColor: workspaceTile.panelColor
			Component.onCompleted: plotState.restoreTileTimeRange(tileIndex, workspaceChart)
		}
		Connections {
			target: workspaceChart
			function onXViewStartChanged() {
				plotState.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd);
			}
			function onXViewEndChanged() {
				plotState.syncWorkspaceXRange(workspaceChart, workspaceChart.xViewStart, workspaceChart.xViewEnd);
			}
		}
		Component.onCompleted: plotState.registerWorkspaceChart(tileIndex, workspaceChart)
		Component.onDestruction: plotState.registerWorkspaceChart(tileIndex, null)
	}
}
