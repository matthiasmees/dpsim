import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Rectangle {
    objectName: "applicationHeader"
    property var hostWindow
    property var controller
    property var dialogs: ({})
    property var actions: ({})
    property var shortcutHints: ({})



			Layout.fillWidth: true
			Layout.preferredHeight: 62
			color: hostWindow.colorPanel
			border.color: hostWindow.colorLine
			RowLayout {
				anchors.fill: parent
				anchors.leftMargin: 18
				anchors.rightMargin: 16
				spacing: hostWindow.compact ? 5 : 12
				Image {
					objectName: "dpsimBrandIcon"
					Layout.preferredWidth: hostWindow.compact ? 28 : 36
					Layout.preferredHeight: hostWindow.compact ? 28 : 36
					source: hostWindow.dark ? "assets/dpsim_icon_dark.png" : "assets/dpsim_icon_light.png"
					sourceSize.width: 72
					sourceSize.height: 72
					smooth: true
					antialiasing: true
				}
				ColumnLayout {
					spacing: 1
					Label { text: "DPsim"; color: hostWindow.colorText; font.pixelSize: hostWindow.compact ? 14 : 18; font.weight: Font.DemiBold }
					Label { visible: !hostWindow.compact; text: "POWER SYSTEM STUDIO"; color: hostWindow.colorMuted; font.pixelSize: 9; font.letterSpacing: 1.4 }
				}
				Rectangle { visible: !hostWindow.compact; Layout.preferredWidth: 1; Layout.preferredHeight: 30; color: hostWindow.colorLine; Layout.leftMargin: 8; Layout.rightMargin: 4 }
				ToolButton {
					objectName: "fileMenuButton"
					text: "File ▾"
					onClicked: fileMenuPopup.open()
					Menu {
						id: fileMenuPopup
						objectName: "fileMenu"
						MenuItem { text: "New blank model"; onTriggered: hostWindow.requestNewModel(false) }
						MenuItem { text: "New guided starter circuit"; onTriggered: hostWindow.requestNewModel(true) }
						MenuSeparator {}
						MenuItem { action: actions.open; text: actions.open.text + "\t" + shortcutHints.open.nativeText }
						MenuItem { objectName: "networkLibraryMenuItem"; text: "Network Library…"; onTriggered: { dialogs.networkLibrary.show(); dialogs.networkLibrary.raise(); dialogs.networkLibrary.requestActivate() } }
						MenuItem { action: actions.save; text: actions.save.text + "\t" + shortcutHints.save.nativeText }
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
						Menu {
							objectName: "loadBuiltInMenu"
							title: "Load built-in"
							MenuItem { text: "IEEE 9-bus"; onTriggered: hostWindow.requestCimDemoLoad("ieee9") }
							MenuItem { text: "IEEE 39-bus"; onTriggered: hostWindow.requestCimDemoLoad("ieee39") }
							MenuItem { text: "IEEE 118-bus"; onTriggered: hostWindow.requestCimDemoLoad("ieee118") }
						}
						MenuSeparator {}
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
				Button { objectName: "eventsPanelButton"; text: "Events"; highlighted: hostWindow.eventsPanelOpen; onClicked: { if (dialogs.events.visible) dialogs.events.close(); else { dialogs.settings.close(); dialogs.logging.close(); dialogs.events.open() } } }
				Button { objectName: "loggingMenuButton"; text: "Logging ▾"; highlighted: dialogs.logging.visible; onClicked: { if (dialogs.logging.visible) dialogs.logging.close(); else { dialogs.settings.close(); dialogs.events.close(); dialogs.logging.open() } } }
				Button { objectName: "settingsPanelButton"; text: "Settings"; highlighted: hostWindow.settingsPanelOpen; onClicked: { if (dialogs.settings.visible) dialogs.settings.close(); else { dialogs.events.close(); dialogs.logging.close(); dialogs.settings.open() } } }
				Button { objectName: "parameterTableButton"; text: "Parameters"; highlighted: hostWindow.parameterTableExpanded; onClicked: hostWindow.parameterTableExpanded = !hostWindow.parameterTableExpanded }
				ComboBox {
					id: modeBox
					visible: !hostWindow.isGenericCxxExample()
					Layout.preferredWidth: hostWindow.compact ? 80 : 138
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
					text: controller.previewing ? (hostWindow.compact ? "…" : "Preparing…") : (controller.running ? (hostWindow.compact ? "…" : "Running…") : (hostWindow.compact ? "▶ Run" : (hostWindow.isGenericCxxExample() ? "▶   Run example" : "▶   Run " + controller.mode)))
					highlighted: true
					enabled: !controller.previewing && hostWindow.canRunCase()
					onClicked: controller.runSimulation()
					ToolTip.text: hostWindow.isGenericCxxExample() ? "Build if needed and run this C++ example as authored" : "Run the selected C++ case in " + controller.mode + " mode"
					ToolTip.visible: hovered
				}
				Button { text: hostWindow.compact ? "■" : "■   Stop"; enabled: controller.running && (hostWindow.isGenericCxxExample() || controller.mode !== "PF"); onClicked: controller.stopPreview(); ToolTip.text: hostWindow.isGenericCxxExample() ? "Stop the standalone C++ example" : "Stop DP/EMT at the next simulation step"; ToolTip.visible: hovered }
				ProgressBar {
					id: runProgress
					visible: controller.running
					Layout.preferredWidth: hostWindow.compact ? 52 : 88
					from: 0; to: 1
					value: controller.progress
					indeterminate: controller.progressIndeterminate
					Accessible.name: controller.progressIndeterminate ? "Simulation in progress" : "Simulation progress"
					ToolTip.text: controller.progressIndeterminate ? "The solver is working; percentage progress is unavailable for this run type" : Math.round(controller.progress * 100) + "% complete"
					ToolTip.visible: hovered
				}
				Label {
					visible: controller.running && !hostWindow.compact
					text: controller.progressIndeterminate ? "Working…" : Math.round(controller.progress * 100) + "%"
					color: hostWindow.colorMuted
					font.pixelSize: 10
				}
				RowLayout {
					visible: !hostWindow.isGenericCxxExample()
					spacing: 3
					Label {
						text: "Timestep"; color: hostWindow.colorMuted; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationTimeStepInput"
						Layout.preferredWidth: hostWindow.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String((hostWindow.networkConfiguration.timeStepSeconds || 0.00005) * 1000000)
						validator: DoubleValidator { bottom: 0.001; top: 10000000; decimals: 3 }
						Accessible.name: "Simulation time step in microseconds"
						ToolTip.text: "Simulation time step in microseconds"; ToolTip.visible: hovered
						onEditingFinished: hostWindow.applyConfigurationValue("timeStepSeconds", Number(text) / 1000000)
						onAccepted: focus = false
					}
					Label { text: "µs"; color: hostWindow.colorMuted; font.pixelSize: 11 }
					Label {
						text: "Runtime"; color: hostWindow.colorMuted; font.pixelSize: 11
					}
					TextField {
						objectName: "simulationDurationInput"
						Layout.preferredWidth: hostWindow.compact ? 76 : 94; implicitHeight: 30
						font.pixelSize: 13
						text: String(hostWindow.networkConfiguration.simulationTimeSeconds || 0.1)
						validator: DoubleValidator { bottom: 0.000000001; top: 100000; decimals: 9 }
						Accessible.name: "Simulation duration in seconds"
						ToolTip.text: "Simulation duration in seconds"; ToolTip.visible: hovered
						onEditingFinished: hostWindow.applyConfigurationValue("simulationTimeSeconds", Number(text))
						onAccepted: focus = false
					}
					Label { text: "s"; color: hostWindow.colorMuted; font.pixelSize: 11 }
				}
				Item { visible: !hostWindow.compact; Layout.fillWidth: true }
				Rectangle {
					visible: !hostWindow.compact
					Layout.preferredWidth: 190; Layout.preferredHeight: 28; radius: 6
					color: hostWindow.colorAccentSoft
					ToolTip.visible: buildStatusHover.hovered
					ToolTip.text: controller.buildDetails
					ToolTip.delay: 350
					HoverHandler { id: buildStatusHover }
					RowLayout { anchors.centerIn: parent; spacing: 6
						Rectangle { width: 6; height: 6; radius: 3; color: hostWindow.colorAccent }
						Label {
							text: controller.buildLabel
							color: hostWindow.colorAccent
							font.pixelSize: 9
							font.weight: Font.Bold
							elide: Text.ElideRight
						}
					}
				}
			}

}
