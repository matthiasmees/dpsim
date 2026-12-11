import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts
import DPsim.Gui

RowLayout {
    property var controller
    property var projectWorkspaceState
    property var canvasSelectionState
    property var canvasViewportState
    property var networkConfiguration: ({})
    property var currentTemplate: null
    property bool compact: false
    property bool genericCxxExample: false
    property color textColor
    property color mutedColor
    property var actions: ({})
    property var shortcutHints: ({})
    property real scaleFactor: 1
    property alias searchField: componentSearchField

    spacing: compact ? 4 : 12

    ToolButton {
        visible: !projectWorkspaceState.leftPanelExpanded
        text: "›"
        font.pixelSize: 20
        padding: 2
        Accessible.name: "Show component library"
        ToolTip.text: "Show component library"
        ToolTip.visible: hovered
        onClicked: projectWorkspaceState.leftPanelExpanded = true
    }

    ColumnLayout {
        spacing: 2
        Label {
            text: controller.templateId === "emt3-canvas"
                  ? "Blank 3-phase EMT network"
                  : (genericCxxExample
                     ? (currentTemplate ? currentTemplate.name : "DPsim C++ case")
                     : (controller.templateId === "ieee9-pf"
                        ? "IEEE 9-bus network"
                        : (controller.templateId === "cim-import"
                           ? (networkConfiguration.demoName ||
                              "Imported CIM demo network")
                           : (currentTemplate && currentTemplate.name
                              ? currentTemplate.name
                              : "Editable network"))))
            color: textColor
            font.pixelSize: 15
            font.weight: Font.DemiBold
        }
        Label {
            visible: !compact
            text: ["ieee9-pf", "ieee39", "ieee118", "cim-import"]
                      .indexOf(controller.templateId) >= 0
                  ? "Demo case · changes reset when reopened; Save As keeps a copy"
                  : (currentTemplate
                     ? currentTemplate.source
                     : "DPsim C++ case")
            color: mutedColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }
    }

    Item { Layout.fillWidth: true }

    ToolButton {
        visible: !projectWorkspaceState.rightPanelExpanded
        text: "‹"
        font.pixelSize: 20
        padding: 2
        Accessible.name: "Show properties panel"
        ToolTip.text: "Show properties panel"
        ToolTip.visible: hovered
        onClicked: projectWorkspaceState.rightPanelExpanded = true
    }

    Button {
        action: actions.autoLayout
        objectName: "canvasAutoLayoutButton"
        visible: !controller.templateId.startsWith("cpp-") &&
                 (controller.templateId !== "emt3-canvas" ||
                  (controller.projectPath.length > 0 &&
                   (networkConfiguration.emt3Components || []).length > 0))
        text: controller.layouting
              ? (compact ? "…" : "Arranging…")
              : (compact ? "Auto" : "Auto layout")
        ToolTip.text: "Arrange buses and connected blocks"
        ToolTip.visible: hovered
    }

    TextField {
        id: componentSearchField
        objectName: "componentSearchField"
        visible: controller.templateId !== "emt3-canvas" && !genericCxxExample
        Layout.preferredWidth: compact ? 105 : 160
        placeholderText: "Find bus or component"
        Accessible.name: "Find a bus or component"
        font.pixelSize: 11
        onAccepted: canvasSelectionState.findCanvasComponent(text)
    }

    Button {
        objectName: "canvasZoomOutButton"
        text: "−"
        onClicked: canvasViewportState.zoomCanvas(1 / 1.2)
        ToolTip.text: "Zoom out · " + shortcutHints.zoomOut.nativeText
        ToolTip.visible: hovered
    }
    Label {
        text: Math.round(scaleFactor * 100) + "%"
        color: mutedColor
        font.pixelSize: 10
    }
    Button {
        objectName: "canvasZoomInButton"
        text: "+"
        onClicked: canvasViewportState.zoomCanvas(1.2)
        ToolTip.text: "Zoom in · " + shortcutHints.zoomIn.nativeText
        ToolTip.visible: hovered
    }
}
