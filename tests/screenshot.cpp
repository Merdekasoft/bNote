// Developer tool: renders the main window to PNG files for visual review.
//   QT_QPA_PLATFORM=offscreen ./bnote_screenshot <outdir>
#include "mainwindow.h"

#include <QApplication>
#include <QDir>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

static const char *kSample = R"(#include <QApplication>
#include "mainwindow.h"

/* bNote entry point */
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);   // create the application
    MainWindow w;
    w.show();
    const QString title = "Hello, bNote";
    for (int i = 0; i < 10; ++i)
        qDebug() << title << i * 2.5;
    return app.exec();
}
)";

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QCoreApplication::setOrganizationName("bnote-shot");
    QCoreApplication::setApplicationName("bnote-shot");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QTemporaryDir cfg;
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, cfg.path());

    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(".");
    QDir().mkpath(out);

    QTemporaryDir files;
    auto write = [&](const QString &name, const QByteArray &data) {
        QFile f(files.filePath(name));
        f.open(QIODevice::WriteOnly);
        f.write(data);
        return f.fileName();
    };
    const QString cpp = write("main.cpp", kSample);
    const QString py = write("tool.py", "def greet(name):\n    \"\"\"Say hi.\"\"\"\n    print(f'hi {name}')  # ok\n");
    const QString md = write("README.md", "# bNote\n\n- fast\n- **simple**\n\n```\ncode\n```\n");

    // Tema mengikuti sistem, jadi hanya bahasa dan mode cari yang divariasikan.
    struct Variant { const char *name; const char *lang; bool find; };
    const Variant variants[] = {
        {"system-id", "id", false},
        {"system-en-find", "en", true},
        {"system-ar", "ar", false},
        {"system-ja", "ja", false},
    };

    for (const Variant &v : variants) {
        QSettings s;
        s.setValue("language", v.lang);
        s.setValue("geometry", QByteArray());
        {
            MainWindow w;
            w.resize(1000, 640);
            w.show();
            QTest::qWaitForWindowExposed(&w);
            w.openFiles({cpp, py, md});
            w.openFiles({cpp});
            if (v.find) {
                QTest::keyClick(&w, Qt::Key_H, Qt::ControlModifier);
                QTest::keyClicks(QApplication::focusWidget(), "main");
            }
            QApplication::processEvents();
            QTest::qWait(150);
            w.grab().save(QString("%1/%2.png").arg(out, v.name));
            w.setProperty("closeSilently", true);
            w.close();
        }
        QApplication::processEvents();
    }
    return 0;
}
