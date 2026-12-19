#include "ui/about.h"

#include "core/i18n.h"

#include <QAbstractButton>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

const char *ABOUT_HTML_EN = R"(
<h2 style="margin-bottom:2px;">NotesMaster</h2>
<p style="margin-top:0;color:#4b5563;">
    <b>NotesMaster — personal notes and knowledge base manager</b><br>
    Version 1.0
</p>
<hr>
<p><b>Program features:</b></p>
<ul>
    <li>Tree structure of notes with tabs (sections);</li>
    <li>MS Word-style editor with text formatting;</li>
    <li>Syntax highlighting in code blocks;</li>
    <li>Internal links to note lines;</li>
    <li>Encryption of databases and individual branches;</li>
    <li>Full-text search across notes;</li>
    <li>Printing notes, branches and whole tabs.</li>
</ul>
<p style="color:#6b7280;font-size:9pt;">
<ul>
<li>This software is free and open-source.</li>
<li>If you find it useful, consider supporting future development:</li>
<li>Bitcoin (BTC): bc1q5fxgky50cmck5pxyt6rzl9f9xw8mytnkd0n7hl</li>
<li>Please send your suggestions and comments to: status.off@mail.ru</li>
</ul>
</p>
)";

const char *ABOUT_HTML_RU = R"(
<h2 style="margin-bottom:2px;">NotesMaster</h2>
<p style="margin-top:0;color:#4b5563;">
    <b>NotesMaster — персональный менеджер заметок и баз знаний</b><br>
    Версия 1.0
</p>
<hr>
<p><b>Возможности программы:</b></p>
<ul>
    <li>Древовидная структура заметок с вкладками (разделами);</li>
    <li>Редактор в стиле MS Word с форматированием текста;</li>
    <li>Подсветка синтаксиса в блоках кода;</li>
    <li>Внутренние ссылки на строки заметок;</li>
    <li>Шифрование баз данных и отдельных веток;</li>
    <li>Полнотекстовый поиск по заметкам;</li>
    <li>Печать заметок, веток и целых вкладок.</li>
</ul>
<p style="color:#6b7280;font-size:9pt;">
<ul>
<li>Программа распространяется бесплатно.</li>
<li>Если она оказалась вам полезной, вы можете поддержать дальнейшую разработку проекта.</li>
<li>Поддержать (Bitcoin): bc1q5fxgky50cmck5pxyt6rzl9f9xw8mytnkd0n7hl</li>
<li>Пожелания и комментарии присылайте: status.off@mail.ru</li>
</ul>
</p>
)";

}

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(I18n::tr("about.title"));
    setMinimumSize(480, 400);

    QVBoxLayout *layout = new QVBoxLayout(this);

    m_browser = new QTextBrowser(this);
    m_browser->setOpenExternalLinks(true);
    const QString html = QString::fromUtf8(
        I18n::language() == QStringLiteral("ru") ? ABOUT_HTML_RU : ABOUT_HTML_EN);
    m_browser->setHtml(html);
    connect(m_browser, &QTextBrowser::anchorClicked, this,
            &AboutDialog::onAnchorClicked);
    layout->addWidget(m_browser);

    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (QPushButton *closeButton = buttons->button(QDialogButtonBox::Close)) {
        closeButton->setText(I18n::tr("button.close"));
    }
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::clicked, this,
            &AboutDialog::onButtonClicked);
    layout->addWidget(buttons);
}

void AboutDialog::onButtonClicked(QAbstractButton *button) {
    if (button->text() == I18n::tr("button.close") ||
        button->text() == QLatin1String("Close")) {
        accept();
    }
}

void AboutDialog::onAnchorClicked(const QUrl &url) {
    QDesktopServices::openUrl(url);
}
