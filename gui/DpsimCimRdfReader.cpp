#include "DpsimCimRdfReader.h"

#include <QFile>
#include <QMetaType>
#include <QXmlStreamReader>

namespace DpsimCimRdfReader {
namespace {

QString localAttribute(const QXmlStreamAttributes &attributes,
                       const QString &name) {
  for (const auto &attribute : attributes)
    if (attribute.name().toString() == name ||
        attribute.qualifiedName().toString().endsWith(QLatin1Char(':') + name))
      return attribute.value().toString();
  return {};
}

void setError(Result *result, const QString &title, const QString &message,
              const QString &guidance) {
  result->errorTitle = title;
  result->errorMessage = message;
  result->errorGuidance = guidance;
}

bool isGenericEquipmentType(const QString &type) {
  return type == QStringLiteral("Equipment") ||
         type == QStringLiteral("ConductingEquipment") ||
         type == QStringLiteral("PowerSystemResource") ||
         type == QStringLiteral("IdentifiedObject");
}

} // namespace

QString cleanReference(QString value) {
  value = value.trimmed();
  if (value.startsWith(QLatin1Char('#')))
    value.remove(0, 1);
  return value;
}

Result readFiles(const QStringList &paths) {
  Result result;
  for (const QString &path : paths) {
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
      setError(&result, QStringLiteral("Could not read CIM file"),
               QStringLiteral("%1: %2").arg(path, input.errorString()),
               QStringLiteral(
                   "Choose readable CIM RDF/XML or CGMES XML profile files."));
      return result;
    }
    QXmlStreamReader xml(&input);
    QString objectId, objectType;
    QVariantMap fields;
    int objectDepth = -1;
    int depth = 0;
    while (!xml.atEnd()) {
      xml.readNext();
      if (xml.isStartElement()) {
        ++depth;
        if (xml.name() == QStringLiteral("RDF")) {
          for (const QXmlStreamNamespaceDeclaration &declaration :
               xml.namespaceDeclarations()) {
            const QString namespaceUri =
                declaration.namespaceUri().toString().toLower();
            const QString schema =
                namespaceUri.contains(QStringLiteral("cim-schema-cim16"))
                    ? QStringLiteral("CIM16")
                : (namespaceUri.endsWith(QStringLiteral("/cim100#")) ||
                   namespaceUri.endsWith(QStringLiteral("/cim100")))
                    ? QStringLiteral("CIM100")
                    : QString{};
            if (!schema.isEmpty() && !result.observedSchemas.contains(schema))
              result.observedSchemas.push_back(schema);
          }
        }
        const QString id =
            localAttribute(xml.attributes(), QStringLiteral("ID"));
        const QString about =
            localAttribute(xml.attributes(), QStringLiteral("about"));
        if (objectDepth < 0 && (!id.isEmpty() || !about.isEmpty())) {
          objectId = cleanReference(id.isEmpty() ? about : id);
          objectType = xml.name().toString();
          fields.clear();
          objectDepth = depth;
        } else if (objectDepth >= 0 && depth == objectDepth + 1) {
          QString key = xml.name().toString();
          const qsizetype dot = key.lastIndexOf(QLatin1Char('.'));
          if (dot >= 0)
            key = key.mid(dot + 1);
          QString value =
              localAttribute(xml.attributes(), QStringLiteral("resource"));
          if (value.isEmpty())
            value =
                localAttribute(xml.attributes(), QStringLiteral("resourceURI"));
          if (value.isEmpty())
            value = localAttribute(xml.attributes(), QStringLiteral("value"));
          if (value.isEmpty()) {
            value = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            --depth;
          }
          value = cleanReference(value);
          if (!fields.contains(key)) {
            fields.insert(key, value);
          } else {
            const QVariant existing = fields.value(key);
            QVariantList values;
            if (existing.metaType().id() == QMetaType::QVariantList) {
              values = existing.toList();
            } else {
              // QString is convertible to QVariantList (one QChar per
              // element) in Qt. Do not use toList() on scalar CIM fields:
              // repeated Model.profile values would otherwise be split into
              // individual characters and scalar references/numbers could be
              // corrupted in the same way.
              values.push_back(existing);
            }
            if (values.isEmpty())
              values.push_back(fields.value(key));
            values.push_back(value);
            fields.insert(key, values);
          }
        }
      } else if (xml.isEndElement()) {
        if (objectDepth == depth) {
          if (!objectId.isEmpty()) {
            Object &object = result.objects[objectId];
            if (object.type.isEmpty() || (isGenericEquipmentType(object.type) &&
                                          !isGenericEquipmentType(objectType)))
              object.type = objectType;
            for (auto field = fields.cbegin(); field != fields.cend(); ++field)
              object.fields.insert(field.key(), field.value());
          }
          objectId.clear();
          objectType.clear();
          fields.clear();
          objectDepth = -1;
        }
        --depth;
      }
    }
    if (xml.hasError()) {
      setError(&result, QStringLiteral("Invalid CIM XML"),
               QStringLiteral("%1: %2").arg(path, xml.errorString()),
               QStringLiteral("Check that all selected CIM profile files are "
                              "well-formed RDF/XML."));
      return result;
    }
  }
  return result;
}

} // namespace DpsimCimRdfReader
