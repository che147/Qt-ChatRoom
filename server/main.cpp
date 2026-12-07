#include "serverwindow.h"

#include "lighttitlebar.h"

#include "protocol.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatServer"));

    // 供演示与自动化测试使用：--port 8888 --auto
    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption portOption(QStringLiteral("port"), QStringLiteral("监听端口"),
                                  QStringLiteral("port"),
                                  QString::number(Protocol::kDefaultPort));
    QCommandLineOption autoOption(QStringLiteral("auto"), QStringLiteral("启动后自动开始监听"));
    parser.addOptions({portOption, autoOption});
    parser.process(app);

    ServerWindow window;
    window.show();
    applyLightTitleBar(&window);

    if (parser.isSet(autoOption)) {
        const quint16 port = static_cast<quint16>(parser.value(portOption).toUInt());
        QTimer::singleShot(300, &window, [&window, port] { window.autoStart(port); });
    }

    return app.exec();
}
