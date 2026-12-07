import QtQuick

QtObject {
	property var controller
	property bool genericCxxExample: false
	property bool caseRunnable: {
		var currentTemplateId = controller ? controller.templateId : ""
		var currentConfiguration = controller ? controller.configuration : undefined
		return currentTemplateId.length > 0 &&
			currentConfiguration !== undefined && canRunCase()
	}

	function canRunCase() {
		if (controller.running || controller.simulationPreflighting || controller.previewing || controller.layouting) return false
		return controller.canRunNetworkCase(genericCxxExample)
	}
}
