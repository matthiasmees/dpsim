import QtQuick

QtObject {
	property var controller
	readonly property bool dark: controller.theme === "Dark" ||
		(controller.theme === "System" && Qt.styleHints.colorScheme === Qt.Dark)

	readonly property color colorWindow: dark ? "#10151d" : "#e5e3de"
	readonly property color colorPanel: dark ? "#171e28" : "#efeee9"
	readonly property color colorRaised: dark ? "#202a36" : "#e7e5df"
	readonly property color colorCanvas: dark ? "#111923" : "#f2f1ec"
	readonly property color colorLine: dark ? "#2b3745" : "#d0cec6"
	readonly property color colorText: dark ? "#e7edf4" : "#252b32"
	readonly property color colorMuted: dark ? "#92a0af" : "#626b74"
	readonly property color colorAccent: dark ? "#54c8b0" : "#087e70"
	readonly property color colorAccentSoft: dark ? "#1b403e" : "#dff2ed"
	readonly property color colorBlue: dark ? "#7eb8ff" : "#286bb4"
	readonly property color colorWarning: dark ? "#e8bd69" : "#98701d"
	readonly property color colorError: dark ? "#ff7777" : "#a32127"
	readonly property color colorInput: dark ? "#111923" : "#f4f3ee"
}
