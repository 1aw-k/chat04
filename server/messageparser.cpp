#include "messageparser.h"

#include <QJsonDocument>
#include <QJsonParseError>

MessageParser::MessageParser(quint64 sessionId, const QByteArray &payload)
    : m_sessionId(sessionId)
    , m_payload(payload)
{
    setAutoDelete(true);
}

void MessageParser::run()
{
    QJsonParseError parseError;
    const QJsonDocument document =
            QJsonDocument::fromJson(m_payload, &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        emit parsed(m_sessionId, QJsonObject(),
                    QStringLiteral("JSON格式错误：%1").arg(parseError.errorString()));
        return;
    }
    if (!document.isObject()) {
        emit parsed(m_sessionId, QJsonObject(),
                    QStringLiteral("JSON根节点必须是对象。"));
        return;
    }

    emit parsed(m_sessionId, document.object(), QString());
}
