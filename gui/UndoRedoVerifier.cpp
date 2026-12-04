#include "UndoRedoVerifier.h"

#include "GuiController.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

int verifyUndoRedo() {
  GuiController controller;
  const double original = controller.configuration()
                              .value(QStringLiteral("loadActiveKw"))
                              .toDouble();
  controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 275.0);
  const bool editIsUndoable = controller.canUndo();
  controller.undo();
  const double undone = controller.configuration()
                            .value(QStringLiteral("loadActiveKw"))
                            .toDouble();
  const bool editCanBeRedone = controller.canRedo();
  controller.redo();
  const double redone = controller.configuration()
                            .value(QStringLiteral("loadActiveKw"))
                            .toDouble();
  controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 300.0);
  controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 325.0);
  controller.undo();
  const double coalescedUndo = controller.configuration()
                                   .value(QStringLiteral("loadActiveKw"))
                                   .toDouble();
  controller.redo();
  const double coalescedRedo = controller.configuration()
                                   .value(QStringLiteral("loadActiveKw"))
                                   .toDouble();
  const bool consecutiveFieldEditsCoalesced =
      coalescedUndo == 275.0 && coalescedRedo == 325.0;
  controller.setConfigurationValue(QStringLiteral("loadReactiveKvar"), 60.0);
  controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 350.0);
  controller.undo();
  const bool separateFieldsRemainSeparate =
      controller.configuration()
              .value(QStringLiteral("loadActiveKw"))
              .toDouble() == 325.0 &&
      controller.configuration()
              .value(QStringLiteral("loadReactiveKvar"))
              .toDouble() == 60.0;
  controller.createStarterModel();
  const auto componentWithId = [&controller](const QString &id) {
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == id)
        return component;
    }
    return QVariantMap{};
  };
  const QString createdId =
      controller.createComponent(QStringLiteral("pi-line"), 0.35, 0.35);
  const bool creationApplied =
      !createdId.isEmpty() && !componentWithId(createdId).isEmpty();
  controller.undo();
  const bool creationUndoRemoved = componentWithId(createdId).isEmpty();
  controller.redo();
  const bool creationRedoRestored = !componentWithId(createdId).isEmpty();
  controller.connectComponent(QStringLiteral("pi-line"), createdId,
                              QStringLiteral("bus1"), 0);
  const bool connectionApplied = componentWithId(createdId)
                                     .value(QStringLiteral("connections"))
                                     .toList()
                                     .value(0)
                                     .toString() == QStringLiteral("bus1");
  controller.undo();
  const bool connectionUndoRestored = componentWithId(createdId)
                                          .value(QStringLiteral("connections"))
                                          .toList()
                                          .value(0)
                                          .toString()
                                          .isEmpty();
  controller.redo();
  controller.moveComponent(QStringLiteral("pi-line"), createdId, 0.6, 0.7);
  controller.undo();
  const bool movementUndoRestored =
      std::abs(
          componentWithId(createdId).value(QStringLiteral("x")).toDouble() -
          0.35) < 1e-9 &&
      std::abs(
          componentWithId(createdId).value(QStringLiteral("y")).toDouble() -
          0.35) < 1e-9;
  controller.redo();
  controller.deleteComponent(QStringLiteral("pi-line"), createdId);
  const bool deletionApplied = componentWithId(createdId).isEmpty();
  controller.undo();
  const bool deletionUndoRestored = !componentWithId(createdId).isEmpty();
  const QString duplicateId =
      controller.duplicateComponent(QStringLiteral("pi-line_1"), 0.6, 0.7);
  controller.rotateComponent(duplicateId);
  const bool duplicateAndRotationApplied =
      !duplicateId.isEmpty() && componentWithId(duplicateId)
                                        .value(QStringLiteral("rotationDeg"))
                                        .toInt() == 90;
  controller.undo();
  const bool rotationUndoRestored = componentWithId(duplicateId)
                                        .value(QStringLiteral("rotationDeg"))
                                        .toInt() == 0;
  controller.undo();
  const bool duplicateUndoRemoved = componentWithId(duplicateId).isEmpty();
  const double originalLineResistance =
      componentWithId(createdId)
          .value(QStringLiteral("parameters"))
          .toMap()
          .value(QStringLiteral("resistanceOhm"), 0.01)
          .toDouble();
  controller.setComponentValue(QStringLiteral("pi-line"), createdId,
                               QStringLiteral("resistanceOhm"), 0.2);
  const bool componentParameterApplied =
      std::abs(componentWithId(createdId)
                   .value(QStringLiteral("parameters"))
                   .toMap()
                   .value(QStringLiteral("resistanceOhm"))
                   .toDouble() -
               0.2) < 1e-9;
  controller.undo();
  const bool componentParameterUndoRestored =
      std::abs(componentWithId(createdId)
                   .value(QStringLiteral("parameters"))
                   .toMap()
                   .value(QStringLiteral("resistanceOhm"))
                   .toDouble() -
               originalLineResistance) < 1e-9;
  controller.redo();
  const bool componentParameterRedoRestored =
      std::abs(componentWithId(createdId)
                   .value(QStringLiteral("parameters"))
                   .toMap()
                   .value(QStringLiteral("resistanceOhm"))
                   .toDouble() -
               0.2) < 1e-9;

  const int eventIndex = controller.addCanvasEvent(QStringLiteral("load-step"));
  const auto eventList = [&controller]() {
    return controller.configuration().value(QStringLiteral("events")).toList();
  };
  const bool eventCreationApplied = eventIndex >= 0 && eventList().size() == 1;
  controller.undo();
  const bool eventCreationUndoRemoved = eventList().isEmpty();
  controller.redo();
  const bool eventCreationRedoRestored = eventList().size() == 1;
  if (eventCreationRedoRestored) {
    controller.updateCanvasEvent(eventIndex, QStringLiteral("timeSeconds"),
                                 0.015);
  }
  const double changedEventTime =
      eventList().isEmpty() ? 0.0
                            : eventList()
                                  .first()
                                  .toMap()
                                  .value(QStringLiteral("timeSeconds"))
                                  .toDouble();
  controller.undo();
  const bool eventEditUndoRestored =
      eventList().size() == 1 && eventList()
                                         .first()
                                         .toMap()
                                         .value(QStringLiteral("timeSeconds"))
                                         .toDouble() != changedEventTime;
  controller.redo();
  const bool eventEditRedoRestored =
      eventList().size() == 1 &&
      std::abs(eventList()
                   .first()
                   .toMap()
                   .value(QStringLiteral("timeSeconds"))
                   .toDouble() -
               changedEventTime) < 1e-9;
  controller.removeCanvasEvent(eventIndex);
  const bool eventRemovalApplied = eventList().isEmpty();
  controller.undo();
  const bool eventRemovalUndoRestored = eventList().size() == 1;
  controller.redo();
  const bool eventRemovalRedoRemoved = eventList().isEmpty();
  // Built-in network rotation belongs to the diagram layout, not the
  // electrical model. Confirm the override is undoable without changing the
  // source component or losing its position.
  controller.setTemplateId(QStringLiteral("ieee39"));
  const QVariantMap builtInConfiguration = controller.configuration();
  const QVariantMap builtInLine =
      builtInConfiguration.value(QStringLiteral("lines"))
          .toList()
          .first()
          .toMap();
  const QString builtInLineId =
      builtInLine.value(QStringLiteral("id")).toString();
  const int builtInRotation =
      builtInLine.value(QStringLiteral("rotationDeg")).toInt();
  controller.rotateComponent(builtInLineId);
  const QVariantMap rotatedBuiltInPosition =
      controller.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap()
          .value(builtInLineId)
          .toMap();
  const bool builtInRotationApplied =
      rotatedBuiltInPosition.value(QStringLiteral("rotationDeg")).toInt() ==
          ((builtInRotation % 360 + 360) % 360 + 90) % 360 &&
      !rotatedBuiltInPosition.contains(QStringLiteral("x")) &&
      !rotatedBuiltInPosition.contains(QStringLiteral("y")) &&
      controller.configuration()
              .value(QStringLiteral("lines"))
              .toList()
              .first()
              .toMap()
              .value(QStringLiteral("rotationDeg")) ==
          builtInLine.value(QStringLiteral("rotationDeg"));
  controller.undo();
  const bool builtInRotationUndoRestored =
      !controller.configuration()
           .value(QStringLiteral("diagramPositions"))
           .toMap()
           .contains(builtInLineId);
  controller.redo();
  const bool builtInRotationRedoRestored =
      controller.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap()
          .value(builtInLineId)
          .toMap()
          .value(QStringLiteral("rotationDeg"))
          .toInt() == ((builtInRotation % 360 + 360) % 360 + 90) % 360;
  if (!editIsUndoable || !editCanBeRedone || undone != original ||
      redone != 275.0 || !controller.modified() ||
      !consecutiveFieldEditsCoalesced || !separateFieldsRemainSeparate ||
      !creationApplied || !creationUndoRemoved || !creationRedoRestored ||
      !connectionApplied || !connectionUndoRestored || !movementUndoRestored ||
      !deletionApplied || !deletionUndoRestored ||
      !duplicateAndRotationApplied || !rotationUndoRestored ||
      !duplicateUndoRemoved || !componentParameterApplied ||
      !componentParameterUndoRestored || !componentParameterRedoRestored ||
      !builtInRotationApplied || !builtInRotationUndoRestored ||
      !builtInRotationRedoRestored || !eventCreationApplied ||
      !eventCreationUndoRemoved || !eventCreationRedoRestored ||
      !eventEditUndoRestored || !eventEditRedoRestored ||
      !eventRemovalApplied || !eventRemovalUndoRestored ||
      !eventRemovalRedoRemoved) {
    std::cerr << "Undo/redo verification failed: undoable=" << editIsUndoable
              << ", redoable=" << editCanBeRedone << ", original=" << original
              << ", after undo=" << undone << ", after redo=" << redone
              << ", duplicate=" << duplicateAndRotationApplied
              << ", rotation undo=" << rotationUndoRestored
              << ", duplicate undo=" << duplicateUndoRemoved
              << ", coalesced edits=" << consecutiveFieldEditsCoalesced
              << ", distinct fields=" << separateFieldsRemainSeparate
              << " (undo=" << coalescedUndo << ", redo=" << coalescedRedo
              << "), create=" << creationUndoRemoved << "/"
              << creationRedoRestored
              << ", connection=" << connectionUndoRestored
              << ", move=" << movementUndoRestored
              << ", delete=" << deletionUndoRestored
              << ", component parameter=" << componentParameterUndoRestored
              << "/" << componentParameterRedoRestored
              << ", built-in rotation=" << builtInRotationApplied << "/"
              << builtInRotationUndoRestored << "/"
              << builtInRotationRedoRestored
              << ", event create=" << eventCreationUndoRemoved << "/"
              << eventCreationRedoRestored
              << ", event edit=" << eventEditUndoRestored << "/"
              << eventEditRedoRestored
              << ", event removal=" << eventRemovalUndoRestored << "/"
              << eventRemovalRedoRemoved << "\n";
    return EXIT_FAILURE;
  }
  std::cout << "Undo/redo covers creation, deletion, movement, connection, "
               "rotation, component parameters, event creation/edit/removal, "
               "same-field coalescing, and separate-field boundaries\n";
  return EXIT_SUCCESS;
}
