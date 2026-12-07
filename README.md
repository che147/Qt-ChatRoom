# Qt-ChatRoom

Qt 应用程序开发课程实验四：基于多线程/网络编程的多用户聊天室。

采用客户机服务器（C/S）模型，服务器用 `QTcpServer` 监听，客户端用 `QTcpSocket` 连接，
双方以一行一条紧凑 JSON 的方式收发消息，支持群聊广播、点对点私聊、在线用户列表实时同步、
客户端异常退出与服务器关闭的提示。

作者：翁丞贤 2023415100130（24 软件工程 4 班）

## 目录结构

```
QtChatRoom.pro          subdirs 总工程
common/
  protocol.h            两端共用的协议常量与编码函数
  lighttitlebar.h       浅色标题栏（本机 Windows 深色模式适配）
server/
  server.pro
  main.cpp              入口，支持 --port / --auto
  chatserver.h/.cpp     QTcpServer 子类：连接管理、协议解析、广播与私聊
  serverwindow.h/.cpp   服务器界面：启停、在线用户、服务器日志
client/
  client.pro
  main.cpp              入口，支持 --host / --port / --nick / --auto
  clientcore.h/.cpp     QTcpSocket 封装：连接、收发、事件转发
  loginwindow.h/.cpp    登录窗口：地址、端口、昵称
  chatwindow.h/.cpp     聊天窗口：消息区、在线列表、私聊、发送与退出
```

## 协议

每条消息为一行紧凑 JSON，以 `\n` 结尾，解决 TCP 粘包/半包问题。

客户端 → 服务器：

| type | 字段 | 说明 |
|---|---|---|
| login | userName | 登录，昵称不允许重复，最长 16 字符 |
| message | text | 群聊广播 |
| private | target, text | 私聊，由服务器中转 |
| leave | 无 | 主动退出 |

服务器 → 客户端：

| type | 字段 | 说明 |
|---|---|---|
| loginok | userName, userList | 登录成功，带回当前在线名单 |
| loginerr | reason | 昵称为空/超长/被占用 |
| userlist | userList | 在线名单变化 |
| system | text, time | 加入、离开、服务器关闭等系统提示 |
| message | sender, text, time | 广播消息（发给所有在线客户端，含发送者） |
| private | sender, target, text, time, echo | 私聊，echo=true 表示回显给发送者 |
| privatefail | target, reason | 私聊失败（对方不在线等） |

## 构建

用 Qt 6 + MinGW 构建，命令行方式：

```bat
set PATH=D:\donwload\Qt\6.11.2\mingw_64\bin;D:\donwload\Qt\Tools\mingw1310_64\bin;%PATH%
cd QtChatRoom
mkdir build && cd build
qmake ..\QtChatRoom.pro CONFIG+=release
mingw32-make -j8
```

产物：`build\server\release\ChatServer.exe`、`build\client\release\ChatClient.exe`。
也可以直接用 Qt Creator 打开 `QtChatRoom.pro` 后整体构建。

## 运行

先启动服务器，再启动若干客户端（同机可以开多个）：

```bat
ChatServer.exe --auto --port 8888
ChatClient.exe --auto --nick 张三 --host 127.0.0.1 --port 8888
ChatClient.exe --auto --nick 李四 --host 127.0.0.1 --port 8888
ChatClient.exe --auto --nick 王五 --host 127.0.0.1 --port 8888
```

不带 `--auto` 时是手工操作：服务器点“启动服务器”，客户端填地址端口昵称后点“登录聊天室”。

快捷键：服务器 `Ctrl+R` 启停监听，聊天窗口 `Ctrl+Q` 退出聊天室。

服务器默认绑定 `127.0.0.1`，避免本机演示时触发防火墙拦截；需要让局域网内其他机器连接时，
把 `ChatServer::startListen(port, true)` 的第二个参数传 true 即可绑定所有网卡。

## 已完成的测试场景

1. 三个客户端同时在线，广播消息三个窗口同时收到；
2. 张三连续快速发送 5 条消息，服务端日志 5 条、各客户端 5 条，不丢不重；
3. 李四双击在线列表里的王五进入私聊，消息只有王五收到，李四侧有回显；
4. 王五主动退出，服务端日志记“主动退出”，其余客户端用户列表立即变为 2 人；
5. 直接结束李四进程模拟异常断开，服务端记“连接中断”，不崩溃，列表变为 1 人；
6. 服务器停止后客户端提示“服务器已关闭，连接将断开”并置灰输入框，重启后客户端可重新登录；
7. 端口填错（9999）时登录窗口提示“无法连接服务器：Connection refused”；
8. 用已存在的昵称重复登录时提示“登录失败：昵称已占用”。

服务器运行日志会同时写入 `ChatServer.exe` 同目录下的 `chat_server.log`，方便核对。
