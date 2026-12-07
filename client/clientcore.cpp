#include "clientcore.h"

#include "protocol.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTcpSocket>

using namespace Protocol;

ClientCore::ClientCore(QObject *parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
{
    connect(m_socket, &QTcpSocket::connected, this, &ClientCore::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientCore::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientCore::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ClientCore::onSocketError);
}

ClientCore::~ClientCore()
{
    // 先礼貌断开，避免进程直接退出时内核回 RST，把还没被服务器读走的 leave 丢掉
    m_socket->disconnect(this);
    if (m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->waitForDisconnected(300);
    }
    m_socket->abort();
}

void ClientCore::startConnect(const QString &host, quint16 port, const QString &nickName)
{
    m_host = host;
    m_port = port;
    m_nickName = nickName;
    m_loggedIn = false;
    m_leaving = false;
    m_failureReported = false;
    m_lastError.clear();
    m_buffer.clear();

    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnect(this);
        m_socket->abort();
        connect(m_socket, &QTcpSocket::connected, this, &ClientCore::onConnected);
        connect(m_socket, &QTcpSocket::readyRead, this, &ClientCore::onReadyRead);
        connect(m_socket, &QTcpSocket::disconnected, this, &ClientCore::onDisconnected);
        connect(m_socket, &QTcpSocket::errorOccurred, this, &ClientCore::onSocketError);
    }

    m_socket->connectToHost(host, port);
}

void ClientCore::onConnected()
{
    sendJson({{QStringLiteral("type"), kLogin}, {QStringLiteral("userName"), m_nickName}});
}

void ClientCore::onReadyRead()
{
    m_buffer += m_socket->readAll();

    int index = m_buffer.indexOf('\n');
    while (index >= 0) {
        const QByteArray line = m_buffer.left(index).trimmed();
        m_buffer.remove(0, index + 1);
        if (!line.isEmpty())
            processLine(line);
        index = m_buffer.indexOf('\n');
    }
}

void ClientCore::processLine(const QByteArray &line)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return;

    const QJsonObject obj = doc.object();
    const QString type = typeOf(obj);

    if (type == kLoginOk) {
        m_loggedIn = true;
        emit connected(toStringList(obj.value(QStringLiteral("userList"))));
    } else if (type == kLoginErr) {
        m_failureReported = true;
        emit loginRejected(obj.value(QStringLiteral("reason")).toString());
    } else if (type == kUserList) {
        emit usersChanged(toStringList(obj.value(QStringLiteral("userList"))));
    } else if (type == kMessage) {
        emit broadcastReceived(obj.value(QStringLiteral("sender")).toString(),
                               obj.value(QStringLiteral("text")).toString(),
                               obj.value(QStringLiteral("time")).toString());
    } else if (type == kPrivate) {
        emit privateReceived(obj.value(QStringLiteral("sender")).toString(),
                             obj.value(QStringLiteral("text")).toString(),
                             obj.value(QStringLiteral("time")).toString(),
                             obj.value(QStringLiteral("echo")).toBool());
    } else if (type == kSystem) {
        emit systemReceived(obj.value(QStringLiteral("text")).toString());
    } else if (type == kPrivateFail) {
        emit privateFailed(obj.value(QStringLiteral("target")).toString(),
                           obj.value(QStringLiteral("reason")).toString());
    }
}

void ClientCore::onDisconnected()
{
    const bool wasLoggedIn = m_loggedIn;
    m_loggedIn = false;

    if (m_failureReported || m_leaving)
        return;

    const QString reason = m_lastError.isEmpty() ? QStringLiteral("服务器已断开连接") : m_lastError;
    if (wasLoggedIn)
        emit connectionLost(reason);
    else
        emit connectionFailed(reason);
    m_failureReported = true;
}

void ClientCore::onSocketError()
{
    m_lastError = m_socket->errorString();

    // 连接被拒绝、地址不可达这类错误不会触发 disconnected，需要在这里直接上报。
    // 注意不能用 state()==UnconnectedState 判断：Qt 在部分错误上先发 errorOccurred 再改状态。
    if (!m_loggedIn && !m_failureReported
        && m_socket->state() != QAbstractSocket::ConnectedState) {
        m_failureReported = true;
        emit connectionFailed(m_lastError);
    }
}

void ClientCore::sendBroadcast(const QString &text)
{
    if (!m_loggedIn || text.trimmed().isEmpty())
        return;
    sendJson({{QStringLiteral("type"), kMessage}, {QStringLiteral("text"), text}});
}

void ClientCore::sendPrivate(const QString &target, const QString &text)
{
    if (!m_loggedIn || target.isEmpty() || text.trimmed().isEmpty())
        return;
    sendJson({{QStringLiteral("type"), kPrivate},
              {QStringLiteral("target"), target},
              {QStringLiteral("text"), text}});
}

void ClientCore::sendLeave()
{
    if (!m_loggedIn)
        return;
    m_leaving = true;
    sendJson({{QStringLiteral("type"), kLeave}});
    m_socket->flush();
    // 交给服务器断开连接，自己不再 abort，否则 leave 可能发不出去、日志会记成“连接断开”
    m_loggedIn = false;
}

void ClientCore::disconnectNow()
{
    m_leaving = true;
    m_socket->abort();
}

void ClientCore::sendJson(const QJsonObject &obj)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(encode(obj));
    m_socket->flush();
}
