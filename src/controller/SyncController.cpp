#include "videocomparer/controller/SyncController.h"

#include "videocomparer/common/Logging.h"
#include "videocomparer/decoder/FrameAccurateDecoder.h"

#include <QMetaObject>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace videocomparer
{
SyncController::SyncController(QObject* parent)
    : QObject(parent)
    , leftDecoder_(new FrameAccurateDecoder())
    , rightDecoder_(new FrameAccurateDecoder())
{
    leftDecoder_->moveToThread(&leftThread_);
    rightDecoder_->moveToThread(&rightThread_);

    connect(&leftThread_, &QThread::finished, leftDecoder_, &QObject::deleteLater);
    connect(&rightThread_, &QThread::finished, rightDecoder_, &QObject::deleteLater);

    playbackTimer_ = new QTimer(this);
    playbackTimer_->setObjectName(QStringLiteral("playbackTimer"));
    connect(playbackTimer_, &QTimer::timeout, this, [this]() { stepForward(); });

    seekWatchdogTimer_ = new QTimer(this);
    seekWatchdogTimer_->setSingleShot(true);
    connect(seekWatchdogTimer_, &QTimer::timeout, this, [this]() { handleSeekTimeout(); });
    updatePlaybackTimerInterval();

    leftThread_.start();
    rightThread_.start();
}

SyncController::~SyncController()
{
    pause();
    state_ = PlaybackState::Stopped;
    leftThread_.quit();
    rightThread_.quit();
    leftThread_.wait();
    rightThread_.wait();
}

void SyncController::loadLeftSource(const QString& path)
{
    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("正在加载左路视频..."));
    }
    leftLoaded_ = false;
    requestOpen(leftDecoder_, true, path);
}

void SyncController::loadRightSource(const QString& path)
{
    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("正在加载右路视频..."));
    }
    rightLoaded_ = false;
    requestOpen(rightDecoder_, false, path);
}

void SyncController::seekBoth(const int64_t frameIndex)
{
    if (maxFrameIndex_ <= 0)
    {
        if (statusChangedCallback_)
        {
            statusChangedCallback_(QStringLiteral("请先加载左右两路视频。"));
        }
        return;
    }

    const bool wasPlaying = state_ == PlaybackState::Playing;
    const int64_t seekDistance = std::llabs(frameIndex - currentFrameIndex_);
    pause();
    resumeAfterSeek_ = wasPlaying;

    pendingFrameIndex_ = std::clamp<int64_t>(frameIndex, 0, maxFrameIndex_);
    waitingForSeek_ = true;
    leftReady_ = false;
    rightReady_ = false;
    ++seekGeneration_;
    state_ = PlaybackState::Seeking;

    cancelDecoder(leftDecoder_);
    cancelDecoder(rightDecoder_);
    requestSeek(leftDecoder_, true, pendingFrameIndex_);
    requestSeek(rightDecoder_, false, pendingFrameIndex_);

    const int dynamicTimeoutMs = std::clamp(
        static_cast<int>(seekTimeoutMs_ + seekDistance / 8),
        seekTimeoutMinMs_,
        seekTimeoutMaxMs_);
    seekWatchdogTimer_->start(dynamicTimeoutMs);

    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("正在同步跳转到帧 %1 (超时阈值 %2ms)")
            .arg(pendingFrameIndex_)
            .arg(dynamicTimeoutMs));
    }
}

void SyncController::play()
{
    if (maxFrameIndex_ <= 0)
    {
        return;
    }

    if (state_ == PlaybackState::Seeking)
    {
        resumeAfterSeek_ = true;
        if (statusChangedCallback_)
        {
            statusChangedCallback_(QStringLiteral("等待跳转完成后继续播放..."));
        }
        return;
    }

    if (state_ == PlaybackState::Playing)
    {
        return;
    }

    state_ = PlaybackState::Playing;
    updatePlaybackTimerInterval();
    playbackTimer_->start();
}

void SyncController::pause()
{
    resumeAfterSeek_ = false;
    if (playbackTimer_ != nullptr)
    {
        playbackTimer_->stop();
    }

    if (state_ != PlaybackState::Seeking)
    {
        state_ = PlaybackState::Paused;
    }
}

void SyncController::stepForward()
{
    const int64_t step = playbackStep();
    const int64_t targetFrame = std::clamp<int64_t>(currentFrameIndex_ + step, 0, maxFrameIndex_);

    if (state_ != PlaybackState::Playing)
    {
        seekBoth(targetFrame);
        return;
    }

    if (waitingForSeek_)
    {
        return;
    }

    const VideoFrame left = popFrame(leftDecoder_);
    const VideoFrame right = popFrame(rightDecoder_);

    if (!left.isValid() || !right.isValid())
    {
        seekBoth(targetFrame);
        return;
    }

    const int64_t frameDiff = std::llabs(left.frameIndex - right.frameIndex);
    if (frameDiff > 1)
    {
        seekBoth(std::max(left.frameIndex, right.frameIndex));
        return;
    }

    publishFrames(left, right);

    const int preloadTarget = adaptivePreloadCount();
    if (static_cast<int>(queryQueueSize(leftDecoder_)) < preloadTarget / 2)
    {
        requestPrefetch(leftDecoder_, preloadTarget);
    }
    if (static_cast<int>(queryQueueSize(rightDecoder_)) < preloadTarget / 2)
    {
        requestPrefetch(rightDecoder_, preloadTarget);
    }

    if (currentFrameIndex_ >= maxFrameIndex_)
    {
        pause();
        if (statusChangedCallback_)
        {
            statusChangedCallback_(QStringLiteral("已播放到最后一帧。"));
        }
    }
}

void SyncController::stepBackward()
{
    seekBoth(currentFrameIndex_ - 1);
}

void SyncController::setPreloadCount(const int count)
{
    preloadCount_ = std::max(count, 1);
}

void SyncController::setPlaybackSpeed(const double speed)
{
    playbackSpeed_ = std::clamp(speed, 0.5, 2.0);
    updatePlaybackTimerInterval();
    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("播放倍速: %1x").arg(playbackSpeed_, 0, 'f', 2));
    }
}

void SyncController::handleOpenFinished(const bool isLeft, const DecoderError result, QString path, const int64_t totalFrames)
{
    if (result != DecoderError::Success)
    {
        if (errorCallback_)
        {
            errorCallback_(QStringLiteral("加载失败: %1").arg(path));
        }
        return;
    }

    if (isLeft)
    {
        leftLoaded_ = true;
        leftTotalFrames_ = totalFrames;
    }
    else
    {
        rightLoaded_ = true;
        rightTotalFrames_ = totalFrames;
    }

    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("%1已加载: %2")
            .arg(isLeft ? QStringLiteral("左路视频") : QStringLiteral("右路视频"))
            .arg(path));
    }

    refreshFrameRange();
    if (leftLoaded_ && rightLoaded_ && maxFrameIndex_ >= 0)
    {
        seekBoth(std::min<int64_t>(currentFrameIndex_, maxFrameIndex_));
    }
}

void SyncController::handleSeekFinished(const bool isLeft, const DecoderError result, const VideoFrame& frame, const int64_t requestedFrame)
{
    if (!waitingForSeek_ || requestedFrame != pendingFrameIndex_)
    {
        return;
    }

    if (result != DecoderError::Success || !frame.isValid())
    {
        seekWatchdogTimer_->stop();
        waitingForSeek_ = false;
        state_ = PlaybackState::Paused;
        if (errorCallback_)
        {
            errorCallback_(QStringLiteral("跳转失败，错误码: %1").arg(static_cast<int>(result)));
        }
        return;
    }

    if (isLeft)
    {
        leftFrame_ = frame;
        leftReady_ = true;
    }
    else
    {
        rightFrame_ = frame;
        rightReady_ = true;
    }

    finalizePendingSeek();
}

int64_t SyncController::queryTotalFrames(FrameAccurateDecoder* decoder) const
{
    int64_t result = 0;
    QMetaObject::invokeMethod(decoder,
        [decoder, &result]()
        {
            result = decoder->totalFrames();
        },
        Qt::BlockingQueuedConnection);
    return result;
}

VideoFrame SyncController::popFrame(FrameAccurateDecoder* decoder) const
{
    std::optional<VideoFrame> result;
    QMetaObject::invokeMethod(decoder,
        [decoder, &result]()
        {
            result = decoder->tryPopFrame();
        },
        Qt::BlockingQueuedConnection);

    return result.value_or(VideoFrame {});
}

void SyncController::cancelDecoder(FrameAccurateDecoder* decoder) const
{
    // cancelPendingWork only flips an atomic flag, so execute immediately to stop ongoing decoder work.
    decoder->cancelPendingWork();
}

void SyncController::requestOpen(FrameAccurateDecoder* decoder, const bool isLeft, const QString& path)
{
    QMetaObject::invokeMethod(decoder,
        [this, decoder, isLeft, path]()
        {
            decoder->setQueueCapacity(16);
            const auto result = decoder->open(path.toStdString());
            const auto totalFrames = decoder->totalFrames();
            QMetaObject::invokeMethod(this,
                [this, isLeft, result, path, totalFrames]()
                {
                    handleOpenFinished(isLeft, result, path, totalFrames);
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);
}

void SyncController::requestSeek(FrameAccurateDecoder* decoder, const bool isLeft, const int64_t frameIndex)
{
    QMetaObject::invokeMethod(decoder,
        [this, decoder, isLeft, frameIndex]()
        {
            const auto result = decoder->seekToFrame(frameIndex);
            const auto frame = decoder->tryPopFrame().value_or(VideoFrame {});
            QMetaObject::invokeMethod(this,
                [this, isLeft, result, frame, frameIndex]()
                {
                    handleSeekFinished(isLeft, result, frame, frameIndex);
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);
}

void SyncController::requestPrefetch(FrameAccurateDecoder* decoder, const int count) const
{
    if (count <= 0)
    {
        return;
    }

    QMetaObject::invokeMethod(decoder, [decoder, count]() { decoder->prefetchFramesFromCurrent(count); }, Qt::QueuedConnection);
}

std::size_t SyncController::queryQueueSize(FrameAccurateDecoder* decoder) const
{
    std::size_t result = 0;
    QMetaObject::invokeMethod(decoder,
        [decoder, &result]()
        {
            result = decoder->queuedFrameCount();
        },
        Qt::BlockingQueuedConnection);
    return result;
}

int SyncController::adaptivePreloadCount() const
{
    const int extra = std::max(0, static_cast<int>(std::round((playbackSpeed_ - 1.0) * 12.0)));
    return std::clamp(preloadCount_ + extra, 1, 64);
}

int SyncController::playbackStep() const
{
    return std::max(1, static_cast<int>(std::round(playbackSpeed_)));
}

void SyncController::updatePlaybackTimerInterval()
{
    if (playbackTimer_ == nullptr)
    {
        return;
    }

    const int interval = std::max(5, static_cast<int>(std::round(33.0 / playbackSpeed_)));
    playbackTimer_->setInterval(interval);
}

void SyncController::handleSeekTimeout()
{
    if (!waitingForSeek_)
    {
        return;
    }

    waitingForSeek_ = false;
    leftReady_ = false;
    rightReady_ = false;
    state_ = PlaybackState::Paused;
    resumeAfterSeek_ = false;
    cancelDecoder(leftDecoder_);
    cancelDecoder(rightDecoder_);
    if (errorCallback_)
    {
        errorCallback_(QStringLiteral("跳转超时，请重试。"));
    }
}

void SyncController::refreshFrameRange()
{
    const int64_t leftFrames = leftTotalFrames_;
    const int64_t rightFrames = rightTotalFrames_;
    if (leftFrames <= 0 || rightFrames <= 0)
    {
        return;
    }

    maxFrameIndex_ = std::max<int64_t>(0, std::min(leftFrames, rightFrames) - 1);
    if (sourceRangeChangedCallback_)
    {
        sourceRangeChangedCallback_(maxFrameIndex_);
    }
}

void SyncController::finalizePendingSeek()
{
    if (!waitingForSeek_ || !leftReady_ || !rightReady_)
    {
        return;
    }

    seekWatchdogTimer_->stop();
    waitingForSeek_ = false;
    publishFrames(leftFrame_, rightFrame_);
    if (statusChangedCallback_)
    {
        statusChangedCallback_(QStringLiteral("双路同步到帧 %1").arg(currentFrameIndex_));
    }

    const int preloadTarget = adaptivePreloadCount();
    if (currentFrameIndex_ < maxFrameIndex_ && preloadTarget > 0)
    {
        requestPrefetch(leftDecoder_, preloadTarget);
        requestPrefetch(rightDecoder_, preloadTarget);
    }

    if (resumeAfterSeek_)
    {
        resumeAfterSeek_ = false;
        state_ = PlaybackState::Playing;
        if (playbackTimer_ != nullptr)
        {
            playbackTimer_->start();
        }
    }
    else
    {
        state_ = PlaybackState::Paused;
    }
}

void SyncController::publishFrames(const VideoFrame& leftFrame, const VideoFrame& rightFrame)
{
    currentFrameIndex_ = std::min(leftFrame.frameIndex, rightFrame.frameIndex);
    if (framesReadyCallback_)
    {
        framesReadyCallback_(leftFrame, rightFrame);
    }
    if (framePositionChangedCallback_)
    {
        framePositionChangedCallback_(currentFrameIndex_);
    }
}

void SyncController::setFramesReadyCallback(std::function<void(const VideoFrame&, const VideoFrame&)> callback)
{
    framesReadyCallback_ = std::move(callback);
}

void SyncController::setFramePositionChangedCallback(std::function<void(int64_t)> callback)
{
    framePositionChangedCallback_ = std::move(callback);
}

void SyncController::setSourceRangeChangedCallback(std::function<void(int64_t)> callback)
{
    sourceRangeChangedCallback_ = std::move(callback);
}

void SyncController::setStatusChangedCallback(std::function<void(const QString&)> callback)
{
    statusChangedCallback_ = std::move(callback);
}

void SyncController::setErrorCallback(std::function<void(const QString&)> callback)
{
    errorCallback_ = std::move(callback);
}
}
