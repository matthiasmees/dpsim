import QtQuick
import QtQuick.Effects

Item {
	id: root
	property url source
	property color tint: "#087e70"
	property real symbolRotation: 0

	rotation: symbolRotation

	Image {
		id: artwork
		anchors.fill: parent
		source: root.source
		fillMode: Image.PreserveAspectFit
		smooth: true
		visible: false
	}

	MultiEffect {
		anchors.fill: artwork
		source: artwork
		colorization: 1.0
		colorizationColor: root.tint
	}
}
