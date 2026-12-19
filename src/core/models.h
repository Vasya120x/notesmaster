#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

enum class NodeType { RichText, Markdown, Code, Spreadsheet };

QString nodeTypeToString(NodeType type);
NodeType nodeTypeFromString(const QString &value);

enum class ContentEncoding { Plain, Encrypted };

QString contentEncodingToString(ContentEncoding encoding);
ContentEncoding contentEncodingFromString(const QString &value);

qint64 nowTs();

struct Book {
    qint64 id = -1;
    QString name = QString::fromUtf8("Новый раздел");
    QString icon = QString::fromUtf8("\xF0\x9F\x93\x92");
    int sortOrder = 0;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
};

struct Node {
    qint64 id = -1;
    qint64 bookId = 0;
    qint64 parentId = -1;
    QString title = QString::fromUtf8("Без названия");
    NodeType nodeType = NodeType::RichText;
    QString icon;
    int rating = 0;
    bool isFavorite = false;
    int sortOrder = 0;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
    QString content;
    ContentEncoding contentEncoding = ContentEncoding::Plain;

    bool isRoot() const { return parentId < 0; }
};

struct Tag {
    qint64 id = -1;
    QString name;
    QString color = QStringLiteral("#888888");
};

struct SearchResult {
    qint64 nodeId = -1;
    qint64 bookId = -1;
    QString bookName;
    QString title;
    QString snippet;
    double rank = 0.0;
};

struct TreeNodeView {
    Node node;
    QVector<TreeNodeView> children;
    QVector<Tag> tags;
};