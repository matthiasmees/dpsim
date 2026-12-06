import QtQuick
import "CanvasModel.js" as CanvasModel

Item {
	id: documentState
	visible: false
	required property var controller
	property var networkConfiguration: controller.configuration

	readonly property var templateById: {
		var templates = controller.templates
		var lookup = Object.create(null)
		for (var i = 0; i < templates.length; i++)
			lookup[templates[i].id] = templates[i]
		return lookup
	}
	readonly property var currentTemplate: templateById[controller.templateId] || null
	readonly property bool genericCxxExample: {
		var entry = currentTemplate
		return !!entry && entry.executionKind === "standalone-cxx"
	}
	readonly property var diagramBusesSnapshot: CanvasModel.diagramBuses(
		controller.templateId, networkConfiguration, genericCxxExample)
	readonly property var busLookupById: {
		var buses = diagramBusesSnapshot
		var lookup = Object.create(null)
		for (var i = 0; i < buses.length; i++) {
			if (lookup[buses[i].id] === undefined)
				lookup[buses[i].id] = buses[i]
		}
		return lookup
	}
	// Keep one component projection per configuration/template so paint, hit
	// testing, selection, and topology editing all observe the same records.
	readonly property var componentBlocksSnapshot: CanvasModel.componentBlocks(
		controller.templateId, networkConfiguration, genericCxxExample,
		busLookupById)
	readonly property bool largeNetworkView: {
		var id = controller.templateId
		var busCount = diagramBusesSnapshot.length
		var config = networkConfiguration
		var topology = config.genericTopology || {}
		var sceneWidth = Number(config.diagramCanvasWidth || topology.canvasWidth || 0)
		var sceneHeight = Number(config.diagramCanvasHeight || topology.canvasHeight || 0)
		return busCount > 32 || sceneWidth > 3200 || sceneHeight > 2400 ||
			(!genericCxxExample && (id === "ieee39" || id === "ieee118"))
	}

	function diagramBuses() {
		return diagramBusesSnapshot
	}
	function findBus(busId) {
		return busLookupById[busId] || null
	}
}
