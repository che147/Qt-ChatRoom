#ifndef LOGINWINDOW_H
#define LOGINWINDOW_H

#include <QPointer>
#include <QWidget>

class ChatWindow;
class ClientCore;
class QLabel;
class QLineEdit;
class QPushButton;

// 登录窗口：填服务器地址、端口和昵称，登录成功后切换到聊天窗口
class LoginWindow : public QWidget
{
    Q_OBJECT
public:
    explicit LoginWindow(QWidget *parent = nullptr);

    // 自动登录，仅供演示与自动化测试使用
    void autoLogin(const QString &host, quint16 port, const QString &nickName);

private slots:
    void onLoginClicked();
    void onConnected(const QStringList &users);
    void onLoginRejected(const QString &reason);
    void onConnectionFailed(const QString &reason);
    void onChatClosed();

private:
    void buildUi();
    void applyStyle();
    void showError(const QString &text);
    void setBusy(bool busy);

    ClientCore *m_core = nullptr;
    QPointer<ChatWindow> m_chatWindow;
    QLineEdit *m_hostEdit = nullptr;
    QLineEdit *m_portEdit = nullptr;
    QLineEdit *m_nickEdit = nullptr;
    QPushButton *m_loginButton = nullptr;
    QLabel *m_tipLabel = nullptr;
};

#endif // LOGINWINDOW_H
