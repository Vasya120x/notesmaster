#pragma once

#include <QByteArray>
#include <QString>

#include <stdexcept>

class CryptoManager {
public:
    static QByteArray encryptBytes(const QByteArray &data, const QString &password);
    static QByteArray decryptBytes(const QByteArray &data, const QString &password);
    static QString encryptText(const QString &text, const QString &password);
    static QString decryptText(const QByteArray &base64Data, const QString &password);

    static bool isEncryptedFile(const QString &path);
    static void encryptDbFile(const QString &srcPath, const QString &dstPath,
                              const QString &password);
    static void decryptDbFile(const QString &srcPath, const QString &dstPath,
                              const QString &password);
};