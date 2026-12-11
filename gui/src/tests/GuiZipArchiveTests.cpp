// SPDX-License-Identifier: MPL-2.0

#include "GuiZipArchive.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <zlib.h>

#include <stdexcept>

namespace {

struct TestEntry {
  QByteArray name;
  QByteArray contents;
  quint16 method = 0;
  bool corruptCrc = false;
};

void appendU16(QByteArray &bytes, quint16 value) {
  bytes.append(static_cast<char>(value & 0xff));
  bytes.append(static_cast<char>((value >> 8) & 0xff));
}

void appendU32(QByteArray &bytes, quint32 value) {
  appendU16(bytes, static_cast<quint16>(value & 0xffff));
  appendU16(bytes, static_cast<quint16>(value >> 16));
}

QByteArray rawDeflate(const QByteArray &input) {
  z_stream stream{};
  if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8,
                   Z_DEFAULT_STRATEGY) != Z_OK)
    qFatal("deflateInit2 failed");
  QByteArray output(static_cast<qsizetype>(deflateBound(
                        &stream, static_cast<uLong>(input.size()))),
                    Qt::Uninitialized);
  stream.next_in =
      reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
  stream.avail_in = static_cast<uInt>(input.size());
  stream.next_out = reinterpret_cast<Bytef *>(output.data());
  stream.avail_out = static_cast<uInt>(output.size());
  const int status = deflate(&stream, Z_FINISH);
  const qsizetype outputSize = static_cast<qsizetype>(stream.total_out);
  deflateEnd(&stream);
  if (status != Z_STREAM_END)
    qFatal("raw deflate failed");
  output.resize(outputSize);
  return output;
}

QByteArray makeZip(const QList<TestEntry> &entries) {
  QByteArray archive;
  struct CentralRecord {
    TestEntry entry;
    QByteArray compressed;
    quint32 crc = 0;
    quint32 localOffset = 0;
  };
  QList<CentralRecord> records;
  for (const TestEntry &entry : entries) {
    CentralRecord record;
    record.entry = entry;
    record.compressed =
        entry.method == 8 ? rawDeflate(entry.contents) : entry.contents;
    record.crc = static_cast<quint32>(
        crc32(0L, reinterpret_cast<const Bytef *>(entry.contents.constData()),
              static_cast<uInt>(entry.contents.size())));
    if (entry.corruptCrc)
      record.crc ^= 0x01010101u;
    record.localOffset = static_cast<quint32>(archive.size());

    appendU32(archive, 0x04034b50);
    appendU16(archive, 20);
    appendU16(archive, 1u << 11);
    appendU16(archive, entry.method);
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU32(archive, record.crc);
    appendU32(archive, static_cast<quint32>(record.compressed.size()));
    appendU32(archive, static_cast<quint32>(entry.contents.size()));
    appendU16(archive, static_cast<quint16>(entry.name.size()));
    appendU16(archive, 0);
    archive.append(entry.name);
    archive.append(record.compressed);
    records.push_back(record);
  }

  const quint32 centralOffset = static_cast<quint32>(archive.size());
  for (const CentralRecord &record : records) {
    appendU32(archive, 0x02014b50);
    appendU16(archive, 20);
    appendU16(archive, 20);
    appendU16(archive, 1u << 11);
    appendU16(archive, record.entry.method);
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU32(archive, record.crc);
    appendU32(archive, static_cast<quint32>(record.compressed.size()));
    appendU32(archive, static_cast<quint32>(record.entry.contents.size()));
    appendU16(archive, static_cast<quint16>(record.entry.name.size()));
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU32(archive, 0);
    appendU32(archive, record.localOffset);
    archive.append(record.entry.name);
  }
  const quint32 centralSize =
      static_cast<quint32>(archive.size()) - centralOffset;
  appendU32(archive, 0x06054b50);
  appendU16(archive, 0);
  appendU16(archive, 0);
  appendU16(archive, static_cast<quint16>(records.size()));
  appendU16(archive, static_cast<quint16>(records.size()));
  appendU32(archive, centralSize);
  appendU32(archive, centralOffset);
  appendU16(archive, 0);
  return archive;
}

QString writeArchive(QTemporaryDir &temporary, const QByteArray &bytes) {
  const QString path = temporary.filePath(QStringLiteral("profiles.zip"));
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
    return {};
  return path;
}

} // namespace

class GuiZipArchiveTests : public QObject {
  Q_OBJECT

private slots:
  void extractsStoredProfilesAndSkipsOtherFiles() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QByteArray profile("<rdf:RDF>stored profile</rdf:RDF>");
    const QString archivePath = writeArchive(
        temporary, makeZip({{"README.txt", "unrelated", 0},
                            {"network\\Equipment.XML", profile, 0}}));
    QVERIFY(!archivePath.isEmpty());
    const QString destination = temporary.filePath(QStringLiteral("out"));
    const QStringList paths =
        GuiZipArchive::extractCimProfiles(archivePath, destination);
    QCOMPARE(paths.size(), 1);
    QCOMPARE(
        paths.first(),
        QDir(destination).filePath(QStringLiteral("network/Equipment.XML")));
    QFile extracted(paths.first());
    QVERIFY(extracted.open(QIODevice::ReadOnly));
    QCOMPARE(extracted.readAll(), profile);
  }

  void extractsDeflatedProfiles() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QByteArray profile(
        "<rdf:RDF>deflated profile with repeated data</rdf:RDF>");
    const QString archivePath = writeArchive(
        temporary, makeZip({{"profiles/StateVariables.rdf", profile, 8}}));
    QVERIFY(!archivePath.isEmpty());
    const QStringList paths = GuiZipArchive::extractCimProfiles(
        archivePath, temporary.filePath(QStringLiteral("out")));
    QCOMPARE(paths.size(), 1);
    QFile extracted(paths.first());
    QVERIFY(extracted.open(QIODevice::ReadOnly));
    QCOMPARE(extracted.readAll(), profile);
  }

  void extractsProfilesFromNestedCimArchives() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QByteArray profile("<rdf:RDF>nested profile</rdf:RDF>");
    const QByteArray innerArchive = makeZip({{"EQ/Equipment.xml", profile, 8}});
    const QString archivePath = writeArchive(
        temporary, makeZip({{"nested/test-case.zip", innerArchive, 0}}));
    QVERIFY(!archivePath.isEmpty());
    const QString destination = temporary.filePath(QStringLiteral("out"));
    const QStringList paths =
        GuiZipArchive::extractCimProfiles(archivePath, destination);
    QCOMPARE(paths.size(), 1);
    QFile extracted(paths.first());
    QVERIFY(extracted.open(QIODevice::ReadOnly));
    QCOMPARE(extracted.readAll(), profile);
  }

  void rejectsTraversalAndCorruptProfiles() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString traversalPath =
        writeArchive(temporary, makeZip({{"../outside.xml", "unsafe", 0}}));
    QVERIFY_THROWS_EXCEPTION(
        std::runtime_error,
        GuiZipArchive::extractCimProfiles(
            traversalPath,
            temporary.filePath(QStringLiteral("out-traversal"))));

    const QString corruptPath =
        writeArchive(temporary, makeZip({{"profile.xml", "bad crc", 0, true}}));
    QVERIFY_THROWS_EXCEPTION(
        std::runtime_error,
        GuiZipArchive::extractCimProfiles(
            corruptPath, temporary.filePath(QStringLiteral("out-corrupt"))));
  }

  void rejectsArchivesWithoutProfiles() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString archivePath =
        writeArchive(temporary, makeZip({{"readme.txt", "no profile", 0}}));
    QVERIFY_THROWS_EXCEPTION(
        std::runtime_error,
        GuiZipArchive::extractCimProfiles(
            archivePath, temporary.filePath(QStringLiteral("out-empty"))));
  }
};

QTEST_GUILESS_MAIN(GuiZipArchiveTests)
#include "GuiZipArchiveTests.moc"
