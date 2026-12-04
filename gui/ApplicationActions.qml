import QtQuick
import QtQuick.Controls.Fusion

Item {
	id: actionSet
	visible: false
	width: 0
	height: 0
	property var hostWindow
	property var controller

	property alias saveProjectAction: saveAction
	property alias openProjectAction: openAction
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
		onTriggered: actionSet.hostWindow.saveAndContinue()
	}
	Action {
		id: openAction
		text: "Open…"
		shortcut: StandardKey.Open
		onTriggered: actionSet.hostWindow.projectDialogView.openCaseDialog.open()
	}
	Action {
		id: undoActionItem
		text: "Undo"
		shortcut: StandardKey.Undo
		enabled: actionSet.controller.canUndo && !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.controller.undo()
	}
	Action {
		id: redoActionItem
		text: "Redo"
		shortcut: StandardKey.Redo
		enabled: actionSet.controller.canRedo && !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.controller.redo()
	}
	Action {
		id: findAction
		shortcut: StandardKey.Find
		onTriggered: {
			actionSet.hostWindow.componentSearchField.forceActiveFocus()
			actionSet.hostWindow.componentSearchField.selectAll()
		}
	}
	Action {
		id: copyAction
		text: "Copy component"
		shortcut: StandardKey.Copy
		enabled: actionSet.hostWindow.canCopySelectedComponent()
		onTriggered: actionSet.hostWindow.copySelectedComponent()
	}
	Action {
		id: pasteAction
		text: "Paste component"
		shortcut: StandardKey.Paste
		enabled: actionSet.hostWindow.copiedComponentId !== "" &&
			!actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.hostWindow.pasteCopiedComponentAtViewCenter()
	}
	Action {
		id: duplicateAction
		text: "Duplicate component"
		shortcut: actionSet.hostWindow.primaryShortcutModifier + "D"
		enabled: !!actionSet.hostWindow.selectedComponentBlock() &&
			actionSet.hostWindow.selectedComponentBlock().emt3 &&
			!actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.hostWindow.duplicateSelectedComponent()
	}
	Action {
		id: rotateAction
		text: "Rotate 90°"
		shortcut: "R"
		enabled: actionSet.hostWindow.canRotateSelectedComponent()
		onTriggered: actionSet.hostWindow.rotateSelectedComponent()
	}
	Action {
		id: deleteComponentAction
		text: "Remove component"
		shortcut: "Delete"
		enabled: actionSet.hostWindow.canDeleteSelectedComponent()
		onTriggered: actionSet.hostWindow.deleteSelectedComponent()
	}
	Action {
		id: deleteBusAction
		text: "Remove bus"
		shortcut: "Delete"
		enabled: actionSet.hostWindow.canDeleteSelectedBus()
		onTriggered: actionSet.hostWindow.deleteSelectedBus()
	}
	Action {
		id: autoLayoutActionItem
		text: "Auto layout"
		enabled: !actionSet.controller.layouting && !actionSet.hostWindow.isEmtCanvas() &&
			(!actionSet.controller.running || !actionSet.hostWindow.isGenericCxxExample())
		onTriggered: actionSet.hostWindow.performAutoLayout()
	}
	Action {
		id: fitCanvasActionItem
		text: "Fit to view"
		shortcut: "F"
		enabled: !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.hostWindow.fitCanvasView()
	}
	Action {
		id: resetZoomAction
		text: "Reset zoom"
		shortcut: actionSet.hostWindow.primaryShortcutModifier + "0"
		enabled: !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: {
			actionSet.hostWindow.networkCanvas.scaleFactor = 1.0
			actionSet.hostWindow.canvasViewport.contentX = 0
			actionSet.hostWindow.canvasViewport.contentY = 0
		}
	}
	Action {
		id: zoomInAction
		text: "Zoom in"
		shortcut: StandardKey.ZoomIn
		enabled: !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.hostWindow.zoomCanvas(1.2)
	}
	Action {
		id: zoomOutAction
		text: "Zoom out"
		shortcut: StandardKey.ZoomOut
		enabled: !actionSet.hostWindow.textEditorHasFocus()
		onTriggered: actionSet.hostWindow.zoomCanvas(1 / 1.2)
	}

	Shortcut { id: saveShortcutHintItem; sequences: [saveAction.shortcut]; enabled: false }
	Shortcut { id: openShortcutHintItem; sequences: [openAction.shortcut]; enabled: false }
	Shortcut { id: undoShortcutHintItem; sequences: [undoActionItem.shortcut]; enabled: false }
	Shortcut { id: redoShortcutHintItem; sequences: [redoActionItem.shortcut]; enabled: false }
	Shortcut { id: findShortcutHintItem; sequences: [findAction.shortcut]; enabled: false }
	Shortcut { id: copyShortcutHintItem; sequences: [copyAction.shortcut]; enabled: false }
	Shortcut { id: pasteShortcutHintItem; sequences: [pasteAction.shortcut]; enabled: false }
	Shortcut { id: duplicateShortcutHintItem; sequences: [duplicateAction.shortcut]; enabled: false }
	Shortcut { id: rotateShortcutHintItem; sequences: [rotateAction.shortcut]; enabled: false }
	Shortcut { id: deleteComponentShortcutHintItem; sequences: [deleteComponentAction.shortcut]; enabled: false }
	Shortcut { id: deleteBusShortcutHintItem; sequences: [deleteBusAction.shortcut]; enabled: false }
	Shortcut { id: fitCanvasShortcutHintItem; sequences: [fitCanvasActionItem.shortcut]; enabled: false }
	Shortcut { id: resetCanvasZoomShortcutHintItem; sequences: [resetZoomAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasInShortcutHintItem; sequences: [zoomInAction.shortcut]; enabled: false }
	Shortcut { id: zoomCanvasOutShortcutHintItem; sequences: [zoomOutAction.shortcut]; enabled: false }

	Shortcut {
		sequence: "Escape"
		context: Qt.ApplicationShortcut
		enabled: actionSet.hostWindow.pendingWire !== null
		onActivated: {
			actionSet.hostWindow.pendingWire = null
			actionSet.controller.appendLog("Canceled the pending connection.")
		}
	}
	Shortcut {
		objectName: "canvasZoomInShortcut"
		sequences: [
			actionSet.hostWindow.primaryShortcutModifier + "+",
			actionSet.hostWindow.primaryShortcutModifier + "=",
			actionSet.hostWindow.primaryShortcutModifier + "Shift+=",
			actionSet.hostWindow.primaryShortcutModifier + "Shift+Plus",
			actionSet.hostWindow.primaryShortcutModifier + "Shift+Equal",
			actionSet.hostWindow.primaryShortcutModifier + "Plus",
			actionSet.hostWindow.primaryShortcutModifier + "KP_Add"]
		context: Qt.ApplicationShortcut
		enabled: actionSet.zoomCanvasInAction.enabled
		onActivated: actionSet.zoomCanvasInAction.trigger()
	}
	Shortcut {
		objectName: "canvasZoomOutShortcut"
		sequences: [
			actionSet.hostWindow.primaryShortcutModifier + "-",
			actionSet.hostWindow.primaryShortcutModifier + "Minus",
			actionSet.hostWindow.primaryShortcutModifier + "KP_Subtract"]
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
