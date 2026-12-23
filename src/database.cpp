#include "database.h"
#include "utils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {
const char *kConnectionName = "campswap_connection";
}

Database &Database::instance()
{
    static Database database;
    return database;
}

bool Database::init(QString *error)
{
    if (!Utils::ensureDataDirs(error))
        return false;

    m_path = Utils::dataDir() + QStringLiteral("/marketplace.db");

    QSqlDatabase database;
    if (QSqlDatabase::contains(QString::fromLatin1(kConnectionName)))
        database = QSqlDatabase::database(QString::fromLatin1(kConnectionName));
    else
        database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                             QString::fromLatin1(kConnectionName));

    if (!database.isOpen()) {
        database.setDatabaseName(m_path);
        if (!database.open()) {
            if (error)
                *error = QStringLiteral("数据库打开失败：%1").arg(database.lastError().text());
            return false;
        }
    }

    QSqlQuery pragma(database);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout = 5000"));

    if (!createSchema(error))
        return false;
    if (!seedAdmin(error))
        return false;
    return true;
}

QSqlDatabase Database::db() const
{
    return QSqlDatabase::database(QString::fromLatin1(kConnectionName));
}

QString Database::databasePath() const
{
    return m_path;
}

bool Database::createSchema(QString *error)
{
    QSqlQuery query(db());
    const QStringList statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS users ("
            "student_id TEXT PRIMARY KEY,"
            "name TEXT NOT NULL,"
            "password_hash TEXT NOT NULL,"
            "salt TEXT NOT NULL,"
            "contact TEXT NOT NULL DEFAULT '',"
            "role INTEGER NOT NULL DEFAULT 0,"
            "banned INTEGER NOT NULL DEFAULT 0,"
            "failed_attempts INTEGER NOT NULL DEFAULT 0,"
            "lock_until INTEGER NOT NULL DEFAULT 0,"
            "created_at INTEGER NOT NULL DEFAULT 0"
            ")"),
        // Preserve registration details independently of later profile edits.
        // For accounts predating this table the current profile is the only snapshot.
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS registration_details ("
            "student_id TEXT PRIMARY KEY REFERENCES users(student_id) ON DELETE CASCADE,"
            "name TEXT NOT NULL, contact TEXT NOT NULL)"),
        QStringLiteral(
            "CREATE TRIGGER IF NOT EXISTS save_registration_details AFTER INSERT ON users "
            "WHEN NEW.role = 0 BEGIN "
            "INSERT INTO registration_details VALUES(NEW.student_id, NEW.name, NEW.contact); END"),
        QStringLiteral(
            "INSERT OR IGNORE INTO registration_details(student_id, name, contact) "
            "SELECT student_id, name, contact FROM users WHERE role = 0"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS password_resets ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "student_id TEXT NOT NULL UNIQUE REFERENCES users(student_id) ON DELETE CASCADE,"
            "ticket_hash BLOB NOT NULL,"
            "status TEXT NOT NULL CHECK(status IN ('pending','approved','rejected')),"
            "created_at INTEGER NOT NULL, expires_at INTEGER NOT NULL)"),
        // Consume the ticket in the same statement that changes the password.
        QStringLiteral(
            "CREATE TRIGGER IF NOT EXISTS invalidate_password_reset "
            "AFTER UPDATE OF password_hash, banned, role ON users BEGIN "
            "DELETE FROM password_resets WHERE student_id = NEW.student_id; END"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS products ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "title TEXT NOT NULL,"
            "price REAL NOT NULL,"
            "category TEXT NOT NULL,"
            "description TEXT NOT NULL DEFAULT '',"
            "image_path TEXT NOT NULL DEFAULT '',"
            "original_size INTEGER NOT NULL DEFAULT 0,"
            "stored_size INTEGER NOT NULL DEFAULT 0,"
            "seller_id TEXT NOT NULL,"
            "status INTEGER NOT NULL DEFAULT 0,"
            "reject_reason TEXT NOT NULL DEFAULT '',"
            "created_at INTEGER NOT NULL DEFAULT 0,"
            "updated_at INTEGER NOT NULL DEFAULT 0,"
            "FOREIGN KEY(seller_id) REFERENCES users(student_id)"
            ")"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS orders ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "product_id INTEGER NOT NULL,"
            "buyer_id TEXT NOT NULL,"
            "seller_id TEXT NOT NULL,"
            "status INTEGER NOT NULL DEFAULT 0,"
            "created_at INTEGER NOT NULL DEFAULT 0,"
            "completed_at INTEGER NOT NULL DEFAULT 0,"
            "FOREIGN KEY(product_id) REFERENCES products(id),"
            "FOREIGN KEY(buyer_id) REFERENCES users(student_id),"
            "FOREIGN KEY(seller_id) REFERENCES users(student_id)"
            ")"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS deleted_orders ("
            "user_id TEXT NOT NULL REFERENCES users(student_id) ON DELETE CASCADE,"
            "order_id INTEGER NOT NULL REFERENCES orders(id) ON DELETE CASCADE,"
            "PRIMARY KEY(user_id, order_id))"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS conversation_contexts ("
            "user_a TEXT NOT NULL,"
            "user_b TEXT NOT NULL,"
            "product_id INTEGER NOT NULL,"
            "updated_at INTEGER NOT NULL DEFAULT 0,"
            "PRIMARY KEY(user_a, user_b),"
            "FOREIGN KEY(user_a) REFERENCES users(student_id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_b) REFERENCES users(student_id) ON DELETE CASCADE,"
            "FOREIGN KEY(product_id) REFERENCES products(id) ON DELETE CASCADE"
            ")"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS messages ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "sender_id TEXT NOT NULL,"
            "receiver_id TEXT NOT NULL,"
            "content TEXT NOT NULL,"
            "client_id TEXT NOT NULL DEFAULT '',"
            "created_at INTEGER NOT NULL DEFAULT 0,"
            "read_at INTEGER NOT NULL DEFAULT 0,"
            "FOREIGN KEY(sender_id) REFERENCES users(student_id) ON DELETE CASCADE,"
            "FOREIGN KEY(receiver_id) REFERENCES users(student_id) ON DELETE CASCADE"
            ")"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS deleted_messages ("
            "user_id TEXT NOT NULL REFERENCES users(student_id) ON DELETE CASCADE,"
            "message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
            "PRIMARY KEY(user_id, message_id))"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_products_status ON products(status)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_products_seller ON products(seller_id)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_orders_buyer ON orders(buyer_id)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_orders_seller ON orders(seller_id)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_messages_sender ON messages(sender_id, receiver_id, id)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_messages_receiver ON messages(receiver_id, sender_id, id)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_messages_receiver_read ON messages(receiver_id, read_at)"),
        QStringLiteral(
            "CREATE UNIQUE INDEX IF NOT EXISTS idx_messages_client ON messages(sender_id, client_id) "
            "WHERE client_id <> ''")
    };

    for (const QString &statement : statements) {
        if (!query.exec(statement)) {
            if (error)
                *error = QStringLiteral("创建数据表失败：%1").arg(query.lastError().text());
            return false;
        }
    }
    return true;
}

bool Database::seedAdmin(QString *error)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM users WHERE role = 1"));
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("检查管理员账号失败");
        return false;
    }
    if (query.value(0).toInt() > 0)
        return true;

    const QString salt = Utils::generateSalt();
    const QString hash = Utils::hashPassword(initialAdminPassword(), salt);

    QSqlQuery insert(db());
    insert.prepare(QStringLiteral(
        "INSERT INTO users(student_id, name, password_hash, salt, contact, role, "
        "banned, failed_attempts, lock_until, created_at) "
        "VALUES(?, ?, ?, ?, ?, 1, 0, 0, 0, ?)"));
    insert.addBindValue(QStringLiteral("admin"));
    insert.addBindValue(QStringLiteral("系统管理员"));
    insert.addBindValue(hash);
    insert.addBindValue(salt);
    insert.addBindValue(QStringLiteral("系统后台"));
    insert.addBindValue(Utils::nowSeconds());
    if (!insert.exec()) {
        if (error)
            *error = QStringLiteral("创建管理员账号失败：%1").arg(insert.lastError().text());
        return false;
    }
    return true;
}
