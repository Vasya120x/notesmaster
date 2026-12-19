#pragma once

#include <QString>

#ifdef tr
#undef tr
#endif

class I18n {
public:
    static QString language();
    static void setLanguage(const QString &lang);
    static QString tr(const QString &key);
};