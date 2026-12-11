// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessOutputCapture.h"

#include <QtTest>

class GuiProcessOutputCaptureTests final : public QObject {
  Q_OBJECT

private slots:
  void preservesOutputWithinLimit() {
    GuiProcessOutputCapture capture(9);
    capture.append(QByteArrayLiteral("short log"));

    QVERIFY(!capture.truncated());
    QCOMPARE(capture.retainedBytes(), QByteArrayLiteral("short log"));
    QCOMPARE(capture.text(), QStringLiteral("short log"));
  }

  void retainsRecentTailWhenLimitIsExceeded() {
    GuiProcessOutputCapture capture(8);
    capture.append(QByteArrayLiteral("abc"));
    capture.append(QByteArrayLiteral("defghij"));

    QVERIFY(capture.truncated());
    QCOMPARE(capture.retainedBytes(), QByteArrayLiteral("cdefghij"));
    QVERIFY(capture.text().startsWith(
        QStringLiteral("[Earlier process output truncated.")));
    QVERIFY(capture.text().endsWith(QStringLiteral("cdefghij")));
  }

  void keepsTailOfSingleOversizedChunk() {
    GuiProcessOutputCapture capture(4);
    capture.append(QByteArrayLiteral("abcdefgh"));

    QVERIFY(capture.truncated());
    QCOMPARE(capture.retainedBytes(), QByteArrayLiteral("efgh"));
  }

  void handlesZeroLimit() {
    GuiProcessOutputCapture capture(0);
    capture.append(QByteArrayLiteral("discarded"));

    QVERIFY(capture.truncated());
    QVERIFY(capture.retainedBytes().isEmpty());
    QVERIFY(capture.text().contains(QStringLiteral("truncated")));
  }
};

QTEST_APPLESS_MAIN(GuiProcessOutputCaptureTests)
#include "GuiProcessOutputCaptureTests.moc"
