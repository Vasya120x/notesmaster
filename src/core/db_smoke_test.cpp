#include "core/database.h"
#include "core/crypto.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>

static int g_failures = 0;
static QFile *g_log = nullptr;
static QTextStream *g_out = nullptr;

static void logLine(const QString &s) {
    if (g_out) {
        (*g_out) << s << "\n";
        g_out->flush();
    }
}

static void check(bool cond, const char *label) {
    if (cond) {
        logLine(QString::fromUtf8("PASS: %1").arg(label));
    } else {
        ++g_failures;
        logLine(QString::fromUtf8("FAIL: %1").arg(label));
    }
}

struct QSqlProbe {
    QString name;
    QSqlProbe() {
        name = QStringLiteral("probe_%1").arg(++g_probeCounter);
        db_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db_.setDatabaseName(QStringLiteral(":memory:"));
        db_.open();
    }
    ~QSqlProbe() {
        db_.close();
        QSqlDatabase::removeDatabase(name);
    }
    QSqlDatabase &db() { return db_; }
private:
    QSqlDatabase db_;
    static inline int g_probeCounter = 0;
};

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    const QString dir = QDir::tempPath() + QStringLiteral("/notesmaster_smoke");
    QDir().mkpath(dir);
    const QString dbPath = dir + QStringLiteral("/smoke.db");
    QFile::remove(dbPath);
    QFile::remove(dbPath + QStringLiteral(".tmp_db"));

    QFile logFile(dir + QStringLiteral("/result.log"));
    logFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    g_log = &logFile;
    QTextStream ts(&logFile);
    g_out = &ts;

    {
        Database db(dbPath);
        logLine(QString::fromUtf8("OPEN ERROR: [%1]").arg(db.errorMessage()));

        {
            QSqlProbe probe;
            QSqlQuery q(probe.db());
            q.exec(QStringLiteral(
                "CREATE VIRTUAL TABLE IF NOT EXISTS probe_fts USING fts5(x)"));
            logLine(QString::fromUtf8("FTS5 PROBE: [%1]").arg(q.lastError().text()));
        }

        check(db.isEncrypted() == false, "open plain db");
        check(db.errorMessage().isEmpty(), "no error on open");

        Book book = db.createBook(QString::fromUtf8("Моя книга"),
                                  QString::fromUtf8("\xF0\x9F\x93\x98"));
        logLine(QString::fromUtf8("book.id=%1 err=[%2]").arg(book.id).arg(db.errorMessage()));
        check(book.id > 0, "createBook returns id");

        QVector<Book> books = db.listBooks();
        check(books.size() == 1, "listBooks size 1");
        check(books.size() == 1 && books.at(0).name == QString::fromUtf8("Моя книга"),
              "book name");

        TreeNodeView tree = db.getBookTree(book.id);
        logLine(QString::fromUtf8("tree.children=%1").arg(tree.children.size()));
        check(tree.children.size() == 1, "default node created in book");
        const qint64 defaultNodeId = tree.children.size() ? tree.children.at(0).node.id : -1;
        check(defaultNodeId > 0, "default node id");

        Node child = db.createNode(book.id, defaultNodeId,
                                   QString::fromUtf8("Подзаметка"),
                                   NodeType::Markdown,
                                   QString::fromUtf8("Привет мир тест"));
        check(child.id > 0, "createNode returns id");
        check(child.parentId == defaultNodeId, "child parent set");

        db.setContent(child.id, QString::fromUtf8("Содержимое заметки про котов"));

        Node fetched = db.getNode(child.id);
        check(fetched.content == QString::fromUtf8("Содержимое заметки про котов"),
              "setContent round trip");
        check(fetched.nodeType == NodeType::Markdown, "node type persisted");

        db.setRating(child.id, 4);
        db.setFavorite(child.id, true);
        Node rated = db.getNode(child.id, false);
        check(rated.rating == 4, "rating persisted");
        check(rated.isFavorite, "favorite persisted");

        QVector<Node> favs = db.listFavorites();
        check(favs.size() == 1 && favs.at(0).id == child.id, "listFavorites");

        QVector<SearchResult> results = db.search(QString::fromUtf8("котов"));
        logLine(QString::fromUtf8("search results=%1 err=[%2]").arg(results.size()).arg(db.errorMessage()));
        check(!results.isEmpty(), "fts search finds node");
        bool foundChild = false;
        for (const SearchResult &r : results) {
            if (r.nodeId == child.id) {
                foundChild = true;
                break;
            }
        }
        check(foundChild, "search result matches child node");

        Tag tag = db.addTag(QString::fromUtf8("важное"), QStringLiteral("#ff0000"));
        check(tag.id > 0, "addTag returns id");
        db.tagNode(child.id, tag.id);
        QVector<Tag> nodeTags = db.getNodeTags(child.id);
        check(nodeTags.size() == 1 && nodeTags.at(0).name == QString::fromUtf8("важное"),
              "getNodeTags");
        QVector<Node> byTag = db.listNodesByTag(tag.id);
        check(byTag.size() == 1 && byTag.at(0).id == child.id, "listNodesByTag");

        db.setSetting(QStringLiteral("theme"), QStringLiteral("dark"));
        check(db.getSetting(QStringLiteral("theme")) == QStringLiteral("dark"),
              "settings round trip");

        QHash<QString, int> st = db.stats();
        check(st.value(QStringLiteral("books")) == 1, "stats books count");
        check(st.value(QStringLiteral("nodes")) == 2, "stats nodes count");
        check(st.value(QStringLiteral("tags")) == 1, "stats tags count");

        db.close();
    }

    {
        Database db(dbPath, QStringLiteral("secret123"));
        logLine(QString::fromUtf8("ENC OPEN ERROR: [%1]").arg(db.errorMessage()));
        check(db.isEncrypted(), "reopen with password");
        check(db.errorMessage().isEmpty(), "no error on encrypted open");

        QVector<Book> books = db.listBooks();
        check(books.size() == 1, "encrypted db keeps books");

        Node child = db.getNode(2);
        logLine(QString::fromUtf8("enc child.content=[%1]").arg(child.content));
        check(child.content == QString::fromUtf8("Содержимое заметки про котов"),
              "encrypted content round trip");

        db.close();
    }

    check(CryptoManager::isEncryptedFile(dbPath), "db file encrypted on disk");

    logLine(QString::fromUtf8("=== failures: %1 ===").arg(g_failures));
    g_out->flush();
    g_out = nullptr;
    logFile.close();
    return g_failures == 0 ? 0 : 1;
}