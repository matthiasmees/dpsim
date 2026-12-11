// SPDX-License-Identifier: MPL-2.0

#include "SingleInstanceGuard.h"

#include "GuiPaths.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QThread>

#include <utility>

namespace {
QString runtimeDirectory() {
  return GuiPaths::runtimeDirectoryFromLocations(
      QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation),
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
      QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
      QStandardPaths::writableLocation(QStandardPaths::TempLocation));
}

QString socketName(const QString &instanceId) {
  const QString identityRoot =
      GuiPaths::singleInstanceIdentityRootFromLocations(
          QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
          QStandardPaths::writableLocation(
              QStandardPaths::AppLocalDataLocation),
          QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
          QStandardPaths::writableLocation(QStandardPaths::TempLocation));
  const QString identity = QDir(identityRoot).filePath(instanceId);
  const QByteArray digest =
      QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256)
          .toHex()
          .left(16);
  return QStringLiteral("dpsim-gui-%1").arg(QString::fromLatin1(digest));
}
} // namespace

SingleInstanceGuard::SingleInstanceGuard(const QString &instanceId)
    : m_serverName(socketName(instanceId)), m_lockDirectory(runtimeDirectory()),
      m_lock(m_lockDirectory.isEmpty()
                 ? QString{}
                 : QDir(m_lockDirectory).filePath(m_serverName + ".lock")) {}

SingleInstanceGuard::Outcome SingleInstanceGuard::acquire() {
  if (m_lockDirectory.isEmpty()) {
    m_error = QStringLiteral(
        "No writable user directory is available for the instance lock.");
    return Outcome::Error;
  }
  const QString lockDirectory = QFileInfo(m_lock.fileName()).absolutePath();
  if (!QDir().mkpath(lockDirectory)) {
    m_error =
        QStringLiteral("Could not create the single-instance lock folder.");
    return Outcome::Error;
  }

  if (!m_lock.tryLock(0) && m_lock.removeStaleLockFile() &&
      !m_lock.tryLock(0)) {
    m_error = QStringLiteral("Could not acquire the single-instance lock.");
    return Outcome::Error;
  }

  if (m_lock.isLocked()) {
    QLocalServer::removeServer(m_serverName);
    if (!m_server.listen(m_serverName)) {
      m_error = m_server.errorString();
      m_lock.unlock();
      return Outcome::Error;
    }
    listenForActivation();
    return Outcome::Primary;
  }

  for (int attempt = 0; attempt < 10; ++attempt) {
    QLocalSocket client;
    client.connectToServer(m_serverName, QIODevice::WriteOnly);
    if (client.waitForConnected(100)) {
      client.write("activate\n");
      client.waitForBytesWritten(500);
      return Outcome::ExistingActivated;
    }
    QThread::msleep(50);
  }
  return Outcome::ExistingUnreachable;
}

void SingleInstanceGuard::setActivationHandler(std::function<void()> handler) {
  m_activationHandler = std::move(handler);
  if (m_activationPending && m_activationHandler) {
    m_activationPending = false;
    m_activationHandler();
  }
}

void SingleInstanceGuard::listenForActivation() {
  QObject::connect(
      &m_server, &QLocalServer::newConnection, &m_server, [this]() {
        while (QLocalSocket *client = m_server.nextPendingConnection()) {
          QObject::connect(client, &QLocalSocket::readyRead, client,
                           [this, client]() {
                             const QByteArray request = client->readAll();
                             if (request.trimmed() == "activate") {
                               if (m_activationHandler)
                                 m_activationHandler();
                               else
                                 m_activationPending = true;
                             }
                             client->disconnectFromServer();
                           });
          QObject::connect(client, &QLocalSocket::disconnected, client,
                           &QObject::deleteLater);
        }
      });
}
