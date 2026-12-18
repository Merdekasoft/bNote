#pragma once

#include <QString>

enum class Encoding { Utf8, Utf8Bom, Utf16LE, Utf16BE, Latin1 };
enum class LineEnding { LF, CRLF, CR };

QString encodingName(Encoding e);
QString lineEndingName(LineEnding e);

struct LoadResult {
    bool ok = false;
    QString text;               // always '\n' separated
    Encoding encoding = Encoding::Utf8;
    LineEnding lineEnding = LineEnding::LF;
    QString error;
};

struct SaveResult {
    bool ok = false;
    bool encodingFallback = false; // text could not be stored in the chosen encoding
    Encoding usedEncoding = Encoding::Utf8;
    QString error;
};

constexpr qint64 kMaxFileBytes = 100LL * 1024 * 1024;

LoadResult loadFile(const QString &path);
SaveResult saveFile(const QString &path, const QString &text, Encoding enc, LineEnding eol);
