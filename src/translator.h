#pragma once

#include <QString>

// Tiny built-in translation layer. All UI strings use their English text as the
// key; the table in translator.cpp holds the other languages. Keeping it in
// code means no .qm files need to be shipped or compiled.
namespace Tr {

enum class Lang { English, Indonesian, Sundanese, Javanese, Arabic, Japanese, Chinese };
constexpr int LangCount = 7;

void setLanguage(Lang lang);
Lang language();

QString t(const char *key);

QString nativeName(Lang lang);
QString code(Lang lang);
Lang fromCode(const QString &code, Lang fallback);
Lang detectSystem();
bool isRtl(Lang lang);

} // namespace Tr

#define TR(key) Tr::t(key)
