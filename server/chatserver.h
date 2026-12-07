#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QTcpServer>

class QTcpSocket;

// 聊天室服务器：只做网络与协议，不碰界面。
// 所有收发都在服务器所在的线程里完成，界面通过信号拿日志，所以不需要额外的锁。
class ChatServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool startListen(quint16 port, bool bindAllInterfaces = false);
    void stopListen();

    int onlineCount() const { return m_order.size(); }

signals:
    void logText(const QString &line);
    void userListChanged(const QStringList &names);

private slots:
    void appendToLogFile(const QString &line);
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();
    void onSocketError();

private:
    struct Client
    {
        QTcpSocket *socket = nullptr;
        QString name;           // 登录成功后的昵称，未登录时为空
        QByteArray buffer;      // 半包缓存，按 '\n' 切分
        bool loggedIn = false;
    };

    Client *clientOf(QTcpSocket *socket) const;
    Client *findByName(const QString &name) const;

    void processLine(Client *client, const QByteArray &line);
    void handleLogin(Client *client, const QJsonObject &obj);
    void handleMessage(Client *client, const QJsonObject &obj);
    void handlePrivate(Client *client, const QJsonObject &obj);
    void handleLeave(Client *client, bool notifyOthers, const QString &reason);
    void sendTo(Client *client, const QJsonObject &obj);
    void broadcast(const QJsonObject &obj, Client *except = nullptr);
    void pushUserList();
    void dropClient(Client *client, const QString &reason, bool notifyOthers = true);

    QStringList nameList() const;
    QString peerText(Client *client) const;

    QHash<QTcpSocket *, Client *> m_clients;   // socket -> 会话
    QList<Client *> m_order;                   // 按接入顺序保存在线会话
    QHash<QString, Client *> m_byName;         // 昵称 -> 会话，私聊查找用
};

#endif // CHATSERVER_H
