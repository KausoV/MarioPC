#include "iskra_panorama.h"
#include <SDL3/SDL.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace iskra {
namespace {
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

// Mix only the narrow overlap at the join. Keep the centre of each picture
// intact, including the direction of the light on the arches and the falls.
void closeSeam(unsigned char* start, int stride, int length, int overlap) {
    for (int i = 0; i < overlap; ++i) {
        const float u = (i + .5f) / overlap;
        const int weight = int(256 * u * u * (3 - 2 * u));
        auto* pixel = start + i * stride;
        const auto* farEdge = pixel + length * stride;
        for (int c = 0; c < 3; ++c)
            pixel[c] = static_cast<unsigned char>((pixel[c] * weight + farEdge[c] * (256 - weight) + 128) >> 8);
    }
}

Panorama loadPainting(const wchar_t* name, int width, int height, int overlapX, int overlapY = 0) {
    const auto resource = FindResourceW(nullptr, name, MAKEINTRESOURCEW(10)); // RCDATA
    const auto handle = resource ? LoadResource(nullptr, resource) : nullptr;
    const void* bytes = handle ? LockResource(handle) : nullptr;
    if (!bytes) throw std::runtime_error("Missing Iskra scenery resource");
    Surface source(SDL_LoadPNG_IO(SDL_IOFromConstMem(bytes, SizeofResource(nullptr, resource)), true), SDL_DestroySurface);
    if (!source) throw std::runtime_error(SDL_GetError());
    Surface scaled(SDL_ScaleSurface(source.get(), width + overlapX, height + overlapY, SDL_SCALEMODE_LINEAR),
                   SDL_DestroySurface);
    if (!scaled) throw std::runtime_error(SDL_GetError());
    Surface rgb(SDL_ConvertSurface(scaled.get(), SDL_PIXELFORMAT_RGB24), SDL_DestroySurface);
    if (!rgb) throw std::runtime_error(SDL_GetError());
    auto* data = static_cast<unsigned char*>(rgb->pixels);
    for (int y = 0; y < rgb->h; ++y)
        closeSeam(data + y * rgb->pitch, 3, width, overlapX);
    if (overlapY)
        for (int x = 0; x < width; ++x)
            closeSeam(data + x * 3, rgb->pitch, height, overlapY);
    Panorama result{width, height, std::vector<unsigned char>(size_t(width) * height * 3)};
    for (int y = 0; y < height; ++y)
        std::memcpy(result.pixels.data() + size_t(y) * width * 3, data + y * rgb->pitch, width * 3);
    return result;
}
}

const Panorama& sceneryPainting(int area) {
    switch (area) {
    case 0: {
        static const auto reef = loadPainting(L"REEF", 2192, 960, 112);
        return reef;
    }
    case 2: {
        static const auto grotto = loadPainting(L"GROTTO", 2192, 960, 112);
        return grotto;
    }
    case 3: {
        static const auto sanctum = loadPainting(L"SANCTUM", 2192, 960, 112);
        return sanctum;
    }
    default: {
        static const auto sky = loadPainting(L"TWILIGHT", 2048, 568, 0);
        return sky;
    }
    }
}

const Panorama& stonePainting() {
    static const auto stone = loadPainting(L"MASONRY", 512, 512, 14, 14);
    return stone;
}
}
