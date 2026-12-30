#pragma once

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <cstddef>
#include <utility>
#include <vector>

namespace test::framebuffer
{
struct Image
{
    int width;
    int height;
    std::vector<unsigned char> pixels;
};

inline std::pair<int, int> drawableSize()
{
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(SDL_GL_GetCurrentWindow(), &width, &height);
    return {width, height};
}

inline Image readPixels(int width, int height, GLenum buffer)
{
    Image image{width, height,
                std::vector<unsigned char>(static_cast<std::size_t>(width) *
                                           static_cast<std::size_t>(height) * 4)};
    glReadBuffer(buffer);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                 image.pixels.data());
    return image;
}
} // namespace test::framebuffer
