import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Window {
	id: networkLibraryWindow
	objectName: "networkLibraryWindow"
	title: "DPsim · Network Library"
	visible: false
	width: Math.min(1120, Screen.width)
	height: Math.min(760, Screen.height)
	minimumWidth: Math.min(780, Screen.width)
	minimumHeight: Math.min(520, Screen.height)
	transientParent: applicationWindow
	modality: Qt.NonModal
	color: windowColor

	required property var applicationWindow
	property var controller
	property color windowColor
	property color textColor
	property color mutedColor
	property color lineColor
	property color panelColor
	property color accentColor
	property string networkLibraryCategory: "Examples"
	property string networkLibrarySearch: ""
	property string networkLibraryModeFilter: "Any mode"
	property var networkLibraryModel: []

	signal openEntryRequested(var entry)
	signal openProjectRequested()
	signal importCimRequested()

	function refreshNetworkLibrary() {
		networkLibraryModel = controller.networkLibraryEntries()
	}
	function filteredNetworkLibraryEntries() {
		var items = networkLibraryModel || [], result = [], needle = networkLibrarySearch.trim().toLowerCase()
		for (var i = 0; i < items.length; i++) {
			var entry = items[i]
			if (entry.category !== networkLibraryCategory) continue
			if (needle && String(entry.name + " " + entry.description).toLowerCase().indexOf(needle) < 0) continue
			if (networkLibraryModeFilter !== "Any mode" && (entry.availableModes || []).indexOf(networkLibraryModeFilter) < 0) continue
			result.push(entry)
		}
		return result
	}

	onVisibleChanged: if (visible) refreshNetworkLibrary()

	ColumnLayout {
		anchors.fill: parent
		anchors.margins: 16
		spacing: 12
		RowLayout {
			Layout.fillWidth: true
			ColumnLayout {
				spacing: 2
				Label { text: "Network Library"; color: textColor; font.pixelSize: 21; font.weight: Font.DemiBold }
				Label { text: "Reference cases, saved projects, and imported CGMES networks"; color: mutedColor; font.pixelSize: 11 }
			}
			Item { Layout.fillWidth: true }
			TextField {
				objectName: "networkLibrarySearch"
				Layout.preferredWidth: 250
				placeholderText: "Search networks"
				text: networkLibraryWindow.networkLibrarySearch
				onTextEdited: networkLibraryWindow.networkLibrarySearch = text
			}
			ComboBox {
				objectName: "networkLibraryModeFilter"
				model: ["Any mode", "PF", "DP", "EMT"]
				currentIndex: model.indexOf(networkLibraryWindow.networkLibraryModeFilter)
				onActivated: networkLibraryWindow.networkLibraryModeFilter = currentText
			}
		}
		RowLayout {
			Layout.fillWidth: true
			Layout.fillHeight: true
			spacing: 14
			ColumnLayout {
				Layout.preferredWidth: 190
				Layout.fillHeight: true
				spacing: 6
				Repeater {
				model: ["Examples", "CIM Test Archives", "My Networks", "Imported Networks"]
					delegate: Button {
						Layout.fillWidth: true
						implicitHeight: 40
						text: modelData
						highlighted: networkLibraryWindow.networkLibraryCategory === modelData
						onClicked: networkLibraryWindow.networkLibraryCategory = modelData
					}
				}
				Item { Layout.fillHeight: true }
				Button { text: "Open project…"; Layout.fillWidth: true; onClicked: networkLibraryWindow.openProjectRequested() }
				Button { text: "Import CGMES…"; Layout.fillWidth: true; onClicked: networkLibraryWindow.importCimRequested() }
			}
			Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: lineColor }
			ColumnLayout {
				Layout.fillWidth: true
				Layout.fillHeight: true
				spacing: 8
				Label {
					Layout.fillWidth: true
					color: mutedColor
					wrapMode: Text.WordWrap
					text: networkLibraryWindow.networkLibraryCategory === "Examples" ? "Built-in reference and starter networks" : (networkLibraryWindow.networkLibraryCategory === "CIM Test Archives" ? "ENTSO-E CGMES test cases. Open an archive to import its profiles; validation status is tracked separately." : (networkLibraryWindow.networkLibraryCategory === "My Networks" ? "Saved .sim projects opened or created on this computer" : "Networks imported from CGMES profiles"))
				}
				Label {
					visible: networkLibraryWindow.filteredNetworkLibraryEntries().length === 0
					Layout.fillWidth: true
					Layout.fillHeight: true
					horizontalAlignment: Text.AlignHCenter
					verticalAlignment: Text.AlignVCenter
					text: networkLibraryWindow.networkLibrarySearch.length ? "No networks match this search." : (networkLibraryWindow.networkLibraryCategory === "Examples" ? "No example networks are available." : (networkLibraryWindow.networkLibraryCategory === "CIM Test Archives" ? "No ENTSO-E CIM test archives are available." : "Saved networks will appear here after you save or open a .sim project."))
					color: mutedColor
					wrapMode: Text.WordWrap
				}
				ListView {
					objectName: "networkLibraryList"
					Layout.fillWidth: true
					Layout.fillHeight: true
					spacing: 9
					clip: true
					visible: networkLibraryWindow.filteredNetworkLibraryEntries().length > 0
					model: networkLibraryWindow.filteredNetworkLibraryEntries()
					ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
					delegate: Rectangle {
						objectName: "networkLibraryEntry_" + modelData.category.replace(/[^A-Za-z0-9]/g, "") + "_" + index
						width: ListView.view.width
						height: 132
						radius: 8
						color: panelColor
						border.color: lineColor
						RowLayout {
							anchors.fill: parent
							anchors.margins: 10
							spacing: 12
							Canvas {
								objectName: "networkLibraryPreview_" + index
								Layout.preferredWidth: 150
								Layout.fillHeight: true
								property var networkEntry: modelData
								onPaint: {
									var ctx = getContext("2d")
									var buses = networkEntry.previewBuses || []
									var lines = (networkEntry.previewLines || []).concat(networkEntry.previewTransformers || [])
									ctx.clearRect(0, 0, width, height)
									ctx.strokeStyle = lineColor
									ctx.lineWidth = 1.5

									var positions = []
									var positionsById = Object.create(null)
									for (var busIndex = 0; busIndex < buses.length; busIndex++) {
										var bus = buses[busIndex]
										var x = Number(bus.x)
										var y = Number(bus.y)
										if (!isFinite(x) || !isFinite(y) || x < 0 || x > 1 || y < 0 || y > 1)
											continue
										var point = {
											id: String(bus.id || ""),
											x: 9 + x * (width - 18),
											y: 9 + y * (height - 18)
										}
										positions.push(point)
										if (point.id)
											positionsById[point.id] = point
									}
									if (buses.length > 0 && positions.length !== buses.length) {
										ctx.fillStyle = mutedColor
										ctx.font = "10px sans-serif"
										ctx.textAlign = "center"
										ctx.textBaseline = "middle"
										ctx.fillText("Topology preview unavailable", width / 2, height / 2)
										return
									}

									var renderedEdges = 0
									for (var edgeIndex = 0; edgeIndex < lines.length; edgeIndex++) {
										var edge = lines[edgeIndex]
										if (edge.path && edge.path.length > 1) {
											var firstPoint = edge.path[0]
											var firstX = Number(firstPoint.x)
											var firstY = Number(firstPoint.y)
											if (!isFinite(firstX) || !isFinite(firstY) || firstX < 0 || firstX > 1 || firstY < 0 || firstY > 1)
												continue
											ctx.beginPath()
											ctx.moveTo(9 + firstX * (width - 18), 9 + firstY * (height - 18))
											var validPath = true
											for (var pathIndex = 1; pathIndex < edge.path.length; pathIndex++) {
												var pathPoint = edge.path[pathIndex]
												var pathX = Number(pathPoint.x)
												var pathY = Number(pathPoint.y)
												if (!isFinite(pathX) || !isFinite(pathY) || pathX < 0 || pathX > 1 || pathY < 0 || pathY > 1) {
													validPath = false
													break
												}
												ctx.lineTo(9 + pathX * (width - 18), 9 + pathY * (height - 18))
												}
											if (validPath) {
												ctx.stroke()
												++renderedEdges
											}
											continue
										}
										var connections = edge.connections || []
										var from = String(edge.from || connections[0] || "")
										var to = String(edge.to || connections[1] || "")
										var fromPosition = positionsById[from]
										var toPosition = positionsById[to]
										if (!fromPosition || !toPosition) continue
										ctx.beginPath()
										ctx.moveTo(fromPosition.x, fromPosition.y)
										ctx.lineTo(toPosition.x, toPosition.y)
										ctx.stroke()
										++renderedEdges
									}

									ctx.fillStyle = accentColor
									for (var pointIndex = 0; pointIndex < positions.length; pointIndex++) {
										var position = positions[pointIndex]
										ctx.beginPath()
										ctx.arc(position.x, position.y, buses.length > 60 ? 2 : 3.2, 0, 2 * Math.PI)
										ctx.fill()
									}
									if (buses.length === 0 && renderedEdges === 0) {
										ctx.fillStyle = mutedColor
										ctx.font = "10px sans-serif"
										ctx.textAlign = "center"
										ctx.textBaseline = "middle"
										ctx.fillText("Topology preview unavailable", width / 2, height / 2)
									}
								}
								Component.onCompleted: requestPaint()
								onWidthChanged: requestPaint()
								onHeightChanged: requestPaint()
								Connections {
									target: networkLibraryWindow
									function onNetworkLibraryModelChanged() { parent.requestPaint() }
									function onLineColorChanged() { parent.requestPaint() }
									function onAccentColorChanged() { parent.requestPaint() }
								}
							}
							ColumnLayout {
								Layout.fillWidth: true
								Layout.fillHeight: true
								spacing: 5
								RowLayout { Layout.fillWidth: true; Label { Layout.fillWidth: true; text: modelData.name; color: textColor; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight } Label { text: modelData.category === "Examples" ? "EXAMPLE" : (modelData.category === "CIM Test Archives" ? "TEST ARCHIVE" : (modelData.category === "Imported Networks" ? "IMPORTED" : "SAVED")); color: accentColor; font.pixelSize: 9; font.weight: Font.Bold } }
								Label { Layout.fillWidth: true; text: modelData.description || ""; color: mutedColor; font.pixelSize: 10; elide: Text.ElideMiddle }
								Label { Layout.fillWidth: true; text: modelData.isCimTestArchive ? "Separate CGMES profile archive · import fixture" : (modelData.isCimDemo ? modelData.busCount + " buses · " + (modelData.cimDemoId === "ieee9" ? "benchmark" : "built-in CIM demo") + " · available: " + (modelData.availableModes || []).join(" / ") : modelData.busCount + " buses · " + modelData.componentCount + " components · available: " + (modelData.availableModes || []).join(" / ")); color: textColor; font.pixelSize: 10; elide: Text.ElideRight }
								Label { Layout.fillWidth: true; text: "Validated: " + ((modelData.validatedModes || []).length ? modelData.validatedModes.join(" / ") : "—") + "   Last status: " + (modelData.validationStatus || "Not run"); color: mutedColor; font.pixelSize: 10; elide: Text.ElideRight }
							}
							Button { text: modelData.isCimTestArchive ? "Import" : "Open"; enabled: !modelData.current; highlighted: !modelData.current; onClicked: networkLibraryWindow.openEntryRequested(modelData) }
						}
					}
				}
			}
		}
		RowLayout {
			Layout.fillWidth: true
			Label { Layout.fillWidth: true; text: "Saved projects are indexed locally from .sim files you open or save. Imported networks remain editable and can be saved as portable .sim projects."; color: mutedColor; font.pixelSize: 10; wrapMode: Text.WordWrap }
			Button { text: "Close"; onClicked: networkLibraryWindow.hide() }
		}
	}
}
