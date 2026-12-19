#include "core/crypto.h"
#include "core/database.h"
#include "core/i18n.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

namespace {

const QString kSettingsKey = QStringLiteral("last_db_path");

QString defaultDbPath()
{
    return QDir::homePath() + QStringLiteral("/.notemaster/notemaster.rnote");
}

QString ensureSuffix(const QString &path)
{
    QFileInfo info(path);
    if (info.suffix().isEmpty())
        return path + QStringLiteral(".rnote");
    return path;
}

QString dbFilter()
{
    return QStringLiteral("NotesMaster (*.rnote *.db);;*.rnote;*.db;;*");
}

Database *openDatabaseFile(QWidget *parent, const QString &path)
{
    QString password;
    if (CryptoManager::isEncryptedFile(path)) {
        bool ok = false;
        password = QInputDialog::getText(
            parent, I18n::tr(QStringLiteral("db.password.title")),
            I18n::tr(QStringLiteral("db.password.prompt"))
                .replace(QStringLiteral("{name}"), QFileInfo(path).fileName()),
            QLineEdit::Password, QString(), &ok);
        if (!ok)
            return nullptr;
    }
    while (true) {
        Database *db = new Database(path, password);
        if (db->open(path, password))
            return db;
        QMessageBox::warning(parent,
                             I18n::tr(QStringLiteral("db.open_error.title")),
                             db->errorMessage());
        delete db;
        if (password.isEmpty())
            return nullptr;
        bool ok = false;
        password = QInputDialog::getText(
            parent, I18n::tr(QStringLiteral("db.password.title")),
            I18n::tr(QStringLiteral("db.password.prompt"))
                .replace(QStringLiteral("{name}"), QFileInfo(path).fileName()),
            QLineEdit::Password, QString(), &ok);
        if (!ok)
            return nullptr;
    }
}

class StartupDialog : public QDialog {
    Q_OBJECT
public:
    explicit StartupDialog(QWidget *parent = nullptr);

    bool isCreateMode() const { return m_rbNew->isChecked(); }
    QString path() const { return m_pathEdit->text().trimmed(); }
    QString password() const {
        return m_chkPassword->isChecked() ? m_passwordEdit->text() : QString();
    }

private slots:
    void browse();
    void onModeChanged();
    void onPasswordToggled(bool checked);
    void onAccept();

private:
    QRadioButton *m_rbNew = nullptr;
    QRadioButton *m_rbOpen = nullptr;
    QLineEdit *m_pathEdit = nullptr;
    QCheckBox *m_chkPassword = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLineEdit *m_passwordConfirm = nullptr;
};

StartupDialog::StartupDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(I18n::tr(QStringLiteral("dialog.new_db.title")));
    setMinimumWidth(480);

    QVBoxLayout *layout = new QVBoxLayout(this);

    m_rbNew = new QRadioButton(
        QStringLiteral("Создать новую базу заметок…"), this);
    m_rbOpen = new QRadioButton(
        QStringLiteral("Открыть существующую базу…"), this);
    m_rbNew->setChecked(true);
    layout->addWidget(m_rbNew);
    layout->addWidget(m_rbOpen);

    QFormLayout *form = new QFormLayout();

    m_pathEdit = new QLineEdit(defaultDbPath(), this);
    QPushButton *browseBtn = new QPushButton(QStringLiteral("Обзор…"), this);
    QHBoxLayout *pathRow = new QHBoxLayout();
    pathRow->addWidget(m_pathEdit, 1);
    pathRow->addWidget(browseBtn);
    form->addRow(QStringLiteral("Файл базы:"), pathRow);

    m_chkPassword = new QCheckBox(QStringLiteral("Защитить паролем"), this);
    form->addRow(m_chkPassword);

    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordConfirm = new QLineEdit(this);
    m_passwordConfirm->setEchoMode(QLineEdit::Password);
    form->addRow(I18n::tr(QStringLiteral("dialog.password.label")),
                 m_passwordEdit);
    form->addRow(QStringLiteral("Подтверждение пароля:"), m_passwordConfirm);

    layout->addLayout(form);

    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this,
            &StartupDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(browseBtn, &QPushButton::clicked, this, &StartupDialog::browse);
    connect(m_rbNew, &QRadioButton::toggled, this,
            &StartupDialog::onModeChanged);
    connect(m_chkPassword, &QCheckBox::toggled, this,
            &StartupDialog::onPasswordToggled);
    onModeChanged();
    onPasswordToggled(false);
}

void StartupDialog::browse()
{
    QString path;
    if (m_rbNew->isChecked()) {
        path = QFileDialog::getSaveFileName(
            this, I18n::tr(QStringLiteral("dialog.new_db.title")),
            m_pathEdit->text(), dbFilter());
    } else {
        path = QFileDialog::getOpenFileName(
            this, I18n::tr(QStringLiteral("dialog.open_db.title")),
            m_pathEdit->text(), dbFilter());
    }
    if (!path.isEmpty())
        m_pathEdit->setText(path);
}

void StartupDialog::onModeChanged()
{
    const bool newMode = m_rbNew->isChecked();
    m_chkPassword->setVisible(newMode);
    m_passwordEdit->setVisible(newMode && m_chkPassword->isChecked());
    m_passwordConfirm->setVisible(newMode && m_chkPassword->isChecked());
    if (newMode && (m_pathEdit->text().isEmpty()
                    || m_pathEdit->text() == defaultDbPath()))
        m_pathEdit->setText(defaultDbPath());
}

void StartupDialog::onPasswordToggled(bool checked)
{
    const bool newMode = m_rbNew->isChecked();
    m_passwordEdit->setVisible(newMode && checked);
    m_passwordConfirm->setVisible(newMode && checked);
    if (checked && newMode)
        m_passwordEdit->setFocus();
}

void StartupDialog::onAccept()
{
    QString dbPath = path();
    if (dbPath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Путь не указан"),
                             QStringLiteral("Укажите файл базы данных."));
        return;
    }
    dbPath = ensureSuffix(dbPath);

    if (m_rbOpen->isChecked()) {
        if (!QFile::exists(dbPath)) {
            QMessageBox::warning(
                this, QStringLiteral("Файл не найден"),
                QStringLiteral("Файл «%1» не существует.").arg(dbPath));
            return;
        }
    } else if (m_chkPassword->isChecked()
               && m_passwordEdit->text() != m_passwordConfirm->text()) {
        QMessageBox::warning(
            this, QStringLiteral("Пароли не совпадают"),
            QStringLiteral("Введённые пароли не совпадают. "
                           "Попробуйте ещё раз."));
        return;
    }

    m_pathEdit->setText(dbPath);
    accept();
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("NotesMaster"));
    QApplication::setOrganizationName(QStringLiteral("NotesMaster"));

    QSettings settings(QStringLiteral("NotesMaster"),
                       QStringLiteral("RightNoteClone"));

    QString path = settings.value(kSettingsKey).toString();
    if (path.isEmpty() || !QFile::exists(path))
        path = defaultDbPath();

    Database *db = openDatabaseFile(nullptr, path);
    if (db == nullptr) {
        StartupDialog dlg;
        if (dlg.exec() == QDialog::Accepted) {
            path = dlg.path();
            if (dlg.isCreateMode()) {
                db = new Database(path, dlg.password());
                if (!db->open(path, dlg.password())) {
                    QMessageBox::warning(nullptr,
                                         I18n::tr(QStringLiteral("error.title")),
                                         db->errorMessage());
                    delete db;
                    db = nullptr;
                }
            } else {
                db = openDatabaseFile(nullptr, path);
            }
        }
    }
    if (db == nullptr)
        return 0;

    settings.setValue(kSettingsKey, path);

    MainWindow window(db);
    window.show();

    const int code = app.exec();
    db->close();
    delete db;
    return code;
}

#include "main.moc"