#pragma once

#include "videocomparer/common/DecoderError.h"
#include "videocomparer/common/VideoFrame.h"

#include <QObject>
#include <QThread>
#include <QString>

#include <functional>

namespace videocomparer
{
class FrameAccurateDecoder;

class SyncController final : public QObject
{
public:
    enum class PlaybackState
    {
        Stopped,
        Paused,
        Playing,
        Seeking,
    };

    explicit SyncController(QObject* parent = nullptr);
    ~SyncController() override;

    void loadLeftSource(const QString& path);
    void loadRightSource(const QString& path);
    void seekBoth(int64_t frameIndex);
    void play();
    void pause();
    void stepForward();
    void stepBackward();
    void setPreloadCount(int count);
    void setPlaybackSpeed(double speed);
    [[nodiscard]] double playbackSpeed() const { return playbackSpeed_; }

    void setFramesReadyCallback(std::function<void(const VideoFrame&, const VideoFrame&)> callback);
    void setFramePositionChangedCallback(std::function<void(int64_t)> callback);
    void setSourceRangeChangedCallback(std::function<void(int64_t)> callback);
    void setStatusChangedCallback(std::function<void(const QString&)> callback);
    void setErrorCallback(std::function<void(const QString&)> callback);

private:
    void handleOpenFinished(bool isLeft, DecoderError result, QString path, int64_t totalFrames);
    void handleSeekFinished(bool isLeft, DecoderError result, const VideoFrame& frame, int64_t requestedFrame);
    int64_t queryTotalFrames(FrameAccurateDecoder* decoder) const;
    VideoFrame popFrame(FrameAccurateDecoder* decoder) const;
    void cancelDecoder(FrameAccurateDecoder* decoder) const;
    void requestOpen(FrameAccurateDecoder* decoder, bool isLeft, const QString& path);
    void requestSeek(FrameAccurateDecoder* decoder, bool isLeft, int64_t frameIndex);
    void requestPrefetch(FrameAccurateDecoder* decoder, int count) const;
    [[nodiscard]] std::size_t queryQueueSize(FrameAccurateDecoder* decoder) const;
    [[nodiscard]] int adaptivePreloadCount() const;
    [[nodiscard]] int playbackStep() const;
    void updatePlaybackTimerInterval();
    void handleSeekTimeout();
    void refreshFrameRange();
    void finalizePendingSeek();
    void publishFrames(const VideoFrame& leftFrame, const VideoFrame& rightFrame);

    QThread leftThread_;
    QThread rightThread_;
    FrameAccurateDecoder* leftDecoder_ = nullptr;
    FrameAccurateDecoder* rightDecoder_ = nullptr;
    VideoFrame leftFrame_;
    VideoFrame rightFrame_;
    bool leftReady_ = false;
    bool rightReady_ = false;
    bool leftLoaded_ = false;
    bool rightLoaded_ = false;
    bool waitingForSeek_ = false;
    int64_t pendingFrameIndex_ = 0;
    int64_t currentFrameIndex_ = 0;
    int64_t leftTotalFrames_ = 0;
    int64_t rightTotalFrames_ = 0;
    int64_t maxFrameIndex_ = 0;
    int preloadCount_ = 10;
    double playbackSpeed_ = 1.0;
    PlaybackState state_ = PlaybackState::Stopped;
    QTimer* playbackTimer_ = nullptr;
    QTimer* seekWatchdogTimer_ = nullptr;
    bool resumeAfterSeek_ = false;
    int seekTimeoutMs_ = 4000;
    int seekTimeoutMinMs_ = 3000;
    int seekTimeoutMaxMs_ = 15000;
    int seekGeneration_ = 0;
    std::function<void(const VideoFrame&, const VideoFrame&)> framesReadyCallback_;
    std::function<void(int64_t)> framePositionChangedCallback_;
    std::function<void(int64_t)> sourceRangeChangedCallback_;
    std::function<void(const QString&)> statusChangedCallback_;
    std::function<void(const QString&)> errorCallback_;
};
}
