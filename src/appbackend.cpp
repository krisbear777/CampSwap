#include "appbackend.h"
#include "database.h"
#include "passwordrecovery.h"
#include "utils.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLocale>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QTimer>
#include <QUdpSocket>
#include <QUrl>
#include <QUuid>
#include <QVariant>

namespace {

QString normalizeServerAddress(const QString &input, QString *error)
{
    QString address = input.trimmed();
    if (address.isEmpty()) {
        if (error)
            *error = QStringLiteral("请输入服务器地址");
        return {};
    }
    if (!address.contains(QStringLiteral("://")))
        address.prepend(QStringLiteral("http://"));

    const QUrl url(address);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || url.host().isEmpty()) {
        if (error)
            *error = QStringLiteral("服务器地址格式无效，例如 192.168.1.20:8080");
        return {};
    }
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https")) {
        if (error)
            *error = QStringLiteral("仅支持 http 或 https 协议");
        return {};
    }

    int port = url.port();
    if (port < 0)
        port = 8080;
    if (port < 1 || port > 65535) {
        if (error)
            *error = QStringLiteral("端口号无效");
        return {};
    }

    QString host = url.host();
    if (host.contains(QLatin1Char(':')))
        host = QStringLiteral("[%1]").arg(host);
    return QStringLiteral("%1://%2:%3")
        .arg(scheme, host, QString::number(port));
}

QString imageFileNameFromPath(const QString &path)
{
    const int slash = qMax(path.lastIndexOf(QLatin1Char('/')),
                           path.lastIndexOf(QLatin1Char('\\')));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

}

AppBackend::AppBackend(QObject *parent)
    : QObject(parent)
{
    // The backend only talks to LAN servers; system proxies (Clash/campus proxy)
    // would intercept plain HTTP requests and answer 403/access denied.
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    m_network.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));

    m_messageTimer.setInterval(1500);
    connect(&m_messageTimer, &QTimer::timeout, this, &AppBackend::pollMessages);

    QSettings settings;
    const QString saved =
        settings.value(QStringLiteral("network/serverAddress")).toString();
    if (!saved.isEmpty()) {
        QString error;
        const QString address = normalizeServerAddress(saved, &error);
        if (!address.isEmpty()) {
            m_serverAddress = address;
            m_remoteMode = true;
        }
    }
}

bool AppBackend::loggedIn() const
{
    return !m_currentUserId.isEmpty();
}

QVariantMap AppBackend::currentUser() const
{
    return m_currentUser;
}

bool AppBackend::isAdmin() const
{
    return m_currentUser.value(QStringLiteral("isAdmin")).toBool();
}

QVariantList AppBackend::homeProducts() const
{
    return m_homeProducts;
}

int AppBackend::homeTotal() const
{
    return m_homeTotal;
}

int AppBackend::homePage() const
{
    return m_homePage;
}

int AppBackend::homePageCount() const
{
    return m_homePageCount;
}

QVariantList AppBackend::myProducts() const
{
    return m_myProducts;
}

QVariantList AppBackend::myOrders() const
{
    return m_myOrders;
}

QVariantList AppBackend::pendingProducts() const
{
    return m_pendingProducts;
}

QVariantList AppBackend::passwordResets() const
{
    return m_passwordResets;
}

QVariantList AppBackend::allUsers() const
{
    return m_allUsers;
}

QVariantMap AppBackend::stats() const
{
    return m_stats;
}

QStringList AppBackend::categories() const
{
    return Utils::categories();
}

QStringList AppBackend::sortOptions() const
{
    return Utils::sortOptions();
}

bool AppBackend::remoteMode() const
{
    return m_remoteMode;
}

QString AppBackend::serverAddress() const
{
    return m_serverAddress;
}

QVariantList AppBackend::conversations() const
{
    return m_conversations;
}

int AppBackend::unreadMessageCount() const
{
    int total = 0;
    for (const QVariant &item : m_conversations)
        total += item.toMap().value(QStringLiteral("unread")).toInt();
    return total;
}

QVariantList AppBackend::activeMessages() const
{
    return m_activeMessages;
}

QVariantMap AppBackend::activePeer() const
{
    return m_activePeer;
}

QString AppBackend::activePeerId() const
{
    return m_activePeerId;
}

QVariantMap AppBackend::activeContext() const
{
    return m_activeContext;
}

bool AppBackend::setRemoteServer(const QString &serverAddress)
{
    QString error;
    const QString address = normalizeServerAddress(serverAddress, &error);
    if (address.isEmpty())
        return false;

    m_serverAddress = address;
    m_remoteMode = true;
    QSettings().setValue(QStringLiteral("network/serverAddress"), address);
    emit remoteModeChanged();
    return true;
}

QVariantMap AppBackend::testServerConnection(const QString &serverAddress)
{
    QString error;
    const QString address = normalizeServerAddress(serverAddress, &error);
    if (address.isEmpty())
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"), error}};

    QNetworkRequest request(QUrl(address + QStringLiteral("/api/ping")));
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("CampSwap/1.0"));
    QNetworkReply *reply = m_network.get(request);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(6000);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("连接超时，请检查服务端是否启动、IP 和端口是否正确")}};
    }

    const QByteArray data = reply->readAll();
    const QNetworkReply::NetworkError networkError = reply->error();
    const QString networkErrorText = reply->errorString();
    reply->deleteLater();

    if (networkError != QNetworkReply::NoError) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("连接失败：%1").arg(networkErrorText)}};
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("该地址不是有效的 CampSwap 服务端")}};
    }

    const QJsonObject object = document.object();
    if (!object.value(QStringLiteral("ok")).toBool()
        || object.value(QStringLiteral("service")).toString() != QStringLiteral("CampSwap")) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("该地址不是有效的 CampSwap 服务端")}};
    }

    return {{QStringLiteral("ok"), true},
            {QStringLiteral("message"), QStringLiteral("连接成功：CampSwap 服务端可用")},
            {QStringLiteral("address"), address}};
}

QVariantMap AppBackend::discoverServers()
{
    QUdpSocket socket;
    if (!socket.bind(QHostAddress::AnyIPv4,
                     0,
                     QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("无法搜索局域网服务端：%1")
                     .arg(socket.errorString())}};
    }

    const QByteArray probe = QByteArrayLiteral("CAMPSWAP_DISCOVER_V1");
    QList<QHostAddress> targets;
    targets.append(QHostAddress(QHostAddress::Broadcast));
    targets.append(QHostAddress(QHostAddress::LocalHost));
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp)
            || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack)
            || !(flags & QNetworkInterface::CanBroadcast)) {
            continue;
        }
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            if (!entry.broadcast().isNull())
                targets.append(entry.broadcast());
        }
    }
    QList<QHostAddress> uniqueTargets;
    for (const QHostAddress &target : targets) {
        if (!uniqueTargets.contains(target))
            uniqueTargets.append(target);
    }

    struct DiscoveredServer
    {
        QString address;
        QString name;
        bool loopback = false;
    };
    QList<DiscoveredServer> servers;
    QHash<QString, int> serverIndex;
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&socket, &QUdpSocket::readyRead, &loop, [&]() {
        while (socket.hasPendingDatagrams()) {
            QByteArray datagram;
            datagram.resize(int(socket.pendingDatagramSize()));
            QHostAddress sender;
            quint16 senderPort = 0;
            const qint64 size = socket.readDatagram(
                datagram.data(), datagram.size(), &sender, &senderPort);
            if (size <= 0)
                continue;

            QJsonParseError parseError;
            const QJsonDocument document =
                QJsonDocument::fromJson(datagram, &parseError);
            if (parseError.error != QJsonParseError::NoError
                || !document.isObject()) {
                continue;
            }
            const QJsonObject object = document.object();
            if (object.value(QStringLiteral("service")).toString()
                != QStringLiteral("CampSwap")) {
                continue;
            }
            const int port = object.value(QStringLiteral("port")).toInt(0);
            if (port < 1 || port > 65535)
                continue;

            QString host = sender.toString();
            if (host.startsWith(QStringLiteral("::ffff:")))
                host = host.mid(7);
            if (host.contains(QLatin1Char(':')))
                host = QStringLiteral("[%1]").arg(host);
            const QString address =
                QStringLiteral("%1:%2").arg(host).arg(port);
            const QString instanceId =
                object.value(QStringLiteral("id")).toString();
            const QString serverName =
                object.value(QStringLiteral("name")).toString();
            const bool loopback = host == QStringLiteral("127.0.0.1")
                                  || host == QStringLiteral("[::1]");
            const QString key = instanceId.isEmpty()
                                    ? QStringLiteral("legacy:%1:%2")
                                          .arg(serverName)
                                          .arg(port)
                                    : QStringLiteral("id:%1").arg(instanceId);
            const auto existing = serverIndex.constFind(key);
            if (existing == serverIndex.constEnd()) {
                serverIndex.insert(key, servers.size());
                servers.append(DiscoveredServer{address, serverName, loopback});
            } else if (loopback && !servers.at(existing.value()).loopback) {
                // The same server can answer via loopback and LAN interfaces.
                // Prefer loopback so same-machine clients always have a route.
                DiscoveredServer &entry = servers[existing.value()];
                entry.address = address;
                entry.loopback = true;
            }
        }
    });

    auto sendProbes = [&]() {
        bool delivered = false;
        for (const QHostAddress &target : uniqueTargets) {
            if (socket.writeDatagram(probe, target, Utils::kDiscoveryPort) >= 0)
                delivered = true;
        }
        return delivered;
    };

    if (!sendProbes()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("发送搜索广播失败：%1")
                     .arg(socket.errorString())}};
    }

    QTimer resendTimer;
    resendTimer.setInterval(400);
    QObject::connect(&resendTimer, &QTimer::timeout, &loop, [&]() { sendProbes(); });
    resendTimer.start();

    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(2200);
    loop.exec();

    if (servers.isEmpty()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("message"),
                 QStringLiteral("未发现局域网服务端，请确认服务端已启动、同一局域网且防火墙放行 UDP %1")
                     .arg(Utils::kDiscoveryPort)}};
    }

    QStringList serverAddresses;
    for (const DiscoveredServer &server : servers)
        serverAddresses.append(server.address);
    const QString address = servers.first().address;
    QString message = QStringLiteral("发现 %1 台服务端，已填入 %2")
                          .arg(servers.size())
                          .arg(address);
    if (!servers.first().name.isEmpty())
        message += QStringLiteral("（%1）").arg(servers.first().name);
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("message"), message},
            {QStringLiteral("address"), address},
            {QStringLiteral("servers"), serverAddresses}};
}

bool AppBackend::connectToServer(const QString &serverAddress)
{
    QString error;
    const QString address = normalizeServerAddress(serverAddress, &error);
    if (address.isEmpty()) {
        emit message(false, error);
        return false;
    }

    if (m_remoteMode && m_serverAddress == address) {
        emit message(true, QStringLiteral("已连接到 %1").arg(address));
        return true;
    }

    const QVariantMap probe = testServerConnection(address);
    if (!probe.value(QStringLiteral("ok")).toBool()) {
        emit message(false, probe.value(QStringLiteral("message")).toString());
        return false;
    }

    if (m_remoteMode && !m_token.isEmpty()) {
        m_serverAddress = address;
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        rpcCall(QStringLiteral("session"),
                {},
                &ok,
                &messageText,
                &authExpired,
                5000);
        if (ok) {
            QSettings().setValue(QStringLiteral("network/serverAddress"), address);
            emit remoteModeChanged();
            emit message(true,
                         QStringLiteral("服务器地址已更新为 %1，登录状态保持")
                             .arg(address));
            return true;
        }
        m_token.clear();
        if (loggedIn() || !m_currentUser.isEmpty())
            clearSession();
        m_remoteMode = true;
        QSettings().setValue(QStringLiteral("network/serverAddress"), address);
        emit remoteModeChanged();
        emit message(true,
                     QStringLiteral("已连接到局域网服务器：%1，请重新登录")
                         .arg(address));
        return true;
    }

    m_token.clear();
    if (loggedIn() || !m_currentUser.isEmpty())
        clearSession();

    m_serverAddress = address;
    m_remoteMode = true;
    QSettings().setValue(QStringLiteral("network/serverAddress"), address);
    emit remoteModeChanged();
    emit message(true, QStringLiteral("已连接到局域网服务器：%1").arg(address));
    return true;
}

bool AppBackend::useLocalMode()
{
    if (!m_remoteMode) {
        emit message(true, QStringLiteral("当前已是单机模式"));
        return true;
    }

    QString databaseError;
    if (!Database::instance().init(&databaseError)) {
        emit message(false,
                     QStringLiteral("无法切换到单机模式：%1").arg(databaseError));
        return false;
    }

    if (!m_token.isEmpty()) {
        bool ok = false;
        QString messageText;
        rpcCall(QStringLiteral("logout"), {}, &ok, &messageText, nullptr, 2000);
    }
    m_token.clear();
    if (loggedIn() || !m_currentUser.isEmpty())
        clearSession();

    m_remoteMode = false;
    m_serverAddress.clear();
    QSettings().remove(QStringLiteral("network/serverAddress"));
    emit remoteModeChanged();
    emit message(true, QStringLiteral("已切换到单机模式"));
    return true;
}

bool AppBackend::login(const QString &studentId, const QString &password)
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        const QVariantMap response =
            rpcCall(QStringLiteral("login"),
                    {{QStringLiteral("studentId"), studentId},
                     {QStringLiteral("password"), password}},
                    &ok,
                    &messageText);
        if (!ok) {
            emit message(false,
                         messageText.isEmpty() ? QStringLiteral("登录失败")
                                               : messageText);
            return false;
        }

        m_token = response.value(QStringLiteral("token")).toString();
        m_currentUser = response.value(QStringLiteral("user")).toMap();
        m_currentUserId =
            m_currentUser.value(QStringLiteral("studentId")).toString();
        m_homeKeyword.clear();
        m_homeCategory.clear();
        m_homeSort = 0;
        m_homePage = 1;
        m_adminKeyword.clear();

        resetMessagingState();
        reloadHome();
        reloadMyProducts();
        reloadMyOrders();
        reloadAdmin();
        reloadStats();
        reloadConversations(false);
        startMessagePolling();

        emit userChanged();
        emit sessionChanged();
        if (isAdmin())
            emit message(true, QStringLiteral("欢迎您，管理员"));
        else
            emit message(true,
                         QStringLiteral("登录成功，欢迎 %1")
                             .arg(m_currentUser.value(QStringLiteral("name")).toString()));
        return true;
    }

    const AuthManager::Result result = m_auth.login(studentId, password);
    if (!result.ok) {
        emit message(false, result.message);
        return false;
    }

    m_currentUserId = result.user.value(QStringLiteral("studentId")).toString();
    m_currentUser = result.user;
    m_homeKeyword.clear();
    m_homeCategory.clear();
    m_homeSort = 0;
    m_homePage = 1;
    m_adminKeyword.clear();

    resetMessagingState();
    reloadHome();
    reloadMyProducts();
    reloadMyOrders();
    reloadAdmin();
    reloadStats();
    reloadConversations(false);
    startMessagePolling();

    emit userChanged();
    emit sessionChanged();
    if (isAdmin())
        emit message(true, QStringLiteral("欢迎您，管理员"));
    else
        emit message(true,
                     QStringLiteral("登录成功，欢迎 %1")
                         .arg(result.user.value(QStringLiteral("name")).toString()));
    return true;
}

bool AppBackend::registerUser(const QString &studentId,
                              const QString &name,
                              const QString &password,
                              const QString &confirmPassword,
                              const QString &contact)
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        rpcCall(QStringLiteral("register"),
                {{QStringLiteral("studentId"), studentId},
                 {QStringLiteral("name"), name},
                 {QStringLiteral("password"), password},
                 {QStringLiteral("confirmPassword"), confirmPassword},
                 {QStringLiteral("contact"), contact}},
                &ok,
                &messageText);
        emit message(ok, messageText);
        return ok;
    }

    const AuthManager::Result result =
        m_auth.registerUser(studentId, name, password, confirmPassword, contact);
    emit message(result.ok, result.message);
    return result.ok;
}

QVariantMap AppBackend::recoveryRpc(const QString &action, const QVariantMap &params)
{
    bool ok = false;
    bool expired = false;
    QString text;
    const QVariantMap response = rpcCall(action, params, &ok, &text, &expired);
    if (expired) {
        m_token.clear();
        clearSession();
    }
    if (!ok)
        return {{"ok", false}, {"message", text}};
    return response;
}

QVariantMap AppBackend::requestPasswordReset(const QString &studentId, const QString &name,
                                             const QString &contact)
{
    if (!m_remoteMode)
        return PasswordRecovery::request(studentId, name, contact);
    return recoveryRpc(QStringLiteral("requestPasswordReset"),
                       {{"studentId", studentId}, {"name", name}, {"contact", contact}});
}

QVariantMap AppBackend::passwordResetStatus(const QString &studentId, const QString &ticket)
{
    if (!m_remoteMode)
        return PasswordRecovery::status(studentId, ticket);
    return recoveryRpc(QStringLiteral("passwordResetStatus"),
                       {{"studentId", studentId}, {"ticket", ticket}});
}

QVariantMap AppBackend::resetPassword(const QString &studentId, const QString &ticket,
                                      const QString &newPassword, const QString &confirmPassword)
{
    if (!m_remoteMode)
        return PasswordRecovery::reset(studentId, ticket, newPassword, confirmPassword);
    return recoveryRpc(QStringLiteral("resetPassword"),
                       {{"studentId", studentId}, {"ticket", ticket},
                        {"newPassword", newPassword}, {"confirmPassword", confirmPassword}});
}

void AppBackend::reviewPasswordReset(int requestId, bool approve)
{
    QString error;
    if (!requireAdmin(&error)) {
        emit message(false, error);
        return;
    }
    const QVariantMap response = m_remoteMode
        ? recoveryRpc(QStringLiteral("reviewPasswordReset"), {{"id", requestId}, {"approve", approve}})
        : PasswordRecovery::review(m_currentUserId, requestId, approve);
    reloadAdmin();
    emit message(response.value("ok").toBool(), response.value("message").toString());
}

void AppBackend::logout()
{
    if (m_remoteMode && !m_token.isEmpty()) {
        bool ok = false;
        QString messageText;
        rpcCall(QStringLiteral("logout"), {}, &ok, &messageText, nullptr, 3000);
    }
    m_token.clear();
    clearSession();
}

void AppBackend::clearSession()
{
    m_currentUserId.clear();
    m_currentUser.clear();
    m_homeProducts.clear();
    m_homeTotal = 0;
    m_homePage = 1;
    m_homePageCount = 1;
    m_homeKeyword.clear();
    m_homeCategory.clear();
    m_homeSort = 0;
    m_myProducts.clear();
    m_myOrders.clear();
    m_pendingProducts.clear();
    m_passwordResets.clear();
    m_allUsers.clear();
    m_stats.clear();
    m_adminKeyword.clear();

    m_messageTimer.stop();
    m_activePeerId.clear();
    m_activePeer.clear();
    m_activeContext.clear();
    m_activeMessages.clear();
    m_conversations.clear();
    m_activeLastId = 0;

    emit homeProductsChanged();
    emit myProductsChanged();
    emit myOrdersChanged();
    emit adminDataChanged();
    emit statsChanged();
    emit conversationsChanged();
    emit activeConversationChanged();
    emit activeContextChanged();
    emit activeMessagesChanged();
    emit userChanged();
    emit sessionChanged();
}

void AppBackend::searchHome(const QString &keyword, int categoryIndex, int sortIndex, int page)
{
    m_homeKeyword = keyword.trimmed();
    if (categoryIndex > 0 && categoryIndex <= Utils::categories().size())
        m_homeCategory = Utils::categories().at(categoryIndex - 1);
    else
        m_homeCategory.clear();
    m_homeSort = qBound(0, sortIndex, 2);
    m_homePage = qMax(1, page);
    reloadHome();
}

void AppBackend::refreshHome()
{
    reloadHome();
}

QVariantMap AppBackend::productDetail(int productId)
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("productDetail"),
                    {{QStringLiteral("id"), productId}},
                    &ok,
                    &messageText,
                    &authExpired);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
            }
            emit message(false,
                         messageText.isEmpty() ? QStringLiteral("商品不存在")
                                               : messageText);
            return {};
        }
        QVariantMap product =
            response.value(QStringLiteral("product")).toMap();
        resolveRemoteImage(product);
        return product;
    }
    return m_products.detail(productId);
}

bool AppBackend::publishProduct(const QString &title,
                                const QString &priceText,
                                const QString &category,
                                const QString &description,
                                const QString &imagePath)
{
    if (m_remoteMode) {
        QVariantMap params{{QStringLiteral("title"), title},
                           {QStringLiteral("priceText"), priceText},
                           {QStringLiteral("category"), category},
                           {QStringLiteral("description"), description}};
        QString error;
        if (!appendImagePayload(params, imagePath, &error)) {
            emit message(false, error);
            return false;
        }
        return remoteMutation(QStringLiteral("publishProduct"), params);
    }

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (m_currentUser.value(QStringLiteral("contact")).toString().trimmed().isEmpty()) {
        emit message(false, QStringLiteral("请先在个人中心填写联系方式"));
        return false;
    }

    double price = 0.0;
    if (!parsePrice(priceText, &price, &error)) {
        emit message(false, error);
        return false;
    }

    if (!m_products.addProduct(m_currentUserId,
                               title,
                               price,
                               category,
                               description,
                               imagePath,
                               &error)) {
        emit message(false, error);
        return false;
    }

    notifyProductMutation();
    emit message(true, QStringLiteral("商品已提交审核，通过后将在首页展示"));
    return true;
}

bool AppBackend::updateProduct(int productId,
                               const QString &title,
                               const QString &priceText,
                               const QString &category,
                               const QString &description,
                               const QString &imagePath)
{
    if (m_remoteMode) {
        QVariantMap params{{QStringLiteral("id"), productId},
                           {QStringLiteral("title"), title},
                           {QStringLiteral("priceText"), priceText},
                           {QStringLiteral("category"), category},
                           {QStringLiteral("description"), description}};
        QString error;
        if (!appendImagePayload(params, imagePath, &error)) {
            emit message(false, error);
            return false;
        }
        return remoteMutation(QStringLiteral("updateProduct"), params);
    }

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }

    double price = 0.0;
    if (!parsePrice(priceText, &price, &error)) {
        emit message(false, error);
        return false;
    }

    if (!m_products.updateProduct(productId,
                                  m_currentUserId,
                                  title,
                                  price,
                                  category,
                                  description,
                                  imagePath,
                                  &error)) {
        emit message(false, error);
        return false;
    }

    notifyProductMutation();
    emit message(true, QStringLiteral("商品已修改并重新提交审核"));
    return true;
}

bool AppBackend::deleteProduct(int productId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("deleteProduct"),
                              {{QStringLiteral("id"), productId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_products.deleteProduct(productId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("商品已删除"));
    return true;
}

bool AppBackend::setProductOffline(int productId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("offlineProduct"),
                              {{QStringLiteral("id"), productId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_products.setOffline(productId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("商品已下架"));
    return true;
}

bool AppBackend::resubmitProduct(int productId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("resubmitProduct"),
                              {{QStringLiteral("id"), productId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_products.resubmitProduct(productId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("商品已重新提交审核"));
    return true;
}

void AppBackend::refreshMyProducts()
{
    reloadMyProducts();
}

bool AppBackend::createOrder(int productId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("createOrder"),
                              {{QStringLiteral("productId"), productId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_orders.createOrder(productId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("预订单已生成，请通过联系方式与卖家当面交易"));
    return true;
}

void AppBackend::refreshMyOrders()
{
    reloadMyOrders();
}

bool AppBackend::completeOrder(int orderId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("completeOrder"),
                              {{QStringLiteral("orderId"), orderId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_orders.completeOrder(orderId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("交易已完成，商品状态已更新为已售出"));
    return true;
}

bool AppBackend::cancelOrder(int orderId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("cancelOrder"),
                              {{QStringLiteral("orderId"), orderId}});

    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_orders.cancelOrder(orderId, m_currentUserId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("订单已取消，商品恢复在售"));
    return true;
}

bool AppBackend::deleteOrder(int orderId)
{
    QString result;
    const bool ok = requireStudent(&result)
        && (m_remoteMode
                ? runRemoteMutation(QStringLiteral("deleteOrder"),
                                    {{QStringLiteral("orderId"), orderId}}, &result)
                : m_orders.deleteOrder(orderId, m_currentUserId, &result));
    if (!ok) {
        emit message(false, result);
        return false;
    }
    reloadMyOrders();
    emit message(true, QStringLiteral("订单已删除"));
    return true;
}

void AppBackend::refreshAdmin()
{
    if (!isAdmin())
        return;
    reloadAdmin();
    reloadStats();
}

void AppBackend::searchAdminUsers(const QString &keyword)
{
    if (!isAdmin())
        return;
    m_adminKeyword = keyword.trimmed();
    reloadAdmin();
}

bool AppBackend::approveProduct(int productId)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("approveProduct"),
                              {{QStringLiteral("id"), productId}});

    QString error;
    if (!requireAdmin(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_products.approveProduct(productId, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("商品审核通过，已上架展示"));
    return true;
}

bool AppBackend::rejectProduct(int productId, const QString &reason)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("rejectProduct"),
                              {{QStringLiteral("id"), productId},
                               {QStringLiteral("reason"), reason}});

    QString error;
    if (!requireAdmin(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_products.rejectProduct(productId, reason, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true, QStringLiteral("商品已驳回，卖家可查看驳回理由"));
    return true;
}

bool AppBackend::setUserBanned(const QString &studentId, bool banned)
{
    if (m_remoteMode)
        return remoteMutation(QStringLiteral("banUser"),
                              {{QStringLiteral("studentId"), studentId},
                               {QStringLiteral("banned"), banned}});

    QString error;
    if (!requireAdmin(&error)) {
        emit message(false, error);
        return false;
    }
    if (studentId == m_currentUserId) {
        emit message(false, QStringLiteral("不能封禁当前登录账号"));
        return false;
    }
    if (!m_admin.setUserBanned(studentId, banned, &error)) {
        emit message(false, error);
        return false;
    }
    notifyProductMutation();
    emit message(true,
                 banned ? QStringLiteral("账号已封禁，其在售商品已全部下架")
                        : QStringLiteral("账号已解除封禁"));
    return true;
}

void AppBackend::refreshStats()
{
    reloadStats();
}

bool AppBackend::updateProfile(const QString &name, const QString &contact)
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("updateProfile"),
                    {{QStringLiteral("name"), name},
                     {QStringLiteral("contact"), contact}},
                    &ok,
                    &messageText,
                    &authExpired);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
            }
            emit message(false,
                         messageText.isEmpty() ? QStringLiteral("保存失败")
                                               : messageText);
            return false;
        }
        m_currentUser = response.value(QStringLiteral("user")).toMap();
        emit userChanged();
        notifyProductMutation();
        emit message(true, messageText.isEmpty() ? QStringLiteral("个人信息已保存")
                                                 : messageText);
        return true;
    }

    QString error;
    if (!requireLogin(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_auth.updateProfile(m_currentUserId, name, contact, &error)) {
        emit message(false, error);
        return false;
    }
    refreshCurrentUser();
    reloadHome();
    reloadMyProducts();
    reloadMyOrders();
    reloadAdmin();
    reloadStats();
    emit message(true, QStringLiteral("个人信息已保存"));
    return true;
}

bool AppBackend::changePassword(const QString &oldPassword,
                                const QString &newPassword,
                                const QString &confirmPassword)
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        rpcCall(QStringLiteral("changePassword"),
                {{QStringLiteral("oldPassword"), oldPassword},
                 {QStringLiteral("newPassword"), newPassword},
                 {QStringLiteral("confirmPassword"), confirmPassword}},
                &ok,
                &messageText,
                &authExpired);
        if (!ok && authExpired) {
            m_token.clear();
            clearSession();
        }
        emit message(ok,
                     messageText.isEmpty()
                         ? (ok ? QStringLiteral("密码修改成功")
                               : QStringLiteral("修改密码失败"))
                         : messageText);
        return ok;
    }

    QString error;
    if (!requireLogin(&error)) {
        emit message(false, error);
        return false;
    }
    if (!m_auth.changePassword(m_currentUserId,
                               oldPassword,
                               newPassword,
                               confirmPassword,
                               &error)) {
        emit message(false, error);
        return false;
    }
    emit message(true, QStringLiteral("密码修改成功"));
    return true;
}

QVariantMap AppBackend::rpcCall(const QString &action,
                                   const QVariantMap &params,
                                   bool *ok,
                                   QString *message,
                                   bool *authExpired,
                                   int timeoutMs,
                                   bool allowRetry)
{
    if (ok)
        *ok = false;
    if (authExpired)
        *authExpired = false;

    if (timeoutMs <= 0) {
        const bool upload = action == QStringLiteral("publishProduct")
                            || action == QStringLiteral("updateProduct");
        if (upload)
            timeoutMs = 60000;
        else if (action == QStringLiteral("sendMessage"))
            timeoutMs = 10000;
        else
            timeoutMs = 20000;
    }

    const bool retryable =
        action == QStringLiteral("ping")
        || action == QStringLiteral("login")
        || action == QStringLiteral("logout")
        || action == QStringLiteral("home")
        || action == QStringLiteral("productDetail")
        || action == QStringLiteral("myProducts")
        || action == QStringLiteral("myOrders")
        || action == QStringLiteral("adminData")
        || action == QStringLiteral("adminUsers")
        || action == QStringLiteral("stats")
        || action == QStringLiteral("passwordResetStatus")
        || action == QStringLiteral("sendMessage")
        || action == QStringLiteral("conversations")
        || action == QStringLiteral("messages")
        || action == QStringLiteral("markConversationRead");
    const int attempts = (retryable && allowRetry) ? 2 : 1;

    QByteArray requestBody;
    {
        QJsonObject root;
        root.insert(QStringLiteral("action"), action);
        root.insert(QStringLiteral("params"), QJsonObject::fromVariantMap(params));
        root.insert(QStringLiteral("token"), m_token);
        requestBody = QJsonDocument(root).toJson(QJsonDocument::Compact);
    }

    for (int attempt = 0; attempt < attempts; ++attempt) {
        QNetworkRequest request(QUrl(m_serverAddress + QStringLiteral("/api/rpc")));
        request.setHeader(QNetworkRequest::ContentTypeHeader,
                          QStringLiteral("application/json"));

        QNetworkReply *reply = m_network.post(request, requestBody);

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        bool timedOut = false;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
            timedOut = true;
            loop.quit();
        });
        timer.start(timeoutMs);
        loop.exec();

        if (!reply->isFinished()) {
            reply->abort();
            reply->deleteLater();
            if (attempt + 1 < attempts)
                continue;
            if (message)
                *message = timedOut
                               ? QStringLiteral("连接服务器超时，请检查服务端地址和网络")
                               : QStringLiteral("连接服务器失败，请重试");
            return {};
        }

        const QByteArray data = reply->readAll();
        const QNetworkReply::NetworkError networkError = reply->error();
        const QString networkErrorText = reply->errorString();
        reply->deleteLater();

        if (networkError != QNetworkReply::NoError) {
            const bool transient =
                networkError == QNetworkReply::RemoteHostClosedError
                || networkError == QNetworkReply::ConnectionRefusedError
                || networkError == QNetworkReply::TemporaryNetworkFailureError
                || networkError == QNetworkReply::NetworkSessionFailedError
                || networkError == QNetworkReply::UnknownNetworkError;
            if (transient && attempt + 1 < attempts)
                continue;
            if (message)
                *message = QStringLiteral("无法连接服务器：%1").arg(networkErrorText);
            return {};
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            if (message)
                *message = QStringLiteral("服务器返回数据格式错误");
            return {};
        }

        const QVariantMap response = document.object().toVariantMap();
        const bool success = response.value(QStringLiteral("ok")).toBool();
        if (ok)
            *ok = success;
        if (message)
            *message = response.value(QStringLiteral("message")).toString();
        if (!success && authExpired) {
            *authExpired =
                response.value(QStringLiteral("authExpired")).toBool();
        }
        return response;
    }

    return {};
}

bool AppBackend::remoteMutation(const QString &action, const QVariantMap &params)
{
    QString messageText;
    if (!runRemoteMutation(action, params, &messageText)) {
        emit message(false, messageText);
        return false;
    }
    notifyProductMutation();
    emit message(true,
                 messageText.isEmpty() ? QStringLiteral("操作成功") : messageText);
    return true;
}

bool AppBackend::runRemoteMutation(const QString &action, const QVariantMap &params,
                                   QString *messageText)
{
    bool ok = false;
    bool authExpired = false;
    rpcCall(action, params, &ok, messageText, &authExpired);

    if (!ok) {
        if (authExpired) {
            m_token.clear();
            clearSession();
        }
        if (*messageText == QStringLiteral("未知的请求类型"))
            *messageText = QStringLiteral("当前服务端不支持此操作，请用新版程序重启服务端后重新登录");
        else if (messageText->isEmpty())
            *messageText = QStringLiteral("操作失败");
        return false;
    }
    return true;
}

bool AppBackend::appendImagePayload(QVariantMap &params,
                                    const QString &imagePath,
                                    QString *error) const
{
    if (imagePath.trimmed().isEmpty())
        return true;

    const QString localPath = Utils::fromFileUrl(imagePath);
    const QFileInfo info(localPath);
    if (!info.exists() || !info.isFile()) {
        if (error)
            *error = QStringLiteral("图片文件不存在");
        return false;
    }

    const QString tempDir =
        QDir(QDir::tempPath()).filePath(QStringLiteral("CampSwapUploads"));
    QString compressedPath;
    qint64 originalSize = 0;
    qint64 storedSize = 0;
    if (!Utils::compressImage(localPath,
                              tempDir,
                              &compressedPath,
                              &originalSize,
                              &storedSize,
                              error)) {
        return false;
    }

    QFile file(compressedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        Utils::removeStoredImage(compressedPath);
        if (error)
            *error = QStringLiteral("无法读取压缩后的图片");
        return false;
    }
    const QByteArray data = file.readAll();
    file.close();
    Utils::removeStoredImage(compressedPath);

    params.insert(QStringLiteral("imageBase64"),
                  QString::fromLatin1(data.toBase64()));
    params.insert(QStringLiteral("imageName"), info.fileName());
    return true;
}

void AppBackend::resolveRemoteImage(QVariantMap &product) const
{
    if (!m_remoteMode)
        return;

    QString path = product.value(QStringLiteral("imagePath")).toString();
    if (path.isEmpty()) {
        const QString fileUrl = product.value(QStringLiteral("imageUrl")).toString();
        if (fileUrl.startsWith(QStringLiteral("file:")))
            path = QUrl(fileUrl).toLocalFile();
    }

    if (path.isEmpty()) {
        product.insert(QStringLiteral("imageUrl"), QString());
        product.insert(QStringLiteral("thumbUrl"), QString());
        return;
    }

    const QString fileName = imageFileNameFromPath(path);
    if (fileName.isEmpty()) {
        product.insert(QStringLiteral("imageUrl"), QString());
        product.insert(QStringLiteral("thumbUrl"), QString());
        return;
    }

    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(fileName));
    product.insert(QStringLiteral("imageUrl"),
                   m_serverAddress + QStringLiteral("/api/image/") + encoded);
    product.insert(QStringLiteral("thumbUrl"),
                   m_serverAddress + QStringLiteral("/api/thumb/") + encoded);
}

QVariantList AppBackend::resolveRemoteImages(QVariantList products) const
{
    if (!m_remoteMode)
        return products;

    for (QVariant &item : products) {
        QVariantMap product = item.toMap();
        resolveRemoteImage(product);
        item = product;
    }
    return products;
}

void AppBackend::resetMessagingState()
{
    m_messageTimer.stop();
    m_pollingMessages = false;
    m_conversations.clear();
    m_activeMessages.clear();
    m_activePeer.clear();
    m_activeContext.clear();
    m_activePeerId.clear();
    m_activeLastId = 0;
    emit conversationsChanged();
    emit activeMessagesChanged();
    emit activeConversationChanged();
    emit activeContextChanged();
}

void AppBackend::startMessagePolling()
{
    if (m_currentUserId.isEmpty() || isAdmin()) {
        m_messageTimer.stop();
        return;
    }
    m_messageTimer.start();
}

void AppBackend::pollMessages()
{
    if (m_pollingMessages || m_currentUserId.isEmpty() || isAdmin())
        return;
    m_pollingMessages = true;
    if (!m_activePeerId.isEmpty()) {
        reloadActiveMessages(false);
        if (m_currentUserId.isEmpty()) {
            m_pollingMessages = false;
            return;
        }
    }
    reloadConversations(false);
    m_pollingMessages = false;
}

void AppBackend::refreshConversations()
{
    reloadConversations(true);
}

void AppBackend::reloadConversations(bool showError)
{
    if (m_currentUserId.isEmpty() || isAdmin()) {
        if (!m_conversations.isEmpty()) {
            m_conversations.clear();
            emit conversationsChanged();
        }
        return;
    }

    QVariantList items;
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("conversations"),
                    {},
                    &ok,
                    &messageText,
                    &authExpired,
                    4000,
                    false);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            }
            if (showError)
                emit message(false,
                             messageText.isEmpty()
                                 ? QStringLiteral("加载私信列表失败")
                                 : messageText);
            return;
        }
        items = response.value(QStringLiteral("items")).toList();
    } else {
        items = m_messages.conversations(m_currentUserId);
    }

    if (items != m_conversations) {
        m_conversations = items;
        emit conversationsChanged();
    }
}

QVariantList AppBackend::fetchMessages(const QString &peerId,
                                       int afterId,
                                       QVariantMap *peer,
                                       QVariantMap *context,
                                       bool *ok,
                                       QString *message,
                                       bool *authExpired)
{
    if (ok)
        *ok = false;
    if (authExpired)
        *authExpired = false;

    if (m_remoteMode) {
        bool callOk = false;
        QString messageText;
        bool expired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("messages"),
                    {{QStringLiteral("peerId"), peerId},
                     {QStringLiteral("afterId"), afterId}},
                    &callOk,
                    &messageText,
                    &expired,
                    4000,
                    false);
        if (authExpired)
            *authExpired = expired;
        if (!callOk) {
            if (message)
                *message = messageText;
            return {};
        }
        if (peer)
            *peer = response.value(QStringLiteral("peer")).toMap();
        if (context)
            *context = response.value(QStringLiteral("context")).toMap();
        if (ok)
            *ok = true;
        return response.value(QStringLiteral("items")).toList();
    }

    const QVariantMap info = m_messages.peerInfo(m_currentUserId, peerId);
    if (info.isEmpty()) {
        if (message)
            *message = QStringLiteral("用户不存在");
        return {};
    }
    if (peer)
        *peer = info;
    if (context)
        *context = m_messages.conversationContext(m_currentUserId, peerId);
    if (ok)
        *ok = true;
    return m_messages.messages(m_currentUserId, peerId, afterId);
}

bool AppBackend::openConversation(const QString &peerId, int productId)
{
    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    const QString id = peerId.trimmed();
    if (id.isEmpty()) {
        emit message(false, QStringLiteral("请选择私信对象"));
        return false;
    }
    if (id == m_currentUserId) {
        emit message(false, QStringLiteral("不能给自己发送私信"));
        return false;
    }

    if (productId > 0) {
        if (m_remoteMode) {
            bool contextOk = false;
            QString contextMessage;
            bool contextExpired = false;
            rpcCall(QStringLiteral("setConversationContext"),
                    {{QStringLiteral("peerId"), id},
                     {QStringLiteral("productId"), productId}},
                    &contextOk,
                    &contextMessage,
                    &contextExpired,
                    4000,
                    false);
            if (!contextOk && contextExpired) {
                m_token.clear();
                clearSession();
                return false;
            }
        } else {
            m_messages.setContext(m_currentUserId, id, productId);
        }
    }

    QVariantMap peer;
    QVariantMap context;
    bool ok = false;
    QString messageText;
    bool authExpired = false;
    const QVariantList items =
        fetchMessages(id, 0, &peer, &context, &ok, &messageText, &authExpired);
    if (!ok) {
        if (authExpired) {
            m_token.clear();
            clearSession();
            return false;
        }
        emit message(false,
                     messageText.isEmpty() ? QStringLiteral("加载消息失败")
                                           : messageText);
        return false;
    }

    m_activePeerId = id;
    m_activePeer = peer;
    m_activeContext = context;
    m_activeMessages = items;
    m_activeLastId = items.isEmpty()
                         ? 0
                         : items.last().toMap().value(QStringLiteral("id")).toInt();
    emit activeConversationChanged();
    emit activeContextChanged();
    emit activeMessagesChanged();

    markConversationRead(id);
    reloadConversations(false);
    return true;
}

void AppBackend::closeConversation()
{
    if (m_activePeerId.isEmpty() && m_activeMessages.isEmpty() && m_activePeer.isEmpty()
        && m_activeContext.isEmpty())
        return;
    m_activePeerId.clear();
    m_activePeer.clear();
    m_activeContext.clear();
    m_activeMessages.clear();
    m_activeLastId = 0;
    emit activeConversationChanged();
    emit activeContextChanged();
    emit activeMessagesChanged();
}

bool AppBackend::reloadActiveMessages(bool showError)
{
    if (m_activePeerId.isEmpty())
        return true;
    const QString peerId = m_activePeerId;
    QVariantMap peer;
    QVariantMap context;
    bool ok = false;
    QString messageText;
    bool authExpired = false;
    const QVariantList items =
        fetchMessages(peerId, m_activeLastId, &peer, &context, &ok, &messageText,
                      &authExpired);
    if (!ok) {
        if (authExpired) {
            m_token.clear();
            clearSession();
            return false;
        }
        if (showError)
            emit message(false,
                         messageText.isEmpty() ? QStringLiteral("加载消息失败")
                                               : messageText);
        return false;
    }
    if (m_activePeerId != peerId)
        return true;

    if (context != m_activeContext) {
        m_activeContext = context;
        emit activeContextChanged();
    }

    if (items.isEmpty())
        return true;

    bool hasIncomingUnread = false;
    QVariantList merged = m_activeMessages;
    for (const QVariant &item : items) {
        const QVariantMap map = item.toMap();
        const int id = map.value(QStringLiteral("id")).toInt();
        if (id > m_activeLastId)
            m_activeLastId = id;
        if (!map.value(QStringLiteral("isMine")).toBool()
            && !map.value(QStringLiteral("read")).toBool()) {
            hasIncomingUnread = true;
        }
        merged.append(map);
    }
    m_activeMessages = merged;
    emit activeMessagesChanged();

    if (hasIncomingUnread)
        markConversationRead(peerId);
    return true;
}

void AppBackend::markConversationRead(const QString &peerId)
{
    if (peerId.isEmpty() || m_currentUserId.isEmpty())
        return;
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        rpcCall(QStringLiteral("markConversationRead"),
                {{QStringLiteral("peerId"), peerId}},
                &ok,
                &messageText,
                &authExpired,
                4000,
                false);
        if (!ok && authExpired) {
            m_token.clear();
            clearSession();
        }
        return;
    }
    m_messages.markRead(m_currentUserId, peerId);
}

bool AppBackend::sendMessage(const QString &recipientId, const QString &content)
{
    QString error;
    if (!requireStudent(&error)) {
        emit message(false, error);
        return false;
    }
    const QString peerId = recipientId.trimmed();
    if (peerId.isEmpty()) {
        emit message(false, QStringLiteral("请选择私信对象"));
        return false;
    }
    const QString text = content.trimmed();
    if (text.isEmpty()) {
        emit message(false, QStringLiteral("请输入消息内容"));
        return false;
    }
    if (text.size() > 2000) {
        emit message(false, QStringLiteral("消息内容不能超过 2000 个字符"));
        return false;
    }

    const QString clientId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        rpcCall(QStringLiteral("sendMessage"),
                {{QStringLiteral("recipientId"), peerId},
                 {QStringLiteral("content"), text},
                 {QStringLiteral("clientId"), clientId}},
                &ok,
                &messageText,
                &authExpired);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
                return false;
            }
            emit message(false,
                         messageText.isEmpty() ? QStringLiteral("消息发送失败")
                                               : messageText);
            return false;
        }
    } else {
        int messageId = 0;
        if (!m_messages.sendMessage(m_currentUserId,
                                    peerId,
                                    text,
                                    clientId,
                                    &messageId,
                                    &error)) {
            emit message(false, error);
            return false;
        }
    }

    if (m_activePeerId == peerId)
        reloadActiveMessages(false);
    reloadConversations(false);
    return true;
}

bool AppBackend::deleteMessage(int messageId)
{
    QString result;
    const bool ok = requireStudent(&result)
        && (m_remoteMode
                ? runRemoteMutation(QStringLiteral("deleteMessage"),
                                    {{QStringLiteral("messageId"), messageId}}, &result)
                : m_messages.deleteMessage(m_currentUserId, messageId, &result));
    if (!ok) {
        emit message(false, result);
        return false;
    }

    // Incremental polling only appends new messages, so remove the cached copy now.
    const auto removed = m_activeMessages.removeIf([messageId](const QVariant &item) {
        return item.toMap().value(QStringLiteral("id")).toInt() == messageId;
    });
    if (removed) {
        if (m_activeMessages.isEmpty())
            m_activeLastId = 0;
        emit activeMessagesChanged();
    }
    reloadConversations(false);
    emit message(true, QStringLiteral("私信已删除"));
    return true;
}

bool AppBackend::deleteConversation(const QString &peerId, int throughId)
{
    if (m_remoteMode && throughId <= 0) {
        emit message(false, QStringLiteral("服务端未提供最新消息编号，请更新并重启服务端后刷新私信"));
        return false;
    }
    QString result;
    const bool ok = requireStudent(&result)
        && (m_remoteMode
                ? runRemoteMutation(QStringLiteral("deleteConversation"),
                                    {{QStringLiteral("peerId"), peerId},
                                     {QStringLiteral("throughId"), throughId}}, &result)
                : m_messages.deleteConversation(m_currentUserId, peerId, throughId, &result));
    if (!ok) {
        emit message(false, result);
        return false;
    }

    if (m_activePeerId == peerId) {
        m_activeMessages.removeIf([throughId](const QVariant &item) {
            return item.toMap().value(QStringLiteral("id")).toInt() <= throughId;
        });
        if (m_activeMessages.isEmpty())
            closeConversation();
        else
            emit activeMessagesChanged();
    }
    reloadConversations(false);
    emit message(true, QStringLiteral("会话已删除"));
    return true;
}

bool AppBackend::parsePrice(const QString &text, double *price, QString *error) const
{
    QString trimmed = text.trimmed();
    trimmed.remove(QStringLiteral("￥"));
    trimmed.remove(QStringLiteral("¥"));
    trimmed = trimmed.trimmed();
    bool ok = false;
    const double value = QLocale::c().toDouble(trimmed, &ok);
    if (!ok || value <= 0.0) {
        if (error)
            *error = QStringLiteral("请输入有效的商品价格");
        return false;
    }
    if (price)
        *price = value;
    return true;
}

void AppBackend::reloadHome()
{
    if (m_currentUserId.isEmpty()) {
        m_homeProducts.clear();
        m_homeTotal = 0;
        m_homePage = 1;
        m_homePageCount = 1;
        emit homeProductsChanged();
        return;
    }

    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("home"),
                    {{QStringLiteral("keyword"), m_homeKeyword},
                     {QStringLiteral("category"), m_homeCategory},
                     {QStringLiteral("sort"), m_homeSort},
                     {QStringLiteral("page"), m_homePage}},
                    &ok,
                    &messageText,
                    &authExpired);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            }
            m_homeProducts.clear();
            m_homeTotal = 0;
            m_homePage = 1;
            m_homePageCount = 1;
            emit homeProductsChanged();
            emit message(false, messageText);
            return;
        }
        m_homeProducts = resolveRemoteImages(response.value(QStringLiteral("items")).toList());
        m_homeTotal = response.value(QStringLiteral("total")).toInt();
        m_homePage = qMax(1, response.value(QStringLiteral("page")).toInt());
        m_homePageCount = qMax(1, response.value(QStringLiteral("pageCount")).toInt());
        emit homeProductsChanged();
        return;
    }

    const ProductManager::PageResult result =
        m_products.listApproved(m_homeKeyword, m_homeCategory, m_homeSort, m_homePage, 20);
    m_homeProducts = result.items;
    m_homeTotal = result.total;
    m_homePage = result.page;
    m_homePageCount = result.pageCount;
    emit homeProductsChanged();
}

void AppBackend::reloadMyProducts()
{
    if (m_currentUserId.isEmpty()) {
        m_myProducts.clear();
    } else if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("myProducts"),
                    {},
                    &ok,
                    &messageText,
                    &authExpired);
        if (ok) {
            m_myProducts =
                resolveRemoteImages(response.value(QStringLiteral("items")).toList());
        } else {
            m_myProducts.clear();
            if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            }
            emit message(false, messageText);
        }
    } else {
        m_myProducts = m_products.listBySeller(m_currentUserId);
    }
    emit myProductsChanged();
}

void AppBackend::reloadMyOrders()
{
    if (m_currentUserId.isEmpty()) {
        m_myOrders.clear();
    } else if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("myOrders"),
                    {},
                    &ok,
                    &messageText,
                    &authExpired);
        if (ok) {
            m_myOrders =
                resolveRemoteImages(response.value(QStringLiteral("items")).toList());
        } else {
            m_myOrders.clear();
            if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            }
            emit message(false, messageText);
        }
    } else {
        m_myOrders = m_orders.listForUser(m_currentUserId);
    }
    emit myOrdersChanged();
}

void AppBackend::reloadAdmin()
{
    m_pendingProducts.clear();
    m_passwordResets.clear();
    m_allUsers.clear();
    if (m_remoteMode) {
        if (isAdmin()) {
            bool ok = false;
            QString messageText;
            bool authExpired = false;
            const QVariantMap response =
                rpcCall(QStringLiteral("adminData"),
                        {{QStringLiteral("keyword"), m_adminKeyword}},
                        &ok,
                        &messageText,
                        &authExpired);
            if (ok) {
                m_pendingProducts = resolveRemoteImages(
                    response.value(QStringLiteral("pending")).toList());
                m_passwordResets = response.value(QStringLiteral("passwordResets")).toList();
                m_allUsers =
                    response.value(QStringLiteral("users")).toList();
            } else if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            } else {
                emit message(false, messageText);
            }
        }
        emit adminDataChanged();
        return;
    }

    if (isAdmin()) {
        m_pendingProducts = m_products.listPending();
        m_passwordResets = PasswordRecovery::pending();
        m_allUsers = m_admin.listUsers(m_adminKeyword);
    }
    emit adminDataChanged();
}

void AppBackend::reloadStats()
{
    if (m_remoteMode) {
        bool ok = false;
        QString messageText;
        bool authExpired = false;
        const QVariantMap response =
            rpcCall(QStringLiteral("stats"),
                    {},
                    &ok,
                    &messageText,
                    &authExpired);
        if (!ok) {
            if (authExpired) {
                m_token.clear();
                clearSession();
                return;
            }
            emit message(false, messageText);
            return;
        }
        m_stats = response.value(QStringLiteral("stats")).toMap();
        emit statsChanged();
        return;
    }

    m_stats = m_admin.statistics();
    emit statsChanged();
}

void AppBackend::refreshCurrentUser()
{
    if (m_currentUserId.isEmpty())
        return;
    m_currentUser = m_auth.userById(m_currentUserId);
    emit userChanged();
}

bool AppBackend::requireLogin(QString *error) const
{
    if (m_currentUserId.isEmpty()) {
        if (error)
            *error = QStringLiteral("请先登录");
        return false;
    }
    return true;
}

bool AppBackend::requireStudent(QString *error) const
{
    if (!requireLogin(error))
        return false;
    if (isAdmin()) {
        if (error)
            *error = QStringLiteral("管理员账号不参与交易");
        return false;
    }
    return true;
}

bool AppBackend::requireAdmin(QString *error) const
{
    if (!requireLogin(error))
        return false;
    if (!isAdmin()) {
        if (error)
            *error = QStringLiteral("仅管理员可执行该操作");
        return false;
    }
    return true;
}

void AppBackend::notifyProductMutation()
{
    reloadHome();
    reloadMyProducts();
    reloadMyOrders();
    reloadAdmin();
    reloadStats();
}
