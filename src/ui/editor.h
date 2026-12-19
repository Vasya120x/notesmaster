#pragma once

#include <QFont>
#include <QHash>
#include <QIcon>
#include <QList>
#include <QPair>
#include <QRegularExpression>
#include <QSize>
#include <QString>
#include <QSyntaxHighlighter>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTextCharFormat>
#include <QVector>
#include <QWidget>

#include <functional>

class QComboBox;
class QHBoxLayout;
class QLabel;
class QNetworkAccessManager;
class QNetworkReply;
class QShortcut;
class QStackedWidget;
class QTextBlock;
class QTimer;
class QToolButton;

struct NoteEntry {
    int id = 0;
    QString title;
    QString text;
};

class RichTextEdit;

class LineNumberArea : public QWidget {
    Q_OBJECT
public:
    explicit LineNumberArea(RichTextEdit *editor, QWidget *parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    RichTextEdit *m_editor;
};

class CodeHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit CodeHighlighter(QTextDocument *parent = nullptr);

protected:
    void highlightBlock(const QString &text) override;

private:
    bool inCodeTable(const QTextBlock &block) const;

    QTextCharFormat m_baseFormat;
    QTextCharFormat m_keywordFormat;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_numberFormat;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_tagFormat;
    QRegularExpression m_keywordRegex;
    QVector<QPair<QRegularExpression, QTextCharFormat>> m_patterns;
};

class RichTextEdit : public QTextEdit {
    Q_OBJECT
public:
    explicit RichTextEdit(QWidget *parent = nullptr);

    void setNotes(const QList<NoteEntry> &notes);
    void setCurrentNoteId(int noteId);
    void insertImageUrl(const QString &url);
    void toggleLineNumbers(bool visible);

    int lineNumberAreaWidth() const;
    QSize lineNumberAreaSizeHint() const;
    void paintLineNumberArea(QPaintEvent *event);

signals:
    void noteDirty();
    void internalLinkClicked(int noteId, int lineNumber);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void insertFromMimeData(const QMimeData *source) override;

private:
    void updateLineNumberAreaWidth();
    void downloadImage(const QString &url);
    void onImageFinished(QNetworkReply *reply, const QString &url);

    int m_currentNoteId = 0;
    QList<NoteEntry> m_notes;
    bool m_showLineNumbers = false;
    LineNumberArea *m_lineNumberArea = nullptr;
    QNetworkAccessManager *m_network = nullptr;
};

class EditorContainer : public QWidget {
    Q_OBJECT
public:
    explicit EditorContainer(QWidget *parent = nullptr);

    void loadNote(int noteId, const QString &content);
    void setAvailableNotes(const QList<NoteEntry> &notes);
    QString currentContent() const;
    void flush();
    void scrollToLine(int lineNumber);
    QTextEdit *currentEdit() const {
        return m_stack ? qobject_cast<QTextEdit *>(m_stack->currentWidget())
                       : nullptr;
    }

signals:
    void contentChanged(int noteId, const QString &content);
    void internalLinkClicked(int noteId, int lineNumber);

private:
    QToolButton *makeButton(QHBoxLayout *layout, const QString &label,
                            const QString &tip,
                            std::function<void(bool)> slot,
                            bool checkable = false,
                            const QIcon &icon = QIcon());
    QWidget *makeSeparator(QWidget *parent);
    QWidget *makeGroupSeparator(QWidget *parent);

    void insertEmoji(const QString &emoji);
    void applyFont(const QString &family);
    void applySize(const QString &size);
    void toggleBold();
    void toggleItalic();
    void toggleUnderline();
    void toggleStrike();
    void setVerticalAdjust(QTextCharFormat::VerticalAlignment adjustment);
    void pickColor();
    void applyHighlight(const QString &colorHex);
    void setAlignment(Qt::Alignment alignment);
    void increaseIndent();
    void decreaseIndent();
    void toggleList(int style);
    void insertBulletList();
    void insertNumberList();
    void insertTable();
    void insertHorizontalRule();
    void insertImageFromFile();
    void insertImageFromUrl();
    void insertWebLink();
    void insertNoteLink();
    void insertCodeBlock();
    void clearFormatting();
    void applyStyle(int index);
    void syncToolbar();
    void scheduleSave();
    void emitChange();

    int m_nodeId = 0;
    bool m_loading = false;
    bool m_syncing = false;
    QList<NoteEntry> m_notes;

    QTimer *m_debounce = nullptr;
    QStackedWidget *m_stack = nullptr;
    RichTextEdit *m_rich = nullptr;
    CodeHighlighter *m_highlighter = nullptr;

    QComboBox *m_fontCombo = nullptr;
    QComboBox *m_sizeCombo = nullptr;
    QComboBox *m_styleCombo = nullptr;
    QToolButton *m_btnBold = nullptr;
    QToolButton *m_btnItalic = nullptr;
    QToolButton *m_btnUnder = nullptr;
    QToolButton *m_btnStrike = nullptr;
    QToolButton *m_btnAlignLeft = nullptr;
    QToolButton *m_btnAlignCenter = nullptr;
    QToolButton *m_btnAlignRight = nullptr;
    QToolButton *m_btnAlignJustify = nullptr;
    QToolButton *m_btnEmoji = nullptr;
    QToolButton *m_btnLink = nullptr;
    QToolButton *m_btnImage = nullptr;

    QShortcut *m_codeShortcut = nullptr;
    QShortcut *m_boldShortcut = nullptr;
    QShortcut *m_italicShortcut = nullptr;
    QShortcut *m_underShortcut = nullptr;
};