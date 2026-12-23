#pragma once

#include "adminmanager.h"
#include "authmanager.h"
#include "messagemanager.h"
#include "ordermanager.h"
#include "productmanager.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class AppBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY sessionChanged)
    Q_PROPERTY(QVariantMap currentUser READ currentUser NOTIFY userChanged)
    Q_PROPERTY(bool isAdmin READ isAdmin NOTIFY sessionChanged)
    Q_PROPERTY(QVariantList homeProducts READ homeProducts NOTIFY homeProductsChanged)
    Q_PROPERTY(int homeTotal READ homeTotal NOTIFY homeProductsChanged)
    Q_PROPERTY(int homePage READ homePage NOTIFY homeProductsChanged)
    Q_PROPERTY(int homePageCount READ homePageCount NOTIFY homeProductsChanged)
    Q_PROPERTY(QVariantList myProducts READ myProducts NOTIFY myProductsChanged)
    Q_PROPERTY(QVariantList myOrders READ myOrders NOTIFY myOrdersChanged)
    Q_PROPERTY(QVariantList pendingProducts READ pendingProducts NOTIFY adminDataChanged)
    Q_PROPERTY(QVariantList passwordResets READ passwordResets NOTIFY adminDataChanged)
    Q_PROPERTY(QVariantList allUsers READ allUsers NOTIFY adminDataChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)
    Q_PROPERTY(QStringList categories READ categories CONSTANT)
    Q_PROPERTY(QStringList sortOptions READ sortOptions CONSTANT)
    Q_PROPERTY(bool remoteMode READ remoteMode NOTIFY remoteModeChanged)
    Q_PROPERTY(QString serverAddress READ serverAddress NOTIFY remoteModeChanged)
    Q_PROPERTY(QVariantList conversations READ conversations NOTIFY conversationsChanged)
    Q_PROPERTY(int unreadMessageCount READ unreadMessageCount NOTIFY conversationsChanged)
    Q_PROPERTY(QVariantList activeMessages READ activeMessages NOTIFY activeMessagesChanged)
    Q_PROPERTY(QVariantMap activePeer READ activePeer NOTIFY activeConversationChanged)
    Q_PROPERTY(QString activePeerId READ activePeerId NOTIFY activeConversationChanged)
    Q_PROPERTY(QVariantMap activeContext READ activeContext NOTIFY activeContextChanged)

public:
    explicit AppBackend(QObject *parent = nullptr);

    bool loggedIn() const;
    QVariantMap currentUser() const;
    bool isAdmin() const;
    QVariantList homeProducts() const;
    int homeTotal() const;
    int homePage() const;
    int homePageCount() const;
    QVariantList myProducts() const;
    QVariantList myOrders() const;
    QVariantList pendingProducts() const;
    QVariantList passwordResets() const;
    QVariantList allUsers() const;
    QVariantMap stats() const;
    QStringList categories() const;
    QStringList sortOptions() const;
    bool remoteMode() const;
    QString serverAddress() const;
    QVariantList conversations() const;
    int unreadMessageCount() const;
    QVariantList activeMessages() const;
    QVariantMap activePeer() const;
    QString activePeerId() const;
    QVariantMap activeContext() const;

    bool setRemoteServer(const QString &serverAddress);
    Q_INVOKABLE QVariantMap testServerConnection(const QString &serverAddress);
    Q_INVOKABLE QVariantMap discoverServers();
    Q_INVOKABLE bool connectToServer(const QString &serverAddress);
    Q_INVOKABLE bool useLocalMode();

    Q_INVOKABLE bool login(const QString &studentId, const QString &password);
    Q_INVOKABLE bool registerUser(const QString &studentId,
                                  const QString &name,
                                  const QString &password,
                                  const QString &confirmPassword,
                                  const QString &contact);
    Q_INVOKABLE void logout();
    Q_INVOKABLE QVariantMap requestPasswordReset(const QString &studentId, const QString &name,
                                                const QString &contact);
    Q_INVOKABLE QVariantMap passwordResetStatus(const QString &studentId, const QString &ticket);
    Q_INVOKABLE QVariantMap resetPassword(const QString &studentId, const QString &ticket,
                                         const QString &newPassword, const QString &confirmPassword);
    Q_INVOKABLE void reviewPasswordReset(int requestId, bool approve);

    Q_INVOKABLE void searchHome(const QString &keyword,
                                int categoryIndex,
                                int sortIndex,
                                int page);
    Q_INVOKABLE void refreshHome();
    Q_INVOKABLE QVariantMap productDetail(int productId);

    Q_INVOKABLE bool publishProduct(const QString &title,
                                    const QString &priceText,
                                    const QString &category,
                                    const QString &description,
                                    const QString &imagePath);
    Q_INVOKABLE bool updateProduct(int productId,
                                   const QString &title,
                                   const QString &priceText,
                                   const QString &category,
                                   const QString &description,
                                   const QString &imagePath);
    Q_INVOKABLE bool deleteProduct(int productId);
    Q_INVOKABLE bool setProductOffline(int productId);
    Q_INVOKABLE bool resubmitProduct(int productId);
    Q_INVOKABLE void refreshMyProducts();

    Q_INVOKABLE bool createOrder(int productId);
    Q_INVOKABLE void refreshMyOrders();
    Q_INVOKABLE bool completeOrder(int orderId);
    Q_INVOKABLE bool cancelOrder(int orderId);
    Q_INVOKABLE bool deleteOrder(int orderId);

    Q_INVOKABLE void refreshAdmin();
    Q_INVOKABLE void searchAdminUsers(const QString &keyword);
    Q_INVOKABLE bool approveProduct(int productId);
    Q_INVOKABLE bool rejectProduct(int productId, const QString &reason);
    Q_INVOKABLE bool setUserBanned(const QString &studentId, bool banned);
    Q_INVOKABLE void refreshStats();

    Q_INVOKABLE bool updateProfile(const QString &name, const QString &contact);
    Q_INVOKABLE bool changePassword(const QString &oldPassword,
                                    const QString &newPassword,
                                    const QString &confirmPassword);

    Q_INVOKABLE void refreshConversations();
    Q_INVOKABLE bool openConversation(const QString &peerId, int productId);
    Q_INVOKABLE void closeConversation();
    Q_INVOKABLE bool sendMessage(const QString &recipientId, const QString &content);
    Q_INVOKABLE bool deleteMessage(int messageId);
    Q_INVOKABLE bool deleteConversation(const QString &peerId, int throughId);

signals:
    void sessionChanged();
    void userChanged();
    void homeProductsChanged();
    void myProductsChanged();
    void myOrdersChanged();
    void adminDataChanged();
    void statsChanged();
    void message(bool success, const QString &text);
    void remoteModeChanged();
    void conversationsChanged();
    void activeMessagesChanged();
    void activeConversationChanged();
    void activeContextChanged();

private:
    bool parsePrice(const QString &text, double *price, QString *error) const;
    void reloadHome();
    void reloadMyProducts();
    void reloadMyOrders();
    void reloadAdmin();
    void reloadStats();
    void refreshCurrentUser();
    bool requireLogin(QString *error) const;
    bool requireStudent(QString *error) const;
    bool requireAdmin(QString *error) const;
    void notifyProductMutation();
    void clearSession();
    QVariantMap rpcCall(const QString &action,
                        const QVariantMap &params,
                        bool *ok,
                        QString *message,
                        bool *authExpired = nullptr,
                        int timeoutMs = -1,
                        bool allowRetry = true);
    bool remoteMutation(const QString &action, const QVariantMap &params);
    bool runRemoteMutation(const QString &action, const QVariantMap &params, QString *messageText);
    QVariantMap recoveryRpc(const QString &action, const QVariantMap &params);
    void resetMessagingState();
    void startMessagePolling();
    void pollMessages();
    void reloadConversations(bool showError);
    bool reloadActiveMessages(bool showError);
    void markConversationRead(const QString &peerId);
    QVariantList fetchMessages(const QString &peerId,
                               int afterId,
                               QVariantMap *peer,
                               QVariantMap *context,
                               bool *ok,
                               QString *message,
                               bool *authExpired);
    bool appendImagePayload(QVariantMap &params,
                            const QString &imagePath,
                            QString *error) const;
    void resolveRemoteImage(QVariantMap &product) const;
    QVariantList resolveRemoteImages(QVariantList products) const;

    AuthManager m_auth;
    ProductManager m_products;
    OrderManager m_orders;
    AdminManager m_admin;
    MessageManager m_messages;

    bool m_remoteMode = false;
    QString m_serverAddress;
    QString m_token;
    QNetworkAccessManager m_network;

    QString m_currentUserId;
    QVariantMap m_currentUser;

    QString m_homeKeyword;
    QString m_homeCategory;
    int m_homeSort = 0;
    int m_homePage = 1;

    QVariantList m_homeProducts;
    int m_homeTotal = 0;
    int m_homePageCount = 1;
    QVariantList m_myProducts;
    QVariantList m_myOrders;
    QVariantList m_pendingProducts;
    QVariantList m_passwordResets;
    QVariantList m_allUsers;
    QVariantMap m_stats;
    QString m_adminKeyword;

    QTimer m_messageTimer;
    bool m_pollingMessages = false;
    QVariantList m_conversations;
    QVariantList m_activeMessages;
    QVariantMap m_activePeer;
    QVariantMap m_activeContext;
    QString m_activePeerId;
    int m_activeLastId = 0;
};
