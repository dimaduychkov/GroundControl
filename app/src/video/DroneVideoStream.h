#ifndef DRONEVIDEOSTREAM_H
#define DRONEVIDEOSTREAM_H

#include <QObject>
#include <videooutput_qt5.h>

#include "RtpH264Receiver.h"
#include "H264StreamDecoder.h"

class DroneVideoStream : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* viewfinder READ viewfinder CONSTANT)
    Q_PROPERTY(int udpPort READ udpPort WRITE setUdpPort NOTIFY udpPortChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit DroneVideoStream(QObject* parent = nullptr);
    ~DroneVideoStream();

    QObject* viewfinder() { return &viewfinder_; }

    int udpPort() const { return udpPort_; }
    void setUdpPort(int p);

    bool running() const { return running_; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

signals:
    void udpPortChanged();
    void runningChanged();
    void error(const QString& msg);

private:
    int udpPort_{5600};
    bool running_{false};

    Aurora::StreamCamera::VideoOutputQt5 viewfinder_;
    RtpH264Receiver receiver_;
    H264StreamDecoder decoder_;
};

#endif
