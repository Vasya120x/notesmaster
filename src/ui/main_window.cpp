#include "main_window.h"

#include "core/crypto.h"
#include "core/database.h"
#include "core/i18n.h"
#include "ui/about.h"
#include "ui/editor.h"
#include "ui/icons.h"
#include "ui/search_tags.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QDockWidget>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPrintDialog>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <exception>
#include <functional>

ClassicTreeWidget::ClassicTreeWidget(QWidget *parent) : QTreeWidget(parent) {
    setIndentation(12);
    setRootIsDecorated(true);
    setUniformRowHeights(true);
    setHeaderHidden(true);
    setExpandsOnDoubleClick(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
}

void ClassicTreeWidget::drawBranches(QPainter *painter, const QRect &rect,
                                     const QModelIndex &index) const {
    QTreeWidgetItem *item = itemFromIndex(index);
    if (!item)
        return;

    const int kIndent = 12;
    const int kBox = 9;
    const int centerY = rect.center().y();
    const int branchX = rect.left() + kIndent / 2;

    if (item->icon(0).isNull()) {
        QIcon icon = style()->standardIcon(
            item->childCount() > 0 ? QStyle::SP_DirClosedIcon
                                   : QStyle::SP_FileIcon);
        item->setIcon(0, icon);
    }

    painter->save();
    QPen pen(palette().mid().color());
    pen.setStyle(Qt::DashLine);
    painter->setPen(pen);

    const QModelIndex parentIndex = index.parent();
    if (parentIndex.isValid()) {
        const QRect parentRect = visualRect(parentIndex);
        const int parentX = parentRect.left() + kIndent / 2;
        const int parentY = parentRect.center().y() + kBox / 2;
        painter->drawLine(parentX, parentY, parentX, centerY);
        painter->drawLine(parentX, centerY,
                          rect.left() + kIndent + kBox / 2, centerY);
    }

    if (item->childCount() > 0) {
        QModelIndex last =
            index.model()->index(item->childCount() - 1, 0, index);
        while (last.isValid() && isExpanded(last)) {
            QTreeWidgetItem *lastItem = itemFromIndex(last);
            if (!lastItem || lastItem->childCount() == 0)
                break;
            last = last.model()->index(lastItem->childCount() - 1, 0, last);
        }
        if (last.isValid()) {
            const QRect lastRect = visualRect(last);
            painter->drawLine(branchX, centerY + kBox / 2,
                              branchX, lastRect.center().y());
        }
    }

    painter->restore();
}

ClosableTabBar::ClosableTabBar(QWidget *parent) : QTabBar(parent) {
    setTabsClosable(true);
    setMovable(true);
    setExpanding(false);
    setElideMode(Qt::ElideRight);
    setUsesScrollButtons(true);
}

QRect ClosableTabBar::closeRect(int index) const {
    const QRect tab = tabRect(index);
    return QRect(tab.right() - kRightMargin - kXSize,
                 tab.center().y() - kXSize / 2, kXSize, kXSize);
}

QSize ClosableTabBar::tabSizeHint(int index) const {
    QSize size = QTabBar::tabSizeHint(index);
    size.rwidth() += kRightMargin;
    return size;
}

QSize ClosableTabBar::minimumTabSizeHint(int index) const {
    QSize size = QTabBar::minimumTabSizeHint(index);
    size.rwidth() += kRightMargin;
    return size;
}

void ClosableTabBar::paintEvent(QPaintEvent *event) {
    QTabBar::paintEvent(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(palette().buttonText().color(), 1));
    for (int i = 0; i < count(); ++i) {
        const QRect r = closeRect(i);
        painter.drawLine(r.topLeft() + QPoint(3, 3),
                         r.bottomRight() - QPoint(3, 3));
        painter.drawLine(r.topRight() + QPoint(-3, 3),
                         r.bottomLeft() + QPoint(3, -3));
    }
}

void ClosableTabBar::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        for (int i = 0; i < count(); ++i) {
            if (closeRect(i).contains(event->pos())) {
                emit tabCloseRequested(i);
                return;
            }
        }
    }
    QTabBar::mousePressEvent(event);
}
BookPage::BookPage(Database *db, const Book &book, QWidget *parent)
    : QWidget(parent), m_db(db), m_book(book), m_tree(nullptr),
      m_editor(nullptr) {
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    m_tree = new ClassicTreeWidget(splitter);
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_editor = new EditorContainer(splitter);
    splitter->addWidget(m_tree);
    splitter->addWidget(m_editor);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({280, 520});

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);

    connect(m_tree, &QTreeWidget::itemSelectionChanged, this,
            &BookPage::onSelectionChanged);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            &BookPage::onItemDoubleClicked);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this,
            &BookPage::showContextMenu);
    connect(m_editor, &EditorContainer::contentChanged, this,
            &BookPage::onContentChanged);

    reload();
}

void BookPage::reload() {
    m_tree->clear();
    m_items.clear();
    const TreeNodeView root = m_db->getBookTree(m_book.id);
    for (const TreeNodeView &child : root.children)
        addItem(child, m_tree->invisibleRootItem());
    m_tree->expandAll();
}

void BookPage::selectNode(qint64 nodeId) {
    QTreeWidgetItem *item = m_items.value(nodeId, nullptr);
    if (!item)
        return;
    for (QTreeWidgetItem *p = item->parent(); p; p = p->parent())
        p->setExpanded(true);
    m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item);
}

void BookPage::saveCurrent() {
    if (currentNodeId() > 0)
        m_editor->flush();
}

void BookPage::expandAll() {
    m_tree->expandAll();
}

void BookPage::collapseAll() {
    m_tree->collapseAll();
}

void BookPage::onSelectionChanged() {
    const qint64 nid = currentNodeId();
    if (nid <= 0)
        return;
    const Node node = m_db->getNode(nid);
    if (node.id >= 0) {
        m_editor->loadNote(static_cast<int>(node.id), node.content);
        emit nodeSelected(nid);
    }
}

void BookPage::onItemDoubleClicked(QTreeWidgetItem *item, int column) {
    Q_UNUSED(column);
    if (item)
        emit nodeActivated(item->data(0, Qt::UserRole).toLongLong());
}

void BookPage::onContentChanged(int noteId, const QString &content) {
    if (noteId > 0) {
        m_db->setContent(noteId, content, ContentEncoding::Plain);
        emit notesChanged();
    }
}

void BookPage::showContextMenu(const QPoint &pos) {
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (item)
        m_tree->setCurrentItem(item);

    QMenu menu(m_tree);
    QAction *newNoteAct = menu.addAction(
        I18n::tr(QStringLiteral("menu.new_note")));
    QAction *newSubnoteAct = menu.addAction(
        I18n::tr(QStringLiteral("menu.new_subnote")));
    menu.addSeparator();
    QAction *renameAct = menu.addAction(
        I18n::tr(QStringLiteral("menu.rename")));
    QAction *deleteAct = menu.addAction(
        I18n::tr(QStringLiteral("menu.delete")));
    menu.addSeparator();
    QAction *printNodeAct = menu.addAction(
        I18n::tr(QStringLiteral("ctx.print_note")));
    QAction *printBranchAct = menu.addAction(
        I18n::tr(QStringLiteral("ctx.print_branch")));

    QAction *selected = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (!selected)
        return;
    if (selected == newNoteAct)
        newNote();
    else if (selected == newSubnoteAct)
        newSubnote();
    else if (selected == renameAct)
        renameCurrent();
    else if (selected == deleteAct)
        deleteCurrent();
    else if (selected == printNodeAct)
        emit printRequested(QStringLiteral("current"), currentNodeId());
    else if (selected == printBranchAct)
        emit printRequested(QStringLiteral("branch"), currentNodeId());
}

void BookPage::newNote() {
    bool ok = false;
    const QString title = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("menu.new_note")),
        I18n::tr(QStringLiteral("dialog.name_label")), QLineEdit::Normal,
        QString(), &ok).trimmed();
    if (!ok || title.isEmpty())
        return;
    qint64 parentId = -1;
    const qint64 selectedId = currentNodeId();
    if (selectedId > 0) {
        const Node parent = m_db->getNode(selectedId, false);
        parentId = parent.id >= 0 ? parent.parentId : -1;
    }
    const Node node = m_db->createNode(m_book.id, parentId, title);
    reload();
    selectNode(node.id);
    emit notesChanged();
}

void BookPage::newSubnote() {
    const qint64 parentId = currentNodeId();
    if (parentId <= 0)
        return;
    bool ok = false;
    const QString title = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("menu.new_subnote")),
        I18n::tr(QStringLiteral("dialog.name_label")), QLineEdit::Normal,
        QString(), &ok).trimmed();
    if (!ok || title.isEmpty())
        return;
    const Node node = m_db->createNode(m_book.id, parentId, title);
    reload();
    selectNode(node.id);
    emit notesChanged();
}

void BookPage::renameCurrent() {
    const qint64 id = currentNodeId();
    QTreeWidgetItem *item = m_items.value(id, nullptr);
    if (!item)
        return;
    bool ok = false;
    const QString title = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("menu.rename")),
        I18n::tr(QStringLiteral("dialog.name_label")), QLineEdit::Normal,
        item->text(0), &ok).trimmed();
    if (!ok || title.isEmpty())
        return;
    m_db->renameNode(id, title);
    reload();
    selectNode(id);
    emit notesChanged();
}

void BookPage::deleteCurrent() {
    const qint64 id = currentNodeId();
    if (id <= 0)
        return;
    const auto answer = QMessageBox::question(
        this, I18n::tr(QStringLiteral("menu.delete")),
        I18n::tr(QStringLiteral("dialog.delete.confirm")));
    if (answer != QMessageBox::Yes)
        return;
    m_db->deleteNode(id);
    reload();
    emit notesChanged();
}

QTreeWidgetItem *BookPage::addItem(const TreeNodeView &view,
                                   QTreeWidgetItem *parentItem) {
    const Node &node = view.node;
    QTreeWidgetItem *item = new QTreeWidgetItem(parentItem);
    item->setText(0, node.title);
    item->setData(0, Qt::UserRole, QVariant::fromValue(node.id));
    item->setIcon(0, style()->standardIcon(
        view.children.isEmpty() ? QStyle::SP_FileIcon
                                : QStyle::SP_DirIcon));
    if (!view.tags.isEmpty()) {
        QString tags;
        for (int i = 0; i < view.tags.size(); ++i) {
            if (i > 0)
                tags += QStringLiteral(", ");
            tags += view.tags[i].name;
        }
        item->setToolTip(0, I18n::tr(QStringLiteral("tree.tags_tooltip"))
                                .replace(QStringLiteral("{title}"), node.title)
                                .replace(QStringLiteral("{tags}"), tags));
    }
    m_items.insert(node.id, item);
    for (const TreeNodeView &child : view.children)
        addItem(child, item);
    return item;
}

qint64 BookPage::currentNodeId() const {
    const QList<QTreeWidgetItem *> items = m_tree->selectedItems();
    if (items.isEmpty())
        return -1;
    return items.first()->data(0, Qt::UserRole).toLongLong();
}

qint64 BookPage::selectedParentId() const {
    const qint64 id = currentNodeId();
    if (id <= 0)
        return -1;
    const Node node = m_db->getNode(id, false);
    return node.id >= 0 ? node.parentId : -1;
}
MainWindow::MainWindow(Database *db, QWidget *parent)
    : QMainWindow(parent), m_db(db), m_tabBar(nullptr), m_stack(nullptr),
      m_searchPanel(nullptr), m_searchDock(nullptr), m_outlineList(nullptr),
      m_outlineDock(nullptr), m_toolBar(nullptr) {
    setWindowTitle(QStringLiteral("NoteMaster"));
    resize(1100, 700);

    m_tabBar = new ClosableTabBar(this);
    m_stack = new QStackedWidget(this);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_tabBar);
    layout->addWidget(m_stack, 1);
    setCentralWidget(central);

    connect(m_tabBar, &ClosableTabBar::tabCloseRequested, this,
            &MainWindow::closeTab);
    connect(m_tabBar, &QTabBar::currentChanged, this,
            &MainWindow::onTabChanged);

    m_searchPanel = new SearchAndTagsPanel(m_db, nullptr);
    m_searchDock = new QDockWidget(
        I18n::tr(QStringLiteral("dock.search")), this);
    m_searchDock->setObjectName(QStringLiteral("searchDock"));
    m_searchDock->setAllowedAreas(Qt::LeftDockWidgetArea |
                                  Qt::RightDockWidgetArea);
    m_searchDock->setWidget(m_searchPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_searchDock);
    connect(m_searchPanel, &SearchAndTagsPanel::noteSelected, this,
            &MainWindow::openNode);

    m_outlineList = new QListWidget;
    m_outlineList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_outlineDock = new QDockWidget(
        I18n::tr(QStringLiteral("dock.outline")), this);
    m_outlineDock->setObjectName(QStringLiteral("outlineDock"));
    m_outlineDock->setAllowedAreas(Qt::LeftDockWidgetArea |
                                   Qt::RightDockWidgetArea);
    m_outlineDock->setWidget(m_outlineList);
    addDockWidget(Qt::LeftDockWidgetArea, m_outlineDock);
    connect(m_outlineList, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
                if (item)
                    openNode(item->data(Qt::UserRole).toLongLong());
            });

    setStyleSheet(QStringLiteral(R"(
QMainWindow,
QMainWindow > QWidget {
    background-color: #f5f5f5;
}
QMenuBar {
    background-color: #ececec;
    border-bottom: 1px solid #cfcfcf;
}
QMenuBar::item {
    padding: 4px 10px;
    background: transparent;
}
QMenuBar::item:selected {
    background-color: #dcdcdc;
}
QMenu {
    background-color: #ffffff;
    border: 1px solid #bfbfbf;
}
QMenu::item {
    padding: 4px 24px 4px 20px;
}
QMenu::item:selected {
    background-color: #3d7ebd;
    color: #ffffff;
}
QTabBar {
    background-color: #ececec;
}
QTabBar::tab {
    background-color: #e0e0e0;
    border: 1px solid #cfcfcf;
    border-bottom: none;
    padding: 5px 12px;
    margin-right: 2px;
    border-top-left-radius: 4px;
    border-top-right-radius: 4px;
}
QTabBar::tab:selected {
    background-color: #ffffff;
}
QToolBar {
    background-color: #ececec;
    border-bottom: 1px solid #cfcfcf;
    spacing: 4px;
    padding: 2px;
}
QToolButton {
    padding: 3px;
    border: 1px solid transparent;
    border-radius: 3px;
}
QToolButton:hover {
    background-color: #dcdcdc;
    border-color: #bfbfbf;
}
QToolButton:pressed {
    background-color: #cfcfcf;
}
QDockWidget {
    font-weight: bold;
}
QDockWidget::title {
    background-color: #e0e0e0;
    padding: 4px;
}
QTreeWidget,
QListWidget {
    background-color: #ffffff;
    border: 1px solid #cfcfcf;
    outline: none;
}
QStatusBar {
    background-color: #ececec;
    border-top: 1px solid #cfcfcf;
}
)"));

    buildMenus();
    buildToolbar();

    m_tabBar->setExpanding(false);
    m_tabBar->setTabsClosable(true);
    m_tabBar->setMovable(true);
    m_tabBar->setUsesScrollButtons(true);

    const QVector<Book> books = m_db->listBooks();
    for (const Book &book : books)
        openBook(book);
    if (m_tabBar->count() == 0)
        newBook();
    updateTitle();
    statusBar()->showMessage(I18n::tr(QStringLiteral("status.ready")));
}

QAction *MainWindow::addAct(QMenu *menu, const QString &text,
                            const QString &shortcut) {
    QAction *act = menu->addAction(text);
    if (!shortcut.isEmpty())
        act->setShortcut(QKeySequence(shortcut));
    return act;
}

void MainWindow::buildMenus() {
    menuBar()->clear();

    QMenu *fileMenu = menuBar()->addMenu(I18n::tr(QStringLiteral("menu.file")));
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.new_db"))),
            &QAction::triggered, this, &MainWindow::newDatabase);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.open")),
                   QStringLiteral("Ctrl+O")),
            &QAction::triggered, this, &MainWindow::openDatabase);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.save_as"))),
            &QAction::triggered, this, &MainWindow::saveDatabaseAs);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.set_password"))),
            &QAction::triggered, this, &MainWindow::setDatabasePassword);
    fileMenu->addSeparator();
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.new_book")),
                   QStringLiteral("Ctrl+T")),
            &QAction::triggered, this, &MainWindow::newBook);
    fileMenu->addSeparator();
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.print_current")),
                   QStringLiteral("Ctrl+P")),
            &QAction::triggered, this, &MainWindow::printCurrent);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.print_branch"))),
            &QAction::triggered, this, &MainWindow::printBranch);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.print_tab"))),
            &QAction::triggered, this, &MainWindow::printTab);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.preview")),
                   QStringLiteral("Ctrl+Shift+P")),
            &QAction::triggered, this, &MainWindow::printPreview);
    fileMenu->addSeparator();
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.import_notes"))),
            &QAction::triggered, this, &MainWindow::importNotes);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.export_md"))),
            &QAction::triggered, this, &MainWindow::exportMarkdown);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.export_html"))),
            &QAction::triggered, this, &MainWindow::exportHtml);
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.backup"))),
            &QAction::triggered, this, &MainWindow::backupDatabase);
    fileMenu->addSeparator();
    connect(addAct(fileMenu, I18n::tr(QStringLiteral("menu.exit")),
                   QStringLiteral("Ctrl+Q")),
            &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu(I18n::tr(QStringLiteral("menu.edit")));
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.undo")),
                   QStringLiteral("Ctrl+Z")),
            &QAction::triggered, this, &MainWindow::editUndo);
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.redo")),
                   QStringLiteral("Ctrl+Y")),
            &QAction::triggered, this, &MainWindow::editRedo);
    editMenu->addSeparator();
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.cut")),
                   QStringLiteral("Ctrl+X")),
            &QAction::triggered, this, &MainWindow::editCut);
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.copy")),
                   QStringLiteral("Ctrl+C")),
            &QAction::triggered, this, &MainWindow::editCopy);
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.paste")),
                   QStringLiteral("Ctrl+V")),
            &QAction::triggered, this, &MainWindow::editPaste);
    editMenu->addSeparator();
    connect(addAct(editMenu, I18n::tr(QStringLiteral("menu.find")),
                   QStringLiteral("Ctrl+F")),
            &QAction::triggered, this, &MainWindow::focusSearch);

    QMenu *treeMenu = menuBar()->addMenu(I18n::tr(QStringLiteral("menu.tree")));
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.new_note")),
                   QStringLiteral("Ctrl+N")),
            &QAction::triggered, this, &MainWindow::treeNewNote);
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.new_subnote")),
                   QStringLiteral("Ctrl+Shift+N")),
            &QAction::triggered, this, &MainWindow::treeNewSubnote);
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.rename")),
                   QStringLiteral("F2")),
            &QAction::triggered, this, &MainWindow::treeRename);
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.delete")),
                   QStringLiteral("Del")),
            &QAction::triggered, this, &MainWindow::treeDelete);
    treeMenu->addSeparator();
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.expand_all"))),
            &QAction::triggered, this, &MainWindow::treeExpandAll);
    connect(addAct(treeMenu, I18n::tr(QStringLiteral("menu.collapse_all"))),
            &QAction::triggered, this, &MainWindow::treeCollapseAll);

    QMenu *noteMenu = menuBar()->addMenu(I18n::tr(QStringLiteral("menu.note")));
    connect(addAct(noteMenu, I18n::tr(QStringLiteral("menu.encrypt"))),
            &QAction::triggered, this, &MainWindow::encryptNode);
    connect(addAct(noteMenu, I18n::tr(QStringLiteral("menu.decrypt"))),
            &QAction::triggered, this, &MainWindow::decryptNode);
    noteMenu->addSeparator();
    connect(addAct(noteMenu, I18n::tr(QStringLiteral("menu.show_outline"))),
            &QAction::triggered, this, &MainWindow::toggleOutlinePanel);
    connect(addAct(noteMenu, I18n::tr(QStringLiteral("menu.show_search"))),
            &QAction::triggered, this, &MainWindow::toggleSearchPanel);

    QMenu *langMenu = menuBar()->addMenu(
        I18n::tr(QStringLiteral("menu.language")));
    connect(addAct(langMenu, QStringLiteral("English")),
            &QAction::triggered, this,
            [this]() { switchLanguage(QStringLiteral("en")); });
    connect(addAct(langMenu, QStringLiteral("\u0420\u0443\u0441\u0441\u043a\u0438\u0439")),
            &QAction::triggered, this,
            [this]() { switchLanguage(QStringLiteral("ru")); });

    QMenu *helpMenu = menuBar()->addMenu(I18n::tr(QStringLiteral("menu.help")));
    connect(addAct(helpMenu, I18n::tr(QStringLiteral("menu.about")),
                   QStringLiteral("F1")),
            &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::buildToolbar() {
    m_toolBar = new QToolBar(I18n::tr(QStringLiteral("toolbar.title")), this);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize(QSize(18, 18));
    addToolBar(m_toolBar);

    auto addTb = [this](const QString &iconName, const QString &tipKey,
                        void (MainWindow::*slot)()) {
        QToolButton *btn = new QToolButton(m_toolBar);
        btn->setIcon(makeToolbarIcon(iconName));
        btn->setIconSize(QSize(18, 18));
        btn->setToolTip(I18n::tr(tipKey));
        btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
        btn->setAutoRaise(true);
        connect(btn, &QToolButton::clicked, this, slot);
        m_toolBar->addWidget(btn);
    };

    addTb(QStringLiteral("new_tab"), QStringLiteral("tip.new_book"),
          &MainWindow::newBook);
    addTb(QStringLiteral("new_note"), QStringLiteral("tip.new_note"),
          &MainWindow::treeNewNote);
    addTb(QStringLiteral("new_subnote"), QStringLiteral("tip.new_subnote"),
          &MainWindow::treeNewSubnote);
    addTb(QStringLiteral("rename"), QStringLiteral("tip.rename"),
          &MainWindow::treeRename);
    addTb(QStringLiteral("delete"), QStringLiteral("tip.delete"),
          &MainWindow::treeDelete);
    m_toolBar->addSeparator();
    addTb(QStringLiteral("expand_all"), QStringLiteral("tip.expand_all"),
          &MainWindow::treeExpandAll);
    addTb(QStringLiteral("collapse_all"), QStringLiteral("tip.collapse_all"),
          &MainWindow::treeCollapseAll);
    m_toolBar->addSeparator();
    addTb(QStringLiteral("undo"), QStringLiteral("tip.undo"),
          &MainWindow::editUndo);
    addTb(QStringLiteral("redo"), QStringLiteral("tip.redo"),
          &MainWindow::editRedo);
    m_toolBar->addSeparator();
    addTb(QStringLiteral("encrypt"), QStringLiteral("tip.encrypt"),
          &MainWindow::encryptNode);
    addTb(QStringLiteral("decrypt"), QStringLiteral("tip.decrypt"),
          &MainWindow::decryptNode);
    m_toolBar->addSeparator();
    addTb(QStringLiteral("outline"), QStringLiteral("tip.outline"),
          &MainWindow::toggleOutlinePanel);
    addTb(QStringLiteral("search"), QStringLiteral("tip.search"),
          &MainWindow::toggleSearchPanel);
    m_toolBar->addSeparator();

    QToolButton *printBtn = new QToolButton(m_toolBar);
    printBtn->setIcon(makeToolbarIcon(QStringLiteral("print")));
    printBtn->setIconSize(QSize(18, 18));
    printBtn->setToolTip(I18n::tr(QStringLiteral("tip.print")));
    printBtn->setAutoRaise(true);
    printBtn->setPopupMode(QToolButton::MenuButtonPopup);
    QMenu *printMenu = new QMenu(printBtn);
    connect(printMenu->addAction(I18n::tr(QStringLiteral("menu.print_current"))),
            &QAction::triggered, this, &MainWindow::printCurrent);
    connect(printMenu->addAction(I18n::tr(QStringLiteral("menu.print_branch"))),
            &QAction::triggered, this, &MainWindow::printBranch);
    connect(printMenu->addAction(I18n::tr(QStringLiteral("menu.print_tab"))),
            &QAction::triggered, this, &MainWindow::printTab);
    connect(printMenu->addAction(I18n::tr(QStringLiteral("menu.preview"))),
            &QAction::triggered, this, &MainWindow::printPreview);
    printBtn->setMenu(printMenu);
    connect(printBtn, &QToolButton::clicked, this, &MainWindow::printCurrent);
    m_toolBar->addWidget(printBtn);

    addTb(QStringLiteral("import"), QStringLiteral("tip.import"),
          &MainWindow::importNotes);
    addTb(QStringLiteral("export"), QStringLiteral("tip.export_md"),
          &MainWindow::exportMarkdown);
    addTb(QStringLiteral("backup"), QStringLiteral("tip.backup"),
          &MainWindow::backupDatabase);
}

void MainWindow::closeTab(int index) {
    if (index < 0 || index >= m_stack->count())
        return;
    QWidget *widget = m_stack->widget(index);
    BookPage *page = qobject_cast<BookPage *>(widget);
    const QString name = page ? page->book().name : QString();
    const auto answer = QMessageBox::question(
        this, I18n::tr(QStringLiteral("dialog.close_tab.title")),
        I18n::tr(QStringLiteral("dialog.close_tab.confirm"))
            .replace(QStringLiteral("{name}"), name));
    if (answer != QMessageBox::Yes)
        return;
    m_stack->removeWidget(widget);
    m_tabBar->removeTab(index);
    widget->deleteLater();
    if (m_tabBar->count() == 0)
        newBook();
    else
        updateTitle();
}

void MainWindow::onTabChanged(int index) {
    if (index < 0 || index >= m_stack->count())
        return;
    m_stack->setCurrentIndex(index);
    BookPage *page = currentPage();
    if (page) {
        m_searchPanel->setCurrentNode(page->currentNodeId());
        updateTitle();
    }
}

void MainWindow::openNode(qint64 nodeId) {
    if (nodeId <= 0)
        return;
    const Node node = m_db->getNode(nodeId, false);
    if (node.id < 0)
        return;
    for (int i = 0; i < m_tabBar->count(); ++i) {
        BookPage *page = qobject_cast<BookPage *>(m_stack->widget(i));
        if (page && page->book().id == node.bookId) {
            m_tabBar->setCurrentIndex(i);
            page->selectNode(nodeId);
            return;
        }
    }
    const QVector<Book> books = m_db->listBooks();
    for (const Book &book : books) {
        if (book.id == node.bookId) {
            BookPage *page = openBook(book);
            page->selectNode(nodeId);
            return;
        }
    }
}

void MainWindow::onNodeSelected(qint64 nodeId) {
    m_searchPanel->setCurrentNode(nodeId);
    const Node node = m_db->getNode(nodeId, false);
    if (node.id >= 0)
        statusBar()->showMessage(
            I18n::tr(QStringLiteral("status.note_selected"))
                .replace(QStringLiteral("{title}"), node.title));
}

void MainWindow::onPrintRequested(const QString &mode, qint64 nodeId) {
    printFromPage(mode, nodeId);
}

BookPage *MainWindow::currentPage() const {
    return qobject_cast<BookPage *>(m_stack->currentWidget());
}

ClassicTreeWidget *MainWindow::currentTree() const {
    BookPage *page = currentPage();
    return page ? page->tree() : nullptr;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto *page = qobject_cast<BookPage *>(m_stack->widget(i)))
            page->saveCurrent();
    }
    event->accept();
}
BookPage *MainWindow::openBook(const Book &book) {
    auto *page = new BookPage(m_db, book, nullptr);
    const int index = m_stack->addWidget(page);
    m_tabBar->addTab(book.name);
    m_stack->setCurrentIndex(index);
    connect(page, &BookPage::nodeSelected, this, &MainWindow::onNodeSelected);
    connect(page, &BookPage::notesChanged, this, [this]() {
        refreshEditorNotesCache();
    });
    connect(page, &BookPage::printRequested, this,
            &MainWindow::onPrintRequested);
    return page;
}

void MainWindow::newBook() {
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("menu.new_book")),
        I18n::tr(QStringLiteral("dialog.name_label")), QLineEdit::Normal,
        QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    const Book book = m_db->createBook();
    if (book.id >= 0)
        openBook(book);
}

void MainWindow::updateTitle() {
    BookPage *page = currentPage();
    if (page) {
        setWindowTitle(QStringLiteral("NoteMaster") + QStringLiteral(" — ") +
                       page->book().name);
        statusBar()->showMessage(
            I18n::tr(QStringLiteral("status.tab_info"))
                .replace(QStringLiteral("{book}"), page->book().name)
                .replace(QStringLiteral("{count}"),
                         QString::number(page->noteCount())));
    } else {
        setWindowTitle(QStringLiteral("NoteMaster"));
    }
}

void MainWindow::refreshEditorNotesCache() {
    QList<NoteEntry> entries;
    std::function<void(const TreeNodeView &)> collect =
        [&entries, &collect](const TreeNodeView &view) {
            NoteEntry entry;
            entry.id = static_cast<int>(view.node.id);
            entry.title = view.node.title;
            entry.text = view.node.content;
            entries.append(entry);
            for (const TreeNodeView &child : view.children)
                collect(child);
        };
    const QVector<Book> books = m_db->listBooks();
    for (const Book &book : books)
        collect(m_db->getBookTree(book.id));
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto *page = qobject_cast<BookPage *>(m_stack->widget(i)))
            page->editor()->setAvailableNotes(entries);
    }
}

void MainWindow::jumpToNoteLine(qint64 noteId, int lineNumber) {
    openNode(noteId);
    BookPage *page = currentPage();
    if (page)
        page->editor()->scrollToLine(lineNumber);
}

QTreeWidgetItem *MainWindow::findTreeView(QTreeWidgetItem *root,
                                          qint64 nodeId) {
    if (!root)
        return nullptr;
    for (int i = 0; i < root->childCount(); ++i) {
        QTreeWidgetItem *child = root->child(i);
        if (child->data(0, Qt::UserRole).toLongLong() == nodeId)
            return child;
        if (QTreeWidgetItem *found = findTreeView(child, nodeId))
            return found;
    }
    return nullptr;
}

QString MainWindow::askPassword(const QString &title) {
    bool ok = false;
    return QInputDialog::getText(
        this, title, I18n::tr(QStringLiteral("dialog.password.label")),
        QLineEdit::Password, QString(), &ok).trimmed();
}

void MainWindow::newDatabase() {
    QString path = QFileDialog::getSaveFileName(
        this, I18n::tr(QStringLiteral("dialog.new_db.title")),
        QDir::homePath() + QStringLiteral("/notes.rnm"),
        I18n::tr(QStringLiteral("dialog.filter.rnm")));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".rnm"), Qt::CaseInsensitive))
        path += QStringLiteral(".rnm");

    bool ok = false;
    const QString password = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("dialog.new_db.title")),
        I18n::tr(QStringLiteral("dialog.set_password.prompt")),
        QLineEdit::Password, QString(), &ok).trimmed();
    if (!ok)
        return;

    m_db->close();
    if (!m_db->open(path, password)) {
        QMessageBox::critical(this,
                              I18n::tr(QStringLiteral("db.open_error.title")),
                              m_db->errorMessage());
        return;
    }

    for (int i = m_stack->count() - 1; i >= 0; --i) {
        QWidget *widget = m_stack->widget(i);
        m_stack->removeWidget(widget);
        m_tabBar->removeTab(i);
        widget->deleteLater();
    }

    const Book book = m_db->createBook();
    openBook(book);
    updateTitle();
}

void MainWindow::openDatabase() {
    const QString path = QFileDialog::getOpenFileName(
        this, I18n::tr(QStringLiteral("dialog.open_db.title")),
        QDir::homePath(), I18n::tr(QStringLiteral("dialog.filter.rnm")));
    if (path.isEmpty())
        return;

    QString password;
    if (CryptoManager::isEncryptedFile(path))
        password =
            askPassword(I18n::tr(QStringLiteral("dialog.open_db.title")));

    m_db->close();
    if (!m_db->open(path, password)) {
        QMessageBox::critical(this,
                              I18n::tr(QStringLiteral("db.open_error.title")),
                              m_db->errorMessage());
        return;
    }

    for (int i = m_stack->count() - 1; i >= 0; --i) {
        QWidget *widget = m_stack->widget(i);
        m_stack->removeWidget(widget);
        m_tabBar->removeTab(i);
        widget->deleteLater();
    }

    const QVector<Book> books = m_db->listBooks();
    for (const Book &book : books)
        openBook(book);
    if (m_tabBar->count() == 0)
        newBook();
    updateTitle();
}

void MainWindow::saveDatabaseAs() {
    QString path = QFileDialog::getSaveFileName(
        this, I18n::tr(QStringLiteral("dialog.save_as.title")),
        QDir::homePath() + QStringLiteral("/notes.rnm"),
        I18n::tr(QStringLiteral("dialog.filter.rnm")));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".rnm"), Qt::CaseInsensitive))
        path += QStringLiteral(".rnm");

    QString password;
    if (m_db->isEncrypted())
        password =
            askPassword(I18n::tr(QStringLiteral("dialog.save_as.title")));
    m_db->saveAs(path, password);
    updateTitle();
}

void MainWindow::setDatabasePassword() {
    bool ok = false;
    const QString password = QInputDialog::getText(
        this, I18n::tr(QStringLiteral("dialog.password.set")),
        I18n::tr(QStringLiteral("dialog.password.new_prompt")),
        QLineEdit::Password, QString(), &ok).trimmed();
    if (!ok)
        return;
    m_db->setPassword(password);
    m_db->saveAs(m_db->path(), password);
    statusBar()->showMessage(
        password.isEmpty()
            ? I18n::tr(QStringLiteral("status.password_removed"))
            : I18n::tr(QStringLiteral("status.password_set")));
}

namespace {

QString collectNoteHtml(const TreeNodeView &view, int depth) {
    const int level = qMin(depth + 1, 6);
    QString html = QStringLiteral("<h%1>%2</h%1>").arg(level)
                       .arg(view.node.title.toHtmlEscaped());
    if (!view.node.content.isEmpty())
        html += view.node.content;
    for (const TreeNodeView &child : view.children)
        html += collectNoteHtml(child, depth + 1);
    return html;
}

QString collectNoteMarkdown(const TreeNodeView &view, int depth) {
    QString md;
    if (depth == 0)
        md += QStringLiteral("# ") + view.node.title + QStringLiteral("\n\n");
    else
        md += QString(depth, QLatin1Char('#')) + QLatin1Char(' ') +
              view.node.title + QStringLiteral("\n\n");
    if (!view.node.content.isEmpty())
        md += view.node.content + QStringLiteral("\n\n");
    for (const TreeNodeView &child : view.children)
        md += collectNoteMarkdown(child, depth + 1);
    return md;
}

QString collectBranchText(const TreeNodeView &view, int depth) {
    QString text = QString(depth * 4, QLatin1Char(' ')) + view.node.title +
                   QStringLiteral("\n");
    for (const TreeNodeView &child : view.children)
        text += collectBranchText(child, depth + 1);
    return text;
}

}  // namespace

void MainWindow::importNotes() {
    const QString path = QFileDialog::getOpenFileName(
        this, I18n::tr(QStringLiteral("dialog.import.title")),
        QDir::homePath(),
        QStringLiteral("Markdown (*.md *.markdown);;HTML (*.htm *.html);;"
                       "Text (*.txt);;All files (*)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(this,
                              I18n::tr(QStringLiteral("dialog.import.title")),
                              file.errorString());
        return;
    }
    const QString raw = QString::fromUtf8(file.readAll());
    const QString suffix = QFileInfo(path).suffix().toLower();

    auto *page = currentPage();
    if (!page)
        return;
    const qint64 bookId = page->book().id;

    if (suffix == QLatin1String("md") || suffix == QLatin1String("markdown")) {
        const QStringList lines = raw.split(QLatin1Char('\n'));
        qint64 currentParent = 0;
        int currentLevel = -1;
        for (const QString &line : lines) {
            int level = 0;
            while (level < static_cast<int>(line.size()) &&
                   line.at(level) == QLatin1Char('#'))
                ++level;
            if (level > 0 && level <= 6) {
                const QString title =
                    QString(line.mid(level)).trimmed().remove(QLatin1Char('#')).trimmed();
                if (title.isEmpty())
                    continue;
                if (level <= currentLevel || currentLevel < 0)
                    currentParent = 0;
                else {
                    const Node parent = m_db->getNode(currentParent);
                    currentParent = parent.id;
                }
                m_db->createNode(bookId, currentParent, title,
                                 NodeType::RichText, QString());
                currentLevel = level;
            }
        }
    } else if (suffix == QLatin1String("htm") || suffix == QLatin1String("html")) {
        QTextDocument *doc = new QTextDocument;
        doc->setHtml(raw);
        const QString text = doc->toPlainText();
        delete doc;
        for (const QString &line : text.split(QLatin1Char('\n'))) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty())
                m_db->createNode(bookId, 0, trimmed.left(80),
                                 NodeType::RichText, QString());
        }
    } else {
        const QString title = QFileInfo(path).completeBaseName();
        m_db->createNode(bookId, 0, title, NodeType::RichText, raw);
    }

    page->reload();
    refreshEditorNotesCache();
    updateTitle();
}

void MainWindow::exportMarkdown() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0) {
        QMessageBox::information(
            this, I18n::tr(QStringLiteral("dialog.export.title")),
            I18n::tr(QStringLiteral("print.select_note")));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, I18n::tr(QStringLiteral("dialog.export.title")),
        QDir::homePath() + QStringLiteral("/note.md"),
        QStringLiteral("Markdown (*.md);;All files (*)"));
    if (path.isEmpty())
        return;

    const TreeNodeView view = m_db->getSubtree(nodeId);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        file.write(collectNoteMarkdown(view, 0).toUtf8());
    else
        QMessageBox::critical(this,
                              I18n::tr(QStringLiteral("dialog.export.title")),
                              file.errorString());
}

void MainWindow::exportHtml() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0) {
        QMessageBox::information(
            this, I18n::tr(QStringLiteral("dialog.export.title")),
            I18n::tr(QStringLiteral("print.select_note")));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, I18n::tr(QStringLiteral("dialog.export.title")),
        QDir::homePath() + QStringLiteral("/note.html"),
        QStringLiteral("HTML (*.html);;All files (*)"));
    if (path.isEmpty())
        return;

    const TreeNodeView view = m_db->getSubtree(nodeId);
    QTextDocument *doc = new QTextDocument;
    doc->setHtml(collectNoteHtml(view, 0));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        file.write(doc->toHtml().toUtf8());
    else
        QMessageBox::critical(this,
                              I18n::tr(QStringLiteral("dialog.export.title")),
                              file.errorString());
    delete doc;
}

void MainWindow::encryptNode() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0)
        return;
    const QString password = askPassword(
        I18n::tr(QStringLiteral("dialog.encrypt.title")));
    if (password.isEmpty())
        return;
    const Node node = m_db->getNode(nodeId);
    const QString encrypted =
        CryptoManager::encryptText(node.content, password);
    m_db->setContent(nodeId, encrypted, ContentEncoding::Encrypted);
    page->reload();
    statusBar()->showMessage(
        I18n::tr(QStringLiteral("status.node_encrypted")));
}

void MainWindow::decryptNode() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0)
        return;
    const QString password = askPassword(
        I18n::tr(QStringLiteral("dialog.decrypt.title")));
    if (password.isEmpty())
        return;
    const Node node = m_db->getNode(nodeId);
    const QByteArray raw =
        node.contentEncoding == ContentEncoding::Encrypted
            ? QByteArray::fromBase64(node.content.toUtf8())
            : node.content.toUtf8();
    const QString plain = CryptoManager::decryptText(raw, password);
    m_db->setContent(nodeId, plain, ContentEncoding::Plain);
    page->reload();
    statusBar()->showMessage(
        I18n::tr(QStringLiteral("status.node_decrypted")));
}

void MainWindow::backupDatabase() {
    const QString path = QFileDialog::getSaveFileName(
        this, I18n::tr(QStringLiteral("dialog.backup.title")),
        QDir::homePath() +
            QStringLiteral("/notes_backup_") +
            QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")) +
            QStringLiteral(".rnm"),
        I18n::tr(QStringLiteral("dialog.filter.rnm")));
    if (path.isEmpty())
        return;
    QFile::copy(m_db->path(), path);
    statusBar()->showMessage(
        I18n::tr(QStringLiteral("status.backup_done"))
            .replace(QStringLiteral("{dest}"),
                     QFileInfo(path).fileName()));
}

void MainWindow::editUndo() {
    if (QTextEdit *edit = currentPage() ? currentPage()->editor()->currentEdit()
                                        : nullptr)
        edit->undo();
}

void MainWindow::editRedo() {
    if (QTextEdit *edit = currentPage() ? currentPage()->editor()->currentEdit()
                                        : nullptr)
        edit->redo();
}

void MainWindow::editCut() {
    if (QTextEdit *edit = currentPage() ? currentPage()->editor()->currentEdit()
                                        : nullptr)
        edit->cut();
}

void MainWindow::editCopy() {
    if (QTextEdit *edit = currentPage() ? currentPage()->editor()->currentEdit()
                                        : nullptr)
        edit->copy();
}

void MainWindow::editPaste() {
    if (QTextEdit *edit = currentPage() ? currentPage()->editor()->currentEdit()
                                        : nullptr)
        edit->paste();
}

void MainWindow::focusSearch() {
    if (!m_searchDock->isVisible())
        m_searchDock->show();
    m_searchPanel->searchEdit()->setFocus();
    m_searchPanel->searchEdit()->selectAll();
}

void MainWindow::toggleSearchPanel() {
    m_searchDock->setVisible(!m_searchDock->isVisible());
    if (m_searchDock->isVisible())
        m_searchPanel->searchEdit()->setFocus();
}

void MainWindow::toggleOutlinePanel() {
    m_outlineDock->setVisible(!m_outlineDock->isVisible());
    if (m_outlineDock->isVisible()) {
        m_outlineList->clear();
        BookPage *page = currentPage();
        if (page) {
            const qint64 nodeId = page->currentNodeId();
            const TreeNodeView view = m_db->getSubtree(nodeId);
            std::function<void(const TreeNodeView &, int)> fill =
                [this, &fill](const TreeNodeView &node, int depth) {
                    auto *item = new QListWidgetItem(
                        QString(depth * 4, QLatin1Char(' ')) +
                        node.node.title);
                    item->setData(Qt::UserRole, node.node.id);
                    m_outlineList->addItem(item);
                    for (const TreeNodeView &child : node.children)
                        fill(child, depth + 1);
                };
            fill(view, 0);
        }
    }
}

void MainWindow::treeNewNote() {
    BookPage *page = currentPage();
    if (page)
        page->newNote();
}

void MainWindow::treeNewSubnote() {
    BookPage *page = currentPage();
    if (page)
        page->newSubnote();
}

void MainWindow::treeRename() {
    BookPage *page = currentPage();
    if (page)
        page->renameCurrent();
}

void MainWindow::treeDelete() {
    BookPage *page = currentPage();
    if (page)
        page->deleteCurrent();
}

void MainWindow::treeExpandAll() {
    BookPage *page = currentPage();
    if (page)
        page->expandAll();
}

void MainWindow::treeCollapseAll() {
    BookPage *page = currentPage();
    if (page)
        page->collapseAll();
}

void MainWindow::printCurrent() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0) {
        QMessageBox::information(this,
                                 I18n::tr(QStringLiteral("dialog.print.title")),
                                 I18n::tr(QStringLiteral("print.select_note")));
        return;
    }
    printFromPage(QStringLiteral("current"), nodeId);
}

void MainWindow::printBranch() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0) {
        QMessageBox::information(this,
                                 I18n::tr(QStringLiteral("dialog.print.title")),
                                 I18n::tr(QStringLiteral("print.select_note")));
        return;
    }
    printFromPage(QStringLiteral("branch"), nodeId);
}

void MainWindow::printTab() {
    BookPage *page = currentPage();
    if (!page)
        return;
    printFromPage(QStringLiteral("tab"), 0);
}

void MainWindow::printPreview() {
    BookPage *page = currentPage();
    if (!page)
        return;
    const qint64 nodeId = page->currentNodeId();
    if (nodeId <= 0) {
        QMessageBox::information(this,
                                 I18n::tr(QStringLiteral("dialog.print.title")),
                                 I18n::tr(QStringLiteral("print.select_note")));
        return;
    }
    QTextDocument *doc = buildPrintDocument(QStringLiteral("current"), nodeId);
    previewDocument(doc);
    delete doc;
}

void MainWindow::printFromPage(const QString &mode, qint64 nodeId) {
    QTextDocument *doc = buildPrintDocument(mode, nodeId);
    printDocument(doc);
    delete doc;
}

QTextDocument *MainWindow::buildPrintDocument(const QString &mode,
                                              qint64 nodeId) {
    auto *doc = new QTextDocument;
    QTextCursor cursor(doc);

    if (mode == QLatin1String("tab")) {
        BookPage *page = currentPage();
        if (!page)
            return doc;
        cursor.insertHtml(QStringLiteral("<h1>") + page->book().name.toHtmlEscaped() +
                          QStringLiteral("</h1>"));
        const TreeNodeView view = m_db->getBookTree(page->book().id);
        std::function<void(const TreeNodeView &, int)> append =
            [&cursor, &append](const TreeNodeView &node, int depth) {
                const int level = qMin(depth + 1, 6);
                cursor.insertHtml(
                    QStringLiteral("<h%1>").arg(level) +
                    node.node.title.toHtmlEscaped() +
                    QStringLiteral("</h%1>").arg(level));
                if (!node.node.content.isEmpty())
                    cursor.insertHtml(node.node.content);
                for (const TreeNodeView &child : node.children)
                    append(child, depth + 1);
            };
        for (const TreeNodeView &child : view.children)
            append(child, 0);
        return doc;
    }

    if (mode == QLatin1String("branch")) {
        const TreeNodeView view = m_db->getSubtree(nodeId);
        std::function<void(const TreeNodeView &, int)> append =
            [&cursor, &append](const TreeNodeView &node, int depth) {
                const int level = qMin(depth + 1, 6);
                cursor.insertHtml(
                    QStringLiteral("<h%1>").arg(level) +
                    node.node.title.toHtmlEscaped() +
                    QStringLiteral("</h%1>").arg(level));
                if (!node.node.content.isEmpty())
                    cursor.insertHtml(node.node.content);
                for (const TreeNodeView &child : node.children)
                    append(child, depth + 1);
            };
        append(view, 0);
        return doc;
    }

    const Node node = m_db->getNode(nodeId);
    cursor.insertHtml(QStringLiteral("<h1>") + node.title.toHtmlEscaped() +
                      QStringLiteral("</h1>"));
    const QString content =
        node.contentEncoding == ContentEncoding::Encrypted
            ? CryptoManager::decryptText(
                  QByteArray::fromBase64(node.content.toUtf8()),
                  m_db->password())
                  .toHtmlEscaped()
                  .replace(QLatin1Char('\n'), QStringLiteral("<br>"))
            : node.content;
    cursor.insertHtml(content);
    return doc;
}

void MainWindow::printDocument(QTextDocument *doc) {
    QPrinter printer;
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() == QDialog::Accepted)
        doc->print(&printer);
}

void MainWindow::previewDocument(QTextDocument *doc) {
    QPrinter printer;
    QPrintPreviewDialog dialog(&printer, this);
    connect(&dialog, &QPrintPreviewDialog::paintRequested, doc,
            &QTextDocument::print);
    dialog.exec();
}

void MainWindow::switchLanguage(const QString &lang) {
    I18n::setLanguage(lang);
    rebuildUi();
}

void MainWindow::rebuildUi() {
    const QList<QAction *> oldActions = menuBar()->actions();
    for (QAction *action : oldActions) {
        menuBar()->removeAction(action);
        QMenu *menu = qobject_cast<QMenu *>(action->menu());
        if (menu) {
            menu->clear();
            delete menu;  // also deletes child actions
        } else {
            delete action;
        }
    }
    if (m_toolBar) {
        removeToolBar(m_toolBar);
        delete m_toolBar;
        m_toolBar = nullptr;
    }
    buildMenus();
    buildToolbar();
    updateTitle();
}

void MainWindow::showAbout() {
    AboutDialog dialog(this);
    dialog.exec();
}