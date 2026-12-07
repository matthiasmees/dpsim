import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Rectangle {
    id: applicationHeader
    objectName: "applicationHeader"
    property var controller
    property var documentActions
    property var runEligibility
    property var networkConfiguration: ({})
    property bool compact: false
    property bool dark: false
    property bool genericCxxExample: false
    property bool eventsPanelOpen: false
    property bool settingsPanelOpen: false
    property bool parameterTableExpanded: false
    property color panelColor
    property color lineColor
    property color textColor
    property color mutedColor
    property color accentColor
    property color accentSoftColor
    property var dialogs: ({})
    property var actions: ({})
    property var shortcutHints: ({})
    readonly property int fileMenuShortcutColumnWidth: 84
    readonly property int fileMenuShortcutRightMargin: 10
    signal parameterTableToggleRequested()



			Layout.fillWidth: true
			Layout.preferredHeight: 62
			color: applicationHeader.panelColor
			border.color: applicationHeader.lineColor
			RowLayout {
				anchors.fill: parent
				anchors.leftMargin: 18
				anchors.rightMargin: 16
				spacing: applicationHeader.compact ? 5 : 12
				Image {
					objectName: "dpsimBrandIcon"
					Layout.preferredWidth: applicationHeader.compact ? 28 : 36
					Layout.preferredHeight: applicationHeader.compact ? 28 : 36
					source: applicationHeader.dark ? "assets/dpsim_icon_dark.png" : "assets/dpsim_icon_light.png"
					sourceSize.width: 72
					sourceSize.height: 72
					smooth: true
					antialiasing: true
				}
				ColumnLayout {
					spacing: 1
					Label { text: "DPsim"; color: applicationHeader.textColor; font.pixelSize: applicationHeader.compact ? 14 : 18; font.weight: Font.DemiBold }
					Label { visible: !applicationHeader.compact; text: "POWER SYSTEM STUDIO"; color: applicationHeader.mutedColor; font.pixelSize: 9; font.letterSpacing: 1.4 }
				}
				Rectangle { visible: !applicationHeader.compact; Layout.preferredWidth: 1; Layout.preferredHeight: 30; color: applicationHeader.lineColor; Layout.leftMargin: 8; Layout.rightMargin: 4 }
				ToolButton {
					objectName: "fileMenuButton"
					text: "File ▾"
					onClicked: fileMenuPopup.open()
					Menu {
						id: fileMenuPopup
						objectName: "fileMenu"
						width: 230
						MenuItem { text: "New blank model"; onTriggered: documentActions.requestNewModel(false) }
						MenuItem { text: "New guided starter circuit"; onTriggered: documentActions.requestNewModel(true) }
						MenuSeparator {}
						ShortcutMenuItem {
							width: fileMenuPopup.width
							implicitWidth: fileMenuPopup.width
							text: actions.open.text
							shortcutText: shortcutHints.open.nativeText
							textColor: applicationHeader.textColor
							shortcutColor: applicationHeader.mutedColor
							enabled: actions.open.enabled
							onTriggered: actions.open.trigger()
						}
						ShortcutMenuItem {
							objectName: "networkLibraryMenuItem"
							width: fileMenuPopup.width
							implicitWidth: fileMenuPopup.width
							text: actions.networkLibrary.text
							shortcutText: shortcutHints.networkLibrary.nativeText
							textColor: applicationHeader.textColor
							shortcutColor: applicationHeader.mutedColor
							enabled: actions.networkLibrary.enabled
							onTriggered: actions.networkLibrary.trigger()
						}
						ShortcutMenuItem {
							width: fileMenuPopup.width
							implicitWidth: fileMenuPopup.width
							text: actions.save.text
							shortcutText: shortcutHints.save.nativeText
							textColor: applicationHeader.textColor
							shortcutColor: applicationHeader.mutedColor
							enabled: actions.save.enabled
							onTriggered: actions.save.trigger()
						}
						MenuItem { text: "Save As…"; onTriggered: dialogs.saveAs.open() }
						MenuSeparator {}
						MenuItem { objectName: "exportCppMenuItem"; text: "Export to C++…"; onTriggered: dialogs.exportCpp.open() }
					}
				}
				ToolButton {
					objectName: "editMenuButton"
					text: "Edit ▾"
					onClicked: editMenuPopup.open()
					Menu {
						id: editMenuPopup
						objectName: "editMenu"
						MenuItem { action: actions.undo; text: actions.undo.text + "\t" + shortcutHints.undo.nativeText }
						MenuItem { action: actions.redo; text: actions.redo.text + "\t" + shortcutHints.redo.nativeText }
						MenuItem { action: actions.find; text: "Find component\t" + shortcutHints.find.nativeText }
						MenuSeparator {}
						MenuItem { action: actions.copy; text: actions.copy.text + "\t" + shortcutHints.copy.nativeText }
						MenuItem { action: actions.paste; text: actions.paste.text + "\t" + shortcutHints.paste.nativeText }
						MenuItem { action: actions.duplicate; text: actions.duplicate.text + "\t" + shortcutHints.duplicate.nativeText }
						MenuItem { action: actions.rotate; text: actions.rotate.text + "\t" + shortcutHints.rotate.nativeText }
						MenuItem { action: actions.deleteComponent; text: actions.deleteComponent.text + "\t" + shortcutHints.deleteComponent.nativeText }
						MenuItem { action: actions.deleteBus; text: actions.deleteBus.text + "\t" + shortcutHints.deleteBus.nativeText }
				}
				}
				ToolButton {
					objectName: "viewMenuButton"
					text: "View ▾"
					onClicked: viewMenuPopup.open()
					Menu {
						id: viewMenuPopup
						objectName: "viewMenu"
						MenuItem { objectName: "viewAutoLayoutAction"; action: actions.autoLayout }
						MenuSeparator {}
						MenuItem { action: actions.fitCanvas; text: actions.fitCanvas.text + "\t" + shortcutHints.fitCanvas.nativeText }
						MenuItem { action: actions.zoomIn; text: actions.zoomIn.text + "\t" + shortcutHints.zoomIn.nativeText }
						MenuItem { action: actions.zoomOut; text: actions.zoomOut.text + "\t" + shortcutHints.zoomOut.nativeText }
						MenuItem { action: actions.resetZoom; text: actions.resetZoom.text + "\t" + shortcutHints.resetZoom.nativeText }
					}
				}
				ToolButton {
					objectName: "simulationMenuButton"
					text: "Simulation ▾"
					onClicked: simulationMenuPopup.open()
					Menu {
						id: simulationMenuPopup
						objectName: "simulationMenu"
						MenuItem { objectName: "importGridMenuItem"; text: "Import grid…"; onTriggered: dialogs.importCim.open() }
						MenuItem { objectName: "importDpsimCppMenuItem"; text: "Import DPsim C++…"; onTriggered: dialogs.importCpp.open() }
						MenuItem {
							objectName: "exportCimMenuItem"
							text: controller.cimExporting ? "Exporting CIM network…" : "Export current network as CIM…"
							enabled: !controller.cimExporting
							onTriggered: dialogs.exportCim.open()
						}
					}
				}
				Button { objectName: "eventsPanelButton"; text: "Events"; highlighted: applicationHeader.eventsPanelOpen; onClicked: { if (dialogs.events.visible) dialogs.events.close(); else { dialogs.settings.close(); dialogs.logging.close(); dialogs.events.open() } } }
				Button { objectName: "loggingMenuButton"; text: "Logging ▾"; highlighted: dialogs.logging.visible; onClicked: { if (dialogs.logging.visible) dialogs.logging.close(); else { dialogs.settings.close(); dialogs.events.close(); dialogs.logging.open() } } }
				Button { objectName: "settingsPanelButton"; text: "Settings"; highlighted: applicationHeader.settingsPanelOpen; onClicked: { if (dialogs.settings.visible) dialogs.settings.close(); else { dialogs.events.close(); dialogs.logging.close(); dialogs.settings.open() } } }
				Button { objectName: "parameterTableButton"; text: "Parameters"; highlighted: applicationHeader.parameterTableExpanded; onClicked: parameterTableToggleRequested() }
				ComboBox {
					id: modeBox
					visible: !applicationHeader.genericCxxExample
					Layout.preferredWidth: applicationHeader.compact ? 80 : 138
					model: {
						for (var i = 0; i < controller.templates.length; ++i) {
							var entry = controller.templates[i]
							if (entry.id === controller.templateId && entry.modes)
								return entry.modes
						}
						return ["PF", "DP", "EMT"]
					}
					currentIndex: model.indexOf(controller.mode)
					onActivated: controller.mode = currentText
					ToolTip.text: "Choose the intended simulation domain"
					ToolTip.visible: hovered
				}
				Button {
					objectName: "runSimulationButton"
					text: controller.previewing || controller.simulationPreflighting ? (applicationHeader.compact ? "…" : "Preparing…") : (controller.running ? (applicationHeader.compact ? "…" : "Running…") : (applicationHeader.compact ? "▶ Run" : (applicationHeader.genericCxxExample ? "▶   Run example" : "▶   Run " + controller.mode)))
					highlighted: true
					enabled: runEligibility.caseRunnable &&
						!controller.previewing && !controller.simulationPreflighting
					onClicked: controller.runSimulation()
					ToolTip.text: applicationHeader.genericCxxExample ? "Build if needed and run this C++ example as authored" : "Run the selected C++ case in " + controller.mode + " mode"
					ToolTip.visible: hovered
				}
				Button { text: controller.simulationPreflighting ? "Cancel" : (applicationHeader.compact ? "■" : "■   Stop"); enabled: controller.running && (controller.simulationPreflighting || applicationHeader.genericCxxExample || controller.mode !== "PF"); onClicked: controller.stopPreview(); ToolTip.text: controller.simulationPreflighting ? "Cancel simulation preparation" : (applicationHeader.genericCxxExample ? "Stop the standalone C++ example" : "Stop DP/EMT at the next simulation step"); ToolTip.visible: hovered }
				ProgressBar {
					id: runProgress
					visible: controller.running
					Layout.preferredWidth: applicationHeader.compact ? 52 : 88
					from: 0; to: 1
					value: controller.progress
					indeterminate: controller.simulationPreflighting || controller.progressIndeterminate
					Accessible.name: controller.simulationPreflighting ? "Preparing simulation" : (controller.progressIndeterminate ? "Simulation in progress" : "Simulation progress")
					ToolTip.text: controller.simulationPreflighting ? "Checking and preparing the network" : (controller.progressIndeterminate ? "The solver is working; percentage progress is unavailable for this run type" : Math.round(controller.progress * 100) + "% complete")
					ToolTip.visible: hovered
				}
				Label {
					visible: controller.running && !applicationHeader.compact
					text: controller.simulationPreflighting ? "Preparing…" : (controller.progressIndeterminate ? "Working…" : Math.round(controller.progress * 100) + "%")
					color: applicationHeader.mutedColor
					font.pixelSize: 10
				}
				RowLayout {
					visible: !applicationHeader.genericCxxExample
					spacing: 3
					Label {
						text: "Timestep"; color: applicationHeader.mutedColor; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationTimeStepInput"
						Layout.preferredWidth: applicationHeader.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String((applicationHeader.networkConfiguration.timeStepSeconds || 0.00005) * 1000000)
						validator: DoubleValidator { bottom: 0.001; top: 10000000; decimals: 3 }
						Accessible.name: "Simulation time step in microseconds"
						ToolTip.text: "Simulation time step in microseconds"; ToolTip.visible: hovered
						onEditingFinished: controller.setConfigurationValue("timeStepSeconds", Number(text) / 1000000)
						onAccepted: focus = false
					}
					Label { text: "µs"; color: applicationHeader.mutedColor; font.pixelSize: 11 }
					Label {
						text: "Runtime"; color: applicationHeader.mutedColor; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationDurationInput"
						Layout.preferredWidth: applicationHeader.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String(applicationHeader.networkConfiguration.simulationTimeSeconds || 0.1)
						validator: DoubleValidator { bottom: 0.000000001; top: 100000; decimals: 9 }
						Accessible.name: "Simulation duration in seconds"
						ToolTip.text: "Simulation duration in seconds"; ToolTip.visible: hovered
						onEditingFinished: controller.setConfigurationValue("simulationTimeSeconds", Number(text))
						onAccepted: focus = false
					}
					Label { text: "s"; color: applicationHeader.mutedColor; font.pixelSize: 11 }
				}
				Item { visible: !applicationHeader.compact; Layout.fillWidth: true }
				Rectangle {
					visible: !applicationHeader.compact
					Layout.preferredWidth: 190; Layout.preferredHeight: 28; radius: 6
					color: applicationHeader.accentSoftColor
					ToolTip.visible: buildStatusHover.hovered
					ToolTip.text: controller.buildDetails
					ToolTip.delay: 350
					HoverHandler { id: buildStatusHover }
					RowLayout { anchors.centerIn: parent; spacing: 6
						Rectangle { width: 6; height: 6; radius: 3; color: applicationHeader.accentColor }
						Label {
							text: controller.buildLabel
							color: applicationHeader.accentColor
							font.pixelSize: 9
							font.weight: Font.Bold
							elide: Text.ElideRight
						}
					}
				}
			}

}
