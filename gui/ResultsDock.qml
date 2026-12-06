import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: resultsDock
    property var controller
    property var workspaceState
    property var documentActionState
    property var canvasSelectionState
    property var plotResultState
    property var plotWorkspaceState
    property var networkConfiguration: ({})
    property bool compact: false
    property color panelColor
    property color lineColor
    property color textColor
    property color mutedColor
    property color accentColor
    property color blueColor
    property color canvasColor
    property color errorColor
    property color warningColor
    signal plotWorkspaceRequested()


				objectName: "resultsDock"
				SplitView.preferredHeight: workspaceState.resultsExpanded ? 330 : 34; SplitView.minimumHeight: workspaceState.resultsExpanded ? 230 : 34; SplitView.maximumHeight: 560
				color: panelColor
				ColumnLayout {
						anchors.fill: parent; anchors.margins: workspaceState.resultsExpanded ? (compact ? 7 : 14) : 3; spacing: compact ? 5 : 8
					RowLayout {
						ToolButton {
							text: workspaceState.resultsExpanded ? "⌄" : "⌃"; font.pixelSize: 18; padding: 2
							Accessible.name: workspaceState.resultsExpanded ? "Hide results panel" : "Show results panel"
							ToolTip.text: Accessible.name; ToolTip.visible: hovered
							onClicked: workspaceState.resultsExpanded = !workspaceState.resultsExpanded
						}
						Label { text: compact ? "RESULTS" : "RESULTS & LOGS"; color: mutedColor; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
						Rectangle { visible: workspaceState.resultsExpanded; width: 1; height: 16; color: lineColor }
						Label { visible: workspaceState.resultsExpanded && !plotResultState.usesLoggedSignalPlots(); text: "Voltage"; color: textColor; font.pixelSize: 10 }
						Label { visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots(); text: "Plot 1"; color: textColor; font.pixelSize: 10 }
						ComboBox {
							id: genericPrimarySignalPicker
							objectName: "genericPrimarySignalPicker"
							visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 190; Layout.preferredHeight: 30
							model: plotWorkspaceState.signalPickerModel(plotResultState.genericSeriesList())
							textRole: "label"
							currentIndex: plotWorkspaceState.signalPickerIndex(model, plotResultState.genericPrimaryIndex)
							displayText: plotResultState.genericSeries(plotResultState.genericPrimaryIndex).name + (plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit ? " (" + plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericPrimarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = plotWorkspaceState.pickerSignalIndex(model, selected); if (signalIndex >= 0) plotResultState.genericPrimaryIndex = signalIndex }
						}
						Label { visible: workspaceState.resultsExpanded && !compact && !plotResultState.usesLoggedSignalPlots(); text: "Second plot"; color: mutedColor; font.pixelSize: 9 }
						ComboBox {
							visible: workspaceState.resultsExpanded && !plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 145; Layout.preferredHeight: 30
							objectName: "secondaryMetricPicker"
							model: controller.mode === "PF" ? ["Active power", "Reactive power", "Load consumption", "Voltage angle"] : ["Current", "Active power", "Reactive power", "Frequency"]
							currentIndex: Math.max(0, model.indexOf(plotResultState.resultMetric))
							onModelChanged: if (model.indexOf(plotResultState.resultMetric) < 0) plotResultState.resultMetric = controller.mode === "PF" ? "Active power" : "Current"
							onActivated: plotResultState.resultMetric = currentText
						}
						Label { visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots(); text: "Plot 2"; color: mutedColor; font.pixelSize: 9 }
						ComboBox {
							id: genericSecondarySignalPicker
							objectName: "genericSecondarySignalPicker"
							visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 190; Layout.preferredHeight: 30
							model: plotWorkspaceState.signalPickerModel(plotResultState.genericSeriesList())
							textRole: "label"
							currentIndex: plotWorkspaceState.signalPickerIndex(model, plotResultState.genericSecondaryIndex)
							displayText: plotResultState.genericSeries(plotResultState.genericSecondaryIndex).name + (plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit ? " (" + plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericSecondarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = plotWorkspaceState.pickerSignalIndex(model, selected); if (signalIndex >= 0) plotResultState.genericSecondaryIndex = signalIndex }
						}
						ComboBox {
							visible: workspaceState.resultsExpanded && !plotResultState.usesLoggedSignalPlots() && controller.mode !== "PF" && plotResultState.resultMetric === "Current"
							Layout.preferredWidth: compact ? 105 : 175; Layout.preferredHeight: 30
							model: canvasSelectionState.lineChoices()
							textRole: "label"
							currentIndex: {
								var choices = canvasSelectionState.lineChoices()
								for (var i = 0; i < choices.length; i++)
									if (choices[i].id === networkConfiguration.plotLine) return i
								return choices.length ? 0 : -1
							}
							enabled: !controller.running && model.length > 0
							onActivated: function(index) {
								controller.setConfigurationString("plotLine", model[index].id)
								controller.runSimulation()
							}
						}
						Button {
							visible: workspaceState.resultsExpanded
							text: controller.resultsExporting ? "Saving CSV…" : "Save Run as CSV"
							enabled: !controller.running && !controller.resultsExporting &&
								(controller.mode === "PF"
									? (controller.results.voltagePu || []).length > 0
									: (controller.results.plotSeries || []).length > 0 ||
										(controller.results.time || []).length > 0)
							onClicked: {
								documentActionState.caseLoadingMessage = "Saving results CSV…"
								documentActionState.caseLoading = true
								Qt.callLater(function() {
									if (!controller.saveResultsCsvAsync())
										documentActionState.caseLoading = false
								})
							}
						}
						Button {
							objectName: "plotWorkspaceButton"
							visible: workspaceState.resultsExpanded
							text: "Plot workspace"
							onClicked: plotWorkspaceRequested()
						}
						Item { visible: workspaceState.resultsExpanded; Layout.fillWidth: true }
						Label {
							visible: workspaceState.resultsExpanded && controller.results.runSequence > 0
							text: "Run " + controller.results.runSequence
							color: mutedColor
							font.pixelSize: 10
							ToolTip.text: controller.results.runId || ""
							ToolTip.visible: runSequenceHover.hovered
							HoverHandler { id: runSequenceHover }
						}
						Label { visible: workspaceState.resultsExpanded && !compact; text: controller.status; color: controller.running ? warningColor : mutedColor; font.pixelSize: 10 }
					}
					RowLayout {
						visible: workspaceState.resultsExpanded
						Layout.fillWidth: true; Layout.fillHeight: true; spacing: compact ? 6 : 14
						ResultPlot {
							objectName: "compactPrimaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).name : (controller.mode === "PF" ? "Voltage magnitude" : "Voltage · " + (controller.results.plotBusName || "selected bus")); unit: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit : (controller.mode === "PF" ? "pu" : (controller.mode === "EMT" ? "V" : "V rms"))
							values: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).values : (controller.mode === "PF" ? (controller.results.voltagePu || []) : (controller.results.voltage || []))
							labels: controller.results.labels || []
							times: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).times : (controller.results.time || []); busProfile: !plotResultState.usesLoggedSignalPlots() && controller.mode === "PF"
							emptyMessage: plotResultState.usesLoggedSignalPlots() ? "No time-series CSV was produced by this example" : "Run a case to calculate results"
							mode: controller.mode; barProfile: !plotResultState.usesLoggedSignalPlots() && controller.mode === "PF"; plotColor: accentColor; textColor: mutedColor; gridColor: lineColor; backgroundColor: canvasColor; tooltipBackgroundColor: panelColor
						}
						ResultPlot {
							objectName: "compactSecondaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).name : (plotResultState.resultMetric === "Current" && controller.results.plotLineName ? "Current · " + controller.results.plotLineName : plotResultState.resultMetric); unit: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit : plotResultState.secondaryUnit(); values: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).values : plotResultState.secondarySeries()
							labels: controller.results.labels || []
							times: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).times : (controller.results.time || []); busProfile: !plotResultState.usesLoggedSignalPlots() && controller.mode === "PF"
							emptyMessage: plotResultState.usesLoggedSignalPlots() ? "Choose a logged signal to plot" : "Run a case to calculate results"
							mode: controller.mode; barProfile: !plotResultState.usesLoggedSignalPlots() && controller.mode === "PF"; plotColor: blueColor; textColor: mutedColor; gridColor: lineColor; backgroundColor: canvasColor; tooltipBackgroundColor: panelColor
						}
						Rectangle {
							Layout.preferredWidth: compact ? 180 : 300; Layout.fillHeight: true; radius: 7; color: canvasColor; border.color: lineColor
							ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 4
								Label { text: "Activity"; color: mutedColor; font.pixelSize: 9; font.weight: Font.DemiBold }
								ListView {
									Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: controller.logEntries; spacing: 5
									delegate: RowLayout {
										width: ListView.view.width; spacing: 6
										property string severity: modelData.severity || "activity"
										Label {
											Layout.preferredWidth: 52; Layout.alignment: Qt.AlignTop
											text: parent.severity === "error" ? "ERROR" : (parent.severity === "warning" ? "WARN" : "INFO")
											color: parent.severity === "error" ? errorColor : (parent.severity === "warning" ? warningColor : blueColor)
											font.pixelSize: 8; font.weight: Font.DemiBold
										}
										Label {
											Layout.fillWidth: true; text: modelData.message || ""; color: parent.severity === "error" ? errorColor : textColor
											font.pixelSize: 9; wrapMode: Text.WordWrap
										}
									}
								}
							}
						}
					}
				}

}
