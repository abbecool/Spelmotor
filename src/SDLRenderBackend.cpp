#include "SDLRenderBackend.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace motor
{

namespace
{
SDL_FRect toSDLRect(const RectF& rect)
{
    return SDL_FRect{rect.x, rect.y, rect.w, rect.h};
}

auto createRenderer(SDL_Window* window)
{
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window, nullptr), SDL_DestroyRenderer);
    if (!renderer)
    {
        throw std::runtime_error(std::string("Renderer creation failed: ") +
                                 SDL_GetError());
    }

    return renderer;
}
} // namespace

SDLRenderBackend::SDLRenderBackend(SDL_Window* window)
    : m_renderer(createRenderer(window))
{
    SDL_SetRenderDrawBlendMode(m_renderer.get(), SDL_BLENDMODE_BLEND);
    SDL_SetDefaultTextureScaleMode(m_renderer.get(), SDL_SCALEMODE_NEAREST);
}

void SDLRenderBackend::loadTexture(const std::string& name,
                                   const std::string& path)
{
    SDL_Surface* surface = IMG_Load(path.c_str());
    if (!surface)
    {
        throw std::runtime_error("Failed to load image " + name + " from " +
                                 path + ": " + SDL_GetError());
    }

    Texture texture(SDL_CreateTextureFromSurface(m_renderer.get(), surface),
                    SDL_DestroyTexture);
    SDL_DestroySurface(surface);
    if (!texture)
    {
        throw std::runtime_error("Failed to create texture " + name + " from " +
                                 path + ": " + SDL_GetError());
    }

    SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_NEAREST);
    m_textures.insert_or_assign(name, std::move(texture));
}

TextureSize SDLRenderBackend::textureSize(const TextureHandle& texture) const
{
    float width = 0.0f;
    float height = 0.0f;
    if (!SDL_GetTextureSize(getTexture(texture), &width, &height))
    {
        throw std::runtime_error("Failed to read texture size for " +
                                 texture.name + ": " + SDL_GetError());
    }
    return TextureSize{static_cast<int>(width), static_cast<int>(height)};
}

void SDLRenderBackend::loadFont(const std::string& name,
                                const std::string& path, int size)
{
    Font font(TTF_OpenFont(path.c_str(), size), TTF_CloseFont);
    if (!font)
    {
        throw std::runtime_error("Failed to load font " + name + " from " +
                                 path + ": " + SDL_GetError());
    }

    m_fonts.insert_or_assign(name, std::move(font));
}

void SDLRenderBackend::onWindowResized(int, int) {}

void SDLRenderBackend::beginFrame(Color clearColor)
{
    SDL_SetRenderDrawColor(m_renderer.get(), clearColor.r, clearColor.g, clearColor.b,
                           clearColor.a);
    SDL_RenderClear(m_renderer.get());
}

void SDLRenderBackend::endFrame()
{
    SDL_RenderPresent(m_renderer.get());
}

void SDLRenderBackend::setWorldView(const RenderView& view)
{
    m_worldView = view;
}

void SDLRenderBackend::drawSprite(const SpriteDrawCommand& command)
{
    SDL_Texture* texture = getTexture(command.texture);
    SDL_FRect src = toSDLRect(command.src);
    SDL_FRect dst = toSDLRect(command.dst);
    SDL_SetTextureColorMod(texture, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture, 255);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_RenderTextureRotated(m_renderer.get(), texture, &src, &dst, command.angle,
                             nullptr, SDL_FLIP_NONE);

    if (command.whiteTint <= 0.0f)
    {
        return;
    }

    const float clampedTint = std::min(std::max(command.whiteTint, 0.0f), 1.0f);
    SDL_SetTextureAlphaMod(texture, static_cast<Uint8>(255.0f * clampedTint));
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_ADD);
    SDL_RenderTextureRotated(m_renderer.get(), texture, &src, &dst, command.angle,
                             nullptr, SDL_FLIP_NONE);
}

void SDLRenderBackend::drawWorldSprite(const WorldSpriteDrawCommand& command)
{
    drawSprite(SpriteDrawCommand{command.texture, command.src,
                                 m_worldView.worldToScreen(command.dst),
                                 command.angle, command.whiteTint});
}

void SDLRenderBackend::drawRect(const RectF& rect, Color color)
{
    SDL_FRect sdlRect = toSDLRect(rect);
    SDL_SetRenderDrawColor(m_renderer.get(), color.r, color.g, color.b, color.a);
    SDL_RenderRect(m_renderer.get(), &sdlRect);
}

void SDLRenderBackend::drawWorldRect(const RectF& rect, Color color)
{
    if (rect.w <= 0.0f || rect.h <= 0.0f)
    {
        return;
    }

    drawRect(m_worldView.worldToScreen(rect), color);
}

void SDLRenderBackend::fillRect(const RectF& rect, Color color)
{
    SDL_SetRenderDrawColor(m_renderer.get(), color.r, color.g, color.b, color.a);
    if (rect.w <= 0.0f || rect.h <= 0.0f)
    {
        SDL_RenderFillRect(m_renderer.get(), nullptr);
        return;
    }

    SDL_FRect sdlRect = toSDLRect(rect);
    SDL_RenderFillRect(m_renderer.get(), &sdlRect);
}

void SDLRenderBackend::fillWorldRect(const RectF& rect, Color color)
{
    if (rect.w <= 0.0f || rect.h <= 0.0f)
    {
        return;
    }

    fillRect(m_worldView.worldToScreen(rect), color);
}

void SDLRenderBackend::drawText(const TextDrawCommand& command)
{
    SDL_Color color = {command.color.r, command.color.g, command.color.b,
                       command.color.a};
    SDL_Surface* surface = TTF_RenderText_Blended(
        getFont(command.fontName), command.text.c_str(), 0, color);
    if (!surface)
    {
        SDL_Log("TTF_RenderText_Blended error: %s", SDL_GetError());
        return;
    }

    Texture texture(SDL_CreateTextureFromSurface(m_renderer.get(), surface),
                    SDL_DestroyTexture);
    SDL_DestroySurface(surface);
    if (!texture)
    {
        SDL_Log("SDL_CreateTextureFromSurface error: %s", SDL_GetError());
        return;
    }

    SDL_FRect dst = toSDLRect(command.dst);
    SDL_RenderTextureRotated(m_renderer.get(), texture.get(), nullptr, &dst,
                             0.0, nullptr, SDL_FLIP_NONE);
}

void SDLRenderBackend::drawWorldText(const WorldTextDrawCommand& command)
{
    drawText(TextDrawCommand{command.text, command.fontName,
                             m_worldView.worldToScreen(command.dst),
                             command.color});
}

SDL_Texture* SDLRenderBackend::getTexture(const TextureHandle& texture) const
{
    try
    {
        return m_textures.at(texture.name).get();
    }
    catch (const std::out_of_range&)
    {
        throw std::runtime_error("Texture not found: " + texture.name);
    }
}

TTF_Font* SDLRenderBackend::getFont(const std::string& name) const
{
    try
    {
        return m_fonts.at(name).get();
    }
    catch (const std::out_of_range&)
    {
        throw std::runtime_error("Font not found: " + name);
    }
}

} // namespace motor
