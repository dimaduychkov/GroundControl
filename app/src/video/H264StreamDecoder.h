#ifndef H264STREAMDECODER_H
#define H264STREAMDECODER_H

#include <QObject>
#include <QByteArray>
#include <memory>
#include <string>

#include <streamcamera-codec.h>
#include <videooutput_qt5.h>

class H264StreamDecoder :
        public QObject,
        public Aurora::StreamCamera::VideoDecoderListener
{
    Q_OBJECT

public:
    explicit H264StreamDecoder(Aurora::StreamCamera::VideoOutputQt5* viewfinder,
                               QObject* parent = nullptr);
    ~H264StreamDecoder() override;

    bool start();
    void stop();

public slots:
    void decodeAnnexBFrame(const QByteArray& annexBFrame);

signals:
    void error(const QString& msg);

private:
    void onDecodedYCbCrFrame(const Aurora::StreamCamera::YCbCrFrame* frame) override;
    void onDecodedGraphicBuffer(std::shared_ptr<Aurora::StreamCamera::GraphicBuffer> buffer) override;
    void onDecoderParameterChanged(Aurora::StreamCamera::VideoDecoderParameter parameter,
                                   const std::string& value) override;
    void onDecoderError(const std::string& errorDescription) override;
    void onDecoderEOS() override;

private:
    Aurora::StreamCamera::VideoOutputQt5* viewfinder_{nullptr};
    std::shared_ptr<Aurora::StreamCamera::VideoDecoder> decoder_;
};

#endif
