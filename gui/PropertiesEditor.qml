import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Rectangle {
    property var hostWindow
    property var controller

					visible: hostWindow.rightPanelExpanded && !hostWindow.isCppReadonly()
					SplitView.preferredWidth: hostWindow.compact ? 200 : 246; SplitView.minimumWidth: hostWindow.compact ? 180 : 190; SplitView.maximumWidth: 360
					color: hostWindow.colorPanel
					ScrollView {
						id: propertiesScrollView
						anchors.fill: parent
						clip: true
						contentWidth: availableWidth
						ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
						ColumnLayout {
							width: propertiesScrollView.availableWidth; spacing: 12
							RowLayout {
								Layout.fillWidth: true
								Label { text: "PROPERTIES"; color: hostWindow.colorMuted; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1; Layout.fillWidth: true }
								ToolButton {
									text: "›"; font.pixelSize: 20; padding: 2
									Accessible.name: "Hide properties panel"
									ToolTip.text: "Hide properties panel"; ToolTip.visible: hovered
									onClicked: hostWindow.rightPanelExpanded = false
								}
							}
						Rectangle {
							Layout.fillWidth: true; implicitHeight: 58; radius: 8; color: hostWindow.colorRaised
							RowLayout { anchors.fill: parent; anchors.margins: 10
								Rectangle { width: 32; height: 32; radius: 7; color: hostWindow.colorAccentSoft
									Label { anchors.centerIn: parent; text: "C++"; color: hostWindow.colorAccent; font.pixelSize: 9; font.weight: Font.Bold }
								}
								ColumnLayout { spacing: 2
										Label { text: hostWindow.currentTemplate() ? hostWindow.currentTemplate().name : "DPsim case"; color: hostWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold }
										Label { text: hostWindow.isGenericCxxExample() ? "Runs as authored" : controller.mode + " simulation template"; color: hostWindow.colorMuted; font.pixelSize: 9 }
								}
							}
						}
						Label { visible: !hostWindow.isGenericCxxExample(); text: hostWindow.selectedComponentId ? "Selected component" : "Selected bus: " + hostWindow.selectedName; color: hostWindow.colorMuted; font.pixelSize: 10 }
						Label { visible: hostWindow.selectedComponentId !== "" && (hostWindow.isGenericCxxExample() || ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(controller.templateId)); text: hostWindow.isGenericCxxExample() ? "Parameters from C++ model" : "Component parameters and setpoints"; color: hostWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 3 }
						Repeater {
							model: hostWindow.selectedComponentId !== "" && (hostWindow.isGenericCxxExample() || ["ieee9-pf", "ieee39", "ieee118", "cim-import"].includes(controller.templateId)) ? hostWindow.selectedParameterRows() : []
							delegate: ColumnLayout {
								Layout.fillWidth: true
								spacing: 3
								Label { Layout.fillWidth: true; text: modelData.label; color: hostWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
								CheckBox {
									visible: modelData.booleanValue
								text: modelData.value === "true" ? "Closed" : "Open"
								checked: modelData.value === "true"
								onToggled: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, modelData.key, checked ? 1 : 0)
								}
								TextField {
									visible: modelData.editable && !modelData.booleanValue; Layout.fillWidth: true; implicitHeight: 32
									text: modelData.displayValue
									validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 8 }
									onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, modelData.key, Number(text) / modelData.displayFactor)
									onAccepted: focus = false
								}
								Label { visible: !modelData.editable && !modelData.booleanValue; Layout.fillWidth: true; text: modelData.displayValue; color: hostWindow.colorText; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
							}
						}
						Label { visible: hostWindow.isGenericCxxExample(); text: hostWindow.selectedComponentId ? "Selected native block" : "C++ source example"; color: hostWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: hostWindow.isGenericCxxExample(); text: hostWindow.currentTemplate() ? hostWindow.currentTemplate().source : ""; color: hostWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
						Label { visible: hostWindow.isGenericCxxExample(); text: "Parameter values are read from the C++ model. Auto layout and moving blocks change the diagram; Run example keeps the source model as authored."; color: hostWindow.colorMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
						Label { visible: hostWindow.isEmtCanvas(); text: "Blank 3-phase EMT case"; color: hostWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold }
						Label { visible: hostWindow.isEmtCanvas(); text: "Frequency · Hz"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
			objectName: "canvasFrequencyInput"
			visible: hostWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.networkConfiguration.frequencyHz || 50)
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: hostWindow.applyConfigurationValue("frequencyHz", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas(); text: "Nominal bus voltage · V"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas(); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.networkConfiguration.nominalVoltageV || 400)
							validator: DoubleValidator { bottom: 0.000001; top: 1000000; decimals: 6 }
							onEditingFinished: hostWindow.applyConfigurationValue("nominalVoltageV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.selectedComponentTitle() !== ""; text: "Component parameters"; color: hostWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 4 }
						Label { visible: hostWindow.selectedComponentTitle() !== ""; text: "Component name"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							objectName: "componentDisplayNameInput"
							visible: hostWindow.selectedComponentTitle() !== ""; Layout.fillWidth: true; implicitHeight: 32
							text: hostWindow.selectedComponentTitle()
							placeholderText: "Component name"
							onEditingFinished: hostWindow.applyComponentName(hostWindow.selectedComponentId, text)
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(hostWindow.selectedComponentKind); text: "Line voltage · V RMS"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["network-injection", "voltage-source", "controlled-voltage-source", "voltage-source-norton"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("voltageV", hostWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "voltageV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "voltage-source-norton"; text: "Norton source resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "voltage-source-norton"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("resistanceOhm", 0.1))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("ratedApparentPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "ratedApparentPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Active power setpoint · W"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("activePowerW", 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Voltage setpoint · V"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-ideal", "synchronous-generator-4pcm", "synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "ssn-gfm", "ssn-synchronous-generator", "synchronous-generator-transient-stability", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("voltageV", hostWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "voltageV", Number(text))
							onAccepted: focus = false
						}
						Repeater {
							model: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-gfm" ? [
								{ key: "virtualInertia", label: "Virtual inertia · s", value: 0.2 },
								{ key: "dampingCoefficient", label: "Damping coefficient", value: 25.0 },
								{ key: "voltageDroopGain", label: "PCC voltage droop gain", value: 1.0 / 15.0 },
								{ key: "reactiveIntegralGain", label: "Reactive power integral gain", value: 0.3 },
								{ key: "reactivePowerDroopGain", label: "Reactive power droop · pu/pu", value: 1.0 / 15.0 },
								{ key: "reactiveDroopCutoffHz", label: "Reactive droop cutoff · Hz", value: 10.0 }
							] : []
							delegate: ColumnLayout {
								required property var modelData
								Layout.fillWidth: true
								spacing: 4
								Label { text: modelData.label; color: hostWindow.colorMuted; font.pixelSize: 10 }
								TextField {
									objectName: "gfmParameter_" + modelData.key
									Layout.fillWidth: true; implicitHeight: 32
									text: String(hostWindow.selectedComponentValue(modelData.key, modelData.value))
									validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
									onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, modelData.key, Number(text))
									onAccepted: focus = false
								}
							}
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind); text: "Pole count"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("poleNumber", 2))
							validator: IntValidator { bottom: 1; top: 100 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "poleNumber", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind); text: "Nominal field current · A"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("nominalFieldCurrentA", 1300))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "nominalFieldCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind); text: "Stator resistance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("statorResistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "statorResistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind); text: "Leakage inductance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("leakageInductancePu", 0.15))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "leakageInductancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: "Inertia constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 10000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "d-axis inductance · pu" : "Synchronous d-axis reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "q-axis inductance · pu" : "Synchronous q-axis reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(hostWindow.selectedComponentKind); text: "Zero-sequence reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("x0Pu", 0.1))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "x0Pu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "d-axis transient inductance · pu" : "d-axis transient reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "q-axis transient inductance · pu" : "q-axis transient reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: "d-axis transient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-3vbr", "synchronous-generator-4pcm", "synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: "q-axis transient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-4vbr", "synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "d-axis subtransient inductance · pu" : "d-axis subtransient reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xdSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xdSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: (["synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal", "synchronous-generator-vbr"].includes(hostWindow.selectedComponentKind) ? "q-axis subtransient inductance · pu" : "q-axis subtransient reactance · pu"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xqSubtransientPu", 0.2))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xqSubtransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: "d-axis subtransient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("td0SubtransientSeconds", 0.03))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "td0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); text: "q-axis subtransient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["synchronous-generator-5vbr", "synchronous-generator-6avbr", "synchronous-generator-6bvbr", "synchronous-generator-vbr", "synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("tq0SubtransientSeconds", 0.05))
							validator: DoubleValidator { bottom: 0.000001; top: 100000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "tq0SubtransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind); text: "Inertia constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inertiaSeconds", 3.5))
							validator: DoubleValidator { bottom: 0.000001; top: 1e4; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inertiaSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind); text: "Armature resistance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("resistancePu", 0.003))
							validator: DoubleValidator { bottom: 0; top: 100; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "synchronous-generator-transient-stability"; text: "Transient reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "synchronous-generator-transient-stability"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("transientReactancePu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "transientReactancePu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient d-axis reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xdTransientPu", 0.3))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xdTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Transient q-axis reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xqTransientPu", 0.55))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xqTransientPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous d-axis reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xdPu", 1.8))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xdPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "Synchronous q-axis reactance · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("xqPu", 1.7))
							validator: DoubleValidator { bottom: 0.000001; top: 100; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "xqPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "d-axis transient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("td0TransientSeconds", 8.0))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "td0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"; text: "q-axis transient time constant · s"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-synchronous-generator"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("tq0TransientSeconds", 0.4))
							validator: DoubleValidator { bottom: 0.000001; top: 1e5; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "tq0TransientSeconds", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind); text: "Mechanical damping · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["ssn-synchronous-generator", "synchronous-generator-transient-stability"].includes(hostWindow.selectedComponentKind)
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("dampingPu", 1.0))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "dampingPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Primary nominal voltage · V"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("nominalVoltagePrimaryV", hostWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "nominalVoltagePrimaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Secondary nominal voltage · V"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("nominalVoltageSecondaryV", hostWindow.networkConfiguration.nominalVoltageV || 400))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "nominalVoltageSecondaryV", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Rated apparent power · VA"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("ratedPowerVA", 100000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "ratedPowerVA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Turns ratio magnitude"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("ratioAbs", 1))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "ratioAbs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Phase shift · rad (PF/DP; EMT requires 0)"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("phaseShiftRad", 0))
							validator: DoubleValidator { bottom: -6.283185; top: 6.283185; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "phaseShiftRad", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Series resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("resistanceOhm", 0.01))
							validator: DoubleValidator { bottom: 0; top: 1e9; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Leakage inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inductanceH", 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-transformer"; text: "No-load current · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("noLoadCurrentPu", 0.01))
							validator: DoubleValidator { bottom: 0.000001; top: 10; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "noLoadCurrentPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-transformer"; text: "No-load loss · pu"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-transformer"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("noLoadLossPu", 0.001))
							validator: DoubleValidator { bottom: 0.000001; top: 1; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "noLoadLossPu", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); text: "Resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("resistanceOhm", hostWindow.selectedComponentKind === "half-decoupling-line" ? 0.5 : (hostWindow.selectedComponentKind === "ssn-rlc" ? 10 : 0.05)))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); text: "Inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inductanceH", hostWindow.selectedComponentKind === "half-decoupling-line" ? 0.01 : (hostWindow.selectedComponentKind === "ssn-pi-line" ? 0.0001 : (hostWindow.selectedComponentKind === "ssn-rlc" ? 0.05 : 0.1))))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); text: "Capacitance · F"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["pi-line", "ssn-pi-line", "ssn-rlc", "half-decoupling-line"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("capacitanceF", hostWindow.selectedComponentKind === "half-decoupling-line" ? 1e-4 : (hostWindow.selectedComponentKind === "ssn-rlc" ? 15e-6 : 1e-7)))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind); text: "Active power · W"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("activePowerW", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind) ? 10000 : 30000))
							validator: DoubleValidator { bottom: 0; top: 1e12; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "activePowerW", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind); text: "Reactive power · var"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["pq-load", "rx-load", "ssn-induction-motor", "current-source", "controlled-current-source", "ssn-impedance-load", "gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("reactivePowerVar", ["gfl", "ssn-gfl", "ssn-gfl-split", "vsi-average-dq", "vsi-state-space"].includes(hostWindow.selectedComponentKind) ? 5000 : 15000))
							validator: DoubleValidator { bottom: -1e12; top: 1e12; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "reactivePowerVar", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Pole pairs"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("polePairs", 2))
							validator: IntValidator { bottom: 1; top: 100 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "polePairs", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("statorResistanceOhm", 2.0))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "statorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("rotorResistanceOhm", 1.5))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 8 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "rotorResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Stator inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("statorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "statorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("rotorInductanceH", 0.16))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "rotorInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mutual inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("mutualInductanceH", 0.15))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "mutualInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Rotor inertia · kg m²"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("rotorInertiaKgM2", 0.05))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "rotorInertiaKgM2", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"; text: "Mechanical damping · N m s/rad"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-induction-motor"
							Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("mechanicalDampingNmS", 0.00318309886184))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "mechanicalDampingNmS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Filter inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("filterInductanceH", hostWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 100e-6 : 2e-3))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "filterInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Filter capacitance · F"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("filterCapacitanceF", hostWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.5e-3 : 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "filterCapacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Filter resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("filterResistanceOhm", hostWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 2.07e-3 : 0.2))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "filterResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); text: "Coupling resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && ["vsi-state-space", "vsi-voltage-control-vco"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("couplingResistanceOhm", hostWindow.selectedComponentKind === "vsi-voltage-control-vco" ? 10e-6 : 0.2))
							validator: DoubleValidator { bottom: 0.000000001; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "couplingResistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "rx-line" || hostWindow.selectedComponentKind === "resistor" || hostWindow.selectedComponentKind === "series-resistor"); text: "Resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "rx-line" || hostWindow.selectedComponentKind === "resistor" || hostWindow.selectedComponentKind === "series-resistor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("resistanceOhm", (hostWindow.selectedComponentKind === "resistor" || hostWindow.selectedComponentKind === "series-resistor") ? 10 : 0.01))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "rx-line" || hostWindow.selectedComponentKind === "inductor"); text: "Inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "rx-line" || hostWindow.selectedComponentKind === "inductor"); Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inductanceH", hostWindow.selectedComponentKind === "inductor" ? 0.01 : 0.1e-3))
							validator: DoubleValidator { bottom: 0; top: 1000000; decimals: 9 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Unsaturated inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inductanceH", 0.01))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation knee current · A"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("kneeCurrentA", 100))
							validator: DoubleValidator { bottom: 0.000001; top: 1e9; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "kneeCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturation current · A"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("saturationCurrentA", 200))
							validator: DoubleValidator { bottom: 0.000002; top: 1e9; decimals: 6 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "saturationCurrentA", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; text: "Saturated inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "piecewise-linear-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("saturationInductanceH", 0.001))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "saturationInductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-inductor"; text: "SSN inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-inductor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("inductanceH", 0.5))
							validator: DoubleValidator { bottom: 0.000000001; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-capacitor"; text: "SSN capacitance · F"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "ssn-capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("capacitanceF", 10e-6))
							validator: DoubleValidator { bottom: 0.000000001; top: 1; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "capacitor"; text: "Capacitance · F"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "capacitor"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("capacitanceF", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1000; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "capacitanceF", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "shunt"; text: "Conductance · S"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("conductanceS", 1e-6))
							validator: DoubleValidator { bottom: 0; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "conductanceS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "shunt"; text: "Susceptance · S"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						TextField {
							visible: hostWindow.isEmtCanvas() && hostWindow.selectedComponentKind === "shunt"; Layout.fillWidth: true; implicitHeight: 32
							text: String(hostWindow.selectedComponentValue("susceptanceS", 0))
							validator: DoubleValidator { bottom: -1e6; top: 1e6; decimals: 12 }
							onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "susceptanceS", Number(text))
							onAccepted: focus = false
						}
						Label { visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch"); text: "Switch state"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						Switch {
							visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch")
							text: checked ? "Closed" : "Open"
							checked: Boolean(hostWindow.selectedComponentValue("closed", true))
							onToggled: controller.setComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "closed", checked ? 1 : 0)
						}
						Label { visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch"); text: "Open resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
					TextField {
							visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch"); Layout.fillWidth: true; implicitHeight: 32
						text: String(hostWindow.selectedComponentValue("openResistanceOhm", 1e6))
						validator: DoubleValidator { bottom: 0.000001; top: 1e12; decimals: 6 }
						onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "openResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch"); text: "Closed resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
					TextField {
							visible: hostWindow.isEmtCanvas() && (hostWindow.selectedComponentKind === "series-switch" || hostWindow.selectedComponentKind === "switch"); Layout.fillWidth: true; implicitHeight: 32
						text: String(hostWindow.selectedComponentValue("closedResistanceOhm", 1e-3))
						validator: DoubleValidator { bottom: 0.000001; top: 1e12; decimals: 9 }
						onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "closedResistanceOhm", Number(text))
						onAccepted: focus = false
					}
						Label { visible: hostWindow.selectedComponentId !== ""; text: hostWindow.selectedName; color: hostWindow.colorText; font.pixelSize: 12; font.weight: Font.DemiBold }
						Label { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "load"; text: "Active power · " + (controller.templateId === "ieee9-pf" ? "MW" : "kW"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue(controller.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", controller.templateId === "ieee9-pf" ? 10 : hostWindow.networkConfiguration.loadActiveKw))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, controller.templateId === "ieee9-pf" ? "activePowerMw" : "activePowerKw", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "load"; text: "Reactive power · " + (controller.templateId === "ieee9-pf" ? "Mvar" : "kvar"); color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "load"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue(controller.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", controller.templateId === "ieee9-pf" ? 5 : hostWindow.networkConfiguration.loadReactiveKvar))
								validator: DoubleValidator { bottom: 0; top: 100000000; decimals: 4 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, controller.templateId === "ieee9-pf" ? "reactivePowerMvar" : "reactivePowerKvar", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; text: "Resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue("resistanceOhm", hostWindow.networkConfiguration.lineResistance || 0.05))
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; text: "Inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue("inductanceH", 0.1))
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; text: "Capacitance · F"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && hostWindow.selectedComponentKind === "line"; Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue("capacitanceF", 0.1e-6))
								validator: DoubleValidator { bottom: 0; top: 1; decimals: 9 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "capacitanceF", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Resistance · Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue("resistanceOhm", 0))
								validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "resistanceOhm", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: hostWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); text: "Inductance · H"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: hostWindow.selectedComponentId !== "" && ["transformer", "ssn-transformer"].includes(hostWindow.selectedComponentKind); Layout.fillWidth: true
							TextField {
								Layout.fillWidth: true; implicitHeight: 32; horizontalAlignment: TextInput.AlignRight
								text: String(hostWindow.selectedComponentValue("inductanceH", 0.0808))
								validator: DoubleValidator { bottom: 0; top: 1000; decimals: 6 }
								onEditingFinished: hostWindow.applyComponentValue(hostWindow.selectedComponentKind, hostWindow.selectedComponentId, "inductanceH", Number(text))
								onAccepted: focus = false
							}
						}
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Case parameters · used by solver"; color: hostWindow.colorText; font.pixelSize: 11; font.weight: Font.DemiBold; topPadding: 4 }
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Slack source bus"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						ComboBox {
							visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""
							Layout.fillWidth: true
							model: hostWindow.networkConfiguration.buses || []
							textRole: "name"
							currentIndex: {
								var buses = hostWindow.networkConfiguration.buses || []
								for (var i = 0; i < buses.length; i++) if (buses[i].id === hostWindow.networkConfiguration.sourceBus) return i
								return 0
							}
							onActivated: function(index) { controller.setConfigurationString("sourceBus", model[index].id) }
						}
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Source voltage"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(hostWindow.networkConfiguration.sourceVoltageKv === undefined ? 20 : hostWindow.networkConfiguration.sourceVoltageKv); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 1; top: 1000; decimals: 3 }
								onEditingFinished: hostWindow.applyConfigurationValue("sourceVoltageKv", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kV"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Default load active power"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(hostWindow.networkConfiguration.loadActiveKw === undefined ? 100 : hostWindow.networkConfiguration.loadActiveKw); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onEditingFinished: hostWindow.applyConfigurationValue("loadActiveKw", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kW"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Default load reactive power"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(hostWindow.networkConfiguration.loadReactiveKvar === undefined ? 50 : hostWindow.networkConfiguration.loadReactiveKvar); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0; top: 100000; decimals: 3 }
								onEditingFinished: hostWindow.applyConfigurationValue("loadReactiveKvar", Number(text))
								onAccepted: focus = false
							}
							Label { text: "kvar"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						}
						Label { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; text: "Default line resistance"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						RowLayout { visible: controller.templateId === "slack-piline-load" && hostWindow.selectedComponentId === ""; Layout.fillWidth: true
							TextField {
								text: String(hostWindow.networkConfiguration.lineResistance === undefined ? 0.05 : hostWindow.networkConfiguration.lineResistance); Layout.fillWidth: true; implicitHeight: 32
								horizontalAlignment: TextInput.AlignRight
								validator: DoubleValidator { bottom: 0.000001; top: 1000; decimals: 6 }
								onEditingFinished: hostWindow.applyConfigurationValue("lineResistance", Number(text))
								onAccepted: focus = false
							}
							Label { text: "Ω"; color: hostWindow.colorMuted; font.pixelSize: 10 }
						}
						Item { Layout.preferredHeight: 12 }
						}
				}
			}
