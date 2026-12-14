import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import QtQuick.Dialogs
import DPsim.Gui

Window {
	id: plotWorkspaceWindow
	required property var controller
	required property var plotState
	required property var plotResultState
	required property color windowColor
	required property color canvasColor
	required property color lineColor
	required property color textColor
	required property color mutedColor
	required property color panelColor
	required property color warningColor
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
	color: windowColor
	onClosing: function(close) {
		if (controller.plotWorkspaceCsvExporting ||
			controller.plotWorkspaceImageExporting)
			close.accepted = false
		else
			plotState.workspaceVisible = false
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
				color: plotWorkspaceWindow.textColor
				font.pixelSize: 18
				font.weight: Font.DemiBold
			}
			Item {
				Layout.fillWidth: true
			}
			Label {
				text: "Rows"
				color: plotWorkspaceWindow.mutedColor
			}
			SpinBox {
				from: 1
				to: 6
				value: plotState.rows
				onValueModified: plotState.rows = value
			}
			Label {
				text: "Columns"
				color: plotWorkspaceWindow.mutedColor
			}
			SpinBox {
				from: 1
				to: 6
				value: plotState.columns
				onValueModified: plotState.columns = value
			}
			TextField {
				Layout.preferredWidth: 130
				placeholderText: "Layout name"
				text: plotState.layoutName
				onTextEdited: plotState.layoutName = text
			}
			Button {
				text: "Save layout"
				enabled: plotState.layoutName.trim().length > 0
				onClicked: plotState.saveCurrentPlotWorkspaceLayout()
			}
			ComboBox {
				Layout.preferredWidth: 145
				model: plotState.savedLayouts
				currentIndex: plotState.savedLayouts.indexOf(plotState.selectedLayout)
				onActivated: plotState.selectedLayout = currentText
			}
			Button {
				text: "Load"
				enabled: plotState.selectedLayout.length > 0
				onClicked: plotState.loadSelectedPlotWorkspaceLayout()
			}
			Button {
				text: "Delete"
				enabled: plotState.selectedLayout.length > 0
				onClicked: plotState.removeSelectedPlotWorkspaceLayout()
			}
			Button {
				text: "Export…"
				enabled: plotState.workspaceRunAssets().length > 0 ||
					(!!plotResultState &&
						plotResultState.genericSeriesList().length > 0)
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
			text: plotState.workspaceRunAssets().length > 1 ? "Choose a signal for each subplot; select another run to compare it as an overlay. The newest 10 runs are retained." : "Choose a signal for each subplot. Run another case to add run comparisons; the newest 10 runs are retained."
			color: plotWorkspaceWindow.mutedColor
			wrapMode: Text.WordWrap
		}
		CheckBox {
			text: "Synchronize X axes"
			checked: plotState.syncX
			onToggled: plotState.syncX = checked
		}
		GridLayout {
			id: plotWorkspaceGrid
			Layout.fillWidth: true
			Layout.fillHeight: true
			columns: plotState.columns
			rowSpacing: 10
			columnSpacing: 10
			Repeater {
				model: plotState.rows * plotState.columns
				delegate: PlotWorkspaceTile {
					plotState: plotWorkspaceWindow.plotState
					canvasColor: plotWorkspaceWindow.canvasColor
					lineColor: plotWorkspaceWindow.lineColor
					textColor: plotWorkspaceWindow.textColor
					mutedColor: plotWorkspaceWindow.mutedColor
					warningColor: plotWorkspaceWindow.warningColor
					panelColor: plotWorkspaceWindow.panelColor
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
			plotState.exportWorkspace(path);
		}
	}
	Connections {
		target: plotWorkspaceWindow.plotState
		function onWorkspaceImageExportRequested(imagePath, targetPath) {
			plotWorkspaceWindow.grabWorkspaceImage(function(result) {
				if (!result.saveToFile(imagePath)) {
					controller.removeTemporaryPlotWorkspaceImage(imagePath)
					controller.appendLog(
						"Could not render the Plot Workspace export image.")
					return
				}
			if (!controller.exportPlotWorkspaceImageAsync(imagePath, targetPath))
				controller.removeTemporaryPlotWorkspaceImage(imagePath)
			})
		}
	}
}
