#include "DroneVideoStream.h"
#include <QHostAddress>
#include <QDebug>

#include <QFile>

DroneVideoStream::DroneVideoStream(QObject* parent)
    : QObject(parent)
    , receiver_(this)
    , decoder_(&viewfinder_, this)
{
    receiver_.setExpectedPayloadType(96);

    connect(&receiver_, &RtpH264Receiver::accessUnitReady,
            &decoder_, &H264StreamDecoder::decodeAnnexBFrame);

    connect(&receiver_, &RtpH264Receiver::error, this, &DroneVideoStream::error);
    connect(&decoder_, &H264StreamDecoder::error, this, &DroneVideoStream::error);
}

DroneVideoStream::~DroneVideoStream() {
    stop();
}

void DroneVideoStream::setUdpPort(int p) {
    if (udpPort_ == p) return;
    udpPort_ = p;
    emit udpPortChanged();
    if (running_) { stop(); start(); }
}

void DroneVideoStream::start() {
    if (running_) return;

    if (!decoder_.start()) {
        emit error("Decoder start failed");
        return;
    }

    receiver_.setBindAddress(QHostAddress::AnyIPv4);
    receiver_.setPort(quint16(udpPort_));
    if (!receiver_.start()) {
        decoder_.stop();
        emit error("UDP receiver start failed");
        return;
    }

    running_ = true;
    qDebug() << "[VIDEO] started on UDP port" << udpPort_;
    emit runningChanged();
}

void DroneVideoStream::stop() {
    if (!running_) return;

    receiver_.stop();
    decoder_.stop();

    running_ = false;
    qDebug() << "[VIDEO] stopped";
    emit runningChanged();
}
