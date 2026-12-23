#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

class MessageManager
{
public:
    bool sendMessage(const QString &senderId,
                     const QString &receiverId,
                     const QString &content,
                     const QString &clientId,
                     int *messageId,
                     QString *error);
    bool deleteMessage(const QString &userId, int messageId, QString *error);
    bool deleteConversation(const QString &userId, const QString &peerId,
                            int throughId, QString *error);

    QVariantList conversations(const QString &userId) const;
    QVariantList messages(const QString &userId,
                          const QString &peerId,
                          int afterId = 0) const;
    int markRead(const QString &userId, const QString &peerId);
    int unreadCount(const QString &userId) const;
    QVariantMap peerInfo(const QString &viewerId, const QString &peerId) const;

    bool setContext(const QString &userA, const QString &userB, int productId);
    QVariantMap conversationContext(const QString &userId, const QString &peerId) const;
};
