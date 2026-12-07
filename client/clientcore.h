#ifndef CLIENTCORE_H
#define CLIENTCORE_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QTcpSocket;
class QJsonObject;

// 客户端网络层：只负责连接、JSON 编解码与事件转发，界面只订阅信号。
// QTcpSocket 是事件驱动的，读写都不阻塞，所以收发消息不会卡住界面。
class ClientCore : public QObject
{
    Q_OBJECT
public:
    explicit ClientCore(QObject *parent = nullptr);
    ~ClientCore() override;

    void startConnect(const QString &host, quint16 port, const QString &nickName);
    void sendBroadcast(const QString &text);
    void sendPrivate(const QString &target, const QString &text);
    void sendLeave();
    void disconnectNow();

    bool isLoggedIn() const { return m_loggedIn; }
    QString host() const { return m_host; }
    quint16 port() const { return m_port; }
    QString nickName() const { return m_nickName; }
    QString lastError() const { return m_lastError; }

signals:
    void connected(const QStringList &users);
    void loginRejected(const QString &reason);
    void connectionFailed(const QString &reason);
    void connectionLost(const QString &reason);
    void usersChanged(const QStringList &users);
    void broadcastReceived(const QString &sender, const QString &text, const QString &time);
    void privateReceived(const QString &sender, const QString &text, const QString &time, bool echo);
    void systemReceived(const QString &text);
    void privateFailed(const QString &target, const QString &reason);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onSocketError();

private:
    void sendJson(const QJsonObject &obj);
    void processLine(const QByteArray &line);

    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    QString m_host;
    quint16 m_port = 0;
    QString m_nickName;
    QString m_lastError;
    bool m_loggedIn = false;
    bool m_leaving = false;          // 主动退出时不再提示“异常断开”
    bool m_failureReported = false;  // 连接失败只报一次
};

#endif // CLIENTCORE_H
