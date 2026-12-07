// SPDX-License-Identifier: MPL-2.0

#include "GuiZipArchive.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include <zlib.h>

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace GuiZipArchive {
namespace {

constexpr quint32 EndOfCentralDirectorySignature = 0x06054b50;
constexpr quint32 CentralDirectorySignature = 0x02014b50;
constexpr quint32 LocalFileHeaderSignature = 0x04034b50;
constexpr quint16 StoredMethod = 0;
constexpr quint16 DeflateMethod = 8;
constexpr quint16 Utf8Flag = 1u << 11;
constexpr quint16 EncryptedFlag = 1u;
constexpr quint64 MaximumArchiveBytes = 1024ull * 1024ull * 1024ull;
constexpr quint64 MaximumCentralDirectoryBytes = 16ull * 1024ull * 1024ull;
constexpr quint32 MaximumArchiveEntries = 8192;
constexpr quint32 MaximumProfileEntries = 2048;
constexpr quint64 MaximumProfileBytes = 128ull * 1024ull * 1024ull;
constexpr quint64 MaximumTotalProfileBytes = 512ull * 1024ull * 1024ull;
constexpr int MaximumNestedArchiveDepth = 2;

[[noreturn]] void fail(const QString &message) {
  throw std::runtime_error(message.toStdString());
}

quint16 readU16(const QByteArray &bytes, qsizetype offset) {
  if (offset < 0 || offset + 2 > bytes.size())
    fail(QStringLiteral("The ZIP directory is truncated."));
  const auto *data = reinterpret_cast<const uchar *>(bytes.constData());
  return static_cast<quint16>(data[offset]) |
         (static_cast<quint16>(data[offset + 1]) << 8);
}

quint32 readU32(const QByteArray &bytes, qsizetype offset) {
  if (offset < 0 || offset + 4 > bytes.size())
    fail(QStringLiteral("The ZIP directory is truncated."));
  const auto *data = reinterpret_cast<const uchar *>(bytes.constData());
  return static_cast<quint32>(data[offset]) |
         (static_cast<quint32>(data[offset + 1]) << 8) |
         (static_cast<quint32>(data[offset + 2]) << 16) |
         (static_cast<quint32>(data[offset + 3]) << 24);
}

QByteArray readAt(QFile &file, quint64 offset, quint64 size, quint64 fileSize) {
  if (offset > fileSize || size > fileSize - offset ||
      size > static_cast<quint64>(std::numeric_limits<qsizetype>::max()) ||
      !file.seek(static_cast<qint64>(offset)))
    fail(QStringLiteral("The ZIP archive contains an invalid file offset."));
  const QByteArray bytes = file.read(static_cast<qint64>(size));
  if (static_cast<quint64>(bytes.size()) != size)
    fail(QStringLiteral("The ZIP archive ended unexpectedly."));
  return bytes;
}

QString safeProfilePath(const QByteArray &nameBytes, bool utf8) {
  QString path =
      utf8 ? QString::fromUtf8(nameBytes) : QString::fromLocal8Bit(nameBytes);
  path.replace(QLatin1Char('\\'), QLatin1Char('/'));
  if (path.isEmpty() || path.contains(QLatin1Char(':')) ||
      path.startsWith(QLatin1Char('/')) ||
      (path.size() >= 2 && path[1] == QLatin1Char(':')))
    fail(QStringLiteral("The ZIP archive contains an absolute profile path."));
  const QStringList parts = path.split(QLatin1Char('/'), Qt::KeepEmptyParts);
  for (const QString &part : parts)
    if (part == QStringLiteral("..") || part == QStringLiteral("."))
      fail(
          QStringLiteral("The ZIP archive contains a traversal profile path."));
  const QString cleaned = QDir::cleanPath(path);
  if (cleaned == QStringLiteral("..") ||
      cleaned.startsWith(QStringLiteral("../")))
    fail(QStringLiteral("The ZIP archive contains a traversal profile path."));
  return cleaned;
}

QByteArray inflateRaw(const QByteArray &compressed, quint32 expectedSize) {
  if (expectedSize > MaximumProfileBytes)
    fail(QStringLiteral(
        "A CGMES profile exceeds the 128 MiB uncompressed limit."));
  QByteArray output;
  output.reserve(static_cast<qsizetype>(expectedSize));
  z_stream stream{};
  stream.next_in =
      reinterpret_cast<Bytef *>(const_cast<char *>(compressed.constData()));
  stream.avail_in = static_cast<uInt>(compressed.size());
  if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
    fail(QStringLiteral("Could not initialize ZIP deflate decompression."));

  QByteArray chunk(64 * 1024, Qt::Uninitialized);
  int status = Z_OK;
  while (status == Z_OK) {
    stream.next_out = reinterpret_cast<Bytef *>(chunk.data());
    stream.avail_out = static_cast<uInt>(chunk.size());
    status = inflate(&stream, Z_NO_FLUSH);
    const qsizetype produced = chunk.size() - stream.avail_out;
    if (output.size() + produced >
        static_cast<qsizetype>(MaximumProfileBytes)) {
      inflateEnd(&stream);
      fail(QStringLiteral(
          "A CGMES profile exceeds the 128 MiB uncompressed limit."));
    }
    output.append(chunk.constData(), produced);
  }
  const bool complete = status == Z_STREAM_END && stream.avail_in == 0 &&
                        output.size() == static_cast<qsizetype>(expectedSize);
  inflateEnd(&stream);
  if (!complete)
    fail(QStringLiteral("A compressed CGMES profile is corrupt or truncated."));
  return output;
}

struct Entry {
  QString path;
  bool nestedArchive = false;
  quint16 flags = 0;
  quint16 method = 0;
  quint32 crc = 0;
  quint32 compressedSize = 0;
  quint32 uncompressedSize = 0;
  quint32 localHeaderOffset = 0;
};

QStringList profileEntries(QFile &archive, quint64 fileSize,
                           quint64 &centralDirectoryOffset,
                           quint64 &centralDirectorySize) {
  constexpr quint64 eocdMinimumSize = 22;
  constexpr quint64 maxCommentSize = 65535;
  if (fileSize < eocdMinimumSize)
    fail(QStringLiteral("The selected file is not a valid ZIP archive."));
  const quint64 tailSize = std::min(fileSize, eocdMinimumSize + maxCommentSize);
  const QByteArray tail =
      readAt(archive, fileSize - tailSize, tailSize, fileSize);
  qsizetype eocdOffset = -1;
  for (qsizetype i = tail.size() - eocdMinimumSize; i >= 0; --i) {
    if (readU32(tail, i) != EndOfCentralDirectorySignature)
      continue;
    const quint16 commentLength = readU16(tail, i + 20);
    if (static_cast<quint64>(i) + eocdMinimumSize + commentLength ==
        static_cast<quint64>(tail.size())) {
      eocdOffset = i;
      break;
    }
  }
  if (eocdOffset < 0)
    fail(QStringLiteral("The ZIP archive is missing its directory record."));

  const quint16 diskNumber = readU16(tail, eocdOffset + 4);
  const quint16 directoryDisk = readU16(tail, eocdOffset + 6);
  const quint16 diskEntries = readU16(tail, eocdOffset + 8);
  const quint16 totalEntries = readU16(tail, eocdOffset + 10);
  const quint32 directorySize = readU32(tail, eocdOffset + 12);
  centralDirectorySize = directorySize;
  centralDirectoryOffset = readU32(tail, eocdOffset + 16);
  if (diskNumber != 0 || directoryDisk != 0 || diskEntries != totalEntries)
    fail(QStringLiteral("Multi-disk ZIP archives are not supported."));
  if (totalEntries == std::numeric_limits<quint16>::max() ||
      directorySize == std::numeric_limits<quint32>::max() ||
      centralDirectoryOffset == std::numeric_limits<quint32>::max())
    fail(
        QStringLiteral("ZIP64 archives are not supported for CGMES profiles."));
  if (totalEntries > MaximumArchiveEntries)
    fail(QStringLiteral("The ZIP archive contains too many entries."));
  if (directorySize > MaximumCentralDirectoryBytes)
    fail(QStringLiteral("The ZIP central directory exceeds the 16 MiB limit."));
  if (centralDirectoryOffset + directorySize >
      fileSize - tailSize + static_cast<quint64>(eocdOffset))
    fail(QStringLiteral("The ZIP archive has an invalid central directory."));

  const QByteArray directory =
      readAt(archive, centralDirectoryOffset, directorySize, fileSize);
  QStringList paths;
  quint64 cursor = 0;
  for (quint32 index = 0; index < totalEntries; ++index) {
    if (cursor + 46 > static_cast<quint64>(directory.size()) ||
        readU32(directory, static_cast<qsizetype>(cursor)) !=
            CentralDirectorySignature)
      fail(QStringLiteral("The ZIP central directory is malformed."));
    const qsizetype offset = static_cast<qsizetype>(cursor);
    const quint16 nameLength = readU16(directory, offset + 28);
    const quint16 extraLength = readU16(directory, offset + 30);
    const quint16 commentLength = readU16(directory, offset + 32);
    const quint64 recordLength =
        46ull + nameLength + extraLength + commentLength;
    if (cursor + recordLength > static_cast<quint64>(directory.size()))
      fail(QStringLiteral("The ZIP central directory is truncated."));
    const QByteArray nameBytes = directory.mid(offset + 46, nameLength);
    const bool directoryEntry =
        nameBytes.endsWith('/') || nameBytes.endsWith('\\');
    const QString path =
        safeProfilePath(nameBytes, readU16(directory, offset + 8) & Utf8Flag);
    if (!directoryEntry &&
        (path.endsWith(QStringLiteral(".xml"), Qt::CaseInsensitive) ||
         path.endsWith(QStringLiteral(".rdf"), Qt::CaseInsensitive) ||
         path.endsWith(QStringLiteral(".zip"), Qt::CaseInsensitive)))
      paths.push_back(path);
    cursor += recordLength;
  }
  if (cursor != static_cast<quint64>(directory.size()))
    fail(QStringLiteral("The ZIP central directory has trailing data."));
  if (paths.size() > static_cast<qsizetype>(MaximumProfileEntries))
    fail(QStringLiteral("The ZIP archive contains too many CGMES profiles."));
  return paths;
}

QList<Entry> readProfileEntries(QFile &archive, quint64 fileSize) {
  quint64 centralDirectoryOffset = 0;
  quint64 centralDirectorySize = 0;
  const QStringList profilePaths = profileEntries(
      archive, fileSize, centralDirectoryOffset, centralDirectorySize);
  if (profilePaths.isEmpty())
    fail(QStringLiteral("The ZIP archive contains no XML or RDF profiles."));

  const QByteArray tail =
      readAt(archive, centralDirectoryOffset, centralDirectorySize, fileSize);
  QList<Entry> entries;
  QSet<QString> uniquePaths;
  quint64 cursor = 0;
  while (cursor + 46 <= static_cast<quint64>(tail.size())) {
    if (readU32(tail, static_cast<qsizetype>(cursor)) !=
        CentralDirectorySignature)
      break;
    const qsizetype offset = static_cast<qsizetype>(cursor);
    const quint16 nameLength = readU16(tail, offset + 28);
    const quint16 extraLength = readU16(tail, offset + 30);
    const quint16 commentLength = readU16(tail, offset + 32);
    const quint64 recordLength =
        46ull + nameLength + extraLength + commentLength;
    if (cursor + recordLength > static_cast<quint64>(tail.size()))
      fail(QStringLiteral("The ZIP central directory is truncated."));
    const bool utf8 = readU16(tail, offset + 8) & Utf8Flag;
    const QByteArray nameBytes = tail.mid(offset + 46, nameLength);
    const bool directoryEntry =
        nameBytes.endsWith('/') || nameBytes.endsWith('\\');
    const QString path = safeProfilePath(nameBytes, utf8);
    const bool isProfile =
        !directoryEntry &&
        (path.endsWith(QStringLiteral(".xml"), Qt::CaseInsensitive) ||
         path.endsWith(QStringLiteral(".rdf"), Qt::CaseInsensitive));
    const bool isNestedArchive =
        !directoryEntry && path.endsWith(QStringLiteral(".zip"),
                                          Qt::CaseInsensitive);
    if (isProfile || isNestedArchive) {
      if (uniquePaths.contains(path))
        fail(QStringLiteral(
            "The ZIP archive contains duplicate profile paths."));
      uniquePaths.insert(path);
      Entry entry;
      entry.path = path;
      entry.nestedArchive = isNestedArchive;
      entry.flags = readU16(tail, offset + 8);
      entry.method = readU16(tail, offset + 10);
      entry.crc = readU32(tail, offset + 16);
      entry.compressedSize = readU32(tail, offset + 20);
      entry.uncompressedSize = readU32(tail, offset + 24);
      entry.localHeaderOffset = readU32(tail, offset + 42);
      if (entry.compressedSize == std::numeric_limits<quint32>::max() ||
          entry.uncompressedSize == std::numeric_limits<quint32>::max() ||
          entry.localHeaderOffset == std::numeric_limits<quint32>::max())
        fail(QStringLiteral("ZIP64 profile entries are not supported."));
      entries.push_back(entry);
    }
    cursor += recordLength;
  }
  if (cursor != static_cast<quint64>(tail.size()))
    fail(
        QStringLiteral("The ZIP central directory has invalid trailing data."));
  return entries;
}

QByteArray extractEntry(QFile &archive, quint64 fileSize, const Entry &entry) {
  if (entry.flags & EncryptedFlag)
    fail(QStringLiteral("Encrypted ZIP profiles are not supported."));
  if (entry.uncompressedSize > MaximumProfileBytes)
    fail(QStringLiteral(
        "A CGMES profile exceeds the 128 MiB uncompressed limit."));
  if (entry.compressedSize > MaximumProfileBytes + 1024 * 1024)
    fail(
        QStringLiteral("A compressed CGMES profile exceeds the 129 MiB limit."));
  if (entry.method != StoredMethod && entry.method != DeflateMethod)
    fail(QStringLiteral(
        "A CGMES profile uses an unsupported ZIP compression method."));
  const QByteArray localHeader =
      readAt(archive, entry.localHeaderOffset, 30, fileSize);
  if (readU32(localHeader, 0) != LocalFileHeaderSignature ||
      readU16(localHeader, 8) != entry.method)
    fail(QStringLiteral("A CGMES profile has an invalid local ZIP header."));
  const quint16 nameLength = readU16(localHeader, 26);
  const quint16 extraLength = readU16(localHeader, 28);
  const quint64 dataOffset = static_cast<quint64>(entry.localHeaderOffset) +
                             30 + nameLength + extraLength;
  const QByteArray compressed =
      readAt(archive, dataOffset, entry.compressedSize, fileSize);
  QByteArray output;
  if (entry.method == StoredMethod) {
    if (entry.compressedSize != entry.uncompressedSize)
      fail(QStringLiteral("A stored CGMES profile has inconsistent sizes."));
    output = compressed;
  } else {
    output = inflateRaw(compressed, entry.uncompressedSize);
  }
  if (static_cast<quint32>(
          crc32(0L, reinterpret_cast<const Bytef *>(output.constData()),
                static_cast<uInt>(output.size()))) != entry.crc)
    fail(QStringLiteral("A CGMES profile failed its ZIP CRC check."));
  return output;
}

} // namespace

namespace {
QStringList extractCimProfilesRecursive(const QString &archivePath,
                                        const QString &destination, int depth,
                                        quint64 &totalProfileBytes) {
  QFile archive(archivePath);
  if (!archive.open(QIODevice::ReadOnly))
    fail(QStringLiteral("Could not read the ZIP archive: %1")
             .arg(archive.errorString()));
  const quint64 fileSize = static_cast<quint64>(archive.size());
  if (fileSize > MaximumArchiveBytes)
    fail(QStringLiteral("The ZIP archive exceeds the 1 GiB size limit."));
  const QList<Entry> entries = readProfileEntries(archive, fileSize);
  if (entries.isEmpty())
    fail(QStringLiteral("The ZIP archive contains no XML/RDF profiles or "
                        "nested CIM archives."));
  QStringList extractedPaths;
  for (const Entry &entry : entries) {
    const QByteArray contents = extractEntry(archive, fileSize, entry);
    const QString outputPath = QDir(destination).filePath(entry.path);
    const QFileInfo outputInfo(outputPath);
    const QString destinationPath =
        QDir::cleanPath(QDir(destination).absolutePath());
    const QString absoluteOutputPath =
        QDir::cleanPath(outputInfo.absoluteFilePath());
    const QString relativeOutputPath = QDir::fromNativeSeparators(
        QDir(destinationPath).relativeFilePath(absoluteOutputPath));
    if (QDir::isAbsolutePath(relativeOutputPath) ||
        relativeOutputPath == QStringLiteral("..") ||
        relativeOutputPath.startsWith(QStringLiteral("../")))
      fail(
          QStringLiteral("A CGMES profile path escapes its temporary folder."));
    if (!QDir().mkpath(outputInfo.absolutePath()))
      fail(QStringLiteral(
          "Could not create a folder for extracted CIM archive contents."));
    QFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        output.write(contents) != contents.size())
      fail(QStringLiteral("Could not write extracted CIM archive content: %1")
               .arg(output.errorString()));
    output.close();
    if (entry.nestedArchive) {
      if (depth >= MaximumNestedArchiveDepth)
        fail(QStringLiteral("Nested CIM archives exceed the supported depth."));
      const QString nestedDestination = outputPath + QStringLiteral(".profiles");
      const QStringList nestedProfiles = extractCimProfilesRecursive(
          outputPath, nestedDestination, depth + 1, totalProfileBytes);
      extractedPaths.append(nestedProfiles);
      QFile::remove(outputPath);
    } else {
      if (entry.uncompressedSize > MaximumTotalProfileBytes -
                                       totalProfileBytes)
        fail(QStringLiteral(
            "CIM profiles in this archive exceed the 512 MiB total limit."));
      totalProfileBytes += entry.uncompressedSize;
      extractedPaths.push_back(outputPath);
    }
  }
  return extractedPaths;
}
} // namespace

QStringList extractCimProfiles(const QString &archivePath,
                               const QString &destination) {
  quint64 totalProfileBytes = 0;
  return extractCimProfilesRecursive(archivePath, destination, 0,
                                    totalProfileBytes);
}

} // namespace GuiZipArchive
