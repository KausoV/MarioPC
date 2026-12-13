#pragma once
#include <cstddef>
#include <vector>

namespace iskra {
// Source artwork is scaled once to the game's internal resolution, independently
// of the size and aspect ratio of the monitor.
struct Panorama {
    int width, height;
    std::vector<unsigned char> pixels;
    const unsigned char* row(int y) const {
        return pixels.data() + std::size_t(y) * width * 3;
    }
};
const Panorama& sceneryPainting(int area);
const Panorama& stonePainting();
}
