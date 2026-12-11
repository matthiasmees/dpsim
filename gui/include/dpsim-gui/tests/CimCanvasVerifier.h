// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QStringList>

class GuiController;
class QObject;

namespace GuiCimCanvasVerifier {
int run(QObject *root, GuiController &controller, const QStringList &arguments);
}
