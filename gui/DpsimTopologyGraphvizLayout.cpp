// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyGraphvizLayout.h"

#include <dpsim-models/Config.h>

#include <QByteArray>
#include <QMap>
#include <QString>

#include <algorithm>
#include <stdexcept>

#ifdef WITH_GRAPHVIZ
#include <graphviz/cgraph.h>
#include <graphviz/gvc.h>
#include <graphviz/types.h>
#endif

namespace DpsimTopologyGraphvizLayout {
#ifdef WITH_GRAPHVIZ
namespace {
void setGraphAttribute(Agraph_t *graph, const char *name, const char *value) {
  agsafeset(reinterpret_cast<Agobj_t *>(graph), const_cast<char *>(name),
            const_cast<char *>(value), const_cast<char *>(""));
}
} // namespace
#endif

Coordinates run(const QStringList &busIds,
                const QVector<Component> &components) {
#ifndef WITH_GRAPHVIZ
  Q_UNUSED(busIds);
  Q_UNUSED(components);
  return {};
#else
  GVC_t *context = gvContext();
  if (!context)
    throw std::runtime_error(
        "Graphviz could not initialize its layout context.");
  Agraph_t *graph =
      agopen(const_cast<char *>("dpsim_gui_layout"), Agundirected, nullptr);
  if (!graph) {
    gvFreeContext(context);
    throw std::runtime_error("Graphviz could not create the topology graph.");
  }

  setGraphAttribute(graph, "mode", "major");
  setGraphAttribute(graph, "overlap", "prism");
  setGraphAttribute(graph, "sep", "+20");
  setGraphAttribute(graph, "start", "42");
  const int layoutNodeCount = busIds.size() + components.size();
  const int majorIterations =
      std::clamp(70000 / std::max(1, layoutNodeCount), 120, 500);
  const QByteArray majorIterationText = QByteArray::number(majorIterations);
  setGraphAttribute(graph, "maxiter", majorIterationText.constData());
  setGraphAttribute(graph, "splines", "false");
  setGraphAttribute(graph, "outputorder", "nodesfirst");

  QMap<QString, Agnode_t *> nodes;
  QMap<QString, Agnode_t *> componentNodes;
  int nodeNumber = 0;
  for (const QString &id : busIds) {
    const QByteArray name =
        QByteArray("bus_") + QByteArray::number(nodeNumber++);
    Agnode_t *node = agnode(graph, const_cast<char *>(name.constData()), 1);
    if (!node)
      continue;
    nodes.insert(id, node);
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("shape"),
              const_cast<char *>("box"), const_cast<char *>("point"));
    agsafeset(reinterpret_cast<Agobj_t *>(node),
              const_cast<char *>("fixedsize"), const_cast<char *>("true"),
              const_cast<char *>("false"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("width"),
              const_cast<char *>("0.14"), const_cast<char *>("0.08"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("height"),
              const_cast<char *>("1.17"), const_cast<char *>("0.08"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("label"),
              const_cast<char *>(""), const_cast<char *>(""));
  }
  int edgeNumber = 0;
  int componentNumber = 0;
  for (const Component &component : components) {
    const bool hasFrom = nodes.contains(component.from);
    const bool hasTo = nodes.contains(component.to);
    const bool hasBus = nodes.contains(component.bus);
    if ((!hasFrom && !hasTo && !hasBus) ||
        (hasFrom && hasTo && component.from == component.to))
      continue;
    const QByteArray componentName =
        QByteArray("component_") + QByteArray::number(componentNumber++);
    Agnode_t *componentNode =
        agnode(graph, const_cast<char *>(componentName.constData()), 1);
    if (!componentNode)
      continue;
    componentNodes.insert(component.id, componentNode);
    agsafeset(reinterpret_cast<Agobj_t *>(componentNode),
              const_cast<char *>("shape"), const_cast<char *>("box"),
              const_cast<char *>("point"));
    agsafeset(reinterpret_cast<Agobj_t *>(componentNode),
              const_cast<char *>("fixedsize"), const_cast<char *>("true"),
              const_cast<char *>("false"));
    // Graphviz dimensions are in inches. Use the actual aspect ratio of the
    // PiLine SVG while reserving the full 100-unit IEC footprint otherwise.
    const bool piLine =
        component.kind == QStringLiteral("line") ||
        component.id.contains(QStringLiteral("line"), Qt::CaseInsensitive);
    const QByteArray width = QByteArray("1.39");
    const QByteArray height = piLine ? QByteArray("0.28") : QByteArray("1.39");
    agsafeset(
        reinterpret_cast<Agobj_t *>(componentNode), const_cast<char *>("width"),
        const_cast<char *>(width.constData()), const_cast<char *>("1.39"));
    agsafeset(reinterpret_cast<Agobj_t *>(componentNode),
              const_cast<char *>("height"),
              const_cast<char *>(height.constData()),
              const_cast<char *>("1.39"));
    agsafeset(reinterpret_cast<Agobj_t *>(componentNode),
              const_cast<char *>("label"), const_cast<char *>(""),
              const_cast<char *>(""));
    QVector<Agnode_t *> terminals;
    if (hasFrom)
      terminals.push_back(nodes.value(component.from));
    if (hasTo)
      terminals.push_back(nodes.value(component.to));
    if (hasBus && terminals.isEmpty())
      terminals.push_back(nodes.value(component.bus));
    for (Agnode_t *terminal : terminals) {
      const QByteArray key =
          QByteArray("terminal_") + QByteArray::number(edgeNumber++);
      Agedge_t *edge = agedge(graph, terminal, componentNode,
                              const_cast<char *>(key.constData()), 1);
      if (!edge)
        continue;
      const QString len = QString::number(3.5, 'f', 1);
      agsafeset(reinterpret_cast<Agobj_t *>(edge), const_cast<char *>("len"),
                const_cast<char *>(len.toUtf8().constData()),
                const_cast<char *>("3.5"));
      agsafeset(reinterpret_cast<Agobj_t *>(edge), const_cast<char *>("weight"),
                const_cast<char *>("2"), const_cast<char *>("1"));
    }
  }

  if (gvLayout(context, graph, "neato") != 0) {
    agclose(graph);
    gvFreeContext(context);
    throw std::runtime_error("Graphviz neato failed to arrange the network.");
  }
  Coordinates result;
  for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) {
    const pointf point = ND_coord(it.value());
    result.buses.insert(it.key(), QPointF(point.x, point.y));
  }
  for (auto it = componentNodes.cbegin(); it != componentNodes.cend(); ++it) {
    const pointf point = ND_coord(it.value());
    result.components.insert(it.key(), QPointF(point.x, point.y));
  }
  gvFreeLayout(context, graph);
  agclose(graph);
  gvFreeContext(context);
  if (result.buses.isEmpty())
    throw std::runtime_error("Graphviz returned no bus coordinates.");
  return result;
#endif
}

} // namespace DpsimTopologyGraphvizLayout
