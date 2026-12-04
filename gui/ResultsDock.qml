import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    property var hostWindow
    property var controller

Rectangle {
				objectName: "resultsDock"
				SplitView.preferredHeight: hostWindow.resultsExpanded ? 330 : 34; SplitView.minimumHeight: hostWindow.resultsExpanded ? 230 : 34; SplitView.maximumHeight: 560
				color: hostWindow.colorPanel
				ColumnLayout {
						anchors.fill: parent; anchors.margins: hostWindow.resultsExpanded ? (hostWindow.compact ? 7 : 14) : 3; spacing: hostWindow.compact ? 5 : 8
					RowLayout {
						ToolButton {
							text: hostWindow.resultsExpanded ? "⌄" : "⌃"; font.pixelSize: 18; padding: 2
							Accessible.name: hostWindow.resultsExpanded ? "Hide results panel" : "Show results panel"
							ToolTip.text: Accessible.name; ToolTip.visible: hovered
							onClicked: hostWindow.resultsExpanded = !hostWindow.resultsExpanded
						}
						Label { text: hostWindow.compact ? "RESULTS" : "RESULTS & LOGS"; color: hostWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
						Rectangle { visible: hostWindow.resultsExpanded; width: 1; height: 16; color: hostWindow.colorLine }
						Label { visible: hostWindow.resultsExpanded && !hostWindow.usesLoggedSignalPlots(); text: "Voltage"; color: hostWindow.colorText; font.pixelSize: 10 }
						Label { visible: hostWindow.resultsExpanded && hostWindow.usesLoggedSignalPlots(); text: "Plot 1"; color: hostWindow.colorText; font.pixelSize: 10 }
						ComboBox {
							id: genericPrimarySignalPicker
							objectName: "genericPrimarySignalPicker"
							visible: hostWindow.resultsExpanded && hostWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: hostWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: hostWindow.signalPickerModel(hostWindow.genericSeriesList())
							textRole: "label"
							currentIndex: hostWindow.signalPickerIndex(model, hostWindow.genericPrimaryIndex)
							displayText: hostWindow.genericSeries(hostWindow.genericPrimaryIndex).name + (hostWindow.genericSeries(hostWindow.genericPrimaryIndex).unit ? " (" + hostWindow.genericSeries(hostWindow.genericPrimaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericPrimarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = hostWindow.pickerSignalIndex(model, selected); if (signalIndex >= 0) hostWindow.genericPrimaryIndex = signalIndex }
						}
						Label { visible: hostWindow.resultsExpanded && !hostWindow.compact && !hostWindow.usesLoggedSignalPlots(); text: "Second plot"; color: hostWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							visible: hostWindow.resultsExpanded && !hostWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: hostWindow.compact ? 120 : 145; Layout.preferredHeight: 30
							objectName: "secondaryMetricPicker"
							model: controller.mode === "PF" ? ["Active power", "Reactive power", "Load consumption", "Voltage angle"] : ["Current", "Active power", "Reactive power", "Frequency"]
							currentIndex: Math.max(0, model.indexOf(hostWindow.resultMetric))
							onModelChanged: if (model.indexOf(hostWindow.resultMetric) < 0) hostWindow.resultMetric = controller.mode === "PF" ? "Active power" : "Current"
							onActivated: hostWindow.resultMetric = currentText
						}
						Label { visible: hostWindow.resultsExpanded && hostWindow.usesLoggedSignalPlots(); text: "Plot 2"; color: hostWindow.colorMuted; font.pixelSize: 9 }
						ComboBox {
							id: genericSecondarySignalPicker
							objectName: "genericSecondarySignalPicker"
							visible: hostWindow.resultsExpanded && hostWindow.usesLoggedSignalPlots()
							Layout.preferredWidth: hostWindow.compact ? 120 : 190; Layout.preferredHeight: 30
							model: hostWindow.signalPickerModel(hostWindow.genericSeriesList())
							textRole: "label"
							currentIndex: hostWindow.signalPickerIndex(model, hostWindow.genericSecondaryIndex)
							displayText: hostWindow.genericSeries(hostWindow.genericSecondaryIndex).name + (hostWindow.genericSeries(hostWindow.genericSecondaryIndex).unit ? " (" + hostWindow.genericSeries(hostWindow.genericSecondaryIndex).unit + ")" : "")
							delegate: ItemDelegate {
								required property var modelData
								width: genericSecondarySignalPicker.width
								enabled: modelData.kind === "signal"
								text: modelData.kind === "category" ? modelData.label : (modelData.kind === "group" ? "  " + modelData.label : "    " + modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : ""))
								font.pixelSize: modelData.kind === "category" ? 11 : 10
								font.bold: modelData.kind !== "signal"
							}
							onActivated: function(selected) { var signalIndex = hostWindow.pickerSignalIndex(model, selected); if (signalIndex >= 0) hostWindow.genericSecondaryIndex = signalIndex }
						}
						ComboBox {
							visible: hostWindow.resultsExpanded && !hostWindow.usesLoggedSignalPlots() && controller.mode !== "PF" && hostWindow.resultMetric === "Current"
							Layout.preferredWidth: hostWindow.compact ? 105 : 175; Layout.preferredHeight: 30
							model: hostWindow.lineChoices()
							textRole: "label"
							currentIndex: {
								var choices = hostWindow.lineChoices()
								for (var i = 0; i < choices.length; i++)
									if (choices[i].id === hostWindow.networkConfiguration.plotLine) return i
								return choices.length ? 0 : -1
							}
							enabled: !controller.running && model.length > 0
							onActivated: function(index) {
								controller.setConfigurationString("plotLine", model[index].id)
								controller.runSimulation()
							}
						}
						Button {
							visible: hostWindow.resultsExpanded
							text: controller.resultsExporting ? "Saving CSV…" : "Save Run as CSV"
							enabled: !controller.running && !controller.resultsExporting &&
								(controller.mode === "PF"
									? (controller.results.voltagePu || []).length > 0
									: (controller.results.plotSeries || []).length > 0 ||
										(controller.results.time || []).length > 0)
							onClicked: {
								hostWindow.caseLoadingMessage = "Saving results CSV…"
								hostWindow.caseLoading = true
								Qt.callLater(function() {
									if (!controller.saveResultsCsvAsync())
										hostWindow.caseLoading = false
								})
							}
						}
						Button {
							objectName: "plotWorkspaceButton"
							visible: hostWindow.resultsExpanded
							text: "Plot workspace"
							onClicked: hostWindow.openPlotWorkspace()
						}
						Item { visible: hostWindow.resultsExpanded; Layout.fillWidth: true }
						Label {
							visible: hostWindow.resultsExpanded && controller.results.runSequence > 0
							text: "Run " + controller.results.runSequence
							color: hostWindow.colorMuted
							font.pixelSize: 10
							ToolTip.text: controller.results.runId || ""
							ToolTip.visible: runSequenceHover.hovered
							HoverHandler { id: runSequenceHover }
						}
						Label { visible: hostWindow.resultsExpanded && !hostWindow.compact; text: controller.status; color: controller.running ? hostWindow.colorWarning : hostWindow.colorMuted; font.pixelSize: 10 }
					}
					RowLayout {
						visible: hostWindow.resultsExpanded
						Layout.fillWidth: true; Layout.fillHeight: true; spacing: hostWindow.compact ? 6 : 14
						ResultPlot {
							objectName: "compactPrimaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericPrimaryIndex).name : (controller.mode === "PF" ? "Voltage magnitude" : "Voltage · " + (controller.results.plotBusName || "selected bus")); unit: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericPrimaryIndex).unit : (controller.mode === "PF" ? "pu" : (controller.mode === "EMT" ? "V" : "V rms"))
							values: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericPrimaryIndex).values : (controller.mode === "PF" ? (controller.results.voltagePu || []) : (controller.results.voltage || []))
							labels: controller.results.labels || []
							times: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericPrimaryIndex).times : (controller.results.time || []); busProfile: !hostWindow.usesLoggedSignalPlots() && controller.mode === "PF"
							emptyMessage: hostWindow.usesLoggedSignalPlots() ? "No time-series CSV was produced by this example" : "Run a case to calculate results"
							mode: controller.mode; barProfile: !hostWindow.usesLoggedSignalPlots() && controller.mode === "PF"; plotColor: hostWindow.colorAccent; textColor: hostWindow.colorMuted; gridColor: hostWindow.colorLine; backgroundColor: hostWindow.colorCanvas; tooltipBackgroundColor: hostWindow.colorPanel
						}
						ResultPlot {
							objectName: "compactSecondaryPlot"
							Layout.fillWidth: true; Layout.fillHeight: true
							title: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericSecondaryIndex).name : (hostWindow.resultMetric === "Current" && controller.results.plotLineName ? "Current · " + controller.results.plotLineName : hostWindow.resultMetric); unit: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericSecondaryIndex).unit : hostWindow.secondaryUnit(); values: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericSecondaryIndex).values : hostWindow.secondarySeries()
							labels: controller.results.labels || []
							times: hostWindow.usesLoggedSignalPlots() ? hostWindow.genericSeries(hostWindow.genericSecondaryIndex).times : (controller.results.time || []); busProfile: !hostWindow.usesLoggedSignalPlots() && controller.mode === "PF"
							emptyMessage: hostWindow.usesLoggedSignalPlots() ? "Choose a logged signal to plot" : "Run a case to calculate results"
							mode: controller.mode; barProfile: !hostWindow.usesLoggedSignalPlots() && controller.mode === "PF"; plotColor: hostWindow.colorBlue; textColor: hostWindow.colorMuted; gridColor: hostWindow.colorLine; backgroundColor: hostWindow.colorCanvas; tooltipBackgroundColor: hostWindow.colorPanel
						}
						Rectangle {
							Layout.preferredWidth: hostWindow.compact ? 180 : 300; Layout.fillHeight: true; radius: 7; color: hostWindow.colorCanvas; border.color: hostWindow.colorLine
							ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 4
								Label { text: "Activity"; color: hostWindow.colorMuted; font.pixelSize: 9; font.weight: Font.DemiBold }
								ListView {
									Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: controller.logEntries; spacing: 5
									delegate: RowLayout {
										width: ListView.view.width; spacing: 6
										property string severity: modelData.severity || "activity"
										Label {
											Layout.preferredWidth: 52; Layout.alignment: Qt.AlignTop
											text: parent.severity === "error" ? "ERROR" : (parent.severity === "warning" ? "WARN" : "INFO")
											color: parent.severity === "error" ? hostWindow.colorError : (parent.severity === "warning" ? hostWindow.colorWarning : hostWindow.colorBlue)
											font.pixelSize: 8; font.weight: Font.DemiBold
										}
										Label {
											Layout.fillWidth: true; text: modelData.message || ""; color: parent.severity === "error" ? hostWindow.colorError : hostWindow.colorText
											font.pixelSize: 9; wrapMode: Text.WordWrap
										}
									}
								}
							}
						}
					}
				}
			}
}
