#include "editor.h"
#include "fileio.h"
#include "highlighter.h"
#include "mainwindow.h"
#include "sessionmanager.h"
#include "singleinstance.h"
#include "translator.h"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QUuid>

class BNoteTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("bnote-test"));
        QCoreApplication::setApplicationName(QStringLiteral("bnote-test"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
        Tr::setLanguage(Tr::Lang::English);
        QFile::remove(SessionManager::sessionFile());
    }

    void init()
    {
        QFile::remove(SessionManager::sessionFile());
    }

    // ---- file I/O ----------------------------------------------------------

    void roundTripEncodings_data()
    {
        QTest::addColumn<int>("encoding");
        QTest::newRow("utf8") << int(Encoding::Utf8);
        QTest::newRow("utf8bom") << int(Encoding::Utf8Bom);
        QTest::newRow("utf16le") << int(Encoding::Utf16LE);
        QTest::newRow("utf16be") << int(Encoding::Utf16BE);
    }

    void roundTripEncodings()
    {
        QFETCH(int, encoding);
        QTemporaryDir dir;
        const QString path = dir.filePath("a.txt");
        const QString text = QStringLiteral("héllo\nمرحبا\n日本語\nend");
        QVERIFY(saveFile(path, text, Encoding(encoding), LineEnding::LF).ok);
        const LoadResult r = loadFile(path);
        QVERIFY(r.ok);
        QCOMPARE(r.text, text);
        QCOMPARE(int(r.encoding), encoding);
    }

    void latin1Detected()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("l.txt");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("caf\xE9\n");
        f.close();
        const LoadResult r = loadFile(path);
        QVERIFY(r.ok);
        QCOMPARE(r.encoding, Encoding::Latin1);
        QCOMPARE(r.text, QStringLiteral("café\n"));
    }

    void latin1FallsBackWhenLossy()
    {
        QTemporaryDir dir;
        const SaveResult r = saveFile(dir.filePath("x.txt"), QStringLiteral("日本"), Encoding::Latin1, LineEnding::LF);
        QVERIFY(r.ok);
        QVERIFY(r.encodingFallback);
        QCOMPARE(r.usedEncoding, Encoding::Utf8);
        QCOMPARE(loadFile(dir.filePath("x.txt")).text, QStringLiteral("日本"));
    }

    void lineEndingsPreserved()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("crlf.txt");
        QVERIFY(saveFile(path, QStringLiteral("a\nb\nc"), Encoding::Utf8, LineEnding::CRLF).ok);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("a\r\nb\r\nc"));
        const LoadResult r = loadFile(path);
        QCOMPARE(r.lineEnding, LineEnding::CRLF);
        QCOMPARE(r.text, QStringLiteral("a\nb\nc"));
    }

    void binaryRejected()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("b.bin"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray("ab\0cd", 5));
        f.close();
        QVERIFY(!loadFile(dir.filePath("b.bin")).ok);
    }

    void nonBreakingSpaceSurvivesSave()
    {
        Editor e;
        const QString text = QStringLiteral("a b\nline two");
        e.setPlainText(text);
        QCOMPARE(e.documentText(), text); // toPlainText() would have altered both characters
    }

    // ---- editor ------------------------------------------------------------

    void findAndReplace()
    {
        Editor e;
        e.setPlainText("Foo foo FOO food\nfoo");
        SearchOptions o;
        o.text = "foo";
        o.replacement = "x";

        int idx = 0, total = 0;
        e.searchStats(o, idx, total);
        QCOMPARE(total, 5);

        o.matchCase = true;
        e.searchStats(o, idx, total); // "foo", "food", "foo"
        QCOMPARE(total, 3);

        o.matchCase = false;
        o.wholeWord = true;
        e.searchStats(o, idx, total);
        QCOMPARE(total, 4);

        QCOMPARE(e.replaceAll(o), 4);
        QCOMPARE(e.toPlainText(), QStringLiteral("x x x food\nx"));
    }

    void regexReplaceWithGroups()
    {
        Editor e;
        e.setPlainText("john smith\nada lovelace");
        SearchOptions o;
        o.regex = true;
        o.text = "(\\w+) (\\w+)";
        o.replacement = "\\2, \\1";
        QCOMPARE(e.replaceAll(o), 2);
        QCOMPARE(e.toPlainText(), QStringLiteral("smith, john\nlovelace, ada"));
    }

    void invalidRegexIsHandled()
    {
        Editor e;
        e.setPlainText("abc");
        SearchOptions o;
        o.regex = true;
        o.text = "(";
        QVERIFY(!o.expression().isValid());
        QVERIFY(!e.find(o, false));
        QCOMPARE(e.replaceAll(o), 0);
    }

    void findWrapsAround()
    {
        Editor e;
        e.setPlainText("one two one");
        SearchOptions o;
        o.text = "one";
        QVERIFY(e.find(o, false));
        QCOMPARE(e.textCursor().selectionStart(), 0);
        QVERIFY(e.find(o, false));
        QCOMPARE(e.textCursor().selectionStart(), 8);
        QVERIFY(e.find(o, false)); // wraps
        QCOMPARE(e.textCursor().selectionStart(), 0);
        QVERIFY(e.find(o, true)); // backwards wraps to the last one
        QCOMPARE(e.textCursor().selectionStart(), 8);
    }

    void lineOperations()
    {
        Editor e;
        e.setPlainText("a\nb\nc");

        e.goToLine(2);
        e.duplicateLine();
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb\nb\nc"));

        e.goToLine(1);
        e.moveLinesDown();
        QCOMPARE(e.toPlainText(), QStringLiteral("b\na\nb\nc"));
        e.moveLinesUp();
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb\nb\nc"));

        e.goToLine(4);
        e.deleteLine();
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb\nb"));
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb\nb"));
        e.goToLine(1);
        e.deleteLine();
        QCOMPARE(e.toPlainText(), QStringLiteral("b\nb"));

        e.setPlainText("pear\nApple\nbanana");
        e.sortLines();
        QCOMPARE(e.toPlainText(), QStringLiteral("Apple\nbanana\npear"));
    }

    void moveLineEdges()
    {
        Editor e;
        e.setPlainText("a\nb");
        e.goToLine(1);
        e.moveLinesUp(); // no-op at the top
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb"));
        e.goToLine(2);
        e.moveLinesDown(); // no-op at the bottom
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb"));
    }

    void caseTransform()
    {
        Editor e;
        e.setPlainText("hello world");
        QTextCursor c = e.textCursor();
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        e.setTextCursor(c);
        e.toUpperCase();
        QCOMPARE(e.toPlainText(), QStringLiteral("HELLO world"));
        e.toLowerCase();
        QCOMPARE(e.toPlainText(), QStringLiteral("hello world"));
    }

    void tabInsertsSpacesToNextStop()
    {
        Editor e;
        e.setTabWidth(4);
        e.setInsertSpaces(true);
        e.setPlainText("ab");
        QTextCursor c = e.textCursor();
        c.movePosition(QTextCursor::End);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.toPlainText(), QStringLiteral("ab  "));
    }

    void tabsModeInsertsTab()
    {
        Editor e;
        e.setInsertSpaces(false);
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.toPlainText(), QStringLiteral("\t"));
    }

    void autoIndentOnEnter()
    {
        Editor e;
        e.setTabWidth(4);
        e.setInsertSpaces(true);
        e.setAutoIndent(true);
        e.setPlainText("    foo");
        QTextCursor c = e.textCursor();
        c.movePosition(QTextCursor::End);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Return);
        QCOMPARE(e.toPlainText(), QStringLiteral("    foo\n    "));

        e.setPlainText("if (x) {");
        c = e.textCursor();
        c.movePosition(QTextCursor::End);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Return);
        QCOMPARE(e.toPlainText(), QStringLiteral("if (x) {\n    "));
    }

    void braceExpansionOnEnter()
    {
        Editor e;
        e.setTabWidth(2);
        e.setInsertSpaces(true);
        e.setPlainText("{}");
        QTextCursor c = e.textCursor();
        c.setPosition(1);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Return);
        QCOMPARE(e.toPlainText(), QStringLiteral("{\n  \n}"));
        QCOMPARE(e.currentLine(), 2);
        QCOMPARE(e.currentColumn(), 3);
    }

    void backspaceRemovesIndentUnit()
    {
        Editor e;
        e.setTabWidth(4);
        e.setInsertSpaces(true);
        e.setPlainText("        x"); // 8 spaces
        QTextCursor c = e.textCursor();
        c.setPosition(8);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Backspace);
        QCOMPARE(e.toPlainText(), QStringLiteral("    x"));
    }

    void indentAndUnindentSelection()
    {
        Editor e;
        e.setTabWidth(2);
        e.setInsertSpaces(true);
        e.setPlainText("a\nb\nc");
        e.selectAll();
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.toPlainText(), QStringLiteral("  a\n  b\n  c"));
        e.selectAll();
        QTest::keyClick(&e, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(e.toPlainText(), QStringLiteral("a\nb\nc"));
    }

    void undoGroupsReplaceAll()
    {
        Editor e;
        e.setPlainText("a a a");
        e.document()->clearUndoRedoStacks();
        SearchOptions o;
        o.text = "a";
        o.replacement = "bb";
        QCOMPARE(e.replaceAll(o), 3);
        QCOMPARE(e.toPlainText(), QStringLiteral("bb bb bb"));
        e.undo();
        QCOMPARE(e.toPlainText(), QStringLiteral("a a a")); // one undo step reverts everything
    }

    // ---- syntax highlighting -------------------------------------------------

    void syntaxDetection()
    {
        QCOMPARE(syntaxFromFileName("x/main.cpp"), Syntax::Cpp);
        QCOMPARE(syntaxFromFileName("a.PY"), Syntax::Python);
        QCOMPARE(syntaxFromFileName("notes.md"), Syntax::Markdown);
        QCOMPARE(syntaxFromFileName("x.desktop"), Syntax::Config);
        QCOMPARE(syntaxFromFileName("readme"), Syntax::Plain);
        QCOMPARE(syntaxFromFirstLine("#!/bin/bash"), Syntax::Shell);
        QCOMPARE(syntaxFromFirstLine("#!/usr/bin/env python3"), Syntax::Python);
    }

    void highlighterMultilineConstructs()
    {
        // Must not crash or loop, and block state must carry across lines.
        const struct { Syntax s; const char *text; } cases[] = {
            {Syntax::Cpp, "/* a\nb */ int x = \"s\"; // c\n#include <x>"},
            {Syntax::Python, "\"\"\"doc\nstring\"\"\"\nx = 'a' # c"},
            {Syntax::JavaScript, "`tpl\n${x}`\nlet a = 1;"},
            {Syntax::Html, "<!-- c\n--><a href=\"x\">t &amp;</a>"},
            {Syntax::Markdown, "# h\n```\ncode\n```\n**b** `c` [l](u)"},
            {Syntax::Json, "{\"a\": [1, true, null]}"},
            {Syntax::Css, "a:hover { color: #fff; margin: 1.5em }\n/* c */"},
            {Syntax::Shell, "echo \"$HOME\" ${X} # c"},
            {Syntax::Sql, "SELECT a FROM t WHERE x = 'y'; -- c"},
            {Syntax::Config, "[sec]\nkey = \"v\" # c\n; comment"},
        };
        for (const auto &c : cases) {
            Editor e;
            e.setSyntax(c.s);
            e.setPlainText(QString::fromUtf8(c.text));
            QCOMPARE(e.syntax(), c.s);
        }
        Editor e;
        e.setSyntax(Syntax::Cpp);
        e.setPlainText("/* a\nb */ int x;");
        QCOMPARE(e.document()->findBlockByNumber(0).userState(), 1);
        QCOMPARE(e.document()->findBlockByNumber(1).userState(), 0);
    }

    // ---- translations --------------------------------------------------------

    void translationsComplete()
    {
        const char *keys[] = {"Save", "Open…", "Find Next", "Could not open “%1”", "Zoom In", "Plain Text"};
        for (int i = 1; i < Tr::LangCount; ++i) {
            Tr::setLanguage(Tr::Lang(i));
            for (const char *k : keys) {
                const QString s = Tr::t(k);
                QVERIFY2(!s.isEmpty(), k);
                QVERIFY2(s != QString::fromUtf8(k) || QByteArray(k) == "Plain Text", k);
            }
        }
        Tr::setLanguage(Tr::Lang::English);
        QCOMPARE(Tr::t("Save"), QStringLiteral("Save"));
        QCOMPARE(Tr::t("not in the table"), QStringLiteral("not in the table"));
        QCOMPARE(Tr::fromCode("ja", Tr::Lang::English), Tr::Lang::Japanese);
        QCOMPARE(Tr::fromCode("xx", Tr::Lang::Indonesian), Tr::Lang::Indonesian);
    }

    // ---- main window ---------------------------------------------------------

    void windowOpenEditSave()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("doc.txt");
        QVERIFY(saveFile(path, "hello\nworld", Encoding::Utf8, LineEnding::CRLF).ok);

        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(w.tabCount(), 1);
        w.openFiles({path});
        QCOMPARE(w.tabCount(), 1); // blank first tab is reused
        Editor *e = w.currentEditor();
        QVERIFY(e);
        QCOMPARE(e->filePath, QFileInfo(path).canonicalFilePath());
        QCOMPARE(e->lineEnding, LineEnding::CRLF);
        QVERIFY(!e->document()->isModified());

        w.openFiles({path}); // opening the same file again just activates it
        QCOMPARE(w.tabCount(), 1);

        e->appendPlainText("!");
        QVERIFY(e->document()->isModified());
        w.saveCurrent();
        QVERIFY(!e->document()->isModified());
        const LoadResult r = loadFile(path);
        QCOMPARE(r.text, QStringLiteral("hello\nworld\n!"));
        QCOMPARE(r.lineEnding, LineEnding::CRLF); // untouched by the editor

        w.newTab();
        QCOMPARE(w.tabCount(), 2);
        w.setProperty("keep", true);
    }

    void windowOpensNonexistentPathAsNewFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("new-file.txt");
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.openFiles({path});
        Editor *e = w.currentEditor();
        QVERIFY(e);
        QCOMPARE(e->filePath, QFileInfo(path).absoluteFilePath());
        QVERIFY(!e->document()->isModified());
        e->setPlainText("created");
        w.saveCurrent();
        QVERIFY(QFile::exists(path));
        QCOMPARE(loadFile(path).text, QStringLiteral("created"));
    }

    void secondInstanceOpensFilesAsTabsInFirstWindow()
    {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.txt");
        const QString b = dir.filePath("b.txt");
        QVERIFY(saveFile(a, "a", Encoding::Utf8, LineEnding::LF).ok);
        QVERIFY(saveFile(b, "b", Encoding::Utf8, LineEnding::LF).ok);

        const QString serverName =
            QStringLiteral("bnote-test-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
        SingleInstance primary(serverName);
        QVERIFY(primary.isPrimary());

        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        connect(&primary, &SingleInstance::openFilesRequested, &w, [&w](const QStringList &files) {
            if (!files.isEmpty())
                w.openFiles(files);
        });
        QSignalSpy spy(&primary, &SingleInstance::openFilesRequested);

        {
            SingleInstance secondary(serverName);
            QVERIFY(!secondary.isPrimary());
            QVERIFY(secondary.sendToPrimary({a, b}));
        }
        QVERIFY(spy.wait(2000));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(w.tabCount(), 2);
        QCOMPARE(w.editorAt(0)->filePath, QFileInfo(a).canonicalFilePath());
        QCOMPARE(w.editorAt(1)->filePath, QFileInfo(b).canonicalFilePath());

        {
            SingleInstance again(serverName);
            QVERIFY(!again.isPrimary());
            QVERIFY(again.sendToPrimary({}));
        }
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() == 2, 2000);
        QCOMPARE(w.tabCount(), 2);
    }

private:
    QTemporaryDir m_settingsDir;
};

QTEST_MAIN(BNoteTests)
#include "test_bnote.moc"
