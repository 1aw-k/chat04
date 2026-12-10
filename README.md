# 多用户聊天室

根工程是一个 Qt 5.12 可执行程序。点击 Qt Creator 的绿色运行按钮后，
程序会一次打开 1 个服务器窗口和 3 个客户端窗口：

- 服务器自动监听 TCP `8888` 端口，保存在线用户并转发 JSON 消息。
- 3 个客户端分别预设昵称“陈彤彤1”“陈彤彤2”“陈彤彤3”。
- 每个客户端点击“登录聊天室”后即可加入同一聊天室。

## 运行方法

1. 在 Qt Creator 中打开 `Qt-ctt.pro`。
2. 选择 `Desktop Qt 5.12.11 MinGW 64-bit` 套件。
3. 点击绿色三角形运行，自动出现 1 个服务器和 3 个客户端窗口。
4. 在三个客户端分别点击“登录聊天室”。
5. 客户端输入普通文本会广播给所有成员；输入 `@昵称 内容` 可通过服务器私发消息。

## 线程与通信

`QTcpServer`、`QTcpSocket` 和所有界面对象均属于 GUI 线程。客户端字节到达后，
服务器把完整的一行 JSON 交给 `QThreadPool` 中的 `MessageParser` 解析，再通过
queued signal 把解析结果送回 GUI 线程。socket 写入和界面更新不会跨线程执行。

协议采用“一行一个 JSON 对象”，类型包括 `login`、`login_ok`、`login_error`、
`userlist`、`message`、`system`、`error`、`logout`。

## 联调测试

服务器运行后，可在工程根目录执行：

```powershell
python tests\integration_test.py
```

测试会建立 3 个客户端，覆盖同时在线、广播、私发、异常断开、非法 JSON
以及用户列表同步。
