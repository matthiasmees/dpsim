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
    readonly property bool staticProfileMode: plotResultState.resultMode() === "PF" || plotResultState.resultMode() === "SP"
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
						PlotSignalPicker {
							id: genericPrimarySignalPicker
							objectName: "genericPrimarySignalPicker"
							visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 190; Layout.preferredHeight: 30
							plotState: plotWorkspaceState
							pickerScope: "results-primary"
							pickerModel: plotWorkspaceState.signalPickerModel(plotResultState.genericSeriesList(), null, pickerScope)
							signalIndex: plotResultState.genericPrimaryIndex
							selectedSignalText: plotResultState.genericSeries(plotResultState.genericPrimaryIndex).name + (plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit ? " (" + plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit + ")" : "")
							placeholderText: "Choose voltage or current…"
							onSignalChosen: function(selected) { plotResultState.genericPrimaryIndex = selected }
						}
						Label { visible: workspaceState.resultsExpanded && !compact && !plotResultState.usesLoggedSignalPlots(); text: "Second plot"; color: mutedColor; font.pixelSize: 9 }
						ComboBox {
							visible: workspaceState.resultsExpanded && !plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 145; Layout.preferredHeight: 30
							objectName: "secondaryMetricPicker"
							model: plotResultState.resultMode() === "PF" ? ["Active power", "Reactive power", "Load consumption", "Voltage angle"] : (plotResultState.resultMode() === "SP" ? ["Voltage magnitude (V)", "Voltage angle"] : ((plotResultState.resultMode() === "EMT-DC" || plotResultState.resultMode() === "DP-DC") ? ["Voltage", "Current"] : ["Current", "Active power", "Reactive power", "Frequency"]))
							currentIndex: Math.max(0, model.indexOf(plotResultState.resultMetric))
							onModelChanged: if (model.indexOf(plotResultState.resultMetric) < 0) plotResultState.resultMetric = plotResultState.resultMode() === "PF" ? "Active power" : (plotResultState.resultMode() === "SP" ? "Voltage magnitude (V)" : "Current")
							onActivated: plotResultState.resultMetric = currentText
						}
						Label { visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots(); text: "Plot 2"; color: mutedColor; font.pixelSize: 9 }
						PlotSignalPicker {
							id: genericSecondarySignalPicker
							objectName: "genericSecondarySignalPicker"
							visible: workspaceState.resultsExpanded && plotResultState.usesLoggedSignalPlots()
							Layout.preferredWidth: compact ? 120 : 190; Layout.preferredHeight: 30
							plotState: plotWorkspaceState
							pickerScope: "results-secondary"
							pickerModel: plotWorkspaceState.signalPickerModel(plotResultState.genericSeriesList(), null, pickerScope)
							signalIndex: plotResultState.genericSecondaryIndex
							selectedSignalText: plotResultState.genericSeries(plotResultState.genericSecondaryIndex).name + (plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit ? " (" + plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit + ")" : "")
							placeholderText: "Choose voltage or current…"
							onSignalChosen: function(selected) { plotResultState.genericSecondaryIndex = selected }
						}
						ComboBox {
							visible: workspaceState.resultsExpanded && !plotResultState.usesLoggedSignalPlots() && !resultsDock.staticProfileMode && plotResultState.resultMetric === "Current"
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
								(resultsDock.staticProfileMode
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
							title: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).name : (resultsDock.staticProfileMode ? "Voltage magnitude" : "Voltage · " + (controller.results.plotBusName || "selected bus")); unit: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).unit : (resultsDock.staticProfileMode ? "pu" : (plotResultState.resultMode() === "EMT" || plotResultState.resultMode() === "EMT-DC" || plotResultState.resultMode() === "DP-DC" ? "V" : "V rms"))
							values: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).values : (resultsDock.staticProfileMode ? (controller.results.voltagePu || []) : (controller.results.voltage || []))
							labels: controller.results.labels || []
							times: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericPrimaryIndex).times : (controller.results.time || []); timeDomainStart: Number(plotResultState.genericSeries(plotResultState.genericPrimaryIndex).timeStart); timeDomainEnd: Number(plotResultState.genericSeries(plotResultState.genericPrimaryIndex).timeEnd); busProfile: !plotResultState.usesLoggedSignalPlots() && resultsDock.staticProfileMode
							emptyMessage: plotResultState.usesLoggedSignalPlots() ? "No time-series CSV was produced by this example" : "Run a case to calculate results"
							mode: plotResultState.resultMode(); barProfile: !plotResultState.usesLoggedSignalPlots() && resultsDock.staticProfileMode; plotColor: accentColor; textColor: mutedColor; gridColor: lineColor; backgroundColor: canvasColor; tooltipBackgroundColor: panelColor
						}
						ResultPlot {
							objectName: "compactSecondaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).name : (plotResultState.resultMetric === "Current" && controller.results.plotLineName ? "Current · " + controller.results.plotLineName : plotResultState.resultMetric); unit: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).unit : plotResultState.secondaryUnit(); values: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).values : plotResultState.secondarySeries()
							labels: controller.results.labels || []
							times: plotResultState.usesLoggedSignalPlots() ? plotResultState.genericSeries(plotResultState.genericSecondaryIndex).times : (controller.results.time || []); timeDomainStart: Number(plotResultState.genericSeries(plotResultState.genericSecondaryIndex).timeStart); timeDomainEnd: Number(plotResultState.genericSeries(plotResultState.genericSecondaryIndex).timeEnd); busProfile: !plotResultState.usesLoggedSignalPlots() && resultsDock.staticProfileMode
							emptyMessage: plotResultState.usesLoggedSignalPlots() ? "Choose a logged signal to plot" : "Run a case to calculate results"
							mode: plotResultState.resultMode(); barProfile: !plotResultState.usesLoggedSignalPlots() && resultsDock.staticProfileMode; plotColor: blueColor; textColor: mutedColor; gridColor: lineColor; backgroundColor: canvasColor; tooltipBackgroundColor: panelColor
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
