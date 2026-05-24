#ifndef LINKMANAGER_H
#define LINKMANAGER_H

#include <QObject>
#include <QHostAddress>
#include <QUdpSocket>
#include <QTimer>
#include <QVariantList>
#include <QVector>

extern "C" {
#include "common/mavlink.h"
}

class LinkManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(double lat READ lat NOTIFY telemetryChanged)
    Q_PROPERTY(double lon READ lon NOTIFY telemetryChanged)
    Q_PROPERTY(double alt READ alt NOTIFY telemetryChanged)
    Q_PROPERTY(double groundspeed READ groundspeed NOTIFY telemetryChanged)
    Q_PROPERTY(int battery READ battery NOTIFY telemetryChanged)

public:
    explicit LinkManager(QObject *parent = nullptr);

    Q_INVOKABLE bool connectUdp(const QString &host, int remotePort, int localPort);
    Q_INVOKABLE void disconnectLink();

    Q_INVOKABLE void sendArm(bool arm);
    Q_INVOKABLE void sendTakeoff(double altitudeMeters);
    Q_INVOKABLE void sendLand();
    Q_INVOKABLE void sendChangeSpeed(double speedMps);
    Q_INVOKABLE void sendChangeAltitude(double altitudeMeters);
    Q_INVOKABLE bool sendRoutePoints(const QVariantList &points, double altitudeMeters);

    bool connected() const { return m_connected; }

    double lat() const { return m_lat; }
    double lon() const { return m_lon; }
    double alt() const { return m_alt; }
    double groundspeed() const { return m_groundspeed; }
    int battery() const { return m_battery; }

signals:
    void connectedChanged();
    void telemetryChanged();
    void lastErrorChanged(const QString &message);
    void infoMessage(const QString &message);
    void waypointReached(int index);

private slots:
    void onUdpReadyRead();
    void sendHeartbeat();
    void onConnectionAttemptTimeout();
    void onLinkWatchdogTimeout();

private:
    struct MissionPoint {
        int32_t latInt = 0;
        int32_t lonInt = 0;
        float altMeters = 0.0f;
    };

    void handleBytes(const QByteArray &bytes);
    void sendMavlinkMessage(const mavlink_message_t &msg);
    void markLinkAlive(uint8_t sysId, uint8_t compId);
    void setConnected(bool connected);
    void resetMissionUpload();
    void sendMissionCount();
    void sendMissionItem(int seq);

private:
    bool m_connected = false;

    QUdpSocket m_udp;
    QHostAddress m_remoteAddr;
    quint16 m_remotePort = 0;
    quint16 m_localPort = 0;

    QTimer m_heartbeatTimer;
    QTimer m_connectionAttemptTimer;
    QTimer m_linkWatchdogTimer;

    mavlink_status_t m_mavStatus {};
    mavlink_message_t m_mavMsg {};

    uint8_t m_targetSysId = 1;
    uint8_t m_targetCompId = 1;
    bool m_connectionAttemptActive = false;

    bool m_missionUploadActive = false;
    QVector<MissionPoint> m_pendingMissionPoints;

    double m_lat = 0.0;
    double m_lon = 0.0;
    double m_alt = 0.0;
    double m_groundspeed = 0.0;
    int m_battery = -1;
};

#endif
