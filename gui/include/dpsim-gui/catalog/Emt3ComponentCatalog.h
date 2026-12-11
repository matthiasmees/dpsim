#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

QVariantList emt3ComponentCatalog();
QVariantMap emt3ComponentDescriptor(const QString &kind);
QVariantMap emt3ComponentDefaultParameters(const QString &kind,
                                           double nominalVoltageV);
