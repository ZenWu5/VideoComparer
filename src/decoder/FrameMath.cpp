#include "videocomparer/decoder/FrameMath.h"

extern "C"
{
#include <libavutil/mathematics.h>
}

namespace videocomparer
{
int64_t FrameMath::frameIndexToPts(int64_t frameIndex, AVRational frameRate, AVRational timeBase)
{
    if (frameIndex < 0 || frameRate.num <= 0 || frameRate.den <= 0 || timeBase.num <= 0 || timeBase.den <= 0)
    {
        return 0;
    }

    const AVRational secondsPerFrame {frameRate.den, frameRate.num};
    return av_rescale_q(frameIndex, secondsPerFrame, timeBase);
}

int64_t FrameMath::ptsToFrameIndex(int64_t pts, AVRational timeBase, AVRational frameRate)
{
    if (pts < 0 || frameRate.num <= 0 || frameRate.den <= 0 || timeBase.num <= 0 || timeBase.den <= 0)
    {
        return 0;
    }

    const AVRational secondsPerFrame {frameRate.den, frameRate.num};
    return av_rescale_q(pts, timeBase, secondsPerFrame);
}

double FrameMath::ptsToSeconds(int64_t pts, AVRational timeBase)
{
    if (timeBase.num <= 0 || timeBase.den <= 0)
    {
        return 0.0;
    }

    return static_cast<double>(pts) * av_q2d(timeBase);
}
}
