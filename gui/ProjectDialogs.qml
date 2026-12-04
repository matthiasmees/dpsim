import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
	id: root
	property var hostWindow
	property var controller
	property alias openCaseDialog: openCaseDialogItem
	property alias importCimDialog: importCimDialogItem
	property alias importDpsimCppDialog: importDpsimCppDialogItem
	property alias exportCppDialog: exportCppDialogItem
	property alias exportCimDialog: exportCimDialogItem
	property alias saveCaseDialog: saveCaseDialogItem
	property alias projectSavingDialog: projectSavingDialogItem
	property alias projectLoadingDialog: projectLoadingDialogItem
	property alias unsavedChangesDialog: unsavedChangesDialogItem
	property alias recoveryDialog: recoveryDialogItem

	FileDialog {
		id: openCaseDialogItem
		title: "Open DPsim project"
		fileMode: FileDialog.OpenFile
		nameFilters: ["DPsim projects (*.sim)", "Legacy DPsim cases (*.dpsim.json)", "JSON files (*.json)"]
		onAccepted: {
			hostWindow.openProjectFile(selectedFile)
		}
	}
	FileDialog {
		id: importCimDialogItem
		title: "Import CIM / CGMES network profiles"
		fileMode: FileDialog.OpenFiles
		nameFilters: ["CIM demo packages (*.zip)", "CIM RDF/XML (*.xml *.rdf)", "XML files (*.xml)", "All files (*)"]
		onAccepted: hostWindow.requestCimImport(selectedFiles)
	}
	FileDialog {
		id: importDpsimCppDialogItem
		title: "Import DPsim C++ example"
		fileMode: FileDialog.OpenFile
		nameFilters: ["C++ source files (*.cpp)", "All files (*)"]
		onAccepted: hostWindow.requestDpsimCppImport(selectedFile)
	}
	FileDialog {
		id: exportCppDialogItem
		title: "Export to DPsim C++"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "cpp"
		nameFilters: ["DPsim C++ source (*.cpp)"]
		onAccepted: {
			hostWindow.caseLoadingMessage = "Exporting DPsim C++ source…"
			hostWindow.caseLoading = true
			Qt.callLater(function() {
				if (!controller.exportCppAsync(selectedFile, hostWindow.integrateCppExport))
					hostWindow.caseLoading = false
			})
		}
	}
	FileDialog {
		id: exportCimDialogItem
		title: "Export current network as CIM RDF/XML"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "xml"
		nameFilters: ["CIM RDF/XML (*.xml)"]
		onAccepted: controller.exportCimAsync(selectedFile)
	}
	FileDialog {
		id: saveCaseDialogItem
		title: "Save DPsim project"
		fileMode: FileDialog.SaveFile
		defaultSuffix: "sim"
		nameFilters: ["DPsim project (*.sim)", "Legacy DPsim case (*.dpsim.json)"]
		onAccepted: {
			hostWindow.persistProjectWorkspaceState()
			controller.saveCaseAsync(selectedFile)
		}
		onRejected: {
			hostWindow.cancelPendingDocumentAction()
		}
	}
	Dialog {
		id: projectSavingDialogItem
		objectName: "projectSavingDialog"
		title: "Saving project"
		visible: controller.projectSaving
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: Overlay.overlay
		width: Math.min(360, hostWindow.width - 40)
		standardButtons: Dialog.NoButton
		ColumnLayout {
			width: parent.width
			BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: controller.projectSaving }
			Label {
				Layout.fillWidth: true
				text: "Packaging results and saving the project…"
				color: hostWindow.colorText
				wrapMode: Text.WordWrap
				horizontalAlignment: Text.AlignHCenter
			}
		}
	}
	Dialog {
		id: projectLoadingDialogItem
		objectName: "projectLoadingDialog"
		title: "Opening project"
		visible: controller.projectLoading
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: Overlay.overlay
		width: Math.min(360, hostWindow.width - 40)
		standardButtons: Dialog.NoButton
		ColumnLayout {
			width: parent.width
			BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: controller.projectLoading }
			Label {
				Layout.fillWidth: true
				text: "Validating project and restoring result attachments…"
				color: hostWindow.colorText
				wrapMode: Text.WordWrap
				horizontalAlignment: Text.AlignHCenter
			}
		}
	}

	Dialog {
		id: unsavedChangesDialogItem
		objectName: "unsavedChangesDialog"
		title: "Save changes?"
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: parent
		width: Math.min(420, hostWindow.width - 40)
		standardButtons: Dialog.NoButton
		contentItem: ColumnLayout {
			spacing: 14
			Label {
				Layout.fillWidth: true
				text: "This model has unsaved changes. Save them before continuing?"
				wrapMode: Text.WordWrap
				color: hostWindow.colorText
			}
			RowLayout {
				Layout.fillWidth: true
				Item { Layout.fillWidth: true }
				Button {
					text: "Cancel"
					onClicked: {
						hostWindow.cancelUnsavedChangeAction()
						unsavedChangesDialogItem.close()
					}
				}
				Button {
					text: "Don't Save"
					onClicked: {
						controller.discardRecoverySnapshot()
						unsavedChangesDialogItem.close()
						hostWindow.continuePendingDocumentAction()
					}
				}
				Button {
					text: "Save"
					highlighted: true
					onClicked: {
						unsavedChangesDialogItem.close()
						hostWindow.saveAndContinue()
					}
				}
			}
		}
	}
	Dialog {
		id: recoveryDialogItem
		objectName: "recoveryDialog"
		title: "Recover unsaved work?"
		modal: true
		closePolicy: Popup.NoAutoClose
		anchors.centerIn: parent
		width: Math.min(440, hostWindow.width - 40)
		standardButtons: Dialog.NoButton
		contentItem: ColumnLayout {
			spacing: 14
			Label {
				Layout.fillWidth: true
				text: "An autosaved draft from an earlier session is available. Restore it as an unsaved project, or discard the recovery copy."
				wrapMode: Text.WordWrap
				color: hostWindow.colorText
			}
			RowLayout {
				Layout.fillWidth: true
				Item { Layout.fillWidth: true }
				Button {
					text: "Discard recovery"
					onClicked: {
						controller.discardRecoverySnapshot()
						recoveryDialogItem.close()
					}
				}
				Button {
					text: "Restore draft"
					highlighted: true
					onClicked: {
						if (controller.restoreRecoverySnapshot()) {
							hostWindow.selectedComponentId = ""
							hostWindow.selectedBusId = ""
							recoveryDialogItem.close()
						}
					}
				}
			}
		}
	}
}
