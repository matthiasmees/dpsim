import QtQuick

Item {
	id: root
	property string source
	property color tint: "#087e70"
	property real symbolRotation: 0

	rotation: symbolRotation

	Image {
		anchors.fill: parent
		source: root.source === "" ? "" : "image://dpsim-symbols/" + root.source + "?tint=" + encodeURIComponent(root.tint.toString())
		fillMode: Image.PreserveAspectFit
		smooth: true
	}
}
