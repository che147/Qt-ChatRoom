#include "chatwindow.h"

#include "clientcore.h"
#include "protocol.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QStyle>
#include <QTimer>
#include <QTextBrowser>
#include <QVBoxLayout>

using namespace Protocol;

ChatWindow::ChatWindow(ClientCore *core, QWidget *parent)
    : QWidget(parent)
    , m_core(core)
{
    buildUi();
    applyStyle();

    connect(m_core, &ClientCore::usersChanged, this, &ChatWindow::onUsersChanged);
    connect(m_core, &ClientCore::broadcastReceived, this, &ChatWindow::onBroadcastReceived);
    connect(m_core, &ClientCore::privateReceived, this, &ChatWindow::onPrivateReceived);
    connect(m_core, &ClientCore::systemReceived, this, &ChatWindow::onSystemReceived);
    connect(m_core, &ClientCore::privateFailed, this, &ChatWindow::onPrivateFailed);
    connect(m_core, &ClientCore::connectionLost, this, &ChatWindow::onConnectionLost);

    setWindowTitle(QStringLiteral("多用户聊天室"));
    resize(920, 620);
}

void ChatWindow::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶栏
    auto *header = new QWidget(this);
    header->setObjectName(QStringLiteral("header"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(18, 10, 18, 10);
    headerLayout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("公共聊天室"), header);
    title->setObjectName(QStringLiteral("title"));
    auto *serverLabel = new QLabel(header);
    serverLabel->setObjectName(QStringLiteral("subtitle"));
    serverLabel->setText(QStringLiteral("%1:%2").arg(m_core->host()).arg(m_core->port()));

    m_stateChip = new QLabel(QStringLiteral("已连接"), header);
    m_stateChip->setObjectName(QStringLiteral("chipOn"));
    m_countLabel = new QLabel(QStringLiteral("在线 0 人"), header);
    m_countLabel->setObjectName(QStringLiteral("chipGhost"));

    headerLayout->addWidget(title);
    headerLayout->addWidget(serverLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(m_stateChip);
    headerLayout->addWidget(m_countLabel);
    root->addWidget(header);

    // 主体
    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(16, 12, 16, 0);
    bodyLayout->setSpacing(12);

    m_view = new QTextBrowser(body);
    m_view->setObjectName(QStringLiteral("chatView"));
    m_view->setOpenLinks(false);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    bodyLayout->addWidget(m_view, 1);

    auto *sideBox = new QWidget(body);
    sideBox->setFixedWidth(196);
    auto *sideLayout = new QVBoxLayout(sideBox);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(6);
    auto *sideTitle = new QLabel(QStringLiteral("在线用户（双击私聊）"), sideBox);
    sideTitle->setObjectName(QStringLiteral("sectionTip"));
    m_users = new QListWidget(sideBox);
    m_users->setObjectName(QStringLiteral("userList"));
    sideLayout->addWidget(sideTitle);
    sideLayout->addWidget(m_users, 1);

    bodyLayout->addWidget(sideBox);
    root->addWidget(body, 1);

    // 输入区
    auto *inputPanel = new QWidget(this);
    inputPanel->setObjectName(QStringLiteral("inputPanel"));
    auto *inputLayout = new QVBoxLayout(inputPanel);
    inputLayout->setContentsMargins(16, 10, 16, 14);
    inputLayout->setSpacing(8);

    auto *chipRow = new QWidget(inputPanel);
    auto *chipLayout = new QHBoxLayout(chipRow);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    m_privChip = new QLabel(chipRow);
    m_privChip->setObjectName(QStringLiteral("chipPrivate"));
    m_privChip->hide();
    m_cancelPrivateButton = new QPushButton(QStringLiteral("取消私聊"), chipRow);
    m_cancelPrivateButton->setObjectName(QStringLiteral("linkButton"));
    m_cancelPrivateButton->hide();
    chipLayout->addWidget(m_privChip);
    chipLayout->addWidget(m_cancelPrivateButton);
    chipLayout->addStretch();

    inputLayout->addWidget(chipRow);

    auto *sendRow = new QWidget(inputPanel);
    auto *sendLayout = new QHBoxLayout(sendRow);
    sendLayout->setContentsMargins(0, 0, 0, 0);
    sendLayout->setSpacing(10);

    m_input = new QLineEdit(sendRow);
    m_input->setPlaceholderText(QStringLiteral("输入消息，回车发送"));
    m_input->setMinimumHeight(36);

    m_sendButton = new QPushButton(QStringLiteral("发送"), sendRow);
    m_sendButton->setObjectName(QStringLiteral("primary"));
    m_sendButton->setFixedWidth(88);
    m_sendButton->setMinimumHeight(36);

    m_exitButton = new QPushButton(QStringLiteral("退出"), sendRow);
    m_exitButton->setFixedWidth(88);
    m_exitButton->setMinimumHeight(36);

    sendLayout->addWidget(m_input, 1);
    sendLayout->addWidget(m_sendButton);
    sendLayout->addWidget(m_exitButton);

    inputLayout->addWidget(sendRow);
    root->addWidget(inputPanel);

    connect(m_sendButton, &QPushButton::clicked, this, &ChatWindow::onSendClicked);
    connect(m_input, &QLineEdit::returnPressed, this, &ChatWindow::onSendClicked);
    connect(m_users, &QListWidget::itemDoubleClicked, this, &ChatWindow::onUserDoubleClicked);
    connect(m_cancelPrivateButton, &QPushButton::clicked, this, &ChatWindow::onCancelPrivate);
    connect(m_exitButton, &QPushButton::clicked, this, &ChatWindow::onExitClicked);

    // Ctrl+Q 退出聊天室，和菜单习惯一致
    auto *quitShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Q")), this);
    quitShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(quitShortcut, &QShortcut::activated, this, &ChatWindow::onExitClicked);
}

void ChatWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(R"(
        QWidget { background: #f5f6f8; color: #22303f;
                  font-family: "Microsoft YaHei"; font-size: 13px; }
        QLabel { background: transparent; }
        #header { background: #2f6fdb; }
        #title { color: white; font-size: 16px; font-weight: bold; }
        #subtitle { color: rgba(255,255,255,0.82); font-size: 12px; }
        #chipOn { color: #d8f3dd; background: rgba(255,255,255,0.16);
                  border-radius: 9px; padding: 3px 10px; font-size: 12px; }
        #chipOff { color: #ffe0e0; background: rgba(255,255,255,0.16);
                   border-radius: 9px; padding: 3px 10px; font-size: 12px; }
        #chipGhost { color: white; font-size: 12px; }
        #chatView { background: #ffffff; border: 1px solid #e2e6ec; border-radius: 8px;
                    padding: 8px; }
        #userList { background: #ffffff; border: 1px solid #e2e6ec; border-radius: 8px;
                    outline: none; }
        #userList::item { padding: 6px 8px; }
        #userList::item:selected { background: #e8f0ff; color: #2f6fdb; }
        #inputPanel { background: #ffffff; border-top: 1px solid #e2e6ec; }
        #sectionTip { color: #5a6b7c; font-size: 12px; }
        #chipPrivate { color: #7a4fbf; background: #f1ecfc; border-radius: 9px;
                       padding: 3px 10px; font-size: 12px; }
        #linkButton { color: #7a4fbf; background: transparent; border: none;
                      text-decoration: underline; }
        QLineEdit { border: 1px solid #cdd5df; border-radius: 8px; padding: 8px 10px;
                    background: #fbfcfe; }
        QLineEdit:focus { border: 1px solid #2f6fdb; background: #ffffff; }
        QPushButton { background: #ffffff; border: 1px solid #cdd5df; border-radius: 8px;
                      padding: 5px 12px; }
        QPushButton:hover { background: #eef2f8; }
        QPushButton#primary { background: #2f6fdb; color: white; border: none; }
        QPushButton#primary:hover { background: #2760c2; }
    )"));
}

void ChatWindow::resetSession(const QStringList &users)
{
    m_connected = true;
    m_view->clear();
    setPrivateTarget(QString());
    m_stateChip->setText(QStringLiteral("已连接"));
    m_stateChip->setObjectName(QStringLiteral("chipOn"));
    m_stateChip->style()->unpolish(m_stateChip);
    m_stateChip->style()->polish(m_stateChip);
    m_exitButton->setText(QStringLiteral("退出"));
    setInputEnabled(true);
    setWindowTitle(QStringLiteral("多用户聊天室 - %1").arg(m_core->nickName()));

    onUsersChanged(users);
    appendSystem(QStringLiteral("已连接到 %1:%2，当前昵称：%3")
                     .arg(m_core->host())
                     .arg(m_core->port())
                     .arg(m_core->nickName()));
    m_input->setFocus();
}

void ChatWindow::onUsersChanged(const QStringList &users)
{
    m_users->clear();
    for (const QString &name : users) {
        auto *item = new QListWidgetItem(name == m_core->nickName()
                                             ? QStringLiteral("%1（我）").arg(name)
                                             : name);
        item->setData(Qt::UserRole, name);
        m_users->addItem(item);
    }
    m_countLabel->setText(QStringLiteral("在线 %1 人").arg(users.size()));

    // 私聊对象已经离线，自动退回群聊，避免消息发不出去
    if (!m_privateTarget.isEmpty() && !users.contains(m_privateTarget)) {
        const QString gone = m_privateTarget;
        setPrivateTarget(QString());
        appendSystem(QStringLiteral("%1 已离线，私聊自动切回群聊").arg(gone));
    }
}

void ChatWindow::onBroadcastReceived(const QString &sender, const QString &text, const QString &time)
{
    const bool self = sender == m_core->nickName();
    appendHtml(QStringLiteral(
                   "<div style='margin:4px 0'><span style='color:%1;font-weight:bold'>%2</span>"
                   "<span style='color:#98a2b3;font-size:12px'>&nbsp;%3&nbsp;%4</span><br/>"
                   "<span style='color:#22303f'>%5</span></div>")
                   .arg(self ? QStringLiteral("#b26a00") : QStringLiteral("#2f6fdb"),
                        sender.toHtmlEscaped(),
                        time.isEmpty() ? timeText() : time,
                        self ? QStringLiteral("（我）") : QString(),
                        text.toHtmlEscaped()));
}

void ChatWindow::onPrivateReceived(const QString &sender, const QString &text, const QString &time, bool echo)
{
    const QString head = echo
        ? QStringLiteral("你对 <b>%1</b> 说").arg(sender.toHtmlEscaped())
        : QStringLiteral("<b>%1</b> 对你说").arg(sender.toHtmlEscaped());
    appendHtml(QStringLiteral(
                   "<div style='margin:4px 0'><span style='color:#7a4fbf;font-weight:bold'>%1</span>"
                   "<span style='color:#98a2b3;font-size:12px'>&nbsp;%2</span><br/>"
                   "<span style='color:#5b3d94'>〔私聊〕%3</span></div>")
                   .arg(head,
                        time.isEmpty() ? timeText() : time,
                        text.toHtmlEscaped()));
}

void ChatWindow::onSystemReceived(const QString &text)
{
    appendSystem(text);
}

void ChatWindow::onPrivateFailed(const QString &target, const QString &reason)
{
    appendSystem(QStringLiteral("私聊 %1 失败：%2").arg(target, reason));
}

void ChatWindow::onConnectionLost(const QString &reason)
{
    m_connected = false;
    appendSystem(QStringLiteral("与服务器的连接已断开：%1").arg(reason));
    m_stateChip->setText(QStringLiteral("已断开"));
    m_stateChip->setObjectName(QStringLiteral("chipOff"));
    m_stateChip->style()->unpolish(m_stateChip);
    m_stateChip->style()->polish(m_stateChip);
    setInputEnabled(false);
    m_exitButton->setText(QStringLiteral("返回登录"));
    m_users->clear();
    m_countLabel->setText(QStringLiteral("在线 0 人"));
}

void ChatWindow::onSendClicked()
{
    const QString text = m_input->text().trimmed();
    if (text.isEmpty())
        return;
    if (!m_connected) {
        appendSystem(QStringLiteral("连接已断开，消息没有发送"));
        return;
    }

    if (m_privateTarget.isEmpty())
        m_core->sendBroadcast(text);
    else
        m_core->sendPrivate(m_privateTarget, text);

    m_input->clear();
    m_input->setFocus();
}

void ChatWindow::onUserDoubleClicked(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString name = item->data(Qt::UserRole).toString();
    if (name.isEmpty() || name == m_core->nickName())
        return;
    setPrivateTarget(name);
}

void ChatWindow::onCancelPrivate()
{
    setPrivateTarget(QString());
}

void ChatWindow::onExitClicked()
{
    if (m_connected) {
        m_core->sendLeave();
        m_connected = false;
        setInputEnabled(false);
        // 稍等一下再关窗，保证 leave 先被服务器处理完，日志才不会记成“连接断开”
        QTimer::singleShot(350, this, &QWidget::close);
        return;
    }
    close();
}

void ChatWindow::closeEvent(QCloseEvent *event)
{
    if (m_connected) {
        m_core->sendLeave();
        m_connected = false;
    }
    emit closedByUser();
    event->accept();
}

void ChatWindow::appendHtml(const QString &html)
{
    m_view->append(html);
    m_view->verticalScrollBar()->setValue(m_view->verticalScrollBar()->maximum());
}

void ChatWindow::appendSystem(const QString &text)
{
    m_view->append(QStringLiteral(
                       "<div style='margin:4px 0;color:#8a97a6;font-size:12px'>— %1 —</div>")
                       .arg(text.toHtmlEscaped()));
    m_view->verticalScrollBar()->setValue(m_view->verticalScrollBar()->maximum());
}

void ChatWindow::setPrivateTarget(const QString &name)
{
    m_privateTarget = name;
    if (name.isEmpty()) {
        m_privChip->hide();
        m_cancelPrivateButton->hide();
        m_input->setPlaceholderText(QStringLiteral("输入消息，回车发送（群聊）"));
    } else {
        m_privChip->setText(QStringLiteral("私聊：%1").arg(name));
        m_privChip->show();
        m_cancelPrivateButton->show();
        m_input->setPlaceholderText(QStringLiteral("私聊给 %1，回车发送").arg(name));
    }
}

void ChatWindow::setInputEnabled(bool enabled)
{
    m_input->setEnabled(enabled);
    m_sendButton->setEnabled(enabled);
    m_users->setEnabled(enabled);
}
