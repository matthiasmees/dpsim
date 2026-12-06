import QtQuick

QtObject {
	property var controller
	property bool genericCxxExample: false

	function canRunCase() {
		if (controller.running || controller.simulationPreflighting || controller.previewing || controller.layouting) return false
		return controller.canRunNetworkCase(genericCxxExample)
	}
}
