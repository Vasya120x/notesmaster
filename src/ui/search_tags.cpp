#include "ui/search_tags.h"

#include "core/database.h"
#include "core/i18n.h"
#include "core/models.h"

#include <QHBoxLayout>
#include <QListWidgetItem>
#include <QVBoxLayout>

namespace {

QString stripMarks(const QString &text) {
    QString out;
    out.reserve(text.size());
    int i = 0;
    while (i < text.size()) {
        if (text.mid(i).startsWith(QStringLiteral("<mark>")) ||
            text.mid(i).startsWith(QStringLiteral("</mark>"))) {
            const int end = text.indexOf(QLatin1Char('>'), i);
            if (end < 0) {
                break;
            }
            i = end + 1;
            continue;
        }
        out.append(text.at(i));
        ++i;
    }
    return out;
}

}

SearchAndTagsPanel::SearchAndTagsPanel(Database *db, QWidget *parent)
    : QWidget(parent), m_db(db) {
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(I18n::tr("search.placeholder"));
    m_searchEdit->setClearButtonEnabled(true);

    m_resultsList = new QListWidget(this);
    connect(m_resultsList, &QListWidget::itemClicked, this,
            &SearchAndTagsPanel::onResultClicked);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(400);
    connect(&m_debounce, &QTimer::timeout, this, &SearchAndTagsPanel::runSearch);
    connect(m_searchEdit, &QLineEdit::textChanged, this,
            [this]() { m_debounce.start(); });
    connect(m_searchEdit, &QLineEdit::returnPressed, this,
            &SearchAndTagsPanel::runSearch);

    QWidget *searchTab = new QWidget(this);
    QVBoxLayout *sl = new QVBoxLayout(searchTab);
    sl->setContentsMargins(4, 4, 4, 4);
    sl->addWidget(m_searchEdit);
    sl->addWidget(m_resultsList);

    m_tagsList = new QListWidget(this);
    connect(m_tagsList, &QListWidget::itemClicked, this,
            &SearchAndTagsPanel::onTagClicked);

    m_tagEdit = new QLineEdit(this);
    m_tagEdit->setPlaceholderText(I18n::tr("tag.placeholder"));
    connect(m_tagEdit, &QLineEdit::returnPressed, this,
            &SearchAndTagsPanel::addTagToCurrent);
    m_tagButton = new QPushButton(I18n::tr("tag.assign"), this);
    connect(m_tagButton, &QPushButton::clicked, this,
            &SearchAndTagsPanel::addTagToCurrent);
    QHBoxLayout *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_tagEdit);
    row->addWidget(m_tagButton);

    QWidget *tagsTab = new QWidget(this);
    QVBoxLayout *tl = new QVBoxLayout(tagsTab);
    tl->setContentsMargins(4, 4, 4, 4);
    tl->addLayout(row);
    tl->addWidget(m_tagsList);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(searchTab, I18n::tr("tab.search"));
    m_tabs->addTab(tagsTab, I18n::tr("tab.tags"));

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tabs);

    reloadTags();
}

void SearchAndTagsPanel::setCurrentNode(qint64 nodeId) {
    m_currentNodeId = nodeId;
    const bool has = nodeId >= 0;
    m_tagEdit->setEnabled(has);
    m_tagButton->setEnabled(has);
}

void SearchAndTagsPanel::reloadTags() {
    m_tagsList->clear();
    const QVector<Tag> tags = m_db->listTags();
    for (const Tag &tag : tags) {
        auto *item = new QListWidgetItem(tag.name, m_tagsList);
        item->setData(Qt::UserRole, QVariant::fromValue(tag.id));
        item->setForeground(Qt::gray);
        m_tagsList->addItem(item);
    }
}

void SearchAndTagsPanel::runSearch() {
    const QString query = m_searchEdit->text().trimmed();
    m_resultsList->clear();
    if (query.isEmpty()) {
        return;
    }
    const QVector<SearchResult> results = m_db->search(query);
    for (const SearchResult &r : results) {
        addResultItem(r.nodeId, r.title, r.snippet, r.bookName);
    }
}

void SearchAndTagsPanel::addResultItem(qint64 nodeId, const QString &title,
                                       const QString &snippet,
                                       const QString &bookName) {
    QString text = stripMarks(snippet).trimmed();
    if (text.isEmpty()) {
        text = title;
    }
    auto *item = new QListWidgetItem(title + QLatin1Char('\n') + text,
                                     m_resultsList);
    item->setData(Qt::UserRole, QVariant::fromValue(nodeId));
    item->setToolTip(bookName + QLatin1Char('\n') + title);
    m_resultsList->addItem(item);
}

void SearchAndTagsPanel::onResultClicked(QListWidgetItem *item) {
    const qint64 nodeId = item->data(Qt::UserRole).toLongLong();
    if (nodeId >= 0) {
        emit noteSelected(nodeId);
    }
}

void SearchAndTagsPanel::onTagClicked(QListWidgetItem *item) {
    const qint64 tagId = item->data(Qt::UserRole).toLongLong();
    if (tagId < 0) {
        return;
    }
    m_resultsList->clear();
    const QVector<Node> nodes = m_db->listNodesByTag(tagId);
    for (const Node &node : nodes) {
        addResultItem(node.id, node.title, QString(), QString());
    }
    m_tabs->setCurrentIndex(0);
}

void SearchAndTagsPanel::addTagToCurrent() {
    if (m_currentNodeId < 0) {
        return;
    }
    const QString name = m_tagEdit->text().trimmed();
    if (name.isEmpty()) {
        return;
    }
    const Tag tag = m_db->addTag(name);
    m_db->tagNode(m_currentNodeId, tag.id);
    m_tagEdit->clear();
    reloadTags();
}