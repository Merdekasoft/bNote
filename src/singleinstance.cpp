#include "singleinstance.h"

#include <QLocalServer>
#include <QLocalSocket>

namespace {

QString defaultServerName()
{
    QString user = qEnvironmentVariable("USER");
    for (QChar &c : user) {
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('_'))
            c = QLatin1Char('_');
    }
    return user.isEmpty() ? QStringLiteral("bnote") : QStringLiteral("bnote-") + user;
}

bool serverIsAlive(const QString &serverName)
{
    QLocalSocket probe;
    probe.connectToServer(serverName);
    return probe.waitForConnected(1000);
}

} // namespace

SingleInstance::SingleInstance(const QString &serverName, QObject *parent)
    : QObject(parent)
    , m_serverName(serverName.isEmpty() ? defaultServerName() : serverName)
    , m_server(new QLocalServer(this))
{
    for (int attempt = 0; attempt < 3 && !m_primary; ++attempt) {
        if (m_server->listen(m_serverName)) {
            m_primary = true;
            connect(m_server, &QLocalServer::newConnection, this, &SingleInstance::onNewConnection);
            break;
        }
        if (serverIsAlive(m_serverName))
            break;
        QLocalServer::removeServer(m_serverName);
    }
}

SingleInstance::~SingleInstance()
{
    if (m_server->isListening())
        m_server->close();
}

bool SingleInstance::sendToPrimary(const QStringList &files)
{
    if (m_primary)
        return false;

    QLocalSocket socket;
    socket.connectToServer(m_serverName);
    if (!socket.waitForConnected(2000))
        return false;

    QDataStream out(&socket);
    out.setVersion(QDataStream::Qt_6_0);
    out << files;
    const bool sent = socket.waitForBytesWritten(2000);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(1000);
    return sent;
}

void SingleInstance::onNewConnection()
{
    QLocalSocket *socket = m_server->nextPendingConnection();
    if (!socket)
        return;

    connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
        QDataStream in(socket);
        in.setVersion(QDataStream::Qt_6_0);
        in.startTransaction();
        QStringList files;
        in >> files;
        if (!in.commitTransaction())
            return;
        socket->disconnectFromServer();
        emit openFilesRequested(files);
    });
    connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
}
