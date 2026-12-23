#include "marketserver.h"
#include "passwordrecovery.h"
#include "utils.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QFileInfo>
#include <QHostAddress>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLocale>
#include <QUuid>
#include <QVariant>
#include <QVariantList>

#include <chrono>

namespace {

QJsonObject okResponse(const QString &message = QStringLiteral("操作成功"))
{
    QJsonObject object;
    object.insert(QStringLiteral("ok"), true);
    object.insert(QStringLiteral("message"), message);
    return object;
}

QJsonObject failResponse(const QString &message, bool authExpired = false)
{
    QJsonObject object;
    object.insert(QStringLiteral("ok"), false);
    object.insert(QStringLiteral("message"), message);
    if (authExpired)
        object.insert(QStringLiteral("authExpired"), true);
    return object;
}

bool isAdminAction(const QString &action)
{
    return action == QStringLiteral("adminData")
           || action == QStringLiteral("reviewPasswordReset")
           || action == QStringLiteral("adminUsers")
           || action == QStringLiteral("approveProduct")
           || action == QStringLiteral("rejectProduct")
           || action == QStringLiteral("banUser");
}

bool isStudentAction(const QString &action)
{
    return action == QStringLiteral("publishProduct")
           || action == QStringLiteral("updateProduct")
           || action == QStringLiteral("deleteProduct")
           || action == QStringLiteral("offlineProduct")
           || action == QStringLiteral("resubmitProduct")
           || action == QStringLiteral("createOrder")
           || action == QStringLiteral("completeOrder")
           || action == QStringLiteral("cancelOrder")
           || action == QStringLiteral("deleteOrder")
           || action == QStringLiteral("sendMessage")
           || action == QStringLiteral("deleteMessage")
           || action == QStringLiteral("deleteConversation")
           || action == QStringLiteral("conversations")
           || action == QStringLiteral("messages")
           || action == QStringLiteral("markConversationRead")
           || action == QStringLiteral("setConversationContext");
}

bool parsePrice(const QString &text, double *price)
{
    QString trimmed = text.trimmed();
    trimmed.remove(QStringLiteral("￥"));
    trimmed.remove(QStringLiteral("¥"));
    trimmed = trimmed.trimmed();
    bool ok = false;
    const double value = QLocale::c().toDouble(trimmed, &ok);
    if (!ok || value <= 0.0)
        return false;
    if (price)
        *price = value;
    return true;
}

QString storeUploadedImage(const QJsonObject &params, QString *error)
{
    const QString encoded = params.value(QStringLiteral("imageBase64")).toString();
    if (encoded.isEmpty())
        return {};

    const QByteArray data = QByteArray::fromBase64(encoded.toLatin1());
    if (data.isEmpty()) {
        if (error)
            *error = QStringLiteral("上传图片数据无效");
        return {};
    }
    if (data.size() > 6 * 1024 * 1024) {
        if (error)
            *error = QStringLiteral("图片文件过大，最大支持 6MB");
        return {};
    }

    QDir dir(Utils::dataDir());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (error)
            *error = QStringLiteral("无法创建数据目录");
        return {};
    }

    QString extension = QStringLiteral(".img");
    if (data.startsWith("\xFF\xD8\xFF"))
        extension = QStringLiteral(".jpg");
    else if (data.startsWith("\x89PNG\r\n\x1A\n"))
        extension = QStringLiteral(".png");
    else if (data.size() > 12 && data.mid(8, 4) == "WEBP")
        extension = QStringLiteral(".webp");

    const QString path = dir.filePath(
        QStringLiteral("upload-%1%2")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces), extension));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("无法保存上传图片");
        return {};
    }
    const qint64 written = file.write(data);
    file.close();
    if (written != data.size()) {
        QFile::remove(path);
        if (error)
            *error = QStringLiteral("上传图片保存不完整");
        return {};
    }
    return path;
}

}

MarketServer::MarketServer(QObject *parent)
    : QObject(parent)
    , m_instanceId(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

bool MarketServer::start(quint16 port, QString *error)
{
    QHttpServerConfiguration configuration = m_http.configuration();
    configuration.setMaximumBodySize(12 * 1024 * 1024);
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
    configuration.setKeepAliveTimeout(std::chrono::seconds(300));
#endif
    m_http.setConfiguration(configuration);

    m_http.route(QStringLiteral("/api/ping"),
                 QHttpServerRequest::Method::Get,
                 this,
                 []() {
                     QJsonObject object;
                     object.insert(QStringLiteral("ok"), true);
                     object.insert(QStringLiteral("service"), QStringLiteral("CampSwap"));
                     return QHttpServerResponse(object);
                 });

    m_http.route(QStringLiteral("/api/image/<arg>"),
                 QHttpServerRequest::Method::Get,
                 this,
                 [](const QString &fileName) -> QHttpServerResponse {
                     if (fileName.isEmpty()
                         || QFileInfo(fileName).fileName() != fileName) {
                         return QHttpServerResponse(
                             QHttpServerResponse::StatusCode::BadRequest);
                     }
                     const QString path = QDir(Utils::imagesDir()).filePath(fileName);
                     if (!QFileInfo::exists(path)) {
                         return QHttpServerResponse(
                             QHttpServerResponse::StatusCode::NotFound);
                     }
                     return QHttpServerResponse::fromFile(path);
                 });

    m_http.route(QStringLiteral("/api/thumb/<arg>"),
                 QHttpServerRequest::Method::Get,
                 this,
                 [](const QString &fileName) -> QHttpServerResponse {
                     if (fileName.isEmpty()
                         || QFileInfo(fileName).fileName() != fileName) {
                         return QHttpServerResponse(
                             QHttpServerResponse::StatusCode::BadRequest);
                     }
                     const QString original =
                         QDir(Utils::imagesDir()).filePath(fileName);
                     if (!QFileInfo::exists(original)) {
                         return QHttpServerResponse(
                             QHttpServerResponse::StatusCode::NotFound);
                     }
                     const QString thumb = Utils::ensureThumbnail(original);
                     const QString path = thumb.isEmpty() ? original : thumb;
                     return QHttpServerResponse::fromFile(path);
                 });

    m_http.route(QStringLiteral("/api/rpc"),
                 QHttpServerRequest::Method::Post,
                 this,
                 [this](const QHttpServerRequest &request) {
                     return QHttpServerResponse(handleRpc(request.body()));
                 });

    if (!m_tcpServer.listen(QHostAddress::Any, port)) {
        if (error) {
            *error = QStringLiteral("无法监听端口 %1：%2")
                         .arg(port)
                         .arg(m_tcpServer.errorString());
        }
        return false;
    }

    if (!m_http.bind(&m_tcpServer)) {
        if (error)
            *error = QStringLiteral("HTTP 服务绑定失败");
        m_tcpServer.close();
        return false;
    }

    m_port = m_tcpServer.serverPort();

    if (!m_discoverySocket) {
        m_discoverySocket = new QUdpSocket(this);
        if (m_discoverySocket->bind(QHostAddress::AnyIPv4,
                                    Utils::kDiscoveryPort,
                                    QUdpSocket::ShareAddress
                                        | QUdpSocket::ReuseAddressHint)) {
            connect(m_discoverySocket, &QUdpSocket::readyRead, this, [this]() {
                while (m_discoverySocket
                       && m_discoverySocket->hasPendingDatagrams()) {
                    QByteArray datagram;
                    datagram.resize(
                        int(m_discoverySocket->pendingDatagramSize()));
                    QHostAddress sender;
                    quint16 senderPort = 0;
                    const qint64 size = m_discoverySocket->readDatagram(
                        datagram.data(), datagram.size(), &sender, &senderPort);
                    if (size <= 0)
                        continue;
                    if (datagram.trimmed() != QByteArrayLiteral("CAMPSWAP_DISCOVER_V1"))
                        continue;
                    QJsonObject object;
                    object.insert(QStringLiteral("service"), QStringLiteral("CampSwap"));
                    object.insert(QStringLiteral("id"), m_instanceId);
                    object.insert(QStringLiteral("port"), int(m_port));
                    object.insert(QStringLiteral("name"), QHostInfo::localHostName());
                    m_discoverySocket->writeDatagram(
                        QJsonDocument(object).toJson(QJsonDocument::Compact),
                        sender,
                        senderPort);
                }
            });
        } else {
            qWarning().noquote()
                << QStringLiteral("局域网自动发现不可用：无法监听 UDP %1（%2）")
                       .arg(Utils::kDiscoveryPort)
                       .arg(m_discoverySocket->errorString());
        }
    }
    return true;
}

quint16 MarketServer::port() const
{
    return m_port;
}

QJsonObject MarketServer::handleRpc(const QByteArray &body)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return failResponse(QStringLiteral("请求数据格式错误"));

    const QJsonObject root = document.object();
    return dispatch(root.value(QStringLiteral("action")).toString(),
                    root.value(QStringLiteral("params")).toObject(),
                    root.value(QStringLiteral("token")).toString());
}

QJsonObject MarketServer::dispatch(const QString &action,
                                   const QJsonObject &params,
                                   const QString &token)
{
    if (action == QStringLiteral("login")) {
        const AuthManager::Result result =
            m_auth.login(params.value(QStringLiteral("studentId")).toString(),
                         params.value(QStringLiteral("password")).toString());
        if (!result.ok)
            return failResponse(result.message);

        const QString sessionToken =
            QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QString studentId =
            result.user.value(QStringLiteral("studentId")).toString();
        m_sessions.insert(sessionToken, Session{studentId, result.sessionSalt});

        QJsonObject response = okResponse(result.message);
        response.insert(QStringLiteral("token"), sessionToken);
        response.insert(QStringLiteral("user"),
                        QJsonObject::fromVariantMap(result.user));
        return response;
    }

    if (action == QStringLiteral("register")) {
        const AuthManager::Result result = m_auth.registerUser(
            params.value(QStringLiteral("studentId")).toString(),
            params.value(QStringLiteral("name")).toString(),
            params.value(QStringLiteral("password")).toString(),
            params.value(QStringLiteral("confirmPassword")).toString(),
            params.value(QStringLiteral("contact")).toString());
        return result.ok ? okResponse(result.message) : failResponse(result.message);
    }

    if (action == QStringLiteral("requestPasswordReset")) {
        return QJsonObject::fromVariantMap(PasswordRecovery::request(
            params.value("studentId").toString(), params.value("name").toString(),
            params.value("contact").toString()));
    }
    if (action == QStringLiteral("passwordResetStatus")) {
        return QJsonObject::fromVariantMap(PasswordRecovery::status(
            params.value("studentId").toString(), params.value("ticket").toString()));
    }
    if (action == QStringLiteral("resetPassword")) {
        return QJsonObject::fromVariantMap(PasswordRecovery::reset(
            params.value("studentId").toString(), params.value("ticket").toString(),
            params.value("newPassword").toString(), params.value("confirmPassword").toString()));
    }

    if (action == QStringLiteral("logout")) {
        m_sessions.remove(token);
        return okResponse(QStringLiteral("已退出登录"));
    }

    if (action == QStringLiteral("ping"))
        return okResponse();

    if (!m_sessions.contains(token))
        return failResponse(QStringLiteral("登录已失效，请重新登录"), true);

    const Session session = m_sessions.value(token);
    const QString sessionId = session.studentId;
    // Credential changes invalidate sessions even when another process resets the password.
    const QVariantMap user = m_auth.userById(sessionId, session.salt);
    if (user.isEmpty() || user.value(QStringLiteral("banned")).toBool()) {
        m_sessions.remove(token);
        return failResponse(QStringLiteral("账号状态异常，请重新登录"), true);
    }

    if (isAdminAction(action) && !user.value(QStringLiteral("isAdmin")).toBool())
        return failResponse(QStringLiteral("仅管理员可执行该操作"));

    if (isStudentAction(action) && user.value(QStringLiteral("isAdmin")).toBool())
        return failResponse(QStringLiteral("管理员账号不参与交易"));

    if (action == QStringLiteral("session"))
        return okResponse();

    if (action == QStringLiteral("home")) {
        const ProductManager::PageResult result = m_products.listApproved(
            params.value(QStringLiteral("keyword")).toString(),
            params.value(QStringLiteral("category")).toString(),
            params.value(QStringLiteral("sort")).toInt(0),
            params.value(QStringLiteral("page")).toInt(1),
            20);
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("items"),
                        QJsonArray::fromVariantList(result.items));
        response.insert(QStringLiteral("total"), result.total);
        response.insert(QStringLiteral("page"), result.page);
        response.insert(QStringLiteral("pageCount"), result.pageCount);
        return response;
    }

    if (action == QStringLiteral("productDetail")) {
        const QVariantMap product =
            m_products.detail(params.value(QStringLiteral("id")).toInt());
        if (product.isEmpty())
            return failResponse(QStringLiteral("商品不存在"));
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("product"),
                        QJsonObject::fromVariantMap(product));
        return response;
    }

    if (action == QStringLiteral("publishProduct")) {
        if (user.value(QStringLiteral("contact")).toString().trimmed().isEmpty())
            return failResponse(QStringLiteral("请先在个人中心填写联系方式"));

        QString error;
        const QString uploadPath = storeUploadedImage(params, &error);
        if (!error.isEmpty())
            return failResponse(error);

        double price = 0.0;
        if (!parsePrice(params.value(QStringLiteral("priceText")).toString(), &price)) {
            if (!uploadPath.isEmpty())
                QFile::remove(uploadPath);
            return failResponse(QStringLiteral("请输入有效的商品价格"));
        }

        const bool success = m_products.addProduct(
            sessionId,
            params.value(QStringLiteral("title")).toString(),
            price,
            params.value(QStringLiteral("category")).toString(),
            params.value(QStringLiteral("description")).toString(),
            uploadPath,
            &error);
        if (!uploadPath.isEmpty())
            QFile::remove(uploadPath);

        return success
                   ? okResponse(QStringLiteral("商品已提交审核，通过后将在首页展示"))
                   : failResponse(error);
    }

    if (action == QStringLiteral("updateProduct")) {
        QString error;
        const QString uploadPath = storeUploadedImage(params, &error);
        if (!error.isEmpty())
            return failResponse(error);

        double price = 0.0;
        if (!parsePrice(params.value(QStringLiteral("priceText")).toString(), &price)) {
            if (!uploadPath.isEmpty())
                QFile::remove(uploadPath);
            return failResponse(QStringLiteral("请输入有效的商品价格"));
        }

        const bool success = m_products.updateProduct(
            params.value(QStringLiteral("id")).toInt(),
            sessionId,
            params.value(QStringLiteral("title")).toString(),
            price,
            params.value(QStringLiteral("category")).toString(),
            params.value(QStringLiteral("description")).toString(),
            uploadPath,
            &error);
        if (!uploadPath.isEmpty())
            QFile::remove(uploadPath);

        return success
                   ? okResponse(QStringLiteral("商品已修改并重新提交审核"))
                   : failResponse(error);
    }

    if (action == QStringLiteral("deleteProduct")) {
        QString error;
        if (!m_products.deleteProduct(params.value(QStringLiteral("id")).toInt(),
                                      sessionId,
                                      &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("商品已删除"));
    }

    if (action == QStringLiteral("offlineProduct")) {
        QString error;
        if (!m_products.setOffline(params.value(QStringLiteral("id")).toInt(),
                                   sessionId,
                                   &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("商品已下架"));
    }

    if (action == QStringLiteral("resubmitProduct")) {
        QString error;
        if (!m_products.resubmitProduct(params.value(QStringLiteral("id")).toInt(),
                                        sessionId,
                                        &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("商品已重新提交审核"));
    }

    if (action == QStringLiteral("myProducts")) {
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("items"),
                        QJsonArray::fromVariantList(m_products.listBySeller(sessionId)));
        return response;
    }

    if (action == QStringLiteral("createOrder")) {
        QString error;
        if (!m_orders.createOrder(params.value(QStringLiteral("productId")).toInt(),
                                  sessionId,
                                  &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("预订单已生成，请通过联系方式与卖家当面交易"));
    }

    if (action == QStringLiteral("myOrders")) {
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("items"),
                        QJsonArray::fromVariantList(m_orders.listForUser(sessionId)));
        return response;
    }

    if (action == QStringLiteral("completeOrder")) {
        QString error;
        if (!m_orders.completeOrder(params.value(QStringLiteral("orderId")).toInt(),
                                    sessionId,
                                    &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("交易已完成，商品状态已更新为已售出"));
    }

    if (action == QStringLiteral("cancelOrder")) {
        QString error;
        if (!m_orders.cancelOrder(params.value(QStringLiteral("orderId")).toInt(),
                                  sessionId,
                                  &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("订单已取消，商品恢复在售"));
    }

    if (action == QStringLiteral("deleteOrder")) {
        QString error;
        if (!m_orders.deleteOrder(params.value(QStringLiteral("orderId")).toInt(), sessionId, &error))
            return failResponse(error);
        return okResponse(QStringLiteral("订单已删除"));
    }

    if (action == QStringLiteral("sendMessage")) {
        int messageId = 0;
        QString error;
        if (!m_messages.sendMessage(sessionId,
                                    params.value(QStringLiteral("recipientId")).toString(),
                                    params.value(QStringLiteral("content")).toString(),
                                    params.value(QStringLiteral("clientId")).toString(),
                                    &messageId,
                                    &error)) {
            return failResponse(error);
        }
        QJsonObject response = okResponse(QStringLiteral("消息已发送"));
        response.insert(QStringLiteral("messageId"), messageId);
        return response;
    }

    if (action == QStringLiteral("deleteMessage")) {
        QString error;
        if (!m_messages.deleteMessage(sessionId, params.value(QStringLiteral("messageId")).toInt(),
                                      &error))
            return failResponse(error);
        return okResponse(QStringLiteral("私信已删除"));
    }

    if (action == QStringLiteral("deleteConversation")) {
        QString error;
        if (!m_messages.deleteConversation(sessionId,
                                           params.value(QStringLiteral("peerId")).toString(),
                                           params.value(QStringLiteral("throughId")).toInt(),
                                           &error))
            return failResponse(error);
        return okResponse(QStringLiteral("会话已删除"));
    }

    if (action == QStringLiteral("conversations")) {
        QJsonObject response = okResponse();
        response.insert(
            QStringLiteral("items"),
            QJsonArray::fromVariantList(m_messages.conversations(sessionId)));
        return response;
    }

    if (action == QStringLiteral("messages")) {
        const QString peerId =
            params.value(QStringLiteral("peerId")).toString();
        const QVariantMap peer = m_messages.peerInfo(sessionId, peerId);
        if (peer.isEmpty())
            return failResponse(QStringLiteral("用户不存在"));
        QJsonObject response = okResponse();
        response.insert(
            QStringLiteral("items"),
            QJsonArray::fromVariantList(m_messages.messages(
                sessionId, peerId, params.value(QStringLiteral("afterId")).toInt(0))));
        response.insert(QStringLiteral("peer"),
                        QJsonObject::fromVariantMap(peer));
        response.insert(
            QStringLiteral("context"),
            QJsonObject::fromVariantMap(
                m_messages.conversationContext(sessionId, peerId)));
        return response;
    }

    if (action == QStringLiteral("setConversationContext")) {
        const QString peerId =
            params.value(QStringLiteral("peerId")).toString();
        const int productId =
            params.value(QStringLiteral("productId")).toInt();
        if (m_messages.peerInfo(sessionId, peerId).isEmpty())
            return failResponse(QStringLiteral("用户不存在"));
        if (!m_messages.setContext(sessionId, peerId, productId))
            return failResponse(QStringLiteral("商品信息无效"));
        QJsonObject response = okResponse();
        response.insert(
            QStringLiteral("context"),
            QJsonObject::fromVariantMap(
                m_messages.conversationContext(sessionId, peerId)));
        return response;
    }

    if (action == QStringLiteral("markConversationRead")) {
        const int updated = m_messages.markRead(
            sessionId, params.value(QStringLiteral("peerId")).toString());
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("updated"), updated);
        return response;
    }

    if (action == QStringLiteral("adminData")) {
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("passwordResets"),
                        QJsonArray::fromVariantList(PasswordRecovery::pending()));
        response.insert(
            QStringLiteral("pending"),
            QJsonArray::fromVariantList(m_products.listPending()));
        response.insert(
            QStringLiteral("users"),
            QJsonArray::fromVariantList(
                m_admin.listUsers(params.value(QStringLiteral("keyword")).toString())));
        return response;
    }

    if (action == QStringLiteral("reviewPasswordReset")) {
        if (!params.value("approve").isBool())
            return failResponse(QStringLiteral("请选择审核结果"));
        return QJsonObject::fromVariantMap(PasswordRecovery::review(
            sessionId, params.value("id").toInt(), params.value("approve").toBool()));
    }

    if (action == QStringLiteral("adminUsers")) {
        QJsonObject response = okResponse();
        response.insert(
            QStringLiteral("items"),
            QJsonArray::fromVariantList(
                m_admin.listUsers(params.value(QStringLiteral("keyword")).toString())));
        return response;
    }

    if (action == QStringLiteral("approveProduct")) {
        QString error;
        if (!m_products.approveProduct(params.value(QStringLiteral("id")).toInt(),
                                       &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("商品审核通过，已上架展示"));
    }

    if (action == QStringLiteral("rejectProduct")) {
        QString error;
        if (!m_products.rejectProduct(params.value(QStringLiteral("id")).toInt(),
                                      params.value(QStringLiteral("reason")).toString(),
                                      &error)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("商品已驳回，卖家可查看驳回理由"));
    }

    if (action == QStringLiteral("banUser")) {
        const QString targetId =
            params.value(QStringLiteral("studentId")).toString();
        if (targetId == sessionId)
            return failResponse(QStringLiteral("不能封禁当前登录账号"));

        const bool banned = params.value(QStringLiteral("banned")).toBool();
        QString error;
        if (!m_admin.setUserBanned(targetId, banned, &error))
            return failResponse(error);
        return okResponse(banned
                              ? QStringLiteral("账号已封禁，其在售商品已全部下架")
                              : QStringLiteral("账号已解除封禁"));
    }

    if (action == QStringLiteral("stats")) {
        QJsonObject response = okResponse();
        response.insert(QStringLiteral("stats"),
                        QJsonObject::fromVariantMap(m_admin.statistics()));
        return response;
    }

    if (action == QStringLiteral("updateProfile")) {
        QString error;
        if (!m_auth.updateProfile(sessionId,
                                  params.value(QStringLiteral("name")).toString(),
                                  params.value(QStringLiteral("contact")).toString(),
                                  &error)) {
            return failResponse(error);
        }
        QJsonObject response = okResponse(QStringLiteral("个人信息已保存"));
        response.insert(QStringLiteral("user"),
                        QJsonObject::fromVariantMap(m_auth.userById(sessionId)));
        return response;
    }

    if (action == QStringLiteral("changePassword")) {
        QString error;
        if (!m_auth.changePassword(
                sessionId,
                params.value(QStringLiteral("oldPassword")).toString(),
                params.value(QStringLiteral("newPassword")).toString(),
                params.value(QStringLiteral("confirmPassword")).toString(),
                &error, &m_sessions[token].salt)) {
            return failResponse(error);
        }
        return okResponse(QStringLiteral("密码修改成功"));
    }

    return failResponse(QStringLiteral("未知的请求类型"));
}
