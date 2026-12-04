// SPDX-License-Identifier: MPL-2.0

#pragma once

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
class GuiController;
class QQmlApplicationEngine;
int verifyEmt3CanvasUi(GuiController &controller,
                       QQmlApplicationEngine &engine);
#endif
