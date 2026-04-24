#include "videocomparer/decoder/FrameMath.h"

#include <iostream>

int main()
{
    const AVRational timeBase {1, 90000};
    const AVRational frameRate {30, 1};

    const auto pts = videocomparer::FrameMath::frameIndexToPts(90, frameRate, timeBase);
    if (pts != 270000)
    {
        std::cerr << "Expected frame 90 at 30fps to map to pts 270000, got " << pts << '\n';
        return 1;
    }

    const auto frameIndex = videocomparer::FrameMath::ptsToFrameIndex(450000, timeBase, frameRate);
    if (frameIndex != 150)
    {
        std::cerr << "Expected pts 450000 to map to frame 150, got " << frameIndex << '\n';
        return 1;
    }

    return 0;
}
