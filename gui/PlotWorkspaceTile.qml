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
			ComboBox {
				id: workspaceSignalPicker
				objectName: "workspaceSignalPicker_" + tileIndex
				Layout.fillWidth: true
				model: plotState.workspaceSignalPickerModel(workspaceTile.tileConfig.run)
				textRole: "label"
				currentIndex: plotState.signalPickerIndex(model, workspaceTile.tileConfig.signal)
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
					var signalIndex = plotState.pickerSignalIndex(model, selected);
					if (signalIndex < 0)
						return;
					plotState.setTileConfiguration(tileIndex, "signal", signalIndex);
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
			ComboBox {
				id: overlaySignalPicker
				Layout.fillWidth: true
				objectName: "workspaceOverlaySignalPicker_" + tileIndex
				model: plotState.workspaceOverlayPickerModel(tileIndex)
				textRole: "label"
				currentIndex: plotState.firstSignalPickerIndex(model)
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
					var signalIndex = plotState.pickerSignalIndex(overlaySignalPicker.model, overlaySignalPicker.currentIndex);
					if (signalIndex >= 0)
						plotState.addTileOverlay(tileIndex, signalIndex);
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
						currentIndex: Math.max(0, model.indexOf(workspaceTile.tileConfig.overlayColors ? workspaceTile.tileConfig.overlayColors[String(parent.signalIndex)] : "Orange"))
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
					plotState.clearTileTimeRange(tileIndex, workspaceChart);
					workspaceTile.timeRangeError = "";
				}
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
			unit: workspaceTile.tileSignal.unit || ""
			values: workspaceTile.tileSignal.values || []
			times: workspaceTile.tileSignal.times || []
			labels: workspaceTile.tileSignal.labels || []
			barProfile: !!workspaceTile.tileSignal.barProfile
			busProfile: !!workspaceTile.tileSignal.busProfile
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
