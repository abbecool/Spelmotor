#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace motor
{
using Font = std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>;

class FontSession
{
public:
    FontSession()
    {
        if (!TTF_Init())
        {
            throw std::runtime_error(std::string("TTF_Init failed: ") + SDL_GetError());
        }
    }

    ~FontSession() { TTF_Quit(); }
    FontSession(const FontSession&) = delete;
    FontSession& operator=(const FontSession&) = delete;
};
} // namespace motor
