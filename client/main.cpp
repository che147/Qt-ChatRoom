#include "loginwindow.h"

#include "lighttitlebar.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatClient"));

    // 供演示与自动化测试使用：--nick 张三 --host 127.0.0.1 --port 8888 --auto
    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption hostOption(QStringLiteral("host"), QStringLiteral("服务器地址"),
                                  QStringLiteral("host"), QStringLiteral("127.0.0.1"));
    QCommandLineOption portOption(QStringLiteral("port"), QStringLiteral("服务器端口"),
                                  QStringLiteral("port"), QStringLiteral("8888"));
    QCommandLineOption nickOption(QStringLiteral("nick"), QStringLiteral("登录昵称"),
                                  QStringLiteral("nick"));
    QCommandLineOption autoOption(QStringLiteral("auto"), QStringLiteral("启动后自动登录"));
    parser.addOptions({hostOption, portOption, nickOption, autoOption});
    parser.process(app);

    LoginWindow window;
    window.show();
    applyLightTitleBar(&window);

    if (parser.isSet(autoOption) && !parser.value(nickOption).isEmpty()) {
        const quint16 port = static_cast<quint16>(parser.value(portOption).toUInt());
        const QString host = parser.value(hostOption);
        const QString nick = parser.value(nickOption);
        QTimer::singleShot(400, &window, [&window, host, port, nick] {
            window.autoLogin(host, port, nick);
        });
    }

    return app.exec();
}
