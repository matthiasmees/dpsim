// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QHash>
#include <QRectF>
#include <QVector>

#include <cmath>
#include <utility>

namespace DpsimTopologySpatialIndex {

template <typename Payload> class RectangleIndex {
public:
  explicit RectangleIndex(double bucketSize = 256.0)
      : m_bucketSize(bucketSize) {}

  void insert(const QRectF &bounds, Payload payload) {
    const int index = m_entries.size();
    m_entries.push_back({bounds, std::move(payload)});
    m_lastVisited.push_back(0);
    const int left = bucketCoordinate(bounds.left());
    const int right = bucketCoordinate(bounds.right());
    const int top = bucketCoordinate(bounds.top());
    const int bottom = bucketCoordinate(bounds.bottom());
    for (int x = left; x <= right; ++x)
      for (int y = top; y <= bottom; ++y)
        m_buckets[bucketKey(x, y)].push_back(index);
  }

  template <typename Predicate, typename Intersection>
  bool intersectsAny(const QRectF &query, Predicate &&matchesPayload,
                     Intersection &&intersects) const {
    const quint64 generation = nextGeneration();
    const int left = bucketCoordinate(query.left());
    const int right = bucketCoordinate(query.right());
    const int top = bucketCoordinate(query.top());
    const int bottom = bucketCoordinate(query.bottom());
    for (int x = left; x <= right; ++x) {
      for (int y = top; y <= bottom; ++y) {
        const auto bucket = m_buckets.constFind(bucketKey(x, y));
        if (bucket == m_buckets.cend())
          continue;
        for (const int index : bucket.value()) {
          if (m_lastVisited[index] == generation)
            continue;
          m_lastVisited[index] = generation;
          const Entry &entry = m_entries[index];
          if (matchesPayload(entry.payload) && intersects(query, entry.bounds))
            return true;
        }
      }
    }
    return false;
  }

  template <typename Predicate>
  bool intersectsAny(const QRectF &query, Predicate &&matchesPayload) const {
    return intersectsAny(query, std::forward<Predicate>(matchesPayload),
                         [](const QRectF &left, const QRectF &right) {
                           return left.intersects(right);
                         });
  }

private:
  struct Entry {
    QRectF bounds;
    Payload payload;
  };

  int bucketCoordinate(double coordinate) const {
    return static_cast<int>(std::floor(coordinate / m_bucketSize));
  }

  static qint64 bucketKey(int x, int y) {
    return static_cast<qint64>(
        (static_cast<quint64>(static_cast<quint32>(x)) << 32) |
        static_cast<quint32>(y));
  }

  quint64 nextGeneration() const {
    ++m_generation;
    if (m_generation == 0) {
      m_lastVisited.fill(0);
      ++m_generation;
    }
    return m_generation;
  }

  double m_bucketSize;
  QVector<Entry> m_entries;
  QHash<qint64, QVector<int>> m_buckets;
  mutable QVector<quint64> m_lastVisited;
  mutable quint64 m_generation = 0;
};

} // namespace DpsimTopologySpatialIndex
