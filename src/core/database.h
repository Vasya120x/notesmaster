#pragma once

#include <QHash>
#include <QSqlDatabase>
#include <QString>
#include <QVector>

#include "core/models.h"

class Database {
public:
    explicit Database(const QString &path, const QString &password = QString());
    ~Database();

    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open(const QString &path, const QString &password = QString());
    void close();
    void flush();
    QString saveAs(const QString &newPath, const QString &password = QString());
    void setPassword(const QString &password);
    QString password() const { return m_password; }
    bool isEncrypted() const { return !m_password.isEmpty(); }
    QString errorMessage() const { return m_error; }
    QString path() const { return m_path; }

    Book createBook(const QString &name = QString::fromUtf8("Новый раздел"),
                    const QString &icon = QString::fromUtf8("\xF0\x9F\x93\x92"));
    QVector<Book> listBooks();
    void renameBook(qint64 bookId, const QString &name,
                    const QString &icon = QString());
    void deleteBook(qint64 bookId);
    void reorderBooks(const QVector<qint64> &orderedIds);

    Node createNode(qint64 bookId, qint64 parentId,
                    const QString &title = QString::fromUtf8("Без названия"),
                    NodeType nodeType = NodeType::RichText,
                    const QString &body = QString());
    Node getNode(qint64 nodeId, bool withContent = true);
    void setContent(qint64 nodeId, const QString &body,
                    ContentEncoding encoding = ContentEncoding::Plain);
    void renameNode(qint64 nodeId, const QString &title);
    void setNodeType(qint64 nodeId, NodeType nodeType);
    void setRating(qint64 nodeId, int rating);
    void setFavorite(qint64 nodeId, bool favorite);
    QVector<Node> listFavorites();
    QVector<qint64> getDescendantIds(qint64 nodeId);
    void moveNode(qint64 nodeId, qint64 newParentId, qint64 beforeNodeId = -1);
    void deleteNode(qint64 nodeId);
    TreeNodeView getBookTree(qint64 bookId);
    TreeNodeView getSubtree(qint64 nodeId);

    Tag addTag(const QString &name, const QString &color = QStringLiteral("#888888"));
    void renameTag(qint64 tagId, const QString &name, const QString &color = QString());
    void deleteTag(qint64 tagId);
    QVector<Tag> listTags();
    void tagNode(qint64 nodeId, qint64 tagId);
    void untagNode(qint64 nodeId, qint64 tagId);
    QVector<Tag> getNodeTags(qint64 nodeId);
    QVector<Node> listNodesByTag(qint64 tagId);

    int rebuildFtsIndex();
    QVector<SearchResult> search(const QString &query, qint64 bookId = -1,
                                 int limit = 200);

    QString getSetting(const QString &key, const QString &defaultValue = QString());
    void setSetting(const QString &key, const QString &value);
    QHash<QString, QString> allSettings();
    QHash<QString, int> stats();

private:
    void connectDb();
    void closeConn();
    void migrate();
    void checkpoint();

    static Node rowToNode(const QSqlQuery &q);
    static Book rowToBook(const QSqlQuery &q);
    static Tag rowToTag(const QSqlQuery &q);

    Node createNodeLocked(qint64 bookId, qint64 parentId, const QString &title,
                          NodeType nodeType, const QString &body);
    void ftsUpsert(qint64 nodeId, qint64 bookId, const QString &title,
                   const QString &body);
    void ftsDelete(qint64 nodeId);
    void attachContent(Node &node);

    QString m_path;
    QString m_tmpPath;
    QString m_workPath;
    QString m_password;
    QString m_error;
    QString m_connName;
    QSqlDatabase m_db;
};