#pragma once

#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QWidget>

class Database;

class SearchAndTagsPanel : public QWidget {
    Q_OBJECT
public:
    explicit SearchAndTagsPanel(Database *db, QWidget *parent = nullptr);

    void setCurrentNode(qint64 nodeId);
    void reloadTags();
    QLineEdit *searchEdit() const { return m_searchEdit; }

signals:
    void noteSelected(qint64 nodeId);

private slots:
    void runSearch();
    void onResultClicked(QListWidgetItem *item);
    void onTagClicked(QListWidgetItem *item);
    void addTagToCurrent();

private:
    void addResultItem(qint64 nodeId, const QString &title,
                       const QString &snippet, const QString &bookName);

    Database *m_db;
    qint64 m_currentNodeId = -1;
    QLineEdit *m_searchEdit = nullptr;
    QListWidget *m_resultsList = nullptr;
    QListWidget *m_tagsList = nullptr;
    QLineEdit *m_tagEdit = nullptr;
    QPushButton *m_tagButton = nullptr;
    QTabWidget *m_tabs = nullptr;
    QTimer m_debounce;
};