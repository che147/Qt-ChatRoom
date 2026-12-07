#ifndef PROTOCOL_H
#define PROTOCOL_H

// 服务器与客户端共用的协议约定。
// 每条消息是一行紧凑 JSON，以 '\n' 结尾，这样 QTcpSocket 的字节流才有明确的边界。

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace Protocol {

inline constexpr quint16 kDefaultPort = 8888;   // 默认监听端口
inline constexpr int kMaxNameLength = 16;       // 昵称最大长度

// 客户端发给服务器的类型
inline const QString kLogin   = QStringLiteral("login");
inline const QString kMessage = QStringLiteral("message");
inline const QString kPrivate = QStringLiteral("private");
inline const QString kLeave   = QStringLiteral("leave");

// 服务器回给客户端的类型
inline const QString kLoginOk      = QStringLiteral("loginok");
inline const QString kLoginErr     = QStringLiteral("loginerr");
inline const QString kUserList     = QStringLiteral("userlist");
inline const QString kSystem       = QStringLiteral("system");
inline const QString kPrivateFail  = QStringLiteral("privatefail");

// 把 JSON 对象编码成一行字节流
inline QByteArray encode(const QJsonObject &obj)
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
}

// 当前时间，服务器日志和消息时间戳都用它
inline QString timeText()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

inline QString typeOf(const QJsonObject &obj)
{
    return obj.value(QStringLiteral("type")).toString();
}

inline QStringList toStringList(const QJsonValue &value)
{
    QStringList list;
    const QJsonArray arr = value.toArray();
    for (const QJsonValue &v : arr)
        list << v.toString();
    return list;
}

} // namespace Protocol

#endif // PROTOCOL_H
