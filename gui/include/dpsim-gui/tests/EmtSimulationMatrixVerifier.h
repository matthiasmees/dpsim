// SPDX-License-Identifier: MPL-2.0

#pragma once

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
class QQmlApplicationEngine;
class GuiController;
int verifyEmtSimulationMatrix(GuiController &controller,
                              QQmlApplicationEngine &engine);
#endif
