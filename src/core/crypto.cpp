#include "core/crypto.h"

#include <QCryptographicHash>
#include <QFile>
#include <QPasswordDigestor>
#include <QRandomGenerator>

#include <cstring>

namespace {

constexpr char kMagic[] = "RNOTE_ENC_V1";
constexpr int kMagicSize = 11;
constexpr int kSaltSize = 16;
constexpr int kIvSize = 16;
constexpr int kKeySize = 32;
constexpr int kIterations = 100000;

const uint8_t kSbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
};

uint8_t xtime(uint8_t x) {
    return (x << 1) ^ ((x & 0x80) ? 0x1b : 0x00);
}

uint8_t gmul(uint8_t a, uint8_t b) {
    uint8_t r = 0;
    while (b) {
        if (b & 1) {
            r ^= a;
        }
        a = xtime(a);
        b >>= 1;
    }
    return r;
}

const uint8_t *invSbox() {
    static uint8_t table[256];
    static bool inited = false;
    if (!inited) {
        for (int i = 0; i < 256; ++i) {
            table[kSbox[i]] = static_cast<uint8_t>(i);
        }
        inited = true;
    }
    return table;
}
void expandKey(const uint8_t *key, uint8_t *rk) {
    std::memcpy(rk, key, kKeySize);
    uint8_t rc = 1;
    for (int i = kKeySize; i < 240; i += 4) {
        uint8_t t[4];
        std::memcpy(t, rk + i - 4, 4);
        if (i % 32 == 0) {
            const uint8_t tmp = t[0];
            t[0] = kSbox[t[1]] ^ rc;
            t[1] = kSbox[t[2]];
            t[2] = kSbox[t[3]];
            t[3] = kSbox[tmp];
            rc = xtime(rc);
        } else if (i % 32 == 16) {
            for (int j = 0; j < 4; ++j) {
                t[j] = kSbox[t[j]];
            }
        }
        for (int j = 0; j < 4; ++j) {
            rk[i + j] = rk[i - 4 + j] ^ t[j];
        }
    }
}

void addRoundKey(uint8_t *s, const uint8_t *rk) {
    for (int i = 0; i < 16; ++i) {
        s[i] ^= rk[i];
    }
}

void subBytes(uint8_t *s) {
    for (int i = 0; i < 16; ++i) {
        s[i] = kSbox[s[i]];
    }
}

void invSubBytes(uint8_t *s) {
    const uint8_t *isb = invSbox();
    for (int i = 0; i < 16; ++i) {
        s[i] = isb[s[i]];
    }
}

void shiftRows(uint8_t *s) {
    uint8_t t;
    t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
    t = s[2]; s[2] = s[10]; s[10] = t;
    t = s[6]; s[6] = s[14]; s[14] = t;
    t = s[3]; s[3] = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = t;
}

void invShiftRows(uint8_t *s) {
    uint8_t t;
    t = s[13]; s[13] = s[9]; s[9] = s[5]; s[5] = s[1]; s[1] = t;
    t = s[2]; s[2] = s[10]; s[10] = t;
    t = s[6]; s[6] = s[14]; s[14] = t;
    t = s[7]; s[7] = s[11]; s[11] = s[15]; s[15] = s[3]; s[3] = t;
}

void mixColumns(uint8_t *s) {
    for (int c = 0; c < 16; c += 4) {
        const uint8_t a0 = s[c], a1 = s[c + 1], a2 = s[c + 2], a3 = s[c + 3];
        const uint8_t t = a0 ^ a1 ^ a2 ^ a3;
        s[c] = a0 ^ t ^ xtime(a0 ^ a1);
        s[c + 1] = a1 ^ t ^ xtime(a1 ^ a2);
        s[c + 2] = a2 ^ t ^ xtime(a2 ^ a3);
        s[c + 3] = a3 ^ t ^ xtime(a3 ^ a0);
    }
}

void invMixColumns(uint8_t *s) {
    for (int c = 0; c < 16; c += 4) {
        const uint8_t a0 = s[c], a1 = s[c + 1], a2 = s[c + 2], a3 = s[c + 3];
        s[c] = gmul(a0, 14) ^ gmul(a1, 11) ^ gmul(a2, 13) ^ gmul(a3, 9);
        s[c + 1] = gmul(a0, 9) ^ gmul(a1, 14) ^ gmul(a2, 11) ^ gmul(a3, 13);
        s[c + 2] = gmul(a0, 13) ^ gmul(a1, 9) ^ gmul(a2, 14) ^ gmul(a3, 11);
        s[c + 3] = gmul(a0, 11) ^ gmul(a1, 13) ^ gmul(a2, 9) ^ gmul(a3, 14);
    }
}

void encBlock(const uint8_t *in, uint8_t *out, const uint8_t *rk) {
    uint8_t s[16];
    std::memcpy(s, in, 16);
    addRoundKey(s, rk);
    for (int r = 1; r < 14; ++r) {
        subBytes(s);
        shiftRows(s);
        mixColumns(s);
        addRoundKey(s, rk + r * 16);
    }
    subBytes(s);
    shiftRows(s);
    addRoundKey(s, rk + 224);
    std::memcpy(out, s, 16);
}

void decBlock(const uint8_t *in, uint8_t *out, const uint8_t *rk) {
    uint8_t s[16];
    std::memcpy(s, in, 16);
    addRoundKey(s, rk + 224);
    for (int r = 13; r >= 1; --r) {
        invShiftRows(s);
        invSubBytes(s);
        addRoundKey(s, rk + r * 16);
        invMixColumns(s);
    }
    invShiftRows(s);
    invSubBytes(s);
    addRoundKey(s, rk);
    std::memcpy(out, s, 16);
}
QByteArray cbcEncrypt(const QByteArray &data, const uint8_t *key, const uint8_t *iv) {
    uint8_t rk[240];
    expandKey(key, rk);
    QByteArray out(data.size(), '\0');
    uint8_t prev[16];
    std::memcpy(prev, iv, 16);
    for (int off = 0; off < data.size(); off += 16) {
        uint8_t blk[16];
        for (int i = 0; i < 16; ++i) {
            blk[i] = static_cast<uint8_t>(data.at(off + i)) ^ prev[i];
        }
        uint8_t enc[16];
        encBlock(blk, enc, rk);
        for (int i = 0; i < 16; ++i) {
            out[off + i] = static_cast<char>(enc[i]);
        }
        std::memcpy(prev, enc, 16);
    }
    return out;
}

QByteArray cbcDecrypt(const QByteArray &data, const uint8_t *key, const uint8_t *iv) {
    uint8_t rk[240];
    expandKey(key, rk);
    QByteArray out(data.size(), '\0');
    uint8_t prev[16];
    std::memcpy(prev, iv, 16);
    for (int off = 0; off < data.size(); off += 16) {
        uint8_t blk[16];
        uint8_t dec[16];
        decBlock(reinterpret_cast<const uint8_t *>(data.constData()) + off, dec, rk);
        for (int i = 0; i < 16; ++i) {
            blk[i] = static_cast<uint8_t>(data.at(off + i));
        }
        for (int i = 0; i < 16; ++i) {
            out[off + i] = static_cast<char>(dec[i] ^ prev[i]);
        }
        std::memcpy(prev, blk, 16);
    }
    return out;
}

QByteArray padData(const QByteArray &data) {
    const int pad = 16 - (data.size() % 16);
    QByteArray out = data;
    out.append(QByteArray(pad, static_cast<char>(pad)));
    return out;
}

QByteArray unpadData(const QByteArray &data) {
    if (data.isEmpty() || data.size() % 16 != 0) {
        return {};
    }
    const int pad = static_cast<uint8_t>(data.at(data.size() - 1));
    if (pad < 1 || pad > 16 || pad > data.size()) {
        return {};
    }
    for (int i = data.size() - pad; i < data.size(); ++i) {
        if (static_cast<uint8_t>(data.at(i)) != pad) {
            return {};
        }
    }
    return data.left(data.size() - pad);
}

}

QByteArray CryptoManager::encryptBytes(const QByteArray &data, const QString &password) {
    uint8_t salt[kSaltSize];
    uint8_t iv[kIvSize];
    QRandomGenerator::system()->generate(salt, salt + kSaltSize);
    QRandomGenerator::system()->generate(iv, iv + kIvSize);
    const QByteArray key = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha512,
        password.toUtf8(),
        QByteArray(reinterpret_cast<const char *>(salt), kSaltSize),
        kIterations,
        kKeySize);
    QByteArray result(kMagic, kMagicSize);
    result.append(reinterpret_cast<const char *>(salt), kSaltSize);
    result.append(reinterpret_cast<const char *>(iv), kIvSize);
    result.append(cbcEncrypt(padData(data), reinterpret_cast<const uint8_t *>(key.constData()), iv));
    return result;
}

QByteArray CryptoManager::decryptBytes(const QByteArray &data, const QString &password) {
    if (data.size() < kMagicSize + kSaltSize + kIvSize + 16 ||
        !data.startsWith(QByteArray(kMagic, kMagicSize))) {
        return {};
    }
    const QByteArray salt = data.mid(kMagicSize, kSaltSize);
    const QByteArray iv = data.mid(kMagicSize + kSaltSize, kIvSize);
    const QByteArray body = data.mid(kMagicSize + kSaltSize + kIvSize);
    const QByteArray key = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha512,
        password.toUtf8(),
        salt,
        kIterations,
        kKeySize);
    return unpadData(cbcDecrypt(body, reinterpret_cast<const uint8_t *>(key.constData()),
                                reinterpret_cast<const uint8_t *>(iv.constData())));
}

QString CryptoManager::encryptText(const QString &text, const QString &password) {
    return QString::fromUtf8(encryptBytes(text.toUtf8(), password).toBase64());
}

QString CryptoManager::decryptText(const QByteArray &base64Data, const QString &password) {
    const QByteArray plain = decryptBytes(QByteArray::fromBase64(base64Data), password);
    if (plain.isEmpty()) {
        return {};
    }
    return QString::fromUtf8(plain);
}

bool CryptoManager::isEncryptedFile(const QString &path) {
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray head = file.read(kMagicSize);
    file.close();
    return head == QByteArray(kMagic, kMagicSize);
}

void CryptoManager::encryptDbFile(const QString &srcPath, const QString &dstPath,
                                  const QString &password) {
    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(
            qPrintable(QStringLiteral("Не удалось прочитать файл БД: %1").arg(srcPath)));
    }
    const QByteArray data = src.readAll();
    src.close();
    QFile dst(dstPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        throw std::runtime_error(
            qPrintable(QStringLiteral("Не удалось записать файл БД: %1").arg(dstPath)));
    }
    dst.write(encryptBytes(data, password));
    dst.close();
}

void CryptoManager::decryptDbFile(const QString &srcPath, const QString &dstPath,
                                  const QString &password) {
    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(
            qPrintable(QStringLiteral("Не удалось прочитать файл БД: %1").arg(srcPath)));
    }
    const QByteArray data = src.readAll();
    src.close();
    const QByteArray plain = decryptBytes(data, password);
    if (plain.isEmpty()) {
        throw std::runtime_error(QStringLiteral("Неверный пароль или повреждённый файл БД").toUtf8().constData());
    }
    QFile dst(dstPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        throw std::runtime_error(
            qPrintable(QStringLiteral("Не удалось записать файл БД: %1").arg(dstPath)));
    }
    dst.write(plain);
    dst.close();
}