#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace videocomparer
{
struct VideoFrame
{
    int width = 0;
    int height = 0;
    int pixelFormat = 0;
    int64_t pts = 0;
    int64_t frameIndex = -1;
    std::array<int, 3> lineSizes {0, 0, 0};
    std::array<std::vector<std::uint8_t>, 3> planes;

    [[nodiscard]] bool isValid() const noexcept
    {
        return width > 0 && height > 0 && frameIndex >= 0 && !planes[0].empty();
    }
};
}
