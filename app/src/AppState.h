#ifndef APPSTATE_H
#define APPSTATE_H

#include <QObject>
#include <QVariantList>

class AppState : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList routePoints READ routePoints WRITE setRoutePoints NOTIFY routePointsChanged)

public:
    explicit AppState(QObject *parent = nullptr);

    QVariantList routePoints() const;
    void setRoutePoints(const QVariantList &routePoints);

signals:
    void routePointsChanged();

private:
    QVariantList m_routePoints;
};

#endif // APPSTATE_H
