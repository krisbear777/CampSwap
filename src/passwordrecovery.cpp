#include "passwordrecovery.h"
#include "database.h"
#include "utils.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSqlQuery>

namespace PasswordRecovery {
namespace {
constexpr int requestLifetime = 24 * 60 * 60;
constexpr int approvalLifetime = 30 * 60;

QVariantMap result(bool ok, const QString &message)
{
    return {{"ok", ok}, {"message", message}};
}

QByteArray ticketHash(const QString &ticket)
{
    return QCryptographicHash::hash(ticket.trimmed().toUtf8(), QCryptographicHash::Sha256);
}
}

QVariantMap request(const QString &studentId, const QString &name, const QString &contact)
{
    const QString id = studentId.trimmed();
    static const QRegularExpression idPattern(QStringLiteral("^[0-9]{6,12}$"));
    if (!idPattern.match(id).hasMatch() || name.trimmed().isEmpty()
        || name.trimmed().size() > 30 || contact.trimmed().size() > 100)
        return result(false, QStringLiteral("请填写有效的学号和注册信息"));

    const qint64 now = Utils::nowSeconds();
    const QString ticket = Utils::generateSalt(); // 128 random bits, shown only to the applicant.
    QSqlQuery query(Database::instance().db());
    // A repeat request must never displace another applicant's active ticket.
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO password_resets(student_id, ticket_hash, status, created_at, expires_at) "
        "SELECT u.student_id, ?, 'pending', ?, ? FROM users u "
        "JOIN registration_details d ON d.student_id = u.student_id "
        "WHERE u.student_id = ? AND u.role = 0 AND u.banned = 0 AND d.name = ? AND d.contact = ? "
        "AND NOT EXISTS (SELECT 1 FROM password_resets r WHERE r.student_id = u.student_id "
        "AND r.status != 'rejected' AND r.expires_at > ?)"));
    query.addBindValue(ticketHash(ticket));
    query.addBindValue(now);
    query.addBindValue(now + requestLifetime);
    query.addBindValue(id);
    query.addBindValue(name.trimmed());
    query.addBindValue(Utils::nonNullText(contact.trimmed()));
    query.addBindValue(now);
    if (!query.exec())
        return result(false, QStringLiteral("申请提交失败，请稍后重试"));
    if (query.numRowsAffected() != 1)
        return result(false, QStringLiteral("请核对注册资料和账号状态。如已有申请，请使用原凭证查询进度。"));

    QVariantMap response = result(true, QStringLiteral("申请已提交，请保存找回凭证"));
    response.insert("id", query.lastInsertId());
    response.insert("ticket", ticket);
    return response;
}

QVariantMap status(const QString &studentId, const QString &ticket)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT id, status, expires_at FROM password_resets WHERE student_id = ? AND ticket_hash = ?"));
    query.addBindValue(studentId.trimmed());
    query.addBindValue(ticketHash(ticket));
    if (!query.exec() || !query.next())
        return result(false, QStringLiteral("学号或凭证无效，请检查后重试"));
    const qint64 expires = query.value(2).toLongLong();
    if (expires <= Utils::nowSeconds())
        return result(false, QStringLiteral("申请已过期，请重新申请"));

    const QString state = query.value(1).toString();
    QVariantMap response = result(true, state == "approved"
        ? QStringLiteral("审核通过，请在 %1 前设置新密码").arg(Utils::formatDateTime(expires))
        : state == "pending" ? QStringLiteral("等待管理员审核，申请有效期至 %1").arg(Utils::formatDateTime(expires))
                              : QStringLiteral("申请未通过，请核实身份后重新申请"));
    response.insert("id", query.value(0));
    response.insert("status", state);
    return response;
}

QVariantList pending()
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT r.id, r.student_id, d.name, d.contact, r.created_at FROM password_resets r "
        "JOIN registration_details d ON d.student_id = r.student_id "
        "WHERE r.status = 'pending' AND r.expires_at > ? ORDER BY r.id"));
    query.addBindValue(Utils::nowSeconds());
    QVariantList requests;
    if (query.exec()) {
        while (query.next()) {
            requests.append(QVariantMap{{"id", query.value(0)}, {"studentId", query.value(1)},
                                        {"name", query.value(2)}, {"contact", query.value(3)},
                                        {"createdAt", Utils::formatDateTime(query.value(4).toLongLong())}});
        }
    }
    return requests;
}

QVariantMap review(const QString &adminId, int requestId, bool approve)
{
    QSqlQuery admin(Database::instance().db());
    admin.prepare(QStringLiteral("SELECT password_hash, salt FROM users "
                                 "WHERE student_id = ? AND role = 1 AND banned = 0"));
    admin.addBindValue(adminId);
    if (!admin.exec() || !admin.next())
        return result(false, QStringLiteral("仅管理员可审核找回申请"));
    if (approve && admin.value(0).toString() == Utils::hashPassword(
                       Database::initialAdminPassword(), admin.value(1).toString()))
        return result(false, QStringLiteral("请先在个人中心修改管理员初始密码，再通过找回申请"));
    admin.finish();

    const qint64 now = Utils::nowSeconds();
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "UPDATE password_resets SET status = ?, expires_at = ? "
        "WHERE id = ? AND status = 'pending' AND expires_at > ?"));
    query.addBindValue(approve ? QStringLiteral("approved") : QStringLiteral("rejected"));
    query.addBindValue(now + (approve ? approvalLifetime : requestLifetime));
    query.addBindValue(requestId);
    query.addBindValue(now);
    if (!query.exec() || query.numRowsAffected() != 1)
        return result(false, QStringLiteral("申请已处理或已失效，请刷新列表"));
    return result(true, approve ? QStringLiteral("审核通过，申请人可在 30 分钟内重置密码")
                                : QStringLiteral("已驳回找回申请"));
}

QVariantMap reset(const QString &studentId, const QString &ticket,
                  const QString &password, const QString &confirmation)
{
    if (password.size() < 6 || password.size() > 64)
        return result(false, QStringLiteral("新密码长度需为 6-64 位"));
    if (password != confirmation)
        return result(false, QStringLiteral("两次输入的新密码不一致"));

    const QString salt = Utils::generateSalt();
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "UPDATE users SET password_hash = ?, salt = ?, failed_attempts = 0, lock_until = 0 "
        "WHERE student_id = ? AND role = 0 AND banned = 0 AND EXISTS ("
        "SELECT 1 FROM password_resets WHERE student_id = users.student_id "
        "AND ticket_hash = ? AND status = 'approved' AND expires_at > ?)"));
    query.addBindValue(Utils::hashPassword(password, salt));
    query.addBindValue(salt);
    query.addBindValue(studentId.trimmed());
    query.addBindValue(ticketHash(ticket));
    query.addBindValue(Utils::nowSeconds());
    if (!query.exec() || query.numRowsAffected() != 1)
        return result(false, QStringLiteral("申请未通过审核或凭证已失效，请重新查询"));
    return result(true, QStringLiteral("密码已重置，请用新密码登录"));
}
}
