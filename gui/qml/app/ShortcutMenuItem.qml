import QtQuick
import QtQuick.Controls

MenuItem {
	id: root

	property string shortcutText: ""
	property color textColor: "white"
	property color shortcutColor: "#a5b2c2"
	property int shortcutColumnWidth: 84
	property int shortcutRightMargin: 10
	property int labelRightMargin: 12

	contentItem: Item {
		implicitWidth: label.implicitWidth + root.shortcutColumnWidth +
			root.shortcutRightMargin + root.labelRightMargin
		implicitHeight: Math.max(label.implicitHeight, shortcut.implicitHeight)

		Label {
			id: label
			anchors.left: parent.left
			anchors.right: shortcut.left
			anchors.rightMargin: root.labelRightMargin
			anchors.verticalCenter: parent.verticalCenter
			text: root.text
			color: root.highlighted ? "white" : root.textColor
			font: root.font
			elide: Text.ElideRight
		}

		Label {
			id: shortcut
			anchors.right: parent.right
			anchors.rightMargin: root.shortcutRightMargin
			anchors.verticalCenter: parent.verticalCenter
			width: root.shortcutColumnWidth
			text: root.shortcutText
			color: root.highlighted ? "white" : root.shortcutColor
			font: root.font
			horizontalAlignment: Text.AlignRight
		}
	}
}
