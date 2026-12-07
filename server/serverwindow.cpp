#include "serverwindow.h"

#include "chatserver.h"
#include "protocol.h"

#include <QFont>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

using namespace Protocol;

ServerWindow::ServerWindow(QWidget *parent)
    : QWidget(parent)
    , m_server(new ChatServer(this))
{
    buildUi();
    applyStyle();

    connect(m_server, &ChatServer::logText, this, &ServerWindow::appendLog);
    connect(m_server, &ChatServer::userListChanged, this, &ServerWindow::updateUserList);

    setWindowTitle(QStringLiteral("多用户聊天室 - 服务器端"));
    resize(880, 560);
}

void ServerWindow::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶部标题条
    auto *header = new QWidget(this);
    header->setObjectName(QStringLiteral("header"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(18, 12, 18, 12);

    auto *title = new QLabel(QStringLiteral("聊天室服务器"), header);
    title->setObjectName(QStringLiteral("title"));
    auto *subtitle = new QLabel(QStringLiteral("Qt 网络编程 · 客户机服务器模型"), header);
    subtitle->setObjectName(QStringLiteral("subtitle"));

    m_stateLabel = new QLabel(QStringLiteral("未启动"), header);
    m_stateLabel->setObjectName(QStringLiteral("stateOff"));

    headerLayout->addWidget(title);
    headerLayout->addSpacing(10);
    headerLayout->addWidget(subtitle);
    headerLayout->addStretch();
    headerLayout->addWidget(m_stateLabel);
    root->addWidget(header);

    // 控制条
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("controlBar"));
    auto *barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(18, 10, 18, 10);
    barLayout->setSpacing(10);

    barLayout->addWidget(new QLabel(QStringLiteral("监听端口"), bar));
    m_portBox = new QSpinBox(bar);
    m_portBox->setRange(1024, 65535);
    m_portBox->setValue(kDefaultPort);
    m_portBox->setFixedWidth(90);
    barLayout->addWidget(m_portBox);

    m_toggleButton = new QPushButton(QStringLiteral("启动服务器"), bar);
    m_toggleButton->setObjectName(QStringLiteral("primary"));
    m_toggleButton->setFixedWidth(120);
    barLayout->addWidget(m_toggleButton);

    auto *clearButton = new QPushButton(QStringLiteral("清空日志"), bar);
    clearButton->setFixedWidth(100);
    barLayout->addWidget(clearButton);

    barLayout->addStretch();
    m_countLabel = new QLabel(QStringLiteral("在线人数 0"), bar);
    m_countLabel->setObjectName(QStringLiteral("count"));
    barLayout->addWidget(m_countLabel);

    root->addWidget(bar);

    // 主体：左边日志，右边在线用户
    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(18, 0, 18, 16);
    bodyLayout->setSpacing(12);

    auto *leftBox = new QWidget(body);
    auto *leftLayout = new QVBoxLayout(leftBox);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);
    leftLayout->addWidget(new QLabel(QStringLiteral("服务器日志（JSON 收发与连接事件）"), leftBox));

    m_logView = new QPlainTextEdit(leftBox);
    m_logView->setReadOnly(true);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setFont(QFont(QStringLiteral("Consolas"), 10));
    m_logView->setMaximumBlockCount(2000);
    leftLayout->addWidget(m_logView, 1);

    auto *rightBox = new QWidget(body);
    rightBox->setFixedWidth(190);
    auto *rightLayout = new QVBoxLayout(rightBox);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(6);
    rightLayout->addWidget(new QLabel(QStringLiteral("在线用户"), rightBox));

    m_userList = new QListWidget(rightBox);
    m_userList->setObjectName(QStringLiteral("userList"));
    rightLayout->addWidget(m_userList, 1);

    bodyLayout->addWidget(leftBox, 1);
    bodyLayout->addWidget(rightBox);

    root->addWidget(body, 1);

    connect(m_toggleButton, &QPushButton::clicked, this, &ServerWindow::onToggleServer);
    // Ctrl+R 快速启停，演示和录屏时比找按钮更稳
    auto *toggleShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+R")), this);
    toggleShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(toggleShortcut, &QShortcut::activated, this, &ServerWindow::onToggleServer);
    connect(clearButton, &QPushButton::clicked, this, &ServerWindow::onClearLog);
}

void ServerWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(R"(
        QWidget { background: #f5f6f8; color: #22303f;
                  font-family: "Microsoft YaHei"; font-size: 13px; }
        QLabel { background: transparent; }
        #header { background: #2f6fdb; }
        #title { color: white; font-size: 17px; font-weight: bold; }
        #subtitle { color: rgba(255,255,255,0.82); font-size: 12px; }
        #stateOff { color: white; background: rgba(255,255,255,0.18);
                    border-radius: 9px; padding: 3px 10px; font-size: 12px; }
        #stateOn { color: #1d6b2f; background: #d8f3dd;
                   border-radius: 9px; padding: 3px 10px; font-size: 12px; }
        #controlBar { background: #ffffff; border-bottom: 1px solid #e2e6ec; }
        #count { color: #4a5a6a; font-weight: bold; }
        #logView { background: #ffffff; border: 1px solid #e2e6ec; border-radius: 6px;
                   padding: 8px; }
        #userList { background: #ffffff; border: 1px solid #e2e6ec; border-radius: 6px;
                    outline: none; }
        #userList::item { padding: 6px 8px; }
        QPushButton { background: #ffffff; border: 1px solid #cdd5df; border-radius: 6px;
                      padding: 5px 12px; }
        QPushButton:hover { background: #eef2f8; }
        QPushButton#primary { background: #2f6fdb; color: white; border: none; }
        QPushButton#primary:hover { background: #2760c2; }
        QSpinBox { background: #ffffff; border: 1px solid #cdd5df; border-radius: 6px;
                   padding: 4px 6px; }
    )"));
}

void ServerWindow::autoStart(quint16 port)
{
    m_portBox->setValue(port);
    if (!m_server->isListening())
        onToggleServer();
}

void ServerWindow::onToggleServer()
{
    if (m_server->isListening()) {
        m_server->stopListen();
        m_toggleButton->setText(QStringLiteral("启动服务器"));
        m_stateLabel->setText(QStringLiteral("已停止"));
        m_stateLabel->setObjectName(QStringLiteral("stateOff"));
        m_stateLabel->style()->unpolish(m_stateLabel);
        m_stateLabel->style()->polish(m_stateLabel);
        m_portBox->setEnabled(true);
        return;
    }

    if (m_server->startListen(static_cast<quint16>(m_portBox->value()))) {
        m_toggleButton->setText(QStringLiteral("停止服务器"));
        m_stateLabel->setText(QStringLiteral("运行中 · %1").arg(m_portBox->value()));
        m_stateLabel->setObjectName(QStringLiteral("stateOn"));
        m_stateLabel->style()->unpolish(m_stateLabel);
        m_stateLabel->style()->polish(m_stateLabel);
        m_portBox->setEnabled(false);
    }
}

void ServerWindow::appendLog(const QString &line)
{
    m_logView->appendPlainText(line);
}

void ServerWindow::updateUserList(const QStringList &names)
{
    m_userList->clear();
    m_userList->addItems(names);
    m_countLabel->setText(QStringLiteral("在线人数 %1").arg(names.size()));
}

void ServerWindow::onClearLog()
{
    m_logView->clear();
}
