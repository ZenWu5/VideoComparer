#pragma once

#include "videocomparer/common/BoundedFrameQueue.h"
#include "videocomparer/common/DecoderError.h"
#include "videocomparer/common/FfmpegWrappers.h"
#include "videocomparer/common/VideoFrame.h"

#include <QMutex>
#include <QObject>
#include <QString>

#include <atomic>
#include <map>
#include <optional>
#include <string>

namespace videocomparer
{
class FrameAccurateDecoder final : public QObject
{
public:
    explicit FrameAccurateDecoder(QObject* parent = nullptr);
    ~FrameAccurateDecoder() override;

    DecoderError open(const std::string& path);
    void close();
    DecoderError seekToFrame(int64_t targetFrameIndex);
    DecoderError decodeNextFrame();
    DecoderError prefetchFrames(int64_t startFrameIndex, int count);
    DecoderError prefetchFramesFromCurrent(int count);
    void flush();
    void setQueueCapacity(std::size_t capacity);
    [[nodiscard]] std::optional<VideoFrame> tryPopFrame();
    [[nodiscard]] std::size_t queuedFrameCount() const;
    void cancelPendingWork();

    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] int64_t totalFrames() const;
    [[nodiscard]] AVRational frameRate() const;
    [[nodiscard]] AVRational timeBase() const;

private:
    DecoderError openCodecContext(const std::string& path);
    DecoderError decodeSingleFrame(std::optional<VideoFrame>& outFrame);
    DecoderError convertFrame(const AVFrame* source, VideoFrame& destination);
    int64_t resolveSeekPts(int64_t targetFrameIndex) const;
    void clearStateUnlocked();
    void rememberFramePts(int64_t frameIndex, int64_t pts);
    void emitError(DecoderError error, const QString& message);

    mutable QMutex stateMutex_;
    AVFormatContextPtr formatContext_;
    AVCodecContextPtr codecContext_;
    AVFramePtr decodeFrame_;
    AVFramePtr yuvFrame_;
    AVPacketPtr packet_;
    SwsContextPtr swsContext_;
    BoundedFrameQueue<VideoFrame> frameQueue_;
    std::map<int64_t, int64_t> frameIndexToPts_;
    std::atomic_bool cancelRequested_ {false};
    int videoStreamIndex_ = -1;
    int64_t totalFrames_ = 0;
    int64_t streamDurationPts_ = 0;
    AVRational frameRate_ {0, 1};
    AVRational timeBase_ {0, 1};
    QString currentPath_;
};
}

Q_DECLARE_METATYPE(videocomparer::DecoderError)
Q_DECLARE_METATYPE(videocomparer::VideoFrame)
