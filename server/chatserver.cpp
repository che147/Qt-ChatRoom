#include "chatserver.h"

#include "protocol.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QTextStream>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTcpSocket>

using namespace Protocol;

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent)
{
    // 有新客户端接入时由 QTcpServer 发出 newConnection，这里统一接管
    connect(this, &QTcpServer::newConnection, this, &ChatServer::onNewConnection);

    // 日志同时落盘一份，方便事后核对与写实验报告
    connect(this, &ChatServer::logText, this, &ChatServer::appendToLogFile);
}

ChatServer::~ChatServer()
{
    stopListen();
}

bool ChatServer::startListen(quint16 port, bool bindAllInterfaces)
{
    if (isListening())
        return true;

    // 默认只绑定本机回环地址，实验演示都在本机完成，这样不会触发 Windows 防火墙拦截；
    // 需要给局域网其他机器连时传 true，绑定所有网卡。
    const QHostAddress address = bindAllInterfaces ? QHostAddress::Any : QHostAddress::LocalHost;

    if (!listen(address, port)) {
        emit logText(QStringLiteral("[%1] 监听 %2 端口失败：%3")
                         .arg(timeText(), QString::number(port), errorString()));
        return false;
    }

    emit logText(QStringLiteral("[%1] 服务器已启动，监听 %2:%3，等待客户端接入")
                     .arg(timeText(), address.toString(), QString::number(port)));
    return true;
}

void ChatServer::stopListen()
{
    if (!isListening() && m_order.isEmpty())
        return;

    // 先给每个在线客户端发一条系统消息，再断开，避免客户端只看到“连接被重置”
    const QJsonObject bye{{QStringLiteral("type"), kSystem},
                          {QStringLiteral("text"), QStringLiteral("服务器已关闭，连接将断开")}};
    const QList<Client *> snapshot = m_order;
    for (Client *client : snapshot)
        sendTo(client, bye);

    close();

    for (Client *client : snapshot) {
        if (client->socket) {
            client->socket->disconnect(this);
            client->socket->disconnectFromHost();
            client->socket->deleteLater();
        }
        delete client;
    }
    m_clients.clear();
    m_order.clear();
    m_byName.clear();

    emit logText(QStringLiteral("[%1] 服务器已停止，全部连接已断开").arg(timeText()));
    emit userListChanged(QStringList());
}

void ChatServer::appendToLogFile(const QString &line)
{
    QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/chat_server.log"));
    if (!file.open(QIODevice::Append | QIODevice::Text))
        return;
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << line << '\n';
}

void ChatServer::onNewConnection()
{
    while (hasPendingConnections()) {
        QTcpSocket *socket = nextPendingConnection();
        if (!socket)
            break;

        auto *client = new Client;
        client->socket = socket;
        m_clients.insert(socket, client);
        m_order.append(client);

        connect(socket, &QTcpSocket::readyRead, this, &ChatServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &ChatServer::onDisconnected);
        connect(socket, &QTcpSocket::errorOccurred, this, &ChatServer::onSocketError);

        emit logText(QStringLiteral("[%1] [接入] %2 建立连接，当前连接数 %3")
                         .arg(timeText(), peerText(client), QString::number(m_order.size())));
    }
}

void ChatServer::onReadyRead()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    Client *client = clientOf(socket);
    if (!client)
        return;

    client->buffer += socket->readAll();

    // 按行切分，最后一段可能不完整，留在缓存里等下一次 readyRead
    while (true) {
        const int index = client->buffer.indexOf('\n');
        if (index < 0)
            break;

        const QByteArray line = client->buffer.left(index).trimmed();
        client->buffer.remove(0, index + 1);
        if (!line.isEmpty())
            processLine(client, line);

        // leave 会直接把会话摘掉（delete client），这里必须重新确认，否则就是野指针
        if (!m_clients.contains(socket))
            return;
    }
}

void ChatServer::onDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    Client *client = clientOf(socket);
    if (!client)
        return;

    // 客户端异常退出（进程被杀、断网）也会走到这里：
    // 只要把会话从三个容器里摘掉，服务器就不会崩。已登录还留在这里说明没收到 leave，按中断处理。
    dropClient(client, client->loggedIn ? QStringLiteral("连接中断") : QStringLiteral("连接断开"));
}

void ChatServer::onSocketError()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    Client *client = clientOf(socket);
    const QString reason = socket->errorString();
    emit logText(QStringLiteral("[%1] [异常] %2 %3")
                     .arg(timeText(), peerText(client), reason));
}

void ChatServer::processLine(Client *client, const QByteArray &line)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        emit logText(QStringLiteral("[%1] [丢弃] %2 发来非法 JSON：%3")
                         .arg(timeText(), peerText(client), err.errorString()));
        return;
    }

    const QJsonObject obj = doc.object();
    const QString type = typeOf(obj);

    if (type == kLogin) {
        handleLogin(client, obj);
    } else if (type == kMessage) {
        handleMessage(client, obj);
    } else if (type == kPrivate) {
        handlePrivate(client, obj);
    } else if (type == kLeave) {
        handleLeave(client, true, QStringLiteral("主动退出"));
    } else {
        emit logText(QStringLiteral("[%1] [未知类型] %2：%3")
                         .arg(timeText(), peerText(client), type));
    }
}

void ChatServer::handleLogin(Client *client, const QJsonObject &obj)
{
    if (client->loggedIn)
        return;

    QString name = obj.value(QStringLiteral("userName")).toString().trimmed();
    name.remove(QLatin1Char('\n'));
    name.remove(QLatin1Char('\r'));

    const auto reject = [this, client](const QString &reason) {
        const QJsonObject err{{QStringLiteral("type"), kLoginErr},
                              {QStringLiteral("reason"), reason}};
        sendTo(client, err);
        emit logText(QStringLiteral("[%1] [拒绝] %2 登录失败：%3")
                         .arg(timeText(), peerText(client), reason));
    };

    if (name.isEmpty()) {
        reject(QStringLiteral("昵称不能为空"));
        return;
    }
    if (name.size() > kMaxNameLength) {
        reject(QStringLiteral("昵称不能超过 %1 个字符").arg(kMaxNameLength));
        return;
    }
    if (findByName(name)) {
        reject(QStringLiteral("昵称“%1”已被占用").arg(name));
        return;
    }

    client->name = name;
    client->loggedIn = true;
    m_byName.insert(name, client);

    QStringList users = nameList();
    const QJsonObject ok{{QStringLiteral("type"), kLoginOk},
                         {QStringLiteral("userName"), name},
                         {QStringLiteral("userList"), QJsonArray::fromStringList(users)}};
    sendTo(client, ok);

    const QJsonObject sys{{QStringLiteral("type"), kSystem},
                          {QStringLiteral("text"), QStringLiteral("%1 加入了聊天室").arg(name)},
                          {QStringLiteral("time"), timeText()}};
    broadcast(sys, client);
    pushUserList();

    emit logText(QStringLiteral("[%1] [登录] %2 以昵称“%3”登录成功，在线 %4 人")
                     .arg(timeText(), peerText(client), name, QString::number(m_order.size())));
}

void ChatServer::handleMessage(Client *client, const QJsonObject &obj)
{
    if (!client->loggedIn) {
        emit logText(QStringLiteral("[%1] [丢弃] 未登录连接尝试广播消息").arg(timeText()));
        return;
    }

    const QString text = obj.value(QStringLiteral("text")).toString();
    if (text.trimmed().isEmpty())
        return;

    // 广播只发一次，包括发送者自己，客户端统一按服务器回显渲染，避免重复或乱序
    const QJsonObject msg{{QStringLiteral("type"), kMessage},
                          {QStringLiteral("sender"), client->name},
                          {QStringLiteral("text"), text},
                          {QStringLiteral("time"), timeText()}};
    broadcast(msg);

    emit logText(QStringLiteral("[%1] [广播] %2：%3（接收 %4 人）")
                     .arg(timeText(), client->name, text, QString::number(m_order.size())));
}

void ChatServer::handlePrivate(Client *client, const QJsonObject &obj)
{
    if (!client->loggedIn)
        return;

    const QString target = obj.value(QStringLiteral("target")).toString().trimmed();
    const QString text = obj.value(QStringLiteral("text")).toString();
    if (target.isEmpty() || text.trimmed().isEmpty())
        return;

    Client *receiver = findByName(target);
    if (!receiver || receiver == client) {
        const QJsonObject fail{{QStringLiteral("type"), kPrivateFail},
                               {QStringLiteral("target"), target},
                               {QStringLiteral("reason"), receiver == client
                                                              ? QStringLiteral("不能给自己发私聊")
                                                              : QStringLiteral("用户不在线")}};
        sendTo(client, fail);
        emit logText(QStringLiteral("[%1] [私聊失败] %2 -> %3：%4")
                         .arg(timeText(), client->name, target,
                              receiver == client ? QStringLiteral("目标是自己")
                                                 : QStringLiteral("用户不在线")));
        return;
    }

    const QJsonObject toReceiver{{QStringLiteral("type"), kPrivate},
                                 {QStringLiteral("sender"), client->name},
                                 {QStringLiteral("target"), target},
                                 {QStringLiteral("text"), text},
                                 {QStringLiteral("time"), timeText()},
                                 {QStringLiteral("echo"), false}};
    sendTo(receiver, toReceiver);

    QJsonObject toSender = toReceiver;
    toSender.insert(QStringLiteral("echo"), true);
    sendTo(client, toSender);

    emit logText(QStringLiteral("[%1] [私聊] %2 -> %3：%4")
                     .arg(timeText(), client->name, target, text));
}

void ChatServer::handleLeave(Client *client, bool notifyOthers, const QString &reason)
{
    // 注意顺序：先摘掉会话并记日志，再让 socket 断开。
    // 如果先 disconnectFromHost，disconnected 会同步触发 onDisconnected，日志就变成“连接中断”了。
    QTcpSocket *socket = client->socket;
    dropClient(client, reason, notifyOthers);
    if (socket)
        socket->disconnectFromHost();
}

void ChatServer::sendTo(Client *client, const QJsonObject &obj)
{
    if (!client || !client->socket || client->socket->state() != QAbstractSocket::ConnectedState)
        return;
    client->socket->write(encode(obj));
    client->socket->flush();
}

void ChatServer::broadcast(const QJsonObject &obj, Client *except)
{
    const QByteArray data = encode(obj);
    const QList<Client *> snapshot = m_order;   // 复制一份，防止遍历中被断开修改容器
    for (Client *client : snapshot) {
        if (client == except || !client->socket)
            continue;
        if (client->socket->state() == QAbstractSocket::ConnectedState) {
            client->socket->write(data);
            client->socket->flush();
        }
    }
}

void ChatServer::pushUserList()
{
    const QStringList users = nameList();
    const QJsonObject obj{{QStringLiteral("type"), kUserList},
                          {QStringLiteral("userList"), QJsonArray::fromStringList(users)}};
    broadcast(obj);
    emit userListChanged(users);
}

void ChatServer::dropClient(Client *client, const QString &reason, bool notifyOthers)
{
    if (!client || !m_clients.contains(client->socket))
        return;

    const QString name = client->name;
    const bool wasLoggedIn = client->loggedIn;

    m_clients.remove(client->socket);
    m_order.removeAll(client);
    if (!name.isEmpty())
        m_byName.remove(name);

    if (client->socket) {
        client->socket->disconnect(this);
        client->socket->deleteLater();
    }
    delete client;

    emit logText(QStringLiteral("[%1] [离开] %2 %3，在线 %4 人")
                     .arg(timeText(),
                          wasLoggedIn ? name : QStringLiteral("未登录连接"),
                          reason,
                          QString::number(m_order.size())));

    if (notifyOthers && wasLoggedIn) {
        const QJsonObject sys{{QStringLiteral("type"), kSystem},
                              {QStringLiteral("text"), QStringLiteral("%1 离开了聊天室（%2）").arg(name, reason)},
                              {QStringLiteral("time"), timeText()}};
        broadcast(sys);
    }

    if (wasLoggedIn)
        pushUserList();
}

QStringList ChatServer::nameList() const
{
    QStringList names;
    for (Client *client : m_order) {
        if (client->loggedIn)
            names << client->name;
    }
    return names;
}

QString ChatServer::peerText(Client *client) const
{
    if (!client || !client->socket)
        return QStringLiteral("(未知连接)");
    return QStringLiteral("%1:%2")
        .arg(client->socket->peerAddress().toString())
        .arg(client->socket->peerPort());
}

ChatServer::Client *ChatServer::clientOf(QTcpSocket *socket) const
{
    return m_clients.value(socket, nullptr);
}

ChatServer::Client *ChatServer::findByName(const QString &name) const
{
    return m_byName.value(name, nullptr);
}
