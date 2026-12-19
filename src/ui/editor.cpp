#include "ui/editor.h"

#include "core/i18n.h"
#include "ui/icons.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QBuffer>
#include <QButtonGroup>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCursor>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMenu>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrameFormat>
#include <QTextListFormat>
#include <QTabletEvent>
#include <QTextTable>
#include <QTextTableFormat>
#include <QTimer>
#include <QToolTip>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidgetAction>

namespace {

const char *kToolbarQss = R"(
QWidget#WordToolbar {
    background: #f3f2f1;
    border-bottom: 1px solid #d2d0ce;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 3px;
    padding: 2px 4px;
    font-size: 9pt;
    color: #323130;
}
QToolButton:hover { background: #e1dfdd; }
QToolButton:pressed { background: #c8c6c4; }
QToolButton:checked {
    background: #c8c6c4;
    border: 1px solid #8a8886;
}
QComboBox {
    font-size: 9pt;
    padding: 1px 4px;
    border: 1px solid #d2d0ce;
    border-radius: 3px;
    background: white;
    color: #323130;
}
QComboBox:hover { border: 1px solid #8a8886; }
QWidget#ToolbarSep {
    background: #d2d0ce;
    max-width: 1px;
    min-width: 1px;
}
)";

const char *kCodeBlockTmpl =
    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"8\" "
    "style=\"background-color: #f6f8fa; border: 1px solid #d0d7de; "
    "margin: 6px 0;\"><tr><td><pre style=\"font-family: 'Consolas', "
    "'Courier New', monospace; font-size: 10pt; color: #1f2328; "
    "margin: 0; white-space: pre-wrap;\">{code}</pre></td></tr></table><p></p>";

const QString kCodeMarker = "#f6f8fa";

const QStringList kHighlightColors = {
    "#ffff00", "#abf2bc", "#add6ff", "#ffd9ec", ""};
const QStringList kHighlightKeys = {
    "hl.yellow", "hl.green", "hl.blue", "hl.pink", "hl.none"};

const QStringList kCodeKeywords = {
    "def", "class", "import", "from", "return", "if", "else", "elif",
    "for", "while", "try", "except", "SELECT", "FROM", "WHERE", "INSERT",
    "UPDATE", "function", "const", "let", "var", "async", "await",
    "true", "false", "None", "null"};

const QStringList kStyleNames = {
    "style.normal", "style.h1", "style.h2", "style.h3", "style.quote"};

const QStringList kFontSizes = {
    "8", "9", "10", "11", "12", "14", "16", "18", "20", "24", "28", "36"};

const QStringList kEmojis = {
    "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x8A", "\xF0\x9F\x98\x82",
    "\xF0\x9F\xA4\x94", "\xF0\x9F\x91\x8D", "\xF0\x9F\x91\x8E",
    "\xE2\x9C\x85", "\xE2\x9D\x8C", "\xE2\x9A\xA0\xEF\xB8\x8F",
    "\xE2\x84\xB9\xEF\xB8\x8F", "\xF0\x9F\x92\xA1", "\xF0\x9F\x94\xA5",
    "\xF0\x9F\x93\x8C", "\xF0\x9F\x93\x8E", "\xF0\x9F\x93\x81",
    "\xF0\x9F\x93\x84", "\xF0\x9F\x93\x9D", "\xF0\x9F\x93\x85",
    "\xE2\x8F\xB0", "\xF0\x9F\x94\x8D", "\xF0\x9F\x94\x92",
    "\xF0\x9F\x94\x91", "\xE2\xAD\x90", "\xF0\x9F\x9A\x80",
    "\xF0\x9F\x92\xBB", "\xF0\x9F\x90\x9B", "\xF0\x9F\x9B\xA0\xEF\xB8\x8F",
    "\xE2\x9A\x99\xEF\xB8\x8F", "\xF0\x9F\x93\x8A", "\xF0\x9F\x93\x88",
    "\xF0\x9F\x8E\xAF", "\xF0\x9F\x92\xAC", "\xF0\x9F\x94\x94",
    "\xE2\x9D\xA4\xEF\xB8\x8F", "\xF0\x9F\x8E\x89", "\xF0\x9F\x8F\x86",
    "\xE2\x9A\xA1", "\xF0\x9F\x94\x97", "\xF0\x9F\x93\x8B",
    "\xE2\x9C\x8F\xEF\xB8\x8F"};

const int kStylePropId = int(QTextFormat::UserProperty);

double styleSize(const QString &name) {
    if (name == "style.h1")
        return 20.0;
    if (name == "style.h2")
        return 16.0;
    if (name == "style.h3")
        return 13.0;
    return -1.0;
}

bool parseNoteLink(const QString &href, int &noteId, int &lineNumber) {
    static const QRegularExpression re("note://(\\d+)\\?line=(\\d+)");
    const QRegularExpressionMatch m = re.match(href);
    if (!m.hasMatch())
        return false;
    noteId = m.captured(1).toInt();
    lineNumber = m.captured(2).toInt();
    return true;
}

} // namespace

QStringList extractImageUrls(const QString &html);

LineNumberArea::LineNumberArea(RichTextEdit *editor, QWidget *parent)
    : QWidget(parent), m_editor(editor) {
}

QSize LineNumberArea::sizeHint() const {
    return m_editor->lineNumberAreaSizeHint();
}

void LineNumberArea::paintEvent(QPaintEvent *event) {
    m_editor->paintLineNumberArea(event);
}

CodeHighlighter::CodeHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent) {
    m_baseFormat.setFontFamilies({"Consolas"});

    m_keywordFormat.setForeground(QColor("#0550ae"));
    m_keywordFormat.setFontWeight(QFont::Bold);

    m_stringFormat.setForeground(QColor("#0a3069"));

    m_numberFormat.setForeground(QColor("#0550ae"));

    m_commentFormat.setForeground(QColor("#6e7781"));
    m_commentFormat.setFontItalic(true);

    m_tagFormat.setForeground(QColor("#8250df"));

    QString kw;
    for (int i = 0; i < kCodeKeywords.size(); ++i) {
        if (i > 0)
            kw += "|";
        kw += QRegularExpression::escape(kCodeKeywords[i]);
    }
    m_keywordRegex = QRegularExpression("\\b(" + kw + ")\\b");

    m_patterns.append(
        qMakePair(QRegularExpression("#[^\\n]*|//[^\\n]*|--[^\\n]*"),
                  m_commentFormat));
    m_patterns.append(
        qMakePair(QRegularExpression("\"[^\"\\n]*\"|'[^'\\n]*'"),
                  m_stringFormat));
    m_patterns.append(
        qMakePair(QRegularExpression("\\b\\d+(?:\\.\\d+)?\\b"),
                  m_numberFormat));
    m_patterns.append(
        qMakePair(QRegularExpression("@\\w+|<[^>\\n]+>"), m_tagFormat));
}

bool CodeHighlighter::inCodeTable(const QTextBlock &block) const {
    QTextCursor cursor(document());
    cursor.setPosition(block.position());
    QTextTable *table = cursor.currentTable();
    if (!table)
        return false;
    const QColor tableBg = table->format().background().color();
    if (tableBg.isValid() && tableBg.name().toLower() == kCodeMarker)
        return true;
    for (int row = 0; row < table->rows(); ++row) {
        for (int col = 0; col < table->columns(); ++col) {
            const QColor bg =
                table->cellAt(row, col).format().background().color();
            if (bg.isValid() && bg.name().toLower() == kCodeMarker)
                return true;
        }
    }
    return false;
}

void CodeHighlighter::highlightBlock(const QString &text) {
    setCurrentBlockState(0);
    if (!inCodeTable(currentBlock()))
        return;
    setFormat(0, text.length(), m_baseFormat);
    for (const auto &pattern : m_patterns) {
        QRegularExpressionMatchIterator it =
            pattern.first.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), pattern.second);
        }
    }
    QRegularExpressionMatchIterator it = m_keywordRegex.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), m_keywordFormat);
    }
}

RichTextEdit::RichTextEdit(QWidget *parent)
    : QTextEdit(parent) {
    m_lineNumberArea = new LineNumberArea(this);
    m_lineNumberArea->hide();
    m_network = new QNetworkAccessManager(this);
    setFont(QFont("Segoe UI", 11));
    setMouseTracking(true);
    connect(document(), &QTextDocument::blockCountChanged, this,
            [this](int) { updateLineNumberAreaWidth(); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this,
            [this](int) { m_lineNumberArea->update(); });
    connect(this, &QTextEdit::textChanged, this,
            [this]() { m_lineNumberArea->update(); });
}

void RichTextEdit::setNotes(const QList<NoteEntry> &notes) {
    m_notes = notes;
}

void RichTextEdit::setCurrentNoteId(int noteId) {
    m_currentNoteId = noteId;
}

void RichTextEdit::toggleLineNumbers(bool visible) {
    m_showLineNumbers = visible;
    updateLineNumberAreaWidth();
    m_lineNumberArea->update();
}

int RichTextEdit::lineNumberAreaWidth() const {
    return m_showLineNumbers ? 40 : 0;
}

void RichTextEdit::mouseMoveEvent(QMouseEvent *event) {
    const QString anchor = anchorAt(event->pos());
    if (anchor.startsWith("note://")) {
        viewport()->setCursor(Qt::PointingHandCursor);
        int targetId = 0;
        int lineNumber = 0;
        parseNoteLink(anchor, targetId, lineNumber);
        const NoteEntry *entry = nullptr;
        for (const NoteEntry &note : m_notes) {
            if (note.id == targetId) {
                entry = &note;
                break;
            }
        }
        const QPoint pos = event->globalPosition().toPoint();
        if (entry) {
            const QStringList lines = entry->text.split('\n');
            QString preview;
            if (lineNumber > 0 && lineNumber <= lines.size())
                preview = lines[lineNumber - 1].left(120);
            QString tip = I18n::tr("tooltip.note_link");
            tip.replace("{title}", entry->title)
                .replace("{line}", QString::number(lineNumber))
                .replace("{preview}", preview);
            QToolTip::showText(pos, tip, this);
        } else {
            QString tip = I18n::tr("tooltip.note_link_missing");
            tip.replace("{note_id}", QString::number(targetId))
                .replace("{line}", QString::number(lineNumber));
            QToolTip::showText(pos, tip, this);
        }
        QTextEdit::mouseMoveEvent(event);
        return;
    }
    QToolTip::hideText();
    if (!anchor.isEmpty())
        viewport()->setCursor(Qt::PointingHandCursor);
    else
        viewport()->setCursor(Qt::IBeamCursor);
    QTextEdit::mouseMoveEvent(event);
}

void RichTextEdit::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton &&
        (event->modifiers() & Qt::ControlModifier)) {
        const QString url = anchorAt(event->pos());
        if (url.startsWith("note://")) {
            int targetId = 0;
            int lineNumber = 0;
            if (parseNoteLink(url, targetId, lineNumber) && targetId) {
                emit internalLinkClicked(targetId, lineNumber);
                return;
            }
        }
        if (!url.isEmpty()) {
            QDesktopServices::openUrl(QUrl(url));
            return;
        }
    }
    QTextEdit::mousePressEvent(event);
}

void RichTextEdit::insertImageUrl(const QString &url) {
    QTextCursor cursor = textCursor();
    cursor.insertHtml("<img src=\"" + url.toHtmlEscaped() + "\"><br>");
    setTextCursor(cursor);
    if (!m_currentNoteId)
        return;
    downloadImage(url);
}

void RichTextEdit::insertFromMimeData(const QMimeData *source) {
    QTextEdit::insertFromMimeData(source);
    const QString html = source->html();
    if (html.isEmpty() || !m_currentNoteId)
        return;
    const QStringList urls = extractImageUrls(html);
    for (const QString &url : urls)
        downloadImage(url);
}

void RichTextEdit::downloadImage(const QString &url) {
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", "Mozilla/5.0");
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, url]() { onImageFinished(reply, url); });
}

void RichTextEdit::onImageFinished(QNetworkReply *reply, const QString &url) {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError)
        return;
    QImage img;
    if (!img.loadFromData(reply->readAll()))
        return;
    if (img.width() > 600)
        img = img.scaledToWidth(600, Qt::SmoothTransformation);
    QBuffer buf;
    buf.open(QBuffer::WriteOnly);
    if (!img.save(&buf, "PNG"))
        return;
    const QString dataUri =
        "data:image/png;base64," + QString::fromLatin1(buf.data().toBase64());
    QString html = toHtml();
    bool changed = false;
    QString escaped = url;
    escaped.replace("&", "&amp;");
    const QStringList variants = {url, escaped};
    for (const QString &variant : variants) {
        if (html.contains(variant)) {
            html.replace(variant, dataUri);
            changed = true;
        }
    }
    if (!changed)
        return;
    const int cursorPos = textCursor().position();
    const int vScroll = verticalScrollBar()->value();
    const int hScroll = horizontalScrollBar()->value();
    setHtml(html);
    QTextCursor cursor = textCursor();
    cursor.setPosition(qMin(cursorPos, int(toPlainText().length())));
    setTextCursor(cursor);
    verticalScrollBar()->setValue(vScroll);
    horizontalScrollBar()->setValue(hScroll);
    document()->setModified(true);
    emit noteDirty();
}

EditorContainer::EditorContainer(QWidget *parent)
    : QWidget(parent) {
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(1000);
    connect(m_debounce, &QTimer::timeout, this, &EditorContainer::emitChange);

    m_rich = new RichTextEdit(this);
    m_rich->setAcceptRichText(true);
    m_rich->setPlaceholderText(I18n::tr("editor.placeholder"));
    connect(m_rich, &RichTextEdit::noteDirty, this, [this]() {
        if (!m_loading && m_nodeId)
            m_debounce->start(0);
    });
    connect(m_rich, &RichTextEdit::internalLinkClicked, this,
            &EditorContainer::internalLinkClicked);
    connect(m_rich, &RichTextEdit::internalLinkClicked, this,
            [this](int noteId, int lineNumber) {
                if (noteId == m_nodeId)
                    scrollToLine(lineNumber);
            });
    m_highlighter = new CodeHighlighter(m_rich->document());

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 4);
    root->setSpacing(0);

    QWidget *toolbar = new QWidget(this);
    toolbar->setObjectName("WordToolbar");
    toolbar->setStyleSheet(QString::fromLatin1(kToolbarQss));
    toolbar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(6, 3, 6, 3);
    toolbarLayout->setSpacing(4);
    root->addWidget(toolbar);

    QWidget *fontGroup = new QWidget(toolbar);
    QVBoxLayout *fontLayout = new QVBoxLayout(fontGroup);
    fontLayout->setContentsMargins(0, 0, 0, 0);
    fontLayout->setSpacing(2);

    QHBoxLayout *fontRow1 = new QHBoxLayout();
    fontRow1->setContentsMargins(0, 0, 0, 0);
    fontRow1->setSpacing(2);

    m_fontCombo = new QFontComboBox(fontGroup);
    m_fontCombo->setFixedWidth(145);
    m_fontCombo->setToolTip(I18n::tr("toolbar.font"));
    connect(m_fontCombo, &QFontComboBox::activated, this,
            [this](int index) { applyFont(m_fontCombo->itemText(index)); });
    fontRow1->addWidget(m_fontCombo);

    m_sizeCombo = new QComboBox(fontGroup);
    m_sizeCombo->addItems(kFontSizes);
    m_sizeCombo->setCurrentText("11");
    m_sizeCombo->setFixedWidth(52);
    m_sizeCombo->setToolTip(I18n::tr("toolbar.font_size"));
    connect(m_sizeCombo, QOverload<int>::of(&QComboBox::activated), this,
            [this](int index) { applySize(m_sizeCombo->itemText(index)); });
    fontRow1->addWidget(m_sizeCombo);

    makeButton(fontRow1, "", I18n::tr("toolbar.clear_format"),
               [this](bool) { clearFormatting(); }, false,
               makeOfficeIcon("clear_fmt"));
    fontLayout->addLayout(fontRow1);

    QHBoxLayout *fontRow2 = new QHBoxLayout();
    fontRow2->setContentsMargins(0, 0, 0, 0);
    fontRow2->setSpacing(2);

    m_btnBold = makeButton(
        fontRow2, "", I18n::tr("toolbar.bold"),
        [this](bool) { toggleBold(); }, true, makeOfficeIcon("bold"));
    m_btnItalic = makeButton(
        fontRow2, "", I18n::tr("toolbar.italic"),
        [this](bool) { toggleItalic(); }, true, makeOfficeIcon("italic"));
    m_btnUnder = makeButton(
        fontRow2, "", I18n::tr("toolbar.underline"),
        [this](bool) { toggleUnderline(); }, true,
        makeOfficeIcon("underline"));
    m_btnStrike = makeButton(
        fontRow2, "", I18n::tr("toolbar.strike"),
        [this](bool) { toggleStrike(); }, true, makeOfficeIcon("strike"));
    makeButton(fontRow2, "", I18n::tr("toolbar.subscript"),
               [this](bool) { setVerticalAdjust(QTextCharFormat::AlignSubScript); },
               false, makeOfficeIcon("sub"));
    makeButton(fontRow2, "", I18n::tr("toolbar.superscript"),
               [this](bool) { setVerticalAdjust(QTextCharFormat::AlignSuperScript); },
               false, makeOfficeIcon("sup"));
    fontRow2->addWidget(makeSeparator(toolbar));

    makeButton(fontRow2, "", I18n::tr("toolbar.font_color"),
               [this](bool) { pickColor(); }, false,
               makeOfficeIcon("font_color"));

    QToolButton *btnMarker = new QToolButton(fontGroup);
    btnMarker->setIcon(makeOfficeIcon("highlight"));
    btnMarker->setIconSize(QSize(18, 18));

    QHBoxLayout *styleRow2 = new QHBoxLayout();
    styleRow2->setContentsMargins(0, 0, 0, 0);
    styleRow2->setSpacing(2);

    makeButton(styleRow2, "", I18n::tr("toolbar.hr"),
               [this](bool) { insertHorizontalRule(); }, false,
               makeOfficeIcon("hr"));
    btnMarker->setToolTip(I18n::tr("toolbar.highlight_color"));
    btnMarker->setPopupMode(QToolButton::InstantPopup);
    QMenu *markerMenu = new QMenu(btnMarker);
    for (int i = 0; i < kHighlightColors.size(); ++i) {
        const QString color = kHighlightColors[i];
        QAction *act = markerMenu->addAction(I18n::tr(kHighlightKeys[i]));
        connect(act, &QAction::triggered, this, [this, color]() {
            applyHighlight(color);
        });
    }
    btnMarker->setMenu(markerMenu);
    fontRow2->addWidget(btnMarker);

    fontLayout->addLayout(fontRow2);
    toolbarLayout->addWidget(fontGroup);
    toolbarLayout->addWidget(makeGroupSeparator(toolbar));

    QWidget *paraGroup = new QWidget(toolbar);
    QVBoxLayout *paraLayout = new QVBoxLayout(paraGroup);
    paraLayout->setContentsMargins(0, 0, 0, 0);
    paraLayout->setSpacing(2);

    QHBoxLayout *paraRow1 = new QHBoxLayout();
    paraRow1->setContentsMargins(0, 0, 0, 0);
    paraRow1->setSpacing(2);

    makeButton(paraRow1, "", I18n::tr("toolbar.bullet_list"),
               [this](bool) { insertBulletList(); }, false,
               makeOfficeIcon("list_bullet"));
    makeButton(paraRow1, "", I18n::tr("toolbar.number_list"),
               [this](bool) { insertNumberList(); }, false,
               makeOfficeIcon("list_number"));
    makeButton(paraRow1, "", I18n::tr("toolbar.line_numbers"),
               [this](bool checked) { m_rich->toggleLineNumbers(checked); },
               true, makeOfficeIcon("line_numbers"));
    paraRow1->addWidget(makeSeparator(toolbar));
    makeButton(paraRow1, "", I18n::tr("toolbar.indent_dec"),
               [this](bool) { decreaseIndent(); }, false,
               makeOfficeIcon("indent_dec"));
    makeButton(paraRow1, "", I18n::tr("toolbar.indent_inc"),
               [this](bool) { increaseIndent(); }, false,
               makeOfficeIcon("indent_inc"));
    paraLayout->addLayout(paraRow1);

    QHBoxLayout *paraRow2 = new QHBoxLayout();
    paraRow2->setContentsMargins(0, 0, 0, 0);
    paraRow2->setSpacing(2);

    m_btnAlignLeft = makeButton(
        paraRow2, "", I18n::tr("toolbar.align_left"),
        [this](bool) { setAlignment(Qt::AlignLeft); }, true,
        makeOfficeIcon("align_left"));
    m_btnAlignCenter = makeButton(
        paraRow2, "", I18n::tr("toolbar.align_center"),
        [this](bool) { setAlignment(Qt::AlignHCenter); }, true,
        makeOfficeIcon("align_center"));
    m_btnAlignRight = makeButton(
        paraRow2, "", I18n::tr("toolbar.align_right"),
        [this](bool) { setAlignment(Qt::AlignRight); }, true,
        makeOfficeIcon("align_right"));
    m_btnAlignJustify = makeButton(
        paraRow2, "", I18n::tr("toolbar.align_justify"),
        [this](bool) { setAlignment(Qt::AlignJustify); }, true,
        makeOfficeIcon("align_justify"));

    QButtonGroup *alignGroup = new QButtonGroup(this);
    alignGroup->setExclusive(true);
    alignGroup->addButton(m_btnAlignLeft);
    alignGroup->addButton(m_btnAlignCenter);
    alignGroup->addButton(m_btnAlignRight);
    alignGroup->addButton(m_btnAlignJustify);

    paraLayout->addLayout(paraRow2);
    toolbarLayout->addWidget(paraGroup);
    toolbarLayout->addWidget(makeGroupSeparator(toolbar));

    QWidget *styleGroup = new QWidget(toolbar);
    QVBoxLayout *styleLayout = new QVBoxLayout(styleGroup);
    styleLayout->setContentsMargins(0, 0, 0, 0);
    styleLayout->setSpacing(2);

    QHBoxLayout *styleRow1 = new QHBoxLayout();
    styleRow1->setContentsMargins(0, 0, 0, 0);
    styleRow1->setSpacing(2);

    m_styleCombo = new QComboBox(styleGroup);
    for (const QString &name : kStyleNames)
        m_styleCombo->addItem(I18n::tr(name));
    m_styleCombo->setToolTip(I18n::tr("toolbar.paragraph_style"));
    connect(m_styleCombo, QOverload<int>::of(&QComboBox::activated), this,
            [this](int index) { applyStyle(index); });
    styleRow1->addWidget(m_styleCombo);
    styleLayout->addLayout(styleRow1);

    m_btnEmoji = new QToolButton(styleGroup);
    m_btnEmoji->setIcon(makeOfficeIcon("emoji"));
    m_btnEmoji->setIconSize(QSize(18, 18));
    m_btnEmoji->setToolTip(I18n::tr("toolbar.insert_emoji"));
    m_btnEmoji->setPopupMode(QToolButton::InstantPopup);
    QMenu *emojiMenu = new QMenu(m_btnEmoji);
    QWidget *emojiHost = new QWidget();
    QGridLayout *emojiGrid = new QGridLayout(emojiHost);
    emojiGrid->setContentsMargins(6, 6, 6, 6);
    emojiGrid->setSpacing(2);
    for (int i = 0; i < kEmojis.size(); ++i) {
        const QString emoji = kEmojis[i];
        QToolButton *b = new QToolButton();
        b->setText(emoji);
        b->setFixedSize(30, 30);
        b->setFont(QFont("Segoe UI Emoji", 13));
        b->setStyleSheet(
            "QToolButton { border: none; border-radius: 3px; }"
            "QToolButton:hover { background: #e1dfdd; }");
        connect(b, &QToolButton::clicked, this, [this, emoji]() {
            insertEmoji(emoji);
        });
        emojiGrid->addWidget(b, i / 8, i % 8);
    }
    QWidgetAction *emojiAction = new QWidgetAction(emojiMenu);
    emojiAction->setDefaultWidget(emojiHost);
    emojiMenu->addAction(emojiAction);
    m_btnEmoji->setMenu(emojiMenu);
    styleRow2->addWidget(m_btnEmoji);

    makeButton(styleRow2, "</>", I18n::tr("toolbar.code_block"),
               [this](bool) { insertCodeBlock(); });
    styleLayout->addLayout(styleRow2);

    toolbarLayout->addWidget(styleGroup);
    toolbarLayout->addWidget(makeGroupSeparator(toolbar));

    QWidget *insertGroup = new QWidget(toolbar);
    QVBoxLayout *insertLayout = new QVBoxLayout(insertGroup);
    insertLayout->setContentsMargins(0, 0, 0, 0);
    insertLayout->setSpacing(2);

    QHBoxLayout *insertRow1 = new QHBoxLayout();
    insertRow1->setContentsMargins(0, 0, 0, 0);
    insertRow1->setSpacing(2);

    m_btnLink = new QToolButton(insertGroup);
    m_btnLink->setIcon(makeOfficeIcon("link"));
    m_btnLink->setIconSize(QSize(18, 18));
    m_btnLink->setToolTip(I18n::tr("toolbar.insert_link"));
    m_btnLink->setPopupMode(QToolButton::InstantPopup);
    QMenu *linkMenu = new QMenu(m_btnLink);
    connect(linkMenu->addAction(I18n::tr("link.web")), &QAction::triggered,
            this, [this]() { insertWebLink(); });
    connect(linkMenu->addAction(I18n::tr("link.note")), &QAction::triggered,
            this, [this]() { insertNoteLink(); });
    m_btnLink->setMenu(linkMenu);
    insertRow1->addWidget(m_btnLink);

    m_btnImage = new QToolButton(insertGroup);
    m_btnImage->setIcon(makeOfficeIcon("image"));
    m_btnImage->setIconSize(QSize(18, 18));
    m_btnImage->setToolTip(I18n::tr("toolbar.insert_image"));
    m_btnImage->setPopupMode(QToolButton::InstantPopup);
    QMenu *imgMenu = new QMenu(m_btnImage);
    connect(imgMenu->addAction(I18n::tr("image.from_file")),
            &QAction::triggered, this, [this]() { insertImageFromFile(); });
    connect(imgMenu->addAction(I18n::tr("image.from_url")),
            &QAction::triggered, this, [this]() { insertImageFromUrl(); });
    m_btnImage->setMenu(imgMenu);
    insertRow1->addWidget(m_btnImage);

    makeButton(insertRow1, "", I18n::tr("toolbar.insert_table"),
               [this](bool) { insertTable(); }, false,
               makeOfficeIcon("table"));
    insertLayout->addLayout(insertRow1);
    insertLayout->addStretch(1);

    toolbarLayout->addWidget(insertGroup);
    toolbarLayout->addStretch(1);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_rich);
    root->addWidget(m_stack);

    m_codeShortcut = new QShortcut(QKeySequence("Ctrl+Shift+C"), this);
    connect(m_codeShortcut, &QShortcut::activated, this,
            [this]() { insertCodeBlock(); });
    m_boldShortcut = new QShortcut(QKeySequence("Ctrl+B"), this);
    connect(m_boldShortcut, &QShortcut::activated, this,
            [this]() { toggleBold(); });
    m_italicShortcut = new QShortcut(QKeySequence("Ctrl+I"), this);
    connect(m_italicShortcut, &QShortcut::activated, this,
            [this]() { toggleItalic(); });
    m_underShortcut = new QShortcut(QKeySequence("Ctrl+U"), this);
    connect(m_underShortcut, &QShortcut::activated, this,
            [this]() { toggleUnderline(); });

    connect(m_rich, &QTextEdit::textChanged, this,
            [this]() { scheduleSave(); });
    connect(m_rich, &QTextEdit::cursorPositionChanged, this,
            [this]() { syncToolbar(); });
}

QToolButton *EditorContainer::makeButton(
    QHBoxLayout *layout, const QString &label, const QString &tip,
    std::function<void(bool)> slot, bool checkable, const QIcon &icon) {
    QToolButton *btn = new QToolButton(this);
    if (!icon.isNull()) {
        btn->setIcon(icon);
        btn->setIconSize(QSize(18, 18));
        btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
    } else {
        btn->setText(label);
    }
    btn->setToolTip(tip);
    btn->setCheckable(checkable);
    connect(btn, &QToolButton::clicked, this, [slot](bool checked) {
        slot(checked);
    });
    layout->addWidget(btn);
    return btn;
}

QWidget *EditorContainer::makeSeparator(QWidget *parent) {
    QWidget *sep = new QWidget(parent);
    sep->setObjectName("ToolbarSep");
    sep->setFixedWidth(1);
    sep->setMinimumHeight(24);
    return sep;
}

QWidget *EditorContainer::makeGroupSeparator(QWidget *parent) {
    QWidget *sep = new QWidget(parent);
    sep->setObjectName("ToolbarSep");
    sep->setFixedWidth(1);
    sep->setMinimumHeight(36);
    return sep;
}

void EditorContainer::loadNote(int noteId, const QString &content) {
    m_debounce->stop();
    m_loading = true;
    m_nodeId = noteId;
    m_rich->setCurrentNoteId(noteId);
    m_rich->setHtml(content);
    m_rich->document()->setModified(false);
    m_loading = false;
    syncToolbar();
}

void EditorContainer::setAvailableNotes(const QList<NoteEntry> &notes) {
    m_notes = notes;
    m_rich->setNotes(notes);
}

QString EditorContainer::currentContent() const {
    return m_rich->toHtml();
}

void EditorContainer::flush() {
    if (m_debounce->isActive()) {
        m_debounce->stop();
        emitChange();
    }
}

void EditorContainer::scheduleSave() {
    if (m_loading || !m_nodeId)
        return;
    m_debounce->start();
}

void EditorContainer::emitChange() {
    if (m_loading || !m_nodeId)
        return;
    emit contentChanged(m_nodeId, m_rich->toHtml());
}

void EditorContainer::scrollToLine(int lineNumber) {
    QTextDocument *doc = m_rich->document();
    QTextBlock block = doc->findBlockByNumber(qMax(0, lineNumber - 1));
    if (!block.isValid())
        return;
    QTextCursor cursor(block);
    m_rich->setTextCursor(cursor);
    m_rich->ensureCursorVisible();
    QTextCursor highlight(block);
    highlight.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    QTextCharFormat fmt;
    fmt.setBackground(QColor("#fff3b0"));
    QTextEdit::ExtraSelection sel;
    sel.cursor = highlight;
    sel.format = fmt;
    m_rich->setExtraSelections({sel});
    QTimer::singleShot(1500, this, [this]() {
        m_rich->setExtraSelections({});
    });
}

void EditorContainer::insertEmoji(const QString &emoji) {
    m_rich->insertPlainText(emoji);
    m_rich->setFocus();
}

void EditorContainer::toggleBold() {
    QTextCursor cursor = m_rich->textCursor();
    const bool bold = cursor.charFormat().fontWeight() >= QFont::Bold;
    QTextCharFormat fmt;
    fmt.setFontWeight(bold ? QFont::Normal : QFont::Bold);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::toggleItalic() {
    QTextCursor cursor = m_rich->textCursor();
    const bool italic = cursor.charFormat().fontItalic();
    QTextCharFormat fmt;
    fmt.setFontItalic(!italic);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::toggleUnderline() {
    QTextCursor cursor = m_rich->textCursor();
    const bool under =
        cursor.charFormat().fontUnderline() != QTextCharFormat::NoUnderline;
    QTextCharFormat fmt;
    fmt.setFontUnderline(under ? QTextCharFormat::NoUnderline
                               : QTextCharFormat::SingleUnderline);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::toggleStrike() {
    QTextCursor cursor = m_rich->textCursor();
    const bool strike = cursor.charFormat().fontStrikeOut();
    QTextCharFormat fmt;
    fmt.setFontStrikeOut(!strike);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::setVerticalAdjust(
    QTextCharFormat::VerticalAlignment adjustment) {
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    fmt.setVerticalAlignment(adjustment);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::pickColor() {
    const QColor color = QColorDialog::getColor(
        m_rich->textColor(), this, I18n::tr("toolbar.font_color"));
    if (!color.isValid())
        return;
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    fmt.setForeground(color);
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::applyHighlight(const QString &colorHex) {
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    if (colorHex.isEmpty()) {
        fmt.setBackground(QBrush());
    } else {
        fmt.setBackground(QColor(colorHex));
    }
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::setAlignment(Qt::Alignment alignment) {
    QTextCursor cursor = m_rich->textCursor();
    QTextBlockFormat fmt;
    fmt.setAlignment(alignment);
    cursor.mergeBlockFormat(fmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::increaseIndent() {
    QTextCursor cursor = m_rich->textCursor();
    QTextBlockFormat fmt = cursor.blockFormat();
    fmt.setIndent(fmt.indent() + 1);
    cursor.mergeBlockFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::decreaseIndent() {
    QTextCursor cursor = m_rich->textCursor();
    QTextBlockFormat fmt = cursor.blockFormat();
    fmt.setIndent(qMax(0, fmt.indent() - 1));
    cursor.mergeBlockFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::toggleList(int style) {
    QTextCursor cursor = m_rich->textCursor();
    QTextListFormat fmt;
    fmt.setStyle(static_cast<QTextListFormat::Style>(style));
    cursor.createList(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::insertBulletList() {
    toggleList(int(QTextListFormat::ListDisc));
}

void EditorContainer::insertNumberList() {
    toggleList(int(QTextListFormat::ListDecimal));
}

void EditorContainer::insertTable() {
    QDialog dialog(this);
    dialog.setWindowTitle(I18n::tr("toolbar.insert_table"));
    QFormLayout *form = new QFormLayout(&dialog);
    QSpinBox *rows = new QSpinBox(&dialog);
    rows->setRange(1, 20);
    rows->setValue(3);
    QSpinBox *cols = new QSpinBox(&dialog);
    cols->setRange(1, 20);
    cols->setValue(3);
    form->addRow(I18n::tr("dialog.table.rows"), rows);
    form->addRow(I18n::tr("dialog.table.cols"), cols);
    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                             &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QTextTableFormat fmt;
    fmt.setCellPadding(4);
    fmt.setBorder(1);
    fmt.setBorderBrush(QColor("#d0d7de"));
    fmt.setCellSpacing(0);
    m_rich->textCursor().insertTable(rows->value(), cols->value(), fmt);
    m_rich->setFocus();
}

void EditorContainer::insertHorizontalRule() {
    m_rich->textCursor().insertHtml(
        "<hr style=\"border: none; border-top: 2px solid #d0d7de; "
        "margin: 12px 0;\">");
    m_rich->setFocus();
}

void EditorContainer::insertImageFromFile() {
    const QString path = QFileDialog::getOpenFileName(
        this, I18n::tr("dialog.image.title"), QString(),
        I18n::tr("dialog.image.filter"));
    if (path.isEmpty())
        return;
    QImage img(path);
    if (img.isNull())
        return;
    if (img.width() > 600)
        img = img.scaledToWidth(600, Qt::SmoothTransformation);
    QBuffer buf;
    buf.open(QBuffer::WriteOnly);
    img.save(&buf, "PNG");
    const QString dataUri =
        "data:image/png;base64," + QString::fromLatin1(buf.data().toBase64());
    m_rich->textCursor().insertHtml("<img src=\"" + dataUri + "\"><br>");
    m_rich->setFocus();
}

void EditorContainer::insertImageFromUrl() {
    const QString url = QInputDialog::getText(
        this, I18n::tr("dialog.image.url_title"),
        I18n::tr("dialog.image.url_prompt"),
        QLineEdit::Normal, QString(), nullptr).trimmed();
    if (url.isEmpty())
        return;
    m_rich->insertImageUrl(url);
    m_rich->setFocus();
}

void EditorContainer::insertWebLink() {
    const QString url = QInputDialog::getText(
        this, I18n::tr("link.web"), I18n::tr("dialog.link.url"),
        QLineEdit::Normal, "https://", nullptr).trimmed();
    if (url.isEmpty() || url == "https://")
        return;
    QTextCursor cursor = m_rich->textCursor();
    cursor.insertHtml("<a href=\"" + url.toHtmlEscaped() + "\">" +
                      url.toHtmlEscaped() + "</a>");
    m_rich->setTextCursor(cursor);
    m_rich->setFocus();
}

void EditorContainer::insertNoteLink() {
    if (m_notes.isEmpty())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(I18n::tr("dialog.note_link.title"));
    dialog.setMinimumWidth(420);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(I18n::tr("dialog.note_link.note"), &dialog));
    QComboBox *combo = new QComboBox(&dialog);
    for (const NoteEntry &note : m_notes)
        combo->addItem(note.title, note.id);
    layout->addWidget(combo);
    QHBoxLayout *lineRow = new QHBoxLayout();
    lineRow->addWidget(new QLabel(I18n::tr("dialog.note_link.line"), &dialog));
    QSpinBox *spin = new QSpinBox(&dialog);
    spin->setRange(1, 9999);
    spin->setValue(1);
    lineRow->addWidget(spin);
    lineRow->addStretch(1);
    layout->addLayout(lineRow);
    QLabel *preview = new QLabel(&dialog);
    preview->setWordWrap(true);
    preview->setStyleSheet("color: #57606a; font-style: italic;");
    layout->addWidget(preview);
    auto updatePreview = [combo, spin, preview, this]() {
        if (combo->currentIndex() < 0)
            return;
        const int id = combo->currentData().toInt();
        const NoteEntry *entry = nullptr;
        for (const NoteEntry &note : m_notes) {
            if (note.id == id) {
                entry = &note;
                break;
            }
        }
        if (!entry) {
            preview->clear();
            return;
        }
        const QStringList lines = entry->text.split('\n');
        spin->blockSignals(true);
        spin->setRange(1, qMax(1, lines.size()));
        spin->blockSignals(false);
        const int line = qBound(1, spin->value(), lines.size());
        const QString lineText = lines.value(line - 1).trimmed();
        preview->setText(QString::fromUtf8("\u00ab") +
                         (lineText.isEmpty()
                              ? I18n::tr("dialog.note_link.empty_line")
                              : lineText.left(200)) +
                         QString::fromUtf8("\u00bb"));
    };
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged),
            updatePreview);
    connect(spin, qOverload<int>(&QSpinBox::valueChanged), updatePreview);
    updatePreview();
    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const int targetId = combo->currentData().toInt();
    const int lineNum = spin->value();
    QString title;
    for (const NoteEntry &note : m_notes) {
        if (note.id == targetId) {
            title = note.title;
            break;
        }
    }
    QTextCursor cursor = m_rich->textCursor();
    const QString selected =
        cursor.selectedText().replace(QChar(0x2029), "\n").trimmed();
    const QString label =
        selected.isEmpty() ? title.toHtmlEscaped() : selected.toHtmlEscaped();
    cursor.insertHtml("<a href=\"note://" + QString::number(targetId) +
                      "?line=" + QString::number(lineNum) +
                      "\" style=\"color: #8250df; text-decoration: underline;\">" +
                      label + "</a>");
    m_rich->setTextCursor(cursor);
    m_rich->setFocus();
    scheduleSave();
}

void EditorContainer::insertCodeBlock() {
    QTextCursor cursor = m_rich->textCursor();
    QString code = cursor.selectedText().replace(QChar(0x2029), "\n");
    if (code.isEmpty())
        code = I18n::tr("code.placeholder");
    QString tmpl = QString::fromUtf8(kCodeBlockTmpl);
    tmpl.replace("{code}", code.toHtmlEscaped().replace("\n", "<br>"));
    cursor.insertHtml(tmpl);
    m_rich->setTextCursor(cursor);
    m_rich->setFocus();
}

void EditorContainer::clearFormatting() {
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    fmt.setFont(QFont("Segoe UI", 11));
    cursor.setCharFormat(fmt);
    QTextBlockFormat blockFmt;
    cursor.mergeBlockFormat(blockFmt);
    m_rich->setTextCursor(cursor);
    syncToolbar();
}

void EditorContainer::applyStyle(int index) {
    if (index < 0 || index >= kStyleNames.size())
        return;
    QTextCursor cursor = m_rich->textCursor();
    QTextBlockFormat blockFmt;
    blockFmt.setTopMargin(4);
    blockFmt.setBottomMargin(4);
    blockFmt.setProperty(kStylePropId, kStyleNames[index]);
    const double size = styleSize(kStyleNames[index]);
    if (size > 0) {
        QTextCharFormat fmt;
        fmt.setFontPointSize(size);
        if (index == 1)
            fmt.setFontWeight(QFont::Bold);
        cursor.mergeCharFormat(fmt);
    }
    if (index == 4) {
        blockFmt.setLeftMargin(24);
        QTextCharFormat fmt;
        fmt.setForeground(QColor("#6e7781"));
        fmt.setFontItalic(true);
        cursor.mergeCharFormat(fmt);
    }
    cursor.mergeBlockFormat(blockFmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::syncToolbar() {
    if (m_syncing)
        return;
    m_syncing = true;
    const QTextCursor cursor = m_rich->textCursor();
    const QTextCharFormat charFmt = cursor.charFormat();
    const QTextBlockFormat blockFmt = cursor.blockFormat();

    const QStringList families = charFmt.fontFamilies().toStringList();
    if (families.isEmpty())
        m_fontCombo->setCurrentText("Segoe UI");
    else
        m_fontCombo->setCurrentText(families.first());

    const double ptSize = charFmt.fontPointSize();
    if (ptSize > 0) {
        const int idx = kFontSizes.indexOf(QString::number(int(ptSize)));
        if (idx >= 0)
            m_sizeCombo->setCurrentIndex(idx);
    }

    m_btnBold->setChecked(charFmt.fontWeight() >= QFont::Bold);
    m_btnItalic->setChecked(charFmt.fontItalic());
    m_btnUnder->setChecked(
        charFmt.fontUnderline() != QTextCharFormat::NoUnderline);
    m_btnStrike->setChecked(charFmt.fontStrikeOut());

    const Qt::Alignment alignment = blockFmt.alignment();
    if (alignment == Qt::AlignHCenter)
        m_btnAlignCenter->setChecked(true);
    else if (alignment == Qt::AlignRight)
        m_btnAlignRight->setChecked(true);
    else if (alignment == Qt::AlignJustify)
        m_btnAlignJustify->setChecked(true);
    else
        m_btnAlignLeft->setChecked(true);

    const QString styleKey = blockFmt.property(kStylePropId).toString();
    const int styleIdx = kStyleNames.indexOf(styleKey);
    if (styleIdx >= 0) {
        m_styleCombo->blockSignals(true);
        m_styleCombo->setCurrentIndex(styleIdx);
        m_styleCombo->blockSignals(false);
    }
    m_syncing = false;
}

void EditorContainer::applyFont(const QString &family) {
    if (family.isEmpty())
        return;
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    fmt.setFontFamilies({family});
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
}

void EditorContainer::applySize(const QString &size) {
    QTextCursor cursor = m_rich->textCursor();
    QTextCharFormat fmt;
    fmt.setFontPointSize(size.toDouble());
    cursor.mergeCharFormat(fmt);
    m_rich->setTextCursor(cursor);
}

QSize RichTextEdit::lineNumberAreaSizeHint() const {
    return QSize(lineNumberAreaWidth(), viewport()->height());
}

void RichTextEdit::updateLineNumberAreaWidth() {
    const int width = lineNumberAreaWidth();
    setViewportMargins(width, 0, 0, 0);
    m_lineNumberArea->setFixedWidth(width);
    m_lineNumberArea->setVisible(m_showLineNumbers);
    const QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(
        QRect(cr.left(), cr.top(), width, cr.height()));
}

void RichTextEdit::paintLineNumberArea(QPaintEvent *event) {
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), QColor("#f6f8fa"));
    QTextBlock block = document()->begin();
    const int vScroll = verticalScrollBar()->value();
    while (block.isValid()) {
        const QRectF blockRect =
            document()->documentLayout()->blockBoundingRect(block);
        const int top = int(blockRect.top()) - vScroll;
        const int height = int(blockRect.height());
        if (top + height > event->rect().top() &&
            top < event->rect().bottom()) {
            painter.setPen(QColor("#6e7781"));
            painter.drawText(
                0, top, m_lineNumberArea->width() - 6, height,
                int(Qt::AlignRight | Qt::AlignVCenter),
                QString::number(block.blockNumber() + 1));
        }
        if (!block.isVisible())
            break;
        block = block.next();
    }
    painter.fillRect(event->rect().right() - 1, event->rect().top(), 1,
                     event->rect().height(), QColor("#d0d7de"));
    painter.end();
}

void RichTextEdit::resizeEvent(QResizeEvent *event) {
    QTextEdit::resizeEvent(event);
    const QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(
        QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

QStringList extractImageUrls(const QString &html) {
    static const QRegularExpression re(
        "<img[^>]+src=[\"']?(https?://[^\"'\\s>]+)",
        QRegularExpression::CaseInsensitiveOption);
    QStringList urls;
    QRegularExpressionMatchIterator it = re.globalMatch(html);
    while (it.hasNext()) {
        const QString url = it.next().captured(1);
        if (!urls.contains(url))
            urls.append(url);
    }
    return urls;
}