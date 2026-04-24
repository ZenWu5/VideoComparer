#pragma once

extern "C"
{
#include <libavutil/avutil.h>
}

#include <cstdint>

namespace videocomparer
{
class FrameMath
{
public:
    [[nodiscard]] static int64_t frameIndexToPts(int64_t frameIndex, AVRational frameRate, AVRational timeBase);
    [[nodiscard]] static int64_t ptsToFrameIndex(int64_t pts, AVRational timeBase, AVRational frameRate);
    [[nodiscard]] static double ptsToSeconds(int64_t pts, AVRational timeBase);
};
}
