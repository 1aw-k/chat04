#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>

class QJsonObject;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTcpSocket;
class QTextEdit;
class QTimer;

class ClientWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientWindow(const QString &initialNickname = QString(),
                          QWidget *parent = nullptr);
    ~ClientWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createUi();
    void connectToServer();
    void sendJson(const QJsonObject &object);
    void readServerData();
    void processServerMessage(const QJsonObject &object);
    void updateUserList(const QStringList &users);
    void showChatPage();
    void showLoginPage(const QString &message = QString());
    void appendChatLine(const QString &text);
    void setLoginBusy(bool busy);
    void abortWithoutDisconnectNotice();

    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError();
    void onLoginClicked();
    void onSendClicked();
    void onLeaveChatClicked();
    void onLoginTimeout();

    QStackedWidget *m_pages = nullptr;
    QWidget *m_loginPage = nullptr;
    QWidget *m_chatPage = nullptr;
    QLineEdit *m_serverAddressEdit = nullptr;
    QLineEdit *m_nicknameEdit = nullptr;
    QPushButton *m_loginButton = nullptr;
    QTextEdit *m_chatDisplay = nullptr;
    QListWidget *m_userList = nullptr;
    QLineEdit *m_messageEdit = nullptr;
    QPushButton *m_sendButton = nullptr;
    QPushButton *m_leaveButton = nullptr;

    QTcpSocket *m_socket = nullptr;
    QTimer *m_connectTimer = nullptr;
    QByteArray m_receiveBuffer;
    QString m_pendingNickname;
    QString m_username;
    bool m_loggedIn = false;
    bool m_closing = false;
    bool m_suppressDisconnectNotice = false;
};

#endif // CLIENTWINDOW_H
