import QtQuick
import QtQuick.Layouts

ColumnLayout {
	id: emtCanvasProperties
	property var controller
	property var selectionState
	property var propertiesState
	property var networkConfiguration: ({})
	property color mutedColor
	Layout.fillWidth: true
	spacing: 0

	EmtCanvasSourceProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		networkConfiguration: emtCanvasProperties.networkConfiguration
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}

	EmtSynchronousGeneratorProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}

	EmtTransformerProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		networkConfiguration: emtCanvasProperties.networkConfiguration
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}

	EmtBranchAndLoadProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}

	EmtConverterProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}

	EmtPassiveComponentProperties {
		controller: emtCanvasProperties.controller
		selectionState: emtCanvasProperties.selectionState
		propertiesState: emtCanvasProperties.propertiesState
		mutedColor: emtCanvasProperties.mutedColor
		Layout.fillWidth: true
	}
}
