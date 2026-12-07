#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QWidget>

class ChatServer;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

// 服务器端界面：启停控制、在线用户、服务器日志
class ServerWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ServerWindow(QWidget *parent = nullptr);

    // 自动启动监听，供演示与自动化测试使用
    void autoStart(quint16 port);

private slots:
    void onToggleServer();
    void appendLog(const QString &line);
    void updateUserList(const QStringList &names);
    void onClearLog();

private:
    void buildUi();
    void applyStyle();

    ChatServer *m_server = nullptr;
    QSpinBox *m_portBox = nullptr;
    QPushButton *m_toggleButton = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    QListWidget *m_userList = nullptr;
};

#endif // SERVERWINDOW_H
