#include "loginwindow.h"

#include "chatwindow.h"
#include "clientcore.h"
#include "protocol.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Protocol;

LoginWindow::LoginWindow(QWidget *parent)
    : QWidget(parent)
    , m_core(new ClientCore(this))
{
    buildUi();
    applyStyle();

    connect(m_core, &ClientCore::connected, this, &LoginWindow::onConnected);
    connect(m_core, &ClientCore::loginRejected, this, &LoginWindow::onLoginRejected);
    connect(m_core, &ClientCore::connectionFailed, this, &LoginWindow::onConnectionFailed);

    setWindowTitle(QStringLiteral("多用户聊天室 - 登录"));
    resize(420, 460);
}

void LoginWindow::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *banner = new QWidget(this);
    banner->setObjectName(QStringLiteral("banner"));
    banner->setFixedHeight(120);
    auto *bannerLayout = new QVBoxLayout(banner);
    bannerLayout->setContentsMargins(28, 24, 28, 20);

    auto *title = new QLabel(QStringLiteral("多用户聊天室"), banner);
    title->setObjectName(QStringLiteral("title"));
    auto *subtitle = new QLabel(QStringLiteral("Qt 网络编程实验 · 客户机服务器模型"), banner);
    subtitle->setObjectName(QStringLiteral("subtitle"));

    bannerLayout->addWidget(title);
    bannerLayout->addSpacing(6);
    bannerLayout->addWidget(subtitle);
    root->addWidget(banner);

    auto *form = new QWidget(this);
    form->setObjectName(QStringLiteral("form"));
    auto *formLayout = new QVBoxLayout(form);
    formLayout->setContentsMargins(28, 24, 28, 20);
    formLayout->setSpacing(10);

    auto *tip = new QLabel(QStringLiteral("填写服务器信息后加入聊天室"), form);
    tip->setObjectName(QStringLiteral("sectionTip"));
    formLayout->addWidget(tip);
    formLayout->addSpacing(4);

    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), form);
    m_hostEdit->setPlaceholderText(QStringLiteral("服务器 IP 地址"));
    m_portEdit = new QLineEdit(QString::number(kDefaultPort), form);
    m_portEdit->setPlaceholderText(QStringLiteral("端口"));
    m_nickEdit = new QLineEdit(form);
    m_nickEdit->setPlaceholderText(QStringLiteral("昵称，最多 16 个字符"));
    m_nickEdit->setMaxLength(kMaxNameLength);

    formLayout->addWidget(new QLabel(QStringLiteral("服务器地址"), form));
    formLayout->addWidget(m_hostEdit);
    formLayout->addWidget(new QLabel(QStringLiteral("端口"), form));
    formLayout->addWidget(m_portEdit);
    formLayout->addWidget(new QLabel(QStringLiteral("昵称"), form));
    formLayout->addWidget(m_nickEdit);

    m_tipLabel = new QLabel(form);
    m_tipLabel->setObjectName(QStringLiteral("tip"));
    m_tipLabel->setWordWrap(true);
    m_tipLabel->setMinimumHeight(22);
    formLayout->addWidget(m_tipLabel);

    m_loginButton = new QPushButton(QStringLiteral("登录聊天室"), form);
    m_loginButton->setObjectName(QStringLiteral("primary"));
    m_loginButton->setMinimumHeight(38);
    m_loginButton->setDefault(true);
    formLayout->addWidget(m_loginButton);

    formLayout->addStretch();
    auto *footer = new QLabel(QStringLiteral("翁丞贤  2023415100130"), form);
    footer->setObjectName(QStringLiteral("footer"));
    footer->setAlignment(Qt::AlignCenter);
    formLayout->addWidget(footer);

    root->addWidget(form, 1);

    connect(m_loginButton, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);
    connect(m_nickEdit, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
    connect(m_portEdit, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
}

void LoginWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(R"(
        QWidget { background: #f5f6f8; color: #22303f;
                  font-family: "Microsoft YaHei"; font-size: 13px; }
        QLabel { background: transparent; }
        #banner { background: #2f6fdb; }
        #title { color: white; font-size: 22px; font-weight: bold; }
        #subtitle { color: rgba(255,255,255,0.85); font-size: 12px; }
        #form { background: #ffffff; }
        #sectionTip { color: #5a6b7c; }
        QLineEdit { border: 1px solid #cdd5df; border-radius: 6px; padding: 8px 10px;
                    background: #fbfcfe; }
        QLineEdit:focus { border: 1px solid #2f6fdb; background: #ffffff; }
        QPushButton#primary { background: #2f6fdb; color: white; border-radius: 6px;
                              font-size: 14px; }
        QPushButton#primary:hover { background: #2760c2; }
        QPushButton#primary:disabled { background: #a9c1ec; }
        #tip { color: #c0392b; }
        #footer { color: #98a2b3; font-size: 12px; }
    )"));
}

void LoginWindow::autoLogin(const QString &host, quint16 port, const QString &nickName)
{
    m_hostEdit->setText(host);
    m_portEdit->setText(QString::number(port));
    m_nickEdit->setText(nickName);
    onLoginClicked();
}

void LoginWindow::onLoginClicked()
{
    const QString host = m_hostEdit->text().trimmed();
    const QString nick = m_nickEdit->text().trimmed();
    bool portOk = false;
    const int port = m_portEdit->text().trimmed().toInt(&portOk);

    if (host.isEmpty()) {
        showError(QStringLiteral("请填写服务器地址"));
        return;
    }
    if (!portOk || port <= 0 || port > 65535) {
        showError(QStringLiteral("端口号不正确"));
        return;
    }
    if (nick.isEmpty()) {
        showError(QStringLiteral("请填写昵称"));
        return;
    }

    showError(QString());
    setBusy(true);
    m_tipLabel->setStyleSheet(QStringLiteral("color:#4a5a6a"));
    m_tipLabel->setText(QStringLiteral("正在连接 %1:%2 ...").arg(host, QString::number(port)));
    m_core->startConnect(host, port, nick);
}

void LoginWindow::onConnected(const QStringList &users)
{
    setBusy(false);
    m_tipLabel->clear();

    if (!m_chatWindow) {
        m_chatWindow = new ChatWindow(m_core);
        connect(m_chatWindow, &ChatWindow::closedByUser, this, &LoginWindow::onChatClosed);
    }
    m_chatWindow->resetSession(users);
    m_chatWindow->show();
    m_chatWindow->raise();
    m_chatWindow->activateWindow();
    hide();
}

void LoginWindow::onLoginRejected(const QString &reason)
{
    setBusy(false);
    m_core->disconnectNow();
    showError(QStringLiteral("登录失败：%1").arg(reason));
}

void LoginWindow::onConnectionFailed(const QString &reason)
{
    setBusy(false);
    showError(QStringLiteral("无法连接服务器：%1").arg(reason));
}

void LoginWindow::onChatClosed()
{
    m_nickEdit->clear();
    if (m_core->isLoggedIn())
        m_core->disconnectNow();
    show();
    activateWindow();
}

void LoginWindow::showError(const QString &text)
{
    m_tipLabel->setStyleSheet(QStringLiteral("color:#c0392b"));
    m_tipLabel->setText(text);
}

void LoginWindow::setBusy(bool busy)
{
    m_loginButton->setEnabled(!busy);
    m_loginButton->setText(busy ? QStringLiteral("连接中...") : QStringLiteral("登录聊天室"));
}
