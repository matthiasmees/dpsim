import QtQuick
import QtQuick.Controls.Fusion

Rectangle {
	property bool loading: false
	property string message: ""
	property color overlayColor: "#b810151d"
	property color textColor: "white"
	property color mutedColor: "#b8c2d0"

	anchors.fill: parent
	z: 1000
	visible: loading
	color: overlayColor

	Column {
		anchors.centerIn: parent
		spacing: 12
		BusyIndicator {
			anchors.horizontalCenter: parent.horizontalCenter
			running: loading
			width: 48
		height: 48
		}
		Label {
			text: message
			color: textColor
			font.pixelSize: 16
			font.weight: Font.DemiBold
		}
		Label {
			anchors.horizontalCenter: parent.horizontalCenter
			text: "Preparing the document"
			color: mutedColor
			font.pixelSize: 12
		}
	}
}
