#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

class SvgSymbolImageProvider final : public QQuickImageProvider {
public:
  SvgSymbolImageProvider();

  QImage requestImage(const QString &id, QSize *size,
                      const QSize &requestedSize) override;

private:
  QMutex m_cacheMutex;
  QHash<QString, QImage> m_cache;
};
