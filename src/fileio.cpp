#include "fileio.h"

#include "translator.h"

#include <QFile>
#include <QSaveFile>
#include <QStringConverter>

QString encodingName(Encoding e)
{
    switch (e) {
    case Encoding::Utf8: return QStringLiteral("UTF-8");
    case Encoding::Utf8Bom: return QStringLiteral("UTF-8 BOM");
    case Encoding::Utf16LE: return QStringLiteral("UTF-16 LE");
    case Encoding::Utf16BE: return QStringLiteral("UTF-16 BE");
    case Encoding::Latin1: return QStringLiteral("ISO-8859-1");
    }
    return {};
}

QString lineEndingName(LineEnding e)
{
    switch (e) {
    case LineEnding::LF: return QStringLiteral("LF");
    case LineEnding::CRLF: return QStringLiteral("CRLF");
    case LineEnding::CR: return QStringLiteral("CR");
    }
    return {};
}

namespace {

QString decode(QStringConverter::Encoding enc, QByteArrayView data, bool *hadError)
{
    QStringDecoder dec(enc, QStringConverter::Flag::Stateless);
    const QString s = dec(data);
    if (hadError)
        *hadError = dec.hasError();
    return s;
}

QByteArray encode(QStringConverter::Encoding enc, const QString &text)
{
    QStringEncoder e(enc, QStringConverter::Flag::Stateless);
    return e(text);
}

} // namespace

LoadResult loadFile(const QString &path)
{
    LoadResult r;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        r.error = f.errorString();
        return r;
    }
    if (f.size() > kMaxFileBytes) {
        r.error = TR("The file is too large to open (limit %1 MB).").arg(kMaxFileBytes / (1024 * 1024));
        return r;
    }
    const QByteArray data = f.readAll();
    if (f.error() != QFileDevice::NoError) {
        r.error = f.errorString();
        return r;
    }

    QString text;
    if (data.startsWith("\xEF\xBB\xBF")) {
        r.encoding = Encoding::Utf8Bom;
        text = QString::fromUtf8(data.constData() + 3, data.size() - 3);
    } else if (data.startsWith("\xFF\xFE")) {
        r.encoding = Encoding::Utf16LE;
        text = decode(QStringConverter::Utf16LE, QByteArrayView(data).sliced(2), nullptr);
    } else if (data.startsWith("\xFE\xFF")) {
        r.encoding = Encoding::Utf16BE;
        text = decode(QStringConverter::Utf16BE, QByteArrayView(data).sliced(2), nullptr);
    } else {
        if (data.left(8000).contains('\0')) {
            r.error = TR("This looks like a binary file and cannot be opened as text.");
            return r;
        }
        bool bad = false;
        text = decode(QStringConverter::Utf8, data, &bad);
        if (bad) {
            r.encoding = Encoding::Latin1;
            text = QString::fromLatin1(data);
        } else {
            r.encoding = Encoding::Utf8;
        }
    }

    // Detect and normalise line endings; the editor always works with '\n'.
    const int nl = text.indexOf(QLatin1Char('\n'));
    if (nl > 0 && text.at(nl - 1) == QLatin1Char('\r'))
        r.lineEnding = LineEnding::CRLF;
    else if (nl >= 0)
        r.lineEnding = LineEnding::LF;
    else if (text.contains(QLatin1Char('\r')))
        r.lineEnding = LineEnding::CR;
    else
        r.lineEnding = LineEnding::LF;

    if (text.contains(QLatin1Char('\r'))) {
        text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    }

    r.text = text;
    r.ok = true;
    return r;
}

SaveResult saveFile(const QString &path, const QString &text, Encoding enc, LineEnding eol)
{
    SaveResult r;
    QString out = text;
    if (eol == LineEnding::CRLF)
        out.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    else if (eol == LineEnding::CR)
        out.replace(QLatin1Char('\n'), QLatin1Char('\r'));

    if (enc == Encoding::Latin1) {
        const QByteArray l1 = out.toLatin1();
        if (QString::fromLatin1(l1) != out) {
            enc = Encoding::Utf8; // would lose characters, keep them instead
            r.encodingFallback = true;
        }
    }

    QByteArray bytes;
    switch (enc) {
    case Encoding::Utf8: bytes = out.toUtf8(); break;
    case Encoding::Utf8Bom: bytes = QByteArray("\xEF\xBB\xBF", 3) + out.toUtf8(); break;
    case Encoding::Utf16LE: bytes = QByteArray("\xFF\xFE", 2) + encode(QStringConverter::Utf16LE, out); break;
    case Encoding::Utf16BE: bytes = QByteArray("\xFE\xFF", 2) + encode(QStringConverter::Utf16BE, out); break;
    case Encoding::Latin1: bytes = out.toLatin1(); break;
    }
    r.usedEncoding = enc;

    QSaveFile f(path);
    f.setDirectWriteFallback(true); // still works in folders where we cannot create temp files
    if (!f.open(QIODevice::WriteOnly)) {
        r.error = f.errorString();
        return r;
    }
    if (f.write(bytes) != bytes.size() || !f.commit()) {
        r.error = f.errorString();
        return r;
    }
    r.ok = true;
    return r;
}
