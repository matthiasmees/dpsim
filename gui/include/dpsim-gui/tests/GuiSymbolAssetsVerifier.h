// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

class GuiController;
class QQmlApplicationEngine;

namespace GuiSymbolAssetsVerifier {
int run(QQmlApplicationEngine &engine, GuiController &controller,
        const QStringList &arguments);
}
