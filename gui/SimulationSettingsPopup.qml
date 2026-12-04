import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

	Popup {
		property var hostWindow
		property var controller
		id: settingsPopup
		objectName: "settingsPopup"
		parent: hostWindow.contentItem
		x: Math.max(12, hostWindow.width - width - 16)
		y: 68
		width: Math.min(430, hostWindow.width - 24)
		height: Math.min(520, hostWindow.height - 100)
		padding: 16
		modal: false
		focus: true
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle { color: hostWindow.colorPanel; border.color: hostWindow.colorLine; radius: 8 }
		onOpened: hostWindow.settingsPanelOpen = true
		onClosed: hostWindow.settingsPanelOpen = false
		ColumnLayout {
			anchors.fill: parent; spacing: 10
			RowLayout { Label { text: "Simulation & canvas settings"; color: hostWindow.colorText; font.pixelSize: 18; font.weight: Font.DemiBold } Item { Layout.fillWidth: true } Button { text: "Close"; onClicked: settingsPopup.close() } }
			Label { Layout.fillWidth: true; text: "Time step and duration are always available beside Run and Stop. Solver choice is determined by the simulation domain and model."; color: hostWindow.colorMuted; wrapMode: Text.WordWrap }
			Label { text: "Canvas label size · " + Math.round(controller.canvasFontScale * 100) + "%"; color: hostWindow.colorText }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: controller.canvasFontScale; onMoved: controller.setCanvasFontScale(value) }
			Label { text: "Component size · " + Math.round(controller.blockSizeScale * 100) + "%"; color: hostWindow.colorText }
			Slider { Layout.fillWidth: true; from: 0.75; to: 1.5; value: controller.blockSizeScale; onMoved: controller.setBlockSizeScale(value) }
			RowLayout { Label { text: "Appearance"; color: hostWindow.colorText } ComboBox { model: ["System", "Light", "Dark"]; currentIndex: model.indexOf(controller.theme); onActivated: controller.theme = currentText } }
			RowLayout {
				Label { text: "Canvas symbols"; color: hostWindow.colorText }
				ComboBox {
					model: ["Rectangle blocks", "IEC teaching symbols"]
					currentIndex: hostWindow.isIecSymbolStyle() ? 1 : 0
					onActivated: controller.setSymbolStyle(currentIndex === 1 ? "IEC" : "Rectangle")
				}
			}
			Item { Layout.fillHeight: true }
			Button { text: "Reset canvas sizes"; onClicked: { controller.setCanvasFontScale(1.0); controller.setBlockSizeScale(1.0) } }
		}
	}
