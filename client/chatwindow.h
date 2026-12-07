#ifndef CHATWINDOW_H
#define CHATWINDOW_H

#include <QWidget>

class ClientCore;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QTextBrowser;

// 聊天窗口：群聊广播、私聊、在线用户列表、连接状态提示
class ChatWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ChatWindow(ClientCore *core, QWidget *parent = nullptr);
    void resetSession(const QStringList &users);

signals:
    void closedByUser();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onUsersChanged(const QStringList &users);
    void onBroadcastReceived(const QString &sender, const QString &text, const QString &time);
    void onPrivateReceived(const QString &sender, const QString &text, const QString &time, bool echo);
    void onSystemReceived(const QString &text);
    void onPrivateFailed(const QString &target, const QString &reason);
    void onConnectionLost(const QString &reason);
    void onSendClicked();
    void onUserDoubleClicked(QListWidgetItem *item);
    void onCancelPrivate();
    void onExitClicked();

private:
    void buildUi();
    void applyStyle();
    void appendHtml(const QString &html);
    void appendSystem(const QString &text);
    void setPrivateTarget(const QString &name);
    void setInputEnabled(bool enabled);

    ClientCore *m_core = nullptr;
    QTextBrowser *m_view = nullptr;
    QListWidget *m_users = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_stateChip = nullptr;
    QLabel *m_privChip = nullptr;
    QPushButton *m_cancelPrivateButton = nullptr;
    QLineEdit *m_input = nullptr;
    QPushButton *m_sendButton = nullptr;
    QPushButton *m_exitButton = nullptr;
    QString m_privateTarget;
    bool m_connected = true;
};

#endif // CHATWINDOW_H
