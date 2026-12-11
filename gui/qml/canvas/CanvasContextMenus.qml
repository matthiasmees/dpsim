import QtQuick
import QtQuick.Controls.Fusion

Item {
	id: contextMenus
	width: 0
	height: 0
	property var controller
	property var applicationWindow
	property var networkCanvas
	property var actions
	property var selectionState
	property var editingState
	property var scheduledEventsState
	property var projectWorkspaceState
	property var plotResultState
	property var settingsPopup
	property bool genericCxxExample: false
	signal eventsPanelRequested()
	function openCanvasContextMenu(mouseArea, x, y) {
		componentMenu.close()
		busMenu.close()
		editingState.contextCanvasPosition = Qt.point(
			(x + networkCanvas.viewOriginX) / Math.max(1, networkCanvas.sceneWidth),
			(y + networkCanvas.viewOriginY) / Math.max(1, networkCanvas.sceneHeight))
		var pointInContent = mouseArea.mapToItem(applicationWindow.contentItem, x, y)
		canvasMenu.parent = applicationWindow.contentItem
		canvasMenu.x = pointInContent.x
		canvasMenu.y = pointInContent.y
		canvasMenu.open()
	}
	property alias componentContextMenu: componentMenu
	property alias busContextMenu: busMenu
	property alias canvasContextMenu: canvasMenu

	function openComponentContextMenu(block, mouseArea, x, y) {
		canvasMenu.close()
		busMenu.close()
		componentMenu.close()
		selectionState.contextComponent = block
		selectionState.selectComponent(block)
		var pointInContent = mouseArea.mapToItem(applicationWindow.contentItem, x, y)
		componentMenu.parent = applicationWindow.contentItem
		componentMenu.x = pointInContent.x
		componentMenu.y = pointInContent.y
		componentMenu.open()
	}
	function openBusContextMenu(busId, busName, mouseArea, x, y) {
		componentMenu.close()
		busMenu.close()
		canvasMenu.close()
		selectionState.contextBusId = busId
		selectionState.selectNode(busId, busName)
		var pointInContent = mouseArea.mapToItem(applicationWindow.contentItem, x, y)
		busMenu.parent = applicationWindow.contentItem
		busMenu.x = pointInContent.x
		busMenu.y = pointInContent.y
		busMenu.open()
	}

	function contextComponentCanSetPowerFlowRole() {
		var component = selectionState.contextComponent
		if (!component) return false
		var kind = String(component.kind || "")
		return kind.indexOf("synchronous-generator") === 0 ||
			kind === "ssn-synchronous-generator" ||
			kind === "ssn-synchronous-generator-full-order" || kind === "ssn-gfm"
	}
	function contextComponentSupportsEvent(type) {
		var component = selectionState.contextComponent
		if (!component || !component.id || !scheduledEventsState) return false
		var targets = scheduledEventsState.eventTargets(type)
		for (var i = 0; i < targets.length; ++i)
			if (targets[i].id === component.id) return true
		return false
	}
	function addEventForContextComponent(type) {
		var component = selectionState.contextComponent
		if (!component) return
		var eventIndex = scheduledEventsState.addEvent(type)
		if (eventIndex < 0) return
		scheduledEventsState.applyEventValue(eventIndex, "target", component.id)
		if (settingsPopup) settingsPopup.close()
		eventsPanelRequested()
	}
	function showContextComponentResults() {
		var component = selectionState.contextComponent
		if (!component) return
		projectWorkspaceState.resultsExpanded = true
		plotResultState.selectGenericSeriesForComponent(component.id)
	}

	Menu {
		id: componentMenu
		objectName: "componentContextMenu"
		MenuItem {
			text: "Edit properties"
			onTriggered: if (contextMenus.selectionState.contextComponent) contextMenus.selectionState.selectComponent(contextMenus.selectionState.contextComponent)
		}
		MenuItem { text: "Copy"; objectName: "contextCopyComponentAction"; action: contextMenus.actions.copy }
		MenuItem {
			text: "Paste beside component"
			objectName: "contextPasteComponentAction"
			visible: contextMenus.selectionState.copiedComponentId !== ""
			enabled: contextMenus.selectionState.contextComponent && contextMenus.selectionState.contextComponent.emt3
			onTriggered: {
				var block = contextMenus.selectionState.contextComponent
				contextMenus.selectionState.pasteCopiedComponentAt(block.x + 0.055, block.y + 0.055)
			}
		}
		MenuItem { text: "Duplicate"; action: contextMenus.actions.duplicate }
		MenuItem { objectName: "contextPowerFlowPQAction"; text: "Set as PQ node"; visible: contextMenus.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.selectionState.contextComponent.id, "PQ") }
		MenuItem { objectName: "contextPowerFlowPVAction"; text: "Set as PV node"; visible: contextMenus.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.selectionState.contextComponent.id, "PV") }
		MenuItem { objectName: "contextPowerFlowVDAction"; text: "Set as VD / reference node"; visible: contextMenus.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.selectionState.contextComponent.id, "VD") }
		MenuItem { objectName: "contextRotateComponentAction"; action: contextMenus.actions.rotate }
		MenuItem {
			objectName: "contextFlipComponentAction"
			text: "Flip left/right"
			checkable: true
			checked: !!(contextMenus.selectionState.contextComponent && contextMenus.selectionState.contextComponent.flipHorizontal)
			enabled: !!contextMenus.selectionState.contextComponent && contextMenus.selectionState.contextComponent.rotationSupported === true
			onTriggered: if (contextMenus.selectionState.contextComponent) contextMenus.controller.flipComponent(contextMenus.selectionState.contextComponent.id)
		}
		MenuSeparator {}
		MenuItem { objectName: "contextAddLoadStepEventAction"; text: "Add load step event"; visible: contextMenus.contextComponentSupportsEvent("load-step"); onTriggered: contextMenus.addEventForContextComponent("load-step") }
		MenuItem { objectName: "contextAddSetpointEventAction"; text: "Add setpoint change"; visible: contextMenus.contextComponentSupportsEvent("setpoint"); onTriggered: contextMenus.addEventForContextComponent("setpoint") }
		MenuItem { objectName: "contextAddSwitchEventAction"; text: "Add switch event"; visible: contextMenus.contextComponentSupportsEvent("switch"); onTriggered: contextMenus.addEventForContextComponent("switch") }
		MenuItem { text: "Show results"; onTriggered: contextMenus.showContextComponentResults() }
		MenuSeparator {}
		MenuItem { objectName: "contextDeleteComponentAction"; action: contextMenus.actions.deleteComponent }
	}

	Menu {
		id: busMenu
		objectName: "busContextMenu"
		MenuItem {
			text: "Edit bus properties"
			onTriggered: contextMenus.selectionState.selectNode(contextMenus.selectionState.selectedBusId, contextMenus.selectionState.selectedName)
		}
		MenuItem { objectName: "contextRotateBusAction"; text: "Rotate 90°"; onTriggered: contextMenus.controller.rotateBus(contextMenus.selectionState.contextBusId) }
		MenuItem {
			objectName: "contextFlipBusAction"
			text: "Flip left/right"
			checkable: true
			checked: {
				var buses = contextMenus.networkCanvas ? contextMenus.networkCanvas.diagramBuses : []
				for (var i = 0; i < buses.length; ++i)
					if (buses[i].id === contextMenus.selectionState.contextBusId) return !!buses[i].flipHorizontal
				return false
			}
			onTriggered: contextMenus.controller.flipBus(contextMenus.selectionState.contextBusId)
		}
		MenuItem { text: "Show results"; onTriggered: contextMenus.projectWorkspaceState.resultsExpanded = true }
		MenuItem { objectName: "contextDeleteBusAction"; action: contextMenus.actions.deleteBus }
	}

	Menu {
		id: canvasMenu
		objectName: "canvasContextMenu"
		MenuItem {
			objectName: "canvasAddComponentAction"
			text: "Add component at this position…"
			visible: !contextMenus.genericCxxExample
			onTriggered: contextMenus.editingState.beginPalettePlacementAtContext()
		}
		MenuItem {
			text: "Add bus"
			visible: !contextMenus.genericCxxExample
			onTriggered: contextMenus.controller.createComponent("bus", contextMenus.editingState.contextCanvasPosition.x, contextMenus.editingState.contextCanvasPosition.y)
		}
		MenuItem {
			text: "Paste component"
			objectName: "canvasPasteComponentAction"
			enabled: contextMenus.selectionState.copiedComponentId !== "" && !contextMenus.selectionState.textEditorHasFocus()
			onTriggered: contextMenus.selectionState.pasteCopiedComponentAt(contextMenus.editingState.contextCanvasPosition.x, contextMenus.editingState.contextCanvasPosition.y)
		}
		MenuItem { text: "Show component palette"; onTriggered: contextMenus.projectWorkspaceState.leftPanelExpanded = true }
		MenuSeparator {}
		MenuItem {
			objectName: "canvasAutoLayoutAction"
			visible: !contextMenus.controller.templateId.startsWith("cpp-") &&
				(contextMenus.controller.templateId !== "emt3-canvas" ||
				 (contextMenus.controller.projectPath.length > 0 &&
				  (contextMenus.controller.configuration.emt3Components || []).length > 0))
			action: contextMenus.actions.autoLayout
		}
		MenuItem { action: contextMenus.actions.fitCanvas }
		MenuItem { action: contextMenus.actions.resetZoom }
	}
}
