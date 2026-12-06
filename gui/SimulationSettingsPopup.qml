import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

	Popup {
		property var applicationWindow
		property var controller
		property color panelColor
		property color lineColor
		property color textColor
		property color mutedColor
		property bool iecSymbolStyle: false
		signal settingsVisibilityChanged(bool visible)
		id: settingsPopup
		objectName: "settingsPopup"
		parent: applicationWindow.contentItem
		x: Math.max(12, applicationWindow.width - width - 16)
		y: 68
		width: Math.min(430, applicationWindow.width - 24)
		height: Math.min(520, applicationWindow.height - 100)
		padding: 16
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: settingsPopup.panelColor; border.color: settingsPopup.lineColor; radius: 8 }
		onOpened: settingsVisibilityChanged(true)
		onClosed: settingsVisibilityChanged(false)
		ColumnLayout {
			anchors.fill: parent; spacing: 10
			RowLayout { Label { text: "Simulation & canvas settings"; color: settingsPopup.textColor; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: settingsPopup.close() } }
			Label { Layout.fillWidth: true; text: "Time step and duration are always available beside Run and Stop. Solver choice is determined by the simulation domain and model."; color: settingsPopup.mutedColor; wrapMode: Text.WordWrap }
			Label { text: "Canvas label size · " + Math.round(controller.canvasFontScale * 100) + "%"; color: settingsPopup.textColor }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: controller.canvasFontScale; onMoved: controller.setCanvasFontScale(value) }
			Label { text: "Component size · " + Math.round(controller.blockSizeScale * 100) + "%"; color: settingsPopup.textColor }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: controller.blockSizeScale; onMoved: controller.setBlockSizeScale(value) }
			RowLayout { Label { text: "Appearance"; color: settingsPopup.textColor } ComboBox { model: ["System", "Light", "Dark"]; currentIndex: model.indexOf(controller.theme); onActivated: controller.theme = currentText } }
			RowLayout {
				Label { text: "Canvas symbols"; color: settingsPopup.textColor }
				ComboBox {
					model: ["Rectangle blocks", "IEC teaching symbols"]
					currentIndex: settingsPopup.iecSymbolStyle ? 1 : 0
					onActivated: controller.setSymbolStyle(currentIndex === 1 ? "IEC" : "Rectangle")
				}
			}
			Item { Layout.fillHeight: true }
			Button { text: "Reset canvas sizes"; onClicked: { controller.setCanvasFontScale(1.0); controller.setBlockSizeScale(1.0) } }
		}
	}
