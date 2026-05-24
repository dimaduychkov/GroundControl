#ifndef RTPH264RECEIVER_H
#define RTPH264RECEIVER_H

#include <QObject>
#include <QUdpSocket>
#include <QHostAddress>
#include <QByteArray>

class RtpH264Receiver : public QObject {
    Q_OBJECT
public:
    explicit RtpH264Receiver(QObject* parent = nullptr);

    void setBindAddress(const QHostAddress& a) { bindAddr_ = a; }
    void setPort(quint16 p) { port_ = p; }
    void setExpectedPayloadType(int pt) { expectedPt_ = pt; }
    bool start();
    void stop();
    bool running() const { return running_; }

signals:
    void accessUnitReady(const QByteArray& annexBFrame);
    void error(const QString& msg);

private slots:
    void onReadyRead();

private:
    struct RtpInfo {
        int payloadType = -1;
        bool marker = false;
        quint16 seq = 0;
        const uint8_t* payload = nullptr;
        int payloadLen = 0;
    };

    static bool parseRtp(const uint8_t* p, int n, RtpInfo& out);

    void handleRtp(const QByteArray& datagram);
    void handleH264Payload(const uint8_t* payload, int len);
    void handleStapA(const uint8_t* payload, int len);
    void handleFuA(const uint8_t* payload, int len);

    void pushNalAnnexB(const QByteArray& nalNoStartCode);
    void flushFrameIfMarker(bool marker);

private:
    QUdpSocket sock_;
    QHostAddress bindAddr_{QHostAddress::AnyIPv4};
    quint16 port_{5600};
    int expectedPt_{96};

    bool running_{false};
    QByteArray frameBuf_;
    bool fuActive_{false};
    QByteArray fuBuf_;
};

#endif
