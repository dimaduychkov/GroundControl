#include "RouteStorage.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

RouteStorage::RouteStorage(QObject *parent)
    : QObject(parent)
{
}

QString RouteStorage::normalizeDirectory(const QString &directoryPath) const
{
    QString path = directoryPath.trimmed();
    if (path.isEmpty())
        path = defaultDirectory();
    return QDir::cleanPath(path);
}

QString RouteStorage::normalizeFileName(const QString &fileName) const
{
    QString normalized = fileName.trimmed();
    if (normalized.isEmpty())
        normalized = suggestedFileName();
    if (!normalized.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive))
        normalized += QStringLiteral(".json");
    return normalized;
}

QVariantList RouteStorage::standardDirectories() const
{
    QVariantList result;

    const auto appendIfValid = [&result](const QString &name, const QString &path) {
        if (path.isEmpty())
            return;
        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("path"), QDir::cleanPath(path));
        result.append(item);
    };

    appendIfValid(QStringLiteral("Документы"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    appendIfValid(QStringLiteral("Загрузки"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    appendIfValid(QStringLiteral("Данные приложения"), QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    appendIfValid(QStringLiteral("Домашняя папка"), QDir::homePath());

    return result;
}

QString RouteStorage::defaultDirectory() const
{
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!documents.isEmpty())
        return QDir::cleanPath(documents);

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty())
        return QDir::cleanPath(appData);

    return QDir::cleanPath(QDir::homePath());
}

QString RouteStorage::suggestedFileName() const
{
    return QStringLiteral("route_%1.json")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
}

QVariantList RouteStorage::listRouteFiles(const QString &directoryPath) const
{
    QVariantList result;

    const QString normalizedDir = normalizeDirectory(directoryPath);
    QDir dir(normalizedDir);
    if (!dir.exists())
        return result;

    const QFileInfoList files = dir.entryInfoList(QStringList() << QStringLiteral("*.json"),
                                                  QDir::Files,
                                                  QDir::Time | QDir::Reversed);

    for (const QFileInfo &info : files) {
        QVariantMap item;
        item.insert(QStringLiteral("fileName"), info.fileName());
        item.insert(QStringLiteral("filePath"), info.absoluteFilePath());
        item.insert(QStringLiteral("modified"), info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
        result.append(item);
    }

    return result;
}

QVariantMap RouteStorage::saveRoutePoints(const QVariantList &points,
                                          const QString &directoryPath,
                                          const QString &fileName)
{
    QVariantMap result;
    const QString normalizedDir = normalizeDirectory(directoryPath);
    const QString normalizedFileName = normalizeFileName(fileName);

    QDir dir(normalizedDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        const QString message = QStringLiteral("Не удалось создать папку: %1").arg(normalizedDir);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    QJsonArray jsonPoints;
    for (const QVariant &variantPoint : points) {
        const QVariantMap point = variantPoint.toMap();
        if (!point.contains(QStringLiteral("latitude")) || !point.contains(QStringLiteral("longitude")))
            continue;

        QJsonObject jsonPoint;
        jsonPoint.insert(QStringLiteral("latitude"), point.value(QStringLiteral("latitude")).toDouble());
        jsonPoint.insert(QStringLiteral("longitude"), point.value(QStringLiteral("longitude")).toDouble());
        jsonPoints.append(jsonPoint);
    }

    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("groundcontrol_route"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("savedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    root.insert(QStringLiteral("points"), jsonPoints);

    const QString fullPath = dir.filePath(normalizedFileName);
    QFile file(fullPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString message = QStringLiteral("Не удалось открыть файл для записи: %1").arg(fullPath);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();

    const QString message = QStringLiteral("Маршрут сохранён: %1").arg(fullPath);
    emit infoMessage(message);
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("message"), message);
    result.insert(QStringLiteral("filePath"), fullPath);
    return result;
}

QVariantMap RouteStorage::loadRoutePoints(const QString &filePath)
{
    QVariantMap result;
    const QString normalizedPath = QDir::cleanPath(filePath.trimmed());
    QFile file(normalizedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        const QString message = QStringLiteral("Не удалось открыть файл: %1").arg(normalizedPath);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();

    if (parseError.error != QJsonParseError::NoError) {
        const QString message = QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString());
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    if (!document.isObject()) {
        const QString message = QStringLiteral("Файл маршрута имеет неверный формат: %1").arg(normalizedPath);
        emit lastErrorChanged(message);
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("message"), message);
        return result;
    }

    const QJsonObject root = document.object();
    const QJsonArray points = root.value(QStringLiteral("points")).toArray();

    QVariantList routePoints;
    for (const QJsonValue &value : points) {
        if (!value.isObject())
            continue;
        const QJsonObject pointObj = value.toObject();
        QVariantMap point;
        point.insert(QStringLiteral("latitude"), pointObj.value(QStringLiteral("latitude")).toDouble());
        point.insert(QStringLiteral("longitude"), pointObj.value(QStringLiteral("longitude")).toDouble());
        routePoints.append(point);
    }

    const QString message = QStringLiteral("Маршрут загружен: %1").arg(normalizedPath);
    emit infoMessage(message);
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("message"), message);
    result.insert(QStringLiteral("points"), routePoints);
    return result;
}
