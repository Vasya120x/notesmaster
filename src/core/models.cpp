#include "core/models.h"

QString nodeTypeToString(NodeType type) {
    switch (type) {
    case NodeType::RichText: return QStringLiteral("richtext");
    case NodeType::Markdown: return QStringLiteral("markdown");
    case NodeType::Code: return QStringLiteral("code");
    case NodeType::Spreadsheet: return QStringLiteral("spreadsheet");
    }
    return QStringLiteral("richtext");
}

NodeType nodeTypeFromString(const QString &value) {
    if (value == QLatin1String("markdown")) return NodeType::Markdown;
    if (value == QLatin1String("code")) return NodeType::Code;
    if (value == QLatin1String("spreadsheet")) return NodeType::Spreadsheet;
    return NodeType::RichText;
}

QString contentEncodingToString(ContentEncoding encoding) {
    return encoding == ContentEncoding::Encrypted
        ? QStringLiteral("encrypted")
        : QStringLiteral("plain");
}

ContentEncoding contentEncodingFromString(const QString &value) {
    return value == QLatin1String("encrypted")
        ? ContentEncoding::Encrypted
        : ContentEncoding::Plain;
}

qint64 nowTs() {
    return QDateTime::currentSecsSinceEpoch();
}