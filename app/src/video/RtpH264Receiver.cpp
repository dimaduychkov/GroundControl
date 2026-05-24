#include "RtpH264Receiver.h"
#include <QtEndian>
#include <QDebug>

static inline QByteArray annexBStartCode() {
    static const char sc[4] = {0,0,0,1};
    return QByteArray(sc, 4);
}

RtpH264Receiver::RtpH264Receiver(QObject* parent) : QObject(parent) {
    connect(&sock_, &QUdpSocket::readyRead, this, &RtpH264Receiver::onReadyRead);
}

bool RtpH264Receiver::start() {
    stop();
    if (!sock_.bind(bindAddr_, port_, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        emit error(QString("UDP bind failed %1:%2 : %3").arg(bindAddr_.toString()).arg(port_).arg(sock_.errorString()));
        return false;
    }
    running_ = true;
    frameBuf_.clear();
    fuActive_ = false;
    fuBuf_.clear();
    qDebug() << "[RTP] listening on UDP port" << port_;
    return true;
}

void RtpH264Receiver::stop() {
    if (sock_.state() == QAbstractSocket::BoundState)
        sock_.close();
    running_ = false;
    frameBuf_.clear();
    fuActive_ = false;
    fuBuf_.clear();
}

void RtpH264Receiver::onReadyRead() {
    qDebug() << "[RTP] datagram received";
    while (sock_.hasPendingDatagrams()) {
        QByteArray d;
        d.resize(int(sock_.pendingDatagramSize()));
        sock_.readDatagram(d.data(), d.size());
        handleRtp(d);
    }
}

bool RtpH264Receiver::parseRtp(const uint8_t* p, int n, RtpInfo& out) {
    if (n < 12) return false;
    const int v = (p[0] >> 6) & 0x03;
    if (v != 2) return false;

    const bool padding = (p[0] & 0x20) != 0;
    const bool extension = (p[0] & 0x10) != 0;
    const int csrc = p[0] & 0x0F;

    out.marker = (p[1] & 0x80) != 0;
    out.payloadType = (p[1] & 0x7F);
    out.seq = qFromBigEndian<quint16>(p + 2);

    int off = 12 + 4 * csrc;
    if (n < off) return false;

    if (extension) {
        if (n < off + 4) return false;
        const quint16 extWords = qFromBigEndian<quint16>(p + off + 2);
        off += 4 + int(extWords) * 4;
        if (n < off) return false;
    }

    int end = n;
    if (padding) {
        const int pad = p[n - 1];
        if (pad <= 0 || pad > n) return false;
        end = n - pad;
        if (end < off) return false;
    }

    out.payload = p + off;
    out.payloadLen = end - off;
    return out.payloadLen > 0;
}

void RtpH264Receiver::handleRtp(const QByteArray& datagram) {
    const auto* p = reinterpret_cast<const uint8_t*>(datagram.constData());
    const int n = datagram.size();

    RtpInfo r;
    if (!parseRtp(p, n, r)) return;
    if (expectedPt_ >= 0 && r.payloadType != expectedPt_) return;

    handleH264Payload(r.payload, r.payloadLen);
    flushFrameIfMarker(r.marker);
}

void RtpH264Receiver::flushFrameIfMarker(bool marker) {
    if (!marker) return;
    if (!frameBuf_.isEmpty()) {
        qDebug() << "[RTP] frame ready, bytes =" << frameBuf_.size();
        emit accessUnitReady(frameBuf_);
        frameBuf_.clear();
    }
}

void RtpH264Receiver::handleH264Payload(const uint8_t* payload, int len) {
    if (len < 1) return;
    const int nalType = payload[0] & 0x1F;

    if (nalType >= 1 && nalType <= 23) {
        QByteArray nal(reinterpret_cast<const char*>(payload), len);
        pushNalAnnexB(nal);
        return;
    }
    if (nalType == 24) {
        handleStapA(payload, len);
        return;
    }
    if (nalType == 28) {
        handleFuA(payload, len);
        return;
    }
}

void RtpH264Receiver::handleStapA(const uint8_t* payload, int len) {
    int off = 1;
    while (off + 2 <= len) {
        const quint16 sz = (payload[off] << 8) | payload[off + 1];
        off += 2;
        if (sz == 0) continue;
        if (off + sz > len) return;
        QByteArray nal(reinterpret_cast<const char*>(payload + off), sz);
        pushNalAnnexB(nal);
        off += sz;
    }
}

void RtpH264Receiver::handleFuA(const uint8_t* payload, int len) {
    if (len < 2) return;

    const uint8_t fuInd = payload[0];
    const uint8_t fuHdr = payload[1];

    const bool start = (fuHdr & 0x80) != 0;
    const bool end = (fuHdr & 0x40) != 0;
    const uint8_t nalType = fuHdr & 0x1F;

    const uint8_t F = fuInd & 0x80;
    const uint8_t NRI = fuInd & 0x60;
    const uint8_t nalHdr = F | NRI | nalType;

    const uint8_t* data = payload + 2;
    const int dataLen = len - 2;
    if (dataLen <= 0) return;

    if (start) {
        fuActive_ = true;
        fuBuf_.clear();
        fuBuf_.append(char(nalHdr));
        fuBuf_.append(reinterpret_cast<const char*>(data), dataLen);
        return;
    }

    if (!fuActive_) return;

    fuBuf_.append(reinterpret_cast<const char*>(data), dataLen);
    if (end) {
        fuActive_ = false;
        pushNalAnnexB(fuBuf_);
        fuBuf_.clear();
    }
}

void RtpH264Receiver::pushNalAnnexB(const QByteArray& nalNoStartCode) {
    frameBuf_.append(annexBStartCode());
    frameBuf_.append(nalNoStartCode);
}
