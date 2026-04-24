#include "videocomparer/common/BoundedFrameQueue.h"
#include "videocomparer/common/VideoFrame.h"

#include <iostream>

int main()
{
    videocomparer::BoundedFrameQueue<videocomparer::VideoFrame> queue(2);

    videocomparer::VideoFrame first;
    first.frameIndex = 1;
    videocomparer::VideoFrame second;
    second.frameIndex = 2;
    videocomparer::VideoFrame third;
    third.frameIndex = 3;

    queue.push(first);
    queue.push(second);
    queue.push(third);

    if (queue.size() != 2)
    {
        std::cerr << "Expected queue size to stay bounded at 2\n";
        return 1;
    }

    const auto oldest = queue.tryPop();
    if (!oldest.has_value() || oldest->frameIndex != 2)
    {
        std::cerr << "Expected oldest frame to be dropped when queue overflows\n";
        return 1;
    }

    const auto latest = queue.tryPop();
    if (!latest.has_value() || latest->frameIndex != 3)
    {
        std::cerr << "Expected latest frame to stay in queue\n";
        return 1;
    }

    return 0;
}
