// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessEnvironment.h"

#include <QtTest>

class GuiProcessEnvironmentTests final : public QObject {
  Q_OBJECT

private slots:
  void addsApplicationDirectoryForWindowsChildren() {
    QProcessEnvironment environment;
    environment.insert(QStringLiteral("PATH"),
                       QStringLiteral("C:/tools;C:/system"));

    GuiProcessEnvironment::prepareForExecutable(
        environment, QStringLiteral("C:/DPsim/bin"), QStringLiteral("Windows"));

    QCOMPARE(environment.value(QStringLiteral("PATH")),
             QStringLiteral("C:/DPsim/bin;C:/tools;C:/system"));
  }

  void avoidsCaseAndSeparatorDuplicateOnWindows() {
    QProcessEnvironment environment;
    environment.insert(QStringLiteral("PATH"),
                       QStringLiteral("C:/DPsim/Bin;C:/tools"));

    GuiProcessEnvironment::prepareForExecutable(
        environment, QStringLiteral("c:\\dpsim\\bin"),
        QStringLiteral("windows"));

    QCOMPARE(environment.value(QStringLiteral("PATH")),
             QStringLiteral("C:/DPsim/Bin;C:/tools"));
  }

  void leavesOtherPlatformsUnchanged() {
    QProcessEnvironment environment;
    environment.insert(QStringLiteral("PATH"), QStringLiteral("/usr/bin"));

    GuiProcessEnvironment::prepareForExecutable(
        environment, QStringLiteral("/opt/dpsim/bin"), QStringLiteral("linux"));

    QCOMPARE(environment.value(QStringLiteral("PATH")),
             QStringLiteral("/usr/bin"));
  }
};

QTEST_GUILESS_MAIN(GuiProcessEnvironmentTests)
#include "GuiProcessEnvironmentTests.moc"
