import QtQuick
import QtQuick.Controls.Fusion

Item {
	id: actionSet
	visible: false
	width: 0
	height: 0
	property var controller
	property var networkConfiguration: ({})
	property var selectionState
	property var editingState
	property var documentActionState
	property var projectDialogView
	property var networkLibraryWindow
	property var componentSearchField
	property var connectionState
	property var viewportState
	property bool emtCanvas: false
	property bool genericCxxExample: false
	property bool autoLayoutIsFreshCimImport: controller &&
		controller.templateId === "cim-import" &&
		controller.projectPath.length === 0 &&
		!networkConfiguration.demoName &&
		Object.keys(networkConfiguration.diagramPositions || {}).length === 0
	property string primaryShortcutModifier: "Ctrl+"

	property alias saveProjectAction: saveAction
	property alias openProjectAction: openAction
	property alias networkLibraryAction: networkLibraryActionItem
	property alias undoAction: undoActionItem
	property alias redoAction: redoActionItem
	property alias findComponentAction: findAction
	property alias copyComponentAction: copyAction
	property alias pasteComponentAction: pasteAction
	property alias duplicateComponentAction: duplicateAction
	property alias rotateComponentAction: rotateAction
	property alias deleteSelectedComponentAction: deleteComponentAction
	property alias deleteSelectedBusAction: deleteBusAction
	property alias autoLayoutAction: autoLayoutActionItem
	property alias fitCanvasAction: fitCanvasActionItem
	property alias resetCanvasZoomAction: resetZoomAction
	property alias zoomCanvasInAction: zoomInAction
	property alias zoomCanvasOutAction: zoomOutAction

	property alias saveShortcutHint: saveShortcutHintItem
	property alias openShortcutHint: openShortcutHintItem
	property alias networkLibraryShortcutHint: networkLibraryShortcutHintItem
	property alias undoShortcutHint: undoShortcutHintItem
	property alias redoShortcutHint: redoShortcutHintItem
	property alias findShortcutHint: findShortcutHintItem
	property alias copyShortcutHint: copyShortcutHintItem
	property alias pasteShortcutHint: pasteShortcutHintItem
	property alias duplicateShortcutHint: duplicateShortcutHintItem
	property alias rotateShortcutHint: rotateShortcutHintItem
	property alias deleteComponentShortcutHint: deleteComponentShortcutHintItem
	property alias deleteBusShortcutHint: deleteBusShortcutHintItem
	property alias fitCanvasShortcutHint: fitCanvasShortcutHintItem
	property alias resetCanvasZoomShortcutHint: resetCanvasZoomShortcutHintItem
	property alias zoomCanvasInShortcutHint: zoomCanvasInShortcutHintItem
	property alias zoomCanvasOutShortcutHint: zoomCanvasOutShortcutHintItem

	Action {
		id: saveAction
		text: "Save"
		shortcut: StandardKey.Save
		onTriggered: actionSet.documentActionState.saveAndContinue()
	}
	Action {
		id: openAction
		text: "Open…"
		shortcut: StandardKey.Open
		onTriggered: actionSet.projectDialogView.openCaseDialog.open()
	}
	Action {
		id: networkLibraryActionItem
		text: "Network Library…"
		shortcut: actionSet.primaryShortcutModifier + "Shift+L"
		onTriggered: {
			if (!actionSet.networkLibraryWindow) return
			actionSet.networkLibraryWindow.show()
			actionSet.networkLibraryWindow.raise()
			actionSet.networkLibraryWindow.requestActivate()
		}
	}
	Action {
		id: undoActionItem
		text: "Undo"
		shortcut: StandardKey.Undo
		enabled: actionSet.controller.canUndo && !actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.controller.undo()
	}
	Action {
		id: redoActionItem
		text: "Redo"
		shortcut: StandardKey.Redo
		enabled: actionSet.controller.canRedo && !actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.controller.redo()
	}
	Action {
		id: findAction
		shortcut: StandardKey.Find
		onTriggered: {
			actionSet.componentSearchField.forceActiveFocus()
			actionSet.componentSearchField.selectAll()
		}
	}
	Action {
		id: copyAction
		text: "Copy component"
		shortcut: StandardKey.Copy
		enabled: actionSet.selectionState.canCopySelectedComponent()
		onTriggered: actionSet.selectionState.copySelectedComponent()
	}
	Action {
		id: pasteAction
		text: "Paste component"
		shortcut: StandardKey.Paste
		enabled: actionSet.selectionState.copiedComponentId !== "" &&
			!actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.selectionState.pasteCopiedComponentAtViewCenter()
	}
	Action {
		id: duplicateAction
		text: "Duplicate component"
		shortcut: actionSet.primaryShortcutModifier + "D"
		enabled: !!actionSet.selectionState.selectedComponentBlock() &&
			actionSet.selectionState.selectedComponentBlock().emt3 &&
			!actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.selectionState.duplicateSelectedComponent()
	}
	Action {
		id: rotateAction
		text: "Rotate 90°"
		shortcut: "R"
		enabled: actionSet.selectionState.canRotateSelectedComponent()
		onTriggered: actionSet.selectionState.rotateSelectedComponent()
	}
	Action {
		id: deleteComponentAction
		objectName: "deleteSelectedComponentAction"
		text: "Remove component"
		shortcut: StandardKey.Delete
		enabled: actionSet.selectionState.canDeleteSelectedComponent()
		onTriggered: actionSet.selectionState.deleteSelectedComponent()
	}
	Action {
		id: deleteBusAction
		text: "Remove bus"
		shortcut: StandardKey.Delete
		enabled: actionSet.selectionState.canDeleteSelectedBus()
		onTriggered: actionSet.selectionState.deleteSelectedBus()
	}
	Action {
		id: autoLayoutActionItem
		text: "Auto layout"
		enabled: !actionSet.controller.layouting &&
			(!actionSet.controller.running || !actionSet.genericCxxExample)
		onTriggered: {
			if (actionSet.autoLayoutIsFreshCimImport)
				actionSet.editingState.performAutoLayout()
			else
				actionSet.controller.restoreAuthoredLayout()
		}
	}
	Action {
		id: fitCanvasActionItem
		text: "Fit to view"
		shortcut: "F"
		enabled: !actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.viewportState.fitCanvasView()
	}
	Action {
		id: resetZoomAction
		text: "Reset zoom"
		shortcut: actionSet.primaryShortcutModifier + "0"
		enabled: !actionSet.selectionState.textEditorHasFocus()
		onTriggered: {
			actionSet.viewportState.resetCanvasZoom()
		}
	}
	Action {
		id: zoomInAction
		text: "Zoom in"
		shortcut: StandardKey.ZoomIn
		enabled: !actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.viewportState.zoomCanvas(1.2)
	}
	Action {
		id: zoomOutAction
		text: "Zoom out"
		shortcut: StandardKey.ZoomOut
		enabled: !actionSet.selectionState.textEditorHasFocus()
		onTriggered: actionSet.viewportState.zoomCanvas(1 / 1.2)
	}

	Shortcut { id: saveShortcutHintItem; sequences: [saveAction.shortcut]; enabled: false }
	Shortcut { id: openShortcutHintItem; sequences: [openAction.shortcut]; enabled: false }
	Shortcut { id: networkLibraryShortcutHintItem; sequences: [networkLibraryActionItem.shortcut]; enabled: false }
	Shortcut { id: undoShortcutHintItem; sequences: [undoActionItem.shortcut]; enabled: false }
	Shortcut { id: redoShortcutHintItem; sequences: [redoActionItem.shortcut]; enabled: false }
	Shortcut { id: findShortcutHintItem; sequences: [findAction.shortcut]; enabled: false }
	Shortcut { id: copyShortcutHintItem; sequences: [copyAction.shortcut]; enabled: false }
	Shortcut { id: pasteShortcutHintItem; sequences: [pasteAction.shortcut]; enabled: false }
	Shortcut { id: duplicateShortcutHintItem; sequences: [duplicateAction.shortcut]; enabled: false }
	Shortcut { id: rotateShortcutHintItem; sequences: [rotateAction.shortcut]; enabled: false }
	Shortcut {
		id: deleteComponentShortcutHintItem
		objectName: "deleteComponentShortcutHint"
		sequences: [deleteComponentAction.shortcut]
		enabled: false
	}
	Shortcut { id: deleteBusShortcutHintItem; sequences: [deleteBusAction.shortcut]; enabled: false }
	Shortcut { id: fitCanvasShortcutHintItem; sequences: [fitCanvasActionItem.shortcut]; enabled: false }
	Shortcut { id: resetCanvasZoomShortcutHintItem; sequences: [resetZoomAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasInShortcutHintItem; sequences: [zoomInAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasOutShortcutHintItem; sequences: [zoomOutAction.shortcut]; enabled: false }

	Shortcut {
		sequence: "Escape"
		context: Qt.ApplicationShortcut
		enabled: actionSet.connectionState.pendingWire !== null
		onActivated: {
			actionSet.connectionState.pendingWire = null
			actionSet.controller.appendLog("Canceled the pending connection.")
		}
	}
	Shortcut {
		objectName: "canvasZoomInShortcut"
		sequences: [
			actionSet.primaryShortcutModifier + "+",
			actionSet.primaryShortcutModifier + "=",
			actionSet.primaryShortcutModifier + "Shift+=",
			actionSet.primaryShortcutModifier + "Shift+Plus",
			actionSet.primaryShortcutModifier + "Shift+Equal",
			actionSet.primaryShortcutModifier + "Plus",
			actionSet.primaryShortcutModifier + "KP_Add"]
		context: Qt.ApplicationShortcut
		enabled: actionSet.zoomCanvasInAction.enabled
		onActivated: actionSet.zoomCanvasInAction.trigger()
	}
	Shortcut {
		objectName: "canvasZoomOutShortcut"
		sequences: [
			actionSet.primaryShortcutModifier + "-",
			actionSet.primaryShortcutModifier + "Minus",
			actionSet.primaryShortcutModifier + "KP_Subtract"]
		context: Qt.ApplicationShortcut
		enabled: actionSet.zoomCanvasOutAction.enabled
		onActivated: actionSet.zoomCanvasOutAction.trigger()
	}
	Shortcut {
		sequence: "Backspace"
		context: Qt.ApplicationShortcut
		enabled: actionSet.deleteSelectedComponentAction.enabled
		onActivated: actionSet.deleteSelectedComponentAction.trigger()
	}
	Shortcut {
		sequence: "Backspace"
		context: Qt.ApplicationShortcut
		enabled: actionSet.deleteSelectedBusAction.enabled
		onActivated: actionSet.deleteSelectedBusAction.trigger()
	}
}
