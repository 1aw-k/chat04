#include "clientwindow.h"

#include <QAbstractSocket>
#include <QCloseEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTextCursor>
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

ClientWindow::ClientWindow(const QString &initialNickname, QWidget *parent)
    : QMainWindow(parent)
{
    createUi();
    m_nicknameEdit->setText(initialNickname);

    m_socket = new QTcpSocket(this);
    m_connectTimer = new QTimer(this);
    m_connectTimer->setSingleShot(true);
    m_connectTimer->setInterval(5000);

    connect(m_loginButton, &QPushButton::clicked,
            this, &ClientWindow::onLoginClicked);
    connect(m_sendButton, &QPushButton::clicked,
            this, &ClientWindow::onSendClicked);
    connect(m_messageEdit, &QLineEdit::returnPressed,
            this, &ClientWindow::onSendClicked);
    connect(m_leaveButton, &QPushButton::clicked,
            this, &ClientWindow::onLeaveChatClicked);
    connect(m_socket, &QTcpSocket::connected,
            this, &ClientWindow::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &ClientWindow::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::readyRead,
            this, &ClientWindow::readServerData);
    connect(m_socket,
            QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error),
            this, &ClientWindow::onSocketError);
    connect(m_connectTimer, &QTimer::timeout,
            this, &ClientWindow::onLoginTimeout);
}

ClientWindow::~ClientWindow() = default;

void ClientWindow::createUi()
{
    setWindowTitle(QString::fromUtf8(WindowTitle));
    resize(800, 600);
    setFixedSize(800, 600);

    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("root"));
    setCentralWidget(root);

    auto *mainLayout = new QVBoxLayout(root);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    auto *banner = new QLabel(QString::fromUtf8(WindowTitle), root);
    banner->setObjectName(QStringLiteral("banner"));
    banner->setFixedHeight(45);
    banner->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    mainLayout->addWidget(banner);

    m_pages = new QStackedWidget(root);
    mainLayout->addWidget(m_pages, 1);

    m_loginPage = new QWidget(m_pages);
    auto *loginPageLayout = new QVBoxLayout(m_loginPage);
    loginPageLayout->setContentsMargins(20, 20, 20, 20);
    loginPageLayout->addStretch(1);

    auto *loginRow = new QHBoxLayout;
    loginRow->addStretch(1);
    auto *loginCard = new QFrame(m_loginPage);
    loginCard->setObjectName(QStringLiteral("loginCard"));
    loginCard->setFixedSize(320, 170);
    loginRow->addWidget(loginCard);
    loginRow->addStretch(1);
    loginPageLayout->addLayout(loginRow);
    loginPageLayout->addStretch(1);

    auto *loginLayout = new QVBoxLayout(loginCard);
    loginLayout->setContentsMargins(24, 22, 24, 20);
    loginLayout->setSpacing(10);

    m_serverAddressEdit = new QLineEdit(QStringLiteral("127.0.0.1"), loginCard);
    m_serverAddressEdit->setClearButtonEnabled(false);
    m_serverAddressEdit->setMinimumHeight(25);
    m_nicknameEdit = new QLineEdit(loginCard);
    m_nicknameEdit->setPlaceholderText(QStringLiteral("请输入昵称"));
    m_nicknameEdit->setMinimumHeight(25);

    auto addField = [loginCard, loginLayout](const QString &labelText,
                                             QLineEdit *field) {
        auto *row = new QHBoxLayout;
        auto *label = new QLabel(labelText, loginCard);
        label->setFixedWidth(100);
        row->addWidget(label);
        row->addWidget(field, 1);
        loginLayout->addLayout(row);
    };

    addField(QStringLiteral("服务器IP地址："), m_serverAddressEdit);
    addField(QStringLiteral("昵称："), m_nicknameEdit);

    m_loginButton = new QPushButton(QStringLiteral("登录聊天室"), loginCard);
    m_loginButton->setObjectName(QStringLiteral("loginButton"));
    m_loginButton->setFixedSize(110, 29);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_loginButton);
    buttonRow->addStretch(1);
    loginLayout->addSpacing(1);
    loginLayout->addLayout(buttonRow);

    m_chatPage = new QWidget(m_pages);
    auto *chatPageLayout = new QHBoxLayout(m_chatPage);
    chatPageLayout->setContentsMargins(18, 22, 18, 17);
    chatPageLayout->setSpacing(8);

    auto *leftLayout = new QVBoxLayout;
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);

    m_chatDisplay = new QTextEdit(m_chatPage);
    m_chatDisplay->setObjectName(QStringLiteral("chatDisplay"));
    m_chatDisplay->setReadOnly(true);
    m_chatDisplay->setAcceptRichText(false);
    leftLayout->addWidget(m_chatDisplay, 1);

    auto *messageRow = new QHBoxLayout;
    messageRow->setContentsMargins(0, 0, 0, 0);
    messageRow->setSpacing(14);
    m_messageEdit = new QLineEdit(m_chatPage);
    m_messageEdit->setObjectName(QStringLiteral("messageEdit"));
    m_messageEdit->setMinimumHeight(29);
    m_sendButton = new QPushButton(QStringLiteral("发送"), m_chatPage);
    m_sendButton->setObjectName(QStringLiteral("sendButton"));
    m_sendButton->setFixedSize(60, 29);
    messageRow->addWidget(m_messageEdit, 1);
    messageRow->addWidget(m_sendButton);
    leftLayout->addLayout(messageRow);

    auto *rightLayout = new QVBoxLayout;
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);
    m_userList = new QListWidget(m_chatPage);
    m_userList->setObjectName(QStringLiteral("userList"));
    m_userList->setFocusPolicy(Qt::NoFocus);
    m_leaveButton = new QPushButton(QStringLiteral("退出"), m_chatPage);
    m_leaveButton->setObjectName(QStringLiteral("leaveButton"));
    m_leaveButton->setFixedHeight(29);
    rightLayout->addWidget(m_userList, 1);
    rightLayout->addWidget(m_leaveButton);

    chatPageLayout->addLayout(leftLayout, 1);
    chatPageLayout->addLayout(rightLayout);
    chatPageLayout->setStretch(1, 0);
    m_userList->setFixedWidth(100);

    m_pages->addWidget(m_loginPage);
    m_pages->addWidget(m_chatPage);
    m_pages->setCurrentWidget(m_loginPage);

    setStyleSheet(QStringLiteral(R"(
        QMainWindow, QWidget#root {
            background: #f7f7f7;
        }
        QLabel#banner {
            background: #00a58d;
            color: #ffffff;
            font-family: "Microsoft YaHei";
            font-size: 27px;
            padding-left: 15px;
        }
        QFrame#loginCard {
            background: #ffffff;
            border: 2px solid #999999;
            border-radius: 30px;
        }
        QFrame#loginCard QLabel {
            font-family: "Microsoft YaHei";
            font-size: 14px;
            color: #222222;
        }
        QLineEdit {
            background: #ffffff;
            border: 1px solid #777777;
            padding: 2px 4px;
            font-family: "Microsoft YaHei";
            font-size: 14px;
        }
        QLineEdit:focus {
            border: 1px solid #2f87bf;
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
        QTextEdit#chatDisplay {
            background: #ffffff;
            border: 1px solid #6d9db4;
            font-family: "Consolas", "Microsoft YaHei";
            font-size: 13px;
            padding: 1px;
        }
        QListWidget#userList {
            background: #ffffff;
            border: 1px solid #777777;
            font-family: "Consolas", "Microsoft YaHei";
            font-size: 13px;
            outline: none;
            padding: 1px;
        }
        QListWidget#userList::item {
            min-height: 19px;
        }
    )"));

    m_nicknameEdit->setFocus();
}

void ClientWindow::connectToServer()
{
    const QString address = m_serverAddressEdit->text().trimmed();
    const QString nickname = m_nicknameEdit->text().trimmed();

    if (address.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("登录提示"),
                             QStringLiteral("请输入服务器IP地址。"));
        m_serverAddressEdit->setFocus();
        return;
    }
    if (nickname.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("登录提示"),
                             QStringLiteral("请输入昵称。"));
        m_nicknameEdit->setFocus();
        return;
    }
    if (nickname.size() > 24) {
        QMessageBox::warning(this, QStringLiteral("登录提示"),
                             QStringLiteral("昵称不能超过24个字符。"));
        m_nicknameEdit->setFocus();
        return;
    }
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();

    m_pendingNickname = nickname;
    m_receiveBuffer.clear();
    setLoginBusy(true);
    m_connectTimer->start();
    m_socket->connectToHost(address, ServerPort);
}

void ClientWindow::sendJson(const QJsonObject &object)
{
    if (m_socket->state() == QAbstractSocket::ConnectedState)
        m_socket->write(encodeJson(object));
}

void ClientWindow::readServerData()
{
    m_receiveBuffer.append(m_socket->readAll());
    if (m_receiveBuffer.size() > 1024 * 1024) {
        QMessageBox::warning(this, QStringLiteral("连接异常"),
                             QStringLiteral("服务器返回的数据过大，连接已关闭。"));
        m_socket->abort();
        return;
    }

    int newlineIndex = m_receiveBuffer.indexOf('\n');
    while (newlineIndex >= 0) {
        const QByteArray line = m_receiveBuffer.left(newlineIndex).trimmed();
        m_receiveBuffer.remove(0, newlineIndex + 1);

        if (!line.isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument document =
                    QJsonDocument::fromJson(line, &parseError);
            if (parseError.error == QJsonParseError::NoError
                    && document.isObject()) {
                processServerMessage(document.object());
            }
        }

        newlineIndex = m_receiveBuffer.indexOf('\n');
    }
}

void ClientWindow::processServerMessage(const QJsonObject &object)
{
    const QString type = object.value(QStringLiteral("type")).toString();

    if (type == QStringLiteral("login_ok")) {
        m_connectTimer->stop();
        m_loggedIn = true;
        m_username = object.value(QStringLiteral("username"))
                .toString(m_pendingNickname);
        showChatPage();
        return;
    }

    if (type == QStringLiteral("login_error")
            || type == QStringLiteral("error")) {
        const QString message = object.value(QStringLiteral("message"))
                .toString(QStringLiteral("服务器拒绝了请求。"));
        m_connectTimer->stop();
        abortWithoutDisconnectNotice();
        showLoginPage();
        QMessageBox::warning(this, QStringLiteral("登录失败"), message);
        return;
    }

    if (type == QStringLiteral("userlist")) {
        QStringList users;
        const QJsonArray array = object.value(QStringLiteral("userlist")).toArray();
        for (const QJsonValue &value : array) {
            const QString user = value.toString().trimmed();
            if (!user.isEmpty())
                users.append(user);
        }
        updateUserList(users);
        return;
    }

    if (type == QStringLiteral("message")) {
        const QString sender = object.value(QStringLiteral("sender")).toString();
        const QString text = object.value(QStringLiteral("text")).toString();
        if (object.value(QStringLiteral("private")).toBool()) {
            const QString target =
                    object.value(QStringLiteral("target")).toString();
            appendChatLine(QStringLiteral("[私聊] %1 -> %2：%3")
                           .arg(sender, target, text));
        } else {
            appendChatLine(QStringLiteral("%1 ： %2").arg(sender, text));
        }
        return;
    }

    if (type == QStringLiteral("system")) {
        const QString text = object.value(QStringLiteral("text")).toString();
        if (!text.isEmpty())
            appendChatLine(QStringLiteral("[系统] %1").arg(text));
    }
}

void ClientWindow::updateUserList(const QStringList &users)
{
    m_userList->clear();
    for (const QString &user : users) {
        const QString displayName =
                user == m_username ? user + QStringLiteral("*") : user;
        m_userList->addItem(displayName);
    }
}

void ClientWindow::showChatPage()
{
    m_pages->setCurrentWidget(m_chatPage);
    m_messageEdit->clear();
    m_messageEdit->setEnabled(true);
    m_sendButton->setEnabled(true);
    m_messageEdit->setFocus();
}

void ClientWindow::showLoginPage(const QString &message)
{
    m_connectTimer->stop();
    m_loggedIn = false;
    m_username.clear();
    m_pendingNickname.clear();
    m_receiveBuffer.clear();
    m_userList->clear();
    m_chatDisplay->clear();
    m_messageEdit->clear();
    m_pages->setCurrentWidget(m_loginPage);
    setLoginBusy(false);

    if (!message.isEmpty())
        QMessageBox::information(this, QStringLiteral("聊天室"), message);

    m_nicknameEdit->setFocus();
}

void ClientWindow::appendChatLine(const QString &text)
{
    m_chatDisplay->append(text);
    QTextCursor cursor = m_chatDisplay->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_chatDisplay->setTextCursor(cursor);
}

void ClientWindow::setLoginBusy(bool busy)
{
    m_loginButton->setEnabled(!busy);
    m_loginButton->setText(busy ? QStringLiteral("连接中...")
                                : QStringLiteral("登录聊天室"));
    m_serverAddressEdit->setEnabled(!busy);
    m_nicknameEdit->setEnabled(!busy);
}

void ClientWindow::abortWithoutDisconnectNotice()
{
    m_suppressDisconnectNotice = true;
    m_socket->abort();
    QTimer::singleShot(0, this, [this] {
        m_suppressDisconnectNotice = false;
    });
}

void ClientWindow::onSocketConnected()
{
    QJsonObject loginObject;
    loginObject.insert(QStringLiteral("type"), QStringLiteral("login"));
    loginObject.insert(QStringLiteral("username"), m_pendingNickname);
    sendJson(loginObject);
}

void ClientWindow::onSocketDisconnected()
{
    if (m_closing || m_suppressDisconnectNotice)
        return;

    const bool wasActive = m_loggedIn
            || m_socket->state() != QAbstractSocket::UnconnectedState
            || m_connectTimer->isActive();
    if (!wasActive)
        return;

    showLoginPage();
    if (!m_closing) {
        QMessageBox::warning(this, QStringLiteral("连接断开"),
                             QStringLiteral("与服务器的连接已断开，请重新登录。"));
    }
}

void ClientWindow::onSocketError()
{
    if (m_closing || m_suppressDisconnectNotice)
        return;

    const QString errorText = m_socket->errorString();
    m_connectTimer->stop();
    abortWithoutDisconnectNotice();
    if (m_loggedIn) {
        showLoginPage();
        QMessageBox::warning(this, QStringLiteral("连接异常"),
                             QStringLiteral("网络连接发生错误：%1").arg(errorText));
    } else {
        setLoginBusy(false);
        QMessageBox::warning(this, QStringLiteral("连接失败"),
                             QStringLiteral("无法连接服务器：%1").arg(errorText));
    }
}

void ClientWindow::onLoginClicked()
{
    connectToServer();
}

void ClientWindow::onSendClicked()
{
    if (!m_loggedIn
            || m_socket->state() != QAbstractSocket::ConnectedState) {
        QMessageBox::warning(this, QStringLiteral("发送失败"),
                             QStringLiteral("当前未连接服务器。"));
        return;
    }

    const QString text = m_messageEdit->text().trimmed();
    if (text.isEmpty())
        return;
    if (text.size() > 2000) {
        QMessageBox::warning(this, QStringLiteral("发送失败"),
                             QStringLiteral("单条消息不能超过2000个字符。"));
        return;
    }

    QJsonObject messageObject;
    messageObject.insert(QStringLiteral("type"), QStringLiteral("message"));
    messageObject.insert(QStringLiteral("text"), text);

    if (text.startsWith(QLatin1Char('@'))) {
        const int spaceIndex = text.indexOf(QLatin1Char(' '));
        if (spaceIndex > 1) {
            const QString target = text.mid(1, spaceIndex - 1);
            const QString privateText = text.mid(spaceIndex + 1).trimmed();
            if (!target.isEmpty() && !privateText.isEmpty()) {
                messageObject.insert(QStringLiteral("target"), target);
                messageObject.insert(QStringLiteral("text"), privateText);
            }
        }
    }

    sendJson(messageObject);
    m_messageEdit->clear();
    m_messageEdit->setFocus();
}

void ClientWindow::onLeaveChatClicked()
{
    m_connectTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        QJsonObject logoutObject;
        logoutObject.insert(QStringLiteral("type"), QStringLiteral("logout"));
        sendJson(logoutObject);
        m_socket->disconnectFromHost();
    }
    showLoginPage(QStringLiteral("已退出聊天室。"));
}

void ClientWindow::onLoginTimeout()
{
    if (m_loggedIn)
        return;

    abortWithoutDisconnectNotice();
    setLoginBusy(false);
    QMessageBox::warning(this, QStringLiteral("连接超时"),
                         QStringLiteral("连接服务器超时，请检查IP地址和服务器状态。"));
}

void ClientWindow::closeEvent(QCloseEvent *event)
{
    m_closing = true;
    m_connectTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->disconnectFromHost();
    event->accept();
}
