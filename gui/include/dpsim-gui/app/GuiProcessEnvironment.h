// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QProcessEnvironment>
#include <QString>

namespace GuiProcessEnvironment {

/// Add application-local runtime libraries to a child process on Windows.
/// Installed C++ examples are outside the GUI's bin directory, where shared
/// DPsim DLLs are installed. Other platforms use their native loader paths.
void prepareForExecutable(QProcessEnvironment &environment,
                          const QString &applicationDirectory,
                          const QString &platform);

} // namespace GuiProcessEnvironment
