#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QJsonObject>
#include <QHash>
#include <QMainWindow>
#include <QThreadPool>

class QLabel;
class QPushButton;
class QTcpServer;
class QTcpSocket;
class QTextEdit;

struct ClientSession
{
    quint64 id = 0;
    QTcpSocket *socket = nullptr;
    QString username;
    QByteArray buffer;
    bool loggedIn = false;
    bool parsing = false;
};

class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createUi();
    void startServer();
    void stopServer();
    void acceptPendingConnections();
    void scheduleNextLine(ClientSession *session);
    void processMessage(ClientSession *session, const QJsonObject &object);
    void processParsedMessage(quint64 sessionId, const QJsonObject &object,
                              const QString &error);
    void handleClientDisconnected(QTcpSocket *socket);
    void broadcastJson(const QJsonObject &object,
                       QTcpSocket *except = nullptr,
                       bool logSends = true);
    void sendJson(QTcpSocket *socket, const QJsonObject &object,
                  bool logSend = false);
    QJsonObject userListObject() const;
    QString usernameForSocket(QTcpSocket *socket) const;
    ClientSession *findSessionByUsername(const QString &username) const;
    void appendLog(const QString &text);
    void updateServerUi();

    QLabel *m_titleLabel = nullptr;
    QTextEdit *m_logEdit = nullptr;
    QPushButton *m_serverButton = nullptr;
    QTcpServer *m_server = nullptr;
    QThreadPool m_threadPool;
    QHash<QTcpSocket *, ClientSession *> m_sessions;
    quint64 m_nextSessionId = 1;
    bool m_stopping = false;
};

#endif // SERVERWINDOW_H
