// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <QString>

#include <functional>

class SingleInstanceGuard final {
public:
  enum class Outcome { Primary, ExistingActivated, ExistingUnreachable, Error };

  explicit SingleInstanceGuard(const QString &instanceId);

  Outcome acquire();
  void setActivationHandler(std::function<void()> handler);
  QString errorString() const { return m_error; }

private:
  void listenForActivation();

  QString m_serverName;
  QString m_lockDirectory;
  QLockFile m_lock;
  QLocalServer m_server;
  std::function<void()> m_activationHandler;
  bool m_activationPending = false;
  QString m_error;
};
