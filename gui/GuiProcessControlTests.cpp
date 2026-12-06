// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessControl.h"

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

namespace {
class GuiProcessControlTests final : public QObject {
  Q_OBJECT
private slots:
  void terminatesProcessTree();
};

void GuiProcessControlTests::terminatesProcessTree() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const QString readyPath = directory.filePath(QStringLiteral("ready"));
  const QString descendantMarkerPath =
      directory.filePath(QStringLiteral("descendant-finished"));

  QProcess parent;
  parent.setProgram(QCoreApplication::applicationFilePath());
  parent.setArguments({QStringLiteral("--process-control-parent"), readyPath,
                       descendantMarkerPath});
  GuiProcessControl::prepareForLaunch(parent);
  parent.start();
  QVERIFY(parent.waitForStarted(5000));

  QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(readyPath), 5000);
  QVERIFY(GuiProcessControl::terminateAndWait(parent, 1000, 3000));
  QVERIFY(parent.state() == QProcess::NotRunning);

  // Give an orphaned child enough time to expose a failed process-tree stop.
  QTest::qWait(2200);
  QVERIFY2(!QFile::exists(descendantMarkerPath),
           "The descendant survived cancellation of its parent process.");
}
} // namespace

int main(int argc, char **argv) {
  QCoreApplication application(argc, argv);
  const QStringList arguments = application.arguments();
  if (arguments.size() == 3 &&
      arguments.at(1) == QStringLiteral("--process-control-descendant")) {
    QThread::sleep(2);
    QFile marker(arguments.at(2));
    if (!marker.open(QIODevice::WriteOnly))
      return 2;
    marker.write("still alive");
    return 0;
  }
  if (arguments.size() == 4 &&
      arguments.at(1) == QStringLiteral("--process-control-parent")) {
    QProcess descendant;
    descendant.setProgram(QCoreApplication::applicationFilePath());
    descendant.setArguments(
        {QStringLiteral("--process-control-descendant"), arguments.at(3)});
    descendant.start();
    if (!descendant.waitForStarted(5000))
      return 3;
    QFile ready(arguments.at(2));
    if (!ready.open(QIODevice::WriteOnly))
      return 4;
    ready.write("ready");
    ready.close();
    for (;;) {
      descendant.waitForFinished(1000);
      if (descendant.state() == QProcess::NotRunning)
        return 0;
    }
  }

  GuiProcessControlTests tests;
  return QTest::qExec(&tests, argc, argv);
}

#include "GuiProcessControlTests.moc"
