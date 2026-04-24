#include "videocomparer/decoder/FrameAccurateDecoder.h"

#include <chrono>
#include <future>
#include <iostream>

int main()
{
    videocomparer::FrameAccurateDecoder decoder;

    auto future = std::async(std::launch::async, [&decoder]()
    {
        return decoder.open("");
    });

    if (future.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
    {
        std::cerr << "decoder.open(\"\") timed out, likely deadlocked\n";
        return 1;
    }

    if (future.get() != videocomparer::DecoderError::InvalidArgument)
    {
        std::cerr << "decoder.open(\"\") should reject empty path with InvalidArgument\n";
        return 1;
    }

    return 0;
}
