import QtQuick

// Coordinates unsaved-change decisions and dispatches document actions via
// the shared controller. Presentation remains in ProjectDialogs.qml.
QtObject {
	id: stateRoot
	property var controller
	property var selectionState
	property var projectWorkspaceState
	signal closeRequested()
	signal networkLibraryCloseRequested()
	signal saveDialogRequested()
	signal unsavedChangesDialogRequested()
	property string pendingDocumentAction: ""
	property url pendingDocumentUrl
	property var pendingCimFiles: []
	property string pendingTemplateId: ""
	property bool caseLoading: false
	property string caseLoadingMessage: ""
	property bool allowCloseWithoutSave: false

	function continuePendingDocumentAction() {
		var action = pendingDocumentAction
		var url = pendingDocumentUrl
		pendingDocumentAction = ""
		pendingDocumentUrl = ""
		if (action === "new") {
			controller.createNewModel()
			selectionState.selectedComponentId = ""
			selectionState.selectedBusId = ""
		} else if (action === "starter") {
			controller.createStarterModel()
			selectionState.selectedComponentId = ""
			selectionState.selectedBusId = ""
		} else if (action === "open" && url) {
			controller.loadCaseAsync(url)
		} else if (action === "template") {
			controller.templateId = pendingTemplateId
			pendingTemplateId = ""
		} else if (action === "cim-demo") {
			var demoId = pendingTemplateId
			pendingTemplateId = ""
			selectionState.selectedComponentId = ""
			selectionState.selectedBusId = ""
			var demoName = demoId === "ieee118" ? "IEEE 118-bus" : (demoId === "ieee39" ? "IEEE 39-bus" : "IEEE 9-bus")
			caseLoadingMessage = "Loading " + demoName + " grid…"
			caseLoading = true
			Qt.callLater(function() {
				if (!controller.loadCimDemoAsync(demoId))
					stateRoot.caseLoading = false
			})
		} else if (action === "cim-import") {
			controller.importCimFilesAsync(pendingCimFiles)
			pendingCimFiles = []
			selectionState.selectedComponentId = ""
			selectionState.selectedBusId = ""
		} else if (action === "dpsim-cpp-import") {
			caseLoadingMessage = "Opening DPsim C++ source…"
			caseLoading = true
			Qt.callLater(function() {
				if (!controller.importDpsimCppAsync(url))
					stateRoot.caseLoading = false
			})
			selectionState.selectedComponentId = ""
			selectionState.selectedBusId = ""
		} else if (action === "close") {
			allowCloseWithoutSave = true
			closeRequested()
		}
	}

	function saveAndContinue() {
		projectWorkspaceState.persist()
		if (controller.projectPath.length > 0) controller.saveCurrentProjectAsync()
		else saveDialogRequested()
	}

	function showUnsavedChangesDialog() {
		unsavedChangesDialogRequested()
	}

	function openProjectFile(url) {
		projectWorkspaceState.persist()
		if (controller.modified) {
			pendingDocumentAction = "open"
			pendingDocumentUrl = url
			showUnsavedChangesDialog()
		} else controller.loadCaseAsync(url)
	}

	function openFile(url) {
		var path = String(url).toLowerCase().split(/[?#]/)[0]
		var extension = path.substring(path.lastIndexOf(".") + 1)
		if (extension === "zip" || extension === "xml" || extension === "rdf") {
			requestCimImport([url])
			return
		}
		if (extension === "cpp") {
			requestDpsimCppImport(url)
			return
		}
		openProjectFile(url)
	}

	function openNetworkLibraryEntry(entry) {
		networkLibraryCloseRequested()
		if (!entry || entry.current) return
		if (entry.isCimTestArchive && entry.fileUrl) {
			requestCimImport([entry.fileUrl])
			return
		}
		if (entry.cimDemoId) {
			requestCimDemoLoad(entry.cimDemoId)
			return
		}
		if (entry.category === "Examples") {
			if (entry.templateId === "emt3-canvas")
				requestNewModel(false)
			else
				requestTemplateChange(entry.templateId)
			return
		}
		if (entry.fileUrl) openProjectFile(entry.fileUrl)
	}

	function requestWindowClose(operationInProgress) {
		if (operationInProgress) return false
		projectWorkspaceState.persist()
		if (allowCloseWithoutSave) {
			allowCloseWithoutSave = false
			return true
		}
		if (!controller.modified) return true
		pendingDocumentAction = "close"
		showUnsavedChangesDialog()
		return false
	}

	function cancelPendingDocumentAction() {
		pendingDocumentAction = ""
		pendingDocumentUrl = ""
		pendingTemplateId = ""
		pendingCimFiles = []
	}

	function cancelUnsavedChangeAction() {
		// The library derives its current marker from controller state; there is
		// no separate selection to roll back after a canceled template change.
		cancelPendingDocumentAction()
	}

	function requestNewModel(starter) {
		projectWorkspaceState.persist()
		pendingDocumentAction = starter ? "starter" : "new"
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestTemplateChange(templateId) {
		if (templateId === controller.templateId) return
		projectWorkspaceState.persist()
		pendingDocumentAction = "template"
		pendingTemplateId = templateId
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestCimDemoLoad(demoId) {
		projectWorkspaceState.persist()
		pendingDocumentAction = "cim-demo"
		pendingTemplateId = demoId
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestCimImport(files) {
		projectWorkspaceState.persist()
		pendingDocumentAction = "cim-import"
		pendingCimFiles = files
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}

	function requestDpsimCppImport(url) {
		projectWorkspaceState.persist()
		pendingDocumentAction = "dpsim-cpp-import"
		pendingDocumentUrl = url
		if (controller.modified) showUnsavedChangesDialog()
		else continuePendingDocumentAction()
	}
}
