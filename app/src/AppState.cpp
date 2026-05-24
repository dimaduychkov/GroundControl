#include "AppState.h"

AppState::AppState(QObject *parent)
    : QObject(parent)
{
}

QVariantList AppState::routePoints() const
{
    return m_routePoints;
}

void AppState::setRoutePoints(const QVariantList &routePoints)
{
    if (m_routePoints == routePoints)
        return;

    m_routePoints = routePoints;
    emit routePointsChanged();
}
