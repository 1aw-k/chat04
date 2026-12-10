#ifndef MESSAGEPARSER_H
#define MESSAGEPARSER_H

#include <QJsonObject>
#include <QObject>
#include <QRunnable>

class MessageParser : public QObject, public QRunnable
{
    Q_OBJECT

public:
    MessageParser(quint64 sessionId, const QByteArray &payload);
    void run() override;

signals:
    void parsed(quint64 sessionId, const QJsonObject &object,
                const QString &error);

private:
    quint64 m_sessionId;
    QByteArray m_payload;
};

#endif // MESSAGEPARSER_H
