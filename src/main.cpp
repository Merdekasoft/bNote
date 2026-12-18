#include "mainwindow.h"
#include "singleinstance.h"
#include "thememanager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QIcon>
#include <QObject>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    Q_INIT_RESOURCE(resources);
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("merdekasoft"));
    QCoreApplication::setApplicationName(QStringLiteral("bnote"));
    QCoreApplication::setApplicationVersion(QStringLiteral(BNOTE_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("bNote"));
    QGuiApplication::setDesktopFileName(QStringLiteral("bnote"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/bnote.svg")));

    // Gaya dan tema ikon Breeze, seperti aplikasi KDE lain. Bila plugin gaya
    // Breeze tidak terpasang, Qt memakai gaya bawaan sistem.
    // Gunakan tema gelap (kvantum-dark) bila tersedia, supaya dialog ikut
    // menggunakan tema Breeze dark.
    if (QStyle *dark = QStyleFactory::create(QStringLiteral("kvantum-dark")))
        app.setStyle(dark);
    else if (QStyle *breeze = QStyleFactory::create(QStringLiteral("Breeze")))
        app.setStyle(breeze);

    // Initialize theme manager (loads saved preference or follows system)
    themeManager();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("bNote - simple text editor"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Files to open."), QStringLiteral("[files...]"));
    parser.process(app);

    QStringList files;
    for (const QString &arg : parser.positionalArguments()) {
        QUrl url(arg);
        if (url.isValid() && url.isLocalFile())
            files << url.toLocalFile();
        else
            files << QFileInfo(arg).absoluteFilePath();
    }

    SingleInstance instance;
    if (!instance.isPrimary() && instance.sendToPrimary(files))
        return 0;

    MainWindow window;
    QObject::connect(&instance, &SingleInstance::openFilesRequested, &window, [&window](const QStringList &newFiles) {
        if (!newFiles.isEmpty())
            window.openFiles(newFiles);
        window.show();
        window.raise();
        window.activateWindow();
        if (Editor *e = window.current())
            e->setFocus();
    });
    window.show();
    window.openFiles(files);

    return app.exec();
}
