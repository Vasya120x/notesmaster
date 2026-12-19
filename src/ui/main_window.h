#pragma once

#include <QHash>
#include <QMainWindow>
#include <QTabBar>
#include <QTreeWidget>
#include <QWidget>

#include "core/models.h"

class QCloseEvent;
class QDockWidget;
class QListWidget;
class QModelIndex;
class QPainter;
class QMenu;
class QPaintEvent;
class QMouseEvent;
class QStackedWidget;
class QTextDocument;
class QToolBar;
class QTreeWidgetItem;

class Database;
class EditorContainer;
class SearchAndTagsPanel;

class ClassicTreeWidget : public QTreeWidget {
    Q_OBJECT
public:
    explicit ClassicTreeWidget(QWidget *parent = nullptr);

protected:
    void drawBranches(QPainter *painter, const QRect &rect,
                      const QModelIndex &index) const override;
};

class ClosableTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit ClosableTabBar(QWidget *parent = nullptr);

    QRect closeRect(int index) const;

    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    static constexpr int kXSize = 12;
    static constexpr int kRightMargin = 14;
};

class BookPage : public QWidget {
    Q_OBJECT
public:
    BookPage(Database *db, const Book &book, QWidget *parent = nullptr);

    void reload();
    void selectNode(qint64 nodeId);
    void saveCurrent();
    void expandAll();
    void collapseAll();

    Book book() const { return m_book; }
    ClassicTreeWidget *tree() const { return m_tree; }
    EditorContainer *editor() const { return m_editor; }
    qint64 currentNodeId() const;
    int noteCount() const { return m_items.size(); }

signals:
    void nodeSelected(qint64 nodeId);
    void nodeActivated(qint64 nodeId);
    void notesChanged();
    void printRequested(const QString &mode, qint64 nodeId);

public slots:
    void newNote();
    void newSubnote();
    void renameCurrent();
    void deleteCurrent();

private slots:
    void onSelectionChanged();
    void onItemDoubleClicked(QTreeWidgetItem *item, int column);
    void onContentChanged(int noteId, const QString &content);
    void showContextMenu(const QPoint &pos);

private:
    QTreeWidgetItem *addItem(const TreeNodeView &view,
                             QTreeWidgetItem *parentItem);
    qint64 selectedParentId() const;

    Database *m_db = nullptr;
    Book m_book;
    ClassicTreeWidget *m_tree = nullptr;
    EditorContainer *m_editor = nullptr;
    QHash<qint64, QTreeWidgetItem *> m_items;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Database *db, QWidget *parent = nullptr);

    Database *database() const { return m_db; }

signals:
    void dbSwitched(Database *db);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void newDatabase();
    void openDatabase();
    void saveDatabaseAs();
    void setDatabasePassword();

    void newBook();
    void closeTab(int index);
    void onTabChanged(int index);

    void openNode(qint64 nodeId);
    void onNodeSelected(qint64 nodeId);
    void onPrintRequested(const QString &mode, qint64 nodeId);

    void switchLanguage(const QString &lang);
    void showAbout();

    void editUndo();
    void editRedo();
    void editCut();
    void editCopy();
    void editPaste();

    void focusSearch();
    void toggleSearchPanel();
    void toggleOutlinePanel();

    void treeNewNote();
    void treeNewSubnote();
    void treeRename();
    void treeDelete();
    void treeExpandAll();
    void treeCollapseAll();

    void importNotes();
    void exportMarkdown();
    void exportHtml();
    void backupDatabase();

    void encryptNode();
    void decryptNode();

    void printCurrent();
    void printBranch();
    void printTab();
    void printPreview();

private:
    void updateTitle();
    void buildMenus();
    void buildToolbar();
    void rebuildUi();
    BookPage *openBook(const Book &book);
    BookPage *currentPage() const;
    ClassicTreeWidget *currentTree() const;
    void refreshEditorNotesCache();
    void jumpToNoteLine(qint64 noteId, int lineNumber);
    QString askPassword(const QString &title);
    QTreeWidgetItem *findTreeView(QTreeWidgetItem *root, qint64 nodeId);
    QTextDocument *buildPrintDocument(const QString &mode, qint64 nodeId);
    void printDocument(QTextDocument *doc);
    void previewDocument(QTextDocument *doc);
    void printFromPage(const QString &mode, qint64 nodeId);
    QAction *addAct(QMenu *menu, const QString &text,
                    const QString &shortcut = QString());

    Database *m_db = nullptr;
    ClosableTabBar *m_tabBar = nullptr;
    QStackedWidget *m_stack = nullptr;
    SearchAndTagsPanel *m_searchPanel = nullptr;
    QDockWidget *m_searchDock = nullptr;
    QListWidget *m_outlineList = nullptr;
    QDockWidget *m_outlineDock = nullptr;
    QToolBar *m_toolBar = nullptr;
};