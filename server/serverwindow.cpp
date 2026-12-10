#include "serverwindow.h"

#include "messageparser.h"

#include <QCloseEvent>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const quint16 ServerPort = 8888;
const char *WindowTitle = "陈彤彤-2023426040105";

QByteArray encodeJson(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}
}

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_threadPool.setMaxThreadCount(4);
    createUi();

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection,
            this, &ServerWindow::acceptPendingConnections);
    connect(m_serverButton, &QPushButton::clicked, this, [this] {
        if (m_server->isListening())
            stopServer();
        else
            startServer();
    });

    QTimer::singleShot(0, this, &ServerWindow::startServer);
}

ServerWindow::~ServerWindow()
{
    m_stopping = true;
    if (m_server)
        m_server->close();
    m_threadPool.clear();
    m_threadPool.waitForDone();

    for (ClientSession *session : m_sessions) {
        if (session->socket)
            session->socket->disconnect(this);
        delete session;
    }
    m_sessions.clear();
}

void ServerWindow::createUi()
{
    setWindowTitle(QString::fromUtf8(WindowTitle));
    resize(800, 600);
    setFixedSize(800, 600);

    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("serverRoot"));
    setCentralWidget(root);

    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(20, 21, 20, 18);
    layout->setSpacing(10);

    m_titleLabel = new QLabel(QStringLiteral("服务器日志"), root);
    m_titleLabel->setObjectName(QStringLiteral("serverTitle"));
    layout->addWidget(m_titleLabel);

    m_logEdit = new QTextEdit(root);
    m_logEdit->setObjectName(QStringLiteral("serverLog"));
    m_logEdit->setReadOnly(true);
    m_logEdit->setAcceptRichText(false);
    m_logEdit->setLineWrapMode(QTextEdit::NoWrap);
    layout->addWidget(m_logEdit, 1);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch(1);
    m_serverButton = new QPushButton(QStringLiteral("启动服务器"), root);
    m_serverButton->setObjectName(QStringLiteral("serverButton"));
    m_serverButton->setFixedSize(110, 29);
    buttonRow->addWidget(m_serverButton);
    layout->addLayout(buttonRow);

    setStyleSheet(QStringLiteral(R"(
        QWidget#serverRoot {
            background: #f7f7f7;
        }
        QLabel#serverTitle {
            color: #222222;
            font-family: "Microsoft YaHei";
            font-size: 14px;
        }
        QTextEdit#serverLog {
            background: #ffffff;
            border: 1px solid #999999;
            font-family: "Consolas", "Microsoft YaHei";
            font-size: 13px;
            padding: 3px;
        }
        QPushButton {
            background: #f7f7f7;
            border: 1px solid #777777;
            padding: 2px 8px;
            font-family: "Microsoft YaHei";
            font-size: 14px;
        }
        QPushButton:hover, QPushButton:focus {
            background: #eaf6f3;
            border-color: #2f87bf;
        }
    )"));
}

void ServerWindow::startServer()
{
    if (m_server->isListening())
        return;

    m_stopping = false;
    if (!m_server->listen(QHostAddress::Any, ServerPort)) {
        updateServerUi();
        QMessageBox::critical(
                    this, QStringLiteral("服务器启动失败"),
                    QStringLiteral("无法监听端口 %1：%2\n请确认端口未被其他程序占用。")
                    .arg(ServerPort)
                    .arg(m_server->errorString()));
        return;
    }

    updateServerUi();
    appendLog(QStringLiteral("服务器已启动，监听端口 %1").arg(ServerPort));
}

void ServerWindow::stopServer()
{
    if (!m_server->isListening())
        return;

    m_stopping = true;
    m_server->close();
    appendLog(QStringLiteral("服务器已停止。"));

    const QList<QTcpSocket *> sockets = m_sessions.keys();
    for (QTcpSocket *socket : sockets) {
        if (socket)
            socket->disconnectFromHost();
    }
    updateServerUi();
}

void ServerWindow::acceptPendingConnections()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        if (!socket)
            continue;

        auto *session = new ClientSession;
        session->id = m_nextSessionId++;
        session->socket = socket;
        m_sessions.insert(socket, session);

        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            ClientSession *client = m_sessions.value(socket, nullptr);
            if (!client)
                return;

            client->buffer.append(socket->readAll());
            if (client->buffer.size() > 1024 * 1024) {
                appendLog(QStringLiteral("客户端发送的数据超过1MB，已断开该连接。"));
                socket->abort();
                return;
            }
            scheduleNextLine(client);
        });
        connect(socket, &QTcpSocket::disconnected,
                this, [this, socket] { handleClientDisconnected(socket); });

        appendLog(QStringLiteral("新的用户连接上了"));
    }
}

void ServerWindow::scheduleNextLine(ClientSession *session)
{
    if (!session || session->parsing || !session->socket)
        return;

    const int newlineIndex = session->buffer.indexOf('\n');
    if (newlineIndex < 0)
        return;

    const QByteArray line = session->buffer.left(newlineIndex).trimmed();
    session->buffer.remove(0, newlineIndex + 1);
    if (line.isEmpty()) {
        scheduleNextLine(session);
        return;
    }
    if (line.size() > 256 * 1024) {
        sendJson(session->socket,
                 QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                             {QStringLiteral("message"),
                              QStringLiteral("单条消息过大。")}},
                 true);
        session->socket->abort();
        return;
    }

    session->parsing = true;
    auto *parser = new MessageParser(session->id, line);
    connect(parser, &MessageParser::parsed, this,
            [this](quint64 sessionId, const QJsonObject &object,
                   const QString &error) {
        processParsedMessage(sessionId, object, error);
    }, Qt::QueuedConnection);
    m_threadPool.start(parser);
}

void ServerWindow::processParsedMessage(quint64 sessionId,
                                        const QJsonObject &object,
                                        const QString &error)
{
    ClientSession *session = nullptr;
    for (ClientSession *candidate : m_sessions) {
        if (candidate->id == sessionId) {
            session = candidate;
            break;
        }
    }
    if (!session)
        return;

    session->parsing = false;
    if (!error.isEmpty()) {
        appendLog(QStringLiteral("JSON parse error: %1").arg(error));
        QJsonObject errorObject{
            {QStringLiteral("type"), QStringLiteral("error")},
            {QStringLiteral("message"), QStringLiteral("服务器无法解析消息。")}
        };
        sendJson(session->socket, errorObject, true);
    } else {
        processMessage(session, object);
    }

    if (m_sessions.value(session->socket, nullptr) == session)
        scheduleNextLine(session);
}

void ServerWindow::processMessage(ClientSession *session,
                                  const QJsonObject &object)
{
    if (!session || !session->socket)
        return;

    appendLog(QStringLiteral("JSON received ")
              + QString::fromUtf8(
                  QJsonDocument(object).toJson(QJsonDocument::Indented)));

    const QString type = object.value(QStringLiteral("type")).toString();
    if (type.isEmpty()) {
        sendJson(session->socket,
                 QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                             {QStringLiteral("message"),
                              QStringLiteral("消息缺少type字段。")}},
                 true);
        return;
    }

    if (type == QStringLiteral("login")) {
        if (session->loggedIn) {
            sendJson(session->socket,
                     QJsonObject{{QStringLiteral("type"),
                                  QStringLiteral("login_error")},
                                 {QStringLiteral("message"),
                                  QStringLiteral("当前连接已经登录。")}},
                     true);
            return;
        }

        const QString username =
                object.value(QStringLiteral("username")).toString().trimmed();
        if (username.isEmpty() || username.size() > 24) {
            sendJson(session->socket,
                     QJsonObject{{QStringLiteral("type"),
                                  QStringLiteral("login_error")},
                                 {QStringLiteral("message"),
                                  QStringLiteral("昵称不能为空且不能超过24个字符。")}},
                     true);
            return;
        }
        if (findSessionByUsername(username)) {
            sendJson(session->socket,
                     QJsonObject{{QStringLiteral("type"),
                                  QStringLiteral("login_error")},
                                 {QStringLiteral("message"),
                                  QStringLiteral("昵称“%1”已在线，请更换昵称。")
                                  .arg(username)}},
                     true);
            return;
        }

        session->username = username;
        session->loggedIn = true;
        appendLog(QStringLiteral("用户 %1 登录成功").arg(username));

        sendJson(session->socket,
                 QJsonObject{{QStringLiteral("type"),
                              QStringLiteral("login_ok")},
                             {QStringLiteral("username"), username}},
                 true);

        broadcastJson(userListObject(), nullptr, true);
        broadcastJson(
                    QJsonObject{{QStringLiteral("type"), QStringLiteral("system")},
                                {QStringLiteral("text"),
                                 QStringLiteral("%1 加入了聊天室").arg(username)}},
                    nullptr, false);
        return;
    }

    if (!session->loggedIn) {
        sendJson(session->socket,
                 QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                             {QStringLiteral("message"),
                              QStringLiteral("请先登录。")}},
                 true);
        return;
    }

    if (type == QStringLiteral("message")) {
        QString text = object.value(QStringLiteral("text")).toString().trimmed();
        if (text.isEmpty())
            return;
        if (text.size() > 2000)
            text = text.left(2000);

        const QString target =
                object.value(QStringLiteral("target")).toString().trimmed();
        QJsonObject messageObject{
            {QStringLiteral("type"), QStringLiteral("message")},
            {QStringLiteral("sender"), session->username},
            {QStringLiteral("text"), text}
        };

        if (!target.isEmpty()) {
            ClientSession *targetSession = findSessionByUsername(target);
            if (!targetSession || !targetSession->loggedIn) {
                sendJson(session->socket,
                         QJsonObject{{QStringLiteral("type"),
                                      QStringLiteral("error")},
                                     {QStringLiteral("message"),
                                      QStringLiteral("用户“%1”不在线。").arg(target)}},
                         true);
                return;
            }

            messageObject.insert(QStringLiteral("private"), true);
            messageObject.insert(QStringLiteral("target"), target);
            sendJson(targetSession->socket, messageObject, true);
            if (targetSession != session)
                sendJson(session->socket, messageObject, true);
            return;
        }

        appendLog(QStringLiteral("broadcast received"));
        broadcastJson(messageObject, nullptr, true);
        return;
    }

    if (type == QStringLiteral("logout")) {
        appendLog(QStringLiteral("用户 %1 主动退出。").arg(session->username));
        session->socket->disconnectFromHost();
        return;
    }

    if (type == QStringLiteral("ping")) {
        sendJson(session->socket,
                 QJsonObject{{QStringLiteral("type"), QStringLiteral("pong")}},
                 true);
        return;
    }

    sendJson(session->socket,
             QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                         {QStringLiteral("message"),
                          QStringLiteral("不支持的消息类型：%1").arg(type)}},
             true);
}

void ServerWindow::handleClientDisconnected(QTcpSocket *socket)
{
    ClientSession *session = m_sessions.take(socket);
    if (!session)
        return;

    const QString username = session->username;
    const bool wasLoggedIn = session->loggedIn;

    socket->deleteLater();
    delete session;

    if (!username.isEmpty())
        appendLog(QStringLiteral("用户 %1 已断开连接。").arg(username));
    else
        appendLog(QStringLiteral("未登录客户端已断开连接。"));

    if (wasLoggedIn && !m_stopping) {
        broadcastJson(
                    QJsonObject{{QStringLiteral("type"), QStringLiteral("system")},
                                {QStringLiteral("text"),
                                 QStringLiteral("%1 离开了聊天室").arg(username)}},
                    nullptr, false);
        broadcastJson(userListObject(), nullptr, true);
    }
}

void ServerWindow::broadcastJson(const QJsonObject &object,
                                 QTcpSocket *except,
                                 bool logSends)
{
    const QByteArray payload = encodeJson(object);
    for (ClientSession *session : m_sessions) {
        if (!session || !session->loggedIn || session->socket == except)
            continue;
        if (session->socket->state() != QAbstractSocket::ConnectedState)
            continue;

        if (logSends) {
            appendLog(QStringLiteral("Sending to %1 - %2")
                      .arg(session->username,
                           QString::fromUtf8(payload).trimmed()));
        }
        session->socket->write(payload);
    }
}

void ServerWindow::sendJson(QTcpSocket *socket, const QJsonObject &object,
                            bool logSend)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState)
        return;

    const QByteArray payload = encodeJson(object);
    if (logSend) {
        appendLog(QStringLiteral("Sending to %1 - %2")
                  .arg(usernameForSocket(socket).isEmpty()
                       ? QStringLiteral("new client")
                       : usernameForSocket(socket),
                       QString::fromUtf8(payload).trimmed()));
    }
    socket->write(payload);
}

QJsonObject ServerWindow::userListObject() const
{
    QStringList users;
    for (ClientSession *session : m_sessions) {
        if (session && session->loggedIn && !session->username.isEmpty())
            users.append(session->username);
    }
    users.sort(Qt::CaseInsensitive);

    QJsonArray userArray;
    for (const QString &user : users)
        userArray.append(user);

    return QJsonObject{
        {QStringLiteral("type"), QStringLiteral("userlist")},
        {QStringLiteral("userlist"), userArray}
    };
}

QString ServerWindow::usernameForSocket(QTcpSocket *socket) const
{
    ClientSession *session = m_sessions.value(socket, nullptr);
    return session ? session->username : QString();
}

ClientSession *ServerWindow::findSessionByUsername(
        const QString &username) const
{
    for (ClientSession *session : m_sessions) {
        if (session && session->loggedIn
                && session->username.compare(username, Qt::CaseInsensitive) == 0) {
            return session;
        }
    }
    return nullptr;
}

void ServerWindow::appendLog(const QString &text)
{
    m_logEdit->append(text);
    QTextCursor cursor = m_logEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_logEdit->setTextCursor(cursor);
}

void ServerWindow::updateServerUi()
{
    const bool running = m_server->isListening();
    m_serverButton->setText(running ? QStringLiteral("停止服务器")
                                    : QStringLiteral("启动服务器"));
    m_titleLabel->setText(
                running
                ? QStringLiteral("服务器日志（运行中，端口 %1）").arg(ServerPort)
                : QStringLiteral("服务器日志（未启动）"));
}

void ServerWindow::closeEvent(QCloseEvent *event)
{
    m_stopping = true;
    stopServer();
    m_threadPool.clear();
    m_threadPool.waitForDone();
    event->accept();
}
