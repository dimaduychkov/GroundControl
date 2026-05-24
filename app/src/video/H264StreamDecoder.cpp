#include "H264StreamDecoder.h"
#include <QDebug>

using namespace Aurora;

H264StreamDecoder::H264StreamDecoder(StreamCamera::VideoOutputQt5* viewfinder,
                                     QObject* parent)
    : QObject(parent)
    , StreamCamera::VideoDecoderListener()
    , viewfinder_(viewfinder)
{
}

H264StreamDecoder::~H264StreamDecoder()
{
    stop();
}

bool H264StreamDecoder::start()
{
    stop();

    auto* codecManager = StreamCameraCodecManager();
    if (!codecManager) {
        emit error("StreamCameraCodecManager() returned null");
        return false;
    }

    if (!codecManager->videoDecoderAvailable(StreamCamera::CodecType::H264)) {
        emit error("H264 decoder is not available");
        return false;
    }

    decoder_ = codecManager->createVideoDecoder(StreamCamera::CodecType::H264);
    if (!decoder_) {
        emit error("createVideoDecoder(H264) returned null");
        return false;
    }

    decoder_->setListener(this);

    StreamCamera::VideoDecoderMetadata meta{};
    meta.codecType = StreamCamera::CodecType::H264;
    meta.width = 1280;
    meta.height = 720;

    if (!decoder_->init(meta)) {
        emit error("decoder->init(meta) failed");
        decoder_.reset();
        return false;
    }

    return true;
}

void H264StreamDecoder::stop()
{
    decoder_.reset();
}

void H264StreamDecoder::decodeAnnexBFrame(const QByteArray& annexBFrame)
{
    if (!decoder_ || annexBFrame.isEmpty())
        return;

    qDebug() << "[DEC] decode frame bytes =" << annexBFrame.size();

    QByteArray* payload = new QByteArray(annexBFrame);

    decoder_->decode(
        reinterpret_cast<const uint8_t*>(payload->constData()),
        size_t(payload->size()),
        0,
        StreamCamera::FrameType::Key,
        [](void* userData) {
            auto* p = static_cast<QByteArray*>(userData);
            delete p;
        },
        payload
    );
}

void H264StreamDecoder::onDecodedYCbCrFrame(const StreamCamera::YCbCrFrame* frame)
{
    Q_UNUSED(frame);
    qDebug() << "[DEC] got YCbCr frame";
    emit error("Decoder returned YCbCrFrame. Нужен путь рендера YCbCr -> RGB.");
}

void H264StreamDecoder::onDecodedGraphicBuffer(std::shared_ptr<StreamCamera::GraphicBuffer> buffer)
{
    qDebug() << "[DEC] graphic buffer decoded";
    if (!viewfinder_ || !buffer)
        return;

    viewfinder_->onGraphicBuffer(buffer);
}

void H264StreamDecoder::onDecoderParameterChanged(StreamCamera::VideoDecoderParameter parameter,
                                                  const std::string& value)
{
    Q_UNUSED(parameter);
    Q_UNUSED(value);
}

void H264StreamDecoder::onDecoderError(const std::string& errorDescription)
{
    qDebug() << "[DEC] decoder error:" << QString::fromStdString(errorDescription);
    emit error(QString::fromStdString(errorDescription));
}

void H264StreamDecoder::onDecoderEOS()
{
    qDebug() << "[DEC] EOS";
}
