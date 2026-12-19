#pragma once

#include <QDialog>
#include <QUrl>

class QAbstractButton;
class QTextBrowser;

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget *parent = nullptr);

private slots:
    void onButtonClicked(QAbstractButton *button);
    void onAnchorClicked(const QUrl &url);

private:
    QTextBrowser *m_browser = nullptr;
};