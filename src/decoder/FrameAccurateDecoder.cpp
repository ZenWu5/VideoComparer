#include "videocomparer/decoder/FrameAccurateDecoder.h"

#include "videocomparer/common/Logging.h"
#include "videocomparer/decoder/FrameMath.h"

#include <QMutexLocker>

extern "C"
{
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libavutil/rational.h>
}

#include <algorithm>
#include <cstring>

namespace videocomparer
{
namespace
{
QString ffmpegErrorToString(const int errorCode)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(errorCode, buffer, sizeof(buffer));
    return QString::fromUtf8(buffer);
}

void copyPlane(const std::uint8_t* source, const int sourceLineSize, const int width, const int height, std::vector<std::uint8_t>& destination)
{
    destination.resize(static_cast<std::size_t>(width * height));
    for (int row = 0; row < height; ++row)
    {
        std::memcpy(destination.data() + static_cast<std::size_t>(row * width), source + row * sourceLineSize, static_cast<std::size_t>(width));
    }
}
}

FrameAccurateDecoder::FrameAccurateDecoder(QObject* parent)
    : QObject(parent)
    , decodeFrame_(av_frame_alloc())
    , yuvFrame_(av_frame_alloc())
    , packet_(av_packet_alloc())
    , frameQueue_(16)
{
}

FrameAccurateDecoder::~FrameAccurateDecoder()
{
    close();
}

DecoderError FrameAccurateDecoder::open(const std::string& path)
{
    QMutexLocker locker(&stateMutex_);
    clearStateUnlocked();

    if (path.empty())
    {
        emitError(DecoderError::InvalidArgument, QStringLiteral("视频路径不能为空。"));
        return DecoderError::InvalidArgument;
    }

    const auto result = openCodecContext(path);
    if (result == DecoderError::Success)
    {
        currentPath_ = QString::fromUtf8(path.c_str());
        logInfo(QStringLiteral("已打开视频: %1").arg(currentPath_));
    }

    return result;
}

void FrameAccurateDecoder::close()
{
    QMutexLocker locker(&stateMutex_);
    clearStateUnlocked();
}

DecoderError FrameAccurateDecoder::seekToFrame(const int64_t targetFrameIndex)
{
    QMutexLocker locker(&stateMutex_);
    cancelRequested_.store(false);

    if (!formatContext_ || !codecContext_)
    {
        emitError(DecoderError::NotOpen, QStringLiteral("解码器尚未打开。"));
        return DecoderError::NotOpen;
    }

    if (targetFrameIndex < 0 || (totalFrames_ > 0 && targetFrameIndex >= totalFrames_))
    {
        emitError(DecoderError::InvalidArgument, QStringLiteral("目标帧号越界: %1").arg(targetFrameIndex));
        return DecoderError::InvalidArgument;
    }

    frameQueue_.clear();
    avcodec_flush_buffers(codecContext_.get());

    const int64_t targetPts = resolveSeekPts(targetFrameIndex);
    const int64_t seekPts = targetPts;
    const int seekResult = av_seek_frame(formatContext_.get(), videoStreamIndex_, seekPts, AVSEEK_FLAG_BACKWARD);
    if (seekResult < 0)
    {
        emitError(DecoderError::SeekFailed, QStringLiteral("av_seek_frame 失败: %1").arg(ffmpegErrorToString(seekResult)));
        return DecoderError::SeekFailed;
    }

    while (!cancelRequested_.load())
    {
        std::optional<VideoFrame> decodedFrame;
        const auto decodeResult = decodeSingleFrame(decodedFrame);
        if (decodeResult != DecoderError::Success)
        {
            return decodeResult;
        }

        if (!decodedFrame.has_value())
        {
            continue;
        }

        const int64_t decodedPts = std::max<int64_t>(0, decodedFrame->pts);
        if (decodedPts < targetPts)
        {
            continue;
        }

        frameQueue_.push(*decodedFrame);
        return DecoderError::Success;
    }

    return DecoderError::Cancelled;
}

DecoderError FrameAccurateDecoder::decodeNextFrame()
{
    QMutexLocker locker(&stateMutex_);

    if (!formatContext_ || !codecContext_)
    {
        return DecoderError::NotOpen;
    }

    std::optional<VideoFrame> decodedFrame;
    const auto decodeResult = decodeSingleFrame(decodedFrame);
    if (decodeResult != DecoderError::Success)
    {
        return decodeResult;
    }

    if (decodedFrame.has_value())
    {
        frameQueue_.push(*decodedFrame);
    }

    return DecoderError::Success;
}

DecoderError FrameAccurateDecoder::prefetchFrames(const int64_t startFrameIndex, const int count)
{
    if (count <= 0)
    {
        return DecoderError::InvalidArgument;
    }

    auto result = seekToFrame(startFrameIndex);
    if (result != DecoderError::Success)
    {
        return result;
    }

    for (int i = 1; i < count && !cancelRequested_.load(); ++i)
    {
        result = decodeNextFrame();
        if (result == DecoderError::EndOfStream)
        {
            return DecoderError::Success;
        }
        if (result != DecoderError::Success)
        {
            return result;
        }
    }

    return DecoderError::Success;
}

DecoderError FrameAccurateDecoder::prefetchFramesFromCurrent(const int count)
{
    if (count <= 0)
    {
        return DecoderError::InvalidArgument;
    }

    QMutexLocker locker(&stateMutex_);

    if (!formatContext_ || !codecContext_)
    {
        return DecoderError::NotOpen;
    }

    if (cancelRequested_.load())
    {
        return DecoderError::Cancelled;
    }

    for (int i = 0; i < count && !cancelRequested_.load(); ++i)
    {
        std::optional<VideoFrame> decodedFrame;
        const auto decodeResult = decodeSingleFrame(decodedFrame);
        if (decodeResult == DecoderError::EndOfStream)
        {
            break;
        }
        if (decodeResult != DecoderError::Success)
        {
            return decodeResult;
        }

        if (decodedFrame.has_value())
        {
            frameQueue_.push(*decodedFrame);
        }
    }

    return cancelRequested_.load() ? DecoderError::Cancelled : DecoderError::Success;
}

void FrameAccurateDecoder::flush()
{
    QMutexLocker locker(&stateMutex_);
    if (codecContext_)
    {
        avcodec_flush_buffers(codecContext_.get());
    }
    frameQueue_.clear();
}

void FrameAccurateDecoder::setQueueCapacity(const std::size_t capacity)
{
    frameQueue_.setCapacity(capacity);
}

std::optional<VideoFrame> FrameAccurateDecoder::tryPopFrame()
{
    return frameQueue_.tryPop();
}

std::size_t FrameAccurateDecoder::queuedFrameCount() const
{
    return frameQueue_.size();
}

void FrameAccurateDecoder::cancelPendingWork()
{
    cancelRequested_.store(true);
}

bool FrameAccurateDecoder::isOpen() const
{
    QMutexLocker locker(&stateMutex_);
    return formatContext_ != nullptr && codecContext_ != nullptr;
}

int64_t FrameAccurateDecoder::totalFrames() const
{
    QMutexLocker locker(&stateMutex_);
    return totalFrames_;
}

AVRational FrameAccurateDecoder::frameRate() const
{
    QMutexLocker locker(&stateMutex_);
    return frameRate_;
}

AVRational FrameAccurateDecoder::timeBase() const
{
    QMutexLocker locker(&stateMutex_);
    return timeBase_;
}

DecoderError FrameAccurateDecoder::openCodecContext(const std::string& path)
{
    AVFormatContext* rawFormatContext = nullptr;
    const int openResult = avformat_open_input(&rawFormatContext, path.c_str(), nullptr, nullptr);
    if (openResult < 0)
    {
        emitError(DecoderError::NotOpen, QStringLiteral("打开输入失败: %1").arg(ffmpegErrorToString(openResult)));
        return DecoderError::NotOpen;
    }

    formatContext_.reset(rawFormatContext);

    const int streamInfoResult = avformat_find_stream_info(formatContext_.get(), nullptr);
    if (streamInfoResult < 0)
    {
        emitError(DecoderError::StreamNotFound, QStringLiteral("读取流信息失败: %1").arg(ffmpegErrorToString(streamInfoResult)));
        clearStateUnlocked();
        return DecoderError::StreamNotFound;
    }

    videoStreamIndex_ = av_find_best_stream(formatContext_.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (videoStreamIndex_ < 0)
    {
        emitError(DecoderError::StreamNotFound, QStringLiteral("未找到视频流。"));
        clearStateUnlocked();
        return DecoderError::StreamNotFound;
    }

    AVStream* stream = formatContext_->streams[videoStreamIndex_];
    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (codec == nullptr)
    {
        emitError(DecoderError::CodecOpenFailed, QStringLiteral("未找到对应解码器。"));
        clearStateUnlocked();
        return DecoderError::CodecOpenFailed;
    }

    codecContext_.reset(avcodec_alloc_context3(codec));
    if (!codecContext_)
    {
        emitError(DecoderError::CodecOpenFailed, QStringLiteral("分配解码上下文失败。"));
        clearStateUnlocked();
        return DecoderError::CodecOpenFailed;
    }

    if (const int parametersResult = avcodec_parameters_to_context(codecContext_.get(), stream->codecpar); parametersResult < 0)
    {
        emitError(DecoderError::CodecOpenFailed, QStringLiteral("复制 codec 参数失败: %1").arg(ffmpegErrorToString(parametersResult)));
        clearStateUnlocked();
        return DecoderError::CodecOpenFailed;
    }

    if (const int codecOpenResult = avcodec_open2(codecContext_.get(), codec, nullptr); codecOpenResult < 0)
    {
        emitError(DecoderError::CodecOpenFailed, QStringLiteral("打开解码器失败: %1").arg(ffmpegErrorToString(codecOpenResult)));
        clearStateUnlocked();
        return DecoderError::CodecOpenFailed;
    }

    frameRate_ = av_guess_frame_rate(formatContext_.get(), stream, nullptr);
    if (frameRate_.num == 0 || frameRate_.den == 0)
    {
        frameRate_ = stream->avg_frame_rate.num != 0 ? stream->avg_frame_rate : stream->r_frame_rate;
    }
    if (frameRate_.num == 0 || frameRate_.den == 0)
    {
        frameRate_ = AVRational {25, 1};
    }

    timeBase_ = stream->time_base;
    streamDurationPts_ = stream->duration;
    if (streamDurationPts_ <= 0 && formatContext_->duration > 0)
    {
        streamDurationPts_ = av_rescale_q(formatContext_->duration, AVRational {1, AV_TIME_BASE}, timeBase_);
    }

    totalFrames_ = stream->nb_frames;
    if (totalFrames_ <= 0 && stream->duration > 0)
    {
        totalFrames_ = FrameMath::ptsToFrameIndex(stream->duration, stream->time_base, frameRate_);
    }

    return DecoderError::Success;
}

DecoderError FrameAccurateDecoder::decodeSingleFrame(std::optional<VideoFrame>& outFrame)
{
    outFrame.reset();

    while (!cancelRequested_.load())
    {
        int readResult = av_read_frame(formatContext_.get(), packet_.get());
        if (readResult < 0)
        {
            readResult = avcodec_send_packet(codecContext_.get(), nullptr);
        }
        else
        {
            if (packet_->stream_index != videoStreamIndex_)
            {
                av_packet_unref(packet_.get());
                continue;
            }

            readResult = avcodec_send_packet(codecContext_.get(), packet_.get());
            av_packet_unref(packet_.get());
        }

        if (readResult < 0 && readResult != AVERROR(EAGAIN) && readResult != AVERROR_EOF)
        {
            emitError(DecoderError::DecodeFailed, QStringLiteral("发送 packet 失败: %1").arg(ffmpegErrorToString(readResult)));
            return DecoderError::DecodeFailed;
        }

        while (!cancelRequested_.load())
        {
            const int receiveResult = avcodec_receive_frame(codecContext_.get(), decodeFrame_.get());
            if (receiveResult == AVERROR(EAGAIN))
            {
                break;
            }

            if (receiveResult == AVERROR_EOF)
            {
                return DecoderError::EndOfStream;
            }

            if (receiveResult < 0)
            {
                emitError(DecoderError::DecodeFailed, QStringLiteral("接收 frame 失败: %1").arg(ffmpegErrorToString(receiveResult)));
                return DecoderError::DecodeFailed;
            }

            VideoFrame convertedFrame;
            const auto convertResult = convertFrame(decodeFrame_.get(), convertedFrame);
            av_frame_unref(decodeFrame_.get());
            if (convertResult != DecoderError::Success)
            {
                return convertResult;
            }

            outFrame = std::move(convertedFrame);
            return DecoderError::Success;
        }
    }

    return DecoderError::Cancelled;
}

DecoderError FrameAccurateDecoder::convertFrame(const AVFrame* source, VideoFrame& destination)
{
    const int64_t pts = source->best_effort_timestamp;
    const int64_t frameIndex = FrameMath::ptsToFrameIndex(std::max<int64_t>(0, pts), timeBase_, frameRate_);

    AVFrame* workingFrame = const_cast<AVFrame*>(source);
    if (source->format != AV_PIX_FMT_YUV420P)
    {
        swsContext_.reset(sws_getCachedContext(swsContext_.release(),
            source->width,
            source->height,
            static_cast<AVPixelFormat>(source->format),
            source->width,
            source->height,
            AV_PIX_FMT_YUV420P,
            SWS_BILINEAR,
            nullptr,
            nullptr,
            nullptr));

        if (!swsContext_)
        {
            emitError(DecoderError::UnsupportedPixelFormat, QStringLiteral("创建 sws 上下文失败。"));
            return DecoderError::UnsupportedPixelFormat;
        }

        yuvFrame_->format = AV_PIX_FMT_YUV420P;
        yuvFrame_->width = source->width;
        yuvFrame_->height = source->height;
        if (const int bufferResult = av_frame_get_buffer(yuvFrame_.get(), 32); bufferResult < 0)
        {
            emitError(DecoderError::DecodeFailed, QStringLiteral("分配 YUV420P 缓冲失败: %1").arg(ffmpegErrorToString(bufferResult)));
            return DecoderError::DecodeFailed;
        }

        sws_scale(swsContext_.get(), source->data, source->linesize, 0, source->height, yuvFrame_->data, yuvFrame_->linesize);
        workingFrame = yuvFrame_.get();
    }

    destination.width = workingFrame->width;
    destination.height = workingFrame->height;
    destination.pixelFormat = workingFrame->format;
    destination.pts = pts;
    destination.frameIndex = frameIndex;
    destination.lineSizes = {workingFrame->linesize[0], workingFrame->linesize[1], workingFrame->linesize[2]};

    copyPlane(workingFrame->data[0], workingFrame->linesize[0], workingFrame->width, workingFrame->height, destination.planes[0]);
    copyPlane(workingFrame->data[1], workingFrame->linesize[1], workingFrame->width / 2, workingFrame->height / 2, destination.planes[1]);
    copyPlane(workingFrame->data[2], workingFrame->linesize[2], workingFrame->width / 2, workingFrame->height / 2, destination.planes[2]);

    rememberFramePts(frameIndex, pts);
    if (workingFrame == yuvFrame_.get())
    {
        av_frame_unref(yuvFrame_.get());
    }

    return DecoderError::Success;
}

int64_t FrameAccurateDecoder::resolveSeekPts(const int64_t targetFrameIndex) const
{
    if (totalFrames_ > 0 && streamDurationPts_ > 0)
    {
        const int64_t mappedPts = av_rescale(targetFrameIndex, streamDurationPts_, totalFrames_);
        if (mappedPts > 0)
        {
            return mappedPts;
        }
    }

    const auto exact = frameIndexToPts_.find(targetFrameIndex);
    if (exact != frameIndexToPts_.end())
    {
        return exact->second;
    }

    const auto lowerOrEqual = frameIndexToPts_.upper_bound(targetFrameIndex);
    if (lowerOrEqual != frameIndexToPts_.begin())
    {
        return std::prev(lowerOrEqual)->second;
    }

    return FrameMath::frameIndexToPts(targetFrameIndex, frameRate_, timeBase_);
}

void FrameAccurateDecoder::clearStateUnlocked()
{
    frameQueue_.clear();
    frameIndexToPts_.clear();
    swsContext_.reset();
    packet_.reset(packet_ ? packet_.release() : av_packet_alloc());
    decodeFrame_.reset(decodeFrame_ ? decodeFrame_.release() : av_frame_alloc());
    yuvFrame_.reset(yuvFrame_ ? yuvFrame_.release() : av_frame_alloc());
    codecContext_.reset();
    formatContext_.reset();
    videoStreamIndex_ = -1;
    totalFrames_ = 0;
    streamDurationPts_ = 0;
    frameRate_ = AVRational {0, 1};
    timeBase_ = AVRational {0, 1};
    currentPath_.clear();
}

void FrameAccurateDecoder::rememberFramePts(const int64_t frameIndex, const int64_t pts)
{
    frameIndexToPts_[frameIndex] = pts;
}

void FrameAccurateDecoder::emitError(const DecoderError error, const QString& message)
{
    Q_UNUSED(error);
    logError(message);
}
}
