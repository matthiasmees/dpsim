#pragma once

class GuiController;
class QObject;

int verifyActivitySeverity(GuiController &controller);
int verifyLoggingCheckbox(GuiController &controller, QObject *root);
int verifyBuiltInLogging();
