import QtQuick
import QtQuick.Controls.Fusion

Item {
	id: contextMenus
	width: 0
	height: 0
	property var hostWindow
	property var controller
	property var actions
	property alias componentContextMenu: componentMenu
	property alias busContextMenu: busMenu
	property alias canvasContextMenu: canvasMenu

	Menu {
		id: componentMenu
		objectName: "componentContextMenu"
		MenuItem {
			text: "Edit properties"
			onTriggered: if (contextMenus.hostWindow.contextComponent) contextMenus.hostWindow.selectComponent(contextMenus.hostWindow.contextComponent)
		}
		MenuItem { text: "Copy"; objectName: "contextCopyComponentAction"; action: contextMenus.actions.copy }
		MenuItem {
			text: "Paste beside component"
			objectName: "contextPasteComponentAction"
			visible: contextMenus.hostWindow.copiedComponentId !== ""
			enabled: contextMenus.hostWindow.contextComponent && contextMenus.hostWindow.contextComponent.emt3
			onTriggered: {
				var block = contextMenus.hostWindow.contextComponent
				contextMenus.hostWindow.pasteCopiedComponentAt(block.x + 0.055, block.y + 0.055)
			}
		}
		MenuItem { text: "Duplicate"; action: contextMenus.actions.duplicate }
		MenuItem { objectName: "contextPowerFlowPQAction"; text: "Set as PQ node"; visible: contextMenus.hostWindow.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.hostWindow.contextComponent.id, "PQ") }
		MenuItem { objectName: "contextPowerFlowPVAction"; text: "Set as PV node"; visible: contextMenus.hostWindow.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.hostWindow.contextComponent.id, "PV") }
		MenuItem { objectName: "contextPowerFlowVDAction"; text: "Set as VD / reference node"; visible: contextMenus.hostWindow.contextComponentCanSetPowerFlowRole(); onTriggered: contextMenus.controller.setComponentPowerFlowRole(contextMenus.hostWindow.contextComponent.id, "VD") }
		MenuItem { objectName: "contextRotateComponentAction"; action: contextMenus.actions.rotate }
		MenuSeparator {}
		MenuItem { objectName: "contextAddLoadStepEventAction"; text: "Add load step event"; visible: contextMenus.hostWindow.contextComponentIsLoad(); onTriggered: contextMenus.hostWindow.addEventForContextComponent("load-step") }
		MenuItem { objectName: "contextAddSetpointEventAction"; text: "Add setpoint change"; visible: contextMenus.hostWindow.contextComponentSupportsEvent("setpoint"); onTriggered: contextMenus.hostWindow.addEventForContextComponent("setpoint") }
		MenuItem { objectName: "contextAddSwitchEventAction"; text: "Add switch event"; visible: contextMenus.hostWindow.contextComponentIsSwitch(); onTriggered: contextMenus.hostWindow.addEventForContextComponent("switch") }
		MenuItem { text: "Show results"; onTriggered: contextMenus.hostWindow.showContextComponentResults() }
		MenuSeparator {}
		MenuItem { objectName: "contextDeleteComponentAction"; action: contextMenus.actions.deleteComponent }
	}

	Menu {
		id: busMenu
		objectName: "busContextMenu"
		MenuItem {
			text: "Edit bus properties"
			onTriggered: contextMenus.hostWindow.selectNode(contextMenus.hostWindow.contextBusId, contextMenus.hostWindow.selectedName)
		}
		MenuItem { text: "Show results"; onTriggered: contextMenus.hostWindow.resultsExpanded = true }
		MenuItem { objectName: "contextDeleteBusAction"; action: contextMenus.actions.deleteBus }
	}

	Menu {
		id: canvasMenu
		objectName: "canvasContextMenu"
		MenuItem {
			objectName: "canvasAddComponentAction"
			text: "Add component at this position…"
			visible: !contextMenus.hostWindow.isGenericCxxExample()
			onTriggered: contextMenus.hostWindow.beginPalettePlacementAtContext()
		}
		MenuItem {
			text: "Add bus"
			visible: !contextMenus.hostWindow.isGenericCxxExample()
			onTriggered: contextMenus.controller.createComponent("bus", contextMenus.hostWindow.contextCanvasPosition.x, contextMenus.hostWindow.contextCanvasPosition.y)
		}
		MenuItem {
			text: "Paste component"
			objectName: "canvasPasteComponentAction"
			enabled: contextMenus.hostWindow.copiedComponentId !== "" && !contextMenus.hostWindow.textEditorHasFocus()
			onTriggered: contextMenus.hostWindow.pasteCopiedComponentAt(contextMenus.hostWindow.contextCanvasPosition.x, contextMenus.hostWindow.contextCanvasPosition.y)
		}
		MenuItem { text: "Show component palette"; onTriggered: contextMenus.hostWindow.leftPanelExpanded = true }
		MenuSeparator {}
		MenuItem { objectName: "canvasAutoLayoutAction"; action: contextMenus.actions.autoLayout }
		MenuItem { action: contextMenus.actions.fitCanvas }
		MenuItem { action: contextMenus.actions.resetZoom }
	}
}
