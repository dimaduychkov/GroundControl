#include "LinkManager.h"

#include <QDebug>
#include <QVariantMap>
#include <QtMath>

static constexpr uint8_t SYS_ID_GCS     = 255;
static constexpr uint8_t COMP_ID_GCS    = MAV_COMP_ID_MISSIONPLANNER;
static constexpr uint8_t SYS_ID_TARGET  = 1;
static constexpr uint8_t COMP_ID_TARGET = 1;

LinkManager::LinkManager(QObject *parent) : QObject(parent) {
    connect(&m_udp, &QUdpSocket::readyRead, this, &LinkManager::onUdpReadyRead);

    m_heartbeatTimer.setInterval(1000);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &LinkManager::sendHeartbeat);

    m_connectionAttemptTimer.setInterval(3000);
    m_connectionAttemptTimer.setSingleShot(true);
    connect(&m_connectionAttemptTimer, &QTimer::timeout, this, &LinkManager::onConnectionAttemptTimeout);

    m_linkWatchdogTimer.setInterval(3000);
    m_linkWatchdogTimer.setSingleShot(true);
    connect(&m_linkWatchdogTimer, &QTimer::timeout, this, &LinkManager::onLinkWatchdogTimeout);
}

bool LinkManager::connectUdp(const QString &host, int remotePort, int localPort) {
    disconnectLink();

    m_remoteAddr = QHostAddress(host);
    m_remotePort = static_cast<quint16>(remotePort);
    m_localPort  = static_cast<quint16>(localPort);
    m_targetSysId = SYS_ID_TARGET;
    m_targetCompId = COMP_ID_TARGET;

    if (!m_remoteAddr.isNull() && m_remoteAddr.protocol() == QAbstractSocket::UnknownNetworkLayerProtocol) {
        emit lastErrorChanged("Некорректный IP/host для UDP");
        return false;
    }

    if (!m_udp.bind(QHostAddress::AnyIPv4, m_localPort,
                    QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        emit lastErrorChanged(QString("UDP bind failed: %1").arg(m_udp.errorString()));
        return false;
    }

    m_connectionAttemptActive = true;
    m_connectionAttemptTimer.start();
    m_heartbeatTimer.start();
    sendHeartbeat();

    emit infoMessage(QString("Пробуем подключиться к %1:%2").arg(host).arg(remotePort));
    return true;
}

void LinkManager::disconnectLink() {
    m_heartbeatTimer.stop();
    m_connectionAttemptTimer.stop();
    m_linkWatchdogTimer.stop();
    m_connectionAttemptActive = false;
    resetMissionUpload();

    if (m_udp.state() == QAbstractSocket::BoundState) {
        m_udp.close();
    }

    setConnected(false);
}

void LinkManager::setConnected(bool connected) {
    if (m_connected == connected)
        return;

    m_connected = connected;
    emit connectedChanged();
}

void LinkManager::sendMavlinkMessage(const mavlink_message_t &msg) {
    uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
    const uint16_t len = mavlink_msg_to_send_buffer(buffer, &msg);

    qDebug() << "[MAVLINK TX]" << "msgid=" << msg.msgid
             << "sys=" << msg.sysid << "comp=" << msg.compid
             << "len=" << len;

    if (m_udp.state() == QAbstractSocket::BoundState) {
        m_udp.writeDatagram(reinterpret_cast<const char*>(buffer), len, m_remoteAddr, m_remotePort);
    }
}

void LinkManager::sendHeartbeat() {
    mavlink_message_t msg;
    mavlink_msg_heartbeat_pack(
        SYS_ID_GCS,
        COMP_ID_GCS,
        &msg,
        MAV_TYPE_GCS,
        MAV_AUTOPILOT_INVALID,
        0,
        0,
        MAV_STATE_ACTIVE
    );
    sendMavlinkMessage(msg);
}

void LinkManager::markLinkAlive(uint8_t sysId, uint8_t compId) {
    if (sysId != SYS_ID_GCS) {
        m_targetSysId = sysId;
        m_targetCompId = compId;
    }

    m_connectionAttemptActive = false;
    m_connectionAttemptTimer.stop();
    m_linkWatchdogTimer.start();
    setConnected(true);
}

void LinkManager::onConnectionAttemptTimeout() {
    if (!m_connectionAttemptActive || m_connected)
        return;

    emit lastErrorChanged(
        QString("Не удалось установить связь с %1:%2 (локальный порт %3)")
            .arg(m_remoteAddr.toString())
            .arg(m_remotePort)
            .arg(m_localPort)
    );
}

void LinkManager::onLinkWatchdogTimeout() {
    if (!m_connected)
        return;

    setConnected(false);
    emit lastErrorChanged("Связь с дроном потеряна");
}

void LinkManager::sendArm(bool arm) {
    mavlink_message_t msg;
    mavlink_msg_command_long_pack(
        SYS_ID_GCS, COMP_ID_GCS, &msg,
        m_targetSysId, m_targetCompId,
        MAV_CMD_COMPONENT_ARM_DISARM,
        0,
        arm ? 1.0f : 0.0f,
        0,0,0,0,0,0
    );
    sendMavlinkMessage(msg);
}

void LinkManager::sendTakeoff(double altitudeMeters) {
    mavlink_message_t msg;
    mavlink_msg_command_long_pack(
        SYS_ID_GCS, COMP_ID_GCS, &msg,
        m_targetSysId, m_targetCompId,
        MAV_CMD_NAV_TAKEOFF,
        0,
        0,0,0,0,
        0,0,
        static_cast<float>(altitudeMeters)
    );
    sendMavlinkMessage(msg);
}

void LinkManager::sendLand() {
    mavlink_message_t msg;
    mavlink_msg_command_long_pack(
        SYS_ID_GCS, COMP_ID_GCS, &msg,
        m_targetSysId, m_targetCompId,
        MAV_CMD_NAV_LAND,
        0,
        0,0,0,0,
        0,0,0
    );
    sendMavlinkMessage(msg);
}

void LinkManager::sendChangeSpeed(double speedMps) {
    mavlink_message_t msg;
    mavlink_msg_command_long_pack(
        SYS_ID_GCS, COMP_ID_GCS, &msg,
        m_targetSysId, m_targetCompId,
        MAV_CMD_DO_CHANGE_SPEED,
        0,
        1.0f,
        static_cast<float>(speedMps),
        -1.0f,
        0.0f,
        0,0,0
    );
    sendMavlinkMessage(msg);
}

void LinkManager::sendChangeAltitude(double altitudeMeters) {
    const int32_t lat_int = static_cast<int32_t>(m_lat * 1e7);
    const int32_t lon_int = static_cast<int32_t>(m_lon * 1e7);
    const uint16_t type_mask = 0x0DF8;

    mavlink_message_t msg;
    mavlink_msg_set_position_target_global_int_pack(
        SYS_ID_GCS,
        COMP_ID_GCS,
        &msg,
        0,
        m_targetSysId,
        m_targetCompId,
        MAV_FRAME_GLOBAL_RELATIVE_ALT_INT,
        type_mask,
        lat_int,
        lon_int,
        static_cast<float>(altitudeMeters),
        0,0,0,
        0,0,0,
        0,
        0
    );

    sendMavlinkMessage(msg);
}

bool LinkManager::sendRoutePoints(const QVariantList &points, double altitudeMeters) {
    if (m_udp.state() != QAbstractSocket::BoundState) {
        emit lastErrorChanged("Маршрут не отправлен: UDP-сокет не открыт");
        return false;
    }

    if (!m_connected) {
        emit lastErrorChanged("Маршрут не отправлен: нет связи с дроном");
        return false;
    }

    if (points.isEmpty()) {
        emit lastErrorChanged("Маршрут пустой: нет точек для отправки");
        return false;
    }

    QVector<MissionPoint> missionPoints;
    missionPoints.reserve(points.size());

    for (const QVariant &pointVar : points) {
        const QVariantMap point = pointVar.toMap();
        bool latOk = false;
        bool lonOk = false;
        const double lat = point.value("latitude").toDouble(&latOk);
        const double lon = point.value("longitude").toDouble(&lonOk);

        if (!latOk || !lonOk || lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) {
            emit lastErrorChanged("Маршрут не отправлен: найдена некорректная точка");
            return false;
        }

        MissionPoint missionPoint;
        missionPoint.latInt = static_cast<int32_t>(lat * 1e7);
        missionPoint.lonInt = static_cast<int32_t>(lon * 1e7);
        missionPoint.altMeters = static_cast<float>(altitudeMeters);
        missionPoints.push_back(missionPoint);
    }

    resetMissionUpload();
    m_pendingMissionPoints = missionPoints;
    m_missionUploadActive = true;

    mavlink_message_t clearMsg;
    mavlink_msg_mission_clear_all_pack(
        SYS_ID_GCS,
        COMP_ID_GCS,
        &clearMsg,
        m_targetSysId,
        m_targetCompId,
        MAV_MISSION_TYPE_MISSION
    );
    sendMavlinkMessage(clearMsg);

    sendMissionCount();

    emit infoMessage(QString("Отправка маршрута: %1 точек, высота %2 м")
                         .arg(m_pendingMissionPoints.size())
                         .arg(altitudeMeters, 0, 'f', 1));
    return true;
}

void LinkManager::resetMissionUpload() {
    m_missionUploadActive = false;
    m_pendingMissionPoints.clear();
}

void LinkManager::sendMissionCount() {
    if (!m_missionUploadActive)
        return;

    mavlink_message_t msg;
    mavlink_msg_mission_count_pack(
        SYS_ID_GCS,
        COMP_ID_GCS,
        &msg,
        m_targetSysId,
        m_targetCompId,
        static_cast<uint16_t>(m_pendingMissionPoints.size()),
        MAV_MISSION_TYPE_MISSION,
        0
    );
    sendMavlinkMessage(msg);
}

void LinkManager::sendMissionItem(int seq) {
    if (!m_missionUploadActive)
        return;

    if (seq < 0 || seq >= m_pendingMissionPoints.size()) {
        emit lastErrorChanged(QString("Дрон запросил несуществующую точку маршрута: %1").arg(seq));
        resetMissionUpload();
        return;
    }

    const MissionPoint &point = m_pendingMissionPoints.at(seq);

    mavlink_message_t msg;
    mavlink_msg_mission_item_int_pack(
        SYS_ID_GCS,
        COMP_ID_GCS,
        &msg,
        m_targetSysId,
        m_targetCompId,
        static_cast<uint16_t>(seq),
        MAV_FRAME_GLOBAL_RELATIVE_ALT_INT,
        MAV_CMD_NAV_WAYPOINT,
        0,
        static_cast<uint8_t>(seq + 1 < m_pendingMissionPoints.size()),
        0.0f,
        1.0f,
        0.0f,
        qQNaN(),
        point.latInt,
        point.lonInt,
        point.altMeters,
        MAV_MISSION_TYPE_MISSION
    );
    sendMavlinkMessage(msg);
}

void LinkManager::onUdpReadyRead() {
    while (m_udp.hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(int(m_udp.pendingDatagramSize()));
        QHostAddress sender;
        quint16 senderPort = 0;
        m_udp.readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);

        Q_UNUSED(sender)
        Q_UNUSED(senderPort)

        handleBytes(datagram);
    }
}

void LinkManager::handleBytes(const QByteArray &bytes) {
    for (unsigned char b : bytes) {
        if (mavlink_parse_char(MAVLINK_COMM_0, b, &m_mavMsg, &m_mavStatus)) {
            qDebug() << "[MAVLINK RX]" << "msgid=" << m_mavMsg.msgid
                     << "sys=" << m_mavMsg.sysid << "comp=" << m_mavMsg.compid
                     << "len=" << m_mavMsg.len;

            if (m_mavMsg.sysid != SYS_ID_GCS)
                markLinkAlive(m_mavMsg.sysid, m_mavMsg.compid);

            switch (m_mavMsg.msgid) {
            case MAVLINK_MSG_ID_HEARTBEAT: {
                break;
            }

            case MAVLINK_MSG_ID_GLOBAL_POSITION_INT: {
                mavlink_global_position_int_t pos;
                mavlink_msg_global_position_int_decode(&m_mavMsg, &pos);

                m_lat = pos.lat / 1e7;
                m_lon = pos.lon / 1e7;
                m_alt = pos.relative_alt / 1000.0;
                m_groundspeed = qSqrt((pos.vx/100.0)*(pos.vx/100.0) + (pos.vy/100.0)*(pos.vy/100.0));

                emit telemetryChanged();
                break;
            }

            case MAVLINK_MSG_ID_SYS_STATUS: {
                mavlink_sys_status_t st;
                mavlink_msg_sys_status_decode(&m_mavMsg, &st);
                m_battery = int(st.battery_remaining);
                emit telemetryChanged();
                break;
            }

            case MAVLINK_MSG_ID_MISSION_REQUEST_INT: {
                if (!m_missionUploadActive)
                    break;

                mavlink_mission_request_int_t request;
                mavlink_msg_mission_request_int_decode(&m_mavMsg, &request);
                sendMissionItem(request.seq);
                break;
            }

            case MAVLINK_MSG_ID_MISSION_REQUEST: {
                if (!m_missionUploadActive)
                    break;

                mavlink_mission_request_t request;
                mavlink_msg_mission_request_decode(&m_mavMsg, &request);
                sendMissionItem(request.seq);
                break;
            }

            case MAVLINK_MSG_ID_MISSION_ACK: {
                mavlink_mission_ack_t ack;
                mavlink_msg_mission_ack_decode(&m_mavMsg, &ack);

                if (!m_missionUploadActive)
                    break;

                if (ack.type == MAV_MISSION_ACCEPTED) {
                    emit infoMessage(QString("Маршрут успешно загружен: %1 точек")
                                         .arg(m_pendingMissionPoints.size()));
                } else {
                    emit lastErrorChanged(QString("Дрон отклонил маршрут, код ACK = %1").arg(ack.type));
                }

                resetMissionUpload();
                break;
            }

            case MAVLINK_MSG_ID_MISSION_CURRENT: {
                mavlink_mission_current_t missionCurrent;
                mavlink_msg_mission_current_decode(&m_mavMsg, &missionCurrent);
                emit waypointReached(int(missionCurrent.seq));
                break;
            }

            case MAVLINK_MSG_ID_COMMAND_ACK: {
                break;
            }

            default:
                break;
            }
        }
    }
}
