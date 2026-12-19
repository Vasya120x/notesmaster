#include "core/database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QSqlError>
#include <QStringList>
#include <QUuid>
#include <QVariant>

#include "core/crypto.h"

static QStringList splitSqlStatements(const QString &sql) {
    QStringList out;
    QString cur;
    int depth = 0;
    int i = 0;
    const int n = sql.size();
    auto isWord = [](QChar c) { return c.isLetterOrNumber() || c == QLatin1Char('_'); };
    while (i < n) {
        const QChar c = sql.at(i);
        const QChar nx = (i + 1 < n) ? sql.at(i + 1) : QChar();
        if (c == QLatin1Char('-') && nx == QLatin1Char('-')) {
            while (i < n && sql.at(i) != QLatin1Char('\n')) {
                cur += sql.at(i);
                ++i;
            }
            continue;
        }
        if (c == QLatin1Char('/') && nx == QLatin1Char('*')) {
            cur += c;
            ++i;
            cur += nx;
            ++i;
            while (i < n) {
                const QChar a = sql.at(i);
                const QChar b = (i + 1 < n) ? sql.at(i + 1) : QChar();
                cur += a;
                ++i;
                if (a == QLatin1Char('*') && b == QLatin1Char('/')) {
                    cur += b;
                    ++i;
                    break;
                }
            }
            continue;
        }
        if (c == QLatin1Char('\'') || c == QLatin1Char('"')) {
            const QChar quote = c;
            cur += c;
            ++i;
            while (i < n) {
                const QChar a = sql.at(i);
                const QChar b = (i + 1 < n) ? sql.at(i + 1) : QChar();
                cur += a;
                ++i;
                if (a == quote) {
                    if (b == quote) {
                        cur += b;
                        ++i;
                    } else {
                        break;
                    }
                }
            }
            continue;
        }
        if (isWord(c)) {
            int j = i;
            QString word;
            while (j < n && isWord(sql.at(j))) {
                word += sql.at(j);
                ++j;
            }
            cur += word;
            const QString up = word.toUpper();
            if (up == QLatin1String("BEGIN")) {
                ++depth;
            } else if (up == QLatin1String("END") && depth > 0) {
                --depth;
            }
            i = j;
            continue;
        }
        if (c == QLatin1Char(';') && depth == 0) {
            const QString t = cur.trimmed();
            if (!t.isEmpty()) {
                out << t;
            }
            cur.clear();
            ++i;
            continue;
        }
        cur += c;
        ++i;
    }
    const QString t = cur.trimmed();
    if (!t.isEmpty()) {
        out << t;
    }
    return out;
}
namespace {

constexpr int kSchemaVersion = 1;

const char *kSchemaSql = R"SQL(
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS books (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL DEFAULT 'Новый раздел',
    icon        TEXT    NOT NULL DEFAULT '📒',
    sort_order  INTEGER NOT NULL DEFAULT 0,
    created_at  INTEGER NOT NULL,
    updated_at  INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS nodes (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    book_id     INTEGER NOT NULL REFERENCES books(id) ON DELETE CASCADE,
    parent_id   INTEGER REFERENCES nodes(id) ON DELETE CASCADE,
    title       TEXT    NOT NULL DEFAULT 'Без названия',
    node_type   TEXT    NOT NULL DEFAULT 'richtext'
                CHECK (node_type IN ('richtext','markdown','code','spreadsheet')),
    icon        TEXT    NOT NULL DEFAULT '',
    rating      INTEGER NOT NULL DEFAULT 0 CHECK (rating BETWEEN 0 AND 5),
    is_favorite INTEGER NOT NULL DEFAULT 0 CHECK (is_favorite IN (0,1)),
    sort_order  INTEGER NOT NULL DEFAULT 0,
    created_at  INTEGER NOT NULL,
    updated_at  INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_nodes_book   ON nodes(book_id);
CREATE INDEX IF NOT EXISTS idx_nodes_parent ON nodes(parent_id);

CREATE TABLE IF NOT EXISTS node_content (
    node_id   INTEGER PRIMARY KEY REFERENCES nodes(id) ON DELETE CASCADE,
    body      BLOB    NOT NULL DEFAULT '',
    encoding  TEXT    NOT NULL DEFAULT 'plain' CHECK (encoding IN ('plain','encrypted')),
    updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS tags (
    id    INTEGER PRIMARY KEY AUTOINCREMENT,
    name  TEXT NOT NULL UNIQUE COLLATE NOCASE,
    color TEXT NOT NULL DEFAULT '#888888'
);

CREATE TABLE IF NOT EXISTS node_tags (
    node_id INTEGER NOT NULL REFERENCES nodes(id) ON DELETE CASCADE,
    tag_id  INTEGER NOT NULL REFERENCES tags(id)  ON DELETE CASCADE,
    PRIMARY KEY (node_id, tag_id)
);

CREATE TABLE IF NOT EXISTS settings (
    key   TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE VIRTUAL TABLE IF NOT EXISTS nodes_fts USING fts5(
    node_id UNINDEXED,
    book_id UNINDEXED,
    title,
    body,
    tokenize = 'unicode61 remove_diacritics 2'
);
)SQL";

int nextConnIndex() {
    static int counter = 0;
    return ++counter;
}

}

Database::Database(const QString &path, const QString &password) {
    open(path, password);
}

Database::~Database() {
    if (m_db.isValid() && m_db.isOpen()) {
        try {
            close();
        } catch (const std::exception &) {
        }
    }
}

bool Database::open(const QString &path, const QString &password) {
    m_path = path;
    m_password = password;
    m_error.clear();

    if (!m_password.isEmpty()) {
        m_tmpPath = m_path + QStringLiteral(".tmp_db");
        if (CryptoManager::isEncryptedFile(m_path)) {
            try {
                CryptoManager::decryptDbFile(m_path, m_tmpPath, m_password);
            } catch (const std::exception &e) {
                m_error = QString::fromUtf8(e.what());
                return false;
            }
        } else if (QFile::exists(m_path)) {
            if (!QFile::copy(m_path, m_tmpPath)) {
                m_error = QString::fromUtf8("Не удалось скопировать файл базы");
                return false;
            }
        }
        m_workPath = m_tmpPath;
    } else {
        if (CryptoManager::isEncryptedFile(m_path)) {
            m_error = QString::fromUtf8("Файл базы зашифрован — требуется пароль");
            return false;
        }
        m_tmpPath = m_path;
        m_workPath = m_path;
    }

    connectDb();
    return m_db.isOpen();
}

void Database::connectDb() {
    if (m_db.isValid()) {
        QSqlDatabase::removeDatabase(m_connName);
    }
    m_connName = QStringLiteral("notesmaster_db_%1").arg(nextConnIndex());
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connName);
    m_db.setDatabaseName(m_workPath);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return;
    }
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    q.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    q.exec(QStringLiteral("PRAGMA synchronous = NORMAL"));
    migrate();
}

void Database::migrate() {
    QSqlQuery q(m_db);
    qint64 version = 0;
    if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next()) {
        version = q.value(0).toLongLong();
    }
    const QStringList statements = splitSqlStatements(QString::fromUtf8(kSchemaSql));
    for (const QString &stmt : statements) {
        if (!q.exec(stmt)) {
            m_error = q.lastError().text();
            return;
        }
    }
    if (version < kSchemaVersion) {
        q.exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion));
    }
}

void Database::checkpoint() {
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE)"));
}

void Database::closeConn() {
    checkpoint();
    m_db.close();
}

void Database::close() {
    closeConn();
    if (!m_password.isEmpty()) {
        CryptoManager::encryptDbFile(m_workPath, m_path, m_password);
        QFile::remove(m_tmpPath);
    }
}

void Database::flush() {
    closeConn();
    if (!m_password.isEmpty()) {
        CryptoManager::encryptDbFile(m_workPath, m_path, m_password);
    }
    connectDb();
}
QString Database::saveAs(const QString &newPath, const QString &password) {
    const QString oldTmp = m_tmpPath;
    closeConn();

    if (!password.isEmpty()) {
        CryptoManager::encryptDbFile(m_workPath, newPath, password);
        m_tmpPath = newPath + QStringLiteral(".tmp_db");
        CryptoManager::decryptDbFile(newPath, m_tmpPath, password);
        m_workPath = m_tmpPath;
        m_password = password;
    } else {
        QFile::remove(newPath);
        QFile::copy(m_workPath, newPath);
        m_tmpPath = newPath;
        m_workPath = newPath;
        m_password.clear();
    }

    m_path = newPath;
    if (oldTmp != m_tmpPath) {
        QFile::remove(oldTmp);
    }
    connectDb();
    return m_path;
}

void Database::setPassword(const QString &password) {
    const QString oldTmp = m_tmpPath;
    closeConn();

    if (!password.isEmpty()) {
        m_tmpPath = m_path + QStringLiteral(".tmp_db");
        CryptoManager::encryptDbFile(m_workPath, m_path, password);
        m_workPath = m_tmpPath;
        if (oldTmp != m_tmpPath) {
            QFile::remove(oldTmp);
        }
        m_password = password;
    } else {
        QFile::remove(m_path);
        QFile::copy(m_workPath, m_path);
        m_workPath = m_path;
        m_tmpPath = m_path;
        QFile::remove(oldTmp);
        m_password.clear();
    }
    connectDb();
}

Node Database::rowToNode(const QSqlQuery &q) {
    Node node;
    node.id = q.value(0).toLongLong();
    node.bookId = q.value(1).toLongLong();
    const QVariant parent = q.value(2);
    node.parentId = parent.isNull() ? -1 : parent.toLongLong();
    node.title = q.value(3).toString();
    node.nodeType = nodeTypeFromString(q.value(4).toString());
    node.icon = q.value(5).toString();
    node.rating = q.value(6).toInt();
    node.isFavorite = q.value(7).toInt() != 0;
    node.sortOrder = q.value(8).toInt();
    node.createdAt = q.value(9).toLongLong();
    node.updatedAt = q.value(10).toLongLong();
    return node;
}

Book Database::rowToBook(const QSqlQuery &q) {
    Book book;
    book.id = q.value(0).toLongLong();
    book.name = q.value(1).toString();
    book.icon = q.value(2).toString();
    book.sortOrder = q.value(3).toInt();
    book.createdAt = q.value(4).toLongLong();
    book.updatedAt = q.value(5).toLongLong();
    return book;
}

Tag Database::rowToTag(const QSqlQuery &q) {
    Tag tag;
    tag.id = q.value(0).toLongLong();
    tag.name = q.value(1).toString();
    tag.color = q.value(2).toString();
    return tag;
}

Book Database::createBook(const QString &name, const QString &icon) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT COALESCE(MAX(sort_order)+1, 0) FROM books"));
    q.exec();
    q.next();
    const int order = q.value(0).toInt();
    q.prepare(QStringLiteral(
        "INSERT INTO books(name, icon, sort_order, created_at, updated_at)"
        " VALUES (?,?,?,?,?)"));
    q.addBindValue(name);
    q.addBindValue(icon);
    q.addBindValue(order);
    q.addBindValue(now);
    q.addBindValue(now);
    q.exec();
    Book book;
    book.id = q.lastInsertId().toLongLong();
    book.name = name;
    book.icon = icon;
    book.sortOrder = order;
    book.createdAt = now;
    book.updatedAt = now;
    createNodeLocked(book.id, -1, QString::fromUtf8("Заметка 1"),
                     NodeType::RichText, QString());
    m_db.commit();
    return book;
}

QVector<Book> Database::listBooks() {
    QVector<Book> books;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT * FROM books ORDER BY sort_order, id"));
    while (q.next()) {
        books.append(rowToBook(q));
    }
    return books;
}

void Database::renameBook(qint64 bookId, const QString &name,
                          const QString &icon) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    if (icon.isNull()) {
        q.prepare(QStringLiteral(
            "UPDATE books SET name=?, updated_at=? WHERE id=?"));
        q.addBindValue(name);
        q.addBindValue(now);
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "UPDATE books SET name=?, icon=?, updated_at=? WHERE id=?"));
        q.addBindValue(name);
        q.addBindValue(icon);
        q.addBindValue(now);
        q.addBindValue(bookId);
    }
    q.exec();
    m_db.commit();
}

void Database::deleteBook(qint64 bookId) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id FROM nodes WHERE book_id=?"));
    q.addBindValue(bookId);
    q.exec();
    QVector<qint64> nodeIds;
    while (q.next()) {
        nodeIds.append(q.value(0).toLongLong());
    }
    q.prepare(QStringLiteral("DELETE FROM books WHERE id=?"));
    q.addBindValue(bookId);
    q.exec();
    for (qint64 nid : nodeIds) {
        ftsDelete(nid);
    }
    m_db.commit();
}

void Database::reorderBooks(const QVector<qint64> &orderedIds) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE books SET sort_order=? WHERE id=?"));
    for (int idx = 0; idx < orderedIds.size(); ++idx) {
        q.bindValue(0, idx);
        q.bindValue(1, orderedIds.at(idx));
        q.exec();
    }
    m_db.commit();
}
Node Database::createNodeLocked(qint64 bookId, qint64 parentId,
                                const QString &title, NodeType nodeType,
                                const QString &body) {
    const qint64 now = nowTs();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT COALESCE(MAX(sort_order)+1, 0) FROM nodes WHERE parent_id IS ?"));
    if (parentId < 0) {
        q.addBindValue(QVariant());
    } else {
        q.addBindValue(parentId);
    }
    q.exec();
    q.next();
    const int order = q.value(0).toInt();
    q.prepare(QStringLiteral(
        "INSERT INTO nodes(book_id, parent_id, title, node_type, sort_order,"
        " created_at, updated_at) VALUES (?,?,?,?,?,?,?)"));
    q.addBindValue(bookId);
    if (parentId < 0) {
        q.addBindValue(QVariant());
    } else {
        q.addBindValue(parentId);
    }
    q.addBindValue(title);
    q.addBindValue(nodeTypeToString(nodeType));
    q.addBindValue(order);
    q.addBindValue(now);
    q.addBindValue(now);
    q.exec();
    const qint64 nodeId = q.lastInsertId().toLongLong();
    q.prepare(QStringLiteral(
        "INSERT INTO node_content(node_id, body, encoding, updated_at)"
        " VALUES (?, ?, 'plain', ?)"));
    q.addBindValue(nodeId);
    q.addBindValue(body.toUtf8());
    q.addBindValue(now);
    q.exec();
    ftsUpsert(nodeId, bookId, title, body);
    Node node;
    node.id = nodeId;
    node.bookId = bookId;
    node.parentId = parentId;
    node.title = title;
    node.nodeType = nodeType;
    node.sortOrder = order;
    node.createdAt = now;
    node.updatedAt = now;
    node.content = body;
    return node;
}

Node Database::createNode(qint64 bookId, qint64 parentId, const QString &title,
                          NodeType nodeType, const QString &body) {
    m_db.transaction();
    Node node = createNodeLocked(bookId, parentId, title, nodeType, body);
    m_db.commit();
    return node;
}

void Database::attachContent(Node &node) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT body, encoding FROM node_content WHERE node_id=?"));
    q.addBindValue(node.id);
    if (!q.exec() || !q.next()) {
        return;
    }
    node.contentEncoding = contentEncodingFromString(q.value(1).toString());
    node.content = QString::fromUtf8(q.value(0).toByteArray());
}

Node Database::getNode(qint64 nodeId, bool withContent) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT * FROM nodes WHERE id=?"));
    q.addBindValue(nodeId);
    if (!q.exec() || !q.next()) {
        return Node{};
    }
    Node node = rowToNode(q);
    if (withContent) {
        attachContent(node);
    }
    return node;
}
void Database::setContent(qint64 nodeId, const QString &body,
                          ContentEncoding encoding) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT book_id, title FROM nodes WHERE id=?"));
    q.addBindValue(nodeId);
    q.exec();
    if (!q.next()) {
        m_db.rollback();
        return;
    }
    const qint64 bookId = q.value(0).toLongLong();
    const QString title = q.value(1).toString();
    q.prepare(QStringLiteral(
        "INSERT INTO node_content(node_id, body, encoding, updated_at)"
        " VALUES (?,?,?,?) ON CONFLICT(node_id) DO UPDATE SET"
        " body=excluded.body, encoding=excluded.encoding,"
        " updated_at=excluded.updated_at"));
    q.addBindValue(nodeId);
    q.addBindValue(body.toUtf8());
    q.addBindValue(contentEncodingToString(encoding));
    q.addBindValue(now);
    q.exec();
    q.prepare(QStringLiteral("UPDATE nodes SET updated_at=? WHERE id=?"));
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    if (encoding == ContentEncoding::Plain) {
        ftsUpsert(nodeId, bookId, title, body);
    } else {
        ftsDelete(nodeId);
    }
    m_db.commit();
}

void Database::renameNode(qint64 nodeId, const QString &title) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE nodes SET title=?, updated_at=? WHERE id=?"));
    q.addBindValue(title);
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    q.prepare(QStringLiteral("SELECT book_id FROM nodes WHERE id=?"));
    q.addBindValue(nodeId);
    q.exec();
    if (!q.next()) {
        m_db.commit();
        return;
    }
    const qint64 bookId = q.value(0).toLongLong();
    q.prepare(QStringLiteral(
        "SELECT body, encoding FROM node_content WHERE node_id=?"));
    q.addBindValue(nodeId);
    q.exec();
    if (q.next() && q.value(1).toString() == QLatin1String("plain")) {
        ftsUpsert(nodeId, bookId, title, QString::fromUtf8(q.value(0).toByteArray()));
    }
    m_db.commit();
}

void Database::setNodeType(qint64 nodeId, NodeType nodeType) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE nodes SET node_type=?, updated_at=? WHERE id=?"));
    q.addBindValue(nodeTypeToString(nodeType));
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    m_db.commit();
}

void Database::setRating(qint64 nodeId, int rating) {
    if (rating < 0 || rating > 5) {
        return;
    }
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE nodes SET rating=?, updated_at=? WHERE id=?"));
    q.addBindValue(rating);
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    m_db.commit();
}

void Database::setFavorite(qint64 nodeId, bool favorite) {
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE nodes SET is_favorite=?, updated_at=? WHERE id=?"));
    q.addBindValue(favorite ? 1 : 0);
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    m_db.commit();
}

QVector<Node> Database::listFavorites() {
    QVector<Node> nodes;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral(
        "SELECT * FROM nodes WHERE is_favorite=1 ORDER BY updated_at DESC"));
    while (q.next()) {
        nodes.append(rowToNode(q));
    }
    return nodes;
}

QVector<qint64> Database::getDescendantIds(qint64 nodeId) {
    QVector<qint64> ids;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "WITH RECURSIVE subtree(id) AS ("
        "  SELECT id FROM nodes WHERE parent_id = ?"
        "  UNION ALL"
        "  SELECT n.id FROM nodes n JOIN subtree s ON n.parent_id = s.id)"
        " SELECT id FROM subtree"));
    q.addBindValue(nodeId);
    q.exec();
    while (q.next()) {
        ids.append(q.value(0).toLongLong());
    }
    return ids;
}
void Database::moveNode(qint64 nodeId, qint64 newParentId, qint64 beforeNodeId) {
    Q_UNUSED(beforeNodeId);
    if (newParentId >= 0) {
        if (newParentId == nodeId || getDescendantIds(nodeId).contains(newParentId)) {
            return;
        }
    }
    const qint64 now = nowTs();
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE nodes SET parent_id=?, updated_at=? WHERE id=?"));
    if (newParentId < 0) {
        q.addBindValue(QVariant());
    } else {
        q.addBindValue(newParentId);
    }
    q.addBindValue(now);
    q.addBindValue(nodeId);
    q.exec();
    q.prepare(QStringLiteral(
        "SELECT id FROM nodes WHERE parent_id IS ? AND id != ?"
        " ORDER BY sort_order, id"));
    if (newParentId < 0) {
        q.addBindValue(QVariant());
    } else {
        q.addBindValue(newParentId);
    }
    q.addBindValue(nodeId);
    q.exec();
    QVector<qint64> siblingIds;
    while (q.next()) {
        siblingIds.append(q.value(0).toLongLong());
    }
    q.prepare(QStringLiteral("UPDATE nodes SET sort_order=? WHERE id=?"));
    for (int idx = 0; idx < siblingIds.size(); ++idx) {
        q.bindValue(0, idx);
        q.bindValue(1, siblingIds.at(idx));
        q.exec();
    }
    m_db.commit();
}

void Database::deleteNode(qint64 nodeId) {
    QVector<qint64> nodeIds;
    nodeIds.append(nodeId);
    nodeIds.append(getDescendantIds(nodeId));
    m_db.transaction();
    for (qint64 nid : nodeIds) {
        ftsDelete(nid);
    }
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM nodes WHERE id=?"));
    q.addBindValue(nodeId);
    q.exec();
    m_db.commit();
}

TreeNodeView Database::getBookTree(qint64 bookId) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT * FROM nodes WHERE book_id=? ORDER BY sort_order, id"));
    q.addBindValue(bookId);
    q.exec();
    QVector<TreeNodeView> views;
    QVector<qint64> rowIds;
    while (q.next()) {
        TreeNodeView view;
        view.node = rowToNode(q);
        rowIds.append(view.node.id);
        views.append(view);
    }
    QHash<qint64, int> indexById;
    for (int i = 0; i < views.size(); ++i) {
        indexById.insert(rowIds.at(i), i);
    }
    QVector<int> rootIdx;
    for (int i = 0; i < views.size(); ++i) {
        views[i].tags = getNodeTags(views[i].node.id);
        const qint64 parentId = views[i].node.parentId;
        if (parentId >= 0 && indexById.contains(parentId)) {
            views[indexById.value(parentId)].children.append(views[i]);
        } else {
            rootIdx.append(i);
        }
    }
    TreeNodeView root;
    root.node.id = -1;
    root.node.bookId = bookId;
    root.node.title = QStringLiteral("__root__");
    for (int i : rootIdx) {
        root.children.append(views[i]);
    }
    return root;
}

TreeNodeView Database::getSubtree(qint64 nodeId) {
    const Node node = getNode(nodeId);
    TreeNodeView view;
    if (node.id < 0)
        return view;
    view.node = node;
    view.tags = getNodeTags(nodeId);

    const TreeNodeView bookTree = getBookTree(node.bookId);
    struct Finder {
        static bool find(const TreeNodeView &current, qint64 id,
                         TreeNodeView &out) {
            if (current.node.id == id) {
                out.children = current.children;
                return true;
            }
            for (const TreeNodeView &child : current.children) {
                if (find(child, id, out))
                    return true;
            }
            return false;
        }
    };
    Finder::find(bookTree, nodeId, view);
    return view;
}

Tag Database::addTag(const QString &name, const QString &color) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO tags(name, color) VALUES (?,?)"
        " ON CONFLICT(name) DO UPDATE SET color=excluded.color"));
    q.addBindValue(name);
    q.addBindValue(color);
    q.exec();
    q.prepare(QStringLiteral("SELECT * FROM tags WHERE name=? COLLATE NOCASE"));
    q.addBindValue(name);
    q.exec();
    q.next();
    Tag tag = rowToTag(q);
    m_db.commit();
    return tag;
}

void Database::renameTag(qint64 tagId, const QString &name, const QString &color) {
    m_db.transaction();
    QSqlQuery q(m_db);
    if (color.isNull()) {
        q.prepare(QStringLiteral("UPDATE tags SET name=? WHERE id=?"));
        q.addBindValue(name);
        q.addBindValue(tagId);
    } else {
        q.prepare(QStringLiteral("UPDATE tags SET name=?, color=? WHERE id=?"));
        q.addBindValue(name);
        q.addBindValue(color);
        q.addBindValue(tagId);
    }
    q.exec();
    m_db.commit();
}

void Database::deleteTag(qint64 tagId) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM tags WHERE id=?"));
    q.addBindValue(tagId);
    q.exec();
    m_db.commit();
}

QVector<Tag> Database::listTags() {
    QVector<Tag> tags;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT * FROM tags ORDER BY name COLLATE NOCASE"));
    while (q.next()) {
        tags.append(rowToTag(q));
    }
    return tags;
}

void Database::tagNode(qint64 nodeId, qint64 tagId) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO node_tags(node_id, tag_id) VALUES (?,?)"));
    q.addBindValue(nodeId);
    q.addBindValue(tagId);
    q.exec();
    m_db.commit();
}

void Database::untagNode(qint64 nodeId, qint64 tagId) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "DELETE FROM node_tags WHERE node_id=? AND tag_id=?"));
    q.addBindValue(nodeId);
    q.addBindValue(tagId);
    q.exec();
    m_db.commit();
}

QVector<Tag> Database::getNodeTags(qint64 nodeId) {
    QVector<Tag> tags;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT t.* FROM tags t JOIN node_tags nt ON t.id = nt.tag_id"
        " WHERE nt.node_id=? ORDER BY t.name COLLATE NOCASE"));
    q.addBindValue(nodeId);
    q.exec();
    while (q.next()) {
        tags.append(rowToTag(q));
    }
    return tags;
}

QVector<Node> Database::listNodesByTag(qint64 tagId) {
    QVector<Node> nodes;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT n.* FROM nodes n JOIN node_tags nt ON n.id = nt.node_id"
        " WHERE nt.tag_id=? ORDER BY n.updated_at DESC"));
    q.addBindValue(tagId);
    q.exec();
    while (q.next()) {
        nodes.append(rowToNode(q));
    }
    return nodes;
}
void Database::ftsUpsert(qint64 nodeId, qint64 bookId, const QString &title,
                         const QString &body) {
    ftsDelete(nodeId);
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO nodes_fts(node_id, book_id, title, body) VALUES (?,?,?,?)"));
    q.addBindValue(nodeId);
    q.addBindValue(bookId);
    q.addBindValue(title);
    q.addBindValue(body);
    q.exec();
}

void Database::ftsDelete(qint64 nodeId) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM nodes_fts WHERE node_id=?"));
    q.addBindValue(nodeId);
    q.exec();
}

int Database::rebuildFtsIndex() {
    int count = 0;
    m_db.transaction();
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("DELETE FROM nodes_fts"));
    QSqlQuery q2(m_db);
    q2.exec(QStringLiteral(
        "SELECT n.id, n.book_id, n.title, c.body, c.encoding"
        " FROM nodes n LEFT JOIN node_content c ON c.node_id = n.id"));
    while (q2.next()) {
        if (q2.value(4).toString() == QLatin1String("encrypted")) {
            continue;
        }
        const QString body = QString::fromUtf8(q2.value(3).toByteArray());
        ftsUpsert(q2.value(0).toLongLong(), q2.value(1).toLongLong(),
                  q2.value(2).toString(), body);
        ++count;
    }
    m_db.commit();
    return count;
}

QVector<SearchResult> Database::search(const QString &query, qint64 bookId,
                                       int limit) {
    QVector<SearchResult> results;
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return results;
    }
    QString sql = QStringLiteral(
        "SELECT f.node_id, f.book_id, b.name AS book_name, n.title,"
        "       snippet(nodes_fts, 2, '<mark>', '</mark>', ' … ', 12) AS snip,"
        "       bm25(nodes_fts, 5.0, 1.0) AS rank"
        " FROM nodes_fts f"
        " JOIN nodes n ON n.id = f.node_id"
        " JOIN books b ON b.id = f.book_id"
        " WHERE nodes_fts MATCH ?");
    if (bookId >= 0) {
        sql += QStringLiteral(" AND f.book_id = ?");
    }
    sql += QStringLiteral(" ORDER BY rank LIMIT ?");
    QSqlQuery q(m_db);
    q.prepare(sql);
    q.addBindValue(trimmed);
    if (bookId >= 0) {
        q.addBindValue(bookId);
    }
    q.addBindValue(limit);
    q.exec();
    while (q.next()) {
        SearchResult r;
        r.nodeId = q.value(0).toLongLong();
        r.bookId = q.value(1).toLongLong();
        r.bookName = q.value(2).toString();
        r.title = q.value(3).toString();
        r.snippet = q.value(4).toString();
        r.rank = q.value(5).toDouble();
        results.append(r);
    }
    return results;
}

QString Database::getSetting(const QString &key, const QString &defaultValue) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key=?"));
    q.addBindValue(key);
    if (q.exec() && q.next()) {
        return q.value(0).toString();
    }
    return defaultValue;
}

void Database::setSetting(const QString &key, const QString &value) {
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO settings(key, value) VALUES (?,?)"
        " ON CONFLICT(key) DO UPDATE SET value=excluded.value"));
    q.addBindValue(key);
    q.addBindValue(value);
    q.exec();
    m_db.commit();
}

QHash<QString, QString> Database::allSettings() {
    QHash<QString, QString> settings;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT key, value FROM settings"));
    while (q.next()) {
        settings.insert(q.value(0).toString(), q.value(1).toString());
    }
    return settings;
}

QHash<QString, int> Database::stats() {
    QHash<QString, int> result;
    const char *tables[] = {"books", "nodes", "tags", "nodes_fts"};
    for (const char *table : tables) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM %1").arg(QLatin1String(table)));
        if (q.exec() && q.next()) {
            result.insert(QLatin1String(table), q.value(0).toInt());
        }
    }
    return result;
}