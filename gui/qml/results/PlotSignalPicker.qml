import QtQuick
import QtQuick.Controls.Fusion

ComboBox {
	id: picker
	property var plotState
	property string pickerScope: ""
	property var pickerModel: []
	property int signalIndex: -1
	property bool retainSelectionInternally: false
	property int retainedSignalIndex: -1
	property string selectedSignalText: ""
	property string placeholderText: "Select signal…"
	readonly property int selectedSignalIndex: retainSelectionInternally ? retainedSignalIndex : signalIndex
	function selectedPickerLabel() {
		for (var i = 0; i < pickerModel.length; i++) {
			var item = pickerModel[i]
			if (item.kind === "signal" && Number(item.signalIndex) === selectedSignalIndex)
				return item.label + (item.unit ? " (" + item.unit + ")" : "")
		}
		return ""
	}
	signal signalChosen(int index)

	model: pickerModel
	textRole: "label"
	enabled: pickerModel.length > 0
	currentIndex: plotState ? plotState.signalPickerIndex(model, selectedSignalIndex) : -1
	displayText: selectedSignalIndex >= 0
		? (selectedSignalText.length ? selectedSignalText : selectedPickerLabel())
		: placeholderText

	popup: Popup {
		y: picker.height - 1
		width: picker.width
		padding: 1
		implicitHeight: Math.min(signalList.implicitHeight + 2, 420)
		closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
		background: Rectangle {
			color: "#151b26"
			border.color: "#3a4658"
			radius: 3
		}
		contentItem: ListView {
			id: signalList
			clip: true
			implicitHeight: contentHeight
			model: picker.model
			ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
			delegate: ItemDelegate {
				required property var modelData
				required property int index
				width: signalList.width
				height: modelData.kind === "category" ? 32 : 30
				leftPadding: modelData.kind === "category" ? 10 : 24
				text: modelData.kind === "category"
					? (modelData.expanded ? "▾  " : "▸  ") + modelData.label + "  (" + modelData.count + ")"
					: modelData.label + (modelData.unit ? " (" + modelData.unit + ")" : "")
				font.pixelSize: modelData.kind === "category" ? 11 : 10
				font.bold: modelData.kind === "category"
				highlighted: modelData.kind === "signal" &&
					Number(modelData.signalIndex) === picker.selectedSignalIndex
				onClicked: {
					if (modelData.kind === "category") {
						picker.plotState.toggleSignalCategory(picker.pickerScope, modelData.label)
						return
					}
					if (modelData.kind !== "signal") return
					if (picker.retainSelectionInternally)
						picker.retainedSignalIndex = Number(modelData.signalIndex)
					picker.signalChosen(Number(modelData.signalIndex))
					picker.popup.close()
				}
			}
		}
	}
}
