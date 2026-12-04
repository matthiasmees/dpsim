import QtQuick

// Coordinates unsaved-change decisions and dispatches document actions via
// the shared controller. Presentation remains in ProjectDialogs.qml.
QtObject {
	property var hostWindow
	property var controller

	function continuePendingDocumentAction() {
		var h = hostWindow
		var action = h.pendingDocumentAction
		var url = h.pendingDocumentUrl
		h.pendingDocumentAction = ""
		h.pendingDocumentUrl = ""
		if (action === "new") {
			controller.createNewModel()
			h.selectedComponentId = ""
			h.selectedBusId = ""
		} else if (action === "starter") {
			controller.createStarterModel()
			h.selectedComponentId = ""
			h.selectedBusId = ""
		} else if (action === "open" && url) {
			controller.loadCaseAsync(url)
		} else if (action === "template") {
			controller.templateId = h.pendingTemplateId
			h.pendingTemplateId = ""
		} else if (action === "cim-demo") {
			var demoId = h.pendingTemplateId
			h.pendingTemplateId = ""
			h.selectedComponentId = ""
			h.selectedBusId = ""
			var demoName = demoId === "ieee118" ? "IEEE 118-bus" : (demoId === "ieee39" ? "IEEE 39-bus" : "IEEE 9-bus")
			h.caseLoadingMessage = "Loading " + demoName + " grid…"
			h.caseLoading = true
			Qt.callLater(function() {
				if (!controller.loadCimDemoAsync(demoId))
					h.caseLoading = false
			})
		} else if (action === "cim-import") {
			controller.importCimFilesAsync(h.pendingCimFiles)
			h.pendingCimFiles = []
			h.selectedComponentId = ""
			h.selectedBusId = ""
		} else if (action === "dpsim-cpp-import") {
			h.caseLoadingMessage = "Opening DPsim C++ source…"
			h.caseLoading = true
			Qt.callLater(function() {
				if (!controller.importDpsimCppAsync(url))
					h.caseLoading = false
			})
			h.selectedComponentId = ""
			h.selectedBusId = ""
		} else if (action === "close") {
			h.allowCloseWithoutSave = true
			h.close()
		}
	}

	function saveAndContinue() {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		if (controller.projectPath.length > 0) controller.saveCurrentProjectAsync()
		else h.projectDialogView.saveCaseDialog.open()
	}

	function showUnsavedChangesDialog() {
		hostWindow.projectDialogView.unsavedChangesDialog.open()
	}

	function openProjectFile(url) {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		if (controller.modified) {
			h.pendingDocumentAction = "open"
			h.pendingDocumentUrl = url
			showUnsavedChangesDialog()
		} else controller.loadCaseAsync(url)
	}

	function cancelPendingDocumentAction() {
		var h = hostWindow
		h.pendingDocumentAction = ""
		h.pendingDocumentUrl = ""
		h.pendingTemplateId = ""
		h.pendingCimFiles = []
	}

	function cancelUnsavedChangeAction() {
		// The library derives its current marker from controller state; there is
		// no separate selection to roll back after a canceled template change.
		cancelPendingDocumentAction()
	}

	function requestNewModel(starter) {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		h.pendingDocumentAction = starter ? "starter" : "new"
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestTemplateChange(templateId) {
		if (templateId === controller.templateId) return
		var h = hostWindow
		h.persistProjectWorkspaceState()
		h.pendingDocumentAction = "template"
		h.pendingTemplateId = templateId
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestCimDemoLoad(demoId) {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		h.pendingDocumentAction = "cim-demo"
		h.pendingTemplateId = demoId
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestCimImport(files) {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		h.pendingDocumentAction = "cim-import"
		h.pendingCimFiles = files
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestDpsimCppImport(url) {
		var h = hostWindow
		h.persistProjectWorkspaceState()
		h.pendingDocumentAction = "dpsim-cpp-import"
		h.pendingDocumentUrl = url
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}
}
