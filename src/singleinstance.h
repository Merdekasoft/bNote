#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;

class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(const QString &serverName = {}, QObject *parent = nullptr);
    ~SingleInstance() override;

    bool isPrimary() const { return m_primary; }
    bool sendToPrimary(const QStringList &files);

signals:
    void openFilesRequested(const QStringList &files);

private:
    void onNewConnection();

    QString m_serverName;
    QLocalServer *m_server = nullptr;
    bool m_primary = false;
};
