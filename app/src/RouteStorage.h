#ifndef ROUTESTORAGE_H
#define ROUTESTORAGE_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class RouteStorage : public QObject
{
    Q_OBJECT
public:
    explicit RouteStorage(QObject *parent = nullptr);

    Q_INVOKABLE QVariantList standardDirectories() const;
    Q_INVOKABLE QString defaultDirectory() const;
    Q_INVOKABLE QString suggestedFileName() const;
    Q_INVOKABLE QVariantList listRouteFiles(const QString &directoryPath) const;
    Q_INVOKABLE QVariantMap saveRoutePoints(const QVariantList &points,
                                            const QString &directoryPath,
                                            const QString &fileName);
    Q_INVOKABLE QVariantMap loadRoutePoints(const QString &filePath);

signals:
    void infoMessage(const QString &message);
    void lastErrorChanged(const QString &message);

private:
    QString normalizeDirectory(const QString &directoryPath) const;
    QString normalizeFileName(const QString &fileName) const;
};

#endif // ROUTESTORAGE_H
